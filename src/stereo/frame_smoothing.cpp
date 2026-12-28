// frame_smoothing.cpp - both eyes smoothed over frames: the textures made once for a size of picture, each eye's depth
// copied in the game's commands, and after them one command list with each eye's pass of the mod's own (TAA), or its
// motion pass and DLSS.
#include "stereo/frame_smoothing.h"
#include <array>
#include <cmath>
#include <format>
#include <functional>
#include <string>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "mod/module_paths.h"
#include "stereo/taa_maths.h"

namespace dtvr::stereo {
namespace {

// The game's depth image of the scene (its log: format 60 of SDL, cleared to 0): the motion pass reads it as one float.
constexpr SDL_GPUTextureFormat kDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

SDL_GPUTextureCreateInfo flatTexture(SDL_GPUTextureFormat format, Uint32 width, Uint32 height,
                                     SDL_GPUTextureUsageFlags usage) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage;
    info.width = width;
    info.height = height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return info;
}

// Whether the graphics card copies a depth image by a part of it, as SDL's copy asks for even for the whole of it:
// Direct3D 12 allows that only with this feature, which every NVIDIA RTX card has.
bool copiesDepth(ID3D12Device *device) {
    D3D12_FEATURE_DATA_D3D12_OPTIONS2 options{};
    return SUCCEEDED(device->CheckFeatureSupport(D3D12_FEATURE_D3D12_OPTIONS2, &options, sizeof options)) &&
           options.ProgrammableSamplePositionsTier != D3D12_PROGRAMMABLE_SAMPLE_POSITIONS_TIER_NOT_SUPPORTED;
}

// What the log's lines of each begin with.
const char *nameOf(Resolver resolver) {
    constexpr std::array<const char *, 3> kNames{"taa", "dlss", "fsr"};
    return kNames.at(static_cast<std::size_t>(resolver));
}

std::size_t indexOf(Resolver resolver) {
    return static_cast<std::size_t>(resolver);
}

// NVIDIA's or AMD's name of a mode.
const char *nameOf(Resolver resolver, UpscaleMode mode) {
    constexpr std::array<const char *, 5> kNvidia{"DLAA", "DLSS Quality", "DLSS Balanced", "DLSS Performance",
                                                  "DLSS Ultra Quality"};
    constexpr std::array<const char *, 5> kAmd{"AMD FSR Native AA", "AMD FSR Quality", "AMD FSR Balanced",
                                               "AMD FSR Performance", "AMD FSR"};
    return (resolver == Resolver::fsr ? kAmd : kNvidia).at(static_cast<std::size_t>(mode));
}

// The camera an eye was drawn with, as FSR is told of it: the near and the far plane from how its depth tells
// distance (offset / d - scale: 1 at the near plane, 0 at the far one, none when the scale is 0), and the angle its
// view spans upright.
void describeCamera(const EyeFrame &frame, UpscalePicture &picture) {
    constexpr double kNoScale = 1e-9;
    const DepthRange &depth = frame.depth;
    picture.nearPlane = depth.offset / (1.0 + depth.scale);
    picture.farPlane = depth.scale > kNoScale ? depth.offset / depth.scale : 0.0;
    picture.fovUpright = std::atan(frame.view.up) - std::atan(frame.view.down);
}

}  // namespace

void FrameSmoothing::start(SDL_GPUDevice *device, const SdlTable &sdl, ID3D12CommandQueue *queue,
                           SmoothedPictures whose) {
    whose_ = whose;
    device_ = device;
    sdl_ = sdl;
    queue_ = queue;
    inputs_ = State::untried;
    resolvers_ = {};
}

void FrameSmoothing::stop() {
    if (device_ == nullptr) {
        return;
    }
    commands_.wait();
    dlss_.stop();
    fsr_.stop();
    motionPass_.stop();
    motionMade_ = false;
    taa_.stop();
    releaseTextures();
    commands_ = {};
    queue_.Reset();
    device_ = nullptr;
    inputs_ = State::off;
    resolvers_ = {State::off, State::off, State::off};
}

void FrameSmoothing::release() {
    if (eyes_[0].smoothed[0] == nullptr) {
        return;
    }
    commands_.wait();
    releaseTextures();
}

bool FrameSmoothing::works(Resolver resolver) {
    State &state = resolvers_.at(indexOf(resolver));
    if (state == State::untried) {
        state = State::off;
        Microsoft::WRL::ComPtr<ID3D12Device> device;
        if (device_ == nullptr) {
            return false;
        }
        if (!queue_ || FAILED(queue_->GetDevice(IID_PPV_ARGS(&device)))) {
            log::info("{}: not available: no Direct3D 12 device", nameOf(resolver));
        } else if (beginInputs(device.Get(), resolver)) {
            const bool began = resolver == Resolver::taa    ? beginTaa(device.Get())
                               : resolver == Resolver::dlss ? beginDlss(device.Get())
                                                            : beginFsr(device.Get());
            state = began ? State::working : State::off;
        }
    }
    return state == State::working;
}

// Whether what smooths this frame works.
bool FrameSmoothing::runs() const {
    return resolvers_.at(indexOf(mode_.resolver)) == State::working;
}

const char *FrameSmoothing::name() const {
    return nameOf(mode_.resolver);
}

// Which of an eye's two depth copies and two smoothed pictures this frame writes: the mod's own pass reads the
// others, of the frame before.
std::size_t FrameSmoothing::turn() const {
    return mode_.resolver == Resolver::taa ? static_cast<std::size_t>(frame_ % 2) : 0;
}

// What every smoothing over frames needs: a graphics card that copies the game's depth image, and the mod's own
// commands on the game's queue. Made at the first call, for the one that is asked for first. The log says why when
// there is none.
bool FrameSmoothing::beginInputs(ID3D12Device *device, Resolver resolver) {
    if (inputs_ != State::untried) {
        if (inputs_ == State::off) {
            log::info("{}: not available, as the other smoothing over frames, above", nameOf(resolver));
        }
        return inputs_ == State::working;
    }
    inputs_ = State::off;
    if (!copiesDepth(device)) {
        log::info("{}: not available: the graphics card cannot copy the game's depth image", nameOf(resolver));
        return false;
    }
    const HRESULT result = commands_.start(device, queue_.Get());
    if (FAILED(result)) {
        log::info("{}: not available: no commands for it (0x{:08x})", nameOf(resolver),
                  static_cast<unsigned int>(result));
        return false;
    }
    inputs_ = State::working;
    return true;
}

// What DLSS needs besides: NGX, and the pass that works out each pixel's motion. The log says why when DLSS cannot
// run.
bool FrameSmoothing::beginDlss(ID3D12Device *device) {
    const Uint64 before = sdl_.SDL_GetTicksNS();
    if (!dlss_.start(device, modFolder())) {
        return false;
    }
    constexpr double kNsPerMs = 1e6;
    const double took = static_cast<double>(sdl_.SDL_GetTicksNS() - before) / kNsPerMs;
    if (!beginMotion(device, "dlss")) {
        dlss_.stop();
        return false;
    }
    log::info("dlss: NVIDIA DLSS is ready; it started in {:.0f} ms", took);
    return true;
}

// What AMD's FSR needs besides: its DLLs, and the pass that works out each pixel's motion. The log says why when FSR
// cannot run.
bool FrameSmoothing::beginFsr(ID3D12Device *device) {
    const Uint64 before = sdl_.SDL_GetTicksNS();
    if (!fsr_.start(device, modFolder())) {
        return false;
    }
    if (!beginMotion(device, "fsr")) {
        fsr_.stop();
        return false;
    }
    constexpr double kNsPerMs = 1e6;
    log::info("fsr: AMD FSR is ready; it started in {:.0f} ms",
              static_cast<double>(sdl_.SDL_GetTicksNS() - before) / kNsPerMs);
    return true;
}

// The pass that works out each pixel's motion, made once for DLSS and FSR both.
bool FrameSmoothing::beginMotion(ID3D12Device *device, const char *name) {
    if (motionMade_) {
        return true;
    }
    const HRESULT pass = motionPass_.start(device);
    if (FAILED(pass)) {
        log::info("{}: not available: no motion pass for it (0x{:08x})", name, static_cast<unsigned int>(pass));
        return false;
    }
    motionMade_ = true;
    return true;
}

// What the mod's own pass needs besides: its pipeline. No vendor's software, so on every graphics card.
bool FrameSmoothing::beginTaa(ID3D12Device *device) {
    const HRESULT pass = taa_.start(device);
    if (FAILED(pass)) {
        log::info("taa: not available: no pass for it (0x{:08x})", static_cast<unsigned int>(pass));
        taa_.stop();
        return false;
    }
    log::write("taa: the mod's own smoothing over frames is ready");
    return true;
}

// Logged once; the game goes on and the eyes are shown as the game drew them. What was made stays until stop(): a
// picture smoothed earlier may still be on its way to the headset.
void FrameSmoothing::turnOff(const char *why) {
    log::info("{}: {} not smoothed any more: {}", name(),
              whose_ == SmoothedPictures::eyes ? "the eyes are" : "the Streamer View is", why);
    resolvers_.at(indexOf(mode_.resolver)) = State::off;
}

void FrameSmoothing::missed() {
    constexpr std::size_t kMostMissed = 180;  // eyes: a second at 90 Hz; a change of the scene's size misses a few
    if (runs() && ++missed_ > kMostMissed) {
        turnOff("the game draws without a depth image of the picture's size, or not at the size DLSS enlarges");
    }
}

PictureSize FrameSmoothing::drawnSize(const FrameMode &mode, const PictureSize &shown) {
    if (sized_ && mode == mode_ && shown == shown_) {
        return drawn_;
    }
    mode_ = mode;
    shown_ = shown;
    drawn_ = shown;
    sized_ = true;
    if (mode.resolver == Resolver::taa || mode.upscale == UpscaleMode::native || !runs()) {
        return drawn_;
    }
    const std::optional<PictureSize> best = bestSize(mode, shown);
    const std::optional<PictureSize> drawn = best ? stereo::drawnSize(*best, shown) : std::nullopt;
    if (!drawn) {
        turnOff("no smaller size is named to draw the eyes at");
        return drawn_;
    }
    drawn_ = *drawn;
    log::info("{}: for {}, the game draws each eye at {} x {} pixels, which are enlarged to {} x {}; the named best is "
              "{} x {}",
              name(), nameOf(mode.resolver, mode.upscale), drawn_.width, drawn_.height, shown.width, shown.height,
              best->width, best->height);
    return drawn_;
}

// The size NVIDIA's DLSS names as its best to draw at, or AMD's ratio.
std::optional<PictureSize> FrameSmoothing::bestSize(const FrameMode &mode, const PictureSize &shown) const {
    return mode.resolver == Resolver::fsr ? fsrBestSize(mode.upscale, shown) : dlss_.bestSize(mode.upscale, shown);
}

PixelShift FrameSmoothing::beginFrame(const FrameMode &mode, const PictureSize &shown) {
    frame_++;
    shift_ = shiftOf(frame_, shiftCount(drawnSize(mode, shown), shown));
    return shift_;
}

// What there are textures for: both eyes, or the one picture of the Streamer View.
std::span<FrameSmoothing::Eye> FrameSmoothing::pictures() {
    return std::span(eyes_).first(whose_ == SmoothedPictures::eyes ? eyes_.size() : 1);
}

// SDL keeps each until the commands that use it are done; the mod's own commands hold the resources they use.
void FrameSmoothing::releaseTextures() {
    for (Eye &eye : eyes_) {
        for (SDL_GPUTexture *&texture :
             {std::ref(eye.depth[0]), std::ref(eye.depth[1]), std::ref(eye.smoothed[0]), std::ref(eye.smoothed[1])}) {
            if (texture != nullptr) {
                sdl_.SDL_ReleaseGPUTexture(device_, texture);
                texture = nullptr;
            }
        }
        eye.last.reset();
    }
    smoothedOnce_ = false;
    pictureInfo_ = {};
    shownSize_ = {};
}

// The textures for pictures of this size, shown at that size, made at the first one and again for another, or for
// another way of smoothing: a copy of the depth image and a smoothed picture for each eye, and the image of motion;
// with the mod's own pass two of each for each eye, and no image of motion.
bool FrameSmoothing::prepare(const SDL_GPUTextureCreateInfo &picture, const SDL_GPUTextureCreateInfo &depth,
                             const PictureSize &shown) {
    if (eyes_[0].smoothed[0] != nullptr && pictureInfo_.format == picture.format &&
        pictureInfo_.width == picture.width && pictureInfo_.height == picture.height && shownSize_ == shown &&
        madeFor_ == mode_.resolver) {
        return true;
    }
    // The smoothed picture is written as a compute shader does, which Direct3D 12 lets it do into few formats.
    constexpr SDL_GPUTextureUsageFlags kSmoothedUsage =
        SDL_GPU_TEXTUREUSAGE_SAMPLER | SDL_GPU_TEXTUREUSAGE_COMPUTE_STORAGE_WRITE;
    // Copied into, then read: SDL keeps it as an image without a format of its own, which can be read as a float.
    constexpr SDL_GPUTextureUsageFlags kDepthUsage =
        SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    if (depth.format != kDepthFormat || depth.sample_count != SDL_GPU_SAMPLECOUNT_1) {
        turnOff("the game's depth image is not one 32-bit float for each pixel");
        return false;
    }
    if (!sdl_.SDL_GPUTextureSupportsFormat(device_, picture.format, SDL_GPU_TEXTURETYPE_2D, kSmoothedUsage)) {
        turnOff("a compute shader cannot write a picture of the game's format");
        return false;
    }
    commands_.wait();  // the graphics card is done with the last textures, and with DLSS's history of their size
    releaseTextures();
    pictureInfo_ = picture;
    shownSize_ = shown;
    madeFor_ = mode_.resolver;
    const bool own = mode_.resolver == Resolver::taa;
    const SDL_GPUTextureCreateInfo smoothed = flatTexture(picture.format, shown.width, shown.height, kSmoothedUsage);
    const SDL_GPUTextureCreateInfo copy = flatTexture(kDepthFormat, picture.width, picture.height, kDepthUsage);
    bool made = true;
    for (Eye &eye : pictures()) {
        for (std::size_t i = 0; i < (own ? eye.depth.size() : 1); i++) {
            eye.depth.at(i) = sdl_.SDL_CreateGPUTexture(device_, &copy);
            eye.smoothed.at(i) = sdl_.SDL_CreateGPUTexture(device_, &smoothed);
            made = made && eye.depth.at(i) != nullptr && eye.smoothed.at(i) != nullptr;
        }
    }
    if (!made) {
        turnOff("no textures for it");
        return false;
    }
    const HRESULT fitted =
        own ? S_OK
            : motionPass_.fit(picture.width, picture.height,
                              {textureResource(eyes_[0].depth[0]), textureResource(eyes_[1].depth[0])});
    if (FAILED(fitted)) {
        turnOff("no image for the motion of the pixels");
        return false;
    }
    described_ = false;
    return true;
}

bool FrameSmoothing::keep(SDL_GPUCommandBuffer *commands, std::size_t index, SDL_GPUTexture *depth,
                          const SDL_GPUTextureCreateInfo &picture, const DrawnEye &drawn) {
    if (!runs() || commands == nullptr || depth == nullptr) {
        return false;
    }
    const SDL_GPUTextureCreateInfo &depthInfo = textureInfo(depth);
    // The mod's own pass and DLAA smooth a picture of any size; a mode that enlarges, one of the size it has the game
    // draw at.
    const PictureSize size{.width = picture.width, .height = picture.height};
    const bool enlarges = mode_.resolver != Resolver::taa && mode_.upscale != UpscaleMode::native;
    if (depthInfo.width != picture.width || depthInfo.height != picture.height || (enlarges && size != drawn_)) {
        missed();  // as in the frames of a change of the scene's size
        return false;
    }
    if (!prepare(picture, depthInfo, enlarges ? shown_ : size)) {
        return false;
    }
    Eye &eye = eyes_.at(index);
    SDL_GPUCopyPass *const pass = sdl_.SDL_BeginGPUCopyPass(commands);
    if (pass == nullptr) {
        turnOff("no copy of the game's depth image");
        return false;
    }
    const SDL_GPUTextureLocation from{.texture = depth, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
    const SDL_GPUTextureLocation into{
        .texture = eye.depth.at(turn()), .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
    sdl_.SDL_CopyGPUTextureToTexture(pass, &from, &into, picture.width, picture.height, 1, false);
    sdl_.SDL_EndGPUCopyPass(pass);
    setMotion(eye, drawn, shift_);
    eye.depthScale = static_cast<float>(drawn.frame.depth.scale);
    eye.last = drawn;
    eye.lastFrame = frame_;
    keptIn_.at(index) = frame_;
    missed_ = 0;
    return true;
}

// The constants of this frame's motion pass for an eye, from how it was drawn now and in the frame before; and
// whether there is no such frame: the eye was not drawn in it, the view is of another kind, or the camera jumped.
void FrameSmoothing::setMotion(Eye &eye, const DrawnEye &drawn, const PixelShift &shift) const {
    constexpr double kLongS = 0.25;  // seconds without a picture: a loading screen, or the headset was off
    const bool follows = eye.last && eye.lastFrame + 1 == frame_ && drawn.time - eye.last->time < kLongS &&
                         eye.last->view == drawn.view && eye.last->carried.has_value() == drawn.carried.has_value() &&
                         !isCut(drawn.frame, eye.last->frame);
    const DrawnEye &last = follows ? *eye.last : drawn;  // without a frame before, nothing has moved
    eye.fresh = !follows;
    constexpr double kMsPerS = 1000.0;
    eye.frameMs = follows ? (drawn.time - eye.last->time) * kMsPerS : 0.0;
    eye.motion.still = motionMatrix(drawn.frame, last.frame);
    eye.motion.size = {static_cast<float>(pictureInfo_.width), static_cast<float>(pictureInfo_.height)};
    eye.motion.shift = {static_cast<float>(shift.x), static_cast<float>(shift.y)};
    if (drawn.carried && last.carried) {
        eye.motion.carried = motionMatrix(drawn.frame, last.frame, *drawn.carried, *last.carried);
        eye.motion.carriedDepth = static_cast<float>(depthAt(drawn.frame.depth, drawn.reachM));
    } else {
        eye.motion.carried = eye.motion.still;
        eye.motion.carriedDepth = MotionConstants::kNothing;
    }
}

bool FrameSmoothing::smooth(const std::array<ID3D12Resource *, 2> &pictures, std::array<ID3D12Resource *, 2> &smoothed,
                            xr::GraphicsMarks &marks) {
    if (!runs() || keptIn_[0] != frame_ || keptIn_[1] != frame_ || pictures[0] == nullptr || pictures[1] == nullptr) {
        return false;
    }
    return record(0, eyes_.size(), pictures, smoothed, marks);
}

bool FrameSmoothing::smoothOne(std::size_t eye, ID3D12Resource *picture, ID3D12Resource *&smoothed,
                               xr::GraphicsMarks &marks) {
    if (!runs() || eye >= eyes_.size() || keptIn_.at(eye) != frame_ || picture == nullptr) {
        return false;
    }
    std::array<ID3D12Resource *, 2> pictures{};
    std::array<ID3D12Resource *, 2> results{};
    pictures.at(eye) = picture;
    if (!record(eye, 1, pictures, results, marks)) {
        return false;
    }
    smoothed = results.at(eye);
    return true;
}

// The eyes from first, count of them, smoothed in commands of the mod's own, sent to the queue.
bool FrameSmoothing::record(std::size_t first, std::size_t count, const std::array<ID3D12Resource *, 2> &pictures,
                            std::array<ID3D12Resource *, 2> &smoothed, xr::GraphicsMarks &marks) {
    const bool own = mode_.resolver == Resolver::taa;
    const Uint64 before = described_ ? 0 : sdl_.SDL_GetTicksNS();  // the first call makes DLSS for both eyes
    HRESULT result = S_OK;
    ID3D12GraphicsCommandList *const list = commands_.begin(result);
    if (list == nullptr) {
        turnOff("no command list");
        return false;
    }
    marks.mark(list, whose_ == SmoothedPictures::eyes ? GraphicsMark::smoothingBegin : GraphicsMark::streamerTaaBegin);
    bool recorded = true;
    for (std::size_t index = first; index < first + count && index < eyes_.size(); index++) {
        recorded = recorded && (own ? recordTaa(list, index, pictures.at(index), marks)
                                    : recordUpscale(list, index, pictures.at(index), marks));
        smoothed.at(index) = textureResource(eyes_.at(index).smoothed.at(turn()));
    }
    if (!own) {
        commands_.keep(motionPass_.image());
    }
    // Sent in any case: the list has the images' states as they were.
    if (FAILED(commands_.submit()) || !recorded) {
        turnOff(own ? "the mod's pass or its commands failed" : "the vendor's smoothing or its commands failed");
        return false;
    }
    smoothedOnce_ = true;
    latest_ = turn();
    smoothedIn_ = frame_;
    if (!described_) {
        described_ = true;
        describe(before);
    }
    return true;
}

// In the log, once for each size and mode: what smooths the eyes; with DLSS how long making it took, since `before`,
// and the memory it holds; with the mod's own pass the memory of its textures.
void FrameSmoothing::describe(Uint64 before) {
    constexpr double kBytesPerMb = 1024.0 * 1024.0;
    constexpr double kNsPerMs = 1e6;
    if (mode_.resolver == Resolver::taa) {
        // For each picture two depth copies and two smoothed ones, each of 4 bytes a pixel.
        constexpr double kBytesPerPixel = 2.0 * 4.0 + 2.0 * 4.0;
        log::info("taa: {} {} x {} pixels are smoothed over frames with TAA, the mod's own pass, whose textures hold "
                  "{:.0f} MB of the graphics card's memory",
                  whose_ == SmoothedPictures::eyes ? "each eye's" : "the Streamer View's", pictureInfo_.width,
                  pictureInfo_.height,
                  kBytesPerPixel * static_cast<double>(pictures().size()) * pictureInfo_.width * pictureInfo_.height /
                      kBytesPerMb);
        return;
    }
    const bool amd = mode_.resolver == Resolver::fsr;
    const std::string made =
        std::format("{}{} was made for them in {:.0f} ms and holds {:.0f} MB of the graphics card's memory",
                    amd ? "AMD FSR" : "DLSS", amd ? std::format(" ({})", fsr_.version()) : std::string(),
                    static_cast<double>(sdl_.SDL_GetTicksNS() - before) / kNsPerMs,
                    static_cast<double>(amd ? fsr_.memory() : dlss_.memory()) / kBytesPerMb);
    if (mode_.upscale == UpscaleMode::native) {
        log::info("{}: each eye's {} x {} pixels are smoothed over frames with {}; {}", name(), pictureInfo_.width,
                  pictureInfo_.height, nameOf(mode_.resolver, mode_.upscale), made);
    } else {
        log::info("{}: each eye's {} x {} pixels are enlarged to {} x {} and smoothed over frames with {}, with "
                  "{} shifts of the picture; {}",
                  name(), pictureInfo_.width, pictureInfo_.height, shownSize_.width, shownSize_.height,
                  nameOf(mode_.resolver, mode_.upscale), shiftCount(drawn_, shownSize_), made);
    }
}

// The marks of time in the list: the Streamer View has no motion pass, and one mark of its own.
void FrameSmoothing::markMotion(xr::GraphicsMarks &marks, ID3D12GraphicsCommandList *list, std::size_t index) const {
    if (whose_ == SmoothedPictures::eyes) {
        marks.mark(list, index == 0 ? GraphicsMark::leftMotion : GraphicsMark::rightMotion);
    }
}

void FrameSmoothing::markSmoothed(xr::GraphicsMarks &marks, ID3D12GraphicsCommandList *list, std::size_t index) const {
    const GraphicsMark ofEye = index == 0 ? GraphicsMark::leftSmoothed : GraphicsMark::rightSmoothed;
    marks.mark(list, whose_ == SmoothedPictures::eyes ? ofEye : GraphicsMark::streamerTaa);
}

// One eye in the list: its picture and depth to where a compute shader reads them, its smoothed picture to where
// one writes it, the motion of its pixels, DLSS or FSR, and the images back to the state SDL and the headset's copy
// expect.
bool FrameSmoothing::recordUpscale(ID3D12GraphicsCommandList *list, std::size_t index, ID3D12Resource *picture,
                                   xr::GraphicsMarks &marks) {
    constexpr D3D12_RESOURCE_STATES kResting = D3D12_RESOURCE_STATE_ALL_SHADER_RESOURCE;
    constexpr D3D12_RESOURCE_STATES kRead = D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;
    constexpr D3D12_RESOURCE_STATES kWritten = D3D12_RESOURCE_STATE_UNORDERED_ACCESS;
    const Eye &eye = eyes_.at(index);
    ID3D12Resource *const depth = textureResource(eye.depth[0]);
    ID3D12Resource *const smoothed = textureResource(eye.smoothed[0]);
    commands_.keep(picture);
    commands_.keep(depth);
    commands_.keep(smoothed);
    const std::array before = {xr::transition(picture, kResting, kRead), xr::transition(depth, kResting, kRead),
                               xr::transition(smoothed, kResting, kWritten)};
    const std::array after = {xr::transition(picture, kRead, kResting), xr::transition(depth, kRead, kResting),
                              xr::transition(smoothed, kWritten, kResting)};
    list->ResourceBarrier(static_cast<UINT>(before.size()), before.data());
    motionPass_.record(list, index, eye.motion);
    markMotion(marks, list, index);
    UpscalePicture upscaled{.picture = picture,
                            .depth = depth,
                            .motion = motionPass_.image(),
                            .smoothed = smoothed,
                            .mode = mode_.upscale,
                            .drawn = {.width = pictureInfo_.width, .height = pictureInfo_.height},
                            .shown = shownSize_,
                            .shift = shift_,
                            .fresh = eye.fresh,
                            .frameMs = eye.frameMs};
    if (eye.last) {
        describeCamera(eye.last->frame, upscaled);
    }
    const bool done =
        mode_.resolver == Resolver::fsr ? fsr_.smooth(list, index, upscaled) : dlss_.smooth(list, index, upscaled);
    list->ResourceBarrier(static_cast<UINT>(after.size()), after.data());
    markSmoothed(marks, list, index);
    return done;
}

// One eye in the list, with the mod's own pass: this frame's picture and depth and the last frame's depth and smoothed
// picture are read in the state SDL leaves them in, and only the picture written changes its state, in the pass. The
// last smoothed picture is of use when the eye's camera follows on the frame before and that frame was smoothed.
bool FrameSmoothing::recordTaa(ID3D12GraphicsCommandList *list, std::size_t index, ID3D12Resource *picture,
                               xr::GraphicsMarks &marks) {
    if (!Taa::takes(picture->GetDesc().Format)) {
        log::write("taa: the eye's picture is not of 8 bits for each of four colours");
        return false;
    }
    const Eye &eye = eyes_.at(index);
    const std::size_t now = turn();
    const std::size_t then = 1 - now;
    ID3D12Resource *const smoothed = textureResource(eye.smoothed.at(now));
    ID3D12Resource *const last = textureResource(eye.smoothed.at(then));
    // The depth copies are only released once the graphics card has run every list (prepare(), stop()).
    commands_.keep(picture);
    commands_.keep(smoothed);
    commands_.keep(last);
    const bool follows = !eye.fresh && smoothedOnce_ && smoothedIn_ + 1 == frame_;
    constexpr std::uint64_t kNoiseTurns = 64;  // frames before the rounding's noise repeats
    const TaaConstants constants{.motion = eye.motion,
                                 .history = follows ? 1.0f : 0.0f,
                                 .depthScale = eye.depthScale,
                                 .turn = static_cast<float>(frame_ % kNoiseTurns),
                                 .across = taa::sampleWeights(shift_.x),
                                 .unusedToo = 0.0f,
                                 .down = taa::sampleWeights(shift_.y)};
    // Its parts in the timing are those of DLSS: no motion pass, then the eye's smoothing.
    markMotion(marks, list, index);
    taa_.record(list, frame_, index,
                {.picture = picture,
                 .depth = textureResource(eye.depth.at(now)),
                 .lastDepth = textureResource(eye.depth.at(then)),
                 .last = last,
                 .smoothed = smoothed,
                 .width = pictureInfo_.width,
                 .height = pictureInfo_.height},
                constants);
    markSmoothed(marks, list, index);
    return true;
}

}  // namespace dtvr::stereo
