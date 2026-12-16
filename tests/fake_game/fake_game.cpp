// fake_game.cpp - a stand-in for Dirt Town: draws with SDL's GPU functions as the game does, with SDL3_DYNAMIC_API
// naming the mod, so the whole mod runs without the game. Its renderer takes a camera and uploads a view block like the
// game's, and paints its picture red or green, after the side of the game's camera it is called for.
// Usage: dtvr_fake_game flat|vr <the mod's log>
//   flat  without an OpenXR runtime: the mod must say so and leave the game alone
//   vr    with the fake headset: each eye must get its own picture
// Exit code 77: no Direct3D 12 here, nothing tested.
#include <algorithm>
#include <array>
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>
#include <windows.h>
#include <SDL3/SDL.h>
#include "fake_headset/fake_headset.h"
#include "stereo/game_camera.h"

namespace {

using dtvr::stereo::GameCamera;

constexpr int kSkipped = 77;
constexpr int kFrames = 200;  // the mod watches candidates for the game's functions for 90 of them
constexpr int kWindowSize = 64;
constexpr double kCameraX = 10.0;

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
    Uint32 width = 0;
    Uint32 height = 0;
};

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

// With the arguments of the game's renderer.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
__declspec(noinline) void render(void *renderer, void *commandBuffer, void * /*world*/, const GameCamera *camera,
                                 float /*time*/, void * /*postCommands*/) {
    const auto *game = static_cast<const Game *>(renderer);
    auto *commands = static_cast<SDL_GPUCommandBuffer *>(commandBuffer);
    uploadView(commands, *camera);
    SDL_GPUColorTargetInfo target{};
    target.texture = game->picture;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    target.clear_color = {camera->position[0] < kCameraX ? 1.0f : 0.0f, camera->position[0] > kCameraX ? 1.0f : 0.0f,
                          0.0f, 1.0f};
    SDL_EndGPURenderPass(SDL_BeginGPURenderPass(commands, &target, 1, nullptr));
}

// With the arguments of the game's function that sets the size of the scene.
__declspec(noinline) void resize(void *renderer, std::uint32_t width, std::uint32_t height, float scale) {
    auto *game = static_cast<Game *>(renderer);
    SDL_GPUTextureCreateInfo info{};
    info.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    info.usage = SDL_GPU_TEXTUREUSAGE_COLOR_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    info.width = static_cast<Uint32>(static_cast<float>(width) * scale);
    info.height = static_cast<Uint32>(static_cast<float>(height) * scale);
    info.layer_count_or_depth = 1;
    info.num_levels = 1;
    if (info.width != game->width || info.height != game->height) {
        SDL_ReleaseGPUTexture(game->device, game->picture);
        game->picture = SDL_CreateGPUTexture(game->device, &info);
        game->width = info.width;
        game->height = info.height;
    }
}

// As in the game: each frame the size, then the scene.
__declspec(noinline) void drawScene(Game &game, SDL_GPUCommandBuffer *commands, float time) {
    const GameCamera camera = kCamera;
    resize(&game, kWindowSize, kWindowSize, 1.0f);
    render(&game, commands, nullptr, &camera, time, nullptr);
}

bool drawFrame(Game &game, float time) {
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(game.device);
    SDL_GPUTexture *window = nullptr;
    if (commands == nullptr ||
        !SDL_WaitAndAcquireGPUSwapchainTexture(commands, game.window, &window, nullptr, nullptr)) {
        return false;
    }
    drawScene(game, commands, time);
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
    return SDL_SubmitGPUCommandBuffer(commands);
}

bool open(Game &game) {
    game.window = SDL_CreateWindow("fake game", kWindowSize, kWindowSize, SDL_WINDOW_HIDDEN);
    if (game.window == nullptr || !SDL_ClaimWindowForGPUDevice(game.device, game.window)) {
        return false;
    }
    resize(&game, kWindowSize, kWindowSize, 1.0f);
    return game.picture != nullptr;
}

void close(const Game &game) {
    SDL_ReleaseGPUTexture(game.device, game.picture);
    SDL_ReleaseWindowFromGPUDevice(game.device, game.window);
    SDL_DestroyWindow(game.window);
    SDL_DestroyGPUDevice(game.device);
    SDL_Quit();
}

// What the fake headset was shown; it is loaded by the mod's OpenXR loader, in this process.
bool eyesAreRight() {
    constexpr std::uint32_t kRed = 0xFF0000FF;  // as bytes: red, green, blue, opaque
    constexpr std::uint32_t kGreen = 0xFF00FF00;
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto pictures =
        reinterpret_cast<decltype(&fakeHeadsetPictures)>(GetProcAddress(headset, "fakeHeadsetPictures"));
    const auto pixel = reinterpret_cast<decltype(&fakeHeadsetPixel)>(GetProcAddress(headset, "fakeHeadsetPixel"));
    if (pictures == nullptr || pixel == nullptr || pictures() == 0) {
        std::puts("fake_game: FAILED: the headset was shown nothing");
        return false;
    }
    std::printf("fake_game: %d pictures, left %08x, right %08x\n", pictures(), pixel(0), pixel(1));
    return pixel(0) == kRed && pixel(1) == kGreen;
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

bool logSays(const char *logFile, std::string_view text) {
    std::ifstream stream(logFile);
    const std::string log(std::istreambuf_iterator<char>(stream), {});
    std::printf("%s", log.c_str());
    return log.find(text) != std::string::npos;
}

int play(bool headset, const char *logFile) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return fail("SDL_Init");
    }
    Game game;
    game.device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL, false, "direct3d12");
    if (game.device == nullptr) {
        std::printf("fake_game: skipped, no Direct3D 12: %s\n", SDL_GetError());
        return kSkipped;
    }
    if (!open(game)) {
        return fail("window");
    }
    for (int i = 0; i < kFrames; i++) {
        if (!drawFrame(game, static_cast<float>(i))) {
            return fail("frame");
        }
    }
    const bool shown = (!headset || eyesAreRight()) && seatIsStill();
    close(game);
    const bool logged =
        logSays(logFile, headset ? "stereo: 100 x 110 pixels per eye" : "headset: not connected; the game stays flat");
    std::puts(shown && logged ? "fake_game: ok" : "fake_game: FAILED");
    return shown && logged ? 0 : 1;
}

}  // namespace

// NOLINTNEXTLINE(misc-const-correctness): the signature of main is fixed
int main(int argc, char **argv) {
    constexpr int kArguments = 3;
    try {
        return argc == kArguments ? play(std::string_view(argv[1]) == "vr", argv[2]) : 1;
    } catch (const std::exception &error) {
        std::printf("fake_game: FAILED %s\n", error.what());
        return 1;
    }
}
