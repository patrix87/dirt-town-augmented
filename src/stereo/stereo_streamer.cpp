// stereo_streamer.cpp - Spectator View's Streamer View: while the headset is worn, the game as it draws it for a
// monitor, from its own camera and with its own field of view, by one more run of its renderer in each frame.
// The renderer draws into images of an eye's shape, taller than wide, and making them anew twice a frame for a wide
// picture is out of the question. So the run's camera sees as far to the sides as the monitor's picture and further up
// and down (streamerBand), and only the band across the middle that the window shows is drawn: a scissor in each pass
// into an image of the eye's size keeps the graphics card from the rest. The pixels are as wide as high, so the game's
// outlines and its FXAA are as in the flat game.
// On the game's render thread.
#include <algorithm>
#include <utility>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "stereo/eye_textures.h"
#include "stereo/image_redirect.h"
#include "stereo/stereo_view.h"

namespace dtvr::stereo {

// Before the eyes, whose runs draw over what this one leaves in the game's images. call: with the game's own camera,
// also on foot in first person, where it is behind the player, whose figure is then left in: what the game draws of
// its interface marks places by that camera. Nothing of the head is in it, so the picture is as steady as the flat
// game's. Straight into a texture of the mod's own, as the eye drawn first. Costs a run of the renderer (its draws on
// the processor, the band's pixels on the graphics card); with another choice one comparison.
void StereoView::drawStreamer(RenderFunction original, const RenderCall &call) {
    streamer_.drawn = false;
    if (settings_.monitorView != MonitorView::streamer) {
        releaseStreamer();
        return;
    }
    const double aspect = static_cast<double>(sceneImage_.width) / std::max(sceneImage_.height, 1U);
    const StreamerBand band = streamerBand(sceneImage_.width, sceneImage_.height, streamer_.windowShape,
                                           static_cast<double>(call.camera->fovDegrees));
    streamer_.band = band.shown;
    streamer_.scissor = withMargin(band.shown, sceneImage_.width, sceneImage_.height);
    GameCamera camera = *call.camera;
    camera.fovDegrees = static_cast<float>(band.fovDegrees);
    const EyeCamera eye = flatEye(camera, aspect);
    target_ = nullptr;
    sceneDepth_ = nullptr;
    eyeDepth_.reset();
    replacement_.reset();
    pictureScale_ = pictureScale(*call.camera, eye.view);
    replacements_ = 0;
    // The eyes' smoothing over frames is not for this picture, which keeps the game's own FXAA.
    const std::optional<PixelShift> shift = std::exchange(shift_, std::nullopt);
    const SDL_GPUTexture *const expected =
        streamer_.picture != nullptr && isSameTexture(streamer_.made, eyeTextureInfo_) ? finalImage_.load() : nullptr;
    if (expected != nullptr) {
        redirectImage(expected, streamer_.picture);
    }
    eye_ = &eye;
    shadedEye_ = &eye;
    eyeIndex_ = kStreamerPicture;
    flatPicture_ = true;
    streamer_.drawing = true;
    mark(call.commands, GraphicsMark::beforeStreamer);
    original(call.renderer, call.commands, call.world, &eye.camera, call.time, call.commands);
    streamer_.drawing = false;
    flatPicture_ = false;
    eyeIndex_ = 0;
    shadedEye_ = nullptr;
    eye_ = nullptr;
    endImageRedirect();
    shift_ = shift;
    streamer_.drawn = keepStreamer(static_cast<SDL_GPUCommandBuffer *>(call.commands), expected);
    mark(call.commands, GraphicsMark::streamer);
}

// The picture of that run in the mod's texture: there already, when the game's final image was the expected one, else
// copied, as in the first frame and after a change of the picture's size (keepImage has the reasons).
bool StereoView::keepStreamer(SDL_GPUCommandBuffer *commands, const SDL_GPUTexture *drawnInto) {
    if (target_ == nullptr || !canStandIn(textureInfo(target_))) {
        return false;
    }
    if (drawnInto != nullptr && target_ == drawnInto && finalImage_.load() == drawnInto) {
        return true;
    }
    const SDL_GPUTextureCreateInfo wanted = eyeTextureLike(textureInfo(target_));
    if (streamer_.picture == nullptr || !isSameTexture(wanted, streamer_.made)) {
        releaseStreamer();
        streamer_.made = wanted;
        streamer_.picture = sdl_.SDL_CreateGPUTexture(device_, &streamer_.made);
        log::info("streamer view: the game drawn once more in each frame, for the monitor: {} x {} of {} x {} pixels{}",
                  streamer_.band.width, streamer_.band.height, wanted.width, wanted.height,
                  streamer_.picture != nullptr ? "" : "; no texture for it, the monitor shows the dominant eye");
    }
    if (streamer_.picture == nullptr) {
        return false;
    }
    SDL_GPUCopyPass *const pass = sdl_.SDL_BeginGPUCopyPass(commands);
    const SDL_GPUTextureLocation from{.texture = target_, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
    const SDL_GPUTextureLocation into{.texture = streamer_.picture, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
    sdl_.SDL_CopyGPUTextureToTexture(pass, &from, &into, wanted.width, wanted.height, 1, false);
    sdl_.SDL_EndGPUCopyPass(pass);
    return true;
}

// The window's copy, with that picture in the place of the eye's: its band, or what of it has the window's shape in the
// frame in which that changes. The next frame's band is made for this window. False when it was not drawn: the monitor
// then shows the dominant eye, as by default.
bool StereoView::blitStreamer(SDL_GPUBlitInfo &info) {
    if (info.destination.w == 0 || info.destination.h == 0) {
        return false;
    }
    streamer_.windowShape = static_cast<double>(info.destination.w) / info.destination.h;
    if (!streamer_.drawn) {
        return false;
    }
    const PictureRect &band = streamer_.band;
    constexpr EyeView kEven{.position = {}, .orientation = {}, .left = -1.0, .right = 1.0, .up = 1.0, .down = -1.0};
    const PictureRect shown = mirrorCrop(band.width, band.height, info.destination.w, info.destination.h, kEven);
    info.source.texture = streamer_.picture;
    info.source.x = band.x + shown.x;
    info.source.y = band.y + shown.y;
    info.source.w = shown.width;
    info.source.h = shown.height;
    return true;
}

// Not kept while it is not shown: as large as an eye's picture (36 MB for a Valve Index's).
void StereoView::releaseStreamer() {
    if (SDL_GPUTexture *const picture = std::exchange(streamer_.picture, nullptr); picture != nullptr) {
        sdl_.SDL_ReleaseGPUTexture(device_, picture);
    }
    streamer_.drawn = false;
}

}  // namespace dtvr::stereo
