// stereo_streamer.cpp - Spectator View's Streamer View: while the headset is worn, what the player sees as a monitor
// shows it, by one more run of the game's renderer in each frame: from the middle of the head, where it looks and as it
// leans, with the game's own field of view, in the window's shape and at its size.
// The renderer draws into images of an eye's shape and size, and making them anew twice a frame is out of the question.
// So in this run each of them is replaced by a copy of the window's size (src/stereo/sized_images.h): the window gets a
// pixel for each of its own, whatever the headset's resolution, DLSS or FSR have the eyes drawn at. Its edges are
// smoothed as the player chooses for it alone: by the game's FXAA, with SMAA, or over frames with the mod's TAA, which
// has a history of this picture's own.
// On the game's render thread.
#include <algorithm>
#include <utility>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "stereo/image_redirect.h"
#include "stereo/stereo_view.h"

namespace dtvr::stereo {

// Before the eyes, whose runs draw over the mirrors and shadows this one leaves in the game's images. call: with the
// camera the eyes are placed from, so the picture moves as theirs does: with the head, on the same smoothed camera. The
// player's own figure is left out of it as out of theirs. Costs a run of the renderer (its draws on the processor, the
// window's pixels on the graphics card) and its smoothing, SMAA or TAA of as many pixels; with another choice one
// comparison. None before the window has shown a picture, whose size it takes, and none more after a run that could not
// be drawn so.
void StereoView::drawStreamer(RenderFunction original, const RenderCall &call, const xr::EyeViews &views) {
    streamer_.picture = nullptr;
    if (settings_.monitorView != MonitorView::streamer) {
        if (streamer_.held) {
            releaseStreamer();
        }
        streamer_.givenUp = false;
        return;
    }
    if (streamer_.givenUp || !origin_ || streamer_.window.width == 0 || streamer_.window.height == 0) {
        return;
    }
    const ImageSize scene{.width = sceneImage_.width, .height = sceneImage_.height};
    const double shape = static_cast<double>(streamer_.window.width) / streamer_.window.height;
    const double aspect = static_cast<double>(scene.width) / std::max(scene.height, 1U);
    const EyeView head =
        headView(views[0], views[1], static_cast<double>(call.camera->fovDegrees), {.shape = shape, .aspect = aspect});
    const EyeCamera eye = eyeCamera(*call.camera, *origin_, head, aspect);
    figures_.started(placeOf(eye.camera), role_, gameCamera_, followedFigure());
    target_ = nullptr;
    sceneDepth_ = nullptr;
    eyeDepth_.reset();
    replacement_.reset();
    // The game has its outlines' width for the height of its own image.
    pictureScale_ = static_cast<double>(streamer_.window.height) / std::max(scene.height, 1U);
    replacements_ = 0;
    // The eyes' smoothing over frames is not for this picture; with its own, it is shifted by less than a pixel too.
    const std::optional<PixelShift> shift = std::exchange(shift_, std::nullopt);
    const Smoothing smoothing = streamerSmoothing();
    streamer_.smooths = smoothing != Smoothing::off;
    EyeCamera shaded = eye;
    if (smoothing == Smoothing::taa) {
        const PictureSize size{.width = streamer_.window.width, .height = streamer_.window.height};
        shaded.view = shifted(eye.view, streamer_.overFrames.beginFrame({.resolver = Resolver::taa}, size), size.width,
                              size.height);
    }
    streamer_.images.runStarts(scene, streamer_.window);
    streamer_.held = true;
    redirectImages(streamer_.images);
    eye_ = &eye;
    shadedEye_ = &shaded;
    eyeIndex_ = kStreamerPicture;
    streamer_.drawing = true;
    mark(call.commands, GraphicsMark::beforeStreamer);
    runRenderer(original, call, eye.camera);
    mark(call.commands, GraphicsMark::streamer);
    streamer_.drawing = false;
    eyeIndex_ = 0;
    shadedEye_ = nullptr;
    eye_ = nullptr;
    endImageRedirect();
    shift_ = shift;
    keepStreamer(static_cast<SDL_GPUCommandBuffer *>(call.commands), eye);
    mark(call.commands, GraphicsMark::streamerSmoothed);
}

// How this frame's is smoothed: the player's choice, or not at all when that cannot run here, which the log says once.
// What the choice before held is let go.
Smoothing StereoView::streamerSmoothing() {
    const Smoothing chosen = settings_.streamerSmoothing;
    if (std::exchange(streamer_.smoothing, chosen) != chosen) {
        streamer_.edges.release();
        streamer_.overFrames.release();
    }
    const bool runs = chosen == Smoothing::taa ? streamer_.overFrames.works(Resolver::taa) : streamer_.edges.works();
    return runs ? chosen : Smoothing::off;
}

// Whether that run is whole in the copies: where the window takes its picture from in this frame. A frame in which the
// size of the game's images changes is drawn into none, and the monitor then shows the dominant eye, as by default.
void StereoView::keepStreamer(SDL_GPUCommandBuffer *commands, const EyeCamera &eye) {
    if (streamer_.images.failed()) {
        streamer_.givenUp = true;
        releaseStreamer();
        log::write("streamer view: the game's picture cannot be drawn at the window's size; the monitor shows the "
                   "dominant eye");
        return;
    }
    streamer_.picture = streamer_.images.existing(target_);
    if (streamer_.picture != nullptr && streamer_.smooths) {
        smoothStreamer(commands, eye);
    }
    constexpr std::size_t kMostNotes = 10;  // a window dragged larger has another size in each frame
    if (streamer_.picture == nullptr || std::exchange(streamer_.logged, streamer_.window) == streamer_.window ||
        streamer_.notes++ >= kMostNotes) {
        return;
    }
    constexpr double kBytesPerMb = 1024.0 * 1024.0;
    log::info("streamer view: the game drawn once more in each frame, from the head, for the monitor: {} x {} pixels, "
              "into {} copies of its images ({:.0f} MB)",
              streamer_.window.width, streamer_.window.height, streamer_.images.count(),
              static_cast<double>(streamer_.images.bytes()) / kBytesPerMb);
}

// That picture smoothed, in the game's commands: with SMAA at once. With TAA its depth is kept, and once the commands
// are on their way it is mixed with the ones before (mixStreamer): the window, drawn before that, shows the frame
// before's, as it does an eye's. As drawn when that fails, and in TAA's first frame.
void StereoView::smoothStreamer(SDL_GPUCommandBuffer *commands, const EyeCamera &eye) {
    SDL_GPUTexture *const drawn = streamer_.picture;
    if (streamer_.smoothing == Smoothing::smaa) {
        streamer_.picture = streamer_.edges.smooth(commands, drawn, 0);
    } else {
        SDL_GPUTexture *const depth = streamer_.images.existing(sceneDepth_);
        const bool read = (textureInfo(drawn).usage & SDL_GPU_TEXTUREUSAGE_SAMPLER) != 0;
        if (depth == nullptr || !eyeDepth_ || !read) {
            streamer_.overFrames.missed();
            return;
        }
        if (!streamer_.overFrames.keep(commands, 0, depth, textureInfo(drawn), drawnNow(eye))) {
            return;
        }
        streamer_.toMix = textureResource(drawn);
        streamer_.picture = streamer_.overFrames.shown(0);
    }
    if (streamer_.picture == nullptr) {
        streamer_.picture = drawn;
    }
}

// Once the game's commands are on their way: with TAA, this frame's picture mixed with the ones before, for the window
// of the next frame.
void StereoView::mixStreamer() {
    if (ID3D12Resource *mixed = nullptr; streamer_.toMix) {
        streamer_.overFrames.smoothOne(0, streamer_.toMix.Get(), mixed, headset_.marks());
    }
}

void StereoView::releaseStreamer() {
    streamer_.images.release();
    streamer_.edges.release();
    streamer_.overFrames.release();
    streamer_.held = false;
}

// The window's copy, with that picture in the place of the eye's: all of it, a pixel for a pixel; in the frame in which
// the window's size changes what of it has the new shape. The next frame's is made for this window. False when none was
// drawn: the monitor then shows the dominant eye.
bool StereoView::blitStreamer(SDL_GPUBlitInfo &info) {
    if (info.destination.w == 0 || info.destination.h == 0) {
        return false;
    }
    streamer_.window = {.width = info.destination.w, .height = info.destination.h};
    if (streamer_.picture == nullptr) {
        return false;
    }
    const SDL_GPUTextureCreateInfo &picture = textureInfo(streamer_.picture);
    constexpr EyeView kEven{.position = {}, .orientation = {}, .left = -1.0, .right = 1.0, .up = 1.0, .down = -1.0};
    const PictureRect shown = mirrorCrop(picture.width, picture.height, info.destination.w, info.destination.h, kEven);
    info.source.texture = streamer_.picture;
    info.source.x = shown.x;
    info.source.y = shown.y;
    info.source.w = shown.width;
    info.source.h = shown.height;
    return true;
}

}  // namespace dtvr::stereo
