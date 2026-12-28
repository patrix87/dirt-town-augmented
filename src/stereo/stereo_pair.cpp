// stereo_pair.cpp - both eyes from one run of the game's renderer (Eye Drawing: One Run): the run for the dominant eye
// from the camera between the eyes, each pass of the eye played again for the other eye as it ends
// (src/stereo/pass_replay.h), and both pictures kept as two runs keep them. A run that cannot be played again draws the
// other eye in a run of its own, as Same Camera.
// On the game's render thread.
#include <format>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "stereo/stereo_view.h"

namespace dtvr::stereo {

// Whether this frame draws both eyes from one run: with the setting, for a headset whose eyes one camera can see all of
// (pairFits), but for a while after a run that could not be played again, which would most likely not be the last. Once
// the setting is changed, the twins are released.
bool StereoView::playsOneRun() {
    if (settings_.eyeDrawing != EyeDrawing::oneRun || !drawsPaired_) {
        pairPause_ = 0;
        if (std::exchange(pairTwinsHeld_, false)) {
            replay_.releaseTwins();  // some 250 MB in the game: not kept for nothing
            log::write("one run: its copies of the game's images are released (Eye Drawing changed)");
        }
        return false;
    }
    if (pairPause_ > 0) {
        pairPause_--;
        return false;
    }
    pairTwinsHeld_ = true;
    return true;
}

// One run of the renderer for the dominant eye, from the camera between the eyes; the other eye's passes played again
// as each ends, into its copies of the game's images, the final one the mod's own eye texture. The marks of time:
// the run with both eyes as the first eye's part, the last eye's none. Then both pictures kept, the other eye first, as
// two runs draw it first.
std::array<bool, 2> StereoView::drawPair(RenderFunction original, const RenderCall &call,
                                         const std::array<EyeCamera, 2> &eyes) {
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const std::size_t other = 1 - last;
    std::array<EyeCamera, 2> shaded = eyes;
    if (shift_) {
        for (std::size_t i = 0; i < shaded.size(); i++) {
            shaded.at(i).view = shifted(eyes.at(i).view, *shift_, sceneImage_.width, sceneImage_.height);
        }
    }
    const EyeCamera &eye = eyes.at(last);
    figures_.started(placeOf(eye.camera), role_, gameCamera_, followedFigure());
    target_ = nullptr;
    sceneDepth_ = nullptr;
    eyeDepth_.reset();
    replacement_.reset();
    otherReplacement_.reset();
    pictureScale_ = pictureScale(*call.camera, eye.view);
    replacements_ = 0;
    eye_ = &eye;
    shadedEye_ = &shaded.at(last);
    eyeIndex_ = last;
    pairOther_ = {.eye = &eyes.at(other),
                  .shaded = &shaded.at(other),
                  .index = other,
                  .pictureScale = pictureScale(*call.camera, eyes.at(other).view)};
    if (settings_.debug && !shadowWatch_.at(last).complete()) {
        shadowWatch_.at(last).start(
            {.flat = false,
             .fovDegrees = eye.camera.fovDegrees,
             .aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U),
             .farM = eye.camera.farM});
    }
    mark(call.commands, GraphicsMark::beforeFirstEye);
    if (settings_.debug) {
        census_.runStarts({.width = sceneImage_.width, .height = sceneImage_.height});
    }
    const SDL_GPUTexture *const expected = finalImage_.load();
    replay_.runStarts({.width = sceneImage_.width, .height = sceneImage_.height}, expected,
                      expected != nullptr ? eyeTextures_.at(other) : nullptr, settings_.improvedMirrors);
    // Each eye sees the mirrors from its own place, or both from the camera's (PassReplay::playsMirrors).
    const std::array<Vector3, 3> mirrorEyes{eyes[0].drawnFrom, eyes[1].drawnFrom, Vector3{}};
    runRenderer(original, call, eye.camera, mirrorEyes);
    replay_.runEnds();
    census_.runEnds("both eyes, in one run");
    mark(call.commands, GraphicsMark::firstEye);
    eye_ = nullptr;
    shadedEye_ = nullptr;
    pairOther_ = {};
    shadowWatch_.at(last).stop();
    checkFigure();
    std::array<bool, 2> drawn{};
    if (!keepPair(call, eyes, drawn)) {
        // As Same Camera: the dominant eye kept as drawn, the other in a run of its own, its final image the mod's
        // texture, as for the eye drawn first in two runs. After what the game does in its run, which it will most
        // likely do again, One Run is tried again in some seconds; after a change of the picture's size, at once.
        constexpr std::size_t kPauseFrames = 600;
        pairPause_ = replay_.broken() ? kPauseFrames : 0;
        drawn.at(last) = keepEye(static_cast<SDL_GPUCommandBuffer *>(call.commands), last, nullptr, eye);
        drawn.at(other) = drawPicture(original, call, eyes.at(other), other);
    }
    return drawn;
}

// Both pictures of one run: the other eye's from its copy of the game's final image, the dominant eye's from the game's
// own. Whether the run was played again whole; else nothing is kept.
bool StereoView::keepPair(const RenderCall &call, const std::array<EyeCamera, 2> &eyes, std::array<bool, 2> &drawn) {
    const std::size_t last = settings_.rightEyeDominant ? 1 : 0;
    const std::size_t other = 1 - last;
    SDL_GPUTexture *const picture = replay_.broken() || target_ == nullptr ? nullptr : replay_.twinOf(target_);
    if (picture == nullptr) {
        if (!replay_.broken() && !std::exchange(pairUnplayedLogged_, true)) {
            log::info("one run: a frame is drawn as Same Camera: its picture is not in an image of the eye ({} passes "
                      "played again, {} x {})",
                      replay_.replayed(), target_ != nullptr ? textureInfo(target_).width : 0, sceneImage_.width);
        }
        return false;
    }
    auto *const commands = static_cast<SDL_GPUCommandBuffer *>(call.commands);
    drawn.at(other) = keepReplayed(commands, other, picture, replay_.twinOf(sceneDepth_), eyes.at(other));
    mark(commands, GraphicsMark::beforeLastEye);
    mark(commands, GraphicsMark::lastEye);
    drawn.at(last) = keepEye(commands, last, nullptr, eyes.at(last));
    describePair();
    return true;
}

// What One Run plays again, in the log: once the eye's passes, and once the mirrors', the first time they are.
void StereoView::describePair() {
    constexpr double kBytesPerMb = 1024.0 * 1024.0;
    if (!std::exchange(pairDescribed_, true)) {
        log::info("one run: both eyes from one run of the renderer: {} passes of the eye played again for the other, "
                  "into {} copies of the game's images ({:.0f} MB) and the mod's own eye texture",
                  replay_.replayed(), replay_.twins(), static_cast<double>(replay_.twinBytes()) / kBytesPerMb);
    }
    if (replay_.mirrorsReplayed() != 0 && !std::exchange(pairMirrorsDescribed_, true)) {
        log::info(
            "one run: each eye sees the mirrors from its own place: {} passes of the mirrors played again for the "
            "other, into {} copies of their images ({:.1f} MB)",
            replay_.mirrorsReplayed(), replay_.mirrorTwins().count(),
            static_cast<double>(replay_.mirrorTwins().bytes()) / kBytesPerMb);
    }
}

// The other eye's picture, played into picture, the twin of the game's final image: the mod's eye texture, or copied
// into it when the game's final image was not the expected one. Then smoothed and its depth kept, as an eye drawn first
// in two runs, from its own copies of the game's images.
bool StereoView::keepReplayed(SDL_GPUCommandBuffer *commands, std::size_t index, SDL_GPUTexture *picture,
                              SDL_GPUTexture *depth, const EyeCamera &eye) {
    SDL_GPUTexture *const gamePicture = target_;
    SDL_GPUTexture *const gameDepth = sceneDepth_;
    if (!prepareEyeTextures(textureInfo(gamePicture))) {
        return false;
    }
    const double before = timingNow();
    const bool drawn = picture == eyeTextures_.at(index);
    noteFirstEye(drawn);
    if (!drawn) {
        SDL_GPUCopyPass *pass = sdl_.SDL_BeginGPUCopyPass(commands);
        const SDL_GPUTextureLocation from{.texture = picture, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
        const SDL_GPUTextureLocation into{
            .texture = eyeTextures_.at(index), .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
        sdl_.SDL_CopyGPUTextureToTexture(pass, &from, &into, eyeTextureInfo_.width, eyeTextureInfo_.height, 1, false);
        sdl_.SDL_EndGPUCopyPass(pass);
    }
    if (settings_.monitorView == MonitorView::both) {
        hiddenArea_.blacken(commands, eyeTextures_.at(index), index);  // for the monitor, as the dominant eye's
    }
    mark(commands, GraphicsMark::firstEyeCopied);
    // Smoothed and kept from the other eye's own images, as if the game had drawn them.
    target_ = picture;
    sceneDepth_ = depth;
    smoothEye(commands, index);
    mark(commands, GraphicsMark::firstEyeSmoothed);
    keepForFrames(commands, index, eye);
    mark(commands, GraphicsMark::firstEyeDepth);
    target_ = gamePicture;
    sceneDepth_ = gameDepth;
    timed(FrameTimes::Part::eyePasses, before);
    return true;
}

// A block of constants of a pass played again, for the other eye: its view where the game has its own, and in a
// mirror's pass the mirror as that eye sees it.
std::span<const std::byte> StereoView::otherConstants(std::span<const std::byte> given, bool forPixels) {
    const EyeBlock eye{.replacement = otherReplacement_ ? &*otherReplacement_ : nullptr,
                       .picture = Picture::camera,
                       .pictureScale = pairOther_.pictureScale,
                       .counted = false,
                       .camera = pairOther_.eye};
    return shadows_.constants(otherPicture_ ? inMirror(given, forPixels, eye) : eyeBlock(given, forPixels, eye),
                              forPixels);
}

// The other eye's pass begins: what the mod puts into an eye's pass as it begins (passBegun), for that eye.
void StereoView::otherPassBegun(SDL_GPURenderPass *pass, std::span<const SDL_GPUColorTargetInfo> targets,
                                const SDL_GPUDepthStencilTargetInfo *depth) {
    mirrors_.passStarted();  // its view block finds the mirror again, for that eye
    if (depth == nullptr || depth->texture == nullptr) {
        return;
    }
    const SDL_GPUTextureCreateInfo &info = textureInfo(depth->texture);
    if (info.width != sceneImage_.width || info.height != sceneImage_.height) {
        return;
    }
    if (settings_.lensMask) {
        hiddenArea_.draw(pass, pairOther_.index, targets, *depth);
    }
    if (targets.size() > kNormalsTarget && machinesTagged_.load(std::memory_order_relaxed) &&
        ownOutlineShader_.load(std::memory_order_relaxed)) {
        sdl_.SDL_SetGPUBlendConstants(pass, SDL_FColor{kMachineScale, kMachineScale, kMachineScale, 1.0f});
    }
}

}  // namespace dtvr::stereo
