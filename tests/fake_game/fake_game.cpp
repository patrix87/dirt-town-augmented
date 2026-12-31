// fake_game.cpp - a stand-in for Dirt Town: draws with SDL's GPU functions as the game does, with SDL3_DYNAMIC_API
// naming the mod, so the whole mod runs without the game. Its renderer takes a camera and uploads a view block like the
// game's, and paints its picture red or green, after the side of the game's camera it is called for. Late in the game
// the picture gets blue too, and then the game draws it into a new image: the headset must be shown each change.
// Over that it draws yellow wherever its depth test lets it: in the headset, everywhere but in the part the lenses
// hide. In the lower part of the picture the yellow has a thin line and two edges in it (fake_scene.hlsl), for the
// mod's smoothing of edges. Usage:
// dtvr_fake_game flat|vr|smooth|dlaa|dlss|taa|flattaa|fsr|menu|vrmenu|perf|vrperf|vrclock|vrwait|vradvice|
//                pair|samecam|onerun|flatcap|vrcap|late|lost|switch|
//                canted|cantedrun|mirrorpair|mirrorrun|vrpictures|gpulost <the mod's log>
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
//   flattaa flat, with the setting for the mod's own smoothing over frames on the flat picture; and launched flat, as
//           the launcher's Play on Desktop does: the mod must not have called OpenXR at all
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
//   flatcap flat, with the Frame Rate Limit at 144 frames a second: over the last 300 frames the game must make no more
//           than the limit and 5 %, and the log must say the limit; and with
//           the game's own cab camera on the desktop, the view must never be fixed to the seat; and the cab has two
//           mirrors, the driver's head turned 57 degrees aside: the mod must find the seat and tell the left one from
//           the right one all the same
//   vrcap   with the fake headset and the Frame Rate Limit at 72: while the headset is off (its first 240 frames), the
//           game must make no more frames a second than the limit and 5 % (over 75 of them); once it is put on, the
//           limit must stop, and the log must say it, and that the mod plays in VR from then on, with VR's mirror
//           turns; in every run the game's window must never wait for the monitor; and with the game's own cab camera
//           on the desktop, the view must be fixed to the seat only once in VR
//   late    with the fake headset not there for the first 200 frames, and a plain runtime: another name, no hidden
//           area, pictures with red first only. The player must be told once that there is no headset; once it is
//           there, the game must go on in VR by itself as in the vr run, with one instance ever created
//   lost    with the fake headset, which drops out in play and comes back, has a call that fails, and whose runtime
//           then closes: after the first two the game must be back in VR by itself; after the third nothing must be
//           created until F10 is pressed, and then once; each told to the player, and the eyes right at the end
//   switch  launched flat, with the fake headset, and F10, which switches between VR and the desktop, pressed four
//           times: no call of OpenXR before the first; in VR after it; back on the desktop after the second, the
//           session ended in the order OpenXR asks for, and nothing created until the third, in VR again; at the fourth
//           the runtime never answers: the game must leave it after two seconds. Then in VR once more, the eyes right
//           at the end, each step told to the player
//   canted  the pair run with each eye turned 10 degrees outwards, as an angled display's, the camera standing at the
//           end and a post at each side that only one eye sees, near its outer edge; the renderer leaves out what its
//           camera does not see. Each pixel of each eye is checked against a ray cast from where the fake headset has
//           that eye
//   cantedrun the same with both eyes from one run (One Run), which must also show what the canted run did
//   mirrorpair the pair run with two mirrors ahead in the cab, each with a pole of its own behind the player: the game
//           draws each mirror's picture, goes over it in a pass without depth and copies it beside the other's, as Dirt
//           Town does (its census, 2026-12-24), and the glasses read that. Each eye must see each pole where a convex
//           mirror's image of it is from that eye, which the mod's code has no part in working out
//   mirrorrun the same with both eyes from one run (One Run): each eye must be the mirrorpair run's, and the log must
//           say that the mirrors' passes were played again
//   streamer the pair run with Spectator View's Streamer View: the window must be filled, pixel by pixel, by what a
//           ray cast from the middle of the head meets, at the game's own field of view and in the window's shape,
//           though the game's own camera looks 14 degrees aside and its images have an eye's size and shape; the eyes
//           must be the pair run's; and the renderer must run once more in each frame, which it must not do in the pair
//           and onerun runs
//   streamerrun the same with both eyes from one run (One Run)
//   streamersmaa the streamer run with the Streamer View's edges smoothed with SMAA: as without away from the edges,
//   and those mixed
//   streamertaa the streamerrun run with them smoothed over frames (TAA), the same way
//   vrpictures the vr run, but for some frames the game draws no scene and makes pictures of modded machines, larger
//           than the eyes, with a renderer of its own: each must be drawn once, by the game's own camera for it, and
//           the headset be shown the scene again as before
//   gpulost with the fake headset, settings other than the mod's defaults and the smoothing switched by F4 in play: the
//           graphics card is then taken away (ID3D12Device5::RemoveDevice), as a driver that hangs does, and nothing
//           more is drawn. The mod's log must say so before the game goes on, once, with the settings of that moment;
//           and the game must close all the same. In every other run the log must have the graphics card's name and
//           not a word of a loss. Skipped where Direct3D 12 cannot be told to do that
// The pair, samecam and onerun runs also have a row of clods of dirt, which a compute shader leaves out where its view
// does not see them, as Dirt Town's does: each eye must have those that only it sees, at its outer edge.
// The pair runs' renderer draws a shared depth of its own first (as the game's shadows), then the scene into an image
// of the eye with a pole from a vertex buffer it uploads anew before that pass and again with other places after it (a
// pass played again later than right after it would draw the pole elsewhere), and last a pass that reads that image
// into the final picture, as the game's last passes read its scene.
// In the flat and the onerun run the interface of the last ten frames also draws a square over the whole window with a
// texture that does not exist, as Dirt Town's did as its menu with the map opened: the game must go on, the interface
// be as without it, and the log say so once; in every other run nothing of it. In every run the game updates its sound
// before it draws a frame of the map, with its camera: in the headset the sound must be heard from midway between the
// eyes of the frame before, turned as they are between them, flat and in the smooth run, whose setting is off, from the
// game's own camera; and a clip's sound always from the clip's. In every run the player once presses the control to
// change the view, which the game has a function and a row in its table of controls for, as the game's own: the mod
// must find both, and pass the press on. In the flat, vr and smooth runs the player then taps the control to look
// behind, and holds it: the game must see both as they are, the mod's view must go ahead with the tap once, and the
// headset be recentered with it in the vr run, but not in the smooth run, whose setting for that is off. In every run
// the game lists what the player can do nearby before each frame, by functions that begin as the game's own, with the
// chain in hand in every other frame: then the vehicles must be left out and the rest be as it was, and nothing in the
// smooth run, whose setting is off and which must not hook the function. In every other run the performance view is not
// shown, and nothing of it is made. In every run with the fake headset, the mod's calls of each of its frames must come
// in their order, which it checks as a runtime does. With the fake headset, the left eye's last picture is written to
// fake_game_<mode>.png in the current folder, to look at. Exit code 77: no Direct3D 12 here, nothing tested; or, in the
// dlaa and dlss runs, no DLSS here, in the fsr run no FSR. For a look at the mod's cost at a real headset's size, by
// hand: with DTVR_FAKE_EYE=2848x3168 in the environment the fake headset's eyes have that size (the checks of the
// pictures then fail, as they are made for 100 x 110), and with DTVR_FAKE_DEBUG=1 the mod runs with its debug setting,
// which writes the graphics card's time of each frame to DirtTownAugmented-frames.csv beside its log. With
// DTVR_FAKE_DLSS=balanced or performance the dlss run has that DLSS in the place of Quality (its checks of the log then
// fail, as they are made for Quality). For measuring, as tools/bench.py does: DTVR_FAKE_WINDOW=3840x2160 gives the
// game's window that size, and with it the interface and its panel (nothing is checked then either);
// DTVR_FAKE_FRAMES=1500 has the game draw so many frames, and say how long each of those after the usual 400 took;
// DTVR_FAKE_MENU_OPEN=1 keeps the menu runs' menu open to the end; DTVR_FAKE_SETTINGS="lens_mask = off;resolution = 80"
// adds lines to the mod's settings; and DTVR_FAKE_STABLE=1 holds the graphics card's clock still, as Direct3D 12 does
// on a PC in Windows' developer mode, so that its times are the same from run to run.
#include <algorithm>
#include <array>
#include <bit>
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
#include <span>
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
#include "gamedata/nearby_actions.h"
#include "menu/performance_window.h"
#include "mod/game_gpu.h"
#include "stereo/game_camera.h"
#include "stereo/mirror_turn.h"
#include "ui/panel_layout.h"

namespace {

using dtvr::gamedata::NearbyAction;
using dtvr::gamedata::NearbyList;
using dtvr::stereo::GameCamera;

constexpr int kSkipped = 77;
constexpr int kFrames = 400;      // the mod watches candidates for the game's functions for 90 of them
constexpr int kMenuFrames = 110;  // the main menu, then the map; the fake headset is put on after that
constexpr int kWindowSize = 64;
constexpr Uint32 kMonitorWidth = 128;  // pixels: a wider window's, for the smooth run (monitorIsRight)
constexpr Uint32 kMonitorHeight = 64;
constexpr int kTinted = 370;  // the frame from which the picture has blue in it
constexpr int kSwapped =
    385;  // the frame from which the game draws its picture into a new image, and the old one first
constexpr Uint8 kNoBlue = 0;
constexpr Uint8 kSwapBlue = 51;  // in the frame of the swap only
constexpr Uint8 kAllBlue = 255;
constexpr double kCameraX = 10.0;
constexpr float kCabNear = 0.05f;       // metres
constexpr double kSeatBelowHead = 1.1;  // metres
constexpr ImU32 kSheet = IM_COL32(0, 0, 255, 128);
constexpr SDL_GPUTextureFormat kPictureFormat = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
constexpr SDL_GPUTextureFormat kDepthFormat = SDL_GPU_TEXTUREFORMAT_D32_FLOAT;
// The game's image of its shadow maps, before it has the machine's own, pixels.
constexpr Uint32 kShadowsWide = 3072;
constexpr Uint32 kShadowsHigh = 2048;

// What a run tests.
enum class Mode : std::uint8_t {
    flat,
    vr,
    smooth,
    dlaa,
    dlss,
    taa,
    flatTaa,       // flat, with the mod's TAA on the flat picture
    fsr,           // with AMD's FSR Native AA
    menu,          // flat, with the mod's settings menu opened, used and closed by keys
    vrMenu,        // the same with the fake headset: the menu on a panel of its own
    perf,          // flat, with the performance view shown, then hidden by its key
    vrPerf,        // the same with the fake headset: the view on a panel fixed to the head
    vrClock,       // with the fake headset in real time, and the game's clock in its rhythm
    vrWait,        // with the fake headset in real time, waited for at the end of each frame
    vrAdvice,      // with the fake headset in real time: how long the frames worked, kept in a file
    pair,          // with the fake headset, the eyes told apart by a pole's parallax, each from its own place
    sameCam,       // the same, both eyes from one camera between them
    oneRun,        // the same, both eyes from one run of the renderer
    flatCap,       // flat, with the Frame Rate Limit
    vrCap,         // with the fake headset and the Frame Rate Limit, limited while it is off
    late,          // with a headset that comes while the game runs, of a plain runtime
    lost,          // with a headset that drops out and comes back, and a runtime that closes
    switched,      // launched flat, to VR and back by the key
    canted,        // the pair run with eyes turned outwards
    cantedRun,     // the same, both eyes from one run of the renderer
    mirrorPair,    // the pair run with mirrors to look into
    mirrorRun,     // the same, both eyes from one run of the renderer
    streamer,      // the pair run with the Streamer View on the monitor
    streamerRun,   // the same, both eyes from one run of the renderer
    streamerSmaa,  // the streamer run with the Streamer View's edges smoothed with SMAA
    streamerTaa,   // and the streamerrun run with them smoothed over frames
    vrPictures,    // with the fake headset, and pictures made of modded machines
    gpuLost,       // with the fake headset, and the graphics card taken away while it plays
};

// Whether the fake headset's eyes are turned outwards, and by how much.
constexpr int kCantDegrees = 10;

bool isCanted(Mode mode) {
    return mode == Mode::canted || mode == Mode::cantedRun;
}

// Whether a run has mirrors to look into, in the cab.
bool looksInMirrors(Mode mode) {
    return mode == Mode::mirrorPair || mode == Mode::mirrorRun;
}

// Whether the monitor has the Streamer View.
bool isStreamer(Mode mode) {
    return mode == Mode::streamer || mode == Mode::streamerRun || mode == Mode::streamerSmaa ||
           mode == Mode::streamerTaa;
}

// Whether the mod smooths the Streamer View's edges.
bool smoothsStreamer(Mode mode) {
    return mode == Mode::streamerSmaa || mode == Mode::streamerTaa;
}

// Whether the headset has a queue of its own and a thread that hands its frames over: off in two runs, one of which
// has a headset that comes later.
bool hasOwnQueue(Mode mode) {
    return mode != Mode::sameCam && mode != Mode::late;
}

// Whether both eyes are drawn from one run of the renderer (Eye Drawing: One Run).
bool isOneRun(Mode mode) {
    return mode == Mode::streamerRun || mode == Mode::streamerTaa || mode == Mode::oneRun || mode == Mode::cantedRun ||
           mode == Mode::mirrorRun;
}

// Whether a run tells the eyes apart by what they see of the world, the same for every way of drawing them: the
// picture cleared to grey whatever the camera, a pole 1 m ahead and the wall.
bool isPairRun(Mode mode) {
    return mode == Mode::pair || mode == Mode::sameCam || mode == Mode::oneRun || isCanted(mode) ||
           looksInMirrors(mode) || isStreamer(mode);
}

// Whether a pair run has the clods of dirt: the eyes with nothing else beside the wall.
bool hasClods(Mode mode) {
    return mode == Mode::pair || mode == Mode::sameCam || mode == Mode::oneRun || isStreamer(mode);
}

// Whether a pair run has the shadow maps drawn at twice their size: those whose eyes must be as another run's, which
// has them at the game's.
bool hasSharperShadows(Mode mode) {
    return isPairRun(mode) && mode != Mode::pair && mode != Mode::mirrorPair && mode != Mode::canted;
}

// Whether a run shows the performance view.
bool showsPerformance(Mode mode) {
    return mode == Mode::perf || mode == Mode::vrPerf;
}

// Whether a run opens the mod's settings menu.
bool opensMenu(Mode mode) {
    return mode == Mode::menu || mode == Mode::vrMenu;
}

// Whether a run's interface draws with a texture that does not exist: flat, and in One Run with the debug setting,
// where the bind goes through every hook the mod has on it.
bool drawsMissingTexture(Mode mode) {
    return mode == Mode::flat || mode == Mode::oneRun;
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
    bool immediatePresentSupported = false;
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
    SDL_GPUGraphicsPipeline *shadow = nullptr;       // what draws into the shared depth
    SDL_GPUGraphicsPipeline *shadowCheck = nullptr;  // and what looks it up in a corner of the final picture
    SDL_GPUSampler *point = nullptr;
    // In those with clods: the compute shader that leaves out those not in view, its list of the others and the
    // arguments of their draw, and the pipeline that draws them.
    SDL_GPUComputePipeline *clodCull = nullptr;
    SDL_GPUBuffer *clodList = nullptr;
    SDL_GPUBuffer *clodDraw = nullptr;
    SDL_GPUGraphicsPipeline *clods = nullptr;
    // By hand (DTVR_FAKE_GRAINS): what the grains' compute pass writes, and how long the game waited for each.
    SDL_GPUBuffer *grainList = nullptr;
    SDL_GPUBuffer *grainDraw = nullptr;
    std::vector<Uint64> grainWaits;    // nanoseconds
    PicturesSeen *pictures = nullptr;  // in the renderer of the pictures only
    // In the cap and the mirror runs: the pictures of the cab's two mirrors are drawn into these, one after the other.
    SDL_GPUTexture *mirrorPicture = nullptr;
    SDL_GPUTexture *mirrorDepth = nullptr;
    // In the mirror runs: what the pass after each mirror's draws into, the one picture with both side by side, and the
    // pipeline of the glasses, which read it.
    SDL_GPUTexture *mirrorFinished = nullptr;
    SDL_GPUTexture *mirrorPictures = nullptr;
    SDL_GPUGraphicsPipeline *glass = nullptr;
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
    // In the late, lost and switch runs: what the fake headset was asked for at each step was as it should be.
    bool connectionWasRight = true;
    int picturesBefore = 0;              // shown to it as it went
    std::vector<std::uint32_t> monitor;  // in the smooth and the streamer runs: what a window of another shape gets
    int rendered = 0;                    // runs of the renderer in the last frame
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
    block.at(dtvr::stereo::kShadowTexelAt) = 1.0f / static_cast<float>(kShadowsHigh);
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

// The cab's mirrors, the left and the right one, each looking straight back, from the driver's head when it looks
// ahead, metres: in the cap runs far to the sides, in the mirror runs where both eyes see them.
using CabMirrors = std::array<dtvr::Vector3, 2>;
constexpr CabMirrors kCabMirrors{{{-1.0, 0.0, -0.6}, {1.0, 0.0, -0.6}}};
constexpr CabMirrors kSeenMirrors{{{-0.25, 0.1, -0.4}, {0.25, 0.1, -0.4}}};
constexpr double kMirrorHalf = 0.1;    // metres, each side of the glass
constexpr Uint32 kMirrorSide = 48;     // pixels of a mirror's picture: no size of the eye's
constexpr float kMirrorWide = 2.0f;    // the game's own: twice as wide as a flat mirror, as in a cab
constexpr double kMirrorFocal = 1.0;   // metres: the mod shows it as wide, k = 0.5, so f = k / (1 - k)
constexpr double kBehindHalf = 0.25;   // metres: half the width of a pole behind the player
constexpr double kBehindHeight = 3.0;  // and half its height
// The poles behind the player in the mirror runs, one for each mirror, from the driver's head.
constexpr CabMirrors kBehind{{{-2.06, 0.0, 2.5}, {1.9, 0.0, 2.5}}};

const CabMirrors &cabMirrors(const Game &game) {
    return looksInMirrors(game.mode) ? kSeenMirrors : kCabMirrors;
}

// A place in the cab, from the camera the game draws from.
dtvr::Vector3 fromCamera(const dtvr::Vector3 &inCab, const GameCamera &eye) {
    const Drawn &driver = drawnList().at(driverAt());
    return dtvr::Vector3{driver.place[0], driver.place[1] + kSeatBelowHead, driver.place[2]} + inCab -
           dtvr::stereo::placeOf(eye);
}

// The view-projection the game draws a mirror's picture with, for a glass at c, from the eye that looks along +z: from
// c - k (c - E'), E' the eye's reflection in the glass, with the glass as its window, and w how far ahead of there. The
// depth is 1 at the glass and 0 far away.
dtvr::Matrix4 mirrorView(const dtvr::Vector3 &glass, double k) {
    const dtvr::Vector3 from{glass.x * (1.0 - k), glass.y * (1.0 - k), glass.z * (1.0 + k)};
    const double window = glass.z - from.z;  // how far ahead the glass is
    const auto aside = [&](double centre, double camera) {
        return static_cast<float>(-(centre - camera) / kMirrorHalf);
    };
    const auto offset = [&](double centre, double camera) {
        return static_cast<float>((-camera * window + (centre - camera) * from.z) / kMirrorHalf);
    };
    const auto across = static_cast<float>(window / kMirrorHalf);
    return {across,
            0.0f,
            0.0f,
            0.0f,
            0.0f,
            across,
            0.0f,
            0.0f,
            aside(glass.x, from.x),
            aside(glass.y, from.y),
            0.0f,
            1.0f,
            offset(glass.x, from.x),
            offset(glass.y, from.y),
            static_cast<float>(window),
            static_cast<float>(-from.z)};
}

// A mirror's camera and glass as the game's function has them (src/gamedata/mirror_hook.cpp).
constexpr std::size_t kCameraFloats = 52;
constexpr std::size_t kMadeViewProjectionAt = 32;
constexpr std::size_t kGlassFloats = 20;

void *makeMirrorCamera(void *camera, const float *glass, float /*reach*/, float /*gap*/, float wide) {
    const std::span middle(glass, 3);
    const dtvr::Matrix4 made = mirrorView({middle[0], middle[1], middle[2]}, 1.0 / static_cast<double>(wide));
    std::ranges::copy(made, std::span(static_cast<float *>(camera), kCameraFloats).begin() + kMadeViewProjectionAt);
    return camera;
}

constexpr std::size_t kMirrorCameraBytes = 168;  // of the code below

// The function the mod looks for, by how the game's own begins: it keeps registers and reads its arguments; then, here,
// they are put back, and makeMirrorCamera goes on in its place. In a section of its own that may be run.
struct MirrorCameraCode {
    std::array<unsigned char, kMirrorCameraBytes> code;
    decltype(&makeMirrorCamera) next;  // the last instruction jumps to it
};

#pragma section(".mirror", read, execute)
__declspec(allocate(".mirror")) const MirrorCameraCode kMirrorCameraCode{
    .code = {0x48, 0x81, 0xec, 0x68, 0x01, 0x00, 0x00, 0xc5, 0xf8, 0x11, 0xb4, 0x24, 0xc0, 0x00, 0x00, 0x00, 0xc5,
             0xf8, 0x11, 0xbc, 0x24, 0xd0, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x84, 0x24, 0xe0, 0x00, 0x00, 0x00,
             0xc5, 0x78, 0x11, 0x8c, 0x24, 0xf0, 0x00, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x94, 0x24, 0x00, 0x01, 0x00,
             0x00, 0xc5, 0x78, 0x11, 0x9c, 0x24, 0x10, 0x01, 0x00, 0x00, 0xc5, 0x78, 0x11, 0xa4, 0x24, 0x20, 0x01,
             0x00, 0x00, 0xc5, 0x78, 0x11, 0xac, 0x24, 0x30, 0x01, 0x00, 0x00, 0xc5, 0x78, 0x11, 0xb4, 0x24, 0x40,
             0x01, 0x00, 0x00, 0xc5, 0x78, 0x11, 0xbc, 0x24, 0x50, 0x01, 0x00, 0x00, 0xc5, 0xfa, 0x10, 0x0d, 0x00,
             0x00, 0x00, 0x00, 0xc5, 0x78, 0x10, 0x02, 0xc5, 0xfa, 0x11, 0x94, 0x24, 0x80, 0x01, 0x00, 0x00, 0x48,
             0x89, 0xc8, 0xc5, 0xfa, 0x10, 0x94, 0x24, 0x90, 0x01, 0x00, 0x00, 0xc5, 0x78, 0x10, 0x84, 0x24, 0xe0,
             0x00, 0x00, 0x00, 0xc5, 0xfa, 0x10, 0x94, 0x24, 0x80, 0x01, 0x00, 0x00, 0x48, 0x81, 0xc4, 0x68, 0x01,
             0x00, 0x00, 0xff, 0x25, 0x07, 0x00, 0x00, 0x00, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc, 0xcc},
    .next = &makeMirrorCamera};

// The function that such code is.
template <class Function>
Function *functionIn(std::span<const unsigned char> code) {
    // NOLINTNEXTLINE(performance-no-int-to-ptr): a pointer to data is made one to a function by its number only
    return reinterpret_cast<Function *>(reinterpret_cast<std::uintptr_t>(code.data()));
}

// The view-projection of a mirror's picture for a glass at c, by the game's function: the mod's, once it has hooked it.
dtvr::Matrix4 mirrorCamera(const dtvr::Vector3 &glass) {
    constexpr float kReach = 200.0f;  // metres
    constexpr float kGap = 0.002f;
    // Its middle, its normal, its two axes and its halves.
    alignas(32) const std::array<float, kGlassFloats> place{static_cast<float>(glass.x),
                                                            static_cast<float>(glass.y),
                                                            static_cast<float>(glass.z),
                                                            0.0f,
                                                            0.0f,
                                                            0.0f,
                                                            1.0f,
                                                            0.0f,
                                                            1.0f,
                                                            0.0f,
                                                            0.0f,
                                                            0.0f,
                                                            0.0f,
                                                            1.0f,
                                                            0.0f,
                                                            0.0f,
                                                            static_cast<float>(kMirrorHalf),
                                                            static_cast<float>(kMirrorHalf),
                                                            0.0f,
                                                            0.0f};
    alignas(32) std::array<float, kCameraFloats> camera{};
    const auto make = functionIn<decltype(makeMirrorCamera)>(kMirrorCameraCode.code);
    make(camera.data(), place.data(), kReach, kGap, kMirrorWide);
    dtvr::Matrix4 made{};
    std::ranges::copy(std::span(camera).subspan(kMadeViewProjectionAt, made.size()), made.begin());
    return made;
}

// The cameras of the run's mirrors, made once, before it draws anything: the glasses find their points with them too.
using MirrorViews = std::array<dtvr::Matrix4, 2>;

MirrorViews mirrorViews(const Game &game, const GameCamera &eye) {
    MirrorViews views{};
    std::ranges::transform(cabMirrors(game), views.begin(),
                           [&eye](const dtvr::Vector3 &glass) { return mirrorCamera(fromCamera(glass, eye)); });
    return views;
}

// Whether the game draws the pole behind the player in this mirror's picture: it leaves out what is beyond one side of
// what the mirror's camera sees through the glass, or behind it, as Dirt Town's does.
bool isInMirror(std::size_t pole, const GameCamera &eye, const dtvr::Matrix4 &view) {
    const dtvr::Vector3 middle = fromCamera(kBehind.at(pole), eye);
    constexpr std::size_t kSides = 5;
    std::array<int, kSides> beyond{};
    for (const double right : {-kBehindHalf, kBehindHalf}) {
        for (const double upwards : {-kBehindHeight, kBehindHeight}) {
            const std::array<double, 4> corner{middle.x + right, middle.y + upwards, middle.z, 1.0};
            std::array<double, 4> clip{};
            for (std::size_t i = 0; i < view.size(); i++) {
                clip.at(i % 4) += static_cast<double>(view.at(i)) * corner.at(i / 4);
            }
            beyond[0] += clip[0] < -clip[3] ? 1 : 0;
            beyond[1] += clip[0] > clip[3] ? 1 : 0;
            beyond[2] += clip[1] < -clip[3] ? 1 : 0;
            beyond[3] += clip[1] > clip[3] ? 1 : 0;
            beyond[4] += clip[3] < 0.0 ? 1 : 0;
        }
    }
    constexpr int kCorners = 4;
    return std::ranges::none_of(beyond, [](int count) { return count == kCorners; });
}

constexpr Uint32 kPoleCorners = 6;  // of its two triangles
Uint32 firstBehind();

// In the mirror runs, once a mirror's picture is drawn: a pass over it, without depth, into another image, then a copy
// of that beside the other mirror's, as the game does.
void finishMirror(const Game &game, SDL_GPUCommandBuffer *commands, Uint32 mirror) {
    SDL_GPUColorTargetInfo target{};
    target.texture = game.mirrorFinished;
    target.load_op = SDL_GPU_LOADOP_DONT_CARE;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, game.post);
    const SDL_GPUTextureSamplerBinding read{.texture = game.mirrorPicture, .sampler = game.point};
    SDL_BindGPUFragmentSamplers(pass, 0, &read, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
    SDL_GPUCopyPass *const copy = SDL_BeginGPUCopyPass(commands);
    const SDL_GPUTextureLocation from{
        .texture = game.mirrorFinished, .mip_level = 0, .layer = 0, .x = 0, .y = 0, .z = 0};
    const SDL_GPUTextureLocation into{
        .texture = game.mirrorPictures, .mip_level = 0, .layer = 0, .x = mirror * kMirrorSide, .y = 0, .z = 0};
    SDL_CopyGPUTextureToTexture(copy, &from, &into, kMirrorSide, kMirrorSide, 1, false);
    SDL_EndGPUCopyPass(copy);
}

// One mirror's pass, before the scene, as the game draws it: with a view block of its own. In the mirror runs it has
// the pole behind the player that the mirror shows, when the game selected it (parts).
void drawMirror(const Game &game, SDL_GPUCommandBuffer *commands, const dtvr::Matrix4 &view, std::size_t pole,
                bool parts) {
    constexpr std::size_t kViewFloats = 532;
    constexpr std::size_t kInverseAt = 16;
    constexpr std::size_t kViewAt = 48;
    constexpr SDL_FColor kTeal{0.0f, 0.3f, 0.3f, 1.0f};
    SDL_GPUColorTargetInfo target{};
    target.texture = game.mirrorPicture;
    target.clear_color = kTeal;
    target.load_op = SDL_GPU_LOADOP_CLEAR;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = game.mirrorDepth;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const pass = SDL_BeginGPURenderPass(commands, &target, 1, &depth);
    std::array<float, kViewFloats> block{};
    std::ranges::copy(view, block.begin());
    std::ranges::copy(view, block.begin() + kInverseAt);
    std::ranges::copy(dtvr::rotationMatrix(dtvr::aboutUp(std::numbers::pi)), block.begin() + kViewAt);
    SDL_PushGPUVertexUniformData(commands, 0, block.data(), sizeof block);
    if (parts) {
        SDL_BindGPUGraphicsPipeline(pass, game.polePipeline);
        const SDL_GPUBufferBinding places{.buffer = game.pole, .offset = 0};
        SDL_BindGPUVertexBuffers(pass, 0, &places, 1);
        SDL_DrawGPUPrimitives(pass, kPoleCorners, 1, firstBehind() + static_cast<Uint32>(pole) * kPoleCorners, 0);
    }
    SDL_EndGPURenderPass(pass);
}

// Which of the cab's mirrors is at this place in the game's list: now and then in the other order, as the game has them
// by how large they look.
std::size_t mirrorAt(const Game &game, std::size_t place) {
    constexpr int kSameOrder = 7;  // frames
    const bool turned = game.frame / kSameOrder % 2 != 0;
    return turned ? cabMirrors(game).size() - 1 - place : place;
}

// What the game's renderer has of its mirrors, at the places the mod reads them (src/gamedata/mirror_draw_hook.cpp).
constexpr std::size_t kListedBytes = 0x170;
constexpr std::size_t kSideAt = 0x65c;
constexpr std::size_t kListedAt = 0xae8;
constexpr std::size_t kCountAt = 0xaf0;
constexpr std::size_t kPicturesAt = 0xb58;

struct ListedGlass {
    std::array<float, kGlassFloats> glass{};
    std::array<float, kCameraFloats> camera{};
    std::uint32_t parts = 0;   // how many the game selected for it
    std::uint32_t mirror = 0;  // which of the cab's it is: this game's own
    std::array<std::byte, kListedBytes - (kGlassFloats + kCameraFloats) * sizeof(float) - 2 * sizeof(std::uint32_t)>
        rest{};
};

static_assert(sizeof(ListedGlass) == kListedBytes);

struct RendererBlock {
    std::array<std::byte, kSideAt> before{};
    float side = static_cast<float>(kMirrorSide);
    std::array<std::byte, kListedAt - kSideAt - sizeof(float)> between{};
    ListedGlass *listed = nullptr;
    std::size_t count = 0;
    std::array<std::byte, kPicturesAt - kCountAt - sizeof(std::size_t)> after{};
    SDL_GPUTexture *pictures = nullptr;
};

static_assert(offsetof(RendererBlock, side) == kSideAt && offsetof(RendererBlock, listed) == kListedAt &&
              offsetof(RendererBlock, count) == kCountAt && offsetof(RendererBlock, pictures) == kPicturesAt);

// Which of the cab's mirrors were drawn, a bit each, in each run of the renderer that had them in sight, by the frame.
struct MirrorTurn {
    int frame = 0;
    unsigned selected = 0;
    unsigned drawn = 0;
};

std::vector<MirrorTurn> &mirrorTurns() {
    static std::vector<MirrorTurn> turns;
    return turns;
}

// The game's function that selects the parts a camera sees: here the pole behind the player, for a mirror.
std::uint32_t selectParts(const RendererBlock *renderer, const float *viewProjection, const double * /*camera*/,
                          std::uint32_t /*kind*/, float /*least*/, const Game * /*draws*/, const GameCamera *eye,
                          float /*reach*/, void * /*counts*/, std::uint32_t /*shadows*/) {
    for (const ListedGlass &listed : std::span(renderer->listed, renderer->count)) {
        const std::span made = std::span(listed.camera).subspan(kMadeViewProjectionAt, 16);
        if (made.data() == viewProjection) {
            mirrorTurns().back().selected |= 1U << listed.mirror;
            dtvr::Matrix4 view{};
            std::ranges::copy(made, view.begin());
            return isInMirror(listed.mirror, *eye, view) ? 1 : 0;
        }
    }
    return 0;
}

// The game's function that draws the mirrors in its list, each into its place there.
void drawListed(const RendererBlock *renderer, SDL_GPUCommandBuffer *commands, const Game *game, void * /*view*/,
                void * /*camera*/, int /*first*/, int /*second*/, int /*third*/) {
    Uint32 place = 0;
    for (const ListedGlass &listed : std::span(renderer->listed, renderer->count)) {
        dtvr::Matrix4 view{};
        std::ranges::copy(std::span(listed.camera).subspan(kMadeViewProjectionAt, view.size()), view.begin());
        drawMirror(*game, commands, view, listed.mirror, listed.parts != 0);
        finishMirror(*game, commands, place++);
        mirrorTurns().back().drawn |= 1U << listed.mirror;
    }
}

// The two as the mod looks for them: the first by how the game's own begins and by its loop, the second by the
// renderer's call of it. Each begins as the game's; what it keeps is put back (as in kMirrorCameraCode), and the
// function above goes on in its place.
template <class Function, std::size_t kBytes>
struct BeginningCode {
    std::array<unsigned char, kBytes> code;
    Function *next;  // the last instruction jumps to it
};

constexpr std::array<unsigned char, 144> kDrawBeginning{
    0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xec, 0xc8, 0x09, 0x00,
    0x00, 0xc5, 0xf8, 0x11, 0xb4, 0x24, 0x50, 0x09, 0x00, 0x00, 0xc5, 0xf8, 0x11, 0xbc, 0x24, 0x60, 0x09, 0x00,
    0x00, 0xc5, 0x78, 0x11, 0x84, 0x24, 0x70, 0x09, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x8c, 0x24, 0x80, 0x09, 0x00,
    0x00, 0xc5, 0x78, 0x11, 0x94, 0x24, 0x90, 0x09, 0x00, 0x00, 0xc5, 0x78, 0x11, 0x9c, 0x24, 0xa0, 0x09, 0x00,
    0x00, 0xc5, 0x78, 0x11, 0xa4, 0x24, 0xb0, 0x09, 0x00, 0x00, 0x4c, 0x8b, 0xbc, 0x24, 0x30, 0x0a, 0x00, 0x00,
    0x4c, 0x89, 0x8c, 0x24, 0x28, 0x0a, 0x00, 0x00, 0x48, 0x89, 0xcb, 0x48, 0x89, 0xd6, 0x4c, 0x89, 0xc5, 0x48,
    0x83, 0xb9, 0xf0, 0x0a, 0x00, 0x00, 0x00, 0x0f, 0x84, 0x00, 0x00, 0x00, 0x00, 0xc5, 0xfa, 0x10, 0x05, 0x00,
    0x00, 0x00, 0x00, 0xc5, 0xfa, 0x10, 0x91, 0x5c, 0x06, 0x00, 0x00, 0x48, 0x8b, 0x91, 0x58, 0x0b, 0x00, 0x00};
constexpr std::array<unsigned char, 31> kDrawLoop{0x4d, 0x69, 0xd5, 0x70, 0x01, 0x00, 0x00, 0x48, 0x8b, 0x94, 0x24,
                                                  0x28, 0x0a, 0x00, 0x00, 0x41, 0xb8, 0x50, 0x08, 0x00, 0x00, 0x4c,
                                                  0x89, 0xe1, 0x4c, 0x03, 0x93, 0xe8, 0x0a, 0x00, 0x00};
// Eight registers kept; sub rsp, how many bytes, in 32 bits.
constexpr std::array<unsigned char, 15> kSelectBeginning{0x41, 0x57, 0x41, 0x56, 0x41, 0x55, 0x41, 0x54,
                                                         0x55, 0x57, 0x56, 0x53, 0x48, 0x81, 0xec};
// The renderer's call of the second for a mirror, from the first of its arguments (build 27535554, 0xcb5805): the
// counts, the shadows, the firsts, the view-projection, the kind, the reach and the least; call; the next entry; how
// many parts, in this one. The call's distance, 0 here, is put in below.
constexpr std::array<unsigned char, 108> kSelectCall{
    0x48, 0x8d, 0x87, 0x44, 0x01, 0x00, 0x00, 0x48, 0x89, 0xd9, 0xc7, 0x44, 0x24, 0x48, 0x00, 0x00, 0x00, 0x00,
    0x48, 0x89, 0x44, 0x24, 0x40, 0x48, 0x8d, 0x87, 0x24, 0x01, 0x00, 0x00, 0x48, 0x8d, 0x97, 0xd0, 0x00, 0x00,
    0x00, 0x41, 0xb9, 0x01, 0x00, 0x00, 0x00, 0xc5, 0xfe, 0x7f, 0x84, 0x24, 0x50, 0x02, 0x00, 0x00, 0xc5, 0xfa,
    0x10, 0x83, 0x60, 0x06, 0x00, 0x00, 0x4c, 0x8d, 0x84, 0x24, 0x50, 0x02, 0x00, 0x00, 0x48, 0x89, 0x44, 0x24,
    0x30, 0x48, 0x89, 0x6c, 0x24, 0x28, 0xc5, 0xfa, 0x11, 0x44, 0x24, 0x38, 0xc5, 0xfa, 0x11, 0x74, 0x24, 0x20,
    0xc5, 0xf8, 0x77, 0xe8, 0x00, 0x00, 0x00, 0x00, 0x48, 0x81, 0xc7, 0x70, 0x01, 0x00, 0x00, 0x89, 0x47, 0xb0};
constexpr std::size_t kSelectDistanceAt = 94;
// mov rdx, rsi: the first function read over it; and the registers both keep, put back.
constexpr std::array<unsigned char, 3> kSecondBack{0x48, 0x89, 0xf2};
constexpr std::array<unsigned char, 12> kRegistersBack{0x5b, 0x5e, 0x5f, 0x5d, 0x41, 0x5c,
                                                       0x41, 0x5d, 0x41, 0x5e, 0x41, 0x5f};
constexpr std::array<unsigned char, 2> kJump{0xff, 0x25};              // jmp [rip + how far], in 32 bits
constexpr std::array<unsigned char, 3> kAddToStack{0x48, 0x81, 0xc4};  // add rsp, how many bytes, in 32 bits

// A number as an instruction has it.
constexpr std::array<unsigned char, sizeof(std::uint32_t)> inCode(std::uint32_t number) {
    return std::bit_cast<std::array<unsigned char, sizeof number>>(number);
}

// Puts pieces of code one after the other, then a jump to the address after all of the code.
template <std::size_t kBytes, class... Pieces>
constexpr std::array<unsigned char, kBytes> codeOf(const Pieces &...pieces) {
    std::array<unsigned char, kBytes> code{};
    std::size_t filled = 0;
    const auto put = [&code, &filled](const auto &piece) {
        for (const unsigned char value : piece) {
            code.at(filled++) = value;
        }
    };
    (put(pieces), ...);
    put(kJump);
    put(inCode(static_cast<std::uint32_t>(kBytes - filled - sizeof(std::uint32_t))));  // from the jump's end
    return code;
}

constexpr std::size_t kDrawLoopAt = 0x3a0;
// The mod looks for the loop in so many bytes of the function: the game's own is longer (0xdc2 in build 27535554).
constexpr std::size_t kDrawBytes = 0x600;
constexpr std::size_t kSelectBytes = 0x30;
constexpr std::uint32_t kDrawStack = 0x9c8;  // bytes each takes of the stack as it begins
constexpr std::uint32_t kSelectStack = 0x838;

constexpr std::array<unsigned char, kDrawBytes> drawCode() {
    std::array<unsigned char, kDrawBytes> code =
        codeOf<kDrawBytes>(kDrawBeginning, kSecondBack, kAddToStack, inCode(kDrawStack), kRegistersBack);
    std::ranges::copy(kDrawLoop, code.begin() + kDrawLoopAt);
    return code;
}

// All in one, so that how far the call is from what it calls is known.
struct MirrorDrawCode {
    BeginningCode<decltype(drawListed), kDrawBytes> draw;
    BeginningCode<decltype(selectParts), kSelectBytes> select;
    std::array<unsigned char, kSelectCall.size()> selectCall;  // only looked at, never run
};

constexpr std::array<unsigned char, kSelectCall.size()> selectCall() {
    std::array<unsigned char, kSelectCall.size()> code = kSelectCall;
    constexpr std::size_t kCallEnd =
        offsetof(MirrorDrawCode, selectCall) + kSelectDistanceAt + sizeof(std::uint32_t);  // what it is counted from
    // Backwards: the 32 bits wrap, as the processor's do.
    std::ranges::copy(inCode(static_cast<std::uint32_t>(offsetof(MirrorDrawCode, select) - kCallEnd)),
                      code.begin() + kSelectDistanceAt);
    return code;
}

__declspec(allocate(".mirror")) constinit const MirrorDrawCode kMirrorDrawCode{
    .draw = {.code = drawCode(), .next = &drawListed},
    .select = {.code = codeOf<kSelectBytes>(kSelectBeginning, inCode(kSelectStack), kAddToStack, inCode(kSelectStack),
                                            kRegistersBack),
               .next = &selectParts},
    .selectCall = selectCall()};

// What the sound update was last called with: which camera, and what was in it.
struct HeardFrom {
    std::array<double, 4> place{};
    std::array<float, 3> angles{};  // yaw, pitch, roll
    bool operator==(const HeardFrom &) const = default;
};

struct SoundCall {
    const GameCamera *camera = nullptr;
    HeardFrom from;
};

SoundCall &soundCall() {
    static SoundCall call;
    return call;
}

void updateSound(void * /*audio*/, const void * /*world*/, const GameCamera *camera, float /*seconds*/) {
    soundCall() = {.camera = camera,
                   .from = {.place = camera->position, .angles = {camera->yaw, camera->pitch, camera->roll}}};
}

// The function the mod looks for, by how the game's own begins and reads the camera (build 27535554, 0xbb2720, with
// what is in between left out, and less of the stack taken); then what it keeps is put back, and the function above
// goes on in its place. And the play screen's call of it, whose camera comes from its stack frame.
constexpr std::array<unsigned char, 17> kSoundBeginning{0x41, 0x57, 0xb8, 0x28, 0x01, 0x00, 0x00, 0x41, 0x56,
                                                        0x41, 0x55, 0x41, 0x54, 0x55, 0x57, 0x56, 0x53};
constexpr std::uint32_t kSoundStack = 0x128;  // as above
constexpr std::array<unsigned char, 1> kCallTo{0xe8};
// sub rsp, rax; mov r13, r8; the number 20 and two empty blocks beside it; the yaw, the roll and the pitch.
constexpr std::array<unsigned char, 56> kSoundReads{
    0x48, 0x29, 0xc4, 0x4d, 0x89, 0xc5, 0xc7, 0x84, 0x24, 0x90, 0x00, 0x00, 0x00, 0x00, 0x00, 0xa0, 0x41, 0xc5, 0xfe,
    0x7f, 0x84, 0x24, 0x94, 0x00, 0x00, 0x00, 0xc5, 0xfe, 0x7f, 0x84, 0x24, 0xa8, 0x00, 0x00, 0x00, 0xc4, 0xc1, 0x7a,
    0x10, 0x45, 0x20, 0xc4, 0xc1, 0x7a, 0x10, 0x45, 0x2c, 0xc4, 0xc1, 0x7a, 0x10, 0x45, 0x24, 0xc5, 0xf8, 0x77};
constexpr std::size_t kSoundBytes = 0x80;
constexpr unsigned char kReturn = 0xc3;

constexpr std::array<unsigned char, kSoundBytes> soundCode() {
    // The game's call there makes sure of the stack: here, to the code's last byte, which returns at once.
    constexpr std::size_t kCallEnd = kSoundBeginning.size() + kCallTo.size() + sizeof(std::uint32_t);
    std::array<unsigned char, kSoundBytes> code =
        codeOf<kSoundBytes>(kSoundBeginning, kCallTo, inCode(kSoundBytes - 1 - kCallEnd), kSoundReads, kAddToStack,
                            inCode(kSoundStack), kRegistersBack);
    code.back() = kReturn;
    return code;
}

// sub rsp, 0x38; the first and the third argument into the stack frame, and from there; call; add rsp, 0x38; ret.
constexpr std::array<unsigned char, 40> kSoundCall{0x48, 0x83, 0xec, 0x38, 0x48, 0x89, 0x4c, 0x24, 0x20, 0x4c,
                                                   0x89, 0x44, 0x24, 0x28, 0x4c, 0x8b, 0x84, 0x24, 0x28, 0x00,
                                                   0x00, 0x00, 0x48, 0x8b, 0x8c, 0x24, 0x20, 0x00, 0x00, 0x00,
                                                   0xe8, 0x00, 0x00, 0x00, 0x00, 0x48, 0x83, 0xc4, 0x38, 0xc3};
constexpr std::size_t kSoundDistanceAt = 31;

struct SoundCode {
    BeginningCode<decltype(updateSound), kSoundBytes> update;
    std::array<unsigned char, kSoundCall.size()> play;
};

constexpr std::array<unsigned char, kSoundCall.size()> soundCallCode() {
    std::array<unsigned char, kSoundCall.size()> code = kSoundCall;
    constexpr std::size_t kCallEnd = offsetof(SoundCode, play) + kSoundDistanceAt + sizeof(std::uint32_t);
    std::ranges::copy(inCode(static_cast<std::uint32_t>(offsetof(SoundCode, update) - kCallEnd)),
                      code.begin() + kSoundDistanceAt);
    return code;
}

#pragma section(".sound", read, execute)
__declspec(allocate(".sound")) constinit const SoundCode kSoundCode{
    .update = {.code = soundCode(), .next = &updateSound}, .play = soundCallCode()};

// The game's table of controls, as far as the mod reads it: a pointer to the name of each, the number of the action a
// press does and whether it does one, and the number of a control that is asked for while it is held.
constexpr std::size_t kActionAt = 0x28;
constexpr std::size_t kControlRowBytes = 0x70;
constexpr std::size_t kAfterControl = kControlRowBytes - kActionAt - 3;  // the three numbers

struct ControlRow {
    const char *name = nullptr;
    std::array<unsigned char, 0x20> texts{};
    std::uint8_t action = 0;
    std::uint8_t doesAction = 0;
    std::uint8_t control = 0;
    std::array<unsigned char, kAfterControl> rest{};
};

static_assert(offsetof(ControlRow, action) == kActionAt && sizeof(ControlRow) == kControlRowBytes);

constinit const std::array<ControlRow, 3> kControls{{{.name = "player.camera", .action = 19, .doesAction = 1},
                                                     {.name = "player.camera_behind", .control = 0x15},
                                                     {.name = "player.use", .action = 20, .doesAction = 1}}};

// The control's row, looked for as the game runs, so that the table is in the program as the mod looks for it.
const ControlRow &controlNamed(std::string_view name) {
    return *std::ranges::find(kControls, name, [](const ControlRow &row) { return std::string_view(row.name); });
}

int &viewChanges() {
    static int changes = 0;
    return changes;
}

void doAction(void * /*context*/, std::uint32_t action, std::uint32_t /*fromPad*/) {
    viewChanges() += static_cast<std::uint8_t>(action) == controlNamed("player.camera").action ? 1 : 0;
}

// The function that does an action, by how the game's begins (build 27700264, 0x917ad0): push rdi; push rsi; push rbx;
// sub rsp, 0x20. What it keeps is put back, and the function above goes on in its place.
constexpr std::array<unsigned char, 7> kActionBeginning{0x57, 0x56, 0x53, 0x48, 0x83, 0xec, 0x20};
constexpr std::array<unsigned char, 7> kActionBack{0x48, 0x83, 0xc4, 0x20, 0x5b, 0x5e, 0x5f};
constexpr std::size_t kActionBytes = 0x20;
// The play screen's calls of it, for a key and for a gamepad's button (0x92fb76, 0x918f9b), only looked at, never run.
// Each call's distance, 0 here, is put in below.
constexpr std::array<unsigned char, 20> kKeyPressed{0x0f, 0xb6, 0x50, 0x28, 0x45, 0x31, 0xc0, 0x48, 0x8d, 0x8c,
                                                    0x24, 0x60, 0x25, 0x00, 0x00, 0xe8, 0x00, 0x00, 0x00, 0x00};
constexpr std::array<unsigned char, 22> kButtonPressed{0x0f, 0xb6, 0x13, 0x49, 0x8b, 0x4e, 0x28, 0x41,
                                                       0xb8, 0x01, 0x00, 0x00, 0x00, 0x48, 0x83, 0xc3,
                                                       0x01, 0xe8, 0x00, 0x00, 0x00, 0x00};

struct ActionCode {
    BeginningCode<decltype(doAction), kActionBytes> dispatch;
    std::array<unsigned char, kKeyPressed.size()> key;
    std::array<unsigned char, kButtonPressed.size()> button;
};

// A piece that ends with the distance to a place, both counted from the same start.
template <std::size_t kBytes>
constexpr std::array<unsigned char, kBytes> reaching(std::array<unsigned char, kBytes> piece, std::size_t begin,
                                                     std::size_t place) {
    std::ranges::copy(inCode(static_cast<std::uint32_t>(place - (begin + kBytes))),  // the 32 bits wrap
                      piece.end() - sizeof(std::uint32_t));
    return piece;
}

#pragma section(".view", read, execute)
__declspec(allocate(".view")) constinit const ActionCode kActionCode{
    .dispatch = {.code = codeOf<kActionBytes>(kActionBeginning, kActionBack), .next = &doAction},
    .key = reaching(kKeyPressed, offsetof(ActionCode, key), offsetof(ActionCode, dispatch)),
    .button = reaching(kButtonPressed, offsetof(ActionCode, button), offsetof(ActionCode, dispatch))};

// The player presses the control to change the view once. The fake game has no player on foot whose view would change.
void pressChangeView(const Game &game) {
    constexpr int kAt = 160;  // frame, on the map
    if (game.frame == kAt) {
        functionIn<decltype(doAction)>(kActionCode.dispatch.code)(nullptr, controlNamed("player.camera").action, 0);
    }
}

bool changeViewIsRight(const std::string &log) {
    if (viewChanges() == 1 && log.find("the game's Change view switches first person") != std::string::npos) {
        return true;
    }
    std::printf("fake_game: FAILED: %d presses to change the view got to the game, or the mod did not find it\n",
                viewChanges());
    return false;
}

// The player's hand on the control to look behind.
bool &behindHeld() {
    static bool held = false;
    return held;
}

bool controlDown(const void * /*bindings*/, std::uint32_t control, std::uint32_t /*set*/, void * /*pressed*/) {
    return static_cast<std::uint8_t>(control) == controlNamed("player.camera_behind").control && behindHeld();
}

// The function that says whether a control is down, by how the game's begins (build 27535554, 0x10c30): push rbp; push
// rdi; push rsi; push rbx; sub rsp, 0x48. What it keeps is put back.
constexpr std::array<unsigned char, 8> kDownBeginning{0x55, 0x57, 0x56, 0x53, 0x48, 0x83, 0xec, 0x48};
constexpr std::array<unsigned char, 8> kDownBack{0x48, 0x83, 0xc4, 0x48, 0x5b, 0x5e, 0x5f, 0x5d};
// The play screen's question to it for that control, with what adds up how long it is down, and what follows once it is
// let go (0x97203f, 0x976340); only looked at, never run: askLookBehind does what they do. The distances, 0 here, are
// put in below.
constexpr std::array<unsigned char, 45> kBehindAsked{
    0xba, 0x15, 0x00, 0x00, 0x00, 0xe8, 0x00, 0x00, 0x00, 0x00, 0x84, 0xc0, 0x0f, 0x84, 0x00,
    0x00, 0x00, 0x00, 0xc5, 0xfb, 0x10, 0x9c, 0x24, 0xe0, 0x06, 0x00, 0x00, 0xc5, 0xe3, 0x58,
    0x94, 0x24, 0x70, 0x06, 0x00, 0x00, 0xc5, 0xfb, 0x11, 0x94, 0x24, 0xe0, 0x06, 0x00, 0x00};
constexpr std::array<unsigned char, 53> kBehindLetGo{
    0xc5, 0xfb, 0x10, 0x94, 0x24, 0xe0, 0x06, 0x00, 0x00, 0xc5, 0xf9, 0x57, 0xc0, 0xc5, 0xf9, 0x2f, 0xd0, 0x0f,
    0x86, 0x18, 0xbd, 0xff, 0xff, 0xc5, 0xfb, 0x10, 0x05, 0x00, 0x00, 0x00, 0x00, 0xc5, 0xf9, 0x2f, 0xc2, 0x0f,
    0x87, 0x35, 0x5f, 0x00, 0x00, 0x48, 0xc7, 0x84, 0x24, 0xe0, 0x06, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00};
constexpr double kTapLimit = 0.25;  // seconds, the game's

struct BehindCode {
    BeginningCode<decltype(controlDown), kActionBytes> reader;
    std::array<unsigned char, kBehindAsked.size()> asked;
    std::array<unsigned char, kBehindLetGo.size()> letGo;
    double limit;
};

// Puts the distance to a place in a piece, whose own place is `begin`, both counted from the same start.
template <std::size_t kBytes>
constexpr void putDistance(std::array<unsigned char, kBytes> &piece, std::size_t distanceAt, std::size_t begin,
                           std::size_t place) {
    const std::size_t end = begin + distanceAt + sizeof(std::uint32_t);
    std::ranges::copy(inCode(static_cast<std::uint32_t>(place - end)),  // the 32 bits wrap
                      piece.begin() + static_cast<std::ptrdiff_t>(distanceAt));
}

constexpr BehindCode behindCode() {
    constexpr std::size_t kCallAt = 6;
    constexpr std::size_t kLetGoAt = 14;
    constexpr std::size_t kLimitAt = 27;
    BehindCode code{.reader = {.code = codeOf<kActionBytes>(kDownBeginning, kDownBack), .next = &controlDown},
                    .asked = kBehindAsked,
                    .letGo = kBehindLetGo,
                    .limit = kTapLimit};
    putDistance(code.asked, kCallAt, offsetof(BehindCode, asked), offsetof(BehindCode, reader));
    putDistance(code.asked, kLetGoAt, offsetof(BehindCode, asked), offsetof(BehindCode, letGo));
    putDistance(code.letGo, kLimitAt, offsetof(BehindCode, letGo), offsetof(BehindCode, limit));
    return code;
}

__declspec(allocate(".view")) constinit const BehindCode kBehindCode = behindCode();

// What the game made of the control: how long it was down so far, seconds, and in how many frames; how often a tap
// centred the view, and whether it ever looked behind.
struct BehindSeen {
    double clock = 0.0;
    Uint64 lastNs = 0;
    int down = 0;
    int centred = 0;
    bool lookedBehind = false;
};

BehindSeen &behindSeen() {
    static BehindSeen seen;
    return seen;
}

constexpr int kTapFrames = 2;
constexpr int kHoldFrames = 4;  // each of them slow, so that together they are longer than a tap

// Whether the player uses the control to look behind in this run.
constexpr bool asksLookBehind(Mode mode) {
    return mode == Mode::flat || mode == Mode::vr || mode == Mode::smooth;
}

// In those runs, before the frame is drawn: the player taps the control and then holds it, and the game
// asks for it and tells the two apart as Dirt Town does.
void askLookBehind(const Game &game) {
    constexpr int kTapAt = 220;  // frames, the headset on since long
    constexpr int kHoldAt = 240;
    constexpr Uint32 kSlowMs = 100;
    if (!asksLookBehind(game.mode)) {
        return;
    }
    const bool holds = game.frame >= kHoldAt && game.frame < kHoldAt + kHoldFrames;
    behindHeld() = holds || (game.frame >= kTapAt && game.frame < kTapAt + kTapFrames);
    if (holds) {
        SDL_Delay(kSlowMs);
    }
    BehindSeen &seen = behindSeen();
    const Uint64 now = SDL_GetTicksNS();
    const double seconds = static_cast<double>(now - std::exchange(seen.lastNs, now)) / SDL_NS_PER_SECOND;
    if (functionIn<decltype(controlDown)>(kBehindCode.reader.code)(
            nullptr, controlNamed("player.camera_behind").control, 0, nullptr)) {
        seen.down++;
        seen.clock += seconds;
        seen.lookedBehind = seen.lookedBehind || seen.clock > kTapLimit;
        return;
    }
    seen.centred += seen.clock > 0.0 && seen.clock < kTapLimit ? 1 : 0;
    seen.clock = 0.0;
}

// What is near the player, as the game lists it, by its numbers for the kinds: getting out, the chain's end, three of
// vehicles, a rock and a winch.
constexpr std::array<int, 7> kKindsNearby{1, 5, 8, 7, 9, 10, 15};

NearbyAction actionOf(int kind) {
    NearbyAction action{};
    action.fill(static_cast<std::byte>(kind));
    return action;
}

NearbyList *listNearby(NearbyList *list, const void * /*world*/) {
    static std::array<NearbyAction, kKindsNearby.size()> actions;
    std::ranges::transform(kKindsNearby, actions.begin(), actionOf);
    *list = {.actions = actions.data(), .count = actions.size(), .capacity = actions.size()};
    return list;
}

// The function that puts the new list in the old one's place, which calls the one above (build 27700264, 0x1135cc0,
// with the choice kept and the memory left out): push rbx; sub rsp, 0x60; mov rbx, rdx; mov rdx, rcx; lea rcx,
// [rsp + 0x40]; call; mov rcx, [rbx]; the new list from the stack into its place; add rsp, 0x60; pop rbx; ret.
constexpr std::array<unsigned char, 50> kRefresh{
    0x53, 0x48, 0x83, 0xec, 0x60, 0x48, 0x89, 0xd3, 0x48, 0x89, 0xca, 0x48, 0x8d, 0x4c, 0x24, 0x40, 0xe8,
    0x00, 0x00, 0x00, 0x00, 0x48, 0x8b, 0x0b, 0x48, 0x8b, 0x44, 0x24, 0x40, 0xc5, 0xfa, 0x6f, 0x44, 0x24,
    0x48, 0x31, 0xc9, 0x48, 0x89, 0x03, 0xc5, 0xfa, 0x7f, 0x43, 0x08, 0x48, 0x83, 0xc4, 0x60, 0x5b};
constexpr std::size_t kListDistanceAt = 17;
// Whether the chain is in hand (0xd0da10), the tool at the world's start: mov eax, 1; cmp dword [rcx], 3; je, to the
// ret at the end; xor eax, eax; ret; and, never run, what it asks of a winch's line.
constexpr std::array<unsigned char, 26> kChainInHand{0xb8, 0x01, 0x00, 0x00, 0x00, 0x83, 0xb9, 0x00, 0x00,
                                                     0x00, 0x00, 0x03, 0x74, 0x0b, 0x31, 0xc0, 0xc3, 0x80,
                                                     0x78, 0x08, 0x04, 0x80, 0x78, 0x60, 0x00, 0xc3};

struct NearbyCode {
    BeginningCode<decltype(listNearby), kSelectBytes> make;
    std::array<unsigned char, kRefresh.size()> refresh;
    unsigned char refreshEnd;
    std::array<unsigned char, kChainInHand.size()> carries;
};

constexpr NearbyCode nearbyCode() {
    NearbyCode code{.make = {.code = codeOf<kSelectBytes>(kSelectBeginning, inCode(kSelectStack), kAddToStack,
                                                          inCode(kSelectStack), kRegistersBack),
                             .next = &listNearby},
                    .refresh = kRefresh,
                    .refreshEnd = kReturn,
                    .carries = kChainInHand};
    putDistance(code.refresh, kListDistanceAt, offsetof(NearbyCode, refresh), offsetof(NearbyCode, make));
    return code;
}

__declspec(allocate(".view")) constinit const NearbyCode kNearbyCode = nearbyCode();

// How many lists were as they should be with the chain in hand and without, and how many were not.
struct NearbySeen {
    int withChain = 0;
    int withoutChain = 0;
    int wrong = 0;
};

NearbySeen &nearbySeen() {
    static NearbySeen seen;
    return seen;
}

// Before each frame of the map, the chain in hand in every other one.
void listWhatIsNear(const Game &game) {
    constexpr std::int32_t kSticks = 1;
    constexpr std::int32_t kChain = 3;
    constexpr int kEnter = 8;  // the vehicles' kinds go from this one to kLocked
    constexpr int kLocked = 10;
    const std::int32_t tool = game.frame % 2 == 0 ? kChain : kSticks;  // the world, as far as these functions read it
    const auto refresh = functionIn<void(const std::int32_t *world, NearbyList *list)>(kNearbyCode.refresh);
    NearbyList list;
    refresh(&tool, &list);
    const bool without = tool == kChain && game.mode != Mode::smooth;
    std::vector<NearbyAction> expected;
    for (const int kind : kKindsNearby) {
        if (!without || kind < kEnter || kind > kLocked) {
            expected.push_back(actionOf(kind));
        }
    }
    NearbySeen &seen = nearbySeen();
    if (!std::ranges::equal(std::span(list.actions, list.count), expected)) {
        seen.wrong++;
    } else {
        (tool == kChain ? seen.withChain : seen.withoutChain)++;
    }
}

bool nearbyIsRight(const std::string &log, Mode mode) {
    const NearbySeen &seen = nearbySeen();
    const bool hooked = log.find("nearby: no vehicle is offered with the chain") != std::string::npos;
    if (seen.wrong == 0 && seen.withChain > 0 && seen.withoutChain > 0 && hooked == (mode != Mode::smooth)) {
        return true;
    }
    std::printf("fake_game: FAILED: what is near the player was listed wrong %d times, right %d times with the chain "
                "and %d without, or the mod did not hook the list as set\n",
                seen.wrong, seen.withChain, seen.withoutChain);
    return false;
}

// The mirrors' pictures, before the scene, as the game's renderer has them drawn: by its two functions, which the mod
// has hooked. In the cap runs, which have no image of them all, each by itself.
void drawMirrors(const Game &game, SDL_GPUCommandBuffer *commands, const GameCamera &eye, const MirrorViews &views) {
    if (game.glass == nullptr) {
        for (std::size_t mirror = 0; mirror < views.size(); mirror++) {
            drawMirror(game, commands, views.at(mirror), mirror, false);
        }
        return;
    }
    mirrorTurns().push_back({.frame = game.frame});
    std::array<ListedGlass, std::tuple_size_v<CabMirrors>> listed{};
    for (std::size_t i = 0; i < listed.size(); i++) {
        const std::size_t mirror = mirrorAt(game, i);
        const dtvr::Vector3 centre = fromCamera(cabMirrors(game).at(mirror), eye);
        ListedGlass &entry = listed.at(i);
        entry.mirror = static_cast<std::uint32_t>(mirror);
        entry.glass = {static_cast<float>(centre.x), static_cast<float>(centre.y), static_cast<float>(centre.z)};
        constexpr std::size_t kNormalZAt = 6;
        entry.glass.at(kNormalZAt) = 1.0f;  // its normal, straight back
        std::ranges::copy(views.at(mirror), entry.camera.begin() + kMadeViewProjectionAt);
    }
    RendererBlock renderer;
    renderer.listed = listed.data();
    renderer.count = listed.size();
    renderer.pictures = game.mirrorPictures;
    const auto select = functionIn<decltype(selectParts)>(kMirrorDrawCode.select.code);
    for (ListedGlass &entry : listed) {
        entry.parts =
            select(&renderer, &entry.camera.at(kMadeViewProjectionAt), nullptr, 1, 0.0f, &game, &eye, 0.0f, nullptr, 0);
    }
    const auto draw = functionIn<decltype(drawListed)>(kMirrorDrawCode.draw.code);
    draw(&renderer, commands, &game, nullptr, nullptr, 0, 0, 0);
}

// The block the glasses are drawn with, in the scene: their pictures' view-projections, centres, normals and axes.
void uploadGlasses(const Game &game, SDL_GPUCommandBuffer *commands, const GameCamera &eye, const MirrorViews &views) {
    constexpr std::size_t kCentresAt = dtvr::stereo::kMostMirrors * std::tuple_size_v<dtvr::Matrix4>;
    constexpr std::size_t kNormalsAt = kCentresAt + dtvr::stereo::kMostMirrors * 4;
    constexpr std::size_t kAcrossAt = kNormalsAt + dtvr::stereo::kMostMirrors * 4;
    constexpr std::size_t kUpwardsAt = kAcrossAt + dtvr::stereo::kMostMirrors * 4;
    constexpr Uint32 kFreeSlot = 2;  // not the wall's
    constexpr std::size_t kBlockFloats = kUpwardsAt + dtvr::stereo::kMostMirrors * 4;
    std::array<float, kBlockFloats> block{};
    for (std::size_t i = 0; i < cabMirrors(game).size(); i++) {
        const dtvr::Vector3 centre = fromCamera(cabMirrors(game).at(mirrorAt(game, i)), eye);
        const dtvr::Matrix4 &view = views.at(mirrorAt(game, i));
        std::ranges::copy(view, block.begin() + static_cast<std::ptrdiff_t>(i * view.size()));
        block.at(kCentresAt + i * 4) = static_cast<float>(centre.x);
        block.at(kCentresAt + i * 4 + 1) = static_cast<float>(centre.y);
        block.at(kCentresAt + i * 4 + 2) = static_cast<float>(centre.z);
        block.at(kCentresAt + i * 4 + 3) = 1.0f;  // drawn
        block.at(kNormalsAt + i * 4 + 2) = 1.0f;
        block.at(kAcrossAt + i * 4) = static_cast<float>(kMirrorHalf);
        block.at(kUpwardsAt + i * 4 + 1) = static_cast<float>(kMirrorHalf);
    }
    SDL_PushGPUVertexUniformData(commands, kFreeSlot, block.data(), sizeof block);
}

// Radians to the right: the game's camera in the streamer runs, whose driver has turned the head a little aside. The
// headset's view is straight ahead of the seat all the same, and so must the Streamer View's be.
constexpr float kStreamerYaw = 0.25f;

// A pole of the pair runs, upright and facing the camera: its middle from where the camera stands at first, metres.
struct Pole {
    double right = 0.0;
    double ahead = 0.0;
    double halfHeight = 0.0;
};

constexpr double kPoleHalfWidth = 0.05;  // metres
// The one of every pair run, 1 m ahead; and those of the canted runs: 55 to 59 degrees to the left of the left eye,
// which sees 61.6 with its turn, and 51 to 55 to the right of the right eye, which sees 55.8. The other eye sees
// neither.
constexpr std::array<Pole, 3> kPoles{{{.right = 0.0, .ahead = 1.0, .halfHeight = 0.4},
                                      {.right = -0.8, .ahead = 0.5, .halfHeight = 0.3},
                                      {.right = 0.7, .ahead = 0.5, .halfHeight = 0.3}}};

std::size_t polesDrawn(Mode mode) {
    return isCanted(mode) ? kPoles.size() : 1;
}

// The vertex buffer has the poles, then those behind the player in the mirror runs: the first corner of these.
Uint32 firstBehind() {
    return static_cast<Uint32>(kPoles.size()) * kPoleCorners;
}

constexpr std::size_t kPolesKept = kPoles.size() + kBehind.size();

// Whether the game's renderer draws a pole for this camera: it leaves out what is beyond one side of its symmetric
// view, as Dirt Town's does. aspect: the picture's width over its height.
bool isInView(const Pole &pole, const GameCamera &camera, double aspect) {
    const double upright = std::tan(static_cast<double>(camera.fovDegrees) * std::numbers::pi / 360.0);
    const double across = upright * aspect;
    const dtvr::Rotation cameraFromWorld = dtvr::inverse(dtvr::stereo::turnOf(camera));
    std::array<int, 4> beyond{};
    for (const double side : {-kPoleHalfWidth, kPoleHalfWidth}) {
        for (const double height : {-pole.halfHeight, pole.halfHeight}) {
            const dtvr::Vector3 corner{kCamera.position[0] + pole.right + side, kCamera.position[1] + height,
                                       kCamera.position[2] - pole.ahead};
            const dtvr::Vector3 seen = dtvr::rotate(cameraFromWorld, corner - dtvr::stereo::placeOf(camera));
            beyond[0] += seen.x < across * seen.z ? 1 : 0;
            beyond[1] += seen.x > -across * seen.z ? 1 : 0;
            beyond[2] += seen.y < upright * seen.z ? 1 : 0;
            beyond[3] += seen.y > -upright * seen.z ? 1 : 0;
        }
    }
    return std::ranges::none_of(beyond, [](int corners) { return corners == 4; });
}

// The poles, or with `away`, 30 m to the side. Their corners from the camera into their vertex buffer, through an
// upload that SDL cycles, as a game uploads what it draws anew in each frame.
void uploadPole(const Game &game, SDL_GPUCommandBuffer *commands, const GameCamera &eye, bool away) {
    constexpr double kAway = 30.0;  // metres
    constexpr std::array<std::size_t, kPoleCorners> kCorners{0, 1, 2, 2, 1, 3};
    std::array<float, kPolesKept * kPoleCorners * 4> corners{};
    for (std::size_t i = 0; i < kPoles.size() * kPoleCorners; i++) {
        const Pole &pole = kPoles.at(i / kPoleCorners);
        const std::size_t corner = kCorners.at(i % kPoleCorners);
        const std::array<double, 3> place{
            kCamera.position[0] + pole.right + ((corner & 1U) != 0 ? kPoleHalfWidth : -kPoleHalfWidth) +
                (away ? kAway : 0.0),
            kCamera.position[1] + (corner >= 2 ? pole.halfHeight : -pole.halfHeight), kCamera.position[2] - pole.ahead};
        for (std::size_t axis = 0; axis < 3; axis++) {
            corners.at(i * 4 + axis) = static_cast<float>(place.at(axis) - eye.position.at(axis));
        }
        corners.at(i * 4 + 3) = 1.0f;
    }
    for (std::size_t i = 0; i < kBehind.size() * kPoleCorners; i++) {
        const std::size_t corner = kCorners.at(i % kPoleCorners);
        const dtvr::Vector3 side{((corner & 1U) != 0 ? kBehindHalf : -kBehindHalf) + (away ? kAway : 0.0),
                                 corner >= 2 ? kBehindHeight : -kBehindHeight, 0.0};
        const dtvr::Vector3 place = fromCamera(kBehind.at(i / kPoleCorners) + side, eye);
        const std::size_t first = (firstBehind() + i) * 4;
        corners.at(first) = static_cast<float>(place.x);
        corners.at(first + 1) = static_cast<float>(place.y);
        corners.at(first + 2) = static_cast<float>(place.z);
        corners.at(first + 3) = 1.0f;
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

// In the pair runs, before the scene: a pass of depth alone, of the size of the game's shadow maps, drawn into in a
// part of it: shared by both eyes, never played again.
void drawShared(const Game &game, SDL_GPUCommandBuffer *commands) {
    SDL_GPUDepthStencilTargetInfo depth{};
    depth.texture = game.shared;
    depth.clear_depth = 0.0f;
    depth.load_op = SDL_GPU_LOADOP_CLEAR;
    depth.store_op = SDL_GPU_STOREOP_STORE;
    depth.stencil_load_op = SDL_GPU_LOADOP_DONT_CARE;
    depth.stencil_store_op = SDL_GPU_STOREOP_DONT_CARE;
    SDL_GPURenderPass *const pass = SDL_BeginGPURenderPass(commands, nullptr, 0, &depth);
    // The lower right map, and only its left half: as fake_scene.hlsl's shadowPixelMain has it.
    constexpr SDL_GPUViewport kMap{
        .x = 2048.0f, .y = 1024.0f, .w = 1024.0f, .h = 1024.0f, .min_depth = 0.0f, .max_depth = 1.0f};
    constexpr SDL_Rect kHalf{.x = 2048, .y = 1024, .w = 512, .h = 1024};
    SDL_BindGPUGraphicsPipeline(pass, game.shadow);
    SDL_SetGPUViewport(pass, &kMap);
    SDL_SetGPUScissor(pass, &kHalf);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    SDL_EndGPURenderPass(pass);
}

// In the pair runs, after the scene: its picture read into the final one, whole, and black in a corner where the shared
// depth is not found as it was drawn.
void drawPost(const Game &game, SDL_GPUCommandBuffer *commands, const GameCamera &camera, double aspect) {
    SDL_GPUColorTargetInfo target{};
    target.texture = game.picture;
    target.load_op = SDL_GPU_LOADOP_DONT_CARE;
    target.store_op = SDL_GPU_STOREOP_STORE;
    SDL_GPURenderPass *const pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
    SDL_BindGPUGraphicsPipeline(pass, game.post);
    const SDL_GPUTextureSamplerBinding read{.texture = game.scenePicture, .sampler = game.point};
    SDL_BindGPUFragmentSamplers(pass, 0, &read, 1);
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    constexpr SDL_GPUViewport kCorner{
        .x = 0.0f, .y = 0.0f, .w = 16.0f, .h = 16.0f, .min_depth = 0.0f, .max_depth = 1.0f};
    const ViewBlock block = viewBlock(camera, aspect);
    SDL_PushGPUFragmentUniformData(commands, 0, block.data(), sizeof block);
    const SDL_GPUTextureSamplerBinding shadows{.texture = game.shared, .sampler = game.point};
    SDL_BindGPUGraphicsPipeline(pass, game.shadowCheck);
    SDL_SetGPUViewport(pass, &kCorner);
    SDL_BindGPUFragmentSamplers(pass, 0, &shadows, 1);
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

// By hand, for measuring (DTVR_FAKE_GRAINS=1, in a run with clods): as the game's loose dirt, a compute pass in
// commands of its own, sent first in the frame, which the game's thread waits for at once. How long that took: what the
// frame before left on the game's queue holds it.
bool stepGrains(Game &game) {
    static const bool wanted = GetEnvironmentVariableA("DTVR_FAKE_GRAINS", nullptr, 0) != 0;
    if (!wanted || game.clodCull == nullptr || game.frame < kMenuFrames) {
        return true;
    }
    if (game.grainList == nullptr) {
        const SDL_GPUBufferCreateInfo list{.usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE,
                                           .size = kClods * static_cast<Uint32>(sizeof(std::array<float, 4>)),
                                           .props = 0};
        const SDL_GPUBufferCreateInfo draw{
            .usage = SDL_GPU_BUFFERUSAGE_COMPUTE_STORAGE_WRITE, .size = sizeof(SDL_GPUIndirectDrawCommand), .props = 0};
        game.grainList = SDL_CreateGPUBuffer(game.device, &list);
        game.grainDraw = SDL_CreateGPUBuffer(game.device, &draw);
    }
    SDL_GPUCommandBuffer *const commands = SDL_AcquireGPUCommandBuffer(game.device);
    if (commands == nullptr || game.grainList == nullptr || game.grainDraw == nullptr) {
        return false;
    }
    std::array<SDL_GPUStorageBufferReadWriteBinding, 2> written{};
    written[0].buffer = game.grainList;
    written[1].buffer = game.grainDraw;
    const std::array<float, 32> block{};
    SDL_GPUComputePass *const pass =
        SDL_BeginGPUComputePass(commands, nullptr, 0, written.data(), static_cast<Uint32>(written.size()));
    SDL_BindGPUComputePipeline(pass, game.clodCull);
    SDL_PushGPUComputeUniformData(commands, 0, block.data(), sizeof block);
    SDL_PushGPUComputeUniformData(commands, 1, block.data(), sizeof block);
    SDL_DispatchGPUCompute(pass, 1, 1, 1);
    SDL_EndGPUComputePass(pass);
    const Uint64 before = SDL_GetTicksNS();
    SDL_GPUFence *fence = SDL_SubmitGPUCommandBufferAndAcquireFence(commands);
    if (fence == nullptr) {
        return false;
    }
    const bool waited = SDL_WaitForGPUFences(game.device, true, &fence, 1);
    game.grainWaits.push_back(SDL_GetTicksNS() - before);
    SDL_ReleaseGPUFence(game.device, fence);
    return waited;
}

// What the waits for the grains were, once the headset is on: the last half of them.
void sayGrainWaits(Game &game) {
    std::vector<Uint64> &waits = game.grainWaits;
    if (waits.empty()) {
        return;
    }
    waits.erase(waits.begin(), waits.begin() + static_cast<std::ptrdiff_t>(waits.size() / 2));
    std::ranges::sort(waits);
    const auto waitedIn = [&](double share) {
        const auto place = static_cast<std::size_t>(share * static_cast<double>(waits.size() - 1));
        return static_cast<double>(waits.at(place)) / SDL_NS_PER_MS;
    };
    constexpr double kMost = 0.95;
    std::printf("fake_game: the game waited for its grains %.3f ms by the median, %.3f ms at most in 95 %% of %zu "
                "frames, %.3f ms at most\n",
                waitedIn(0.5), waitedIn(kMost), waits.size(), waitedIn(1.0));
}

// The whole picture as the area to draw into, in its own pixels: what a pass has anyway, but named, as a game may. What
// is played again or drawn at another size must have it too.
void nameArea(const Game &game, SDL_GPURenderPass *pass) {
    const SDL_GPUViewport viewport{.x = 0.0f,
                                   .y = 0.0f,
                                   .w = static_cast<float>(game.width),
                                   .h = static_cast<float>(game.height),
                                   .min_depth = 0.0f,
                                   .max_depth = 1.0f};
    SDL_SetGPUViewport(pass, &viewport);
    const SDL_Rect scissor{.x = 0, .y = 0, .w = static_cast<int>(game.width), .h = static_cast<int>(game.height)};
    SDL_SetGPUScissor(pass, &scissor);
}

// The wall and, in the runs of a pair, the clods and the poles, in the pass of the scene.
void drawWall(const Game &game, SDL_GPUCommandBuffer *commands, SDL_GPURenderPass *pass, const GameCamera &camera,
              double aspect) {
    if (game.wall == nullptr) {
        return;
    }
    constexpr Uint32 kWallCorners = 6;  // of its two triangles
    uploadView(commands, camera, aspect);
    uploadWall(commands, camera, wallAside(game));
    SDL_BindGPUGraphicsPipeline(pass, game.wall);
    SDL_DrawGPUPrimitives(pass, kWallCorners, 1, 0, 0);
    if (!isPairRun(game.mode)) {
        return;
    }
    if (game.clods != nullptr) {
        SDL_BindGPUGraphicsPipeline(pass, game.clods);
        SDL_BindGPUVertexStorageBuffers(pass, 0, &game.clodList, 1);
        SDL_DrawGPUPrimitivesIndirect(pass, game.clodDraw, 0, 1);
    }
    SDL_BindGPUGraphicsPipeline(pass, game.polePipeline);
    const SDL_GPUBufferBinding places{.buffer = game.pole, .offset = 0};
    SDL_BindGPUVertexBuffers(pass, 0, &places, 1);
    for (std::size_t i = 0; i < polesDrawn(game.mode); i++) {
        if (isInView(kPoles.at(i), camera, aspect)) {
            SDL_DrawGPUPrimitives(pass, kPoleCorners, 1, static_cast<Uint32>(i * kPoleCorners), 0);
        }
    }
}

// The cameras the renderer drew the last frame of the map with: in the headset the eyes' last, after the Streamer
// View's and the run in which the mod asks for the player's figure.
std::vector<GameCamera> &lastCameras() {
    static std::vector<GameCamera> cameras;
    return cameras;
}

// Where the game's sound was heard from, over the frames of the map.
struct SoundHeard {
    int asGames = 0;          // from the game's own camera
    int asHead = 0;           // from between the eyes of the frame before
    int held = 0;             // from there still, in a frame after the headset's last
    int wrong = 0;            // from elsewhere, or a clip's from another camera than its own
    HeardFrom head;           // the last one from the head
    Uint64 headAt = 0;        // SDL's clock then, nanoseconds
    bool endsAsHead = false;  // in the last frame
};

SoundHeard &soundHeard() {
    static SoundHeard heard;
    return heard;
}

// Whether the camera is midway between those of the last frame, and looks and leans as they do between them. One Run
// and Same Camera draw both eyes from a camera a little behind them.
bool isBetweenEyes(const Game &game, const HeardFrom &heard) {
    const std::size_t runs = isOneRun(game.mode) ? 1 : 2;
    if (lastCameras().size() < runs) {
        return false;
    }
    const std::span eyes = std::span(lastCameras()).last(runs);
    dtvr::Vector3 middle;
    std::array<float, 3> angles{};
    const double share = 1.0 / static_cast<double>(runs);
    for (const GameCamera &eye : eyes) {
        middle = middle + dtvr::stereo::placeOf(eye) * share;
        angles[0] += eye.yaw * static_cast<float>(share);
        angles[1] += eye.pitch * static_cast<float>(share);
        angles[2] += eye.roll * static_cast<float>(share);
    }
    constexpr double kFarthestBehindM = 0.1;
    constexpr double kApartM = 1e-4;
    constexpr float kApart = 1e-3F;  // radians
    const bool oneCamera = isOneRun(game.mode) || game.mode == Mode::sameCam;
    const dtvr::Vector3 apart = dtvr::Vector3{heard.place[0], heard.place[1], heard.place[2]} - middle;
    return std::sqrt(dot(apart, apart)) < (oneCamera ? kFarthestBehindM : kApartM) &&
           std::ranges::equal(
               heard.angles, angles, [](float one, float other) { return std::fabs(one - other) < kApart; });
}

// Before the renderer, as the play screen does it: the sound of this frame, from the game's camera, which the mod may
// put the player's head in the place of; and a clip's, called from elsewhere, which it must leave alone.
void playSound(const Game &game, const GameCamera &camera) {
    constexpr float kFrameSeconds = 1.0F / 60.0F;
    SoundHeard &heard = soundHeard();
    functionIn<decltype(updateSound)>(kSoundCode.play)(nullptr, nullptr, &camera, kFrameSeconds);
    const SoundCall play = soundCall();
    heard.endsAsHead = play.camera != &camera;
    if (!heard.endsAsHead) {
        heard.asGames++;
    } else if (isBetweenEyes(game, play.from)) {
        heard.asHead++;
        heard.head = play.from;
        heard.headAt = SDL_GetTicksNS();
    } else {
        constexpr Uint64 kLongest = SDL_NS_PER_SECOND;  // the mod holds it for half of that
        const bool same = play.from == heard.head;
        (same && SDL_GetTicksNS() - heard.headAt < kLongest ? heard.held : heard.wrong)++;
    }
    functionIn<decltype(updateSound)>(kSoundCode.update.code)(nullptr, nullptr, &camera, kFrameSeconds);
    heard.wrong += soundCall().camera != &camera ? 1 : 0;
    lastCameras().clear();
}

// Whether the sound is heard from the head in the headset, to the end; and flat, and in the smooth run, whose setting
// is off, from the game's own camera only.
bool soundIsRight(Mode mode) {
    const SoundHeard &heard = soundHeard();
    std::printf("fake_game: the sound heard from the game's camera in %d frames, from the head in %d and held in %d, "
                "wrong in %d\n",
                heard.asGames, heard.asHead, heard.held, heard.wrong);
    const bool games = isFlat(mode) || mode == Mode::smooth;
    const bool right =
        heard.wrong == 0 && heard.asGames > 0 && heard.endsAsHead != games && (heard.asHead + heard.held == 0) == games;
    if (!right) {
        std::puts("fake_game: FAILED: the sound was not heard from where it should be");
    }
    return right;
}

// How many times the renderer ran, for the scene.
int &rendererRuns() {
    static int runs = 0;
    return runs;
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
    } else {
        lastCameras().push_back(*camera);
    }
    rendererRuns()++;
    if (game->clodCull != nullptr) {
        cullClods(*game, commands, *camera, aspect);
    }
    if (pairRun) {
        drawShared(*game, commands);
        uploadPole(*game, commands, *camera, false);
    }
    const bool mirrors = game->mirrorPicture != nullptr && camera->nearM == kCabNear;
    const MirrorViews views = mirrors ? mirrorViews(*game, *camera) : MirrorViews{};
    if (mirrors) {
        drawMirrors(*game, commands, *camera, views);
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
    if (pairRun) {
        nameArea(*game, pass);
    }
    SDL_BindGPUGraphicsPipeline(pass, game->scene);
    if (mirrors) {
        uploadGlasses(*game, commands, *camera, views);
    }
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
    drawWall(*game, commands, pass, *camera, aspect);
    if (mirrors && game->glass != nullptr) {
        uploadView(commands, *camera, aspect);
        SDL_BindGPUGraphicsPipeline(pass, game->glass);
        const SDL_GPUTextureSamplerBinding read{.texture = game->mirrorPictures, .sampler = game->point};
        SDL_BindGPUFragmentSamplers(pass, 0, &read, 1);
        SDL_DrawGPUPrimitives(pass, kPoleCorners, static_cast<Uint32>(cabMirrors(*game).size()), 0, 0);
    }
    SDL_EndGPURenderPass(pass);
    if (pairRun) {
        uploadPole(*game, commands, *camera, true);
        drawPost(*game, commands, *camera, aspect);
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

// The mirror runs' own: the pipeline of the glasses, over everything in the scene's pass.
SDL_GPUGraphicsPipeline *glassPipeline(SDL_GPUDevice *device) {
    SDL_GPUShaderCreateInfo code{};
    code.format = SDL_GPU_SHADERFORMAT_DXIL;
    code.code = kFakeGlassVertexShader.data();
    code.code_size = kFakeGlassVertexShader.size();
    code.entrypoint = "glassVertexMain";
    code.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    code.num_uniform_buffers = 3;
    SDL_GPUShader *vertexShader = SDL_CreateGPUShader(device, &code);
    code.code = kFakeGlassPixelShader.data();
    code.code_size = kFakeGlassPixelShader.size();
    code.entrypoint = "glassPixelMain";
    code.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    code.num_uniform_buffers = 0;
    code.num_samplers = 1;
    SDL_GPUShader *pixelShader = SDL_CreateGPUShader(device, &code);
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
    SDL_GPUGraphicsPipeline *pipeline =
        vertexShader != nullptr && pixelShader != nullptr ? SDL_CreateGPUGraphicsPipeline(device, &info) : nullptr;
    SDL_ReleaseGPUShader(device, vertexShader);
    SDL_ReleaseGPUShader(device, pixelShader);
    return pipeline;
}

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

// The pair runs' shadows: one triangle into the depth alone; or, with `check`, the look at it in the final picture.
SDL_GPUGraphicsPipeline *shadowPipeline(SDL_GPUDevice *device, bool check) {
    SDL_GPUShaderCreateInfo code{};
    code.format = SDL_GPU_SHADERFORMAT_DXIL;
    code.code = kFakeSceneVertexShader.data();
    code.code_size = kFakeSceneVertexShader.size();
    code.entrypoint = "vertexMain";
    code.stage = SDL_GPU_SHADERSTAGE_VERTEX;
    SDL_GPUShader *const vertexShader = SDL_CreateGPUShader(device, &code);
    code.code = check ? kFakeShadowPixelShader.data() : kFakePolePixelShader.data();
    code.code_size = check ? kFakeShadowPixelShader.size() : kFakePolePixelShader.size();
    code.entrypoint = check ? "shadowPixelMain" : "polePixelMain";
    code.stage = SDL_GPU_SHADERSTAGE_FRAGMENT;
    code.num_samplers = check ? 1 : 0;
    code.num_uniform_buffers = check ? 1 : 0;
    SDL_GPUShader *const pixelShader = SDL_CreateGPUShader(device, &code);
    SDL_GPUColorTargetDescription colour{};
    colour.format = kPictureFormat;
    SDL_GPUGraphicsPipelineCreateInfo info{};
    info.vertex_shader = vertexShader;
    info.fragment_shader = pixelShader;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    if (check) {
        info.target_info.color_target_descriptions = &colour;
        info.target_info.num_color_targets = 1;
    } else {
        info.depth_stencil_state.compare_op = SDL_GPU_COMPAREOP_ALWAYS;
        info.depth_stencil_state.enable_depth_test = true;
        info.depth_stencil_state.enable_depth_write = true;
        info.target_info.depth_stencil_format = kDepthFormat;
        info.target_info.has_depth_stencil_target = true;
    }
    SDL_GPUGraphicsPipeline *const pipeline =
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
    SDL_GPUTextureCreateInfo shared{};
    shared.format = kDepthFormat;
    shared.usage = SDL_GPU_TEXTUREUSAGE_DEPTH_STENCIL_TARGET | SDL_GPU_TEXTUREUSAGE_SAMPLER;
    shared.width = kShadowsWide;
    shared.height = kShadowsHigh;
    shared.layer_count_or_depth = 1;
    shared.num_levels = 1;
    game.shared = SDL_CreateGPUTexture(game.device, &shared);
    constexpr auto kPoleBytes = static_cast<Uint32>(kPolesKept * kPoleCorners * 4 * sizeof(float));
    const SDL_GPUBufferCreateInfo pole{.usage = SDL_GPU_BUFFERUSAGE_VERTEX, .size = kPoleBytes, .props = 0};
    game.pole = SDL_CreateGPUBuffer(game.device, &pole);
    const SDL_GPUTransferBufferCreateInfo upload{
        .usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD, .size = kPoleBytes, .props = 0};
    game.poleUpload = SDL_CreateGPUTransferBuffer(game.device, &upload);
    game.polePipeline = pairPipeline(game.device, true);
    game.post = pairPipeline(game.device, false);
    game.shadow = shadowPipeline(game.device, false);
    game.shadowCheck = shadowPipeline(game.device, true);
    SDL_GPUSamplerCreateInfo point{};
    point.min_filter = SDL_GPU_FILTER_NEAREST;
    point.mag_filter = SDL_GPU_FILTER_NEAREST;
    game.point = SDL_CreateGPUSampler(game.device, &point);
    game.scenePicture = newPicture(game);
    return game.shared != nullptr && game.pole != nullptr && game.poleUpload != nullptr &&
           game.polePipeline != nullptr && game.post != nullptr && game.point != nullptr &&
           game.scenePicture != nullptr && game.shadow != nullptr && game.shadowCheck != nullptr;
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

// What only the cap and the mirror runs draw their mirrors with. Whether it was made.
bool openMirrors(Game &game) {
    Game sized;
    sized.device = game.device;
    sized.width = kMirrorSide;
    sized.height = kMirrorSide;
    game.mirrorPicture = newPicture(sized);
    game.mirrorDepth = newDepth(sized);
    if (game.mirrorPicture == nullptr || game.mirrorDepth == nullptr || !looksInMirrors(game.mode)) {
        return game.mirrorPicture != nullptr && game.mirrorDepth != nullptr;
    }
    game.mirrorFinished = newPicture(sized);
    sized.width = kMirrorSide * static_cast<Uint32>(dtvr::stereo::kMostMirrors);
    game.mirrorPictures = newPicture(sized);
    game.glass = glassPipeline(game.device);
    return game.mirrorFinished != nullptr && game.mirrorPictures != nullptr && game.glass != nullptr;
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

// Whether the player is on a map from the first frame, as one who clicks Play at once is by the time the mod looks for
// the game's functions: the eyes must have the headset's size all the same.
bool skipsMenu(Mode mode) {
    return mode == Mode::vrWait;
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

// As the game does: with Dear ImGui, onto the image of the window. A half transparent blue sheet; missing: and over it
// a square with no texture, which must not be seen.
void drawInterface(SDL_GPUCommandBuffer *commands, SDL_GPUTexture *window, bool missing) {
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui::NewFrame();
    ImGui::GetBackgroundDrawList()->AddRectFilled({0.0f, 0.0f}, ImGui::GetIO().DisplaySize, kSheet);
    if (missing) {
        ImGui::GetBackgroundDrawList()->AddImage(ImTextureID_Invalid, {0.0f, 0.0f}, ImGui::GetIO().DisplaySize);
    }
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

// On a map the renderer is called from another place, and what is called just before it does not set the size. The
// player is in a cab and has turned the driver's head aside.
__declspec(noinline) void drawMap(Game &game, SDL_GPUCommandBuffer *commands, float time) {
    GameCamera camera = kCamera;
    camera.nearM = kCabNear;
    camera.yaw = isStreamer(game.mode) ? kStreamerYaw : 1.0f;  // less, for the wall to be in its picture
    constexpr double kMetresPerFrame = 0.05;
    constexpr int kParkedUntil = 260;  // frames, well after the fake headset is put on
    int framesAway = std::max(game.frame - kParkedUntil, 0);
    if (isCanted(game.mode)) {
        // And back, to stand where the pictures are checked from. It moves while the driver changes place in the list
        // (kReordered): one who stands still is as right at the old place, and would be read there on.
        constexpr int kBackAt = 360;
        framesAway = std::min(framesAway, std::max(kBackAt - game.frame, 0));
    }
    camera.position[2] += kMetresPerFrame * framesAway;
    if (overFrames(game.mode)) {
        // And up and down, 3 m in 20 frames each way: the wall then moves across the picture, by half a pixel to more
        // than one in a frame, also in the last frame.
        constexpr double kRisePerFrame = 0.15;  // metres
        constexpr int kEachWay = 20;            // frames
        const int since = std::max(game.frame - kParkedUntil, 0) % (2 * kEachWay);
        camera.position[1] += kRisePerFrame * (since < kEachWay ? since : 2 * kEachWay - since);
    }
    if (game.frame == kParkedUntil && isPairRun(game.mode)) {
        // The mod takes the driver's eyes from the game's camera for the first 0.1 s in a cab (seat_view.cpp): on a
        // quick PC the frames until here took about that, and in one run of some twenty the eyes were taken from the
        // first camera that had moved, 5 cm off (2026-12-27).
        constexpr Uint32 kSettledMs = 150;
        SDL_Delay(kSettledMs);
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
    pressChangeView(game);
    askLookBehind(game);
    listWhatIsNear(game);
    playSound(game, camera);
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
    // F10 opens a window's menu: Windows sends it as a system key, without Alt too.
    const bool system = virtualKey == VK_F10;
    const UINT message = down ? (system ? WM_SYSKEYDOWN : WM_KEYDOWN) : (system ? WM_SYSKEYUP : WM_KEYUP);
    PostMessageW(hwnd, message, virtualKey, static_cast<LPARAM>(place));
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
// there, or on this run's window of 64 pixels, where the rows are one pixel apart and Right may land on the next one,
// Horizon Lock on; in the vrmenu run the keypad's 2 and 5 turn First Person off in VR's column. W is pressed and let go
// while the menu is open, which the game must not see go down but must see go up; F3 closes the menu, which writes the
// settings file.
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

// A function of the fake headset, which the mod's OpenXR loader has loaded into this process.
template <class Function>
Function headsetFunction(const char *name) {
    HMODULE const headset = GetModuleHandleW(L"dtvr_fake_headset.dll");
    return headset != nullptr ? reinterpret_cast<Function>(GetProcAddress(headset, name)) : nullptr;
}

FakeCalls headsetCalls() {
    FakeCalls calls;
    if (const auto read = headsetFunction<decltype(&fakeHeadsetCalls)>("fakeHeadsetCalls"); read != nullptr) {
        read(&calls);
    }
    return calls;
}

int headsetPictures() {
    const auto read = headsetFunction<decltype(&fakeHeadsetPictures)>("fakeHeadsetPictures");
    return read != nullptr ? read() : -1;
}

void plugHeadset(bool there) {
    if (const auto plug = headsetFunction<decltype(&fakeHeadsetPlug)>("fakeHeadsetPlug"); plug != nullptr) {
        plug(there);
    }
}

void endSession(FakeEnd how) {
    if (const auto end = headsetFunction<decltype(&fakeHeadsetEnd)>("fakeHeadsetEnd"); end != nullptr) {
        end(how);
    }
}

// How often the mod asks for a headset in the late, lost and switch runs, milliseconds (DTVR_LOOK_EVERY_MS).
constexpr const char *kLookEveryMs = "50";
constexpr DWORD kSeveralLooksMs = 300;

// Until the mod's own thread was told, `found` times in all, that the headset is there, and has said so to the mod.
void waitUntilFound(int found) {
    constexpr int kMostWaits = 1000;
    constexpr DWORD kEachMs = 5;
    for (int i = 0; i < kMostWaits && headsetCalls().found < found; i++) {
        Sleep(kEachMs);
    }
    constexpr DWORD kThenMs = 50;
    Sleep(kThenMs);
}

// A step of the late, lost or switch run: the instances and sessions created so far, and whether a session is open.
void expectCalls(Game &game, int instances, int sessions, bool open) {
    const FakeCalls calls = headsetCalls();
    if (calls.instances != instances || calls.sessions != sessions || calls.open != open) {
        std::printf(
            "fake_game: FAILED: in frame %d the mod had created %d instances and %d sessions, %s; not %d and %d, "
            "%s\n",
            game.frame, calls.instances, calls.sessions, calls.open ? "one open" : "none open", instances, sessions,
            open ? "one open" : "none open");
        game.connectionWasRight = false;
    }
}

// In the late run, at the start of each frame: the headset is there from the 200th on.
void playLate(Game &game) {
    constexpr int kThere = 200;
    if (game.frame == kThere) {
        expectCalls(game, 1, 0, false);
        plugHeadset(true);
        waitUntilFound(1);
    } else if (game.frame == kThere + 1) {
        expectCalls(game, 1, 1, true);
    }
}

// The key that switches between VR and the desktop, down in this frame and up two later.
void pressSwitchKey(const Game &game, int frame) {
    constexpr unsigned kF10Place = 0x44;  // set 1
    if (game.frame == frame || game.frame == frame + 2) {
        sendKey(game.window, VK_F10, kF10Place, false, game.frame == frame);
    }
}

// In the lost run, at the start of each frame: the headset drops out and comes back; a call fails; the runtime closes,
// and nothing is created until the player's key.
void playLost(Game &game) {
    constexpr int kDrops = 150;
    constexpr int kBack = 160;
    constexpr int kFails = 175;
    constexpr int kAgain = 178;
    constexpr int kCloses = 200;
    constexpr int kNothing = 215;
    constexpr int kKey = 216;
    constexpr int kEnds = 220;
    if (game.frame == kDrops) {
        expectCalls(game, 1, 1, true);
        game.connectionWasRight = game.connectionWasRight && headsetPictures() > 0;
        plugHeadset(false);
        endSession(FakeEnd::lost);
    } else if (game.frame == kDrops + 2) {
        expectCalls(game, 1, 1, false);
        game.picturesBefore = headsetPictures();
    } else if (game.frame == kBack) {
        game.connectionWasRight = game.connectionWasRight && headsetPictures() == game.picturesBefore;
        plugHeadset(true);
        waitUntilFound(2);
    } else if (game.frame == kFails) {
        expectCalls(game, 1, 2, true);
        endSession(FakeEnd::failingCall);
    } else if (game.frame == kAgain) {
        expectCalls(game, 1, 2, false);
        waitUntilFound(3);
    } else if (game.frame == kCloses) {
        expectCalls(game, 1, 3, true);
        endSession(FakeEnd::runtimeCloses);
    } else if (game.frame == kNothing) {
        Sleep(kSeveralLooksMs);
        expectCalls(game, 1, 3, false);
    } else if (game.frame == kEnds) {
        waitUntilFound(4);
    } else if (game.frame == kEnds + 1) {
        expectCalls(game, 2, 4, true);
    }
    pressSwitchKey(game, kKey);
    for (SDL_Event event; SDL_PollEvent(&event);) {
    }
}

// In the switch run, at the start of each frame: to VR, to the desktop, to VR, to the desktop with a runtime that never
// answers, and to VR.
void playSwitch(Game &game) {
    constexpr std::array<int, 5> kPresses{100, 150, 180, 210, 230};
    constexpr int kSoon = 4;  // frames: the mod has seen the key
    constexpr int kThen = 8;  // and done what it asks for
    constexpr DWORD kPastLimitMs = 2100;
    const auto answersExit = [](bool answers) {
        const auto set = headsetFunction<decltype(&fakeHeadsetAnswersExit)>("fakeHeadsetAnswersExit");
        if (set != nullptr) {
            set(answers);
        }
    };
    if (game.frame == kPresses[0]) {
        // The mod's OpenXR loader has not even loaded a runtime.
        game.connectionWasRight = game.connectionWasRight && GetModuleHandleW(L"dtvr_fake_headset.dll") == nullptr;
    } else if (game.frame == kPresses[0] + kSoon) {
        waitUntilFound(1);
    } else if (game.frame == kPresses[0] + kThen) {
        expectCalls(game, 1, 1, true);
    } else if (game.frame == kPresses[1]) {
        game.connectionWasRight = game.connectionWasRight && headsetPictures() > 0;
    } else if (game.frame == kPresses[1] + kThen) {
        expectCalls(game, 1, 1, false);
        game.picturesBefore = headsetPictures();
        Sleep(kSeveralLooksMs);
    } else if (game.frame == kPresses[2]) {
        expectCalls(game, 1, 1, false);
        game.connectionWasRight = game.connectionWasRight && headsetPictures() == game.picturesBefore;
    } else if (game.frame == kPresses[2] + kSoon) {
        waitUntilFound(2);
    } else if (game.frame == kPresses[2] + kThen) {
        expectCalls(game, 2, 2, true);
        answersExit(false);
    } else if (game.frame == kPresses[3] + kSoon) {
        expectCalls(game, 2, 2, true);  // still waited for
        Sleep(kPastLimitMs);
    } else if (game.frame == kPresses[3] + kThen) {
        expectCalls(game, 2, 2, false);
        answersExit(true);
    } else if (game.frame == kPresses[4] + kSoon) {
        waitUntilFound(3);
    } else if (game.frame == kPresses[4] + kThen) {
        expectCalls(game, 3, 3, true);
    }
    for (const int press : kPresses) {
        pressSwitchKey(game, press);
    }
    for (SDL_Event event; SDL_PollEvent(&event);) {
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

// The picture copied as into the window, but into an image that can be read, of another shape than the eye's: a
// window's own cannot. begin records it with the frame's commands, once late in the smooth run, and in the streamer
// runs twice while the camera stands, as the mod draws that picture for the window of the frame before, or more often
// when it is smoothed over frames; end reads it after they went.
struct MonitorCopy {
    SDL_GPUTexture *image = nullptr;
    SDL_GPUTransferBuffer *read = nullptr;
};

MonitorCopy beginMonitorCopy(const Game &game, SDL_GPUCommandBuffer *commands) {
    constexpr int kFrame = 390;
    constexpr int kToSettle = 20;  // frames of the same window, for the smoothing over frames to have its history
    const int first = kParkedLook - (game.mode == Mode::streamerTaa ? kToSettle : 1);
    const bool parked = game.frame >= first && game.frame <= kParkedLook;
    if (!(game.mode == Mode::smooth && game.frame == kFrame) && !(isStreamer(game.mode) && parked)) {
        return {};
    }
    Game sized;
    sized.device = game.device;
    sized.width = kMonitorWidth;
    sized.height = kMonitorHeight;
    MonitorCopy copy{.image = newPicture(sized), .read = nullptr};
    SDL_GPUTransferBufferCreateInfo buffer{};
    buffer.usage = SDL_GPU_TRANSFERBUFFERUSAGE_DOWNLOAD;
    buffer.size = kMonitorWidth * kMonitorHeight * Uint32{sizeof(std::uint32_t)};
    copy.read = SDL_CreateGPUTransferBuffer(game.device, &buffer);
    if (copy.image == nullptr || copy.read == nullptr) {
        return copy;
    }
    SDL_GPUBlitInfo blit{};
    blit.source.texture = game.picture;
    blit.source.w = game.width;
    blit.source.h = game.height;
    blit.destination.texture = copy.image;
    blit.destination.w = kMonitorWidth;
    blit.destination.h = kMonitorHeight;
    SDL_BlitGPUTexture(commands, &blit);
    SDL_GPUCopyPass *const pass = SDL_BeginGPUCopyPass(commands);
    SDL_GPUTextureRegion from{};
    from.texture = copy.image;
    from.w = kMonitorWidth;
    from.h = kMonitorHeight;
    from.d = 1;
    SDL_GPUTextureTransferInfo into{};
    into.transfer_buffer = copy.read;
    SDL_DownloadFromGPUTexture(pass, &from, &into);
    SDL_EndGPUCopyPass(pass);
    return copy;
}

void endMonitorCopy(Game &game, const MonitorCopy &copy) {
    if (copy.read != nullptr && copy.image != nullptr && SDL_WaitForGPUIdle(game.device)) {
        if (const void *const pixels = SDL_MapGPUTransferBuffer(game.device, copy.read, false); pixels != nullptr) {
            game.monitor.resize(std::size_t{kMonitorWidth} * kMonitorHeight);
            std::memcpy(game.monitor.data(), pixels, game.monitor.size() * sizeof(std::uint32_t));
            SDL_UnmapGPUTransferBuffer(game.device, copy.read);
        }
    }
    SDL_ReleaseGPUTransferBuffer(game.device, copy.read);
    SDL_ReleaseGPUTexture(game.device, copy.image);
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
    if (game.mode == Mode::late) {
        playLate(game);
    } else if (game.mode == Mode::lost) {
        playLost(game);
    } else if (game.mode == Mode::switched) {
        playSwitch(game);
    }
    if (!stepGrains(game)) {
        return false;
    }
    const int runsBefore = rendererRuns();
    SDL_GPUCommandBuffer *commands = SDL_AcquireGPUCommandBuffer(game.device);
    SDL_GPUTexture *window = nullptr;
    if (commands == nullptr ||
        !SDL_WaitAndAcquireGPUSwapchainTexture(commands, game.window, &window, nullptr, nullptr)) {
        return false;
    }
    const auto time = static_cast<float>(game.frame);
    if (game.frame < kMenuFrames && !skipsMenu(game.mode)) {
        drawMenu(game, commands, time);
    } else {
        resize(&game, windowSize().width, windowSize().height, 1.0f);
        constexpr int kStillOff = kMenuFrames + 40;  // the fake headset is put on later
        constexpr int kOffAgain = 175;               // in the switch run, back on the desktop (playSwitch)
        if (game.frame == (game.mode == Mode::switched ? kOffAgain : kStillOff)) {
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
    game.rendered = rendererRuns() - runsBefore;
    const MonitorCopy monitor = beginMonitorCopy(game, commands);
    if (window != nullptr) {
        constexpr int kMissingFrom = kFrames - 10;
        drawInterface(commands, window, drawsMissingTexture(game.mode) && game.frame > kMissingFrom);
    }
    const bool sent = SDL_SubmitGPUCommandBuffer(commands);
    endMonitorCopy(game, monitor);
    return sent;
}

bool open(Game &game) {
    const FakeEyeSize size = windowSize();
    game.window =
        SDL_CreateWindow("fake game", static_cast<int>(size.width), static_cast<int>(size.height), SDL_WINDOW_HIDDEN);
    if (game.window == nullptr || !SDL_ClaimWindowForGPUDevice(game.device, game.window)) {
        return false;
    }
    game.immediatePresentSupported =
        SDL_WindowSupportsGPUPresentMode(game.device, game.window, SDL_GPU_PRESENTMODE_IMMEDIATE);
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
    if ((game.mode == Mode::flatCap || game.mode == Mode::vrCap || looksInMirrors(game.mode)) && !openMirrors(game)) {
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
    SDL_ReleaseGPUTexture(game.device, game.mirrorFinished);
    SDL_ReleaseGPUTexture(game.device, game.mirrorPictures);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.glass);
    SDL_ReleaseGPUBuffer(game.device, game.pole);
    SDL_ReleaseGPUTransferBuffer(game.device, game.poleUpload);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.polePipeline);
    SDL_ReleaseGPUComputePipeline(game.device, game.clodCull);
    SDL_ReleaseGPUBuffer(game.device, game.grainList);
    SDL_ReleaseGPUBuffer(game.device, game.grainDraw);
    SDL_ReleaseGPUBuffer(game.device, game.clodList);
    SDL_ReleaseGPUBuffer(game.device, game.clodDraw);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.clods);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.post);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.shadow);
    SDL_ReleaseGPUGraphicsPipeline(game.device, game.shadowCheck);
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
    if (missed() > kMissable * std::max(headsetCalls().sessions, 1) + picturesSeen().made) {
        std::printf("fake_game: FAILED: the headset missed %d pictures\n", missed());
        return false;
    }
    std::printf("fake_game: %d pictures, left %08x, right %08x in the hidden corner, %08x and %08x in the middle\n",
                pictures(), pixel(0), pixel(1), middle(0), middle(1));
    if (mode == Mode::late) {  // a runtime that hides nothing: yellow to the corners
        return pixel(0) == kYellow && pixel(1) == kYellow && middle(0) == kYellow && middle(1) == kYellow;
    }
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

// A picture as a PNG file in the current folder, to look at. Nothing is tested with it.
void savePixels(const char *name, std::vector<std::uint32_t> picture, const FakeEyeSize &size) {
    constexpr int kBytes = 4;
    SDL_Surface *const surface =
        picture.empty()
            ? nullptr
            : SDL_CreateSurfaceFrom(static_cast<int>(size.width), static_cast<int>(size.height), SDL_PIXELFORMAT_RGBA32,
                                    picture.data(), static_cast<int>(size.width) * kBytes);
    if (surface == nullptr || !SDL_SavePNG(surface, (std::string("fake_game_") + name + ".png").c_str())) {
        std::printf("fake_game: no picture written: %s\n", SDL_GetError());
    }
    SDL_DestroySurface(surface);
}

// An eye's last picture.
void savePicture(const char *name, std::vector<std::uint32_t> picture) {
    savePixels(name, std::move(picture), fakeEyeSize());
}

// In the smooth run: all of the dominant eye, the right one, in its own shape in the middle of the wider window, and
// black beside it. Compared with what the headset was shown, at the nearest pixel: only along edges may they differ.
bool monitorIsRight(const Game &game) {
    if (game.mode != Mode::smooth) {
        return true;
    }
    const std::vector<std::uint32_t> eye = shownPicture(1);
    if (game.monitor.empty() || eye.empty()) {
        std::puts("fake_game: FAILED: the monitor's picture could not be read");
        return false;
    }
    savePixels("smooth_monitor", game.monitor, {.width = kMonitorWidth, .height = kMonitorHeight});
    constexpr std::uint32_t kBlack = 0xFF000000;
    constexpr Uint32 kShown = kMonitorHeight * kEyeWidth / kEyeHeight;  // columns
    constexpr Uint32 kFirst = (kMonitorWidth - kShown) / 2;
    int beside = 0;
    int apart = 0;
    for (Uint32 place = 0; place < kMonitorWidth * kMonitorHeight; place++) {
        const std::uint32_t pixel = game.monitor.at(place);
        const Uint32 across = place % kMonitorWidth;
        if (across < kFirst || across >= kFirst + kShown) {
            beside += pixel != kBlack ? 1 : 0;
            continue;
        }
        const Uint32 column = (across - kFirst) * kEyeWidth / kShown;
        const Uint32 row = place / kMonitorWidth * kEyeHeight / kMonitorHeight;
        apart += pixel != eye.at(std::size_t{row} * kEyeWidth + column) ? 1 : 0;
    }
    constexpr int kMostApart = kShown * kMonitorHeight / 10;
    std::printf("fake_game: on the monitor %d pixels beside the eye are not black, %d of the eye's %u are apart\n",
                beside, apart, kShown * kMonitorHeight);
    // The last column may be a rounding's.
    return beside <= static_cast<int>(kMonitorHeight) && apart <= kMostApart;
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
// headset, also while it is off (vrcap); the game's own flat, also when a headset comes later (late, switch), but in
// the flatcap run, which asks for it still there.
bool seatIsRight(Mode mode) {
    const float rate = readMachine(nullptr, "seat_hz", 1.0f);
    const float damping = readMachine(nullptr, "seat_damping", 1.0f);
    const float travel = readMachine(nullptr, "seat_travel", 1.0f);
    std::printf("fake_game: the seat bounces by %g\n", travel);
    constexpr float kGames = 12.0f;  // one, and the name's length (readMachine)
    const bool still = (!isFlat(mode) && mode != Mode::late && mode != Mode::switched) || mode == Mode::flatCap;
    return travel == (still ? 0.0f : kGames) && rate != 0.0f && damping != 0.0f;
}

// Like the game's function that reads its camera settings.
__declspec(noinline) void readSetting(void * /*table*/, const char *name, float *value) {
    *value += static_cast<float>(std::string_view(name).size());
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
// the improved mirrors as wide as the game's own, the view fixed to the seat in both modes, each type of outline
// thinner than the game's, no Frame Rate Limit, the headset on a queue of its own, the sound heard from the head, the
// headset recentered with the game's view, and no getting into vehicles with the chain in hand.
constexpr std::string_view kEveryRun = "eye_drawing = two_runs\nimproved_mirrors = on\nmirror_view = 100\n"
                                       "wait_at_frame_end = off\n"
                                       "cab_camera = seat\nmouse_look = on\nlevel_horizon = off\n"
                                       "outline_width = 80\noutline_sticks_width = 80\noutline_machines_width = 80\n"
                                       "outline_nature_width = 80\noutline_white_width = 80\n"
                                       "outline_colour_width = 80\nframe_rate_limit = off\nown_headset_queue = on\n"
                                       "sound_follows_head = on\nrecenter_headset_with_game = on\n"
                                       "no_getting_in_with_chain = on\n";

// The streamer runs' settings.
std::string streamerSettings(Mode mode) {
    const std::string_view smoothing = mode == Mode::streamerSmaa ? "smaa" : mode == Mode::streamerTaa ? "taa" : "off";
    return std::format("monitor_view = streamer\nstreamer_smoothing = {}\n{}", smoothing,
                       isOneRun(mode) ? "eye_drawing = one_run\ndebug = on\n" : "");
}

// The settings of what a run tests.
std::string testedSettings(Mode mode) {
    std::string settings;
    if (isStreamer(mode)) {
        settings = streamerSettings(mode);
    } else if (mode == Mode::smooth || mode == Mode::dlaa) {
        // The smooth run also has the game's own mirrors, all of the eye on the monitor (monitorIsRight), the sound
        // from the game's own camera, the headset not recentered with the game's view, and vehicles offered with the
        // chain in hand.
        settings = mode == Mode::smooth
                       ? "smoothing = smaa\nimproved_mirrors = off\nmonitor_view = full\nsound_follows_head = off\n"
                         "recenter_headset_with_game = off\nno_getting_in_with_chain = off\n"
                       : "smoothing = dlaa\n";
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
    } else if (mode == Mode::perf) {
        settings = "performance_view = on\n";
    } else if (mode == Mode::vrWait) {
        settings = "wait_at_frame_end = on\n";
    } else if (mode == Mode::sameCam) {
        settings = "eye_drawing = same_camera\nown_headset_queue = off\n";
    } else if (mode == Mode::late) {
        settings = "own_headset_queue = off\n";
    } else if (isOneRun(mode)) {
        settings = "eye_drawing = one_run\ndebug = on\n";  // with the census of a run
    } else if (mode == Mode::flatCap || mode == Mode::vrCap) {
        // And the game's own cab camera on the desktop: the view is fixed to the seat only once the headset is on.
        // And the seat the other way than by default on the desktop: still flat, and with the headset still by VR's.
        settings = std::format("frame_rate_limit = {}\ncab_camera_desktop = game\nseat_travel_desktop = {}\n",
                               capFrames(mode).limit, mode == Mode::flatCap ? "off" : "on");
    }
    if (mode == Mode::gpuLost) {
        // Each other than the mod's default, for the lines on the loss.
        settings = "eye_drawing = same_camera\nresolution = 81\nsharper_shadows = on\nmonitor_view = full\n";
    }
    return settings;
}

// The mod reads its settings beside its log, at the game's first SDL call: those of every run, then the run's own,
// which count after them.
void writeSettings(const char *logFile, Mode mode) {
    const std::filesystem::path file = std::filesystem::path(logFile).parent_path() / "DirtTownAugmented.ini";
    std::error_code ignored;
    std::filesystem::remove(file, ignored);
    std::string settings = testedSettings(mode);
    if (hasSharperShadows(mode)) {
        settings += "sharper_shadows = on\n";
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
    record.setup = dtvr::setupOf({}, 0);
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

// How many times the log says that.
int timesIn(const std::string &log, std::string_view text) {
    int count = 0;
    for (std::size_t found = log.find(text); found != std::string::npos; found = log.find(text, found + 1)) {
        count++;
    }
    return count;
}

// One Run: what it played again said once, with the census of its run; a frame drawn as Same Camera only as the
// picture's size changed, when the passes are not yet known as the eye's; in the mirrorrun run the mirrors' two passes
// each and their copies, once; in every other run nothing of it.
bool oneRunLogIsRight(const std::string &log, Mode mode) {
    const auto times = [&log](std::string_view text) {
        return timesIn(log, text);
    };
    if (!isOneRun(mode)) {
        return times("one run:") == 0;
    }
    const int mirrors = looksInMirrors(mode) ? 1 : 0;
    if (times("one run: each eye sees the mirrors from its own place: 4 passes of the mirrors played again for the "
              "other, into 4 copies") != mirrors ||
        times("one run: each eye sees the mirrors") != mirrors || times("one run: both eyes see one picture") != 0) {
        std::puts("fake_game: FAILED: the log's lines on the mirrors in One Run are not as they should be");
        return false;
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
        return timesIn(log, text);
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

// Whether the log tells of the headset's connection what a run should have done, and what the player was told.
bool connectionLogIsRight(const std::string &log, Mode mode) {
    const auto times = [&log](std::string_view text) {
        return timesIn(log, text);
    };
    const int told = times("stereo: the player is told: ");
    if (mode == Mode::flatTaa) {
        // Launched flat: not a line of the headset's, whose every step and failure is logged.
        return told == 0 && times("headset:") == 0 && times("flat: the launcher asked to play flat") == 1;
    }
    if (isFlat(mode)) {
        return told == 1 && times("is told: No VR software answered. Start it and the headset, then press F10") == 1 &&
               times("headset: not connected") == 1;
    }
    const int instances = times("headset: OpenXR runtime ");
    const bool described =
        times(isCanted(mode) ? "headset: the eyes face 20.0 degrees apart, 64.0 mm between them"
                             : "headset: the eyes face 0.0 degrees apart, 64.0 mm between them") >= 1 &&
        times("headset: it wants a frame every 11.11 ms") >= 1 &&
        times("headset: 3 images of 100 x 110 pixels, R8G8") >= 2;
    if (mode == Mode::late) {
        return described && told == 1 && instances == 1 && times("stereo: the driver's seat keeps the travel") == 1 &&
               times("is told: No headset found with Plain XR. Connect it, then press F10 to try again.") == 1 &&
               times("stereo: a headset connected while the game runs") == 1 &&
               times("interface: the headset takes no pictures with blue first") == 1 && times("B8G8R8A8_UNORM") == 0;
    }
    if (mode == Mode::lost) {
        return described && told == 4 && instances == 2 && times("stereo: the driver's seat keeps the travel") == 0 &&
               times("is told: Headset lost. VR comes back by itself when Fake headset finds it again.") == 2 &&
               times("is told: Fake headset has closed VR. Press F10 to start VR again.") == 1 &&
               times("is told: Looking for a headset...") == 1 &&
               times("stereo: a headset connected while the game runs") == 3;
    }
    if (mode == Mode::switched) {
        constexpr int kTold = 5;
        return described && told == kTold && instances == 3 && times("flat: the launcher asked to play flat") == 1 &&
               times("is told: Looking for a headset...") == 3 &&
               times("is told: Playing on the desktop. Press F10 for VR.") == 2 &&
               times("headset: the game has left VR") == 1 &&
               times("headset: the session is closed without waiting for the VR software any longer") == 1 &&
               times("stereo: the driver's seat keeps the travel") == 1 &&
               times("stereo: a headset connected while the game runs") == 3;
    }
    // In the vrcap run the headset stays off for a while, which the window says once.
    const int off =
        times("is told: You are playing in VR mode. For better performance, put on the headset, or press F10");
    return described && told == off && off == (mode == Mode::vrCap ? 1 : 0) && instances == 1 &&
           times("headset: not connected") == 0;
}

// Whether the log of a flat run tells of the menu and of the flat picture's smoothing what the run should have done.
bool flatLogIsRight(const std::string &log, Mode mode) {
    const auto times = [&log](std::string_view text) {
        return timesIn(log, text);
    };
    // The mod works on the flat game: its renderer once a frame, for the window; with TAA the picture smoothed.
    // With TAA the flat picture is shifted in each frame as TAA is told (a fault before the review of
    // 2026-12-23: told, and never shifted).
    const bool smoothed =
        mode != Mode::flatTaa ||
        (times("pixels are smoothed over frames with TAA") == 1 &&
         times("stereo: the flat picture is shifted by less than a pixel in each frame") == 1 &&
         times("flat: the game's picture cannot be read") == 0 && times("could not be smoothed") == 0);
    // The menu run: opened, drawn over the window and closed, and the file written with the setting it changed.
    const bool menu =
        mode != Mode::menu || (times("menu: open") == 1 && times("menu: closed") == 1 &&
                               times("menu: the game reads SDL_GetModState while the menu is open") == 1 &&
                               times("menu: the game reads SDL_GetRelativeMouseState while the menu is open") == 1 &&
                               times("menu: drawn with a pipeline of the mod's own") == 1 &&
                               times("menu: it cannot be drawn") == 0 && times("menu: the game polls its events") == 0);
    return menu && times("flat: the game is played flat, with the mod's choices") > 0 &&
           times("stereo: the flat picture: ") > 0 && smoothed;
}

// Whether the log of a run with the headset tells the smoothing of the eyes the run asked for, and no other.
bool smoothingLogIsRight(const std::string &log, Mode mode, bool dlssRuns) {
    const auto times = [&log](std::string_view text) {
        return timesIn(log, text);
    };
    return times("100 x 110 pixels are smoothed with SMAA") == (mode == Mode::smooth ? 1 : 0) &&
           times("the edges are not smoothed") == 0 &&
           times("100 x 110 pixels are smoothed over frames with DLAA") == (dlssRuns && mode == Mode::dlaa ? 1 : 0) &&
           times("100 x 110 pixels are smoothed over frames with TAA") == (mode == Mode::taa ? 1 : 0) &&
           times("100 x 110 pixels are smoothed over frames with AMD FSR Native AA") ==
               (dlssRuns && mode == Mode::fsr ? 1 : 0) &&
           times("could not be smoothed") == 0 && times("the eyes are not smoothed any more") == 0;
}

// Whether each session is on a queue of its own with a thread that hands the frames over, or neither, and the log says
// so of each.
bool handOverLogIsRight(const std::string &log, Mode mode) {
    const std::string_view wanted =
        hasOwnQueue(mode) ? "headset: the session has a queue of its own, and a thread that hands the frames over"
                          : "headset: the session is on the game's queue, and the game's thread hands the frames over "
                            "(own_headset_queue = off)";
    const int sessions = timesIn(log, "headset: the session has ") + timesIn(log, "headset: the session is on ");
    return sessions >= 1 && timesIn(log, wanted) == sessions;
}

// Whether the log tells of eyes of the size the headset wants, or of the smaller ones DLSS enlarges.
bool eyeSizeLogIsRight(const std::string &log, Mode mode, bool dlssRuns) {
    const auto times = [&log](std::string_view text) {
        return timesIn(log, text);
    };
    // With DLSS the game draws two thirds of each side of the fake headset's 100 x 110 pixels, which DLSS enlarges,
    // and the one sampler the game makes, its interface's, reads its texture finer by the logarithm of two thirds.
    const bool enlarges = mode == Mode::dlss && dlssRuns;
    const bool enlarged =
        times("stereo: 68 x 74 pixels per eye") > 0 && times("stereo: 100 x 110 pixels per eye") == 0 &&
        times("dlss: each eye's 68 x 74 pixels are enlarged to 100 x 110 and smoothed over frames with DLSS Quality, "
              "with 18 shifts") == 1 &&
        times("the first of the game's texture samplers gets -0.56 added to its mip bias") == 1;
    return enlarges ? enlarged : times("stereo: 100 x 110 pixels per eye") > 0 && times("added to its mip bias") == 0;
}

// Whether the log tells of the lenses' hidden area of each session.
bool hiddenAreaLogIsRight(const std::string &log, Mode mode) {
    const auto times = [&log](std::string_view text) {
        return timesIn(log, text);
    };
    // As each session begins, and once as it is put on; and the part left out, once. The plain runtime tells none.
    const int areas = times("headset: the lenses hide 1 and 1 triangles");
    const int leftOut = times("the lenses' hidden area is left out, at depth 1 (reversed depth)");
    const int sessions = mode == Mode::lost ? 4 : mode == Mode::switched ? 3 : 1;
    return mode == Mode::late ? areas == 0 && leftOut == 0 : areas == sessions + 1 && leftOut == 1;
}

// Whether the game saw the control to look behind as it should have, and the mod's view went ahead with it, the
// headset recentered only where the setting is on.
bool lookBehindIsRight(const std::string &log, Mode mode) {
    const bool found = log.find("a tap of the game's Look behind recenters") != std::string::npos;
    const bool pressed = asksLookBehind(mode);
    const bool recentered = mode == Mode::vr;
    const BehindSeen &seen = behindSeen();
    const int down = pressed ? kTapFrames + kHoldFrames : 0;
    if (found && seen.down == down && seen.centred == (pressed ? 1 : 0) && seen.lookedBehind == pressed &&
        timesIn(log, "stereo: recentered, as the game centred its view") == (recentered ? 1 : 0) &&
        timesIn(log, "stereo: the view looks ahead, as the game centred its own") == (pressed && !recentered ? 1 : 0)) {
        return true;
    }
    std::printf("fake_game: FAILED: Look behind was down in %d frames for the game, centred its view %d times and "
                "turned it back %d times, or the mod did not find it, or not do with it as its setting is\n",
                seen.down, seen.centred, seen.lookedBehind ? 1 : 0);
    return false;
}

// Whether the mod's log tells what a run should have done. dlssRuns: in the dlaa run, DLSS runs here.
bool logIsRight(const std::string &log, Mode mode, bool dlssRuns) {
    const auto times = [&log](std::string_view text) {
        return timesIn(log, text);
    };
    if (times("graphics card: ") != 1 || times("graphics card: lost") != 0) {
        std::puts("fake_game: FAILED: the log does not name the graphics card once, or says that it was lost");
        return false;
    }
    const int missing = drawsMissingTexture(mode) ? 1 : 0;
    if (times("missing texture: ") != missing ||
        times(isFlat(mode) ? "does not exist (pixel shader slot 0, on the desktop, the mod's menu closed); the mod "
                             "put an empty one in its place"
                           : "does not exist (pixel shader slot 0, in VR, the mod's menu closed); the mod put an "
                             "empty one in its place") != missing) {
        std::puts("fake_game: FAILED: the log does not say once that a texture was missing, or says it for nothing");
        return false;
    }
    // The game ended as a game does, with SDL_Quit, and the log's last lines say so.
    if (times("game: the game releases its graphics device") != 1 || times("game: the game ends normally") != 1) {
        return false;
    }
    if (!changeViewIsRight(log) || !lookBehindIsRight(log, mode) || !nearbyIsRight(log, mode)) {
        return false;
    }
    if (!performanceLogIsRight(log, mode)) {
        std::puts("fake_game: FAILED: the performance view's lines in the log are not as they should be");
        return false;
    }
    if (!connectionLogIsRight(log, mode)) {
        std::puts("fake_game: FAILED: the log's lines on the headset's connection are not as they should be");
        return false;
    }
    if (isFlat(mode)) {
        return flatLogIsRight(log, mode);
    }
    if (!handOverLogIsRight(log, mode)) {
        std::puts("fake_game: FAILED: the log's line on how the frames go to the headset is not as it should be");
        return false;
    }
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
    // The eye drawn first is drawn into the mod's image, but in the first frame and in the frame of the swap. The
    // frames before the headset shows the game are flat, with the mod's choices: their smoothing has the window's
    // size, so the eyes' is told by theirs.
    // The eye drawn first is played into the mod's own image in One Run, but in the first frame.
    const bool oneRun = isOneRun(mode);
    const int sharper = times("sharper shadows: the game's shadow maps drawn at 6144 x 4096 instead of 3072 x 2048");
    if (sharper != (hasSharperShadows(mode) ? 1 : 0) || times("the shadow maps keep the game's size") != 0) {
        std::puts("fake_game: FAILED: the shadow maps are not of the size chosen");
        return false;
    }
    return menu && eyeSizeLogIsRight(log, mode, dlssRuns) && oneRunLogIsRight(log, mode) &&
           (seatIsLate ? seatReads >= 1 : seatReads == 2) && hiddenAreaLogIsRight(log, mode) &&
           times("stereo: the eye drawn first is drawn into the mod's own image") >= 2 &&
           times("stereo: the eye drawn first is copied from the game's image") >= (oneRun ? 1 : 2) &&
           smoothingLogIsRight(log, mode, dlssRuns);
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
// as it closed, with the menu's key and one switch turned in the column of the run's mode only: VR's with the fake
// headset, First Person off; the Desktop's flat, that one or the next, Horizon Lock on (playMenu).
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
    const auto has = [&file](std::string_view line) {
        return file.find(line) != std::string::npos;
    };
    const bool turned = inVr ? has("first_person_vr = off\n") && has("first_person_desktop = on\n")
                             : (has("first_person_desktop = off\n") && has("first_person_vr = on\n")) ||
                                   (has("level_horizon_desktop = on\n") && has("level_horizon_vr = off\n"));
    std::printf("fake_game: the menu turned a switch %s only: %s\n", inVr ? "in VR" : "on the desktop",
                turned ? "yes" : "no");
    return !game.keyDownSeen && !game.keyHeldSeen && game.keyUpSeen && turned &&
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
// grain, over the frames measured; the log says the limit, and with the fake headset that it stopped once it was put
// on, and that the mod plays in VR from then on, with VR's mirror turns (flat, never). The desktop has the game's own
// cab camera: the view is fixed to the seat only in VR. In every other run the mod sets no limit. In all of them the
// window never waits for the monitor.
bool capWasRight(const Game &game, const std::string &log) {
    const auto said = [&log](std::string_view text) {
        return log.find(text) != std::string::npos;
    };
    if (!said("window: present mode ") || said("window: present mode 0") || said("it gets 0")) {
        std::puts("fake_game: FAILED: the game's window waits for the monitor");
        return false;
    }
    if (game.immediatePresentSupported && !said("window: present mode 1,")) {
        std::puts("fake_game: FAILED: the window does not prefer immediate presentation when supported");
        return false;
    }
    if (game.mode != Mode::flatCap && game.mode != Mode::vrCap) {
        return !said("frame rate:");
    }
    constexpr double kTolerance = 1.05;
    const CapFrames frames = capFrames(game.mode);
    const double seconds = static_cast<double>(game.capToNs - game.capFromNs) / SDL_NS_PER_SECOND;
    const double rate = seconds > 0.0 ? (frames.last - frames.first) / seconds : 0.0;
    std::printf("fake_game: %.1f frames a second over %.2f s, at a limit of %d\n", rate, seconds, frames.limit);
    const bool logRight = said(std::format("frame rate: at most {} frames a second (Frame Rate Limit)", frames.limit));
    const bool stopsRight = game.mode == Mode::flatCap || said("frame rate: no limit from the mod");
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
    if (!logRight || !stopsRight || !modeRight || !mirrorsRight) {
        std::puts("fake_game: FAILED: the log does not say the limit, the mode played or the mirrors");
    }
    return rate > 0.0 && rate <= frames.limit * kTolerance && logRight && stopsRight && modeRight && mirrorsRight;
}

// The pair run's last pictures of each eye, in the current folder, for the runs that draw the eyes another way.
std::string pairFile(Mode mode, int eye) {
    const std::string_view run = isCanted(mode) ? "canted" : (looksInMirrors(mode) ? "mirrorpair" : "pair");
    return std::format("fake_game_{}_eye{}.rgba", run, eye);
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

// The first pixels that differ, for a run that fails.
void tellApart(const std::vector<std::uint32_t> &one, const std::vector<std::uint32_t> &other) {
    int told = 0;
    constexpr int kMostTold = 6;
    for (std::size_t i = 0; i < std::min(one.size(), other.size()) && told < kMostTold; i++) {
        if (one[i] != other[i]) {
            std::printf("fake_game:   at %zu, %zu %08x and not %08x\n", i % kEyeWidth, i / kEyeWidth, one[i], other[i]);
            told++;
        }
    }
}

// What a ray from a camera meets: none of the mod's work on cameras and matrices is in it.
enum class Seen : std::uint8_t {
    pole,
    wall,
    other
};

// From a place so far to the right of where the camera stands at first, metres. way: right, up and ahead.
Seen seenAlong(double fromRight, const dtvr::Vector3 &way, std::span<const Pole> poles) {
    const auto isOn = [&](double distance, double turn, double middle, double halfWidth, double halfHeight) {
        const double x = fromRight + way.x / way.z * distance - middle;
        const double y = way.y / way.z * distance;
        return way.z > 0.0 && std::abs(x * std::cos(turn) + y * std::sin(turn)) <= halfWidth &&
               std::abs(y * std::cos(turn) - x * std::sin(turn)) <= halfHeight;
    };
    for (const Pole &pole : poles) {
        if (isOn(pole.ahead, 0.0, pole.right, kPoleHalfWidth, pole.halfHeight)) {
            return Seen::pole;
        }
    }
    // As uploadWall has it.
    constexpr double kWallAhead = 6.0;
    constexpr double kWallHalf = 2.5;
    constexpr double kWallTurn = 0.2;
    return isOn(kWallAhead, kWallTurn, 0.0, kWallHalf, kWallHalf) ? Seen::wall : Seen::other;
}

// What a canted eye must see in a pixel, by a ray cast from the place, the turn and the edges the fake headset gives
// that eye.
Seen seenAt(std::size_t eye, int column, int row) {
    // As fake_headset.cpp has them: radians, metres.
    constexpr double kLeft = -0.9;
    constexpr double kRight = 0.8;
    constexpr double kUp = 0.85;
    constexpr double kHalfEyeDistance = 0.032;
    const double outward = kCantDegrees * std::numbers::pi / 180.0 * (eye == 0 ? 1.0 : -1.0);  // positive to the left
    const double fromLeft = (column + 0.5) / kEyeWidth;
    const double fromTop = (row + 0.5) / kEyeHeight;
    const double across = std::tan(kLeft) + (std::tan(kRight) - std::tan(kLeft)) * fromLeft;
    const double upwards = std::tan(kUp) * (1.0 - 2.0 * fromTop);
    const double right = across * std::cos(outward) - std::sin(outward);
    const double ahead = across * std::sin(outward) + std::cos(outward);
    return seenAlong(eye == 0 ? -kHalfEyeDistance : kHalfEyeDistance, {right, upwards, ahead}, kPoles);
}

// In the streamer runs, at a pixel of the wider window's: by a ray from the middle of the fake headset's eyes, which
// look straight ahead from the seat, with the game's own field of view upright, whatever the window's shape.
Seen seenByHead(int column, int row) {
    const double upright = std::tan(static_cast<double>(kCamera.fovDegrees) * std::numbers::pi / 360.0);
    const double across = upright * kMonitorWidth / kMonitorHeight * (2.0 * (column + 0.5) / kMonitorWidth - 1.0);
    const double upwards = upright * (1.0 - 2.0 * (row + 0.5) / kMonitorHeight);
    return seenAlong(0.0, {across, upwards, 1.0}, std::span(kPoles).first(polesDrawn(Mode::streamer)));
}

// Whether what the head sees changes within two pixels of this one of the window.
bool isByAnEdge(int column, int row) {
    constexpr int kReach = 2;  // pixels
    const Seen here = seenByHead(column, row);
    for (int down = -kReach; down <= kReach; down++) {
        for (int right = -kReach; right <= kReach; right++) {
            if (seenByHead(column + right, row + down) != here) {
                return true;
            }
        }
    }
    return false;
}

// What a pixel of the window shows. rounded: by how much each of its colours may be off, as the smoothing over frames
// rounds them with noise.
Seen seenIn(std::uint32_t pixel, std::uint32_t rounded) {
    constexpr std::uint32_t kFull = 0xFF;
    constexpr std::uint32_t kLeastOfWall = 0x40;
    if (part(pixel, 2) + rounded >= kFull && part(pixel, 1) <= rounded && part(pixel, 0) + rounded >= kFull) {
        return Seen::pole;  // magenta
    }
    return part(pixel, 2) >= kLeastOfWall ? Seen::wall : Seen::other;
}

// How many pixels have a shade between those the renderer draws: the white and the dark of the wall's stripes, the
// yellow around it, the pole and the line have nearly all of the green or nearly none.
std::ptrdiff_t mixedPixels(const std::vector<std::uint32_t> &window) {
    constexpr std::uint32_t kLeast = 0x40;
    constexpr std::uint32_t kMost = 0xD0;
    return std::ranges::count_if(window, [](std::uint32_t pixel) {
        const std::uint32_t green = part(pixel, 1);
        return green >= kLeast && green <= kMost;
    });
}

// In the streamer runs, whether a pixel of the window is as seenByHead has it, and not black; by an edge that the mod
// smooths, any but black.
bool isAsSeen(Mode mode, std::uint32_t pixel, int column, int row) {
    constexpr std::uint32_t kBlack = 0xFF000000;
    return pixel != kBlack && (seenIn(pixel, mode == Mode::streamerTaa ? 1 : 0) == seenByHead(column, row) ||
                               (smoothsStreamer(mode) && isByAnEdge(column, row)));
}

const char *monitorName(Mode mode) {
    switch (mode) {
        case Mode::streamerRun:
            return "streamerrun_monitor";
        case Mode::streamerSmaa:
            return "streamersmaa_monitor";
        case Mode::streamerTaa:
            return "streamertaa_monitor";
        default:
            return "streamer_monitor";
    }
}

// In the streamer runs: each pixel of the window as seenByHead has it, also right beside an edge, which a picture of
// another size than the window's would smear, but for the runs in which the mod smooths the edges, and must; none of it
// black; and the renderer run once more in a frame than for the eyes, in which the other pair runs have none.
bool streamerIsRight(const Game &game) {
    if (!isPairRun(game.mode) || isCanted(game.mode)) {
        return true;
    }
    const int runs = (isOneRun(game.mode) ? 1 : 2) + (isStreamer(game.mode) ? 1 : 0);
    if (game.rendered != runs) {
        std::printf("fake_game: FAILED: the renderer ran %d times in the last frame, not %d\n", game.rendered, runs);
        return false;
    }
    if (!isStreamer(game.mode)) {
        return true;
    }
    if (game.monitor.empty()) {
        std::puts("fake_game: FAILED: the monitor's picture could not be read");
        return false;
    }
    savePixels(monitorName(game.mode), game.monitor, {.width = kMonitorWidth, .height = kMonitorHeight});
    constexpr int kColumns = kMonitorWidth;
    constexpr int kRows = kMonitorHeight;
    std::array<int, 3> matched{};
    int wrong = 0;
    for (int place = 0; place < kColumns * kRows; place++) {
        const int column = place % kColumns;
        const int row = place / kColumns;
        const bool right = isAsSeen(game.mode, game.monitor.at(static_cast<std::size_t>(place)), column, row);
        wrong += right ? 0 : 1;
        matched.at(static_cast<std::size_t>(seenByHead(column, row))) += right ? 1 : 0;
    }
    std::printf("fake_game: in the streamer view %d pixels are not what a ray from the head meets; %d of the "
                "pole, %d of the wall and %d of the rest are\n",
                wrong, matched[0], matched[1], matched[2]);
    constexpr int kLeastOfPole = 30;
    constexpr int kLeastOfWall = 500;
    constexpr int kLeastMixed = 100;
    const auto mixed = static_cast<int>(mixedPixels(game.monitor));
    std::printf("fake_game: %d pixels of it are mixed\n", mixed);
    if (smoothsStreamer(game.mode) ? mixed < kLeastMixed : mixed != 0) {
        std::puts("fake_game: FAILED: the streamer view's edges are not smoothed as chosen");
        return false;
    }
    return wrong == 0 && matched[0] >= kLeastOfPole && matched[1] >= kLeastOfWall && matched[2] >= kLeastOfWall;
}

// In the canted runs: whether an eye was shown the poles and the wall where it must see them, but for a few pixels at
// their edges, and its own post near its outer edge.
bool cantedEyeIsRight(std::size_t eye, const std::vector<std::uint32_t> &picture) {
    constexpr std::uint32_t kMagenta = 0xFFFF00FF;
    constexpr int kOuterColumns = 15;
    constexpr int kLeastOfPost = 60;  // pixels
    constexpr int kMostWrong = 11;    // a thousandth of them
    if (picture.empty()) {
        return false;
    }
    int wrong = 0;
    int ofPost = 0;
    for (int row = 0; row < kEyeHeight; row++) {
        for (int column = 0; column < kEyeWidth; column++) {
            const std::uint32_t pixel =
                picture.at(static_cast<std::size_t>(row) * kEyeWidth + static_cast<std::size_t>(column));
            const bool wall = part(pixel, 2) >= 0x40 && pixel != kMagenta && pixel != picture.front();
            const Seen shown = pixel == kMagenta ? Seen::pole : (wall ? Seen::wall : Seen::other);
            const Seen expected = seenAt(eye, column, row);
            const bool corner = expected == Seen::other && pixel == picture.front();  // what the lens hides
            wrong += shown != expected && !corner ? 1 : 0;
            const bool outer = eye == 0 ? column < kOuterColumns : column >= kEyeWidth - kOuterColumns;
            ofPost += outer && shown == Seen::pole ? 1 : 0;
        }
    }
    std::printf("fake_game: eye %zu has %d pixels that are not what a ray from it meets, and %d of its post\n", eye,
                wrong, ofPost);
    return wrong <= kMostWrong && ofPost >= kLeastOfPost;
}

// In the mirror runs: whether an eye sees each mirror's pole where the mirror's image of it is, seen from that eye. A
// convex mirror's image of a point d in front of it is f d / (d + f) behind it, f / (d + f) as large, and at one place
// in the world whichever eye looks: so the eyes see it behind the glass, in depth. In one picture for both eyes, as on
// a sticker, it would be two pixels aside for each.
bool mirrorsAreInDepth(std::size_t eye, const std::vector<std::uint32_t> &picture) {
    // As fake_headset.cpp has them: radians, metres.
    constexpr double kLeft = -0.9;
    constexpr double kRight = 0.8;
    constexpr double kUp = 0.85;
    constexpr double kHalfEyeDistance = 0.032;
    constexpr std::uint32_t kMagenta = 0xFFFF00FF;
    constexpr double kMostAside = 1.0;  // pixels
    const double eyeRight = eye == 0 ? -kHalfEyeDistance : kHalfEyeDistance;
    const auto column = [&](double right, double ahead) {
        return ((right - eyeRight) / ahead - std::tan(kLeft)) / (std::tan(kRight) - std::tan(kLeft)) * kEyeWidth;
    };
    if (picture.empty()) {
        return false;
    }
    bool right = true;
    for (std::size_t mirror = 0; mirror < kSeenMirrors.size(); mirror++) {
        const dtvr::Vector3 &glass = kSeenMirrors.at(mirror);
        const dtvr::Vector3 offset = kBehind.at(mirror) - glass;
        const double scale = kMirrorFocal / (offset.z + kMirrorFocal);
        const double wanted = column(glass.x + offset.x * scale, -glass.z + offset.z * scale);
        const auto row = static_cast<int>((1.0 - glass.y / -glass.z / std::tan(kUp)) * 0.5 * kEyeHeight);
        const int from = static_cast<int>(column(glass.x - kMirrorHalf, -glass.z));
        const int until = static_cast<int>(column(glass.x + kMirrorHalf, -glass.z));
        double sum = 0.0;
        int count = 0;
        for (int at = from; at <= until; at++) {
            if (picture.at(static_cast<std::size_t>(row) * kEyeWidth + static_cast<std::size_t>(at)) == kMagenta) {
                sum += at + 0.5;
                count++;
            }
        }
        const double seen = count != 0 ? sum / count : 0.0;
        std::printf("fake_game: eye %zu sees the pole in mirror %zu at column %.1f, %d wide; its image is at %.1f\n",
                    eye, mirror + 1, seen, count, wanted);
        right = right && count != 0 && std::abs(seen - wanted) <= kMostAside;
    }
    return right;
}

// In the mirror runs, once the run is steady: one of the two mirrors drawn in each frame, the other one in the next,
// the same one for both eyes, and nothing selected for the one left out.
bool mirrorTurnsAreRight(const Game &game) {
    constexpr int kSteady = 30;  // frames, the last ones
    constexpr unsigned kBoth = 0b11;
    std::array<unsigned, kSteady> drawn{};
    bool right = true;
    int whole = 0;  // runs that drew both, as the first
    for (const MirrorTurn &turn : mirrorTurns()) {
        whole += turn.drawn == kBoth ? 1 : 0;
        const int place = turn.frame - (game.frame - kSteady);
        if (place < 0 || place >= kSteady) {
            continue;
        }
        unsigned &frames = drawn.at(static_cast<std::size_t>(place));
        right = right && turn.selected == turn.drawn && (frames == 0 || frames == turn.drawn);
        frames = turn.drawn;
    }
    for (std::size_t i = 0; i + 1 < drawn.size(); i++) {
        right = right && (drawn.at(i) ^ drawn.at(i + 1)) == kBoth && std::popcount(drawn.at(i)) == 1;
    }
    std::printf("fake_game: the mirrors are drawn in turn: %s; both in %d of %zu runs\n", right ? "yes" : "NO", whole,
                mirrorTurns().size());
    return right;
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
        if (isCanted(mode)) {
            right = cantedEyeIsRight(static_cast<std::size_t>(eye), picture) && right;
        }
        if (looksInMirrors(mode)) {
            right = mirrorsAreInDepth(static_cast<std::size_t>(eye), picture) && right;
        }
        if (mode == Mode::pair || mode == Mode::canted || mode == Mode::mirrorPair) {
            std::ofstream(pairFile(mode, eye), std::ios::binary)
                .write(reinterpret_cast<const char *>(picture.data()),
                       static_cast<std::streamsize>(picture.size() * sizeof(std::uint32_t)));
            continue;
        }
        std::ifstream stream(pairFile(mode, eye), std::ios::binary);
        std::vector<std::uint32_t> drawn(picture.size());
        stream.read(reinterpret_cast<char *>(drawn.data()),
                    static_cast<std::streamsize>(drawn.size() * sizeof(std::uint32_t)));
        const std::size_t apart = stream ? pixelsApart(picture, drawn) : picture.size();
        std::printf("fake_game: eye %d is %zu pixels apart from the pair run's\n", eye, apart);
        tellApart(picture, drawn);
        constexpr std::size_t kPerMost = 1000;  // at most one pixel in so many apart
        right = right && apart * kPerMost <= picture.size() && picture.front() == drawn.front();
    }
    return right;
}

// With the fake headset: each frame was handed over on a thread of the mod's, without a queue of its own on the game's;
// and in the vrwait run the headset was waited for beside that.
bool handOverWasRight(Mode mode) {
    const FakeCalls calls = headsetCalls();
    std::printf("fake_game: %d frames handed over on another thread, %d waits for the headset beside one\n",
                calls.handedOver, calls.waitsBeside);
    const bool beside = calls.waitsBeside * 2 > calls.handedOver;  // most of them
    return (calls.handedOver != 0) == hasOwnQueue(mode) && beside == (mode == Mode::vrWait);
}

// The checks made as the run went that did not say so themselves.
void sayWhatWasWrong(const Game &game) {
    if (!game.flatIsRight) {
        std::puts("fake_game: FAILED: without the headset the game's picture did not have the window's shape");
    }
    if (!game.connectionWasRight) {
        std::puts("fake_game: FAILED: a step of the headset's connection was not as it should be");
    }
    if (const int together = headsetCalls().together; together != 0) {
        std::printf("fake_game: FAILED: %d of the headset's calls ran beside another\n", together);
    }
}

// What the headset was shown, and the smoothing's pictures kept on the way, to look at.
void savePictures(const Game &game, const char *name) {
    if (!isFlat(game.mode)) {
        savePicture(name, shownPicture(0));
    }
    if (overFrames(game.mode)) {
        savePicture((std::string(name) + "_parked").c_str(), game.parked);
    }
    if (game.mode == Mode::taa) {
        savePicture((std::string(name) + "_slid").c_str(), game.slid);
    }
}

// Whether the headset's eyes saw what the run should show them. smoothed: the smoothing over frames runs here.
bool runsEyesAreRight(const Game &game, bool smoothed) {
    if (!game.eyesWereRight || !eyesAreRight(blueAt(game.frame - 1), game.mode)) {
        return false;
    }
    if (isPairRun(game.mode)) {
        const bool turns = !looksInMirrors(game.mode) || mirrorTurnsAreRight(game);
        return pairPicturesAreRight(game.mode) && turns;
    }
    return overFrames(game.mode) ? dlaaIsRight(game, smoothed) : picturesAreRight(game.mode);
}

// What the headset and the window showed and what the game's readers were given.
bool runWasRight(const Game &game, const char *logFile, bool dlssRuns) {
    const Mode mode = game.mode;
    if (!isFlat(mode)) {
        // The mod's own pass runs on every graphics card.
        if (!runsEyesAreRight(game, dlssRuns || mode == Mode::taa) || !interfaceIsRight()) {
            return false;
        }
        // With NGX's memory to search through, and in the vrcap run, the seat may be read later than while the camera
        // stands (logIsRight).
        if (!game.readWhileParked && !dlssRuns && mode != Mode::vrCap) {
            return false;
        }
    }
    return seatIsRight(mode) && bucketIsLeftAlone() && soundIsRight(mode) && game.flatIsRight && monitorIsRight(game) &&
           streamerIsRight(game) && menuWasRight(game, logFile) && performanceWasRight(game, logFile) &&
           headsetOutOfOrder() == 0 && game.connectionWasRight && headsetCalls().together == 0;
}

// The run's exit code where the vendor's smoothing cannot run, with the line of the mod's log that says why.
int skipped(const Vendor &vendor, const std::string &log) {
    const std::size_t why = log.find(vendor.notThere);
    const std::string reason = why == std::string::npos ? std::string("the mod's log does not say why")
                                                        : log.substr(why, log.find('\n', why) - why);
    std::printf("fake_game: skipped, %s cannot run here, and the eyes are as the game drew them; %s\n",
                std::string(vendor.name).c_str(), reason.c_str());
    return kSkipped;
}

// After the last frame: what the headset was shown, what the game's readers were given and what the mod logged. The
// run's exit code.
int judge(const Game &game, Mode mode, const char *name, const char *logFile) {
    const bool headset = !isFlat(mode);
    // In the dlaa and dlss runs, whether DLSS runs here is in the mod's log by now; in the fsr run whether FSR does.
    // (The vendor's library, of hundreds of megabytes, slows the mod's search for the seat alike: logIsRight.)
    const Vendor vendor = vendorOf(mode);
    const bool dlssRuns = overFrames(mode) && logText(logFile).find(vendor.ready) != std::string::npos;
    savePictures(game, name);
    if (headset && eyesByHand()) {
        return endByHand(game, logFile);
    }
    const bool shown = runWasRight(game, logFile, dlssRuns);
    sayWhatWasWrong(game);
    const bool handedOver = !headset || handOverWasRight(mode);
    close(game);
    const std::string log = logText(logFile);
    std::printf("%s", log.c_str());
    const bool right = shown && logIsRight(log, mode, dlssRuns) && clockWasRight(game, log) && capWasRight(game, log) &&
                       picturesWereRight(game, log) && playedWasRight(mode, logFile, log) &&
                       (!headset || (waitWasRight(game, log) && handedOver));
    if (right && overFrames(mode) && !dlssRuns && mode != Mode::taa) {
        return skipped(vendor, log);
    }
    std::puts(right ? "fake_game: ok" : "fake_game: FAILED");
    return right ? 0 : 1;
}

// The gpulost run, from the frame the fake headset is on: F4 switches the smoothing, from none to SMAA, and some frames
// later the graphics card is taken away between two frames. The run's exit code.
int playGpuLost(Game &game, const char *logFile) {
    constexpr int kSwitch = 230;
    constexpr int kLost = 260;
    constexpr unsigned kF4Place = 0x3E;  // set 1
    while (game.frame < kLost) {
        if (game.frame == kSwitch || game.frame == kSwitch + 2) {
            sendKey(game.window, VK_F4, kF4Place, false, game.frame == kSwitch);
        }
        for (SDL_Event event; SDL_PollEvent(&event);) {
        }
        if (!drawFrame(game)) {
            return fail("frame");
        }
    }
    Microsoft::WRL::ComPtr<ID3D12Device5> device;
    if (const auto queue = dtvr::gameQueue(game.device, SDL_GetVersion(), SDL_GetGPUDeviceDriver(game.device));
        !queue || FAILED(queue->GetDevice(IID_PPV_ARGS(&device)))) {
        close(game);
        std::puts("fake_game: skipped, Direct3D 12 cannot take the graphics card away here");
        return kSkipped;
    }
    device->RemoveDevice();
    const Uint64 lostAt = SDL_GetTicksNS();
    // The mod's thread is woken by the loss, whatever the game does: here nothing.
    constexpr std::string_view kSettings = "graphics card: as it was lost, the game was played ";
    constexpr Uint64 kMostWait = 2 * SDL_NS_PER_SECOND;
    while (logText(logFile).find(kSettings) == std::string::npos && SDL_GetTicksNS() - lostAt < kMostWait) {
        SDL_Delay(1);
    }
    std::printf("fake_game: the log had the loss %.1f ms after it\n",
                static_cast<double>(SDL_GetTicksNS() - lostAt) / SDL_NS_PER_MS);
    device.Reset();
    close(game);
    const std::string log = logText(logFile);
    std::printf("%s", log.c_str());
    // The eyes' 100 x 110 pixels at 81 % are 90 x 100; what every run has and what this one has, the smoothing by F4.
    const bool right =
        timesIn(log, "graphics card: ") == 3 && timesIn(log, "graphics card: lost: it was ") == 1 &&
        timesIn(log, std::string(kSettings) +
                         "in VR, each eye 90 x 100 pixels, with smoothing_vr = smaa, sharper_shadows_vr = on, "
                         "mirror_view_vr = 100, resolution = 81, eye_drawing = same_camera, own_headset_queue = on, "
                         "improved_mirrors = on, monitor_view = full, ") == 1 &&
        timesIn(log, "game: the game releases its graphics device") == 1 &&
        timesIn(log, "game: the game ends normally") == 1;
    std::puts(right ? "fake_game: ok" : "fake_game: FAILED: the log does not tell of the loss as it should");
    return right ? 0 : 1;
}

// What the fake headset and the mod read of a run in the environment, both in this process.
void setEnvironment(Mode mode) {
    if (hasClods(mode)) {
        SetEnvironmentVariableA("DTVR_FAKE_MIRRORED", "1");  // read by the fake headset, in this process
    }
    if (mode == Mode::vrPerf) {
        SetEnvironmentVariableA("DTVR_FAKE_DROPS", "1");  // read by the fake headset, in this process
    }
    if (mode == Mode::vrAdvice) {
        SetEnvironmentVariableA("DTVR_LEAST_PLAY_MS", "500");  // read by the mod
    }
    if (mode == Mode::vrClock || mode == Mode::vrWait || mode == Mode::vrAdvice) {
        SetEnvironmentVariableA("DTVR_FAKE_PACED", "1");
    }
    if (mode == Mode::vrClock || mode == Mode::vrWait || mode == Mode::late || mode == Mode::lost ||
        mode == Mode::switched) {
        SetEnvironmentVariableA("DTVR_FAKE_END_US", "1000");
    }
    if (mode == Mode::flatTaa || mode == Mode::switched) {
        SetEnvironmentVariableA("DTVR_PLAY", "flat");  // read by the mod
    }
    if (mode == Mode::late) {
        SetEnvironmentVariableA("DTVR_FAKE_AWAY", "1");
        SetEnvironmentVariableA("DTVR_FAKE_PLAIN", "1");
        SetEnvironmentVariableA("DTVR_FAKE_PUT_ON", "5");
        SetEnvironmentVariableA("DTVR_LOOK_EVERY_MS", kLookEveryMs);  // read by the mod
    } else if (mode == Mode::switched) {
        SetEnvironmentVariableA("DTVR_FAKE_PUT_ON", "5");
        SetEnvironmentVariableA("DTVR_LOOK_EVERY_MS", kLookEveryMs);
    } else if (mode == Mode::lost) {
        SetEnvironmentVariableA("DTVR_FAKE_PUT_ON", "130");
        SetEnvironmentVariableA("DTVR_LOOK_EVERY_MS", kLookEveryMs);
    } else if (mode == Mode::vrCap) {
        // The window's notice comes when the headset is off for two seconds, counted once the mod has found the game's
        // renderer, some 60 frames in. At 72 frames a second 200 frames missed it by 0.04 s on CI's machine.
        SetEnvironmentVariableA("DTVR_FAKE_PUT_ON", "240");
    } else if (isCanted(mode)) {
        SetEnvironmentVariableA("DTVR_FAKE_CANT", std::to_string(kCantDegrees).c_str());
    }
}

int play(Mode mode, const char *name, const char *logFile) {
    writeSettings(logFile, mode);
    writePlayed(logFile, mode);
    setEnvironment(mode);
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
    if (mode == Mode::gpuLost) {
        return playGpuLost(game, logFile);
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
    sayGrainWaits(game);
    return judge(game, mode, name, logFile);
}

}  // namespace

// NOLINTNEXTLINE(misc-const-correctness): the signature of main is fixed
int main(int argc, char **argv) {
    constexpr int kArguments = 3;
    try {
        const std::string_view name = argc == kArguments ? argv[1] : "";
        constexpr std::array<std::string_view, 33> kModes{
            "flat",        "vr",           "smooth",      "dlaa",       "dlss",       "taa",       "flattaa",
            "fsr",         "menu",         "vrmenu",      "perf",       "vrperf",     "vrclock",   "vrwait",
            "vradvice",    "pair",         "samecam",     "onerun",     "flatcap",    "vrcap",     "late",
            "lost",        "switch",       "canted",      "cantedrun",  "mirrorpair", "mirrorrun", "streamer",
            "streamerrun", "streamersmaa", "streamertaa", "vrpictures", "gpulost"};  // as Mode
        const auto mode = std::ranges::find(kModes, name);
        return mode != kModes.end() ? play(static_cast<Mode>(mode - kModes.begin()), argv[1], argv[2]) : 1;
    } catch (const std::exception &error) {
        std::printf("fake_game: FAILED %s\n", error.what());
        return 1;
    }
}
