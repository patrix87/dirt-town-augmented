// performance_view.cpp - the performance view's Dear ImGui context, its frames, and where it is drawn.
#include "menu/performance_view.h"
#include <algorithm>
#include <cmath>
#include <utility>
#include "mod/log.h"
#include "settings_ui/style.h"
#include "ui/panel_layout.h"

namespace dtvr::menu {
namespace {

constexpr double kShortestFrame = 1.0 / 1000.0;  // seconds, for Dear ImGui's time between frames
constexpr double kMsPerSecond = 1000.0;
constexpr double kLinesEveryMs = 250.0;  // its words made again four times a second: read, not flickering
constexpr float kScaleStep = 0.01f;      // a change of the layout's scale smaller than this keeps the look as it is
// In the headset the layout is drawn 1.4 times as large as at 100 %: 616 x 350 pixels on a panel 0.4 m wide at 1 m
// (src/ui/panel_layout.cpp), 27 pixels a degree, finer than the headsets' displays, so its small letters stay sharp.
constexpr double kHeadsetScale = 1.4;

}  // namespace

void PerformanceView::ContextEnd::operator()(ImGuiContext *context) const {
    ImGui::DestroyContext(context);
}

void PerformanceView::start(SDL_GPUDevice *device, const SdlTable &sdl) {
    device_ = device;
    sdl_ = sdl;
    drawing_.start(device, sdl, "performance view");
}

void PerformanceView::stop() {
    hide();
    for (SDL_GPUTexture *&picture : pictures_) {
        if (picture != nullptr) {
            sdl_.SDL_ReleaseGPUTexture(device_, picture);
            picture = nullptr;
        }
    }
    if (context_) {
        ImGui::SetCurrentContext(context_.get());
        drawing_.stop();
        context_.reset();
    }
    device_ = nullptr;
    window_ = nullptr;
    windowImage_ = nullptr;
}

// Its own Dear ImGui context, apart from the game's and the menu's: it takes no input, and its frames are made in
// every frame of the game, which the menu's are not.
bool PerformanceView::makeContext() {
    if (context_) {
        return true;
    }
    context_.reset(ImGui::CreateContext());
    if (!context_) {
        return false;
    }
    ImGui::SetCurrentContext(context_.get());
    MenuDrawing::prepareContext();
    settings_ui::addFont();
    log::write("performance view: its Dear ImGui context is made, apart from the game's and the menu's");
    return true;
}

bool PerformanceView::show(const Texts &texts) {
    if (device_ == nullptr || failed_ || shown_) {
        return shown_;
    }
    if (!makeContext()) {
        failed_ = true;
        log::write("performance view: Dear ImGui's context could not be made; no performance view");
        return false;
    }
    texts_ = texts;
    lines_ = {};
    linesAt_ = 0.0;
    lastFrame_ = 0.0;
    scale_ = 0.0f;  // the look set again for the size of this frame
    shown_ = true;
    log::write("performance view: shown");
    return true;
}

void PerformanceView::showLegend() {
    if (shown_ && !legend_) {
        legend_ = true;
        log::write("performance view: its legend is shown");
    }
}

void PerformanceView::hide() {
    if (shown_) {
        log::write("performance view: hidden");
    }
    shown_ = false;
    legend_ = false;
    made_ = false;
    pictureDrawn_ = false;
    windowImage_ = nullptr;
}

void PerformanceView::windowAcquired(SDL_GPUCommandBuffer *commands, SDL_Window *window, SDL_GPUTexture *image,
                                     Uint32 width, Uint32 height) {
    windowCommands_ = commands;
    window_ = window;
    windowImage_ = width != 0 && height != 0 ? image : nullptr;
    windowWidth_ = width;
    windowHeight_ = height;
}

double PerformanceView::monitorHz() const {
    if (window_ == nullptr) {
        return 0.0;
    }
    const SDL_DisplayMode *const mode = sdl_.SDL_GetCurrentDisplayMode(sdl_.SDL_GetDisplayForWindow(window_));
    return mode != nullptr ? static_cast<double>(mode->refresh_rate) : 0.0;
}

// The view's picture of so many pixels high without the legend: its layout scaled to it, and the legend added under it.
void PerformanceView::fitTo(double height) {
    const auto scale = static_cast<float>(height / kPerformanceHeight);
    if (std::abs(scale - scale_) >= kScaleStep) {
        setPerformanceLook(scale);
        scale_ = scale;
    }
    width_ = std::round(height * kPerformanceAspect);
    height_ = std::round(height * growth());
}

void PerformanceView::frame(const PerformanceStats &stats, bool inHeadset, double nowMs) {
    made_ = false;
    pictureDrawn_ = false;
    if (!shown_ || !context_ || (!inHeadset && (windowWidth_ == 0 || windowHeight_ == 0))) {
        return;  // the window's size is known from the frame after it shows
    }
    ImGui::SetCurrentContext(context_.get());
    inHeadset_ = inHeadset;
    if (inHeadset) {
        fitTo(std::round(kPerformanceHeight * kHeadsetScale));
    } else {
        fitTo(std::max(ui::windowPerformancePlace(windowWidth_, windowHeight_, kPerformanceAspect, 1.0).height, 1.0));
    }
    if (lines_.empty || nowMs - linesAt_ >= kLinesEveryMs) {
        lines_ = performanceLines(stats, texts_);
        linesAt_ = nowMs;
    }
    ImGuiIO &input = ImGui::GetIO();
    input.DisplaySize = {static_cast<float>(width_), static_cast<float>(height_)};
    const double seconds = (nowMs - lastFrame_) / kMsPerSecond;
    input.DeltaTime = static_cast<float>(lastFrame_ > 0.0 ? std::max(seconds, kShortestFrame) : kShortestFrame);
    lastFrame_ = nowMs;
    ImGui::NewFrame();
    static_cast<void>(
        drawPerformanceWindow(lines_, stats, legend_ ? &texts_ : nullptr));  // the tests check that it fits
    ImGui::Render();
    made_ = true;
}

void PerformanceView::drawOnWindow(SDL_GPUCommandBuffer *commands) {
    SDL_GPUTexture *const image = std::exchange(windowImage_, nullptr);  // once a frame
    if (!made_ || image == nullptr || commands != windowCommands_ || !context_) {
        return;
    }
    ImGui::SetCurrentContext(context_.get());
    ImDrawData *const data = ImGui::GetDrawData();
    if (data == nullptr) {
        return;
    }
    // In the headset the picture's triangles, sent for it this frame, are drawn again at the window's top, scaled
    // to it.
    const ui::WindowRect place = ui::windowPerformancePlace(windowWidth_, windowHeight_, kPerformanceAspect, growth());
    drawing_.draw(commands, *data,
                  {.image = image,
                   .format = sdl_.SDL_GetGPUSwapchainTextureFormat(device_, window_),
                   .x = static_cast<float>(place.x),
                   .y = static_cast<float>(place.y),
                   .width = static_cast<float>(place.width),
                   .height = static_cast<float>(place.height),
                   .clear = false},
                  !inHeadset_);
}

void PerformanceView::drawPicture(SDL_GPUCommandBuffer *commands) {
    if (!made_ || !inHeadset_ || !context_) {
        return;
    }
    ImGui::SetCurrentContext(context_.get());
    ImDrawData *const data = ImGui::GetDrawData();
    if (data == nullptr) {
        return;
    }
    const auto width = static_cast<Uint32>(width_);
    const auto height = static_cast<Uint32>(height_);
    SDL_GPUTexture *&picture = pictures_.at(legend_ ? 1 : 0);
    if (picture == nullptr) {
        SDL_GPUTextureCreateInfo info{};
        info.type = SDL_GPU_TEXTURETYPE_2D;
        info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
        // To be sampled: SDL then leaves it in the ALL_SHADER_RESOURCE state the headset expects, after each use.
        info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
        info.width = width;
        info.height = height;
        info.layer_count_or_depth = 1;
        info.num_levels = 1;
        picture = sdl_.SDL_CreateGPUTexture(device_, &info);
        if (picture == nullptr) {
            failed_ = true;
            hide();
            log::info("performance view: no picture for the headset ({}); no performance view", sdl_.SDL_GetError());
            return;
        }
        log::info("performance view: drawn into a picture of {} x {} pixels for the headset", width, height);
    }
    pictureDrawn_ = drawing_.draw(commands, *data,
                                  {.image = picture,
                                   .format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM,
                                   .x = 0.0f,
                                   .y = 0.0f,
                                   .width = static_cast<float>(width),
                                   .height = static_cast<float>(height),
                                   .clear = true},
                                  true);
}

}  // namespace dtvr::menu
