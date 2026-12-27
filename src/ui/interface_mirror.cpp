// interface_mirror.cpp - the picture of the game's interface, the cursor's picture, and their panels in the room.
#include "ui/interface_mirror.h"
#include <algorithm>
#include <optional>
#include "mod/game_gpu.h"
#include "mod/log.h"
#include "ui/cursor_image.h"
#include "ui/panel_layout.h"

namespace dtvr::ui {
namespace {

struct Pointer {
    double fromLeft = 0.0;  // 0 to 1
    double fromTop = 0.0;
};

// The mouse in the window, while the game shows a cursor. In play it hides it, and takes the mouse's movement only.
std::optional<Pointer> pointerIn(SDL_Window *window, const SdlTable &sdl) {
    int width = 0;
    int height = 0;
    if (!sdl.SDL_CursorVisible() || sdl.SDL_GetWindowRelativeMouseMode(window) ||
        !sdl.SDL_GetWindowSize(window, &width, &height) || width <= 0 || height <= 0) {
        return std::nullopt;
    }
    float x = 0.0f;
    float y = 0.0f;
    sdl.SDL_GetMouseState(&x, &y);
    const Pointer pointer{.fromLeft = static_cast<double>(x) / width, .fromTop = static_cast<double>(y) / height};
    const auto inWindow = [](double place) {
        return place >= 0.0 && place <= 1.0;
    };
    return inWindow(pointer.fromLeft) && inWindow(pointer.fromTop) ? std::optional(pointer) : std::nullopt;
}

// SDL leaves a texture that can be sampled in the ALL_SHADER_RESOURCE state, which the headset expects.
SDL_GPUTextureCreateInfo textureFor(SDL_GPUTextureFormat format, SDL_GPUTextureUsageFlags usage, Uint32 width,
                                    Uint32 height) {
    SDL_GPUTextureCreateInfo info{};
    info.type = SDL_GPU_TEXTURETYPE_2D;
    info.format = format;
    info.usage = usage | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = width;
    info.height = height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return info;
}

}  // namespace

void InterfaceMirror::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    sdl_ = sdl;
    thread_ = sdl_.SDL_GetCurrentThreadID();
    device_ = device;
}

void InterfaceMirror::stop() {
    if (device_ == nullptr) {
        return;
    }
    dropFrame();
    sdl_.SDL_ReleaseGPUTexture(device_, picture_);
    sdl_.SDL_ReleaseGPUTexture(device_, copy_);
    sdl_.SDL_ReleaseGPUTexture(device_, cursor_);
    picture_ = nullptr;
    copy_ = nullptr;
    cursor_ = nullptr;
    device_ = nullptr;
}

bool InterfaceMirror::onRenderThread() const {
    return device_ != nullptr && sdl_.SDL_GetCurrentThreadID() == thread_;
}

void InterfaceMirror::beginFrame(bool wanted) {
    dropFrame();
    wanted_ = wanted && !failed_;
}

void InterfaceMirror::dropFrame() {
    if (pass_ != nullptr) {
        sdl_.SDL_EndGPURenderPass(pass_);
    }
    if (commands_ != nullptr) {
        sdl_.SDL_CancelGPUCommandBuffer(commands_);  // the game never submitted its own
    }
    pass_ = nullptr;
    gamePass_ = nullptr;
    commands_ = nullptr;
    gameCommands_ = nullptr;
    windowImage_ = nullptr;
    window_ = nullptr;
    submitted_ = false;
}

void InterfaceMirror::windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image) {
    if (wanted_ && onRenderThread()) {
        gameCommands_ = commands;
        window_ = window;
        windowImage_ = image;  // nullptr while the window is minimised
    }
}

void InterfaceMirror::passStarted(SDL_GPURenderPass *gamePass, std::span<const SDL_GPUColorTargetInfo> targets,
                                  bool depth) {
    if (windowImage_ == nullptr || gamePass == nullptr || depth || targets.size() != 1 ||
        targets[0].texture != windowImage_ || !onRenderThread()) {
        return;
    }
    const bool first = commands_ == nullptr;
    if (first && !prepare(textureInfo(windowImage_))) {
        return;
    }
    if (first && marks_ != nullptr) {
        // The game's interface begins here in its commands; the mod's copy of it once those are done.
        marks_->mark(commandList(gameCommands_, device_), GraphicsMark::beforeInterface);
        marks_->mark(commandList(commands_, device_), GraphicsMark::panelBegin);
    }
    SDL_GPUColorTargetInfo target{};
    target.texture = picture_;
    target.load_op = first ? SDL_GPU_LOADOP_CLEAR : SDL_GPU_LOADOP_LOAD;
    target.store_op = SDL_GPU_STOREOP_STORE;
    target.clear_color = {0.0f, 0.0f, 0.0f, 0.0f};
    pass_ = sdl_.SDL_BeginGPURenderPass(commands_, &target, 1, nullptr);
    gamePass_ = pass_ != nullptr ? gamePass : nullptr;
}

void InterfaceMirror::passEnded(const SDL_GPURenderPass *gamePass) {
    if (SDL_GPURenderPass *pass = copyOf(gamePass); pass != nullptr) {
        sdl_.SDL_EndGPURenderPass(pass);
        pass_ = nullptr;
        gamePass_ = nullptr;
    }
}

SDL_GPURenderPass *InterfaceMirror::copyOf(const SDL_GPURenderPass *gamePass) const {
    return gamePass != nullptr && gamePass == gamePass_ && onRenderThread() ? pass_ : nullptr;
}

SDL_GPUCommandBuffer *InterfaceMirror::copyOf(const SDL_GPUCommandBuffer *gameCommands) const {
    return pass_ != nullptr && gameCommands == gameCommands_ && onRenderThread() ? commands_ : nullptr;
}

// After the game's: those also bring the vertices and textures of its interface to the graphics card.
void InterfaceMirror::submitted(const SDL_GPUCommandBuffer *gameCommands) {
    if (commands_ == nullptr || gameCommands != gameCommands_ || !onRenderThread()) {
        return;
    }
    if (redFirst_) {
        copyRedFirst();
    }
    if (marks_ != nullptr) {
        marks_->mark(commandList(commands_, device_), GraphicsMark::panel);
    }
    submitted_ = sdl_.SDL_SubmitGPUCommandBuffer(commands_);
    commands_ = nullptr;
    windowImage_ = nullptr;
}

// The picture into one of the headset's own order of colours, in the same commands, where the window's is another.
void InterfaceMirror::copyRedFirst() {
    if (pictureInfo_.format != SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM &&
        pictureInfo_.format != SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM_SRGB) {
        return;
    }
    if (copy_ == nullptr) {
        // The same kind of format, so that the bytes stay what the game wrote: linear or not, both ways alike.
        const SDL_GPUTextureCreateInfo info = textureFor(
            pictureInfo_.format == SDL_GPU_TEXTUREFORMAT_B8G8R8A8_UNORM ? SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM
                                                                        : SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM_SRGB,
            SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, pictureInfo_.width, pictureInfo_.height);
        copy_ = sdl_.SDL_CreateGPUTexture(device_, &info);
        if (copy_ == nullptr) {
            log::info("interface: no picture with red first for the headset ({})", sdl_.SDL_GetError());
            failed_ = true;
            return;
        }
        log::write("interface: the headset takes no pictures with blue first, as the window's: the panel's is copied");
    }
    SDL_GPUBlitInfo blit{};
    blit.source.texture = picture_;
    blit.source.w = pictureInfo_.width;
    blit.source.h = pictureInfo_.height;
    blit.destination.texture = copy_;
    blit.destination.w = pictureInfo_.width;
    blit.destination.h = pictureInfo_.height;
    blit.load_op = SDL_GPU_LOADOP_DONT_CARE;
    blit.filter = SDL_GPU_FILTER_NEAREST;
    sdl_.SDL_BlitGPUTexture(commands_, &blit);
}

// Our commands for this frame, and the pictures to draw.
bool InterfaceMirror::prepare(const SDL_GPUTextureCreateInfo &window) {
    commands_ = sdl_.SDL_AcquireGPUCommandBuffer(device_);
    if (commands_ != nullptr && isPicture(window) && preparePicture(window) && prepareCursor()) {
        return true;
    }
    log::info("interface: no picture of {} x {}, format {}, for the headset ({})", window.width, window.height,
              static_cast<int>(window.format), sdl_.SDL_GetError());
    failed_ = true;
    beginFrame(false);
    return false;
}

bool InterfaceMirror::preparePicture(const SDL_GPUTextureCreateInfo &window) {
    if (picture_ != nullptr && window.width == pictureInfo_.width && window.height == pictureInfo_.height &&
        window.format == pictureInfo_.format) {
        return true;
    }
    sdl_.SDL_ReleaseGPUTexture(device_, picture_);
    sdl_.SDL_ReleaseGPUTexture(device_, copy_);
    copy_ = nullptr;
    pictureInfo_ = textureFor(window.format, SDL_GPU_TEXTUREUSAGE_COLOR_TARGET, window.width, window.height);
    picture_ = sdl_.SDL_CreateGPUTexture(device_, &pictureInfo_);
    if (picture_ != nullptr) {
        log::info("interface: {} x {} pixels", window.width, window.height);
    }
    return picture_ != nullptr;
}

// Once: the cursor's picture never changes. Its upload is part of this frame's commands.
bool InterfaceMirror::prepareCursor() {
    if (cursor_ != nullptr) {
        return true;
    }
    const CursorImage image = cursorImage();
    const SDL_GPUTextureCreateInfo info =
        textureFor(SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM, 0, kCursorPixels, kCursorPixels);
    const SDL_GPUTransferBufferCreateInfo memory{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = static_cast<Uint32>(image.size()), .props = 0};
    SDL_GPUTransferBuffer *buffer = sdl_.SDL_CreateGPUTransferBuffer(device_, &memory);
    void *bytes = buffer != nullptr ? sdl_.SDL_MapGPUTransferBuffer(device_, buffer, false) : nullptr;
    if (bytes != nullptr) {
        std::ranges::copy(image, static_cast<std::uint8_t *>(bytes));
        sdl_.SDL_UnmapGPUTransferBuffer(device_, buffer);
        cursor_ = sdl_.SDL_CreateGPUTexture(device_, &info);
    }
    if (cursor_ != nullptr) {
        SDL_GPUCopyPass *pass = sdl_.SDL_BeginGPUCopyPass(commands_);
        const SDL_GPUTextureTransferInfo from{
            .transfer_buffer = buffer, .offset = 0, .pixels_per_row = kCursorPixels, .rows_per_layer = kCursorPixels};
        SDL_GPUTextureRegion into{};
        into.texture = cursor_;
        into.w = kCursorPixels;
        into.h = kCursorPixels;
        into.d = 1;
        sdl_.SDL_UploadToGPUTexture(pass, &from, &into, false);
        sdl_.SDL_EndGPUCopyPass(pass);
    }
    sdl_.SDL_ReleaseGPUTransferBuffer(device_, buffer);
    return cursor_ != nullptr;
}

std::span<const xr::PanelImage> InterfaceMirror::panels(const TrackingOrigin &origin) {
    if (!submitted_ || failed_) {
        return {};
    }
    const SDL_GPUTexture *const shown = redFirst_ && copy_ != nullptr ? copy_ : picture_;
    const Panel panel = interfacePanel(origin, static_cast<double>(pictureInfo_.width) / pictureInfo_.height);
    panels_[0] = {.image = textureResource(shown), .panel = panel, .unchanged = false, .onHead = false};
    panels_[1] = {};
    const std::optional<Pointer> pointer = pointerIn(window_, sdl_);
    if (!pointer) {
        return panels_;
    }
    if (!cursorShown_) {
        cursorShown_ = true;
        log::write("interface: the cursor is shown");
    }
    panels_[1] = {.image = textureResource(cursor_),
                  .panel = cursorPanel(panel, pointer->fromLeft, pointer->fromTop),
                  .unchanged = true,
                  .onHead = false};
    return panels_;
}

}  // namespace dtvr::ui
