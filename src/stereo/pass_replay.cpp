// pass_replay.cpp - the game's calls in a pass of the eye or of a mirror kept as bytes, and played again for the other
// eye.
#include "stereo/pass_replay.h"
#include <algorithm>
#include <cstring>
#include <utility>
#include "mod/game_gpu.h"
#include "mod/log.h"

namespace dtvr::stereo {

// Why a run, or its mirrors, could not be played again, each logged once.
enum class PassReplay::Why : std::uint8_t {
    overflow,
    noTwin,
    noPass,
    tooMany,
    copy,
    upload,
    blit,
    mipmaps,
    compute,
    sharedRead,
};

namespace {

constexpr std::array<std::string_view, 10> kWhy{
    "a pass too large to keep",
    "no copy of an image could be made for the other eye",
    "SDL did not begin the other eye's pass",
    "a pass binds more than SDL takes at once",
    "a copy from or into an image each eye has its own of",
    "an upload into an image each eye has its own of",
    "a blit from or into an image each eye has its own of",
    "mipmaps of an image each eye has its own of",
    "a compute pass that writes an image each eye has its own of",
    "a pass shared by both eyes that reads an image each eye has its own of",
};

// The codes of the calls kept, besides the constants (pushCode).
enum class Call : std::uint8_t {
    pipeline = 1,
    viewport,
    scissor,
    blend,
    stencil,
    vertexBuffers,
    indexBuffer,
    vertexSamplers,
    fragmentSamplers,
    vertexStorageTextures,
    fragmentStorageTextures,
    vertexStorageBuffers,
    fragmentStorageBuffers,
    draw,
    drawIndexed,
    drawIndirect,
    drawIndexedIndirect,
};

constexpr std::size_t kMostTargets = 4;  // SDL's: colour images of a pass
constexpr std::size_t kMostList = 16;    // the most of anything bound at once: vertex buffers, samplers

// What a pass draws into, as it began.
struct Targets {
    Uint32 count = 0;
    std::array<SDL_GPUColorTargetInfo, kMostTargets> colours{};
    bool hasDepth = false;
    SDL_GPUDepthStencilTargetInfo depth{};
};

struct ListHead {
    Uint32 first = 0;
    Uint32 count = 0;
};

struct IndexBind {
    SDL_GPUBufferBinding binding{};
    SDL_GPUIndexElementSize size = SDL_GPU_INDEXELEMENTSIZE_16BIT;
};

struct DrawArgs {
    Uint32 count = 0;  // vertices or indices
    Uint32 instances = 0;
    Uint32 first = 0;
    Sint32 vertexOffset = 0;
    Uint32 firstInstance = 0;
};

struct IndirectArgs {
    SDL_GPUBuffer *buffer = nullptr;
    Uint32 offset = 0;
    Uint32 count = 0;
};

template <class Value>
std::span<const std::byte> bytesOf(const Value &value) {
    return std::as_bytes(std::span(&value, 1));
}

template <class Value>
Value valueOf(std::span<const std::byte> bytes) {
    Value value{};
    std::memcpy(static_cast<void *>(&value), bytes.data(), std::min(bytes.size(), sizeof(Value)));
    return value;
}

CallCode codeOf(Call call) {
    return static_cast<CallCode>(call);
}

ImageSize sizeOf(const SDL_GPUTexture *texture) {
    if (texture == nullptr) {
        return {};
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(texture);
    return {.width = info.width, .height = info.height};
}

}  // namespace

void PassReplay::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
    twins_.start(device, sdl);
    mirrors_.start(device, sdl);
}

void PassReplay::stop() {
    twins_.stop();
    mirrors_.stop();
    running_ = false;
}

void PassReplay::runStarts(ImageSize scene, const SDL_GPUTexture *finalImage, SDL_GPUTexture *finalTwin, bool mirrors) {
    running_ = true;
    why_ = {};
    replayed_ = 0;
    mirrorsReplayed_ = 0;
    mirrorSize_ = {};
    playsMirrors_ = mirrors && !mirrorsGivenUp_;
    scene_ = scene;
    recorder_.runStarts();
    twins_.settle();
    mirrors_.runStarts();
    twins_.standIn(finalImage, finalTwin);
}

void PassReplay::runEnds() {
    recorder_.end();
    running_ = false;
    commands_ = nullptr;
}

void PassReplay::breakRun(Why why) {
    const auto index = static_cast<std::size_t>(why);
    if (why_.empty()) {
        why_ = kWhy.at(index);
    }
    recorder_.end();
    if ((whyLogged_ & (1U << index)) == 0) {
        whyLogged_ |= 1U << index;
        log::info("one run: a frame is drawn as Same Camera: {}", kWhy.at(index));
    }
}

// Both eyes see the game's one picture of the mirrors, from here on: also what was played again of them in this run is
// left.
void PassReplay::shareMirrors(Why why) {
    mirrors_.allShared();
    playsMirrors_ = false;
    if (!std::exchange(mirrorsGivenUp_, true)) {
        log::info("one run: both eyes see one picture of the mirrors, without depth: {}",
                  kWhy.at(static_cast<std::size_t>(why)));
    }
}

// The pass recorded cannot be played again.
void PassReplay::cannotPlay(Why why) {
    if (recorded_ == Recorded::eye) {
        breakRun(why);
    } else {
        shareMirrors(why);
    }
}

// Drawn by a pass of the eye, now or in an earlier frame, or of the eye's size.
bool PassReplay::isEyeImage(const SDL_GPUTexture *texture) const {
    return texture != nullptr && (twins_.existing(texture) != nullptr || isEyeSized(sizeOf(texture), scene_));
}

// A texture read by what is not a pass of the eye. An image of the eye there breaks the run: the other eye would get
// the eye drawn's. A mirror's is read by the passes of the mirrors, which are played again.
void PassReplay::noteRead(const SDL_GPUTexture *texture) {
    if (texture == nullptr) {
        return;
    }
    if (twins_.existing(texture) != nullptr) {
        breakRun(Why::sharedRead);
    } else if (recorder_.recording()) {
        readsMirror_ = readsMirror_ || mirrors_.existing(texture) != nullptr;
    } else {
        mirrorTouched(texture, Why::sharedRead);
    }
}

// The game does something with a texture that is not made again: not with a mirror's image the eyes differ in.
void PassReplay::mirrorTouched(const SDL_GPUTexture *texture, Why why) {
    if (mirrors_.existing(texture) != nullptr) {
        shareMirrors(why);
    }
}

void PassReplay::passBegun(SDL_GPUCommandBuffer *commands, std::span<const SDL_GPUColorTargetInfo> targets,
                           const SDL_GPUDepthStencilTargetInfo *depth) {
    if (!running_ || broken()) {
        return;
    }
    commands_ = commands;
    if (targets.size() > kMostTargets) {
        breakRun(Why::tooMany);
        return;
    }
    Targets header;
    std::array<ImageSize, kMostTargets> sizes{};
    for (const SDL_GPUColorTargetInfo &target : targets) {
        sizes.at(header.count) = sizeOf(target.texture);
        header.colours.at(header.count++) = target;
    }
    header.hasDepth = depth != nullptr && depth->texture != nullptr;
    if (header.hasDepth) {
        header.depth = *depth;
    }
    const PassKind kind = passKind(std::span(sizes).first(header.count),
                                   header.hasDepth ? std::optional(sizeOf(depth->texture)) : std::nullopt, scene_);
    if (kind == PassKind::eye) {
        recorded_ = Recorded::eye;
        recorder_.begin(bytesOf(header));
    } else if (playsMirrors_) {
        mirrorPassBegun(bytesOf(header), targets, kind == PassKind::mirror);
    }
}

// A pass that is not of the eye, while the mirrors are played again: recorded when it draws a camera of the game's own
// (picture), which its constants then tell to be a mirror's or not, and when it goes over the last such picture, of the
// same size and without depth.
void PassReplay::mirrorPassBegun(std::span<const std::byte> header, std::span<const SDL_GPUColorTargetInfo> targets,
                                 bool picture) {
    const ImageSize size = targets.empty() ? ImageSize{} : sizeOf(targets.front().texture);
    if (picture) {
        mirrorSize_ = size;
    }
    if (size.width != 0 && size.width == mirrorSize_.width && size.height == mirrorSize_.height) {
        recorded_ = picture ? Recorded::mirror : Recorded::mirrorFinished;
        readsMirror_ = false;
        recorder_.begin(header);
        return;
    }
    for (const SDL_GPUColorTargetInfo &target : targets) {
        mirrors_.shared(target.texture);
    }
}

// Whether the mirror's pass recorded is to be played again: when the eyes differ in it, and in what it draws over.
bool PassReplay::mirrorPlayable(const OtherEye &eye) const {
    if (!playsMirrors_ || !(recorded_ == Recorded::mirror ? eye.mirrorDiffers() : readsMirror_)) {
        return false;
    }
    const auto targets = valueOf<Targets>(recorder_.header());
    const auto kept = [this](SDL_GPULoadOp load, const SDL_GPUTexture *texture) {
        return load != SDL_GPU_LOADOP_LOAD || mirrors_.existing(texture) != nullptr;
    };
    return std::ranges::all_of(
               std::span(targets.colours).first(targets.count),
               [&](const SDL_GPUColorTargetInfo &colour) { return kept(colour.load_op, colour.texture); }) &&
           (!targets.hasDepth || kept(targets.depth.load_op, targets.depth.texture));
}

// The mirror's pass recorded is not played again: both eyes see what the game drew.
void PassReplay::sharePass() {
    const auto targets = valueOf<Targets>(recorder_.header());
    for (const SDL_GPUColorTargetInfo &colour : std::span(targets.colours).first(targets.count)) {
        mirrors_.shared(colour.texture);
        mirrors_.shared(colour.resolve_texture);
    }
    mirrors_.shared(targets.depth.texture);
}

template <class Item>
void PassReplay::recordList(std::uint16_t code, Uint32 first, std::span<const Item> items) {
    if (items.size() > kMostList) {
        cannotPlay(Why::tooMany);
        return;
    }
    std::array<std::byte, sizeof(ListHead) + kMostList * sizeof(Item)> staged{};
    const ListHead head{.first = first, .count = static_cast<Uint32>(items.size())};
    std::memcpy(staged.data(), &head, sizeof head);
    std::memcpy(staged.data() + sizeof head, static_cast<const void *>(items.data()), items.size_bytes());
    recorder_.record(code, std::span(staged).first(sizeof head + items.size_bytes()));
}

void PassReplay::pipeline(SDL_GPUGraphicsPipeline *pipeline) {
    recorder_.record(codeOf(Call::pipeline), bytesOf(pipeline));
}

void PassReplay::viewport(const SDL_GPUViewport &viewport) {
    recorder_.record(codeOf(Call::viewport), bytesOf(viewport));
}

void PassReplay::scissor(const SDL_Rect &scissor) {
    recorder_.record(codeOf(Call::scissor), bytesOf(scissor));
}

void PassReplay::blendConstants(SDL_FColor constants) {
    recorder_.record(codeOf(Call::blend), bytesOf(constants));
}

void PassReplay::stencilReference(Uint8 reference) {
    recorder_.record(codeOf(Call::stencil), bytesOf(reference));
}

void PassReplay::vertexBuffers(Uint32 first, std::span<const SDL_GPUBufferBinding> bindings) {
    if (recorder_.recording()) {
        recordList(codeOf(Call::vertexBuffers), first, bindings);
    }
}

void PassReplay::indexBuffer(const SDL_GPUBufferBinding &binding, SDL_GPUIndexElementSize size) {
    recorder_.record(codeOf(Call::indexBuffer), bytesOf(IndexBind{.binding = binding, .size = size}));
}

void PassReplay::samplers(Stage stage, Uint32 first, std::span<const SDL_GPUTextureSamplerBinding> bindings) {
    if (!running_) {
        return;
    }
    if (!recorder_.recording() || recorded_ != Recorded::eye) {
        for (const SDL_GPUTextureSamplerBinding &binding : bindings) {
            noteRead(binding.texture);
        }
    }
    if (recorder_.recording()) {
        recordList(codeOf(stage == Stage::vertex ? Call::vertexSamplers : Call::fragmentSamplers), first, bindings);
    }
}

void PassReplay::storageTextures(Stage stage, Uint32 first, std::span<SDL_GPUTexture *const> textures) {
    if (!running_) {
        return;
    }
    if (!recorder_.recording() || recorded_ != Recorded::eye) {
        for (const SDL_GPUTexture *texture : textures) {
            noteRead(texture);
        }
    }
    if (recorder_.recording()) {
        recordList(codeOf(stage == Stage::vertex ? Call::vertexStorageTextures : Call::fragmentStorageTextures), first,
                   textures);
    }
}

void PassReplay::storageBuffers(Stage stage, Uint32 first, std::span<SDL_GPUBuffer *const> buffers) {
    if (stage != Stage::compute && recorder_.recording()) {
        recordList(codeOf(stage == Stage::vertex ? Call::vertexStorageBuffers : Call::fragmentStorageBuffers), first,
                   buffers);
    }
}

void PassReplay::draw(Uint32 vertices, Uint32 instances, Uint32 firstVertex, Uint32 firstInstance) {
    recorder_.record(codeOf(Call::draw), bytesOf(DrawArgs{.count = vertices,
                                                          .instances = instances,
                                                          .first = firstVertex,
                                                          .vertexOffset = 0,
                                                          .firstInstance = firstInstance}));
}

void PassReplay::drawIndexed(Uint32 indices, Uint32 instances, Uint32 firstIndex, Sint32 vertexOffset,
                             Uint32 firstInstance) {
    recorder_.record(codeOf(Call::drawIndexed), bytesOf(DrawArgs{.count = indices,
                                                                 .instances = instances,
                                                                 .first = firstIndex,
                                                                 .vertexOffset = vertexOffset,
                                                                 .firstInstance = firstInstance}));
}

void PassReplay::drawIndirect(SDL_GPUBuffer *buffer, Uint32 offset, Uint32 count, bool indexed) {
    recorder_.record(codeOf(indexed ? Call::drawIndexedIndirect : Call::drawIndirect),
                     bytesOf(IndirectArgs{.buffer = buffer, .offset = offset, .count = count}));
}

void PassReplay::pushed(Stage stage, Uint32 slot, std::span<const std::byte> given, std::span<const std::byte> sent) {
    if (running_ && stage != Stage::compute) {
        recorder_.pushed(static_cast<std::size_t>(stage), slot, given, sent);
    }
}

void PassReplay::computeBegun(std::span<const SDL_GPUStorageTextureReadWriteBinding> written) {
    if (!running_) {
        return;
    }
    for (const SDL_GPUStorageTextureReadWriteBinding &binding : written) {
        touched(binding.texture, Why::compute);
    }
}

// The game does something with a texture that is not made again.
void PassReplay::touched(const SDL_GPUTexture *texture, Why why) {
    if (isEyeImage(texture)) {
        breakRun(why);
    } else {
        mirrorTouched(texture, why);
    }
}

void PassReplay::copied(SDL_GPUCopyPass *pass, const TextureCopy &copy) {
    if (!running_ || broken()) {
        return;
    }
    if (isEyeImage(copy.from.texture) || isEyeImage(copy.into.texture)) {
        breakRun(Why::copy);
    } else if (!mirrors_.copied(pass, copy)) {
        shareMirrors(Why::copy);
    }
}

void PassReplay::uploaded(const SDL_GPUTexture *into) {
    if (running_) {
        touched(into, Why::upload);
    }
}

void PassReplay::blitted(const SDL_GPUTexture *from, const SDL_GPUTexture *into) {
    if (running_) {
        touched(from, Why::blit);
        touched(into, Why::blit);
    }
}

void PassReplay::mipmapped(const SDL_GPUTexture *texture) {
    if (running_) {
        touched(texture, Why::mipmaps);
    }
}

void PassReplay::passEnded(OtherEye &eye) {
    if (!running_ || !recorder_.recording()) {
        return;
    }
    recorder_.end();
    if (recorder_.overflowed()) {
        cannotPlay(Why::overflow);
    }
    if (recorded_ != Recorded::eye && !mirrorPlayable(eye)) {
        sharePass();
        return;
    }
    if (broken() || !beginTwinPass(eye)) {
        return;
    }
    for (const RecordedCall &call : recorder_.calls()) {
        play(call, eye);
    }
    sdl_.SDL_EndGPURenderPass(pass_);
    pass_ = nullptr;
    restore();
    (recorded_ == Recorded::eye ? replayed_ : mirrorsReplayed_)++;
}

// The other eye's pass, into the twins of what the eye's drew into, as it began: cleared or loaded alike. A twin is
// drawn into in this command buffer only, so it needs no cycling.
bool PassReplay::beginTwinPass(OtherEye &eye) {
    Targets targets = valueOf<Targets>(recorder_.header());
    const auto twin = [this](SDL_GPUTexture *&texture) {
        if (texture != nullptr) {
            texture = recorded_ == Recorded::eye ? twins_.twinOf(texture) : mirrors_.drawnInto(texture);
        }
        return texture != nullptr;
    };
    for (SDL_GPUColorTargetInfo &colour : std::span(targets.colours).first(targets.count)) {
        if (!twin(colour.texture) || (colour.resolve_texture != nullptr && !twin(colour.resolve_texture))) {
            cannotPlay(Why::noTwin);
            return false;
        }
        colour.cycle = false;
        colour.cycle_resolve_texture = false;
    }
    if (targets.hasDepth && !twin(targets.depth.texture)) {
        cannotPlay(Why::noTwin);
        return false;
    }
    targets.depth.cycle = false;
    pass_ = sdl_.SDL_BeginGPURenderPass(commands_, targets.colours.data(), targets.count,
                                        targets.hasDepth ? &targets.depth : nullptr);
    if (pass_ == nullptr) {
        cannotPlay(Why::noPass);
        return false;
    }
    eye.passBegun(pass_, std::span(targets.colours).first(targets.count), targets.hasDepth ? &targets.depth : nullptr);
    return true;
}

void PassReplay::play(const RecordedCall &call, OtherEye &eye) {
    const std::span<const std::byte> bytes = recorder_.bytesOf(call);
    if (isPush(call.code)) {
        const std::size_t stage = stageOf(call.code);
        const auto slot = static_cast<Uint32>(slotOf(call.code));
        const std::span<const std::byte> constants =
            isSameForBoth(call.code) ? bytes : eye.constants(bytes, stage == 1);
        const auto size = static_cast<Uint32>(constants.size());
        if (stage == 0) {
            sdl_.SDL_PushGPUVertexUniformData(commands_, slot, constants.data(), size);
        } else {
            sdl_.SDL_PushGPUFragmentUniformData(commands_, slot, constants.data(), size);
        }
        return;
    }
    switch (static_cast<Call>(call.code)) {
        case Call::pipeline:
            sdl_.SDL_BindGPUGraphicsPipeline(pass_, valueOf<SDL_GPUGraphicsPipeline *>(bytes));
            return;
        case Call::viewport: {
            const auto viewport = valueOf<SDL_GPUViewport>(bytes);
            sdl_.SDL_SetGPUViewport(pass_, &viewport);
            return;
        }
        case Call::scissor: {
            const auto scissor = valueOf<SDL_Rect>(bytes);
            sdl_.SDL_SetGPUScissor(pass_, &scissor);
            return;
        }
        case Call::blend:
            sdl_.SDL_SetGPUBlendConstants(pass_, valueOf<SDL_FColor>(bytes));
            return;
        case Call::stencil:
            sdl_.SDL_SetGPUStencilReference(pass_, valueOf<Uint8>(bytes));
            return;
        case Call::indexBuffer: {
            const auto bind = valueOf<IndexBind>(bytes);
            sdl_.SDL_BindGPUIndexBuffer(pass_, &bind.binding, bind.size);
            return;
        }
        case Call::draw: {
            const auto args = valueOf<DrawArgs>(bytes);
            sdl_.SDL_DrawGPUPrimitives(pass_, args.count, args.instances, args.first, args.firstInstance);
            return;
        }
        case Call::drawIndexed: {
            const auto args = valueOf<DrawArgs>(bytes);
            sdl_.SDL_DrawGPUIndexedPrimitives(pass_, args.count, args.instances, args.first, args.vertexOffset,
                                              args.firstInstance);
            return;
        }
        case Call::drawIndirect:
        case Call::drawIndexedIndirect: {
            const auto args = valueOf<IndirectArgs>(bytes);
            (static_cast<Call>(call.code) == Call::drawIndirect
                 ? sdl_.SDL_DrawGPUPrimitivesIndirect
                 : sdl_.SDL_DrawGPUIndexedPrimitivesIndirect)(pass_, args.buffer, args.offset, args.count);
            return;
        }
        default:
            playList(call.code, bytes, eye);
    }
}

// The binds of lists: each texture the eyes differ in is given its twin, the other eye's image, and each they share
// what the eye drawn first read, as these calls do not go through the hooks that put it there (image_redirect.h).
void PassReplay::playList(std::uint16_t code, std::span<const std::byte> bytes, OtherEye &eye) {
    const auto head = valueOf<ListHead>(bytes);
    const std::span<const std::byte> items = bytes.subspan(std::min(sizeof head, bytes.size()));
    const auto list = [&]<class Item>(std::array<Item, kMostList> &into) {
        const std::size_t count = std::min<std::size_t>({head.count, kMostList, items.size() / sizeof(Item)});
        std::memcpy(static_cast<void *>(into.data()), items.data(), count * sizeof(Item));
        return std::span(into).first(count);
    };
    const auto twinned = [this, &eye](SDL_GPUTexture *texture) {
        SDL_GPUTexture *const ofEye = twins_.existing(texture);
        SDL_GPUTexture *const twin = ofEye != nullptr ? ofEye : mirrors_.existing(texture);
        return twin != nullptr ? twin : eye.shared(texture);
    };
    switch (static_cast<Call>(code)) {
        case Call::vertexBuffers: {
            std::array<SDL_GPUBufferBinding, kMostList> bindings{};
            const auto bound = list(bindings);
            sdl_.SDL_BindGPUVertexBuffers(pass_, head.first, bound.data(), static_cast<Uint32>(bound.size()));
            return;
        }
        case Call::vertexSamplers:
        case Call::fragmentSamplers: {
            std::array<SDL_GPUTextureSamplerBinding, kMostList> bindings{};
            const auto bound = list(bindings);
            for (SDL_GPUTextureSamplerBinding &binding : bound) {
                binding.texture = twinned(binding.texture);
            }
            (static_cast<Call>(code) == Call::vertexSamplers ? sdl_.SDL_BindGPUVertexSamplers
                                                             : sdl_.SDL_BindGPUFragmentSamplers)(
                pass_, head.first, bound.data(), static_cast<Uint32>(bound.size()));
            return;
        }
        case Call::vertexStorageTextures:
        case Call::fragmentStorageTextures: {
            std::array<SDL_GPUTexture *, kMostList> textures{};
            const auto bound = list(textures);
            for (SDL_GPUTexture *&texture : bound) {
                texture = twinned(texture);
            }
            (static_cast<Call>(code) == Call::vertexStorageTextures ? sdl_.SDL_BindGPUVertexStorageTextures
                                                                    : sdl_.SDL_BindGPUFragmentStorageTextures)(
                pass_, head.first, bound.data(), static_cast<Uint32>(bound.size()));
            return;
        }
        case Call::vertexStorageBuffers:
        case Call::fragmentStorageBuffers: {
            std::array<SDL_GPUBuffer *, kMostList> buffers{};
            const auto bound = list(buffers);
            (static_cast<Call>(code) == Call::vertexStorageBuffers ? sdl_.SDL_BindGPUVertexStorageBuffers
                                                                   : sdl_.SDL_BindGPUFragmentStorageBuffers)(
                pass_, head.first, bound.data(), static_cast<Uint32>(bound.size()));
            return;
        }
        default:
            return;
    }
}

// Once the other eye's pass is played: every slot gets again what SDL got for the eye drawn, which the game's next
// passes expect to find there.
void PassReplay::restore() {
    for (std::size_t stage = 0; stage < kConstantStages; stage++) {
        for (Uint32 slot = 0; slot < kConstantSlots; slot++) {
            const std::span<const std::byte> sent = recorder_.sent(stage, slot);
            if (sent.empty()) {
                continue;
            }
            const auto size = static_cast<Uint32>(sent.size());
            if (stage == 0) {
                sdl_.SDL_PushGPUVertexUniformData(commands_, slot, sent.data(), size);
            } else {
                sdl_.SDL_PushGPUFragmentUniformData(commands_, slot, sent.data(), size);
            }
        }
    }
}

}  // namespace dtvr::stereo
