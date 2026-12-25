// run_census.cpp - counting what one run of the game's renderer does, and saying it in the log.
#include "stereo/run_census.h"
#include <algorithm>
#include <format>
#include <string>
#include <windows.h>
#include "mod/game_gpu.h"
#include "mod/log.h"

namespace dtvr::stereo {
namespace {

std::int64_t clockNow() {
    LARGE_INTEGER now{};
    QueryPerformanceCounter(&now);
    return now.QuadPart;
}

ImageSize sizeOf(const SDL_GPUTexture *texture) {
    if (texture == nullptr) {
        return {};
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(texture);
    return {.width = info.width, .height = info.height};
}

std::string_view kindName(PassKind kind) {
    switch (kind) {
        case PassKind::eye:
            return "of the eye";
        case PassKind::mirror:
            return "a camera of its own";
        case PassKind::shared:
            break;
    }
    return "shared";
}

// FNV-1a, 64 bits: what a run's passes look like, to log each kind of run once.
void mix(std::uint64_t &hash, std::uint64_t value) {
    constexpr std::uint64_t kPrime = 1099511628211ULL;
    hash = (hash ^ value) * kPrime;
}

}  // namespace

void RunCensus::runStarts(ImageSize scene) {
    counting_ = true;
    scene_ = scene;
    passCount_ = 0;
    inPass_ = false;
    draws_ = 0;
    eyeImageCount_ = 0;
    otherCount_ = 0;
    slots_ = {};
    sdlEyeTicks_ = 0;
    sdlOtherTicks_ = 0;
    startClock_ = clockNow();
    startTicks_ = __rdtsc();
}

bool RunCensus::isEyeImage(const SDL_GPUTexture *texture) const {
    const auto drawn = std::span(eyeImages_).first(eyeImageCount_);
    return texture != nullptr && std::ranges::find(drawn, texture) != drawn.end();
}

// Drawn by the eye's passes in this run, or of the eye's size.
bool RunCensus::touchesEye(const SDL_GPUTexture *texture) const {
    return texture != nullptr && (isEyeImage(texture) || isEyeSized(sizeOf(texture), scene_));
}

void RunCensus::noteEyeImage(const SDL_GPUTexture *texture) {
    if (texture != nullptr && !isEyeImage(texture) && eyeImageCount_ < eyeImages_.size()) {
        eyeImages_.at(eyeImageCount_++) = texture;
    }
}

void RunCensus::passBegun(std::span<const SDL_GPUColorTargetInfo> targets, const SDL_GPUDepthStencilTargetInfo *depth) {
    if (!counting_) {
        return;
    }
    inPass_ = true;
    draws_ = 0;
    if (passCount_++ >= passes_.size()) {
        return;
    }
    Pass &pass = passes_.at(passCount_ - 1);
    pass = {};
    std::array<ImageSize, kMostTargets> sizes{};
    for (const SDL_GPUColorTargetInfo &target : targets.first(std::min(targets.size(), kMostTargets))) {
        const ImageSize size = sizeOf(target.texture);
        sizes.at(pass.colourCount) = size;
        pass.colours.at(pass.colourCount++) = {
            .size = size,
            .format = target.texture != nullptr ? static_cast<int>(textureInfo(target.texture).format) : 0,
            .load = target.load_op,
            .cycled = target.cycle};
    }
    pass.hasDepth = depth != nullptr && depth->texture != nullptr;
    if (pass.hasDepth) {
        pass.depth = {.size = sizeOf(depth->texture),
                      .format = static_cast<int>(textureInfo(depth->texture).format),
                      .load = depth->load_op,
                      .cycled = depth->cycle};
    }
    pass.kind = passKind(std::span(sizes).first(pass.colourCount),
                         pass.hasDepth ? std::optional(pass.depth.size) : std::nullopt, scene_);
    if (pass.kind == PassKind::eye) {
        for (const SDL_GPUColorTargetInfo &target : targets) {
            noteEyeImage(target.texture);
        }
        noteEyeImage(pass.hasDepth ? depth->texture : nullptr);
    }
}

void RunCensus::passEnded() {
    if (counting_ && inPass_ && passCount_ <= passes_.size() && passCount_ != 0) {
        passes_.at(passCount_ - 1).draws = draws_;
    }
    inPass_ = false;
}

void RunCensus::read(std::span<SDL_GPUTexture *const> textures) {
    if (!counting_) {
        return;
    }
    for (const SDL_GPUTexture *texture : textures) {
        const bool drawn = isEyeImage(texture);
        const bool early = !drawn && texture != nullptr && isEyeSized(sizeOf(texture), scene_);
        if (inPass_ && passCount_ != 0 && passCount_ <= passes_.size()) {
            Pass &pass = passes_.at(passCount_ - 1);
            pass.eyeReads += drawn ? 1 : 0;
            pass.earlyReads += early ? 1 : 0;
        } else if (!inPass_ && otherCount_ != 0 && otherCount_ <= others_.size() &&
                   others_.at(otherCount_ - 1).kind == OtherKind::compute) {
            others_.at(otherCount_ - 1).reads += drawn || early ? 1 : 0;
        }
    }
}

void RunCensus::read(std::span<const SDL_GPUTextureSamplerBinding> bindings) {
    constexpr std::size_t kMostSamplers = 16;  // SDL's, a stage
    std::array<SDL_GPUTexture *, kMostSamplers> textures{};
    const std::size_t count = std::min(bindings.size(), kMostSamplers);
    std::ranges::transform(bindings.first(count), textures.begin(),
                           [](const SDL_GPUTextureSamplerBinding &binding) { return binding.texture; });
    read(std::span(textures).first(count));
}

void RunCensus::addOther(OtherKind kind, const SDL_GPUTexture *from, const SDL_GPUTexture *into) {
    if (!counting_) {
        return;
    }
    if (otherCount_++ >= others_.size()) {
        return;
    }
    others_.at(otherCount_ - 1) = {.kind = kind,
                                   .afterPass = static_cast<std::uint32_t>(passCount_),
                                   .from = sizeOf(from),
                                   .into = sizeOf(into),
                                   .fromEye = touchesEye(from),
                                   .intoEye = touchesEye(into),
                                   .reads = 0};
}

void RunCensus::computeBegun(std::span<const SDL_GPUStorageTextureReadWriteBinding> written) {
    const SDL_GPUTexture *into = nullptr;
    for (const SDL_GPUStorageTextureReadWriteBinding &binding : written) {
        into = into == nullptr || touchesEye(binding.texture) ? binding.texture : into;
    }
    addOther(OtherKind::compute, nullptr, into);
}

void RunCensus::copied(const SDL_GPUTexture *from, const SDL_GPUTexture *into) {
    const OtherKind kind = from == nullptr   ? OtherKind::upload
                           : into == nullptr ? OtherKind::download
                                             : OtherKind::copy;
    addOther(kind, from, into);
}

void RunCensus::blitted(const SDL_GPUTexture *from, const SDL_GPUTexture *into) {
    addOther(OtherKind::blit, from, into);
}

void RunCensus::mipmapped(const SDL_GPUTexture *texture) {
    addOther(OtherKind::mipmaps, nullptr, texture);
}

void RunCensus::pushed(Stage stage, Uint32 slot, Uint32 bytes) {
    if (!counting_ || slot >= kSlots) {
        return;
    }
    Slot &counted = slots_.at(static_cast<std::size_t>(stage)).at(slot);
    const bool inEyePass =
        inPass_ && passCount_ != 0 && passCount_ <= passes_.size() && passes_.at(passCount_ - 1).kind == PassKind::eye;
    (inEyePass ? counted.inEyePasses : counted.elsewhere)++;
    counted.least = counted.least == 0 ? bytes : std::min(counted.least, bytes);
    counted.most = std::max(counted.most, bytes);
    if (inPass_ && passCount_ != 0 && passCount_ <= passes_.size()) {
        passes_.at(passCount_ - 1).pushes++;
    }
}

void RunCensus::inSdl(std::uint64_t ticks) {
    const bool inEyePass =
        inPass_ && passCount_ != 0 && passCount_ <= passes_.size() && passes_.at(passCount_ - 1).kind == PassKind::eye;
    (inEyePass ? sdlEyeTicks_ : sdlOtherTicks_) += ticks;
}

std::uint64_t RunCensus::signature() const {
    constexpr std::uint64_t kBasis = 14695981039346656037ULL;
    std::uint64_t hash = kBasis;
    for (const Pass &pass : std::span(passes_).first(std::min(passCount_, passes_.size()))) {
        mix(hash, static_cast<std::uint64_t>(pass.kind));
        for (const Image &image : std::span(pass.colours).first(pass.colourCount)) {
            mix(hash, (static_cast<std::uint64_t>(image.size.width) << 32U) | image.size.height);
            mix(hash, static_cast<std::uint64_t>(image.format));
        }
        mix(hash,
            pass.hasDepth ? (static_cast<std::uint64_t>(pass.depth.size.width) << 32U) | pass.depth.size.height : 0);
    }
    for (const Other &other : std::span(others_).first(std::min(otherCount_, others_.size()))) {
        mix(hash,
            (static_cast<std::uint64_t>(other.kind) << 2U) | (other.fromEye ? 1U : 0U) | (other.intoEye ? 2U : 0U));
    }
    mix(hash, passCount_);
    return hash;
}

bool RunCensus::isNew(std::uint64_t signature) {
    const auto seen = std::span(seen_).first(seenCount_);
    if (std::ranges::find(seen, signature) != seen.end()) {
        return false;
    }
    seen_.at(seenCount_ % seen_.size()) = signature;
    seenCount_ = std::min(seenCount_ + 1, seen_.size());
    return true;
}

void RunCensus::runEnds(std::string_view name) {
    if (!counting_) {
        return;
    }
    counting_ = false;
    if (logged_ >= kMostLogged || !isNew(signature())) {
        return;
    }
    logged_++;
    report(name);
}

void RunCensus::report(std::string_view name) const {
    constexpr double kMsPerSecond = 1000.0;
    LARGE_INTEGER perSecond{};
    QueryPerformanceFrequency(&perSecond);
    const double runMs = static_cast<double>(clockNow() - startClock_) * kMsPerSecond /
                         static_cast<double>(std::max<LONGLONG>(perSecond.QuadPart, 1));
    const std::uint64_t ticks = __rdtsc() - startTicks_;
    const double perMs = runMs > 0.0 ? static_cast<double>(ticks) / runMs : 1.0;
    const auto eyePasses = std::ranges::count_if(std::span(passes_).first(std::min(passCount_, passes_.size())),
                                                 [](const Pass &pass) { return pass.kind == PassKind::eye; });
    log::info(
        "census: a run of the renderer for {}, {} x {}: {} passes, {} of the eye, {} other operations; {:.3f} ms, "
        "of which {:.3f} ms in SDL's calls in the eye's passes and {:.3f} ms in its other calls (draws, "
        "constants, binds, passes)",
        name, scene_.width, scene_.height, passCount_, eyePasses, otherCount_, runMs,
        static_cast<double>(sdlEyeTicks_) / perMs, static_cast<double>(sdlOtherTicks_) / perMs);
    for (std::size_t i = 0; i < std::min(passCount_, passes_.size()); i++) {
        logPass(i, passes_.at(i));
    }
    logOthers();
    logSlots();
}

void RunCensus::logPass(std::size_t index, const Pass &pass) const {
    const auto describe = [](const Image &image) {
        const std::string_view load = image.load == SDL_GPU_LOADOP_CLEAR  ? "cleared"
                                      : image.load == SDL_GPU_LOADOP_LOAD ? "loaded"
                                                                          : "not kept";
        return std::format("{} x {} format {} ({}{})", image.size.width, image.size.height, image.format, load,
                           image.cycled ? ", cycled" : "");
    };
    std::string colours;
    for (const Image &image : std::span(pass.colours).first(pass.colourCount)) {
        colours += (colours.empty() ? "" : ", ") + describe(image);
    }
    log::info("census: pass {}, {}: colour {}; depth {}; {} draws, {} constants, reads {} of the eye's images drawn in "
              "this run and {} of its size from before",
              index + 1, kindName(pass.kind), colours.empty() ? std::string("none") : colours,
              pass.hasDepth ? describe(pass.depth) : std::string("none"), pass.draws, pass.pushes, pass.eyeReads,
              pass.earlyReads);
}

void RunCensus::logOthers() const {
    constexpr std::array<std::string_view, 6> kNames{"a compute pass", "a copy", "an upload",
                                                     "a download",     "a blit", "mipmaps"};
    for (const Other &other : std::span(others_).first(std::min(otherCount_, others_.size()))) {
        log::info("census: after pass {}, {}: from {} x {}{}, into {} x {}{}{}", other.afterPass,
                  kNames.at(static_cast<std::size_t>(other.kind)), other.from.width, other.from.height,
                  other.fromEye ? " (of the eye)" : "", other.into.width, other.into.height,
                  other.intoEye ? " (of the eye)" : "",
                  other.kind == OtherKind::compute ? std::format(", reads {} of the eye's images", other.reads) : "");
    }
}

void RunCensus::logSlots() const {
    constexpr std::array<std::string_view, kStages> kStageNames{"vertex", "fragment", "compute"};
    for (std::size_t stage = 0; stage < kStages; stage++) {
        for (std::size_t slot = 0; slot < kSlots; slot++) {
            const Slot &counted = slots_.at(stage).at(slot);
            if (counted.inEyePasses + counted.elsewhere != 0) {
                log::info("census: {} constants, slot {}: {} in the eye's passes, {} elsewhere, {} to {} bytes",
                          kStageNames.at(stage), slot, counted.inEyePasses, counted.elsewhere, counted.least,
                          counted.most);
            }
        }
    }
}

}  // namespace dtvr::stereo
