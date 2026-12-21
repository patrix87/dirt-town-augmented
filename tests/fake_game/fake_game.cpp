// fake_game.cpp - a stand-in for Dirt Town: draws with SDL's GPU functions as the game does, with SDL3_DYNAMIC_API
// naming the mod, so the whole mod runs without the game. Its renderer takes a camera and uploads a view block like the
// game's, and paints its picture red or green, after the side of the game's camera it is called for. Late in the game
// the picture gets blue too, and then the game draws it into a new image: the headset must be shown each change.
// Over that it draws yellow wherever its depth test lets it: in the headset, everywhere but in the part the lenses
// hide. In the lower part of the picture the yellow has a thin line and two edges in it (fake_scene.hlsl), for the
// mod's smoothing of edges. Usage: dtvr_fake_game flat|vr|smooth|edges <the mod's log>
//   flat    without an OpenXR runtime: the mod must say so and leave the game alone
//   vr      with the fake headset: each eye must get its own picture, as the game drew it
//   smooth  the same with the mod's setting to smooth edges: the slanted edge of the hidden part, the line and the
//           edge of the ground must be softer, the faint edge in the ground as it was
//   edges   the same with the setting that shows what the smoothing found: the picture dimmed, the edges marked
// With the fake headset, the left eye's last picture is written to fake_game_<mode>.png in the current folder, to
// look at.
// Exit code 77: no Direct3D 12 here, nothing tested.
#include <algorithm>
#include <array>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <numbers>
#include <string>
#include <string_view>
#include <vector>
#include <windows.h>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <backends/imgui_impl_sdlgpu3.h>
#include "fake_game/fake_scene_shaders.h"
#include "fake_headset/fake_headset.h"
#include "stereo/game_camera.h"

namespace {

using dtvr::stereo::GameCamera;

constexpr int kSkipped = 77;
constexpr int kFrames = 400;      // the mod watches candidates for the game's functions for 90 of them
constexpr int kMenuFrames = 110;  // the main menu, then the map; the fake headset is put on after that
constexpr int kWindowSize = 64;
constexpr int kTinted = 370;  // the frame from which the picture has blue in it
constexpr int kSwapped =
    385;  // the frame from which the game draws its picture into a new image, and the old one first
constexpr Uint8 kNoBlue = 0;
constexpr Uint8 kSwapBlue = 51;  // in the frame of the swap only
constexpr Uint8 kAllBlue = 255;
constexpr double kCameraX = 10.0;
constexpr float kCabNear = 0.05f;  // metres
constexpr ImU32 kSheet = IM_COL32(0, 0, 255, 128);
constexpr SDL_GPUTextureFormat kPictureFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr SDL_GPUTextureFormat kDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;

// What a run tests.
enum class Mode : std::uint8_t {
    flat,
    vr,
    smooth,
    edges
};

// The fake headset's eyes, in pixels.
constexpr int kEyeWidth = 100;
constexpr int kEyeHeight = 110;

// The colours of the scene, as bytes: red in the lowest, then green, blue and alpha. And the rows of the picture its
// parts are in, as fake_scene.hlsl draws them at the eyes' size.
constexpr std::uint32_t kYellow = 0xFF00FFFF;
constexpr std::uint32_t kGround = 0xFF0099FF;       // orange
constexpr std::uint32_t kFaintGround = 0xFF0091FF;  // an orange a little darker: no edge to the smoothing
constexpr std::uint32_t kLine = 0xFF003333;         // dark
constexpr int kCornerRows = 50;                     // the hidden corner's edge is above this row, and nothing else
constexpr int kLineTop = 52;                        // the thin line and what smoothing mixes beside it
constexpr int kLineBottom = 68;
constexpr int kGroundTop = 68;  // the edge of the ground, and what smoothing mixes beside it
constexpr int kGroundBottom = 80;
constexpr int kFaintTop = 85;  // from here down, the ground and its faint edge only

// Looks along -z, so the eyes are apart along x.
constexpr GameCamera kCamera{.position = {kCameraX, 2.0, 5.0, 0.0},
                             .yaw = 0.0f,
                             .pitch = 0.0f,
                             .fovDegrees = 60.0f,
                             .roll = 0.0f,
                             .nearM = 0.3f,
                             .farM = 2000.0f,
                             .padding = {}};

struct Game {
    SDL_GPUDevice *device = nullptr;
    SDL_Window *window = nullptr;
    SDL_GPUTexture *picture = nullptr;
    SDL_GPUTexture *oldPicture = nullptr;      // the one before the swap, still drawn into
    SDL_GPUTexture *depth = nullptr;           // of the picture's size
    SDL_GPUGraphicsPipeline *scene = nullptr;  // draws yellow where nothing is nearer
    bool eyesWereRight = true;                 // at each change of the picture
    Uint32 width = 0;
    Uint32 height = 0;
    int frame = 0;
    Mode mode = Mode::flat;
    const char *logFile = nullptr;  // the mod's
    bool readWhileParked = false;   // the seat, from memory
    bool flatIsRight = false;       // the picture has the window's shape while the headset is off
};

// As the game keeps what it draws: the driver is one of many in a list.
struct Drawn {
    dtvr::Matrix4 axes{};  // by columns; the place in the fourth is not used
    std::array<double, 4> place{};
    std::array<double, 4> other{};
};

std::vector<Drawn> &drawnList() {
    constexpr std::size_t kDrawn = 100;
    static std::vector<Drawn> list(kDrawn);
    return list;
}

std::size_t &driverAt() {
    constexpr std::size_t kAtFirst = 42;
    static std::size_t place = kAtFirst;
    return place;
}

std::string logText(const char *logFile) {
    std::ifstream stream(logFile);
    return {std::istreambuf_iterator<char>(stream), {}};
}

int fail(const char *what) {
    std::printf("fake_game: FAILED %s: %s\n", what, SDL_GetError());
    return 1;
}

// The game's view block: a symmetric view of the camera, then much that does not matter here.
__declspec(noinline) void uploadView(SDL_GPUCommandBuffer *commands, const GameCamera &camera) {
    constexpr std::size_t kViewFloats = 532;
    constexpr std::size_t kInverseAt = 16;
    constexpr std::size_t kViewAt = 48;
    const dtvr::Matrix4 view = dtvr::rotationMatrix(dtvr::inverse(dtvr::aboutUp(-static_cast<double>(camera.yaw)) *
                                                                  dtvr::aboutRight(static_cast<double>(camera.pitch))));
    const dtvr::Matrix4 projection{1.0f, 0.0f, 0.0f, 0.0f,  0.0f, 1.0f, 0.0f, 0.0f,
                                   0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.5f, 0.0f};
    std::array<float, kViewFloats> block{};
    std::ranges::copy(dtvr::multiply(projection, view), block.begin());
    std::ranges::copy(projection, block.begin() + kInverseAt);
    std::ranges::copy(view, block.begin() + kViewAt);
    SDL_PushGPUVertexUniformData(commands, 0, block.data(), sizeof block);
}

// The game's figure of a driver on the seat, whose head is at the game's camera: an object's matrices, then its joints.
void uploadDriver(SDL_GPUCommandBuffer *commands, const GameCamera &eye) {
    constexpr std::size_t kObjectFloats = 60;
    constexpr std::size_t kJointFloats = 1280;
    constexpr std::size_t kModelAt = 16;
    const Drawn &driver = drawnList().at(driverAt());
    dtvr::Matrix4 model = driver.axes;
    for (std::size_t i = 0; i < 3; i++) {
        model.at(model.size() - 4 + i) = static_cast<float>(driver.place.at(i) - eye.position.at(i));
    }
    std::array<float, kObjectFloats> object{};
    std::ranges::copy(model, object.begin() + kModelAt);
    const std::array<float, kJointFloats> joints{};
    SDL_PushGPUVertexUniformData(commands, 0, object.data(), sizeof object);
    SDL_PushGPUVertexUniformData(commands, 1, joints.data(), sizeof joints);
}

// How much blue the picture of a frame has, of 255.
Uint8 blueAt(int frame) {
    if (frame < kTinted) {
        return kNoBlue;
    }
    return frame == kSwapped ? kSwapBlue : kAllBlue;
}

// With the arguments of the game's renderer.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
__declspec(noinline) void render(void *renderer, void *commandBuffer, void * /*world*/, const GameCamera *camera,
                                 float /*time*/, void * /*postCommands*/) {
    const auto *game = static_cast<const Game *>(renderer);
    auto *commands = static_cast<SDL_GPUCommandBuffer *>(commandBuffer);
    uploadView(commands, *camera);
    uploadDriver(commands, *camera);
    SDL_GPUColorTargetInfo target{};
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    if (game->oldPicture != nullptr) {
        // White, into the image the mod expects the picture in: none of it may reach the headset.
        target.texture = game->oldPicture;
        target.clear_color = {1.0f, 1.0f, 1.0f, 1.0f};
        SDL_EndGPURenderPass(SDL_BeginGPURenderPass(commands, &target, 1, nullptr));
    }
    target.texture = game->picture;
    target.clear_color = {camera->position[0] < kCameraX ? 1.0f : 0.0f, camera->position[0] > kCameraX ? 1.0f : 0.0f,
                          static_cast<float>(blueAt(game->frame)) / static_cast<float>(kAllBlue), 1.0f};
    // Reversed depth, as in the game: cleared to 0, the far end, and the greater depth is the nearer.
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = game->depth;
    depth.clear_depth = 0.0f;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_STORE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &target, 1, &depth);
    SDL_BindGPUGraphicsPipeline(pass, game->scene);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

// The pipeline of the scene: one triangle over the whole picture, with the depth test of reversed depth.
SDL_GPUGraphicsPipeline *scenePipeline(SDL_GPUDevice *device) {
    SDL_GPUShaderCreateInfo code{};
    code.format = SDL_GPU_SHADERFORMAT_DXIL;
    code.code = kFakeSceneVertexShader.data();
    code.code_size = kFakeSceneVertexShader.size();
    code.entrypoint = "vertexMain";
    code.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader *vertexShader = SDL_CreateGPUShader(device, &code);
    code.code = kFakeScenePixelShader.data();
    code.code_size = kFakeScenePixelShader.size();
    code.entrypoint = "pixelMain";
    code.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    SDL_GPUShader *pixelShader = SDL_CreateGPUShader(device, &code);
    SDL_GPUColorTargetDescription colour{};
    colour.format = kPictureFormat;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader;
    info.fragment_shader = pixelShader;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_GREATER;
    info.depth_stencil_state.enable_depth_test = true;
    info.depth_stencil_state.enable_depth_write = true;
    info.target_info.color_target_descriptions = &colour;
    info.target_info.num_color_targets = 1;
    info.target_info.depth_stencil_format = kDepthFormat;
    info.target_info.has_depth_stencil_target = true;
    SDL_GPUGraphicsPipeline *pipeline =
        vertexShader != nullptr && pixelShader != nullptr ? SDL_CreateGPUGraphicsPipeline(device, &info) : nullptr;
    SDL_ReleaseGPUShader(device, vertexShader);
    SDL_ReleaseGPUShader(device, pixelShader);
    return pipeline;
}

SDL_GPUTexture *newPicture(const Game &game) {
    SDL_GPUTextureCreateInfo info{};
    info.format = kPictureFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = game.width;
    info.height = game.height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return SDL_CreateGPUTexture(game.device, &info);
}

// The depth image the scene is drawn with, of the picture's size.
SDL_GPUTexture *newDepth(const Game &game) {
    SDL_GPUTextureCreateInfo info{};
    info.format = kDepthFormat;
    info.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    info.width = game.width;
    info.height = game.height;
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    return SDL_CreateGPUTexture(game.device, &info);
}

// With the arguments of the game's function that sets the size of the scene.
__declspec(noinline) void resize(void *renderer, std::uint32_t width, std::uint32_t height, float scale) {
    auto *game = static_cast<Game *>(renderer);
    const auto newWidth = static_cast<Uint32>(static_cast<float>(width) * scale);
    const auto newHeight = static_cast<Uint32>(static_cast<float>(height) * scale);
    if (newWidth != game->width || newHeight != game->height) {
        SDL_ReleaseGPUTexture(game->device, game->picture);
        game->width = newWidth;
        game->height = newHeight;
        game->picture = newPicture(*game);
        SDL_ReleaseGPUTexture(game->device, game->depth);
        game->depth = newDepth(*game);
    }
}

// As in the game: in the main menu each frame the size, then the scene.
__declspec(noinline) void drawMenu(Game &game, SDL_GPUCommandBuffer *commands, float time) {
    const GameCamera camera = kCamera;
    resize(&game, kWindowSize, kWindowSize, 1.0f);
    render(&game, commands, nullptr, &camera, time, nullptr);
    game.frame++;  // last, so the renderer returns here and not to this function's caller
}

// As the game does: with Dear ImGui, onto the image of the window. A half transparent blue sheet.
void drawInterface(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *window) {
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui::NewFrame();
    ImGui::GetBackgroundDrawList()->AddRectFilled({0.0f, 0.0f}, ImGui::GetIO().DisplaySize, kSheet);
    ImGui::Render();
    ImGui_ImplSDLGPU3_PrepareDrawData(ImGui::GetDrawData(), commands);
    SDL_GPUColorTargetInfo target{};
    target.texture = window;
    target.load_op = SDL_GPU_LOADOP_LOAD;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    ImGui_ImplSDLGPU3_RenderDrawData(ImGui::GetDrawData(), commands, pass);
    SDL_EndGPURenderPass(pass);
}

// On a map the renderer is called from another place, and the size is not set just before it. The player is in a cab
// and has turned the driver's head aside.
__declspec(noinline) void drawMap(Game &game, SDL_GPUCommandBuffer *commands, float time) {
    GameCamera camera = kCamera;
    camera.nearM = kCabNear;
    camera.yaw = 1.0f;
    constexpr double kMetresPerFrame = 0.05;
    constexpr double kSeatBelowHead = 1.1;
    constexpr int kParkedUntil = 260;  // frames, well after the fake headset is put on
    camera.position[2] += kMetresPerFrame * std::max(game.frame - kParkedUntil, 0);
    if (game.frame == kParkedUntil) {
        game.readWhileParked = logText(game.logFile).find("the seat is read from") != std::string::npos;
    }
    constexpr int kReordered = 300;  // the frame in which something new comes before the driver
    if (game.frame == kReordered) {
        drawnList().insert(drawnList().begin(), Drawn{});
        driverAt()++;
    }
    Drawn &driver = drawnList().at(driverAt());
    driver.axes = dtvr::rotationMatrix(dtvr::aboutUp(std::numbers::pi));  // it looks along its own z
    driver.place = camera.position;
    driver.place[1] -= kSeatBelowHead;
    render(&game, commands, nullptr, &camera, time, nullptr);
    game.frame++;  // last, so the renderer returns here and not to this function's caller
}

bool drawFrame(Game &game) {
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(game.device);
    SDL_GPUTexture *window = nullptr;
    if (commands == nullptr ||
        !SDL_WaitAndAcquireGPUSwapchainTexture(commands, game.window, &window, nullptr, nullptr)) {
        return false;
    }
    const auto time = static_cast<float>(game.frame);
    if (game.frame < kMenuFrames) {
        drawMenu(game, commands, time);
    } else {
        resize(&game, kWindowSize, kWindowSize, 1.0f);
        constexpr int kStillOff = kMenuFrames + 40;  // the fake headset is put on later
        if (game.frame == kStillOff) {
            game.flatIsRight = game.width == kWindowSize && game.height == kWindowSize;
        }
        drawMap(game, commands, time);
    }
    if (window != nullptr) {
        SDL_GPUBlitInfo blit{};
        blit.source.texture = game.picture;
        blit.source.w = game.width;
        blit.source.h = game.height;
        blit.destination.texture = window;
        blit.destination.w = kWindowSize;
        blit.destination.h = kWindowSize;
        SDL_BlitGPUTexture(commands, &blit);
    }
    if (window != nullptr) {
        drawInterface(commands, window);
    }
    return SDL_SubmitGPUCommandBuffer(commands);
}

bool open(Game &game) {
    game.window = SDL_CreateWindow("fake game", kWindowSize, kWindowSize, SDL_WINDOW_HIDDEN);
    if (game.window == nullptr || !SDL_ClaimWindowForGPUDevice(game.device, game.window)) {
        return false;
    }
    resize(&game, kWindowSize, kWindowSize, 1.0f);
    game.scene = scenePipeline(game.device);
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().DisplaySize = {kWindowSize, kWindowSize};
    ImGui_ImplSDLGPU3_InitInfo backend;
    backend.Device = game.device;
    backend.ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(game.device, game.window);
    return ImGui_ImplSDLGPU3_Init(&backend) && game.picture != nullptr && game.depth != nullptr &&
           game.scene != nullptr;
}

void close(const Game &game) {
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui::DestroyContext();
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.scene);
    SDL_ReleaseGPUTexture(game.device, game.depth);
    SDL_ReleaseGPUTexture(game.device, game.picture);
    SDL_ReleaseGPUTexture(game.device, game.oldPicture);
    SDL_ReleaseWindowFromGPUDevice(game.device, game.window);
    SDL_DestroyWindow(game.window);
    SDL_DestroyGPUDevice(game.device);
    SDL_Quit();
}

// A colour at a quarter of its brightness, as the graphics card rounds it to bytes; alpha as it is.
std::uint32_t dimmedColour(std::uint32_t colour) {
    constexpr std::uint32_t kByte = 0xFF;
    constexpr std::uint32_t kBits = 8;
    constexpr std::uint32_t kAlphaShift = 24;
    std::uint32_t dimmed = colour & (kByte << kAlphaShift);
    for (std::uint32_t shift = 0; shift < kAlphaShift; shift += kBits) {
        dimmed |= ((((colour >> shift) & kByte) + 2) / 4) << shift;
    }
    return dimmed;
}

// What the fake headset was shown; it is loaded by the mod's OpenXR loader, in this process. The top left corner of
// each picture is hidden by its lenses: the mod keeps the game's yellow out of it, and what it was cleared to is left,
// but for the right eye, the dominant one, which the monitor shows: black there.
// blue: how much of it the game's picture had, of 255. dimmed: the mod shows the edges it found, over the picture at a
// quarter of its brightness.
bool eyesAreRight(Uint8 blue, bool dimmed) {
    constexpr std::uint32_t kBlueShift = 16;
    constexpr std::uint32_t kRed = 0xFF0000FF;  // as bytes: red, green, blue, opaque
    constexpr std::uint32_t kBlack = 0xFF000000;
    const std::uint32_t tint = std::uint32_t{blue} << kBlueShift;
    const auto shown = [dimmed](std::uint32_t colour) {
        return dimmed ? dimmedColour(colour) : colour;
    };
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto pictures =
        reinterpret_cast<decltype(&fakeHeadsetPictures)>(GetProcAddress(headset, "fakeHeadsetPictures"));
    const auto pixel = reinterpret_cast<decltype(&fakeHeadsetPixel)>(GetProcAddress(headset, "fakeHeadsetPixel"));
    const auto missed = reinterpret_cast<decltype(&fakeHeadsetMissed)>(GetProcAddress(headset, "fakeHeadsetMissed"));
    const auto middle =
        reinterpret_cast<decltype(&fakeHeadsetMiddlePixel)>(GetProcAddress(headset, "fakeHeadsetMiddlePixel"));
    if (pictures == nullptr || pixel == nullptr || middle == nullptr || missed == nullptr || pictures() == 0) {
        std::puts("fake_game: FAILED: the headset was shown nothing");
        return false;
    }
    constexpr int kMissable = 3;  // when it is put on, and the last frame
    if (missed() > kMissable) {
        std::printf("fake_game: FAILED: the headset missed %d pictures\n", missed());
        return false;
    }
    std::printf("fake_game: %d pictures, left %08x, right %08x in the hidden corner, %08x and %08x in the middle\n",
                pictures(), pixel(0), pixel(1), middle(0), middle(1));
    return pixel(0) == shown(kRed | tint) && pixel(1) == kBlack && middle(0) == shown(kYellow) &&
           middle(1) == shown(kYellow);
}

// The picture an eye was last shown, row by row from the top. Empty: none, or not of the fake headset's size.
std::vector<std::uint32_t> shownPicture(int eye) {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto picture = reinterpret_cast<decltype(&fakeHeadsetPicture)>(GetProcAddress(headset, "fakeHeadsetPicture"));
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(kEyeWidth) * kEyeHeight);
    const int count = picture != nullptr ? picture(eye, pixels.data(), static_cast<int>(pixels.size())) : 0;
    return count == kEyeWidth * kEyeHeight ? pixels : std::vector<std::uint32_t>();
}

// How many pixels of these rows of a picture are of some kind.
template <class Kind>
int countPixels(const std::vector<std::uint32_t> &picture, int firstRow, int rowsEnd, Kind kind) {
    const auto first = picture.begin() + static_cast<std::ptrdiff_t>(firstRow) * kEyeWidth;
    const auto end = picture.begin() + static_cast<std::ptrdiff_t>(rowsEnd) * kEyeWidth;
    return static_cast<int>(std::count_if(first, end, kind));
}

// One of the three colours of a pixel, of 255: 0 red, 1 green, 2 blue.
std::uint32_t part(std::uint32_t pixel, std::uint32_t which) {
    constexpr std::uint32_t kByte = 0xFF;
    constexpr std::uint32_t kBits = 8;
    return (pixel >> (which * kBits)) & kByte;
}

// Whether each colour of a pixel is between those of two others, and the pixel is neither: a mix of the two.
bool isMixOf(std::uint32_t pixel, std::uint32_t one, std::uint32_t other) {
    for (std::uint32_t i = 0; i < 3; i++) {
        if (part(pixel, i) < std::min(part(one, i), part(other, i)) ||
            part(pixel, i) > std::max(part(one, i), part(other, i))) {
            return false;
        }
    }
    return pixel != one && pixel != other;
}

// A pixel the mod's view of the edges has marked: each colour full or none, and not black.
bool isMark(std::uint32_t pixel) {
    constexpr std::uint32_t kFull = 0xFF;
    constexpr std::uint32_t kColours = 0x00FFFFFF;
    const auto fullOrNone = [pixel](std::uint32_t which) {
        return part(pixel, which) == 0 || part(pixel, which) == kFull;
    };
    return (pixel & kColours) != 0 && fullOrNone(0) && fullOrNone(1) && fullOrNone(2);
}

// A marked step to the pixel above that the smoothing would mix: green and blue.
bool isMixedStepAbove(std::uint32_t pixel) {
    constexpr std::uint32_t kFull = 0xFF;
    return part(pixel, 1) == kFull && part(pixel, 2) == kFull;
}

// The hidden corner's edge, the thin line and the edge of the ground are stairs of hard steps as the game draws them.
// Without the mod's smoothing an eye has the scene's colours only. With it, pixels between the two colours along
// each, a few for each step, and the faint edge in the ground as it was.
bool pictureIsRight(const std::vector<std::uint32_t> &picture, bool smoothed) {
    if (picture.empty()) {
        return false;
    }
    const std::uint32_t corner = picture.front();
    const auto beside = [](std::uint32_t one, std::uint32_t other) {
        return [one, other](std::uint32_t pixel) {
            return isMixOf(pixel, one, other);
        };
    };
    const int atCorner = countPixels(picture, 0, kCornerRows, beside(corner, kYellow));
    const int atLine = countPixels(picture, kLineTop, kLineBottom, beside(kLine, kYellow));
    const int atGround = countPixels(picture, kGroundTop, kGroundBottom, beside(kGround, kYellow));
    const int atFaint = countPixels(picture, kFaintTop, kEyeHeight,
                                    [](std::uint32_t pixel) { return pixel != kGround && pixel != kFaintGround; });
    const int others = countPixels(picture, 0, kEyeHeight, [corner](std::uint32_t pixel) {
        return pixel != corner && pixel != kYellow && pixel != kLine && pixel != kGround && pixel != kFaintGround;
    });
    std::printf("fake_game: %d pixels mixed at the hidden corner, %d at the line, %d at the ground, %d at its faint "
                "edge; %d in all not of the scene's colours\n",
                atCorner, atLine, atGround, atFaint, others);
    if (!smoothed) {
        return others == 0;
    }
    // Of 11 000 pixels. The corner's edge crosses some 30 rows; the line has 12 steps of 8 pixels, the ground's edge
    // 8 of 12, and a step's whole length is mixed on both sides.
    constexpr int kMostAtCorner = 200;
    constexpr int kLeastAtLine = 60;
    constexpr int kLeastAtGround = 100;
    return atCorner > 0 && atCorner <= kMostAtCorner && atLine >= kLeastAtLine && atGround >= kLeastAtGround &&
           atFaint == 0 && others == atCorner + atLine + atGround;
}

// With the setting that shows what the smoothing found: every pixel is the scene's at a quarter of its brightness or
// a mark; the hidden corner's edge, the line and the edge of the ground are marked, and that edge, which steps to the
// pixel above, as one the smoothing would mix; the faint edge in the ground is not.
bool edgesAreShown(const std::vector<std::uint32_t> &picture) {
    if (picture.empty()) {
        return false;
    }
    constexpr std::uint32_t kMostDimmed = 64;  // a quarter of 255
    const int atCorner = countPixels(picture, 0, kCornerRows, isMark);
    const int atLine = countPixels(picture, kLineTop, kLineBottom, isMark);
    const int atGround = countPixels(picture, kGroundTop, kGroundBottom, isMixedStepAbove);
    const int atFaint = countPixels(picture, kFaintTop, kEyeHeight, isMark);
    const int others = countPixels(picture, 0, kEyeHeight, [](std::uint32_t pixel) {
        return !isMark(pixel) &&
               (part(pixel, 0) > kMostDimmed || part(pixel, 1) > kMostDimmed || part(pixel, 2) > kMostDimmed);
    });
    std::printf("fake_game: %d pixels marked at the hidden corner, %d at the line, %d as mixed at the ground, %d at "
                "its faint edge; %d neither marked nor dimmed\n",
                atCorner, atLine, atGround, atFaint, others);
    constexpr int kLeastAtLine = 150;   // the line's 100 pixels and the 100 below it step to the pixel above
    constexpr int kLeastAtGround = 80;  // of the edge's 100 pixels
    return atCorner > 0 && atLine >= kLeastAtLine && atGround >= kLeastAtGround && atFaint == 0 && others == 0;
}

// Both eyes' last pictures, for what the run tests.
bool picturesAreRight(Mode mode) {
    const std::vector<std::uint32_t> left = shownPicture(0);
    const std::vector<std::uint32_t> right = shownPicture(1);
    if (mode == Mode::edges) {
        return edgesAreShown(left) && edgesAreShown(right);
    }
    return pictureIsRight(left, mode == Mode::smooth) && pictureIsRight(right, mode == Mode::smooth);
}

// The left eye's last picture as a PNG file in the current folder, to look at. Nothing is tested with it.
void savePicture(const char *name) {
    constexpr int kBytes = 4;
    std::vector<std::uint32_t> picture = shownPicture(0);
    SDL_Surface *const surface = picture.empty() ? nullptr
                                                 : SDL_CreateSurfaceFrom(kEyeWidth, kEyeHeight, SDL_PIXELFORMAT_RGBA32,
                                                                         picture.data(), kEyeWidth * kBytes);
    if (surface == nullptr || !SDL_SavePNG(surface, (std::string("fake_game_") + name + ".png").c_str())) {
        std::printf("fake_game: no picture written: %s\n", SDL_GetError());
    }
    SDL_DestroySurface(surface);
}

// Draws a frame, and at each change of the picture looks at what the headset was shown.
bool drawWatchedFrame(Game &game) {
    const int frame = game.frame;
    if (frame == kSwapped) {
        game.oldPicture = game.picture;
        game.picture = newPicture(game);
    }
    if (!drawFrame(game) || game.picture == nullptr) {
        return false;
    }
    // The last frame before a change, which the mod drew as it does all the time, and the frame of the swap, in
    // which the picture was not where the mod expected it.
    if (frame == kTinted - 1 || frame == kSwapped - 1 || frame == kSwapped) {
        game.eyesWereRight = game.eyesWereRight && eyesAreRight(blueAt(frame), game.mode == Mode::edges);
    }
    return true;
}

// The interface hangs ahead as a half transparent panel, and the cursor at the mouse, in front of it.
bool interfaceIsRight() {
    constexpr std::uint32_t kBlue = 0x80800000;  // premultiplied
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto panels = reinterpret_cast<decltype(&fakeHeadsetPanels)>(GetProcAddress(headset, "fakeHeadsetPanels"));
    const auto panel = reinterpret_cast<decltype(&fakeHeadsetPanel)>(GetProcAddress(headset, "fakeHeadsetPanel"));
    if (panels == nullptr || panel == nullptr || panels() == 0) {
        std::puts("fake_game: FAILED: the headset was shown no interface");
        return false;
    }
    FakePanel sheet;
    panel(0, &sheet);
    std::printf("fake_game: %d panels; interface %08x, %g x %g m at %g %g %g\n", panels(), sheet.pixel, sheet.width,
                sheet.height, sheet.x, sheet.y, sheet.z);
    bool right = sheet.pixel == kBlue && sheet.width == sheet.height && sheet.x == 0.0f && sheet.z < -1.0f;
    if (panels() == 2) {  // the real mouse decides where the cursor is, and whether it is over the window
        FakePanel cursor;
        panel(1, &cursor);
        std::printf("fake_game: cursor %g m wide at %g %g %g\n", cursor.width, cursor.x, cursor.y, cursor.z);
        right = right && cursor.width < sheet.width && cursor.z > sheet.z;
    }
    return right;
}

// Like the game's function that reads a machine's data: the mod finds it by these names.
__declspec(noinline) float readMachine(void * /*table*/, const char *name, float valueWhenMissing) {
    return valueWhenMissing + static_cast<float>(std::string_view(name).size());
}

// Whether the mod keeps the driver's seat still, and changes nothing else.
bool seatIsStill() {
    const float rate = readMachine(nullptr, "seat_hz", 1.0f);
    const float damping = readMachine(nullptr, "seat_damping", 1.0f);
    const float travel = readMachine(nullptr, "seat_travel", 1.0f);
    std::printf("fake_game: the seat bounces by %g\n", travel);
    return travel == 0.0f && rate != 0.0f && damping != 0.0f;
}

// Like the game's function that reads its camera settings.
__declspec(noinline) void readSetting(void * /*table*/, const char *name, float *value) {
    *value += static_cast<float>(std::string_view(name).size());
}

// Like the one that reads how its machines look.
__declspec(noinline) void readLook(void * /*table*/, const char *name, float *value) {
    *value += static_cast<float>(std::string_view(name).size()) * 2.0f;
}

// Whether the mod makes the mirrors flat, and changes nothing else.
bool mirrorsAreFlat() {
    std::array<float, 3> values{};
    readLook(nullptr, "machine.mirror_wide", &values[0]);
    readLook(nullptr, "machine.cab_mirror_wide", &values[1]);
    readLook(nullptr, "machine.mirror_reach", &values[2]);
    std::printf("fake_game: the mirrors are %g and %g times as wide as flat ones\n", values[0], values[1]);
    return values[0] == 1.0f && values[1] == 1.0f && values[2] != 1.0f;
}

// Whether the mod keeps the cab camera from following the bucket, and changes nothing else.
bool bucketIsLeftAlone() {
    std::array<float, 3> values{};
    readSetting(nullptr, "cab.follow_share", &values[0]);
    readSetting(nullptr, "cab.follow_smooth", &values[1]);
    readSetting(nullptr, "cab.pitch_deg", &values[2]);
    std::printf("fake_game: the view goes %g of the way to the bucket\n", values[0]);
    return values[0] == 0.0f && values[1] != 0.0f && values[2] != 0.0f;
}

// The mod reads its settings beside its log, at the game's first SDL call: none but in the runs with smoothing, so
// that each run has the defaults but for what it tests.
void writeSettings(const char *logFile, Mode mode) {
    const std::filesystem::path file = std::filesystem::path(logFile).parent_path() / "DirtTownVR.ini";
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    if (mode == Mode::smooth || mode == Mode::edges) {
        // The view of the edges only shows with the debug setting.
        std::ofstream(file, std::ios::binary)
            << (mode == Mode::smooth ? "smoothing = smaa\n" : "smoothing = edges\ndebug = on\n");
    }
}

int play(Mode mode, const char *name, const char *logFile) {
    const bool headset = mode != Mode::flat;
    const bool smoothed = mode == Mode::smooth || mode == Mode::edges;
    writeSettings(logFile, mode);
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return fail("SDL_Init");
    }
    Game game;
    game.device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL, false, "direct3d12");
    if (game.device == nullptr) {
        std::printf("fake_game: skipped, no Direct3D 12: %s\n", SDL_GetError());
        return kSkipped;
    }
    game.logFile = logFile;
    game.mode = mode;
    if (!open(game)) {
        return fail("window");
    }
    while (game.frame < kFrames) {
        if (!(headset ? drawWatchedFrame(game) : drawFrame(game))) {
            return fail("frame");
        }
    }
    const bool eyes = !headset || (game.eyesWereRight && eyesAreRight(blueAt(game.frame - 1), mode == Mode::edges) &&
                                   picturesAreRight(mode));
    if (headset) {
        savePicture(name);
    }
    const bool shown = eyes && (!headset || (interfaceIsRight() && game.readWhileParked)) && seatIsStill() &&
                       bucketIsLeftAlone() && mirrorsAreFlat() && game.flatIsRight;
    close(game);
    const std::string log = logText(logFile);
    std::printf("%s", log.c_str());
    const auto times = [&log](std::string_view text) {
        int count = 0;
        for (std::size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) {
            count++;
        }
        return count;
    };
    // The eye drawn first is drawn into the mod's image, but in the first frame and in the frame of the swap.
    const bool logged = headset ? times("stereo: 100 x 110 pixels per eye") > 0 &&
                                      times("stereo: the seat is read from the game's memory") == 2 &&
                                      times("headset: the lenses hide 1 and 1 triangles") == 2 &&
                                      times("the lenses' hidden area is left out, at depth 1 (reversed depth)") == 1 &&
                                      times("stereo: the eye drawn first is drawn into the mod's own image") >= 2 &&
                                      times("stereo: the eye drawn first is copied from the game's image") >= 2 &&
                                      times("pixels are smoothed with SMAA") == (smoothed ? 1 : 0) &&
                                      times("the edges are not smoothed") == 0
                                : times("headset: not connected; the game stays flat") > 0;
    std::puts(shown && logged ? "fake_game: ok" : "fake_game: FAILED");
    return shown && logged ? 0 : 1;
}

}  // namespace

// NOLINTNEXTLINE(misc-const-correctness): the signature of main is fixed
int main(int argc, char **argv) {
    constexpr int kArguments = 3;
    try {
        const std::string_view name = argc == kArguments ? argv[1] : "";
        constexpr std::array<std::string_view, 4> kModes{"flat", "vr", "smooth", "edges"};  // in the order of Mode
        const auto mode = std::ranges::find(kModes, name);
        return mode != kModes.end() ? play(static_cast<Mode>(mode - kModes.begin()), argv[1], argv[2]) : 1;
    } catch (const std::exception &error) {
        std::printf("fake_game: FAILED %s\n", error.what());
        return 1;
    }
}
