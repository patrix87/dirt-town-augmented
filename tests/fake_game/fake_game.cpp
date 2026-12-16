// fake_game.cpp - a stand-in for Dirt Town: uses SDL's GPU functions as the game does, with SDL3_DYNAMIC_API naming the
// mod, so the whole mod runs without the game. ctest runs it without an OpenXR runtime: the mod must say so in its log
// and leave the game alone. Usage: dtvr_fake_game <the mod's log>. Exit code 77: no Direct3D 12 here, nothing tested.
#include <cstdio>
#include <exception>
#include <fstream>
#include <iterator>
#include <string>
#include <SDL3/SDL.h>

namespace {

constexpr int kSkipped = 77;
constexpr int kFrames = 10;
constexpr int kWindowSize = 64;

int fail(const char *what) {
    std::printf("fake_game: FAILED %s: %s\n", what, SDL_GetError());
    return 1;
}

bool drawFrame(SDL_GPUDevice *device, SDL_Window *window) {
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(device);
    SDL_GPUTexture *texture = nullptr;
    return commands != nullptr && SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &texture, nullptr, nullptr) &&
           SDL_SubmitGPUCommandBuffer(commands);
}

int play(const char *logFile) {
    if (!SDL_Init(SDL_INIT_VIDEO)) {
        return fail("SDL_Init");
    }
    SDL_GPUDevice *device = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_DXIL, false, "direct3d12");
    if (device == nullptr) {
        std::printf("fake_game: skipped, no Direct3D 12: %s\n", SDL_GetError());
        return kSkipped;
    }
    SDL_Window *window = SDL_CreateWindow("fake game", kWindowSize, kWindowSize, SDL_WINDOW_HIDDEN);
    if (window == nullptr || !SDL_ClaimWindowForGPUDevice(device, window)) {
        return fail("window");
    }
    for (int i = 0; i < kFrames; i++) {
        if (!drawFrame(device, window)) {
            return fail("frame");
        }
    }
    SDL_ReleaseWindowFromGPUDevice(device, window);
    SDL_DestroyWindow(window);
    SDL_DestroyGPUDevice(device);
    SDL_Quit();

    std::ifstream stream(logFile);
    const std::string log(std::istreambuf_iterator<char>(stream), {});
    std::printf("%s", log.c_str());
    if (log.find("headset: not connected; the game stays flat") == std::string::npos) {
        std::puts("fake_game: FAILED: the mod did not try the headset");
        return 1;
    }
    std::puts("fake_game: ok");
    return 0;
}

}  // namespace

// NOLINTNEXTLINE(misc-const-correctness): the signature of main is fixed
int main(int argc, char **argv) {
    try {
        return argc > 1 ? play(argv[1]) : 1;
    } catch (const std::exception &error) {
        std::printf("fake_game: FAILED %s\n", error.what());
        return 1;
    }
}
