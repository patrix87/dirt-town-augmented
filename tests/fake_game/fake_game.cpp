// fake_game.cpp - a stand-in for Dirt Town: draws with SDL's GPU functions as the game does, with SDL3_DYNAMIC_API
// naming the mod, so the whole mod runs without the game. Its renderer takes a camera and uploads a view block like the
// game's, and paints its picture red or green, after the side of the game's camera it is called for. Late in the game
// the picture gets blue too, and then the game draws it into a new image: the headset must be shown each change.
// Over that it draws yellow wherever its depth test lets it: in the headset, everywhere but in the part the lenses
// hide. In the lower part of the picture the yellow has a thin line and two edges in it (fake_scene.hlsl), for the
// mod's smoothing of edges. Usage:
// dtvr_fake_game flat|vr|smooth|dlaa|dlss|taa|flattaa|fsr|menu|vrmenu|perf|vrperf|vrclock|vrwait|vradvice|
//                pair|samecam|onerun|flatcap|vrcap|vrpictures <the mod's log>
//   flat    without an OpenXR runtime: the mod must say so and leave the game alone
//   vr      with the fake headset: each eye must get its own picture, as the game drew it
//   smooth  the same with the mod's setting to smooth edges: the slanted edge of the hidden part, the line and the
//           edge of the ground must be softer, the faint edge in the ground as it was
//   dlaa    the same with the setting for NVIDIA's DLAA, and a striped wall that stands in the world, 6 m ahead: the
//           wall's edges must be soft and steady while the game's camera stands, and the stripes still clear once it
//           moves away. Where DLSS cannot run, the eyes must be as in the vr run, and the run counts as skipped
//   dlss    the same with the setting for NVIDIA's DLSS, Quality: the game must then draw each eye with fewer pixels,
//           the headset must be shown pictures of its own size, with the wall as in the dlaa run, and the game's
//           texture samplers must read their textures finer. Skipped where DLSS cannot run, as the dlaa run
//   taa     the same as the dlaa run with the setting for the mod's own smoothing over frames, which must run on every
//           graphics card: never skipped for the want of one
//   flattaa flat, with the setting for the mod's own smoothing over frames on the flat picture
//   fsr     the same as the dlaa run with the setting for AMD's FSR Native AA, which runs on most graphics cards (FSR
//           3.1, or 4 on an AMD card that has it): skipped where it cannot, as on CI's software graphics card
//   menu    flat, with the mod's settings menu opened by F3, a setting changed with the keyboard, a key pressed that
//           the game must not see go down but must see go up, and closed, which must write the settings file
//   vrmenu  the same with the fake headset: the menu must be on a panel of its own, and the game's cursor not shown
//   perf    flat, with the setting for the performance view: it must be drawn over the window, and F2 must show its
//           legend under it, then hide both and write the settings file
//   vrperf  with the fake headset, which skips two display periods every 40 frames once it is put on: F2 must show the
//           view, on a panel fixed to the head at the top, then its legend under it, the rest where it was, then hide
//           both; it must count exactly the frames dropped while it was shown
//   vrclock with the fake headset at 90 Hz in real time and the Steady Game Clock setting: the game's clocks, read as a
//           game reads its frame timer, must never go back nor stray more than the mod's limit from SDL's, the frames
//           the headset shows must step the game's clock steadily, and the log must say so. In every other run the
//           game's clocks must be SDL's own
//   vrwait  with the fake headset at 90 Hz in real time and the setting to wait for it at the end of each frame: as
//           each frame of the game ends once the headset is put on, the next frame of the headset must have been waited
//           for and begun already, and the log must say so. In every other run with the fake headset none must be
//   vradvice with the fake headset at 90 Hz in real time: how long the frames worked must be kept in a file as the game
//           closes, in the place of a damaged one. The vrmenu run must read the file of an earlier session and leave it
//   pair    with the fake headset, each eye drawn from its own place (Eye Drawing: Two Runs), and the picture of each
//           eye cleared to the same grey, with a pole 1 m ahead and the dlaa run's wall: the eyes must differ (the
//           pole's parallax), and both are written to fake_game_pair_eye0.rgba and eye1.rgba for the next run
//   samecam the same with both eyes drawn from one camera between them (Same Camera): each eye must be the pair run's,
//           at most a thousandth of its pixels apart (ctest runs the pair run first)
//   onerun  the same with both eyes drawn from one run of the renderer (One Run) and the debug setting: each eye must
//           be the pair run's, the log must say what was played again, and the census of a run be in it
//   flatcap flat, with the Frame Rate Limit at 144 frames a second and V-Sync off: over the last 300 frames the game
//           must make no more than the limit and 5 %, and the log must say the limit and the window's mode; and with
//           the game's own cab camera on the desktop, the view must never be fixed to the seat; and the cab has two
//           mirrors, the driver's head turned 57 degrees aside: the mod must find the seat and tell the left one from
//           the right one all the same
//   vrcap   with the fake headset, the Frame Rate Limit at 72 and V-Sync on: while the headset is off (its first 200
//           frames), the game must make no more frames a second than the limit and 5 % (over 75 of them), the window at
//           the monitor's refresh; once it is put on, the limit must stop and the window no longer wait for the
//           monitor, and the log must say each, and that the mod plays in VR from then on, with VR's mirror turns; and
//           with the game's own cab camera on the desktop, the view must be fixed to the seat only once in VR
//   vrpictures the vr run, but for some frames the game draws no scene and makes pictures of modded machines, larger
//           than the eyes, with a renderer of its own: each must be drawn once, by the game's own camera for it, and
//           the headset be shown the scene again as before
// The pair, samecam and onerun runs also have a row of clods of dirt, which a compute shader leaves out where its view
// does not see them, as Dirt Town's does: each eye must have those that only it sees, at its outer edge.
// The pair runs' renderer draws a shared depth of its own first (as the game's shadows), then the scene into an image
// of the eye with a pole from a vertex buffer it uploads anew before that pass and again with other places after it (a
// pass played again later than right after it would draw the pole elsewhere), and last a pass that reads that image
// into the final picture, as the game's last passes read its scene.
// In every other run the performance view is not shown, and nothing of it is made. In every run with the fake headset,
// the mod's calls of each of its frames must come in their order, which it checks as a runtime does.
// With the fake headset, the left eye's last picture is written to fake_game_<mode>.png in the current folder, to
// look at.
// Exit code 77: no Direct3D 12 here, nothing tested; or, in the dlaa and dlss runs, no DLSS here, in the fsr run no
// FSR. For a look at the mod's cost at a real headset's size, by hand: with DTVR_FAKE_EYE=2848x3168 in the environment
// the fake headset's eyes have that size (the checks of the pictures then fail, as they are made for 100 x 110), and
// with DTVR_FAKE_DEBUG=1 the mod runs with its debug setting, which writes the graphics card's time of each frame to
// DirtTownAugmented-frames.csv beside its log. With DTVR_FAKE_DLSS=balanced or performance the dlss run has that DLSS
// in the place of Quality (its checks of the log then fail, as they are made for Quality). For measuring, as
// tools/bench.py does: DTVR_FAKE_WINDOW=3840x2160 gives the game's window that size, and with it the interface and its
// panel (nothing is checked then either); DTVR_FAKE_FRAMES=1500 has the game draw so many frames, and say how long each
// of those after the usual 400 took; DTVR_FAKE_MENU_OPEN=1 keeps the menu runs' menu open to the end;
// DTVR_FAKE_SETTINGS="lens_mask = off;resolution = 80" adds lines to the mod's settings; and DTVR_FAKE_STABLE=1 holds
// the graphics card's clock still, as Direct3D 12 does on a PC in Windows' developer mode, so that its times are the
// same from run to run.
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <numbers>
#include <optional>
#include <string>
#include <string_view>
#include <vector>
#include <windows.h>
#include <d3d12.h>
#include <dxgi1_6.h>
#include <wrl/client.h>
#include <SDL3/SDL.h>
#include <imgui.h>
#include <backends/imgui_impl_sdlgpu3.h>
#include "common/play_record.h"
#include "fake_game/fake_scene_shaders.h"
#include "fake_headset/fake_headset.h"
#include "menu/performance_window.h"
#include "stereo/game_camera.h"
#include "stereo/mirror_turn.h"
#include "ui/panel_layout.h"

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
    dlaa,
    dlss,
    taa,
    flatTaa,     // flat, with the mod's TAA on the flat picture
    fsr,         // with AMD's FSR Native AA
    menu,        // flat, with the mod's settings menu opened, used and closed by keys
    vrMenu,      // the same with the fake headset: the menu on a panel of its own
    perf,        // flat, with the performance view shown, then hidden by its key
    vrPerf,      // the same with the fake headset: the view on a panel fixed to the head
    vrClock,     // with the fake headset in real time, and the game's clock in its rhythm
    vrWait,      // with the fake headset in real time, waited for at the end of each frame
    vrAdvice,    // with the fake headset in real time: how long the frames worked, kept in a file
    pair,        // with the fake headset, the eyes told apart by a pole's parallax, each from its own place
    sameCam,     // the same, both eyes from one camera between them
    oneRun,      // the same, both eyes from one run of the renderer
    flatCap,     // flat, with the Frame Rate Limit and V-Sync off
    vrCap,       // with the fake headset and the Frame Rate Limit, limited while it is off
    vrPictures,  // with the fake headset, and pictures made of modded machines
};

// Whether a run tells the eyes apart by what they see of the world, the same for every way of drawing them: the
// picture cleared to grey whatever the camera, a pole 1 m ahead and the wall.
bool isPairRun(Mode mode) {
    return mode == Mode::pair || mode == Mode::sameCam || mode == Mode::oneRun;
}

// Whether a pair run has the clods of dirt: the eyes with nothing else beside the wall.
bool hasClods(Mode mode) {
    return mode == Mode::pair || mode == Mode::sameCam || mode == Mode::oneRun;
}

// Whether a run shows the performance view.
bool showsPerformance(Mode mode) {
    return mode == Mode::perf || mode == Mode::vrPerf;
}

// Whether a run opens the mod's settings menu.
bool opensMenu(Mode mode) {
    return mode == Mode::menu || mode == Mode::vrMenu;
}

// Whether a run is without the headset: the mod works on the flat game.
bool isFlat(Mode mode) {
    return mode == Mode::flat || mode == Mode::flatTaa || mode == Mode::menu || mode == Mode::perf ||
           mode == Mode::flatCap;
}

// Whether a run has the mod smooth the eyes over frames, with NVIDIA's DLSS or its own pass: these runs have the
// wall.
bool overFrames(Mode mode) {
    return mode == Mode::dlaa || mode == Mode::dlss || mode == Mode::taa || mode == Mode::fsr;
}

// The fake headset's eyes, in pixels, as the checks of the pictures are made for.
constexpr int kEyeWidth = 100;
constexpr int kEyeHeight = 110;

// The game's window, in pixels: 64 x 64, or what DTVR_FAKE_WINDOW says by hand.
FakeEyeSize windowSize() {
    return sizeByHand("DTVR_FAKE_WINDOW", {.width = kWindowSize, .height = kWindowSize});
}

// Whether the fake headset's eyes or the window have another size, by hand (DTVR_FAKE_EYE, DTVR_FAKE_WINDOW): the
// pictures are then not checked.
bool eyesByHand() {
    return fakeEyeSize().width != kEyeWidth || fakeEyeSize().height != kEyeHeight ||
           windowSize().width != kWindowSize || windowSize().height != kWindowSize;
}

// What a variable of the environment says by hand; empty without it, or when it is longer than a line.
std::string byHand(const char *variable) {
    std::array<char, 256> text{};
    const DWORD length = GetEnvironmentVariableA(variable, text.data(), static_cast<DWORD>(text.size()));
    return length < text.size() ? std::string(text.data(), length) : std::string();
}

// How many frames the game draws: 400, or more by hand (DTVR_FAKE_FRAMES), for measuring.
int framesToDraw() {
    const std::string wanted = byHand("DTVR_FAKE_FRAMES");
    int frames = kFrames;
    constexpr int kMostFrames = 1'000'000;
    if (std::from_chars(wanted.data(), wanted.data() + wanted.size(), frames).ec != std::errc()) {
        return kFrames;
    }
    return std::clamp(frames, kFrames, kMostFrames);
}

// By hand, for measuring (DTVR_FAKE_STABLE): the graphics card's clock held still, so that its times are the same
// from run to run. Direct3D 12 does that on a PC in Windows' developer mode, for as long as the device that asked
// lives. A device of this program's own, on the graphics card SDL draws with: where Windows refuses, it removes the
// device that asked. nullptr: not asked for.
Microsoft::WRL::ComPtr<ID3D12Device> stableClock() {
    Microsoft::WRL::ComPtr<IDXGIFactory6> factory;
    Microsoft::WRL::ComPtr<IDXGIAdapter1> card;
    Microsoft::WRL::ComPtr<ID3D12Device> device;
    if (byHand("DTVR_FAKE_STABLE").empty()) {
        return nullptr;
    }
    HRESULT result = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if (SUCCEEDED(result)) {
        result = factory->EnumAdapterByGpuPreference(0, DXGI_GPU_PREFERENCE_HIGH_PERFORMANCE, IID_PPV_ARGS(&card));
    }
    if (SUCCEEDED(result)) {
        result = D3D12CreateDevice(card.Get(), D3D_FEATURE_LEVEL_11_0, IID_PPV_ARGS(&device));
    }
    if (SUCCEEDED(result)) {
        result = device->SetStablePowerState(TRUE);
    }
    std::printf("fake_game: the graphics card's clock is %s (result 0x%08lx)\n",
                SUCCEEDED(result) ? "held still" : "not held still: is Windows in developer mode?",
                static_cast<unsigned long>(result));
    return device;
}

// The colours of the scene, as bytes: red in the lowest, then green, blue and alpha. And the rows of the picture its
// parts are in, as fake_scene.hlsl draws them at the eyes' size.
constexpr std::uint32_t kYellow = 0xFF00FFFF;
constexpr std::uint32_t kGround = 0xFF0099FF;       // orange
constexpr std::uint32_t kFaintGround = 0xFF0091FF;  // an orange a little darker: no edge to the smoothing
constexpr std::uint32_t kLine = 0xFF003333;         // dark
constexpr std::uint32_t kWallLight = 0xFFFFFFFF;    // the stripes of the dlaa run's wall
constexpr std::uint32_t kWallDark = 0xFF4C1919;
constexpr int kCornerRows = 50;  // the hidden corner's edge is above this row, and nothing else
constexpr int kLineTop = 52;     // the thin line and what smoothing mixes beside it
constexpr int kLineBottom = 68;
constexpr int kGroundTop = 68;  // the edge of the ground, and what smoothing mixes beside it
constexpr int kGroundBottom = 80;
constexpr int kFaintTop = 85;  // from here down, the ground and its faint edge only
// In the dlaa run: the frame in which the left eye's picture is looked at while the game's camera still stands, 50
// frames after the fake headset is put on, and how many frames before it another is taken, to compare.
constexpr int kParkedLook = 250;
constexpr int kParkedApart = 10;
// In the taa run: the frames after that in which the wall moves aside on its own, by a pixel or so a frame, as a
// machine that drives by: the mod only knows how the camera moves. The camera still stands.
constexpr int kSlideFrom = 252;
constexpr int kSlideFrames = 8;
constexpr double kSlidePerFrame = 0.1;  // metres

// Looks along -z, so the eyes are apart along x.
constexpr GameCamera kCamera{.position = {kCameraX, 2.0, 5.0, 0.0},
                             .yaw = 0.0f,
                             .pitch = 0.0f,
                             .fovDegrees = 60.0f,
                             .roll = 0.0f,
                             .nearM = 0.3f,
                             .farM = 2000.0f,
                             .padding = {}};

// In the vrpictures run, what the renderer was called with for the pictures of the modded machines.
struct PicturesSeen {
    int made = 0;
    int drawn = 0;
    int asAsked = 0;  // of those drawn, with the camera the game gave
};

struct Game {
    SDL_GPUDevice *device = nullptr;
    SDL_Window *window = nullptr;
    SDL_GPUTexture *picture = nullptr;
    SDL_GPUTexture *oldPicture = nullptr;  // the one before the swap, still drawn into
    SDL_GPUTexture *depth = nullptr;       // of the picture's size
    // In the pair runs: the scene's picture, read into the final one by a pass of its own; the shared depth drawn
    // first; the pole's places and their upload; and the pipelines of the pole and of that last pass.
    SDL_GPUTexture *scenePicture = nullptr;
    SDL_GPUTexture *shared = nullptr;
    SDL_GPUBuffer *pole = nullptr;
    SDL_GPUTransferBuffer *poleUpload = nullptr;
    SDL_GPUGraphicsPipeline *polePipeline = nullptr;
    SDL_GPUGraphicsPipeline *post = nullptr;
    SDL_GPUSampler *point = nullptr;
    // In those with clods: the compute shader that leaves out those not in view, its list of the others and the
    // arguments of their draw, and the pipeline that draws them.
    SDL_GPUComputePipeline *clodCull = nullptr;
    SDL_GPUBuffer *clodList = nullptr;
    SDL_GPUBuffer *clodDraw = nullptr;
    SDL_GPUGraphicsPipeline *clods = nullptr;
    PicturesSeen *pictures = nullptr;  // in the renderer of the pictures only
    // In the cap runs: the pictures of the cab's two mirrors are drawn into these, one after the other.
    SDL_GPUTexture *mirrorPicture = nullptr;
    SDL_GPUTexture *mirrorDepth = nullptr;
    SDL_GPUGraphicsPipeline *scene = nullptr;  // draws yellow where nothing is nearer
    SDL_GPUGraphicsPipeline *wall = nullptr;   // in the dlaa run: draws the wall that stands in the world
    std::vector<std::uint32_t> parkedEarlier;  // in the dlaa run: the left eye's picture while the camera stands,
    std::vector<std::uint32_t> parked;         // and ten frames later
    std::vector<std::uint32_t> slid;           // in the taa run: in the last frame in which the wall moved aside
    bool eyesWereRight = true;                 // at each change of the picture
    Uint32 width = 0;
    Uint32 height = 0;
    int frame = 0;
    Mode mode = Mode::flat;
    const char *logFile = nullptr;  // the mod's
    bool readWhileParked = false;   // the seat, from memory
    bool flatIsRight = false;       // the picture has the window's shape while the headset is off
    // In the menu run, what the game saw of a key pressed while the mod's menu was open.
    bool keyDownSeen = false;  // its press: it must not
    bool keyUpSeen = false;    // its release: it must, so that no key stays held in the game
    bool keyHeldSeen = false;  // held, in the keyboard's state: it must not
    // In the vrmenu run, while the menu was open: the headset was shown it on a panel of its own, 1 m wide, in front of
    // the interface's, and not the game's cursor.
    bool menuPanelShown = false;
    // In the vrperf run: the performance view on its panel, without and with its legend, and the display periods the
    // fake headset had skipped as its key showed it and as it hid it.
    bool viewPanelShown = false;
    bool legendPanelShown = false;
    int droppedAtShow = -1;
    int droppedAtHide = -1;
    // The game's clocks as it read them at the start of each frame, as its frame timer: the last readings, whether one
    // went back, how far SDL's counter was from Windows' at most (milliseconds), and in the vrclock run the steps of
    // the counter once the headset is on, milliseconds.
    std::array<Uint64, 3> clocks{};
    bool clockWentBack = false;
    double farthestClockMs = 0.0;
    std::vector<double> timerSteps;
    // The frames that ended once the headset was on, and those after which the headset's next frame was begun already.
    int endsLooked = 0;
    int endsWaitedAhead = 0;
    // In the cap runs: SDL's clock at the start of the first and the last frame measured, nanoseconds.
    Uint64 capFromNs = 0;
    Uint64 capToNs = 0;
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
using ViewBlock = std::array<float, dtvr::stereo::kViewBlockFloats>;

// aspect: the picture's width over its height.
ViewBlock viewBlock(const GameCamera &camera, double aspect) {
    constexpr std::size_t kInverseAt = 16;
    constexpr std::size_t kViewAt = 48;
    const dtvr::Matrix4 view = dtvr::rotationMatrix(dtvr::inverse(dtvr::aboutUp(-static_cast<double>(camera.yaw)) *
                                                                  dtvr::aboutRight(static_cast<double>(camera.pitch))));
    const double upright = std::tan(static_cast<double>(camera.fovDegrees) * std::numbers::pi / 360.0);
    const auto high = static_cast<float>(1.0 / upright);
    const auto wide = static_cast<float>(1.0 / (upright * aspect));
    const dtvr::Matrix4 projection{wide, 0.0f, 0.0f, 0.0f,  0.0f, high, 0.0f, 0.0f,
                                   0.0f, 0.0f, 0.0f, -1.0f, 0.0f, 0.0f, 0.5f, 0.0f};
    ViewBlock block{};
    std::ranges::copy(dtvr::multiply(projection, view), block.begin());
    std::ranges::copy(projection, block.begin() + kInverseAt);
    std::ranges::copy(view, block.begin() + kViewAt);
    return block;
}

__declspec(noinline) void uploadView(SDL_GPUCommandBuffer *commands, const GameCamera &camera, double aspect) {
    const ViewBlock block = viewBlock(camera, aspect);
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

// The wall of the dlaa run: 5 m wide and tall, 6 m ahead of where the camera stands at first, facing it, turned by
// 0.2 radians about the line to it so that its edges slant, and `aside` metres to the right of there. Its corners from
// the camera, for the wall's shader.
void uploadWall(SDL_GPUCommandBuffer *commands, const GameCamera &eye, double aside) {
    constexpr double kAhead = 6.0;  // metres
    constexpr double kHalf = 2.5;
    constexpr double kTurn = 0.2;
    constexpr std::size_t kCorners = 4;
    const std::array<double, 3> middle{kCamera.position[0] + aside, kCamera.position[1], kCamera.position[2] - kAhead};
    const std::array<double, 3> right{kHalf * std::cos(kTurn), kHalf * std::sin(kTurn), 0.0};
    const std::array<double, 3> above{-kHalf * std::sin(kTurn), kHalf * std::cos(kTurn), 0.0};
    std::array<float, kCorners * 4> corners{};
    for (std::size_t corner = 0; corner < kCorners; corner++) {
        const double along = (corner & 1U) != 0 ? 1.0 : -1.0;
        const double upwards = corner >= 2 ? 1.0 : -1.0;
        for (std::size_t i = 0; i < 3; i++) {
            corners.at(corner * 4 + i) =
                static_cast<float>(middle.at(i) + along * right.at(i) + upwards * above.at(i) - eye.position.at(i));
        }
    }
    SDL_PushGPUVertexUniformData(commands, 1, corners.data(), sizeof corners);
}

// The cab's mirrors in the cap runs: the left and the right one, from the driver's head when it looks ahead, metres,
// each looking straight back.
constexpr std::array<dtvr::Vector3, 2> kCabMirrors{{{-1.0, 0.0, -0.6}, {1.0, 0.0, -0.6}}};

// The view-projection the game draws a mirror's picture with, for a glass at centre from the eye that looks along +z:
// only its last row, (n, -(1 + k) c.n), and its place aside are as the game's.
dtvr::Matrix4 mirrorView(const dtvr::Vector3 &centre) {
    constexpr double kWider = 1.1;  // 1 + k: ten times as wide as flat
    return {-1.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            1.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            1.0f,
            static_cast<float>(centre.x),
            0.0f,
            0.5f,
            static_cast<float>(-kWider * centre.z)};
}

// The passes of the mirrors' pictures, before the scene, as the game draws them: each with a view block of its own.
void drawMirrors(const Game &game, SDL_GPUCommandBuffer *commands, const GameCamera &eye) {
    constexpr std::size_t kViewFloats = 532;
    constexpr std::size_t kInverseAt = 16;
    constexpr std::size_t kViewAt = 48;
    const Drawn &driver = drawnList().at(driverAt());
    for (const dtvr::Vector3 &mirror : kCabMirrors) {
        SDL_GPUColorTargetInfo target{};
        target.texture = game.mirrorPicture;
        target.load_op = SDL_GPU_LOADOP_CLEAR;
        target.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPUDepthStencilTargetInfo depth{};
        depth.texture = game.mirrorDepth;
        depth.load_op = SDL_GPU_LOADOP_CLEAR;
        depth.store_op = SDL_GPU_STOREOP_STORE;
        SDL_GPURenderPass *const pass = SDL_BeginGPURenderPass(commands, &target, 1, &depth);
        const dtvr::Vector3 centre{driver.place[0] + mirror.x - eye.position[0], mirror.y,
                                   driver.place[2] + mirror.z - eye.position[2]};
        const dtvr::Matrix4 view = mirrorView(centre);
        std::array<float, kViewFloats> block{};
        std::ranges::copy(view, block.begin());
        std::ranges::copy(view, block.begin() + kInverseAt);
        std::ranges::copy(dtvr::rotationMatrix(dtvr::aboutUp(std::numbers::pi)), block.begin() + kViewAt);
        SDL_PushGPUVertexUniformData(commands, 0, block.data(), sizeof block);
        SDL_EndGPURenderPass(pass);
    }
}

// The block the glasses are drawn with, in the scene: their pictures' view-projections, centres and normals.
void uploadGlasses(SDL_GPUCommandBuffer *commands, const GameCamera &eye) {
    constexpr std::size_t kCentresAt = dtvr::stereo::kMostMirrors * std::tuple_size_v<dtvr::Matrix4>;
    constexpr std::size_t kNormalsAt = kCentresAt + dtvr::stereo::kMostMirrors * 4;
    constexpr Uint32 kFreeSlot = 2;  // not the wall's
    const Drawn &driver = drawnList().at(driverAt());
    std::array<float, dtvr::stereo::kGlassBlockFloats> block{};
    for (std::size_t i = 0; i < kCabMirrors.size(); i++) {
        const dtvr::Vector3 centre{driver.place[0] + kCabMirrors.at(i).x - eye.position[0], kCabMirrors.at(i).y,
                                   driver.place[2] + kCabMirrors.at(i).z - eye.position[2]};
        const dtvr::Matrix4 view = mirrorView(centre);
        std::ranges::copy(view, block.begin() + static_cast<std::ptrdiff_t>(i * view.size()));
        block.at(kCentresAt + i * 4) = static_cast<float>(centre.x);
        block.at(kCentresAt + i * 4 + 1) = static_cast<float>(centre.y);
        block.at(kCentresAt + i * 4 + 2) = static_cast<float>(centre.z);
        block.at(kCentresAt + i * 4 + 3) = 1.0f;  // drawn
        block.at(kNormalsAt + i * 4 + 2) = 1.0f;
    }
    SDL_PushGPUVertexUniformData(commands, kFreeSlot, block.data(), sizeof block);
}

constexpr Uint32 kPoleCorners = 6;  // of its two triangles

// The pole of the pair runs: 10 cm wide and 80 cm tall, 1 m ahead of where the camera stands, facing it; or with
// `away`, 30 m to the side. Its corners from the camera into its vertex buffer, through an upload that SDL cycles, as
// a game uploads what it draws anew in each frame.
void uploadPole(const Game &game, SDL_GPUCommandBuffer *commands, const GameCamera &eye, bool away) {
    constexpr double kAhead = 1.0;  // metres
    constexpr double kHalfWidth = 0.05;
    constexpr double kHalfHeight = 0.4;
    constexpr double kAway = 30.0;
    constexpr std::array<std::size_t, kPoleCorners> kCorners{0, 1, 2, 2, 1, 3};
    std::array<float, std::size_t{kPoleCorners} * 4> corners{};
    for (std::size_t i = 0; i < kPoleCorners; i++) {
        const std::size_t corner = kCorners.at(i);
        const std::array<double, 3> place{
            kCamera.position[0] + ((corner & 1U) != 0 ? kHalfWidth : -kHalfWidth) + (away ? kAway : 0.0),
            kCamera.position[1] + (corner >= 2 ? kHalfHeight : -kHalfHeight), kCamera.position[2] - kAhead};
        for (std::size_t axis = 0; axis < 3; axis++) {
            corners.at(i * 4 + axis) = static_cast<float>(place.at(axis) - eye.position.at(axis));
        }
        corners.at(i * 4 + 3) = 1.0f;
    }
    void *const mapped = SDL_MapGPUTransferBuffer(game.device, game.poleUpload, true);
    if (mapped == nullptr) {
        return;
    }
    std::memcpy(mapped, corners.data(), sizeof corners);
    SDL_UnmapGPUTransferBuffer(game.device, game.poleUpload);
    SDL_GPUCopyPass *const copy = SDL_BeginGPUCopyPass(commands);
    const SDL_GPUTransferBufferLocation from{.transfer_buffer = game.poleUpload, .offset = 0};
    const SDL_GPUBufferRegion into{.buffer = game.pole, .offset = 0, .size = sizeof corners};
    SDL_UploadToGPUBuffer(copy, &from, &into, true);
    SDL_EndGPUCopyPass(copy);
}

// In the pair runs, before the scene: a pass of depth alone, of its own size, as the game's shadows are: shared by both
// eyes, never played again.
void drawShared(const Game &game, SDL_GPUCommandBuffer *commands) {
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = game.shared;
    depth.clear_depth = 0.0f;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_STORE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_EndGPURenderPass(SDL_BeginGPURenderPass(commands, nullptr, 0, &depth));
}

// In the pair runs, after the scene: its picture read into the final one, whole.
void drawPost(const Game &game, SDL_GPUCommandBuffer *commands) {
    SDL_GPUColorTargetInfo target{};
    target.texture = game.picture;
    target.load_op = SDL_GPU_LOADOP_DONT_CARE;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, game.post);
    const SDL_GPUTextureSamplerBinding read{.texture = game.scenePicture, .sampler = game.point};
    SDL_BindGPUFragmentSamplers(pass, 0, &read, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

// How far the wall has moved aside on its own by a frame, metres: only in the taa run.
double wallAside(const Game &game) {
    return game.mode == Mode::taa ? kSlidePerFrame * std::clamp(game.frame - kSlideFrom + 1, 0, kSlideFrames) : 0.0;
}

// How much blue the picture of a frame has, of 255.
Uint8 blueAt(int frame) {
    if (frame < kTinted) {
        return kNoBlue;
    }
    return frame == kSwapped ? kSwapBlue : kAllBlue;
}

// The camera of the pictures of modded machines: beside the scene's, so that no other is taken for it.
constexpr GameCamera kPictureCamera{.position = {kCameraX - 3.0, 4.0, 9.0, 0.0},
                                    .yaw = 0.4f,
                                    .pitch = -0.2f,
                                    .fovDegrees = 30.0f,
                                    .roll = 0.0f,
                                    .nearM = 0.3f,
                                    .farM = 200.0f,
                                    .padding = {}};

void notePicture(PicturesSeen &seen, const GameCamera &camera) {
    seen.drawn++;
    seen.asAsked += camera.position == kPictureCamera.position && camera.yaw == kPictureCamera.yaw &&
                            camera.pitch == kPictureCamera.pitch && camera.fovDegrees == kPictureCamera.fovDegrees
                        ? 1
                        : 0;
}

// The row of clods: 4 m under the camera and 3 m ahead of where it stood at first, wider than both eyes see at the end.
constexpr Uint32 kClods = 65;

// Before the scene, once in each run of the renderer, as the game does.
void cullClods(const Game &game, SDL_GPUCommandBuffer *commands, const GameCamera &camera, double aspect) {
    constexpr double kApart = 0.5;  // metres
    constexpr double kBelow = 4.0;
    constexpr double kAhead = 3.0;

    struct Row {
        std::array<float, 4> first{};
        Uint32 count = kClods;
        std::array<Uint32, 3> padding{};
    };

    const Row row{.first = {static_cast<float>(kCameraX - kApart * (kClods - 1) / 2.0 - camera.position[0]),
                            static_cast<float>(kCamera.position[1] - kBelow - camera.position[1]),
                            static_cast<float>(kCamera.position[2] - kAhead - camera.position[2]),
                            static_cast<float>(kApart)}};
    const ViewBlock block = viewBlock(camera, aspect);
    std::array<SDL_GPUStorageBufferReadWriteBinding, 2> written{};
    written[0].buffer = game.clodList;
    written[0].cycle = true;
    written[1].buffer = game.clodDraw;
    written[1].cycle = true;
    SDL_GPUComputePass *const pass =
        SDL_BeginGPUComputePass(commands, nullptr, 0, written.data(), static_cast<Uint32>(written.size()));
    SDL_BindGPUComputePipeline(pass, game.clodCull);
    SDL_PushGPUComputeUniformData(commands, 0, block.data(), sizeof block);
    SDL_PushGPUComputeUniformData(commands, 1, &row, sizeof row);
    SDL_DispatchGPUCompute(pass, 1, 1, 1);
    SDL_EndGPUComputePass(pass);
}

// With the arguments of the game's renderer.
// NOLINTNEXTLINE(misc-const-correctness): the signature is the game's
__declspec(noinline) void render(void *renderer, void *commandBuffer, void * /*world*/, const GameCamera *camera,
                                 float /*time*/, void * /*postCommands*/) {
    const auto *game = static_cast<const Game *>(renderer);
    auto *commands = static_cast<SDL_GPUCommandBuffer *>(commandBuffer);
    const bool pairRun = isPairRun(game->mode);
    const double aspect = static_cast<double>(game->width) / game->height;
    if (game->pictures != nullptr) {
        notePicture(*game->pictures, *camera);
    }
    if (game->clodCull != nullptr) {
        cullClods(*game, commands, *camera, aspect);
    }
    if (pairRun) {
        drawShared(*game, commands);
        uploadPole(*game, commands, *camera, false);
    }
    const bool mirrors = game->mirrorPicture != nullptr && camera->nearM == kCabNear;
    if (mirrors) {
        drawMirrors(*game, commands, *camera);
    }
    uploadView(commands, *camera, aspect);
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
    target.texture = pairRun ? game->scenePicture : game->picture;
    target.clear_color = {camera->position[0] < kCameraX ? 1.0f : 0.0f, camera->position[0] > kCameraX ? 1.0f : 0.0f,
                          static_cast<float>(blueAt(game->frame)) / static_cast<float>(kAllBlue), 1.0f};
    if (isPairRun(game->mode)) {
        constexpr float kGrey = 0.2f;  // whatever the camera: the eyes are told apart by what they see
        target.clear_color = {kGrey, kGrey, target.clear_color.b, 1.0f};
    }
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
    if (mirrors) {
        uploadGlasses(commands, *camera);
    }
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    if (game->wall != nullptr) {
        constexpr Uint32 kWallCorners = 6;  // of its two triangles
        uploadView(commands, *camera, aspect);
        uploadWall(commands, *camera, wallAside(*game));
        SDL_BindGPUGraphicsPipeline(pass, game->wall);
        SDL_DrawGPUPrimitives(pass, kWallCorners, 1, 0, 0);
        if (pairRun) {
            if (game->clods != nullptr) {
                SDL_BindGPUGraphicsPipeline(pass, game->clods);
                SDL_BindGPUVertexStorageBuffers(pass, 0, &game->clodList, 1);
                SDL_DrawGPUPrimitivesIndirect(pass, game->clodDraw, 0, 1);
            }
            SDL_BindGPUGraphicsPipeline(pass, game->polePipeline);
            const SDL_GPUBufferBinding places{.buffer = game->pole, .offset = 0};
            SDL_BindGPUVertexBuffers(pass, 0, &places, 1);
            SDL_DrawGPUPrimitives(pass, kPoleCorners, 1, 0, 0);
        }
    }
    SDL_EndGPURenderPass(pass);
    if (pairRun) {
        uploadPole(*game, commands, *camera, true);
        drawPost(*game, commands);
    }
}

// The pipeline of the scene: one triangle over the whole picture, with the depth test of reversed depth. Or, with
// `wall`, the pipeline of the wall, which is further away than the scene's yellow and is drawn over it all the same,
// with its own depth: it reads the game's view and its corners.
SDL_GPUGraphicsPipeline *scenePipeline(SDL_GPUDevice *device, bool wall) {
    SDL_GPUShaderCreateInfo code{};
    code.format = SDL_GPU_SHADERFORMAT_DXIL;
    code.code = wall ? kFakeWallVertexShader.data() : kFakeSceneVertexShader.data();
    code.code_size = wall ? kFakeWallVertexShader.size() : kFakeSceneVertexShader.size();
    code.entrypoint = wall ? "wallVertexMain" : "vertexMain";
    code.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    code.num_uniform_buffers = wall ? 2 : 0;
    SDL_GPUShader *vertexShader = SDL_CreateGPUShader(device, &code);
    code.code = wall ? kFakeWallPixelShader.data() : kFakeScenePixelShader.data();
    code.code_size = wall ? kFakeWallPixelShader.size() : kFakeScenePixelShader.size();
    code.entrypoint = wall ? "wallPixelMain" : "pixelMain";
    code.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    code.num_uniform_buffers = 0;
    SDL_GPUShader *pixelShader = SDL_CreateGPUShader(device, &code);
    SDL_GPUColorTargetDescription colour{};
    colour.format = kPictureFormat;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader;
    info.fragment_shader = pixelShader;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.depth_stencil_state.compare_op = wall ? SDL_GPU_COMPAREOP_ALWAYS : SDL_GPU_COMPAREOP_GREATER;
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

SDL_GPUTexture *newPicture(const Game &game);

// The pair runs' own: the pole's pipeline, from its vertex buffer, over everything; and the last pass's, which reads
// the scene's picture into the final one.
SDL_GPUGraphicsPipeline *pairPipeline(SDL_GPUDevice *device, bool pole) {
    SDL_GPUShaderCreateInfo code{};
    code.format = SDL_GPU_SHADERFORMAT_DXIL;
    code.code = pole ? kFakePoleVertexShader.data() : kFakeSceneVertexShader.data();
    code.code_size = pole ? kFakePoleVertexShader.size() : kFakeSceneVertexShader.size();
    code.entrypoint = pole ? "poleVertexMain" : "vertexMain";
    code.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    code.num_uniform_buffers = pole ? 1 : 0;
    SDL_GPUShader *vertexShader = SDL_CreateGPUShader(device, &code);
    code.code = pole ? kFakePolePixelShader.data() : kFakePostPixelShader.data();
    code.code_size = pole ? kFakePolePixelShader.size() : kFakePostPixelShader.size();
    code.entrypoint = pole ? "polePixelMain" : "postPixelMain";
    code.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    code.num_uniform_buffers = 0;
    code.num_samplers = pole ? 0 : 1;
    SDL_GPUShader *pixelShader = SDL_CreateGPUShader(device, &code);
    SDL_GPUColorTargetDescription colour{};
    colour.format = kPictureFormat;
    const SDL_GPUVertexBufferDescription buffer{
        .slot = 0, .pitch = 4 * sizeof(float), .input_rate = SDL_GPU_VERTEXINPUTRATE_VERTEX, .instance_step_rate = 0};
    const SDL_GPUVertexAttribute place{
        .location = 0, .buffer_slot = 0, .format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4, .offset = 0};
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader;
    info.fragment_shader = pixelShader;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    if (pole) {
        info.vertex_input_state = {.vertex_buffer_descriptions = &buffer,
                                   .num_vertex_buffers = 1,
                                   .vertex_attributes = &place,
                                   .num_vertex_attributes = 1};
        info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_ALWAYS;
        info.depth_stencil_state.enable_depth_test = true;
        info.target_info.depth_stencil_format = kDepthFormat;
        info.target_info.has_depth_stencil_target = true;
    }
    info.target_info.color_target_descriptions = &colour;
    info.target_info.num_color_targets = 1;
    SDL_GPUGraphicsPipeline *pipeline =
        vertexShader != nullptr && pixelShader != nullptr ? SDL_CreateGPUGraphicsPipeline(device, &info) : nullptr;
    SDL_ReleaseGPUShader(device, vertexShader);
    SDL_ReleaseGPUShader(device, pixelShader);
    return pipeline;
}

// What draws the clods, of the pole's colour, and what leaves out those not in view. Whether it was made.
bool openClods(Game &game) {
    SDL_GPUComputePipelineCreateInfo cull{};
    cull.format = SDL_GPU_SHADERFORMAT_DXIL;
    cull.code = kFakeClodCullShader.data();
    cull.code_size = kFakeClodCullShader.size();
    cull.entrypoint = "clodCullMain";
    cull.num_readwrite_storage_buffers = 2;
    cull.num_uniform_buffers = 2;
    cull.threadcount_x = 1;
    cull.threadcount_y = 1;
    cull.threadcount_z = 1;
    game.clodCull = SDL_CreateGPUComputePipeline(game.device, &cull);
    const SDL_GPUBufferCreateInfo list{.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE |
                                                SDL_GPU_BUFFERUSAGE_GRAPHICS_STORAGE_READ,
                                       .size = kClods * static_cast<Uint32>(sizeof(std::array<float, 4>)),
                                       .props = 0};
    game.clodList = SDL_CreateGPUBuffer(game.device, &list);
    const SDL_GPUBufferCreateInfo draw{.usage =
                                           SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE | SDL_GPU_BUFFERUSAGE_INDIRECT,
                                       .size = sizeof(SDL_GPUIndirectDrawCommand),
                                       .props = 0};
    game.clodDraw = SDL_CreateGPUBuffer(game.device, &draw);
    SDL_GPUShaderCreateInfo code{};
    code.format = SDL_GPU_SHADERFORMAT_DXIL;
    code.code = kFakeClodVertexShader.data();
    code.code_size = kFakeClodVertexShader.size();
    code.entrypoint = "clodVertexMain";
    code.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    code.num_storage_buffers = 1;
    code.num_uniform_buffers = 1;
    SDL_GPUShader *const vertexShader = SDL_CreateGPUShader(game.device, &code);
    code.code = kFakePolePixelShader.data();
    code.code_size = kFakePolePixelShader.size();
    code.entrypoint = "polePixelMain";
    code.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    code.num_storage_buffers = 0;
    code.num_uniform_buffers = 0;
    SDL_GPUShader *const pixelShader = SDL_CreateGPUShader(game.device, &code);
    SDL_GPUColorTargetDescription colour{};
    colour.format = kPictureFormat;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader;
    info.fragment_shader = pixelShader;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_ALWAYS;
    info.depth_stencil_state.enable_depth_test = true;
    info.target_info.depth_stencil_format = kDepthFormat;
    info.target_info.has_depth_stencil_target = true;
    info.target_info.color_target_descriptions = &colour;
    info.target_info.num_color_targets = 1;
    game.clods =
        vertexShader != nullptr && pixelShader != nullptr ? SDL_CreateGPUGraphicsPipeline(game.device, &info) : nullptr;
    SDL_ReleaseGPUShader(game.device, vertexShader);
    SDL_ReleaseGPUShader(game.device, pixelShader);
    return game.clodCull != nullptr && game.clodList != nullptr && game.clodDraw != nullptr && game.clods != nullptr;
}

// What only the pair runs draw with. Whether it was made.
bool openPairRun(Game &game) {
    constexpr Uint32 kSharedSize = 32;  // pixels: no size of the eye's
    SDL_GPUTextureCreateInfo shared{};
    shared.format = kDepthFormat;
    shared.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET;
    shared.width = kSharedSize;
    shared.height = kSharedSize;
    shared.layer_count_or_depth = 1;
    shared.num_levels = 1;
    game.shared = SDL_CreateGPUTexture(game.device, &shared);
    constexpr auto kPoleBytes = static_cast<Uint32>(std::size_t{kPoleCorners} * 4 * sizeof(float));
    const SDL_GPUBufferCreateInfo pole{.usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = kPoleBytes, .props = 0};
    game.pole = SDL_CreateGPUBuffer(game.device, &pole);
    const SDL_GPUTransferBufferCreateInfo upload{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = kPoleBytes, .props = 0};
    game.poleUpload = SDL_CreateGPUTransferBuffer(game.device, &upload);
    game.polePipeline = pairPipeline(game.device, true);
    game.post = pairPipeline(game.device, false);
    SDL_GPUSamplerCreateInfo point{};
    point.min_filter = SDL_GPU_FILTER_NEAREST;
    point.mag_filter = SDL_GPU_FILTER_NEAREST;
    game.point = SDL_CreateGPUSampler(game.device, &point);
    game.scenePicture = newPicture(game);
    return game.shared != nullptr && game.pole != nullptr && game.poleUpload != nullptr &&
           game.polePipeline != nullptr && game.post != nullptr && game.point != nullptr &&
           game.scenePicture != nullptr;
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

SDL_GPUTexture *newDepth(const Game &game);

// What only the cap runs draw their mirrors with. Whether it was made.
bool openMirrors(Game &game) {
    constexpr Uint32 kMirrorSize = 32;  // pixels: no size of the eye's
    Game sized;
    sized.device = game.device;
    sized.width = kMirrorSize;
    sized.height = kMirrorSize;
    game.mirrorPicture = newPicture(sized);
    game.mirrorDepth = newDepth(sized);
    return game.mirrorPicture != nullptr && game.mirrorDepth != nullptr;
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
        if (isPairRun(game->mode)) {
            SDL_ReleaseGPUTexture(game->device, game->scenePicture);
            game->scenePicture = newPicture(*game);
        }
    }
}

// As in the game: in the main menu each frame the size, then the scene.
__declspec(noinline) void drawMenu(Game &game, SDL_GPUCommandBuffer *commands, float time) {
    const GameCamera camera = kCamera;
    resize(&game, windowSize().width, windowSize().height, 1.0f);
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
    if (overFrames(game.mode)) {
        // And up and down, 3 m in 20 frames each way: the wall then moves across the picture, by half a pixel to more
        // than one in a frame, also in the last frame.
        constexpr double kRisePerFrame = 0.15;  // metres
        constexpr int kEachWay = 20;            // frames
        const int since = std::max(game.frame - kParkedUntil, 0) % (2 * kEachWay);
        camera.position[1] += kRisePerFrame * (since < kEachWay ? since : 2 * kEachWay - since);
    }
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

PicturesSeen &picturesSeen() {
    static PicturesSeen seen;
    return seen;
}

// Whether the game makes pictures of modded machines in a frame, and draws no scene.
bool makesPictures(const Game &game) {
    constexpr int kFrom = 280;
    constexpr int kPictures = 5;
    return game.mode == Mode::vrPictures && game.frame >= kFrom && game.frame < kFrom + kPictures;
}

// Like the game's function that makes the picture of a modded machine: with a renderer of its own, whose images are
// larger than the eyes', in a command buffer of its own, and a line for the game's log.
__declspec(noinline) void makePicture(Game &game, float time) {
    constexpr Uint32 kWidth = 256;
    constexpr Uint32 kHeight = 144;
    Game stage;
    stage.device = game.device;
    stage.scene = game.scene;
    stage.pictures = &picturesSeen();
    resize(&stage, kWidth, kHeight, 1.0f);
    SDL_GPUCommandBuffer *const commands = SDL_AcquireGPUCommandBuffer(game.device);
    render(&stage, commands, nullptr, &kPictureCamera, time, nullptr);
    SDL_SubmitGPUCommandBuffer(commands);
    SDL_ReleaseGPUTexture(game.device, stage.picture);
    SDL_ReleaseGPUTexture(game.device, stage.depth);
    picturesSeen().made++;
    std::printf("mod picture: '%s', %u x %u\n", "fake machine", kWidth, kHeight);
    game.frame++;
}

// In the vrpictures run, each picture was drawn once, as the game asked; else none was made.
bool picturesWereRight(const Game &game, const std::string &log) {
    const PicturesSeen &seen = picturesSeen();
    const bool said = log.find("stereo: the game makes pictures of its modded machines") != std::string::npos;
    if (game.mode != Mode::vrPictures) {
        return !said;
    }
    std::printf("fake_game: %d pictures of modded machines, drawn %d times, %d of them as the game asked\n", seen.made,
                seen.drawn, seen.asAsked);
    return said && seen.made > 0 && seen.drawn == seen.made && seen.asAsked == seen.made &&
           log.find("256 x 144 pixels per eye") == std::string::npos;
}

// The headset's panels while the menu is open: the interface's and the menu's, 1 m wide, nearer, and no cursor.
bool menuPanelIsRight() {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto panels = reinterpret_cast<decltype(&fakeHeadsetPanels)>(GetProcAddress(headset, "fakeHeadsetPanels"));
    const auto panel = reinterpret_cast<decltype(&fakeHeadsetPanel)>(GetProcAddress(headset, "fakeHeadsetPanel"));
    if (panels == nullptr || panel == nullptr || panels() != 2) {
        std::printf("fake_game: FAILED: with the menu open the headset was shown %d panels\n",
                    panels != nullptr ? panels() : -1);
        return false;
    }
    FakePanel sheet;
    FakePanel menu;
    panel(0, &sheet);
    panel(1, &menu);
    std::printf("fake_game: menu %g x %g m at %g %g %g, middle pixel %08x\n", menu.width, menu.height, menu.x, menu.y,
                menu.z, menu.middle);
    constexpr float kMenuWidth = 1.0f;  // metres
    return menu.width == kMenuWidth && menu.height < menu.width && menu.z > sheet.z && menu.middle != 0;
}

// A key pressed or let go on the game's window, as Windows tells the window: SDL takes it into its keyboard's state
// and its events as it does a key of the player's. virtualKey: Windows' code; scancode: the key's place (set 1), with
// extended for the arrows.
void sendKey(SDL_Window *window, WPARAM virtualKey, unsigned scancode, bool extended, bool down) {
    auto *const hwnd = static_cast<HWND>(
        SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr));
    constexpr unsigned kScancodeAt = 16;
    constexpr unsigned kExtended = 1U << 24U;
    constexpr unsigned kReleased = 0xC0000000U;  // it was down, and goes up
    const unsigned place = 1U | (scancode << kScancodeAt) | (extended ? kExtended : 0U) | (down ? 0U : kReleased);
    PostMessageW(hwnd, down ? WM_KEYDOWN : WM_KEYUP, virtualKey, static_cast<LPARAM>(place));
}

// A panel's picture as a PNG file in the current folder, to look at. Nothing is tested with it.
void savePanel(int index, const char *file) {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto picture =
        reinterpret_cast<decltype(&fakeHeadsetPanelPicture)>(GetProcAddress(headset, "fakeHeadsetPanelPicture"));
    int width = 0;
    const int count = picture != nullptr ? picture(index, nullptr, 0, &width) : 0;
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(count));
    constexpr int kBytes = 4;
    SDL_Surface *const surface =
        count == 0 || width == 0 || picture(index, pixels.data(), count, &width) != count
            ? nullptr
            : SDL_CreateSurfaceFrom(width, count / width, SDL_PIXELFORMAT_RGBA32, pixels.data(), width * kBytes);
    if (surface == nullptr || !SDL_SavePNG(surface, file)) {
        std::printf("fake_game: no picture written: %s\n", SDL_GetError());
    }
    SDL_DestroySurface(surface);
}

// The headset's panel of the performance view: fixed to the head where the mod puts it (performancePanel, in the head's
// space), without or with its legend, and never in both of its places; drawn in its middle. Its picture goes to the
// file.
bool performancePanelIsRight(bool legend, const char *file) {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto panels = reinterpret_cast<decltype(&fakeHeadsetPanels)>(GetProcAddress(headset, "fakeHeadsetPanels"));
    const auto panel = reinterpret_cast<decltype(&fakeHeadsetPanel)>(GetProcAddress(headset, "fakeHeadsetPanel"));
    if (panels == nullptr || panel == nullptr) {
        return false;
    }
    const auto placed = [](bool withLegend) {
        return dtvr::ui::performancePanel(dtvr::menu::kPerformanceAspect,
                                          withLegend ? dtvr::menu::kPerformanceGrowth : 1.0);
    };
    constexpr double kNear = 1e-4;  // metres
    const auto isAt = [](const FakePanel &shown, const dtvr::Panel &wanted) {
        return std::abs(shown.x - wanted.center.x) < kNear && std::abs(shown.y - wanted.center.y) < kNear &&
               std::abs(shown.z - wanted.center.z) < kNear && std::abs(shown.width - wanted.width) < kNear &&
               std::abs(shown.height - wanted.height) < kNear;
    };
    for (int i = 0; i < panels(); i++) {
        FakePanel shown;
        panel(i, &shown);
        if (isAt(shown, placed(!legend))) {
            std::puts("fake_game: FAILED: the headset was shown the performance view in its other place");
            return false;
        }
        if (isAt(shown, placed(legend))) {
            std::printf("fake_game: performance view %g x %g m at %g %g %g, middle pixel %08x\n", shown.width,
                        shown.height, shown.x, shown.y, shown.z, shown.middle);
            savePanel(i, file);
            return shown.middle != 0;
        }
    }
    std::printf("fake_game: FAILED: the headset was shown no performance view in %d panels\n", panels());
    return false;
}

// The display periods the fake headset has skipped so far; -1 without it.
int headsetDropped() {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto dropped = reinterpret_cast<decltype(&fakeHeadsetDropped)>(GetProcAddress(headset, "fakeHeadsetDropped"));
    return dropped != nullptr ? dropped() : -1;
}

// How many of the headset's frame calls came out of their order (xrWaitFrame, xrBeginFrame, xrEndFrame); 0 without
// the fake headset.
int headsetOutOfOrder() {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto outOfOrder =
        reinterpret_cast<decltype(&fakeHeadsetOutOfOrder)>(GetProcAddress(headset, "fakeHeadsetOutOfOrder"));
    const int count = outOfOrder != nullptr ? outOfOrder() : 0;
    if (count != 0) {
        std::printf("fake_game: FAILED: %d of the headset's frame calls came out of their order\n", count);
    }
    return count;
}

// Where the fake headset's frame is: 0 none waited for or begun, 1 waited for, 2 begun; -1 without it.
int headsetFrameState() {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto state =
        reinterpret_cast<decltype(&fakeHeadsetFrameState)>(GetProcAddress(headset, "fakeHeadsetFrameState"));
    return state != nullptr ? state() : -1;
}

// With the fake headset: in the vrwait run, the headset's next frame was waited for and begun as each of the game's
// frames ended, and the log says the mod waits there; in the other runs never.
bool waitWasRight(const Game &game, const std::string &log) {
    const bool atEnd = game.mode == Mode::vrWait;
    const bool said = log.find("headset: waits for its next frame at the end of each frame") != std::string::npos;
    std::printf("fake_game: the headset's next frame was begun already at the end of %d of %d frames\n",
                game.endsWaitedAhead, game.endsLooked);
    return game.endsLooked > 0 && game.endsWaitedAhead == (atEnd ? game.endsLooked : 0) && said == atEnd;
}

// In the performance runs, each frame: the events, as the game polls them; its key, F2, shows the view's
// legend, then hides both, which must write the settings file. In the vrperf run the key shows the view first, once the
// headset is put on; its panel is looked at without and with the legend, and the periods the fake headset skipped
// counted as it shows and as it hides, away from the frames it skips (every 40th from 200 on).
void playPerformance(Game &game) {
    constexpr int kShow = 222;
    constexpr int kLook = 258;
    constexpr int kLegend = 262;
    constexpr int kLookAtLegend = 298;
    constexpr int kHide = 302;
    constexpr unsigned kF2Place = 0x3C;  // set 1
    const bool inHeadset = game.mode == Mode::vrPerf;
    for (const int key : {inHeadset ? kShow : -1, kLegend, kHide}) {
        if (game.frame == key || game.frame == key + 2) {
            sendKey(game.window, VK_F2, kF2Place, false, game.frame == key);
        }
    }
    for (SDL_Event event; SDL_PollEvent(&event);) {
    }
    if (inHeadset && game.frame == kShow) {
        game.droppedAtShow = headsetDropped();
    }
    if (inHeadset && game.frame == kLook) {
        game.viewPanelShown = performancePanelIsRight(false, "fake_game_vrperf_view.png");
    }
    if (inHeadset && game.frame == kLookAtLegend) {
        game.legendPanelShown = performancePanelIsRight(true, "fake_game_vrperf_legend.png");
    }
    if (inHeadset && game.frame == kHide) {
        game.droppedAtHide = headsetDropped();
    }
}

// In the menu run, each frame: the events, as the game polls them, and the keys of the test, a frame or two apart, as
// Dear ImGui takes one press a frame. F3 opens the mod's menu; Down, to the first setting (First Person in VR's column:
// keyboard navigation starts on the first item it goes down to), Right to the Desktop column's, and Space turn it off
// there; in the vrmenu run the keypad's 2 and 5 turn it off in VR's column. W is pressed and let go while the menu is
// open, which the game must not see go down but must see go up; F3 closes the menu, which writes the settings file.
void playMenu(Game &game) {
    constexpr int kOpen = 200;
    constexpr int kKeys = 210;
    constexpr int kHidden = 230;
    constexpr int kClose = 240;

    struct Press {
        int frame;
        WPARAM virtualKey;
        unsigned scancode;
        bool extended;
    };

    // The vrmenu run goes down and acts with the keypad's 2 and 5 (its place without the extended flag), the menu run
    // with the arrows and Space.
    const bool keypad = game.mode == Mode::vrMenu;
    const std::array<Press, 6> kPresses{
        {{kOpen, VK_F3, 0x3D, false},
         {kKeys, static_cast<WPARAM>(keypad ? VK_NUMPAD2 : VK_DOWN), 0x50, !keypad},
         {keypad ? -1 : kKeys + 4, VK_RIGHT, 0x4D, true},
         {kKeys + 8, static_cast<WPARAM>(keypad ? VK_NUMPAD5 : VK_SPACE), keypad ? 0x4CU : 0x39U, false},
         {kHidden, 'W', 0x11, false},
         {kClose, VK_F3, 0x3D, false}}};
    // By hand, for measuring (DTVR_FAKE_MENU_OPEN): the menu stays open to the end.
    const bool staysOpen = game.frame == kClose && !byHand("DTVR_FAKE_MENU_OPEN").empty();
    for (const Press &press : kPresses) {
        if ((game.frame == press.frame || game.frame == press.frame + 2) && !(staysOpen && press.frame == kClose)) {
            sendKey(game.window, press.virtualKey, press.scancode, press.extended, game.frame == press.frame);
        }
    }
    for (SDL_Event event; SDL_PollEvent(&event);) {
        const bool isW = (event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
                         event.key.scancode == SDL_SCANCODE_W;
        game.keyDownSeen = game.keyDownSeen || (isW && event.type == SDL_EVENT_KEY_DOWN);
        game.keyUpSeen = game.keyUpSeen || (isW && event.type == SDL_EVENT_KEY_UP);
    }
    if (game.frame == kHidden + 1) {
        game.keyHeldSeen = SDL_GetKeyboardState(nullptr)[SDL_SCANCODE_W];
        // Read as the game might: the mod tells it the player does nothing, and says so once in its log.
        float right = 0.0f;
        float down = 0.0f;
        game.keyHeldSeen = game.keyHeldSeen || SDL_GetModState() != SDL_KMOD_NONE ||
                           SDL_GetRelativeMouseState(&right, &down) != 0 || right != 0.0f || down != 0.0f;
    }
    if (game.frame == kHidden && game.mode == Mode::vrMenu) {
        game.menuPanelShown = menuPanelIsRight();
    }
}

// At the start of each frame, as a game reads its frame timer: SDL's three clocks, through the mod's hooks when it has
// put them into the game's table, and Windows' own counter beside SDL's, which on Windows is the same one.
constexpr int kSteadyFrom = 230;  // frames, well after the fake headset is put on

void readClocks(Game &game) {
    LARGE_INTEGER windows{};
    QueryPerformanceCounter(&windows);
    const std::array<Uint64, 3> now{SDL_GetTicksNS(), SDL_GetTicks(), SDL_GetPerformanceCounter()};
    for (std::size_t i = 0; i < now.size(); i++) {
        game.clockWentBack = game.clockWentBack || now.at(i) < game.clocks.at(i);
    }
    const double perMs = static_cast<double>(SDL_GetPerformanceFrequency()) / SDL_MS_PER_SECOND;
    const double apartMs = (static_cast<double>(now[2]) - static_cast<double>(windows.QuadPart)) / perMs;
    game.farthestClockMs = std::max(game.farthestClockMs, std::abs(apartMs));
    if (game.mode == Mode::vrClock && game.frame >= kSteadyFrom) {
        game.timerSteps.push_back(static_cast<double>(now[2] - game.clocks[2]) / perMs);
    }
    game.clocks = now;
}

// The frames over which the cap runs measure the rate, from the first to the last: flat, the last 300; with the fake
// headset, the last 75 before it is put on (at its 200th frame), after the mod's searches of the game's memory, which
// take a few frames of 80 to 220 ms up to the 93rd.
struct CapFrames {
    int first = 0;
    int last = 0;
    int limit = 0;  // frames a second, as writeSettings gives the mod
};

CapFrames capFrames(Mode mode) {
    constexpr CapFrames kFlat{.first = 100, .last = 399, .limit = 144};
    constexpr CapFrames kHeadsetOff{.first = 115, .last = 190, .limit = 72};
    return mode == Mode::flatCap ? kFlat : kHeadsetOff;
}

void noteCap(Game &game) {
    if (game.mode != Mode::flatCap && game.mode != Mode::vrCap) {
        return;
    }
    const CapFrames frames = capFrames(game.mode);
    if (game.frame == frames.first) {
        game.capFromNs = SDL_GetTicksNS();
    } else if (game.frame == frames.last) {
        game.capToNs = SDL_GetTicksNS();
    }
}

bool drawFrame(Game &game) {
    readClocks(game);
    noteCap(game);
    if (opensMenu(game.mode)) {
        playMenu(game);
    }
    if (showsPerformance(game.mode)) {
        playPerformance(game);
    }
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
        resize(&game, windowSize().width, windowSize().height, 1.0f);
        constexpr int kStillOff = kMenuFrames + 40;  // the fake headset is put on later
        if (game.frame == kStillOff) {
            // Flat, the mod's DLSS has the game draw fewer pixels, which it enlarges to the window's: DLSS Quality
            // draws 44 x 44 for the window's 64 x 64 (its log).
            constexpr std::uint32_t kDlssFlat = 44;
            const bool windowSized = game.width == kWindowSize && game.height == kWindowSize;
            game.flatIsRight =
                windowSized || (game.mode == Mode::dlss && game.width == kDlssFlat && game.height == kDlssFlat);
        }
        if (makesPictures(game)) {
            makePicture(game, time);
        } else {
            drawMap(game, commands, time);
        }
    }
    if (window != nullptr) {
        SDL_GPUBlitInfo blit{};
        blit.source.texture = game.picture;
        blit.source.w = game.width;
        blit.source.h = game.height;
        blit.destination.texture = window;
        blit.destination.w = windowSize().width;
        blit.destination.h = windowSize().height;
        SDL_BlitGPUTexture(commands, &blit);
    }
    if (window != nullptr) {
        drawInterface(commands, window);
    }
    return SDL_SubmitGPUCommandBuffer(commands);
}

bool open(Game &game) {
    const FakeEyeSize size = windowSize();
    game.window =
        SDL_CreateWindow("fake game", static_cast<int>(size.width), static_cast<int>(size.height), SDL_WINDOW_HIDDEN);
    if (game.window == nullptr || !SDL_ClaimWindowForGPUDevice(game.device, game.window)) {
        return false;
    }
    resize(&game, size.width, size.height, 1.0f);
    game.scene = scenePipeline(game.device, false);
    game.wall = overFrames(game.mode) || isPairRun(game.mode) ? scenePipeline(game.device, true) : nullptr;
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    ImGui::GetIO().DisplaySize = {static_cast<float>(size.width), static_cast<float>(size.height)};
    ImGui_ImplSDLGPU3_InitInfo backend;
    backend.Device = game.device;
    backend.ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(game.device, game.window);
    if (isPairRun(game.mode) && !openPairRun(game)) {
        return false;
    }
    if (hasClods(game.mode) && !openClods(game)) {
        return false;
    }
    if ((game.mode == Mode::flatCap || game.mode == Mode::vrCap) && !openMirrors(game)) {
        return false;
    }
    return ImGui_ImplSDLGPU3_Init(&backend) && game.picture != nullptr && game.depth != nullptr &&
           game.scene != nullptr && ((!overFrames(game.mode) && !isPairRun(game.mode)) || game.wall != nullptr);
}

void close(const Game &game) {
    ImGui_ImplSDLGPU3_Shutdown();
    ImGui::DestroyContext();
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.scene);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.wall);
    SDL_ReleaseGPUTexture(game.device, game.depth);
    SDL_ReleaseGPUTexture(game.device, game.scenePicture);
    SDL_ReleaseGPUTexture(game.device, game.shared);
    SDL_ReleaseGPUTexture(game.device, game.mirrorPicture);
    SDL_ReleaseGPUTexture(game.device, game.mirrorDepth);
    SDL_ReleaseGPUBuffer(game.device, game.pole);
    SDL_ReleaseGPUTransferBuffer(game.device, game.poleUpload);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.polePipeline);
    SDL_ReleaseGPUComputePipeline(game.device, game.clodCull);
    SDL_ReleaseGPUBuffer(game.device, game.clodList);
    SDL_ReleaseGPUBuffer(game.device, game.clodDraw);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.clods);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.post);
    SDL_ReleaseGPUSampler(game.device, game.point);
    SDL_ReleaseGPUTexture(game.device, game.picture);
    SDL_ReleaseGPUTexture(game.device, game.oldPicture);
    SDL_ReleaseWindowFromGPUDevice(game.device, game.window);
    SDL_DestroyWindow(game.window);
    SDL_DestroyGPUDevice(game.device);
    SDL_Quit();
}

// What the fake headset was shown; it is loaded by the mod's OpenXR loader, in this process. The top left corner of
// each picture is hidden by its lenses: the mod keeps the game's yellow out of it, and what it was cleared to is left,
// but for the right eye, the dominant one, which the monitor shows: black there.
// blue: how much of it the game's picture had, of 255. In the dlaa run only that the headset was shown its pictures:
// the wall is in the middle, and where DLSS runs a change of the picture takes some frames; the pictures are looked at
// at the end.
bool eyesAreRight(Uint8 blue, Mode mode) {
    constexpr std::uint32_t kBlueShift = 16;
    constexpr std::uint32_t kRed = 0xFF0000FF;  // as bytes: red, green, blue, opaque
    constexpr std::uint32_t kBlack = 0xFF000000;
    const std::uint32_t tint = std::uint32_t{blue} << kBlueShift;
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
    // And in the frames without a scene, while the game makes pictures of modded machines.
    if (missed() > kMissable + picturesSeen().made) {
        std::printf("fake_game: FAILED: the headset missed %d pictures\n", missed());
        return false;
    }
    std::printf("fake_game: %d pictures, left %08x, right %08x in the hidden corner, %08x and %08x in the middle\n",
                pictures(), pixel(0), pixel(1), middle(0), middle(1));
    return overFrames(mode) || isPairRun(mode) ||
           (pixel(0) == (kRed | tint) && pixel(1) == kBlack && middle(0) == kYellow && middle(1) == kYellow);
}

// The picture an eye was last shown, row by row from the top. Empty: none, or not of the fake headset's size.
std::vector<std::uint32_t> shownPicture(int eye) {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    const auto picture = reinterpret_cast<decltype(&fakeHeadsetPicture)>(GetProcAddress(headset, "fakeHeadsetPicture"));
    std::vector<std::uint32_t> pixels(static_cast<std::size_t>(fakeEyeSize().width) * fakeEyeSize().height);
    const int count = picture != nullptr ? picture(eye, pixels.data(), static_cast<int>(pixels.size())) : 0;
    return count == static_cast<int>(pixels.size()) ? pixels : std::vector<std::uint32_t>();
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
    // The wall is only in the runs that smooth over frames. Where they cannot run, as without an NVIDIA graphics card
    // on CI, it comes back from the copies of the eye with its dark colour a step off (4c1a1a): rounding, not a change.
    const auto isWall = [](std::uint32_t pixel) {
        constexpr int kRounding = 1;  // of 255
        const auto isClose = [pixel](std::uint32_t colour) {
            for (int shift = 0; shift < 24; shift += 8) {  // NOLINT(readability-magic-numbers): the three colours
                const int one = static_cast<int>((pixel >> static_cast<unsigned>(shift)) & 0xFFU);
                const int other = static_cast<int>((colour >> static_cast<unsigned>(shift)) & 0xFFU);
                if (std::abs(one - other) > kRounding) {
                    return false;
                }
            }
            return true;
        };
        return isClose(kWallLight) || isClose(kWallDark);
    };
    const int others = countPixels(picture, 0, kEyeHeight, [corner, &isWall](std::uint32_t pixel) {
        return pixel != corner && pixel != kYellow && pixel != kLine && pixel != kGround && pixel != kFaintGround &&
               !isWall(pixel);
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

// Both eyes' last pictures, for what the run tests.
bool picturesAreRight(Mode mode) {
    const std::vector<std::uint32_t> left = shownPicture(0);
    const std::vector<std::uint32_t> right = shownPicture(1);
    return pictureIsRight(left, mode == Mode::smooth) && pictureIsRight(right, mode == Mode::smooth);
}

// How much two pictures differ: the mean difference of a colour of a pixel, of 255.
double difference(const std::vector<std::uint32_t> &one, const std::vector<std::uint32_t> &other) {
    constexpr double kAll = 255.0;
    constexpr std::uint32_t kColours = 3;
    if (one.empty() || one.size() != other.size()) {
        return kAll;
    }
    double sum = 0.0;
    for (std::size_t i = 0; i < one.size(); i++) {
        for (std::uint32_t colour = 0; colour < kColours; colour++) {
            sum += std::abs(static_cast<int>(part(one[i], colour)) - static_cast<int>(part(other[i], colour)));
        }
    }
    return sum / (static_cast<double>(kColours) * static_cast<double>(one.size()));
}

// The wall of the dlaa run in a picture: how many of its pixels are of its light stripes, of its dark ones, and
// between the two. Nothing else in the scene has blue in it, but the hidden corner, which is left of the wall.
struct WallLook {
    int light = 0;
    int dark = 0;
    int mixed = 0;
};

WallLook wallLook(const std::vector<std::uint32_t> &picture) {
    constexpr std::uint32_t kLeastBlue = 40;    // of 255: the dark stripes have 77
    constexpr std::uint32_t kLeastLight = 215;  // in every colour: the light stripes are white
    constexpr std::uint32_t kMostDark = 60;     // of red: the dark stripes have 26
    constexpr int kLeftOfWall = 25;             // columns: the hidden corner ends before
    WallLook look;
    for (std::size_t i = 0; i < picture.size(); i++) {
        const std::uint32_t pixel = picture[i];
        if (static_cast<int>(i % kEyeWidth) < kLeftOfWall || part(pixel, 2) < kLeastBlue) {
            continue;
        }
        const bool light =
            part(pixel, 0) >= kLeastLight && part(pixel, 1) >= kLeastLight && part(pixel, 2) >= kLeastLight;
        const bool dark = part(pixel, 0) <= kMostDark;
        look.light += light ? 1 : 0;
        look.dark += dark ? 1 : 0;
        look.mixed += light || dark ? 0 : 1;
    }
    return look;
}

// The dlaa run where DLSS runs, by the left eye's pictures. While the game's camera stood, the wall's edges and
// stripes are soft, where the game drew hard steps, but not blurred, and two pictures ten frames apart, each drawn
// with another shift, are nearly the same: the shifts are told to DLSS the right way round. At the end, when the
// camera has moved 7 m back and goes up by more than a pixel in a frame, the stripes are still light and dark.
// Measured with DLSS 310.9.16 on an RTX 4090: 593 light, 607 dark and 299 mixed pixels and a difference of 0.17 while
// it stood, 87, 87 and 164 at the end. With the shifts told the wrong way round: 508 mixed and 0.69. The bounds are
// wide, as another graphics card or a newer DLSS may draw it a little differently.
// In the dlss run, from 68 x 74 pixels enlarged to the headset's 100 x 110: 563 light, 598 dark and 352 mixed, and
// 0.33; 62, 75 and 213 at the end. With the shifts told the wrong way round: 648 mixed and 4.56, and no stripes left
// at the end; told in pixels of the picture shown, 1.5 times too large: 394 and 0.46; not told at all: 531 and 0.45.
// In the taa run, with the mod's own pass, on an RTX 4090 and on Windows' software graphics card alike: 600 light, 608
// dark and 291 mixed, and 0.21; 74, 78 and 190 at the end.
bool wallIsRight(const Game &game) {
    const WallLook parked = wallLook(game.parked);
    const WallLook moved = wallLook(shownPicture(0));
    const double unsteady = difference(game.parked, game.parkedEarlier);
    std::printf("fake_game: the wall while the camera stood: %d light, %d dark and %d mixed pixels, and %.2f of 255 "
                "between two pictures ten frames apart; once it moved: %d light, %d dark and %d mixed\n",
                parked.light, parked.dark, parked.mixed, unsteady, moved.light, moved.dark, moved.mixed);
    constexpr int kLeastStripe = 400;  // pixels of each kind while it stood
    constexpr int kLeastMixed = 100;   // the edges are soft
    constexpr int kMostMixed = 420;    // and not blurred
    constexpr double kMostUnsteady = 0.4;
    constexpr int kLeastMovedStripe = 40;
    return parked.light >= kLeastStripe && parked.dark >= kLeastStripe && parked.mixed >= kLeastMixed &&
           parked.mixed <= kMostMixed && unsteady <= kMostUnsteady && moved.light >= kLeastMovedStripe &&
           moved.dark >= kLeastMovedStripe;
}

// The taa run, in the last of the frames in which the wall moved aside on its own, by a pixel or so a frame: the mod
// took the wall for standing, so the last picture it mixes in has the wall where it was. That must not show: the wall
// leaves no trail of its colours behind it, so no more pixels have its blue than while it stood, and its stripes are
// still light and dark.
bool trailIsShort(const Game &game) {
    const WallLook stood = wallLook(game.parked);
    const WallLook slid = wallLook(game.slid);
    const int before = stood.light + stood.dark + stood.mixed;
    const int after = slid.light + slid.dark + slid.mixed;
    std::printf("fake_game: the wall while it moved on its own: %d light, %d dark and %d mixed pixels, %d in all, and "
                "%d while it stood\n",
                slid.light, slid.dark, slid.mixed, after, before);
    constexpr int kLeastStripe = 300;  // pixels of each kind
    constexpr int kMostMore = 40;      // pixels: one frame's trail would be 40, the wall's height
    return slid.light >= kLeastStripe && slid.dark >= kLeastStripe && after - before <= kMostMore;
}

// The hidden corners of the dlaa run's last pictures where DLSS runs: as the game cleared them for the left eye, with
// all its blue, and black for the right, the dominant one; DLSS may be off by a little.
bool cornersAreRight() {
    constexpr std::uint32_t kMagenta = 0xFFFF00FF;
    constexpr std::uint32_t kBlack = 0xFF000000;
    constexpr int kNear = 12;  // of 255, each colour
    const std::vector<std::uint32_t> left = shownPicture(0);
    const std::vector<std::uint32_t> right = shownPicture(1);
    const auto isNear = [](std::uint32_t pixel, std::uint32_t colour) {
        for (std::uint32_t i = 0; i < 3; i++) {
            if (std::abs(static_cast<int>(part(pixel, i)) - static_cast<int>(part(colour, i))) > kNear) {
                return false;
            }
        }
        return true;
    };
    return !left.empty() && !right.empty() && isNear(left.front(), kMagenta) && isNear(right.front(), kBlack);
}

// What the eyes were shown in the dlaa run. Where DLSS runs, the wall smoothed over frames. Where it cannot, as
// without an NVIDIA RTX graphics card, what the game drew and nothing else: the player sees no change.
bool dlaaIsRight(const Game &game, bool dlssRuns) {
    if (dlssRuns) {
        return cornersAreRight() && wallIsRight(game) && (game.mode != Mode::taa || trailIsShort(game));
    }
    return pictureIsRight(shownPicture(0), false) && pictureIsRight(shownPicture(1), false);
}

// The left eye's last picture as a PNG file in the current folder, to look at. Nothing is tested with it.
void savePicture(const char *name, std::vector<std::uint32_t> picture) {
    constexpr int kBytes = 4;
    SDL_Surface *const surface =
        picture.empty() ? nullptr
                        : SDL_CreateSurfaceFrom(static_cast<int>(fakeEyeSize().width),
                                                static_cast<int>(fakeEyeSize().height), SDL_PIXELFORMAT_RGBA32,
                                                picture.data(), static_cast<int>(fakeEyeSize().width) * kBytes);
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
    if (frame >= kSteadyFrom) {
        game.endsLooked++;
        game.endsWaitedAhead += headsetFrameState() == 2 ? 1 : 0;
    }
    // The last frame before a change, which the mod drew as it does all the time, and the frame of the swap, in
    // which the picture was not where the mod expected it.
    if (frame == kTinted - 1 || frame == kSwapped - 1 || frame == kSwapped) {
        game.eyesWereRight = game.eyesWereRight && eyesAreRight(blueAt(frame), game.mode);
    }
    if (overFrames(game.mode) && frame == kParkedLook - kParkedApart) {
        game.parkedEarlier = shownPicture(0);
    }
    if (overFrames(game.mode) && frame == kParkedLook) {
        game.parked = shownPicture(0);
    }
    if (game.mode == Mode::taa && frame == kSlideFrom + kSlideFrames - 1) {
        game.slid = shownPicture(0);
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

// Whether the driver's seat is as the mode the game started in has it, and nothing else of it changed: still with the
// headset, also while it is off (vrcap); the game's own flat, but in the flatcap run, which asks for it still there.
bool seatIsRight(Mode mode) {
    const float rate = readMachine(nullptr, "seat_hz", 1.0f);
    const float damping = readMachine(nullptr, "seat_damping", 1.0f);
    const float travel = readMachine(nullptr, "seat_travel", 1.0f);
    std::printf("fake_game: the seat bounces by %g\n", travel);
    constexpr float kGames = 12.0f;  // one, and the name's length (readMachine)
    const bool still = !isFlat(mode) || mode == Mode::flatCap;
    return travel == (still ? 0.0f : kGames) && rate != 0.0f && damping != 0.0f;
}

// Like the game's function that reads its camera settings.
__declspec(noinline) void readSetting(void * /*table*/, const char *name, float *value) {
    *value += static_cast<float>(std::string_view(name).size());
}

// Like the one that reads how its machines look.
__declspec(noinline) void readLook(void * /*table*/, const char *name, float *value) {
    *value += static_cast<float>(std::string_view(name).size()) * 2.0f;
}

// Whether the mod has the game draw the mirrors five times as wide as 2.5 times as much wider than flat as the game
// does (38 and 46 times as wide as flat ones, here), by default; in the flat run, which asks for half of the game's
// widening (writeSettings), at least the game's own widening, five times; in the smooth run, with improved mirrors
// off, as the game makes them; and changes nothing else.
bool mirrorsAreRight(Mode mode) {
    std::array<float, 3> values{};
    readLook(nullptr, "machine.mirror_wide", &values[0]);
    readLook(nullptr, "machine.cab_mirror_wide", &values[1]);
    readLook(nullptr, "machine.mirror_reach", &values[2]);
    std::printf("fake_game: the mirrors are %g and %g times as wide as flat ones\n", values[0], values[1]);
    constexpr float kWide = 38.0f;  // twice the names' lengths (readLook)
    constexpr float kCabWide = 46.0f;
    constexpr float kReach = 40.0f;
    constexpr float kDrawnWider = 5.0f;  // dtvr::kMirrorDrawnWider
    if (mode == Mode::smooth) {
        return values[0] == kWide && values[1] == kCabWide && values[2] == kReach;
    }
    const float share = mode == Mode::flat ? 1.0f : 2.5f;  // the least drawn: the game's own (mirrorDrawnPercent)
    return values[0] == (1.0f + (kWide - 1.0f) * share) * kDrawnWider &&
           values[1] == (1.0f + (kCabWide - 1.0f) * share) * kDrawnWider && values[2] == kReach;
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

// What every run is played with but for what it tests, whatever the mod's defaults are: each eye in a run of its own,
// the improved mirrors, the view fixed to the seat in both modes, each type of outline thinner than the game's.
constexpr std::string_view kEveryRun = "eye_drawing = two_runs\nimproved_mirrors = on\nwait_at_frame_end = off\n"
                                       "vsync = game\ncab_camera = seat\nmouse_look = on\nlevel_horizon = off\n"
                                       "outline_width = 80\noutline_sticks_width = 80\noutline_machines_width = 80\n"
                                       "outline_nature_width = 80\noutline_white_width = 80\n"
                                       "outline_colour_width = 80\n";

// The mod reads its settings beside its log, at the game's first SDL call: those of every run, then the run's own,
// which count after them.
void writeSettings(const char *logFile, Mode mode) {
    const std::filesystem::path file = std::filesystem::path(logFile).parent_path() / "DirtTownAugmented.ini";
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    std::string settings;
    if (mode == Mode::smooth || mode == Mode::dlaa) {
        // The smooth run also has the game's own mirrors (mirrorsAreRight).
        settings = mode == Mode::smooth ? "smoothing = smaa\nimproved_mirrors = off\n" : "smoothing = dlaa\n";
    } else if (mode == Mode::taa || mode == Mode::flatTaa) {
        settings = "smoothing = taa\n";
    } else if (mode == Mode::fsr) {
        settings = "smoothing = fsr_native\n";
    } else if (mode == Mode::dlss) {
        std::array<char, 16> byHand{};  // longer than "performance"
        const DWORD length =
            GetEnvironmentVariableA("DTVR_FAKE_DLSS", byHand.data(), static_cast<DWORD>(byHand.size()));
        const bool given = length != 0 && length < byHand.size();
        settings = std::string("smoothing = dlss_") + (given ? byHand.data() : "quality") + "\n";
    } else if (mode == Mode::flat) {
        settings = "mirror_view = 50\n";  // another share of the game's widening (mirrorsAreRight)
    } else if (mode == Mode::perf) {
        settings = "performance_view = on\n";
    } else if (mode == Mode::vrWait) {
        settings = "wait_at_frame_end = on\n";
    } else if (mode == Mode::sameCam) {
        settings = "eye_drawing = same_camera\n";
    } else if (mode == Mode::oneRun) {
        settings = "eye_drawing = one_run\ndebug = on\n";  // with the census of a run
    } else if (mode == Mode::flatCap || mode == Mode::vrCap) {
        // And the game's own cab camera on the desktop: the view is fixed to the seat only once the headset is on.
        // And the seat the other way than by default on the desktop: still flat, and with the headset still by VR's.
        settings =
            std::format("frame_rate_limit = {0}\nvsync = {1}\ncab_camera_desktop = game\nseat_travel_desktop = {1}\n",
                        capFrames(mode).limit, mode == Mode::flatCap ? "off" : "on");
    }
    if (mode != Mode::vrClock) {
        // The other runs' headset shows its frames as fast as they come, which is no clock for a game: the clock is
        // held at its limit from the real one there. In the vrclock run it is on by default.
        settings += "steady_game_clock = off\n";
    }
    // Asked of Windows: the game's first SDL call loads the mod, which then reads its settings.
    if (GetEnvironmentVariableA("DTVR_FAKE_DEBUG", nullptr, 0) != 0) {
        settings += "debug = on\n";  // by hand: for the graphics card's time of each frame
    }
    std::string more = byHand("DTVR_FAKE_SETTINGS");  // by hand: more lines, with ; between them
    std::ranges::replace(more, ';', '\n');
    settings += more.empty() ? "" : more + "\n";
    std::ofstream(file, std::ios::binary) << kEveryRun << settings;
}

std::filesystem::path playedFile(const char *logFile) {
    return std::filesystem::path(logFile).parent_path() / dtvr::kPlayRecordFile;
}

// What an earlier VR session is to have left for the recommendations: in the vrmenu run its file, in the vradvice run a
// damaged one, else none.
dtvr::PlayRecord earlierSession() {
    constexpr double kPlayedMs = 200'000.0;
    constexpr int kHz = 144;
    constexpr double kProcessorMs = 4.0;
    constexpr double kGraphicsMs = 9.0;
    dtvr::PlayRecord record;
    record.setup = dtvr::setupOf({}, 0, 0);
    record.headsetHz = kHz;
    record.work.playedMs = kPlayedMs;
    record.work.processor.add(kProcessorMs);
    record.work.graphics.add(kGraphicsMs);
    record.work.longer.add(kGraphicsMs);
    return record;
}

void writePlayed(const char *logFile, Mode mode) {
    const std::filesystem::path file = playedFile(logFile);
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    if (mode == Mode::vrMenu) {
        static_cast<void>(dtvr::savePlayRecord(file, earlierSession()));
    } else if (mode == Mode::vrAdvice) {
        constexpr std::size_t kCutAt = 300;  // letters: before its last lines
        std::ofstream(file, std::ios::binary) << dtvr::formatPlayRecord(earlierSession()).substr(0, kCutAt);
    }
}

// In the vradvice run the damaged file was passed over, and as the game closed this session's took its place: the
// headset's rate, the frames after the first two seconds, and the graphics card timed in some of them. In the vrmenu
// run the file was read, and left as it was: the run is shorter than what tells something. Else there is none.
bool playedWasRight(Mode mode, const char *logFile, const std::string &log) {
    const std::optional<dtvr::PlayRecord> played = dtvr::loadPlayRecord(playedFile(logFile));
    const bool wasRead = log.find("advice: the last VR session's measurements are read") != std::string::npos;
    if (mode != Mode::vrAdvice) {
        return wasRead == (mode == Mode::vrMenu) && (mode == Mode::vrMenu ? played == earlierSession() : !played);
    }
    if (!played || wasRead) {
        std::puts("fake_game: FAILED: the session's measurements are not in their file");
        return false;
    }
    constexpr double kLeastMs = 500.0;
    constexpr std::uint64_t kLeastTimed = 4;
    constexpr int kRate = 90;
    const dtvr::PlayWork &work = played->work;
    std::printf("fake_game: %.0f ms of play kept, %llu frames, %llu of them timed on the graphics card, at %d Hz\n",
                work.playedMs, static_cast<unsigned long long>(work.processor.total()),
                static_cast<unsigned long long>(work.graphics.total()), played->headsetHz);
    return work.playedMs >= kLeastMs && work.longer.total() >= kLeastTimed &&
           work.processor.total() > 4 * work.longer.total() && played->headsetHz == kRate &&
           played->setup.eyeWidth == kEyeWidth && played->setup.eyeHeight == kEyeHeight && !played->steamVr;
}

// One Run: what it played again said once, with the census of its run; a frame drawn as Same Camera only as the
// picture's size changed, when the passes are not yet known as the eye's; in every other run nothing of it.
bool oneRunLogIsRight(const std::string &log, Mode mode) {
    const auto times = [&log](std::string_view text) {
        int count = 0;
        for (std::size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) {
            count++;
        }
        return count;
    };
    if (mode != Mode::oneRun) {
        return times("one run:") == 0;
    }
    constexpr std::string_view kResized = "one run: a frame is drawn as Same Camera: its picture is not in an image";
    return times("one run: both eyes from one run of the renderer: 1 passes of the eye played again") +
                   times("one run: both eyes from one run of the renderer: 2 passes of the eye played again") ==
               1 &&
           times("census: a run of the renderer for both eyes, in one run") >= 1 && times(kResized) <= 2 &&
           times("one run: a frame is drawn as Same Camera") == times(kResized);
}

// Whether the log tells of the performance view what a run should have done: shown from the start, or by its key in
// the vrperf run, its legend by its key, drawn (onto the window; in the vrperf run also into its picture, a pipeline
// for each format), hidden by its key, what it saw in the log; in every other run nothing of it.
bool performanceLogIsRight(const std::string &log, Mode mode) {
    const auto times = [&log](std::string_view text) {
        int count = 0;
        for (std::size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) {
            count++;
        }
        return count;
    };
    if (!showsPerformance(mode)) {
        return times("performance view") == 0;
    }
    const int pictures = isFlat(mode) ? 0 : 1;
    return times("performance view: shown") == 1 && times("performance view: hidden") == 1 &&
           times("performance view: drawn with a pipeline of the mod's own") == 1 + pictures &&
           times("frames since it was shown") == 1 && times("performance view: it cannot be drawn") == 0 &&
           times("performance view: its legend is shown") == 1 &&
           times("performance view: drawn into a picture of 616 x 350 pixels for the headset") == pictures &&
           times("performance view: drawn into a picture of 616 x ") == 2 * pictures;
}

// Whether the mod's log tells what a run should have done. dlssRuns: in the dlaa run, DLSS runs here.
bool logIsRight(const std::string &log, Mode mode, bool dlssRuns) {
    const auto times = [&log](std::string_view text) {
        int count = 0;
        for (std::size_t at = log.find(text); at != std::string::npos; at = log.find(text, at + 1)) {
            count++;
        }
        return count;
    };
    // The game ended as a game does, with SDL_Quit, and the log's last lines say so.
    if (times("game: the game releases its graphics device") != 1 || times("game: the game ends normally") != 1) {
        return false;
    }
    if (!performanceLogIsRight(log, mode)) {
        std::puts("fake_game: FAILED: the performance view's lines in the log are not as they should be");
        return false;
    }
    if (isFlat(mode)) {
        // The mod works on the flat game: its renderer once a frame, for the window; with TAA the picture smoothed.
        // With TAA the flat picture is shifted in each frame as TAA is told (a fault before the review of
        // 2026-12-23: told, and never shifted).
        const bool smoothed =
            mode != Mode::flatTaa ||
            (times("pixels are smoothed over frames with TAA") == 1 &&
             times("stereo: the flat picture is shifted by less than a pixel in each frame") == 1 &&
             times("flat: the game's picture cannot be read") == 0 && times("could not be smoothed") == 0);
        // The menu run: opened, drawn over the window and closed, and the file written with the setting it changed.
        const bool menu = mode != Mode::menu ||
                          (times("menu: open") == 1 && times("menu: closed") == 1 &&
                           times("menu: the game reads SDL_GetModState while the menu is open") == 1 &&
                           times("menu: the game reads SDL_GetRelativeMouseState while the menu is open") == 1 &&
                           times("menu: drawn with a pipeline of the mod's own") == 1 &&
                           times("menu: it cannot be drawn") == 0 && times("menu: the game polls its events") == 0);
        return menu && times("headset: not connected; the game stays flat") > 0 &&
               times("flat: the game is played flat, with the mod's choices") > 0 &&
               times("stereo: the flat picture: ") > 0 && smoothed;
    }
    const bool smoothed = mode == Mode::smooth;
    // The vrmenu run: opened, drawn into its picture for the headset and onto the window for the monitor (a pipeline
    // for each's format), closed.
    const bool menu =
        mode != Mode::vrMenu ||
        (times("menu: open") == 1 && times("menu: closed") == 1 &&
         times("menu: drawn into a picture of 1125 x 1000 pixels for the headset") == 1 &&
         times("menu: drawn with a pipeline of the mod's own") == 2 && times("menu: it cannot be drawn") == 0);
    // Where DLSS runs, NGX has hundreds of megabytes in this process, and the mod's search for the seat through all
    // of its memory, 4 MB a frame, takes some 90 frames instead of a few: it may not be done when the game puts
    // something new before the driver, after which the seat is found a second time. (The real game's seat is in its
    // draw list, which the mod finds in the game's code and searches first.) The same in the vrcap run, whose frames
    // are few before the headset is put on: by where Windows puts the game's memory, a third of its runs found it late.
    const bool seatIsLate = dlssRuns || mode == Mode::vrCap;
    const int seatReads = times("stereo: the seat is read from the game's memory");
    // With DLSS the game draws two thirds of each side of the fake headset's 100 x 110 pixels, which DLSS enlarges,
    // and the one sampler the game makes, its interface's, reads its texture finer by the logarithm of two thirds.
    const bool enlarges = mode == Mode::dlss && dlssRuns;
    const bool enlarged =
        times("stereo: 68 x 74 pixels per eye") > 0 && times("stereo: 100 x 110 pixels per eye") == 0 &&
        times("dlss: each eye's 68 x 74 pixels are enlarged to 100 x 110 and smoothed over frames with DLSS Quality, "
              "with 18 shifts") == 1 &&
        times("the first of the game's texture samplers gets -0.56 added to its mip bias") == 1;
    const bool sized =
        enlarges ? enlarged : times("stereo: 100 x 110 pixels per eye") > 0 && times("added to its mip bias") == 0;
    // The eye drawn first is drawn into the mod's image, but in the first frame and in the frame of the swap. The
    // frames before the headset shows the game are flat, with the mod's choices: their smoothing has the window's
    // size, so the eyes' is told by theirs.
    // The eye drawn first is played into the mod's own image in One Run, but in the first frame.
    const bool oneRun = mode == Mode::oneRun;
    return menu && sized && oneRunLogIsRight(log, mode) && (seatIsLate ? seatReads >= 1 : seatReads == 2) &&
           times("headset: the lenses hide 1 and 1 triangles") == 2 &&
           times("the lenses' hidden area is left out, at depth 1 (reversed depth)") == 1 &&
           times("stereo: the eye drawn first is drawn into the mod's own image") >= 2 &&
           times("stereo: the eye drawn first is copied from the game's image") >= (oneRun ? 1 : 2) &&
           times("100 x 110 pixels are smoothed with SMAA") == (smoothed ? 1 : 0) &&
           times("the edges are not smoothed") == 0 &&
           times("100 x 110 pixels are smoothed over frames with DLAA") == (dlssRuns && mode == Mode::dlaa ? 1 : 0) &&
           times("100 x 110 pixels are smoothed over frames with TAA") == (mode == Mode::taa ? 1 : 0) &&
           times("100 x 110 pixels are smoothed over frames with AMD FSR Native AA") ==
               (dlssRuns && mode == Mode::fsr ? 1 : 0) &&
           times("could not be smoothed") == 0 && times("the eyes are not smoothed any more") == 0;
}

// In the performance runs: its key hid the view, which the settings file says; in the vrperf run the view was on its
// panel, and counted exactly the frames the fake headset dropped while it was shown.
bool performanceWasRight(const Game &game, const char *logFile) {
    if (!showsPerformance(game.mode)) {
        return true;
    }
    const std::filesystem::path folder = std::filesystem::path(logFile).parent_path();
    const bool saved = logText((folder / "DirtTownAugmented.ini").string().c_str()).find("performance_view = off") !=
                       std::string::npos;
    if (game.mode == Mode::perf) {
        return saved;
    }
    const std::string log = logText(logFile);
    constexpr std::string_view kLate = " of them late, ";
    const std::size_t found = log.find(kLate);
    int dropped = -1;
    if (found != std::string::npos) {
        const char *const from = log.data() + found + kLate.size();
        std::from_chars(from, log.data() + log.size(), dropped);
    }
    const int expected = game.droppedAtHide - game.droppedAtShow;
    std::printf("fake_game: the view counted %d dropped frames, the headset dropped %d while it was shown\n", dropped,
                expected);
    return saved && game.viewPanelShown && game.legendPanelShown && game.droppedAtShow >= 0 && expected > 0 &&
           dropped == expected;
}

// The fake headset's eyes had another size, by hand: the pictures are written, to look at, and nothing is checked.
int endByHand(const Game &game, const char *logFile) {
    close(game);
    std::printf("%s", logText(logFile).c_str());
    std::printf("fake_game: skipped, the eyes have %u x %u pixels by hand: the pictures are written and not checked\n",
                fakeEyeSize().width, fakeEyeSize().height);
    return kSkipped;
}

// The vendor's smoothing a run asks for, as the mod's log names it: NVIDIA's DLSS, or AMD's FSR in the fsr run.
struct Vendor {
    std::string_view name;
    std::string_view ready;     // the log's line once it runs
    std::string_view notThere;  // and the start of the line that says why not
};

Vendor vendorOf(Mode mode) {
    if (mode == Mode::fsr) {
        return {.name = "FSR", .ready = "fsr: AMD FSR is ready", .notThere = "fsr: not available"};
    }
    return {.name = "DLSS", .ready = "dlss: NVIDIA DLSS is ready", .notThere = "dlss: not available"};
}

// In the menu run: the game saw W let go but never down while the menu was open, and the menu wrote the settings file
// as it closed, with the menu's key and First Person off in the column of the run's mode only: the Desktop's flat, VR's
// with the fake headset.
bool menuWasRight(const Game &game, const char *logFile) {
    if (!opensMenu(game.mode)) {
        return true;
    }
    if (game.mode == Mode::vrMenu && !game.menuPanelShown) {
        return false;
    }
    const std::string file =
        logText((std::filesystem::path(logFile).parent_path() / "DirtTownAugmented.ini").string().c_str());
    std::printf("fake_game: with the menu open the game saw W go down %s, held %s, up %s\n",
                game.keyDownSeen ? "yes" : "no", game.keyHeldSeen ? "yes" : "no", game.keyUpSeen ? "yes" : "no");
    const bool inVr = game.mode == Mode::vrMenu;
    const bool firstPerson =
        file.find(inVr ? "first_person_vr = off\n" : "first_person_desktop = off\n") != std::string::npos &&
        file.find(inVr ? "first_person_desktop = on\n" : "first_person_vr = on\n") != std::string::npos;
    std::printf("fake_game: the menu turned First Person off %s only: %s\n", inVr ? "in VR" : "on the desktop",
                firstPerson ? "yes" : "no");
    return !game.keyDownSeen && !game.keyHeldSeen && game.keyUpSeen && firstPerson &&
           file.find("key_menu = F3\n") != std::string::npos;
}

// The game's clocks as it read them: never back, and SDL's counter Windows' own, or in the vrclock run within the mod's
// limit of it (src/common/steady_clock.h: 30 ms, and a millisecond for the readings between); the log says what the
// clock did, and in the vrclock run that the frames the headset showed stepped it steadily. The steps of the game's
// frame timer are printed, to look at: the fake game reads it before the frame the mod waits for the headset in.
bool clockWasRight(const Game &game, const std::string &log) {
    constexpr double kWithinMs = 1.0;
    constexpr double kMostOffsetMs = 30.0;
    constexpr int kLeastSteady = 100;  // of some 170 frames shown
    const bool steady = game.mode == Mode::vrClock;
    const double mostMs = (steady ? kMostOffsetMs : 0.0) + kWithinMs;
    if (!game.timerSteps.empty()) {
        std::vector<double> steps = game.timerSteps;
        const auto middle = steps.begin() + static_cast<std::ptrdiff_t>(steps.size() / 2);
        std::nth_element(steps.begin(), middle, steps.end());
        const auto [least, most] = std::ranges::minmax(game.timerSteps);
        std::printf(
            "fake_game: the game's frame timer stepped %.3f ms by the median, from %.3f to %.3f, in %zu frames\n",
            *middle, least, most, steps.size());
    }
    std::printf("fake_game: the game's clocks went back: %s; SDL's counter at most %.3f ms from Windows'\n",
                game.clockWentBack ? "yes" : "no", game.farthestClockMs);
    const std::size_t line = log.find("game clock: in ");
    int steadySteps = 0;
    if (line != std::string::npos) {
        const std::size_t count = log.find(", ", line);
        if (count != std::string::npos) {
            std::from_chars(log.data() + count + 2, log.data() + log.size(), steadySteps);
        }
    }
    const bool logRight = steady ? log.find("game clock: steady (Steady Game Clock on)") != std::string::npos &&
                                       steadySteps >= kLeastSteady
                                 : log.find("game clock") == std::string::npos;
    if (!logRight) {
        std::printf("fake_game: FAILED: the log's lines on the game's clock are not as they should be (%d steady)\n",
                    steadySteps);
    }
    return !game.clockWentBack && game.farthestClockMs <= mostMs && logRight;
}

// In the cap runs: the game made no more frames a second than the limit, and 5 % for the clock's and the timer's
// grain, over the frames measured; the log says the limit and the window's mode, and with the fake headset that both
// changed once it was put on, and that the mod plays in VR from then on, with VR's mirror turns (flat, never). The
// desktop has the game's own cab camera: the view is fixed to the seat only in VR. In
// every other run the mod sets no limit, and the window's mode only as the game asks or for the fake headset.
bool capWasRight(const Game &game, const std::string &log) {
    const auto said = [&log](std::string_view text) {
        return log.find(text) != std::string::npos;
    };
    if (game.mode != Mode::flatCap && game.mode != Mode::vrCap) {
        return !said("frame rate:") && !said("(V-Sync");
    }
    constexpr double kTolerance = 1.05;
    const CapFrames frames = capFrames(game.mode);
    const double seconds = static_cast<double>(game.capToNs - game.capFromNs) / SDL_NS_PER_SECOND;
    const double rate = seconds > 0.0 ? (frames.last - frames.first) / seconds : 0.0;
    std::printf("fake_game: %.1f frames a second over %.2f s, at a limit of %d\n", rate, seconds, frames.limit);
    const bool logRight = said(std::format("frame rate: at most {} frames a second (Frame Rate Limit)", frames.limit));
    const bool windowRight = game.mode == Mode::flatCap
                                 ? said("(V-Sync off)")
                                 : said("window: present mode 0 (V-Sync on)") && said("(the headset paces the game)") &&
                                       said("frame rate: no limit from the mod");
    const std::size_t inVr = log.find("stereo: played in VR now, with that mode's settings");
    const std::size_t atSeat = log.find("stereo: the view is fixed to the driver's seat");
    const bool modeRight = game.mode == Mode::flatCap
                               ? inVr == std::string::npos && atSeat == std::string::npos
                               : inVr != std::string::npos && inVr > log.find("frame rate: at most") &&
                                     atSeat != std::string::npos && atSeat > inVr;
    // Placed by the seat, not by the head turned aside, which has the left mirror ahead of it.
    const bool mirrorsRight = said("the picture of mirror 1, the left one") &&
                              said("the picture of mirror 2, the right one") && !said("the middle one");
    std::printf("fake_game: the mirrors are placed by the seat: %s\n", mirrorsRight ? "yes" : "no");
    std::printf("fake_game: the cab camera the game's own on the desktop, the mod's in VR: %s\n",
                modeRight ? "yes" : "no");
    if (!logRight || !windowRight || !modeRight || !mirrorsRight) {
        std::puts(
            "fake_game: FAILED: the log does not say the limit, the window's mode, the mode played or the mirrors");
    }
    return rate > 0.0 && rate <= frames.limit * kTolerance && logRight && windowRight && modeRight && mirrorsRight;
}

// The pair run's last pictures of each eye, in the current folder, for the runs that draw the eyes another way.
std::string pairFile(int eye) {
    return "fake_game_pair_eye" + std::to_string(eye) + ".rgba";
}

// How many pixels of two pictures differ by more than rounding in a colour; all of them when the sizes differ.
std::size_t pixelsApart(const std::vector<std::uint32_t> &one, const std::vector<std::uint32_t> &other) {
    if (one.empty() || one.size() != other.size()) {
        return std::max(one.size(), std::max<std::size_t>(other.size(), 1));
    }
    constexpr int kRounding = 2;  // of 255
    std::size_t apart = 0;
    for (std::size_t i = 0; i < one.size(); i++) {
        for (std::uint32_t colour = 0; colour < 3; colour++) {
            if (std::abs(static_cast<int>(part(one[i], colour)) - static_cast<int>(part(other[i], colour))) >
                kRounding) {
                apart++;
                break;
            }
        }
    }
    return apart;
}

// In the pair runs: the eyes differ by the pole's parallax; the pair run keeps them, and the others must show what it
// did, at most a thousandth of the pixels apart (the edges of the pole, rounded another way), the lens's corners too.
bool pairPicturesAreRight(Mode mode) {
    const std::array<std::vector<std::uint32_t>, 2> eyes{shownPicture(0), shownPicture(1)};
    const std::size_t parallax = pixelsApart(eyes[0], eyes[1]);
    constexpr std::size_t kLeastParallax = 40;  // the pole's two edges, some 4 pixels apart over 30 rows
    std::printf("fake_game: the eyes are %zu pixels apart\n", parallax);
    bool right = parallax >= kLeastParallax && !eyes[0].empty();
    for (int eye = 0; eye < 2; eye++) {
        const std::vector<std::uint32_t> &picture = eyes.at(static_cast<std::size_t>(eye));
        if (mode == Mode::pair) {
            std::ofstream(pairFile(eye), std::ios::binary)
                .write(reinterpret_cast<const char *>(picture.data()),
                       static_cast<std::streamsize>(picture.size() * sizeof(std::uint32_t)));
            continue;
        }
        std::ifstream stream(pairFile(eye), std::ios::binary);
        std::vector<std::uint32_t> drawn(picture.size());
        stream.read(reinterpret_cast<char *>(drawn.data()),
                    static_cast<std::streamsize>(drawn.size() * sizeof(std::uint32_t)));
        const std::size_t apart = stream ? pixelsApart(picture, drawn) : picture.size();
        std::printf("fake_game: eye %d is %zu pixels apart from the pair run's\n", eye, apart);
        constexpr std::size_t kPerMost = 1000;  // at most one pixel in so many apart
        right = right && apart * kPerMost <= picture.size() && picture.front() == drawn.front();
    }
    return right;
}

// After the last frame: what the headset was shown, what the game's readers were given and what the mod logged. The
// run's exit code.
int judge(const Game &game, Mode mode, const char *name, const char *logFile) {
    const bool headset = !isFlat(mode);
    // In the dlaa and dlss runs, whether DLSS runs here is in the mod's log by now; in the fsr run whether FSR does.
    // (The vendor's library, of hundreds of megabytes, slows the mod's search for the seat alike: logIsRight.)
    const Vendor vendor = vendorOf(mode);
    const bool dlssRuns = overFrames(mode) && logText(logFile).find(vendor.ready) != std::string::npos;
    if (headset) {
        savePicture(name, shownPicture(0));
    }
    if (overFrames(mode)) {
        savePicture((std::string(name) + "_parked").c_str(), game.parked);
    }
    if (mode == Mode::taa) {
        savePicture((std::string(name) + "_slid").c_str(), game.slid);
    }
    if (headset && eyesByHand()) {
        return endByHand(game, logFile);
    }
    // The mod's own pass runs on every graphics card.
    const bool smoothed = dlssRuns || mode == Mode::taa;
    const auto picturesOfRun = [&] {
        if (isPairRun(mode)) {
            return pairPicturesAreRight(mode);
        }
        return overFrames(mode) ? dlaaIsRight(game, smoothed) : picturesAreRight(mode);
    };
    const bool eyes = !headset || (game.eyesWereRight && eyesAreRight(blueAt(game.frame - 1), mode) && picturesOfRun());
    // With NGX's memory to search through, and in the vrcap run, the seat may be read later than while the camera
    // stands (logIsRight).
    const bool readInTime = game.readWhileParked || dlssRuns || mode == Mode::vrCap;
    const bool shown = eyes && (!headset || (interfaceIsRight() && readInTime)) && seatIsRight(mode) &&
                       bucketIsLeftAlone() && mirrorsAreRight(mode) && game.flatIsRight &&
                       menuWasRight(game, logFile) && performanceWasRight(game, logFile) && headsetOutOfOrder() == 0;
    close(game);
    const std::string log = logText(logFile);
    std::printf("%s", log.c_str());
    const bool right = shown && logIsRight(log, mode, dlssRuns) && clockWasRight(game, log) && capWasRight(game, log) &&
                       picturesWereRight(game, log) && playedWasRight(mode, logFile, log) &&
                       (!headset || waitWasRight(game, log));
    if (right && overFrames(mode) && !smoothed) {
        // The line of the mod's log that says why.
        const std::size_t why = log.find(vendor.notThere);
        const std::string reason = why == std::string::npos ? std::string("the mod's log does not say why")
                                                            : log.substr(why, log.find('\n', why) - why);
        std::printf("fake_game: skipped, %s cannot run here, and the eyes are as the game drew them; %s\n",
                    std::string(vendor.name).c_str(), reason.c_str());
        return kSkipped;
    }
    std::puts(right ? "fake_game: ok" : "fake_game: FAILED");
    return right ? 0 : 1;
}

int play(Mode mode, const char *name, const char *logFile) {
    writeSettings(logFile, mode);
    if (hasClods(mode)) {
        SetEnvironmentVariableA("DTVR_FAKE_MIRRORED", "1");  // read by the fake headset, in this process
    }
    if (mode == Mode::vrPerf) {
        SetEnvironmentVariableA("DTVR_FAKE_DROPS", "1");  // read by the fake headset, in this process
    }
    writePlayed(logFile, mode);
    if (mode == Mode::vrAdvice) {
        SetEnvironmentVariableA("DTVR_LEAST_PLAY_MS", "500");  // read by the mod
    }
    if (mode == Mode::vrClock || mode == Mode::vrWait || mode == Mode::vrAdvice) {
        SetEnvironmentVariableA("DTVR_FAKE_PACED", "1");
    }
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
    const Microsoft::WRL::ComPtr<ID3D12Device> stable = stableClock();  // until the last frame
    const int frames = framesToDraw();
    std::vector<Uint64> took;  // each frame after the usual ones, nanoseconds
    took.reserve(static_cast<std::size_t>(frames - kFrames));
    while (game.frame < frames) {
        const Uint64 before = SDL_GetTicksNS();
        const bool more = game.frame >= kFrames;
        if (!(!isFlat(mode) ? drawWatchedFrame(game) : drawFrame(game))) {
            return fail("frame");
        }
        if (more) {
            took.push_back(SDL_GetTicksNS() - before);
        }
    }
    if (!took.empty()) {
        // By hand, for measuring: how fast the game runs with the mod as it is set, when nothing holds it back. The
        // median, as other programs' work on the graphics card makes some frames longer.
        const auto middle = took.begin() + static_cast<std::ptrdiff_t>(took.size() / 2);
        std::nth_element(took.begin(), middle, took.end());
        std::printf("fake_game: the last %zu frames took %.4f ms each, by the median\n", took.size(),
                    static_cast<double>(*middle) / SDL_NS_PER_MS);
    }
    return judge(game, mode, name, logFile);
}

}  // namespace

// NOLINTNEXTLINE(misc-const-correctness): the signature of main is fixed
int main(int argc, char **argv) {
    constexpr int kArguments = 3;
    try {
        const std::string_view name = argc == kArguments ? argv[1] : "";
        constexpr std::array<std::string_view, 21> kModes{
            "flat",     "vr",   "smooth",  "dlaa",   "dlss",    "taa",     "flattaa",
            "fsr",      "menu", "vrmenu",  "perf",   "vrperf",  "vrclock", "vrwait",
            "vradvice", "pair", "samecam", "onerun", "flatcap", "vrcap",   "vrpictures"};  // as Mode
        const auto mode = std::ranges::find(kModes, name);
        return mode != kModes.end() ? play(static_cast<Mode>(mode - kModes.begin()), argv[1], argv[2]) : 1;
    } catch (const std::exception &error) {
        std::printf("fake_game: FAILED %s\n", error.what());
        return 1;
    }
}
