// settings.h - what the player can choose, and the text of the file it is kept in: DirtTownAugmented.ini beside the
// mod, written by the launcher and by the mod.
#pragma once
#include <algorithm>
#include <array>
#include <charconv>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <optional>
#include <sstream>
#include <string>
#include <string_view>
#include <utility>
#include "common/keys.h"
#include "common/machine_values.h"
#include "common/play_mode.h"
#include "common/text_file.h"

namespace dtvr {

constexpr const char *kSettingsFile = "DirtTownAugmented.ini";

#ifdef NDEBUG
constexpr bool kDebugBuild = false;
#else
constexpr bool kDebugBuild = true;
#endif

// How the edges in each eye's picture are smoothed by the mod.
enum class Smoothing : std::uint8_t {
    off,   // as the game draws them, with its own FXAA from its Medium graphics settings
    smaa,  // SMAA 1x in each eye, in the place of the game's FXAA: three more passes over each picture
    // The mod's own smoothing over frames (TAA) in each eye, in the place of the game's FXAA: each picture is mixed
    // with the ones before it, which steadies edges that crawl and flicker while the head moves, as SMAA cannot. One
    // more pass over each picture, on every graphics card.
    taa,
    // NVIDIA's DLAA in each eye, in the place of the game's FXAA: DLSS at the picture's own size, which smooths over
    // frames and so steadies edges that crawl while the head moves. Only on an NVIDIA RTX graphics card; elsewhere
    // the eyes are shown as the game draws them.
    dlaa,
    // NVIDIA's DLSS in each eye: the game draws fewer pixels, two thirds of each side (Quality), 58 % (Balanced) or
    // half (Performance), and DLSS makes the picture of the full size of them, smoothed over frames as with DLAA.
    // Less work for the graphics card than the full size. Only on an NVIDIA RTX graphics card. The detail of the
    // game's textures is set for it once, as the game makes its samplers: with another choice at the start, the key
    // gets to DLSS with the textures a little softer.
    dlssQuality,
    dlssBalanced,
    dlssPerformance,
    // DLSS of the mod's own size, 0.77 of each side, NVIDIA's "Ultra Quality": sharper than Quality and its thin
    // things lost less, for less saved (product owner, 2026-12-21: "maybe a DLSS Ultra would work, at 0.75 or 0.8").
    dlssUltra,
    // AMD's FSR in each eye, on every graphics card: FSR 4 on an AMD one that has it (Radeon RX 6000 or newer), FSR
    // 3.1 on any other, both from AMD's one library (product owner, 2026-12-23: "ship with FSR3 as well to support all
    // GPU"). Native AA smooths at the picture's own size, as DLAA does; Quality, Balanced and Performance draw two
    // thirds, 59 % or half of each side, which FSR enlarges. Named as AMD asks.
    fsrNative,
    fsrQuality,
    fsrBalanced,
    fsrPerformance,
};

// What the game's window on the monitor shows while the headset is worn (for streamers).
enum class MonitorView : std::uint8_t {
    eye,       // the dominant eye, cut to the window's shape: one copy of the picture
    full,      // all of the dominant eye, in its own shape, with black bars beside it: the same one copy
    both,      // both eyes side by side, each in half the window's shape: two copies
    streamer,  // from the head, at the window's shape and size: one more run of the game's renderer in each frame
    none,      // nothing, black: a copy of one pixel
};

// The damping of the camera, as a tripod's fluid head has it (product owner, 2026-12-27): how long it trails behind,
// milliseconds. Of its turning and of the bumps of the ground, each on its own, in first and in third person, on foot
// and driving ("I think we should have first and third person settings for that. And maybe a walk and drive setting").
constexpr int kNoDamping = 0;  // the game's own
constexpr int kMostBumpDamping = 1500;
constexpr int kMostTurnDamping = 1000;  // a heavy tripod head's

constexpr double secondsOf(int milliseconds) {
    constexpr double kMilliseconds = 1000.0;  // in a second
    return static_cast<double>(milliseconds) / kMilliseconds;
}

// How the game's renderer draws both eyes (the Eye Drawing setting, VR only).
enum class EyeDrawing : std::uint8_t {
    twoRuns,     // the renderer once for each eye, from the eye's own place
    sameCamera,  // once for each eye, both from one camera between the eyes: the same shadows, culling and details
    oneRun,      // once for both, from that camera, each pass of the eye drawn again for the other right after it
};

// Whether the game draws fewer pixels with this choice, which DLSS enlarges.
constexpr bool isDlss(Smoothing smoothing) {
    return smoothing == Smoothing::dlssQuality || smoothing == Smoothing::dlssBalanced ||
           smoothing == Smoothing::dlssPerformance || smoothing == Smoothing::dlssUltra;
}

// Whether AMD's FSR smooths with this choice.
constexpr bool isFsr(Smoothing smoothing) {
    return smoothing == Smoothing::fsrNative || smoothing == Smoothing::fsrQuality ||
           smoothing == Smoothing::fsrBalanced || smoothing == Smoothing::fsrPerformance;
}

// Whether the game draws fewer pixels with this choice, which a vendor's smoothing over frames enlarges.
constexpr bool enlarges(Smoothing smoothing) {
    return isDlss(smoothing) || (isFsr(smoothing) && smoothing != Smoothing::fsrNative);
}

// Whether this choice smooths each picture over frames: the mod's TAA, or a vendor's library.
constexpr bool overFrames(Smoothing smoothing) {
    return smoothing == Smoothing::taa || smoothing == Smoothing::dlaa || isDlss(smoothing) || isFsr(smoothing);
}

// Whether the Streamer View can have this choice. Not the vendors': NVIDIA's and AMD's libraries hold some 500 MB for
// each size of picture, and are made for the eyes' alone.
constexpr bool smoothsStreamer(Smoothing smoothing) {
    return smoothing == Smoothing::off || smoothing == Smoothing::smaa || smoothing == Smoothing::taa;
}

// Which smoothings run here, as far as the mod knows when the key for it is pressed.
struct SmoothingWorks {
    bool taa = false;   // the mod's own pass was made
    bool dlss = false;  // NVIDIA's DLSS, and with it DLAA
    bool fsr = false;   // AMD's FSR
};

// Whether this choice runs where these do: off and SMAA always.
constexpr bool works(Smoothing smoothing, const SmoothingWorks &works) {
    if (smoothing == Smoothing::taa) {
        return works.taa;
    }
    if (smoothing == Smoothing::dlaa || isDlss(smoothing)) {
        return works.dlss;
    }
    return !isFsr(smoothing) || works.fsr;
}

// The order the key for the smoothing goes through the choices in: off, SMAA, the mod's TAA, DLAA and every DLSS
// from the sharpest (Ultra Quality) to the fastest (Performance), then AMD's FSR the same way, and back to off
// (product owner, 2026-12-22: F4 went to one DLSS; 2026-12-23: FSR after DLSS).
inline constexpr std::array<Smoothing, 13> kSmoothingRound{
    Smoothing::off,       Smoothing::smaa,        Smoothing::taa,          Smoothing::dlaa,
    Smoothing::dlssUltra, Smoothing::dlssQuality, Smoothing::dlssBalanced, Smoothing::dlssPerformance,
    Smoothing::fsrNative, Smoothing::fsrQuality,  Smoothing::fsrBalanced,  Smoothing::fsrPerformance,
    Smoothing::off};

// The smoothing the key for it switches to: the next in the round that runs here.
constexpr Smoothing nextSmoothing(Smoothing now, const SmoothingWorks &running) {
    const auto place = std::find(kSmoothingRound.begin(), kSmoothingRound.end() - 1, now);
    for (auto next = place + 1; next < kSmoothingRound.end(); ++next) {
        if (works(*next, running)) {
            return *next;
        }
    }
    return Smoothing::off;
}

// The width of a type of the game's outlines in the eyes: percent of the game's width on a monitor, the eye's taller
// view taken into account, in whole pixels, at least one (src/stereo/outline_choices.h). The mod hands the game a copy
// of its outline shader that draws them so (src/stereo/outline.hlsl), once, as the game makes its shaders.
constexpr int kLeastOutline = 0;     // none of that type
constexpr int kDefaultOutline = 80;  // in the headset: the outside tester's best (2026-12-21)
constexpr int kMostOutline = 100;    // the game's own, the default on the desktop

// How much wider than a flat mirror the machines' mirrors show: percent of how much wider the game's own do, as convex
// mirrors do (3 times outside a cab, 2 in one: its machine.mirror_wide and machine.cab_mirror_wide). 0 is flat, what
// the mod gave before 1.0.0: like looking through binoculars, in a headset test; and the game's own, 100, is "kinda
// the minimum" (the same test, after trying 0 to 200).
constexpr int kLeastMirrorView = 0;
constexpr int kGameMirrorView = 100;     // as wide as the game's own
constexpr int kDefaultMirrorView = 250;  // the product owner's own (2026-12-24)
constexpr int kMostMirrorView = 400;

// How many times as wide as a flat mirror to show one the game has this wide (1 is flat), for the player's percent of
// the game's widening.
inline float mirrorWidth(float gameWidth, int percent) {
    constexpr float kWhole = 100.0f;
    const float share = static_cast<float>(std::clamp(percent, kLeastMirrorView, kMostMirrorView)) / kWhole;
    return std::max(1.0f + (gameWidth - 1.0f) * share, 1.0f);
}

// The farthest the player can move the view in a cab, either way, in the settings file: farther than anything in it.
constexpr double kFarthestEyes = 5.0;  // metres

// How far the mod turns the machines' side mirrors outwards when the player has not turned them: the game's point too
// far in (product owner, 2026-12-22), from the eyes in its cabs; the one in the middle stays. The player's own turn of
// each mirror is added to it, either way, up to as far as the mod turns them (src/stereo/mirror_turn.h).
constexpr double kDefaultMirrorsOut = 10.0;  // degrees of the glass
constexpr double kFarthestMirrors = 60.0;    // degrees, in the settings file

// The Frame Rate Limit's bounds in the settings file, frames a second; the menu offers a list between them
// (src/settings_ui/settings_tabs.cpp).
constexpr int kLeastFrameRateLimit = 20;
constexpr int kMostFrameRateLimit = 1000;
// Its first choice, and the default: the refresh rate of the monitor the game's window is on
// (src/mod/monitor_rate.h). Not a number of frames, as 0 is no limit.
constexpr int kMonitorFrameRate = -1;

// The most frames a second for the player's choice, 0 for no limit. monitorHz: the refresh rate of the window's
// monitor, 0 when it is not known; none is made up then, nor from the 1 Hz some drivers say in its place.
constexpr int mostFrames(int frameRateLimit, int monitorHz) {
    if (frameRateLimit == kMonitorFrameRate) {
        return monitorHz >= kLeastFrameRateLimit ? monitorHz : 0;
    }
    return std::max(frameRateLimit, 0);
}

// What the player keeps for each mode, VR and the desktop: how the game looks and feels there (product owner,
// 2026-12-24: "two sets of settings, maybe two columns, one for VR and another for flat"). The settings' tabs show
// them in two columns, and the mod uses the ones of the mode played now (src/common/play_mode.h): taking the headset
// off switches to the desktop's at once. A setting of one mode only, or one the mod has once for both, is in Settings.
//
// The defaults, here and in Settings, are the product owner's own settings (2026-12-24): players do not start with
// everything switched on and then wonder why the frame rate is lower. What is heavy for the graphics card (the
// smoothing, the enhanced mirrors) is theirs to turn on. The ones here are VR's; kDesktopDefaults has the desktop's.
struct ModeSettings {
    bool firstPerson = true;   // on foot, and in a machine from the start
    bool levelHorizon = true;  // the view does not lean with the machine or the ground
    bool mouseLook = false;    // the mouse and the gamepad turn the view in a cab: in VR the head does
    bool hideDriver = true;    // in the view of the cab
    // In a cab, the mod's view, fixed above the driver's seat, which VR needs; off, the game's own cab camera, on the
    // driver's head, which sways with it and looks over the shoulder when the player looks back (test session 3: "fine
    // on a monitor"; product owner, 2026-12-24: "an option for VR as well, if you want to feel the terrible default cam
    // in VR"). The mod's other features of the cab are built on its view: Free Look in Cab, Hide Driver Body and the
    // camera offset do nothing with the game's. The mirrors' keys work with both.
    bool seatCamera = true;
    // The driver's seat bounces on its spring, as in the game, and the view of the cab with it, the mod's too, as the
    // driver sits on the part that bounces. Still in VR; the game's own way on the desktop. The game
    // reads it as it loads its machines, so the mode the game started in counts until it closes (mayHoldSeat).
    bool seatTravel = false;
    // The damping, milliseconds. Driving in first person the eyes stay in their place in the cab but for a few
    // centimetres (SoftRide), so its bumps are mostly the machine's tilt. Behind a machine the camera
    // turns with all its small steering, so its turning is damped the most. None on the desktop (product owner,
    // 2026-12-27): the mouse stays direct, and the game's cameras stay its own, by which its interface marks places.
    int footTurn = 50;   // first person
    int footBump = 150;  // at 500 the eyes are still 0.3 to 0.5 m up as a jump lands: it feels like floating
    int driveTurn = 50;
    int driveBump = 150;
    int footTurnBehind = 50;  // third person
    int footBumpBehind = 500;
    int driveTurnBehind = 300;
    int driveBumpBehind = 500;
    Smoothing smoothing = Smoothing::off;  // heavy for the graphics card, so the player's choice
    int mirrorView = kDefaultMirrorView;   // percent of the game's widening of its mirrors
    bool sharperShadows = false;           // the game's shadow maps at twice their size (src/stereo/shadow_atlas.h)
    // The widths of the types of the game's outlines: the black ink, the dark lines along the edges of things, for
    // everything else, around grade sticks (and the game's other things of kind 4), on machines and on the ground and
    // nature (src/stereo/outline_tags.h says which draws those are); the white edge of what the player is about to
    // use; the game's two coloured highlights.
    int outlineInk = kDefaultOutline;
    int outlineSticks = kLeastOutline;  // from 90 % they break up in the headset; none is clearest there
    int outlineMachines = kDefaultOutline;
    int outlineNature = kDefaultOutline;
    int outlineWhite = kDefaultOutline;
    int outlineColour = kDefaultOutline;
};

// On the desktop the game keeps its own cab camera, seat and outlines; the mouse looks around in the mod's camera.
constexpr ModeSettings kDesktopDefaults{.mouseLook = true,
                                        .seatCamera = false,
                                        .seatTravel = true,
                                        .footTurn = kNoDamping,
                                        .footBump = kNoDamping,
                                        .driveTurn = kNoDamping,
                                        .driveBump = kNoDamping,
                                        .footTurnBehind = kNoDamping,
                                        .footBumpBehind = kNoDamping,
                                        .driveTurnBehind = kNoDamping,
                                        .driveBumpBehind = kNoDamping,
                                        .outlineInk = kMostOutline,
                                        .outlineSticks = kMostOutline,
                                        .outlineMachines = kMostOutline,
                                        .outlineNature = kMostOutline,
                                        .outlineWhite = kMostOutline,
                                        .outlineColour = kMostOutline};

// One of the dampings: its name in the settings file, where it is kept, and the most of it.
struct DampingSetting {
    std::string_view name;
    int ModeSettings::*field = nullptr;
    int most = 0;
};

constexpr std::array<DampingSetting, 8> kDampings{{
    {.name = "turn_damping_first_person_on_foot", .field = &ModeSettings::footTurn, .most = kMostTurnDamping},
    {.name = "bump_damping_first_person_on_foot", .field = &ModeSettings::footBump, .most = kMostBumpDamping},
    {.name = "turn_damping_first_person_driving", .field = &ModeSettings::driveTurn, .most = kMostTurnDamping},
    {.name = "bump_damping_first_person_driving", .field = &ModeSettings::driveBump, .most = kMostBumpDamping},
    {.name = "turn_damping_third_person_on_foot", .field = &ModeSettings::footTurnBehind, .most = kMostTurnDamping},
    {.name = "bump_damping_third_person_on_foot", .field = &ModeSettings::footBumpBehind, .most = kMostBumpDamping},
    {.name = "turn_damping_third_person_driving", .field = &ModeSettings::driveTurnBehind, .most = kMostTurnDamping},
    {.name = "bump_damping_third_person_driving", .field = &ModeSettings::driveBumpBehind, .most = kMostBumpDamping},
}};

// The damping of the view played now, seconds.
struct Damping {
    double turn = 0.0;
    double bump = 0.0;
};

constexpr Damping firstPersonDamping(const ModeSettings &mode, bool drives) {
    return {.turn = secondsOf(drives ? mode.driveTurn : mode.footTurn),
            .bump = secondsOf(drives ? mode.driveBump : mode.footBump)};
}

constexpr Damping thirdPersonDamping(const ModeSettings &mode, bool drives) {
    return {.turn = secondsOf(drives ? mode.driveTurnBehind : mode.footTurnBehind),
            .bump = secondsOf(drives ? mode.driveBumpBehind : mode.footBumpBehind)};
}

struct Settings {
    PerMode<ModeSettings> modes{ModeSettings{}, kDesktopDefaults};
    // VR only, the rest of this block: percent of the pixels the headset asks for.
    int resolution = 100;
    // The log also tells where each frame's time goes and what the searches saw, at a small cost in every frame; for
    // finding out why, not for playing. On in debug builds.
    bool debug = kDebugBuild;
    // The mouse and the stick also tilt the view up and down in first person on foot, in VR; on the desktop they
    // always do, as there is no head to do it.
    bool lookUpOnFoot = false;
    // In VR the game's sound is heard from the player's eyes and turns with the head; off, from the game's own camera,
    // for loudspeakers that stand in the room. On the desktop always from the game's camera.
    bool soundFollowsHead = true;
    // In VR the game's own recenter, a tap of its Look behind (src/gamedata/look_behind_hook.h), recenters the headset
    // too; off, it only puts the view ahead. The mod's own Recenter View always does both, without the game's.
    bool recenterHeadsetWithGame = true;
    // On foot with the tow chain or a winch's hook in hand, the game does not offer to get into vehicles
    // (src/gamedata/nearby_hook.h). Off, as in the game; the same in VR and on the desktop.
    bool noGettingInWithChain = false;
    bool launcherStaysOpen = true;  // the launcher waits while the game runs, and comes back when it closes
    // The Advanced part of the Comfort and Graphics tabs is open, in the launcher and in the game's menu
    // (src/common/advanced_settings.h). Closed at first, so that a player sees only what they may want to change.
    bool showAdvanced = false;
    // The player's dominant eye: the game's window shows it, and aiming on foot comes from it. OpenXR cannot tell
    // it; most players' is the right one.
    bool rightEyeDominant = true;
    // What the lenses never show is not drawn in the headset's pictures, which saves the graphics card time; the
    // monitor shows it black.
    bool lensMask = true;
    MonitorView monitorView = MonitorView::eye;
    // How the Streamer View's edges are smoothed, apart from the headset's: off (the game's own FXAA), SMAA or the
    // mod's TAA (smoothsStreamer). TAA at first, as it alone steadies the edges that crawl in a video while the head
    // moves.
    Smoothing streamerSmoothing = Smoothing::taa;
    // Anisotropic filtering, 16 times, on the game's textures: sharp at a slant, as the ground ahead is. Set once as
    // the game makes its samplers; a little graphics card time.
    bool anisotropic = true;
    // The machines' mirrors as the mod makes them: convex, turned, drawn wider (src/stereo/mirror_turn.h). Heavy on the
    // graphics card, so the player's choice; off, the mirrors are as the game makes them and the mod costs nothing for
    // them. The game's own settings can turn its mirrors off altogether.
    bool improvedMirrors = false;
    // The performance view: the refresh rate against the frames a second, the late and dropped frames, the
    // processor's and the graphics card's times and a graph of the last seconds, at the top of the view
    // (src/menu/performance_view.h). Off, it costs nothing. One for both modes: it measures the mode played.
    bool performanceView = false;
    // Frame timing, to compare in the headset with the performance view (product owner, 2026-12-23):
    // switches in the Graphics tab, VR only (on the desktop they change nothing). The game's clock moves on by exactly
    // the headset's display step at each frame's start (src/mod/game_clock.h); on, as turning is more even with it
    // when frames are dropped (product owner, 2026-12-24).
    bool steadyClock = true;
    // The wait for the headset's next frame comes right after this frame is handed to it, instead of where the game
    // begins to draw the next one (xr::Headset::waitAhead).
    bool waitAtFrameEnd = true;
    // The Separate Headset Queue: the headset's session has a Direct3D 12 queue of the mod's own, not the game's
    // (src/xr/headset.h), and each frame is handed over on a thread of its own (src/xr/frame_thread.h). A switch, as it
    // was tried with SteamVR only (product owner, 2026-12-28).
    bool ownHeadsetQueue = true;
    // How the renderer draws both eyes: once for both by default, the least work for the processor
    // (src/stereo/eye_camera.h, pairCamera).
    EyeDrawing eyeDrawing = EyeDrawing::oneRun;
    // The desktop only: while the headset does not pace the game (on the desktop, or in VR with the headset off), the
    // most frames a second the game makes: kMonitorFrameRate, a number, or 0 for no limit (src/mod/frame_limiter.h).
    // The monitor's rate by default: the window never waits for the monitor (src/mod/sdl_hooks.cpp, presentMode), so
    // without a limit the game makes hundreds of frames a second that nobody sees, at the graphics card's full load,
    // and its picture glitches in its main menu at 355 of them (product owner, 2026-12-24).
    int frameRateLimit = kMonitorFrameRate;
    std::string language{};  // the launcher's, by its file in lang such as "fr"; empty: Windows' own language
    // The launcher's: the VR software that shows the game, by its OpenXR manifest's path; empty: Windows' default. The
    // launcher tells the game (planStart), the mod does not read it.
    std::string vrSoftware{};
    ModKeys keys{};  // the mod's keys
    // Where the player has moved the view in each cab, on foot and on the dirt bike. Kept apart for VR and the desktop
    // (product owner, 2026-12-27): on the monitor the view sits lower, to have the bike's handlebars in the picture.
    PerMode<MachineValues> eyes{MachineValues{"eyes_vr ", kFarthestEyes},
                                MachineValues{"eyes_desktop ", kFarthestEyes}};
    // How far the player has turned the mirrors of each kind of machine from the mod's, degrees of the glass: x
    // outwards, y up. Kept apart for VR and the desktop (product owner, 2026-12-23): a mirror is not seen from the same
    // place in a headset as on a monitor.
    PerMode<MachineValues> mirrors{MachineValues{"mirrors_vr ", kFarthestMirrors},
                                   MachineValues{"mirrors_desktop ", kFarthestMirrors}};
};

// Whether the mod may have to hold the driver's seat still in a game started so, and so hooks how the game reads its
// machines: flat, by the desktop's choice; else by either, as the game is on the desktop when no headset answers.
inline bool mayHoldSeat(const Settings &settings, bool flat) {
    return !settings.modes[PlayMode::desktop].seatTravel || (!flat && !settings.modes[PlayMode::vr].seatTravel);
}

constexpr int kLeastResolution = 40;  // percent
constexpr int kMostResolution = 150;

// One side of a picture that has this share of the pixels, for the side of the whole one. Even, as video hardware and
// half size images like it.
inline std::uint32_t sideAt(int percent, std::uint32_t side) {
    constexpr double kWhole = 100.0;
    const double exact = side * std::sqrt(std::clamp(percent, kLeastResolution, kMostResolution) / kWhole);
    return std::max(static_cast<std::uint32_t>(std::lround(exact * 0.5)) * 2U, 2U);
}

namespace settings_text {

constexpr std::string_view kLevelHorizon = "level_horizon";
constexpr std::string_view kSeatTravel = "seat_travel";
constexpr std::string_view kMouseLook = "mouse_look";
constexpr std::string_view kHideDriver = "hide_driver";
constexpr std::string_view kCabCamera = "cab_camera";  // "seat", the mod's, or "game"
constexpr std::string_view kSeat = "seat";
constexpr std::string_view kGame = "game";
constexpr std::string_view kLensMask = "lens_mask";
constexpr std::string_view kMonitorView = "monitor_view";
constexpr std::string_view kStreamerSmoothing = "streamer_smoothing";

// The widths of the types of outline; the ink's on everything else is the oldest.
constexpr std::string_view kOutlineInk = "outline_width";
constexpr std::string_view kOutlineSticks = "outline_sticks_width";
constexpr std::string_view kOutlineMachines = "outline_machines_width";
constexpr std::string_view kOutlineNature = "outline_nature_width";
constexpr std::string_view kOutlineWhite = "outline_white_width";
constexpr std::string_view kOutlineColour = "outline_colour_width";
// Before 1.0.0 the ink could be "off", which is its width of 0 (v0.4.0 also had "around" and "edge", gone); and
// for a few development builds of 1.0.0 the black ink could be left out around grade sticks, on machines and on the
// ground and nature: "off" there is that type's width of 0.
constexpr std::string_view kOldOutlineInk = "outline_ink";
constexpr std::string_view kOldOutlineSticks = "outline_sticks";
constexpr std::string_view kOldOutlineMachines = "outline_vehicles";
constexpr std::string_view kOldOutlineNature = "outline_nature";
constexpr std::string_view kAnisotropic = "anisotropic";
constexpr std::string_view kMirrorView = "mirror_view";
constexpr std::string_view kSharperShadows = "sharper_shadows";
constexpr std::string_view kImprovedMirrors = "improved_mirrors";
constexpr std::string_view kPerformanceView = "performance_view";
constexpr std::string_view kSteadyClock = "steady_game_clock";
constexpr std::string_view kWaitAtFrameEnd = "wait_at_frame_end";
constexpr std::string_view kOwnHeadsetQueue = "own_headset_queue";
constexpr std::string_view kEyeDrawing = "eye_drawing";
constexpr std::string_view kFrameRateLimit = "frame_rate_limit";
constexpr std::string_view kMonitorRate = "monitor";  // the limit is the monitor's refresh rate
constexpr std::string_view kNoLimit = "0";            // as "off", which is the one written: 1.0.0 reads 0 as 20
constexpr std::string_view kSmoothing = "smoothing";
constexpr std::string_view kSmaa = "smaa";
// Before 1.0.0 also the view of the edges SMAA found, with the debug setting; now read as SMAA.
constexpr std::string_view kOldEdges = "edges";
constexpr std::string_view kTaa = "taa";
constexpr std::string_view kDlaa = "dlaa";
constexpr std::string_view kDlssUltra = "dlss_ultra";
constexpr std::string_view kDlssQuality = "dlss_quality";
constexpr std::string_view kDlssBalanced = "dlss_balanced";
constexpr std::string_view kDlssPerformance = "dlss_performance";
constexpr std::string_view kFsrNative = "fsr_native";
constexpr std::string_view kFsrQuality = "fsr_quality";
constexpr std::string_view kFsrBalanced = "fsr_balanced";
constexpr std::string_view kFsrPerformance = "fsr_performance";
constexpr std::string_view kFirstPerson = "first_person";
constexpr std::string_view kResolution = "resolution";
constexpr std::string_view kDebug = "debug";
constexpr std::string_view kLookUpOnFoot = "look_up_on_foot";
constexpr std::string_view kSoundFollowsHead = "sound_follows_head";
constexpr std::string_view kRecenterHeadsetWithGame = "recenter_headset_with_game";
constexpr std::string_view kNoGettingInWithChain = "no_getting_in_with_chain";
constexpr std::string_view kLauncherStaysOpen = "launcher_stays_open";
constexpr std::string_view kShowAdvanced = "show_advanced";
constexpr std::string_view kDominantEye = "dominant_eye";
constexpr std::string_view kRight = "right";
constexpr std::string_view kLeft = "left";
constexpr std::string_view kLanguage = "language";
constexpr std::string_view kVrSoftware = "vr_software";
constexpr std::string_view kAuto = "auto";  // the language and the VR software: Windows' own
constexpr std::string_view kOn = "on";
constexpr std::string_view kOff = "off";
constexpr std::string_view kOlderPadRecenter = "pad_recenter";  // Recenter View's buttons, in an older file

inline std::string_view trimmed(std::string_view text) {
    constexpr std::string_view kBlank = " \t\r";
    const std::size_t begin = text.find_first_not_of(kBlank);
    return begin == std::string_view::npos ? std::string_view()
                                           : text.substr(begin, text.find_last_not_of(kBlank) - begin + 1);
}

inline void readSwitch(std::string_view value, bool &setting) {
    if (value == kOn || value == kOff) {
        setting = value == kOn;
    }
}

// One of the mod's key combos or gamepad buttons, by its name; a name the mod does not know keeps what it had.
inline void readModKey(std::string_view name, std::string_view value, ModKeys &keys) {
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto action = static_cast<KeyAction>(i);
        if (kKeyActionInfo.at(i).setting == name) {
            if (const std::optional<KeyCombo> combo = keyCombo(value)) {
                keys.set(action, *combo);
            }
        } else if (kKeyActionInfo.at(i).padSetting == name) {
            if (const std::optional<PadCombo> combo = padCombo(value)) {
                keys.set(action, *combo);
            }
        }
    }
    // The left stick alone was the default, written in every file without the player's choice: the game's own button to
    // look ahead in a cab, which recenters by itself now, and does something else on foot. Any other was theirs.
    constexpr PadCombo kOlderDefault{.held = {}, .button = {.number = pad::kLeftStick, .joystick = {}}};
    if (name == kOlderPadRecenter) {
        const std::optional<PadCombo> combo = padCombo(value);
        if (combo && *combo != kOlderDefault) {
            keys.set(KeyAction::recenter, *combo);
        }
    }
}

inline std::string modKeysText(const ModKeys &keys) {
    std::string text;
    for (std::size_t i = 0; i < kKeyActions; i++) {
        const auto action = static_cast<KeyAction>(i);
        text += std::string(kKeyActionInfo.at(i).setting) + " = " + comboText(keys.of(action)) + "\n" +
                std::string(kKeyActionInfo.at(i).padSetting) + " = " + padText(keys.padOf(action)) + "\n";
    }
    return text;
}

// Each way of smoothing, by its name in the settings file; the first name of each is the one written.
constexpr std::array<std::pair<std::string_view, Smoothing>, 13> kSmoothings{
    {{kOff, Smoothing::off},
     {kSmaa, Smoothing::smaa},
     {kOldEdges, Smoothing::smaa},
     {kTaa, Smoothing::taa},
     {kDlaa, Smoothing::dlaa},
     {kDlssUltra, Smoothing::dlssUltra},
     {kDlssQuality, Smoothing::dlssQuality},
     {kDlssBalanced, Smoothing::dlssBalanced},
     {kDlssPerformance, Smoothing::dlssPerformance},
     {kFsrNative, Smoothing::fsrNative},
     {kFsrQuality, Smoothing::fsrQuality},
     {kFsrBalanced, Smoothing::fsrBalanced},
     {kFsrPerformance, Smoothing::fsrPerformance}}};

// One of those names; anything else keeps what it had.
inline void readSmoothing(std::string_view value, Smoothing &setting) {
    for (const auto &[name, smoothing] : kSmoothings) {
        if (value == name) {
            setting = smoothing;
        }
    }
}

// The same for the Streamer View, which has fewer.
inline void readStreamerSmoothing(std::string_view value, Smoothing &setting) {
    Smoothing read = setting;
    readSmoothing(value, read);
    setting = smoothsStreamer(read) ? read : setting;
}

constexpr std::string_view smoothingText(Smoothing setting) {
    for (const auto &[name, smoothing] : kSmoothings) {
        if (setting == smoothing) {
            return name;
        }
    }
    return kOff;
}

// What the monitor shows, by its name in the file; anything else keeps what it had.
constexpr std::array<std::pair<std::string_view, MonitorView>, 5> kMonitorViews{{{"eye", MonitorView::eye},
                                                                                 {"full", MonitorView::full},
                                                                                 {"both", MonitorView::both},
                                                                                 {"streamer", MonitorView::streamer},
                                                                                 {"none", MonitorView::none}}};

inline void readMonitorView(std::string_view value, MonitorView &setting) {
    for (const auto &[name, view] : kMonitorViews) {
        if (value == name) {
            setting = view;
        }
    }
}

constexpr std::string_view monitorViewText(MonitorView setting) {
    for (const auto &[name, view] : kMonitorViews) {
        if (setting == view) {
            return name;
        }
    }
    return kMonitorViews.front().first;
}

// How the eyes are drawn, by its name in the file; anything else keeps what it had.
constexpr std::array<std::pair<std::string_view, EyeDrawing>, 3> kEyeDrawings{
    {{"two_runs", EyeDrawing::twoRuns}, {"same_camera", EyeDrawing::sameCamera}, {"one_run", EyeDrawing::oneRun}}};

inline void readEyeDrawing(std::string_view value, EyeDrawing &setting) {
    for (const auto &[name, drawing] : kEyeDrawings) {
        if (value == name) {
            setting = drawing;
        }
    }
}

constexpr std::string_view eyeDrawingText(EyeDrawing setting) {
    for (const auto &[name, drawing] : kEyeDrawings) {
        if (setting == drawing) {
            return name;
        }
    }
    return kEyeDrawings.front().first;
}

// A language file's name, such as "fr" or "pt-BR"; "auto" for Windows' own language.
inline void readLanguage(std::string_view value, std::string &setting) {
    constexpr std::size_t kLongest = 16;  // longer than any language's code
    const bool isCode = !value.empty() && value.size() <= kLongest && std::ranges::all_of(value, [](char letter) {
        return (letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z') || letter == '-';
    });
    if (value == kAuto) {
        setting.clear();
    } else if (isCode) {
        setting = value;
    }
}

// The path of an OpenXR runtime's manifest; "auto" for Windows' default. Whether it is installed is the launcher's to
// say.
inline void readVrSoftware(std::string_view value, std::string &setting) {
    constexpr std::size_t kLongest = 4096;  // bytes: longer than a path the launcher reads from the registry
    constexpr unsigned char kFirstPrintable = 0x20;
    const bool isPath = !value.empty() && value.size() <= kLongest && std::ranges::all_of(value, [](char letter) {
        return static_cast<unsigned char>(letter) >= kFirstPrintable;
    });
    if (value == kAuto) {
        setting.clear();
    } else if (isPath) {
        setting = value;
    }
}

inline void readNumber(std::string_view value, int least, int most, int &setting) {
    int number = 0;
    const auto [end, error] = std::from_chars(value.data(), value.data() + value.size(), number);
    if (error == std::errc() && end == value.data() + value.size()) {
        setting = std::clamp(number, least, most);
    }
}

// The Frame Rate Limit: "monitor", "off" or 0 for none, or frames a second within its bounds; anything else keeps what
// it had.
inline void readFrameRateLimit(std::string_view value, int &setting) {
    if (value == kMonitorRate) {
        setting = kMonitorFrameRate;
    } else if (value == kOff || value == kNoLimit) {
        setting = 0;
    } else {
        readNumber(value, kLeastFrameRateLimit, kMostFrameRateLimit, setting);
    }
}

inline std::string frameRateLimitText(int setting) {
    if (setting == kMonitorFrameRate) {
        return std::string(kMonitorRate);
    }
    return setting > 0 ? std::to_string(setting) : std::string(kOff);
}

// A setting of an earlier version about the black ink: read once the whole file is (olderOutlines). Whether the name
// was one of them.
inline bool isOldOutline(std::string_view name) {
    return name == kOldOutlineInk || name == kOldOutlineSticks || name == kOldOutlineMachines ||
           name == kOldOutlineNature;
}

// The outlines' settings. Whether the name was one of them.
inline bool readOutlines(std::string_view name, std::string_view value, ModeSettings &settings) {
    if (name == kOutlineInk) {
        readNumber(value, kLeastOutline, kMostOutline, settings.outlineInk);
    } else if (name == kOutlineSticks) {
        readNumber(value, kLeastOutline, kMostOutline, settings.outlineSticks);
    } else if (name == kOutlineMachines) {
        readNumber(value, kLeastOutline, kMostOutline, settings.outlineMachines);
    } else if (name == kOutlineNature) {
        readNumber(value, kLeastOutline, kMostOutline, settings.outlineNature);
    } else if (name == kOutlineWhite) {
        readNumber(value, kLeastOutline, kMostOutline, settings.outlineWhite);
    } else if (name == kOutlineColour) {
        readNumber(value, kLeastOutline, kMostOutline, settings.outlineColour);
    } else {
        return isOldOutline(name);
    }
    return true;
}

// The black ink of a file of an earlier version, read whole. Before the widths by type, the ink's one width,
// `outline_width`, was every type's: machines, the ground and nature, and grade sticks take it where the file has it.
// The boxes of 1.0.0's development builds left a type out with "off", its width of 0; and v0.4.0's `outline_ink = off`
// had no ink at all: every type's width is 0.
inline void olderOutlines(const std::string &text, ModeSettings &settings) {
    bool byType = false;
    bool oneWidth = false;
    std::array<bool, 3> leftOut{};  // grade sticks, machines, the ground and nature
    bool noInk = false;
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string_view name = trimmed(std::string_view(line).substr(0, equals));
        const bool off = trimmed(std::string_view(line).substr(equals + 1)) == kOff;
        byType = byType || name == kOutlineSticks || name == kOutlineMachines || name == kOutlineNature;
        oneWidth = oneWidth || name == kOutlineInk;
        noInk = noInk || (name == kOldOutlineInk && off);
        leftOut[0] = leftOut[0] || (name == kOldOutlineSticks && off);
        leftOut[1] = leftOut[1] || (name == kOldOutlineMachines && off);
        leftOut[2] = leftOut[2] || (name == kOldOutlineNature && off);
    }
    if (!byType) {
        const auto widthOf = [&settings, oneWidth](bool left, int byDefault) {
            return left ? 0 : oneWidth ? settings.outlineInk : byDefault;
        };
        settings.outlineSticks = widthOf(leftOut[0], settings.outlineSticks);
        settings.outlineMachines = widthOf(leftOut[1], settings.outlineMachines);
        settings.outlineNature = widthOf(leftOut[2], settings.outlineNature);
    }
    if (noInk) {
        settings.outlineInk = 0;
        settings.outlineSticks = 0;
        settings.outlineMachines = 0;
        settings.outlineNature = 0;
    }
}

// The settings of the eyes' picture. Whether the name was one of them.
inline bool readPicture(std::string_view name, std::string_view value, Settings &settings) {
    if (name == kLensMask) {
        readSwitch(value, settings.lensMask);
    } else if (name == kMonitorView) {
        readMonitorView(value, settings.monitorView);
    } else if (name == kStreamerSmoothing) {
        readStreamerSmoothing(value, settings.streamerSmoothing);
    } else if (name == kAnisotropic) {
        readSwitch(value, settings.anisotropic);
    } else if (name == kImprovedMirrors) {
        readSwitch(value, settings.improvedMirrors);
    } else if (name == kPerformanceView) {
        readSwitch(value, settings.performanceView);
    } else if (name == kSteadyClock) {
        readSwitch(value, settings.steadyClock);
    } else if (name == kWaitAtFrameEnd) {
        readSwitch(value, settings.waitAtFrameEnd);
    } else if (name == kOwnHeadsetQueue) {
        readSwitch(value, settings.ownHeadsetQueue);
    } else if (name == kEyeDrawing) {
        readEyeDrawing(value, settings.eyeDrawing);
    } else if (name == kFrameRateLimit) {
        readFrameRateLimit(value, settings.frameRateLimit);
    } else {
        return false;
    }
    return true;
}

// Whether the name was a damping's.
inline bool readDamping(std::string_view name, std::string_view value, ModeSettings &mode) {
    for (const DampingSetting &damping : kDampings) {
        if (name == damping.name) {
            readNumber(value, kNoDamping, damping.most, mode.*damping.field);
            return true;
        }
    }
    return false;
}

// One of the settings kept for each mode, by its name without the mode's ending. Whether the name was one of them.
inline bool readModeSetting(std::string_view name, std::string_view value, ModeSettings &mode) {
    if (name == kFirstPerson) {
        readSwitch(value, mode.firstPerson);
    } else if (name == kLevelHorizon) {
        readSwitch(value, mode.levelHorizon);
    } else if (name == kMouseLook) {
        readSwitch(value, mode.mouseLook);
    } else if (name == kHideDriver) {
        readSwitch(value, mode.hideDriver);
    } else if (name == kCabCamera) {
        mode.seatCamera = value == kSeat || (value != kGame && mode.seatCamera);
    } else if (name == kSeatTravel) {
        readSwitch(value, mode.seatTravel);
    } else if (name == kSmoothing) {
        readSmoothing(value, mode.smoothing);
    } else if (name == kMirrorView) {
        readNumber(value, kLeastMirrorView, kMostMirrorView, mode.mirrorView);
    } else if (name == kSharperShadows) {
        readSwitch(value, mode.sharperShadows);
    } else {
        return readOutlines(name, value, mode) || readDamping(name, value, mode);
    }
    return true;
}

// The ending of a mode's own line of a setting kept for each mode, VR's first: "smoothing_vr = taa".
constexpr std::array<std::string_view, kPlayModes> kModeEnds{"_vr", "_desktop"};

// The lines of the settings kept for each mode, each into its mode's. Read after the rest of the file, whose lines of
// those settings without a mode both modes took: a file from before the modes keeps its choices in both (2026-12-24).
inline void readModeLines(const std::string &text, Settings &settings) {
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string_view name = trimmed(std::string_view(line).substr(0, equals));
        const std::string_view value = trimmed(std::string_view(line).substr(equals + 1));
        for (std::size_t i = 0; i < kPlayModes; i++) {
            const std::string_view end = kModeEnds.at(i);
            if (name.ends_with(end)) {
                readModeSetting(name.substr(0, name.size() - end.size()), value,
                                settings.modes[static_cast<PlayMode>(i)]);
            }
        }
    }
}

// A mode's lines, each name with the mode's ending.
inline std::string modeText(const ModeSettings &mode, std::string_view end) {
    const auto line = [end](std::string_view name, const std::string &value) {
        return std::string(name) + std::string(end) + " = " + value + "\n";
    };
    const auto onOff = [](bool isOn) {
        return std::string(isOn ? kOn : kOff);
    };
    std::string dampings;
    for (const DampingSetting &damping : kDampings) {
        dampings += line(damping.name, std::to_string(mode.*damping.field));
    }
    return line(kFirstPerson, onOff(mode.firstPerson)) + line(kLevelHorizon, onOff(mode.levelHorizon)) +
           line(kMouseLook, onOff(mode.mouseLook)) + line(kHideDriver, onOff(mode.hideDriver)) +
           line(kCabCamera, std::string(mode.seatCamera ? kSeat : kGame)) + line(kSeatTravel, onOff(mode.seatTravel)) +
           dampings + line(kSmoothing, std::string(smoothingText(mode.smoothing))) +
           line(kMirrorView, std::to_string(mode.mirrorView)) + line(kSharperShadows, onOff(mode.sharperShadows)) +
           line(kOutlineInk, std::to_string(mode.outlineInk)) +
           line(kOutlineSticks, std::to_string(mode.outlineSticks)) +
           line(kOutlineMachines, std::to_string(mode.outlineMachines)) +
           line(kOutlineNature, std::to_string(mode.outlineNature)) +
           line(kOutlineWhite, std::to_string(mode.outlineWhite)) +
           line(kOutlineColour, std::to_string(mode.outlineColour));
}

// Before 1.0.0 a mirror had one turn for both modes: "mirrors truck_left = 1 2 0", and before 1.2.3 a view one place:
// "eyes truck = 0 0.1 0". Each mode takes it where it has none of its own yet, so that the player's mirrors and views
// stay where they were. Whether the name was one of these, which start with older.
constexpr std::string_view kOlderMirrors = "mirrors ";
constexpr std::string_view kOlderEyes = "eyes ";
constexpr std::string_view kBike = "dirtbike";

inline bool readOlder(std::string_view older, std::string_view name, std::string_view value,
                      PerMode<MachineValues> &values) {
    if (!name.starts_with(older)) {
        return false;
    }
    const std::string_view key = name.substr(older.size());
    if (older == kOlderEyes && key == kBike) {
        return true;  // from eyes that were elsewhere (WalkView::kRiderEyes): not a place the player chose any more
    }
    for (MachineValues &mode : values.all()) {
        if (!mode.has(key)) {
            mode.readValue(key, value);
        }
    }
    return true;
}

// A machine's line of either mode, or an older one of both. Whether the name was one.
inline bool readMachineValues(std::string_view name, std::string_view value, Settings &settings) {
    const auto readOwn = [&](PerMode<MachineValues> &values) {
        return values[PlayMode::vr].read(name, value) || values[PlayMode::desktop].read(name, value);
    };
    return readOwn(settings.eyes) || readOwn(settings.mirrors) || readOlder(kOlderEyes, name, value, settings.eyes) ||
           readOlder(kOlderMirrors, name, value, settings.mirrors);
}

// The switches that are VR's. Whether the name was one. The aim and the walk on foot follow the head always
// (product owner, 2026-12-23): an older file's aim_from_eye and walk_where_you_look lines are left out.
inline bool readCameraOptions(std::string_view name, std::string_view value, Settings &settings) {
    if (name == kLookUpOnFoot) {
        readSwitch(value, settings.lookUpOnFoot);
        return true;
    }
    if (name == kSoundFollowsHead) {
        readSwitch(value, settings.soundFollowsHead);
        return true;
    }
    if (name == kRecenterHeadsetWithGame) {
        readSwitch(value, settings.recenterHeadsetWithGame);
        return true;
    }
    return false;
}

}  // namespace settings_text

// Lines of "name = on", "name = off" or "name = 100". What is missing or cannot be read keeps its default.
inline Settings parseSettings(const std::string &text) {
    Settings settings;
    // A line of a setting kept for each mode, without a mode: both modes take it.
    const auto readBoth = [&settings](std::string_view name, std::string_view value) {
        const bool inVr = settings_text::readModeSetting(name, value, settings.modes[PlayMode::vr]);
        return settings_text::readModeSetting(name, value, settings.modes[PlayMode::desktop]) || inVr;
    };
    std::istringstream lines(text);
    for (std::string line; std::getline(lines, line);) {
        const std::size_t equals = line.find('=');
        if (equals == std::string::npos) {
            continue;
        }
        const std::string_view name = settings_text::trimmed(std::string_view(line).substr(0, equals));
        const std::string_view value = settings_text::trimmed(std::string_view(line).substr(equals + 1));
        if (settings_text::readMachineValues(name, value, settings) ||
            settings_text::readCameraOptions(name, value, settings) || readBoth(name, value)) {
            continue;
        }
        if (settings_text::readPicture(name, value, settings)) {
            continue;
        }
        if (name == settings_text::kResolution) {
            settings_text::readNumber(value, kLeastResolution, kMostResolution, settings.resolution);
        } else if (name == settings_text::kDebug) {
            settings_text::readSwitch(value, settings.debug);
        } else if (name == settings_text::kNoGettingInWithChain) {
            settings_text::readSwitch(value, settings.noGettingInWithChain);
        } else if (name == settings_text::kLauncherStaysOpen) {
            settings_text::readSwitch(value, settings.launcherStaysOpen);
        } else if (name == settings_text::kShowAdvanced) {
            settings_text::readSwitch(value, settings.showAdvanced);
        } else if (name == settings_text::kDominantEye &&
                   (value == settings_text::kRight || value == settings_text::kLeft)) {
            settings.rightEyeDominant = value == settings_text::kRight;
        } else if (name == settings_text::kLanguage) {
            settings_text::readLanguage(value, settings.language);
        } else if (name == settings_text::kVrSoftware) {
            settings_text::readVrSoftware(value, settings.vrSoftware);
        } else {
            settings_text::readModKey(name, value, settings.keys);
        }
    }
    for (ModeSettings &mode : settings.modes.all()) {
        settings_text::olderOutlines(text, mode);
    }
    settings_text::readModeLines(text, settings);
    return settings;
}

inline std::string formatSettings(const Settings &settings) {
    const auto line = [](std::string_view name, bool value) {
        return std::string(name) + " = " + std::string(value ? settings_text::kOn : settings_text::kOff) + "\n";
    };
    const auto text = [](std::string_view name, const std::string &value) {
        return std::string(name) + " = " + value + "\n";
    };
    return settings_text::modeText(settings.modes[PlayMode::vr], settings_text::kModeEnds.at(0)) +
           settings_text::modeText(settings.modes[PlayMode::desktop], settings_text::kModeEnds.at(1)) +
           text(settings_text::kResolution, std::to_string(settings.resolution)) +
           line(settings_text::kDebug, settings.debug) + line(settings_text::kLookUpOnFoot, settings.lookUpOnFoot) +
           line(settings_text::kSoundFollowsHead, settings.soundFollowsHead) +
           line(settings_text::kRecenterHeadsetWithGame, settings.recenterHeadsetWithGame) +
           line(settings_text::kNoGettingInWithChain, settings.noGettingInWithChain) +
           line(settings_text::kLauncherStaysOpen, settings.launcherStaysOpen) +
           line(settings_text::kShowAdvanced, settings.showAdvanced) +
           line(settings_text::kLensMask, settings.lensMask) + line(settings_text::kAnisotropic, settings.anisotropic) +
           line(settings_text::kImprovedMirrors, settings.improvedMirrors) +
           text(settings_text::kMonitorView, std::string(settings_text::monitorViewText(settings.monitorView))) +
           text(settings_text::kStreamerSmoothing,
                std::string(settings_text::smoothingText(settings.streamerSmoothing))) +
           line(settings_text::kPerformanceView, settings.performanceView) +
           line(settings_text::kSteadyClock, settings.steadyClock) +
           line(settings_text::kWaitAtFrameEnd, settings.waitAtFrameEnd) +
           line(settings_text::kOwnHeadsetQueue, settings.ownHeadsetQueue) +
           text(settings_text::kEyeDrawing, std::string(settings_text::eyeDrawingText(settings.eyeDrawing))) +
           text(settings_text::kFrameRateLimit, settings_text::frameRateLimitText(settings.frameRateLimit)) +
           text(settings_text::kDominantEye,
                std::string(settings.rightEyeDominant ? settings_text::kRight : settings_text::kLeft)) +
           text(settings_text::kLanguage,
                settings.language.empty() ? std::string(settings_text::kAuto) : settings.language) +
           text(settings_text::kVrSoftware,
                settings.vrSoftware.empty() ? std::string(settings_text::kAuto) : settings.vrSoftware) +
           settings_text::modKeysText(settings.keys) + settings.eyes[PlayMode::vr].text() +
           settings.eyes[PlayMode::desktop].text() + settings.mirrors[PlayMode::vr].text() +
           settings.mirrors[PlayMode::desktop].text();
}

// The defaults when there is no file yet.
inline Settings loadSettings(const std::filesystem::path &file) {
    return parseSettings(readText(file).value_or(std::string()));
}

// Whether the file could be written.
inline bool saveSettings(const std::filesystem::path &file, const Settings &settings) {
    std::ofstream stream(file, std::ios::binary);
    stream << formatSettings(settings);
    stream.close();
    return !stream.fail();
}

}  // namespace dtvr
