// menu_drawing.h - Dear ImGui's draw data of the mod's settings menu, or of its performance view, drawn with the game's
// graphics device through SDL's own functions: the textures Dear ImGui asks for (its letters' atlas), the triangles,
// one render pass. A renderer of the mod's own, as Dear ImGui's SDL_GPU backend calls SDL's exports, which the mod
// never links. Everything runs on the game's render thread; nothing is made before the first draw.
#pragma once
#include <array>
#include <cstdint>
#include <imgui.h>
#include "mod/sdl_table.h"

namespace dtvr::menu {

// Where the menu is drawn: an image, a part of it in its pixels, and whether what it has is kept under the menu.
struct MenuTarget {
    SDL_GPUTexture *image = nullptr;
    SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
    float x = 0.0f;
    float y = 0.0f;
    float width = 0.0f;
    float height = 0.0f;
    bool clear = false;  // cleared to transparent first: the menu's own picture; else over the game's window
};

class MenuDrawing {
  public:
    // The current Dear ImGui context set up to be drawn by this renderer: no files of its own (imgui.ini), the
    // textures made as Dear ImGui asks (its letters' atlas), large lists of triangles.
    static void prepareContext();

    // With SDL's own functions, without any hooks. name: what it draws, in the log.
    void start(SDL_GPUDevice *device, const SdlTable &sdl, const char *name);

    // Everything made, given back; the textures Dear ImGui knows of are forgotten in its current context.
    void stop();

    // Draws the current context's draw data, made by ImGui::Render, in these commands: its textures' changes and its
    // triangles in a copy pass, then one render pass into the target. fresh: new draw data; else the triangles sent
    // last are drawn again, without a copy pass. Whether it was drawn; on a failure it logs once, and draws nothing
    // from then on.
    bool draw(SDL_GPUCommandBuffer *commands, ImDrawData &data, const MenuTarget &target, bool fresh);

  private:
    bool send(SDL_GPUCommandBuffer *commands, ImDrawData &data);
    bool updateTexture(SDL_GPUCopyPass *pass, ImTextureData &texture);
    bool upload(SDL_GPUCopyPass *pass, const ImDrawData &data);
    bool fit(SDL_GPUBuffer *&buffer, std::uint32_t &size, std::uint32_t wanted, SDL_GPUBufferUsageFlags usage);
    bool prepare(SDL_GPUTextureFormat format);
    SDL_GPUGraphicsPipeline *createPipeline(SDL_GPUTextureFormat format);
    void render(SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const ImDrawData &data,
                const MenuTarget &target);
    void turnOff(const char *why);

    SDL_GPUDevice *device_ = nullptr;
    SdlTable sdl_;
    const char *name_ = "menu";
    SDL_GPUSampler *sampler_ = nullptr;

    // A pipeline for each format drawn into: the window's, and the menu's own picture in the headset.
    struct Pipeline {
        SDL_GPUTextureFormat format = SDL_GPU_TEXTUREFORMAT_INVALID;
        SDL_GPUGraphicsPipeline *pipeline = nullptr;
    };

    std::array<Pipeline, 2> pipelines_{};
    SDL_GPUBuffer *vertices_ = nullptr;
    SDL_GPUBuffer *indices_ = nullptr;
    SDL_GPUTransferBuffer *transfer_ = nullptr;
    std::uint32_t verticesSize_ = 0;  // bytes
    std::uint32_t indicesSize_ = 0;
    std::uint32_t transferSize_ = 0;
    bool off_ = false;  // logged; no menu
};

}  // namespace dtvr::menu
