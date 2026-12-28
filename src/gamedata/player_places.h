// player_places.h - where the game's world keeps what the player controls, found in the game's own code.
// The game asks whether the player walks with a short function that reads these places; its code, with the places left
// out, stays the same when an update moves them (build 27366926 and the staging build 27489676 differ only there). The
// idea is dirttown-vr-mod's, which keeps the places in a table for each build.
#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <string_view>
#include "gamedata/named_reader.h"

namespace dtvr::gamedata {

// Bytes from the start of the game's world, the object the game's renderer is given.
struct PlayerPlaces {
    std::size_t controls = 0;  // int32: what the player controls; kControlsMachine for a machine
    std::size_t index = 0;     // int32: which one, in the machine list
    std::size_t machines = 0;  // the machine list: a pointer to the first machine pointer, then the next 8 bytes:
    bool counted = false;      // their count (build 27535554 on), or else one past the last pointer (before)
};

// The name of the player's own figure on foot: a machine to the game, as the dozer is.
constexpr std::string_view kWalkerName = "walker";

// The value at controls when the player controls a machine. A walker is a machine to the game.
constexpr int kControlsMachine = 2;

// Nothing when the function is not found, or found more than once.
std::optional<PlayerPlaces> findPlayerPlaces(const Program &program);

// Where the world keeps the game's view, as bytes from its start: an int32, the player's machine index plus one in its
// cab view, 0 in the chase view. Found in the code that gets the player into a machine, which loads it, takes one off
// and jumps when below zero; that load is the only one so, with its place this little after controls (0x10 in build
// 27366926, found by watching the memory while the player pressed C: docs/game-memory.md). Nothing when the loads
// found differ or there is none.
std::optional<std::size_t> findViewPlace(const Program &program, std::size_t controls);
constexpr std::size_t kMostViewAfterControls = 0x40;

// The game's own record of its view, in the world: the place above is a copy of it, made each frame. The game shows its
// cab view when the record's kind is kCabKind, its byte at kTargetAt is 1 and its byte at kUnlessAt is 0; its key sets
// the kind (0 for the chase view). Found in the play screen's code that makes the copy: `cmp byte [r + record + 0x25],
// 0; jne; mov r32, [r + record + 8]; add r32, 1` (build 27366926: record 0x34a00, at 0x910da0; docs/game-memory.md).
// Nothing when that code is not found once.
std::optional<std::size_t> findViewRecord(const Program &program);

struct ViewRecord {
    static constexpr std::size_t kTargetAt = 4;     // byte
    static constexpr std::size_t kIndexAt = 8;      // int32: the machine viewed, in the machine list
    static constexpr std::size_t kUnlessAt = 0x25;  // byte
    static constexpr std::int32_t kCabKind = 1;     // int32 at the record's start

    // How the game worked out its camera behind the player in this frame (docs/game-memory.md, "The camera behind the
    // player"), read by src/gamedata/view_record.cpp. The sums are checked against the camera in each frame
    // (isCameraOf in src/common/chase_math.h).
    static constexpr std::size_t kLookUpAt = 0x18;      // float, radians: tilt past the lowest elevation
    static constexpr std::size_t kPivotAt = 0x280;      // doubles, the world: the point the camera turns around
    static constexpr std::size_t kLookAtAt = 0x2a0;     // doubles, the world: the point it looks at
    static constexpr std::size_t kYawAt = 0x2c0;        // float, radians
    static constexpr std::size_t kElevationAt = 0x2c4;  // float, radians
    static constexpr std::size_t kDistanceAt = 0x2c8;   // float, metres
    static constexpr std::size_t kRaiseAt = 0x2cc;      // float, metres
    static constexpr std::size_t kBytes = 0x2d0;        // to the end of the last of them
};

// The game's list of what it draws, in the world: a pointer to its first entry and their count, each kDrawEntryBytes,
// rebuilt each frame. The player's figure is one of them: its axes, as three times four floats, at the entry's start,
// its place, as three doubles, at kDrawPlaceAt (docs/game-memory.md, "The draw list").
struct DrawListPlaces {
    std::size_t list = 0;   // a pointer to the first entry
    std::size_t count = 0;  // int64: how many there are
};

constexpr std::size_t kDrawEntryBytes = 0x120;
constexpr std::size_t kDrawPlaceAt = 0x40;

// Found in the game's F8 dump, which loads both and works out the list's size: `mov rdx, [r + count]; mov rax, [r +
// list]; lea rdx, [rdx + rdx * 8]; shl rdx, 5`, nine times 32 bytes an entry (build 27535554: list 0x16cb0, count
// 0x16cb8, at 0x116907b). Nothing when that code is not found once.
std::optional<DrawListPlaces> findDrawList(const Program &program);

// The game's functions that make a step of its world, 60 a second, and the one that works out what is drawn for a
// moment between the last two steps, as places in its code. The game makes a step in two parts: the first ends by
// marking the step as begun, the second, at the latest right before the next step's first, takes the mark away and
// counts the step. Each is `f(world *)`: it takes the world in rcx and nothing else, and its callers use no result
// (docs/game-memory.md, "The world's steps").
struct StepFunctions {
    std::size_t first = 0;               // the first part: moves the world on and hands the ground to the graphics card
    std::size_t second = 0;              // the second part: reads the ground back and counts the step
    std::optional<std::size_t> between;  // for each frame drawn; nothing when not found
    std::size_t begun = 0;  // in the world, bytes from its start: a byte, 1 while a step is begun and not ended
};

// The second part is the function that begins by reading the mark of a step begun: `movzx eax, byte [rcx + begun];
// mov r12, rcx; mov [rsp + ..], al; test al, al; jne` (build 27535554: 0x17588, at 0x11ae464). The first part is the
// one that begins by calling it and sets that mark further on, the one place that does: `mov byte [r + begun], 1`
// (build 27535554: 0x11b3e80 and 0x11ae400). The one between is called by the play screen right after it stores the
// moment: `mov rax, [rip + ..]; mov rcx, the world; vmovss [rax], xmm0; call` (0xe85e30, called at 0x973f38). Nothing
// when the first two are not each found once.
std::optional<StepFunctions> findStepFunctions(const Program &program);

// The game's table of the figures it draws, in the world, made again with the draw list: for each figure, the walker's
// number and the number of its entry in the draw list. The player's figure is the one whose walker is the player's
// (docs/game-memory.md, "The draw list").
struct FigurePlaces {
    std::size_t table = 0;   // a pointer to the first record, kFigureRecordBytes each; their count, an int64, 8 after
    std::size_t player = 0;  // int32: the player's walker number
};

constexpr std::size_t kFigureRecordBytes = 0x20;
constexpr std::size_t kFigureWalkerAt = 0;  // int64
constexpr std::size_t kFigureEntryAt = 8;   // int64: the figure's entry in the draw list

// The table is found where the game adds a figure to it: `mov rax, [r + count]; cmp rax, [r + room]; je; mov rdx, rax;
// shl rdx, 5; add rdx, [r + table]; mov [rdx], the walker`, then the record's other three stores (build 27535554: table
// 0x17090, at 0xeab937). The player's walker where the game looks it up among the walkers, `movsxd r, [b + player]; add
// r, [b + walkers]; cmp`, in many places that must agree (0x15c14).
// Nothing when either is not found as expected.
std::optional<FigurePlaces> findFigures(const Program &program);

// The game's table of its dirt bikes and snowmobiles, in the world, made again with the draw list: for each, which
// entry of the draw list is the rider on it, and which machine it is. The game puts the rider's frame into that entry
// in each frame it draws, worked out with the bike's own parts, so the two are never out of step.
struct RidePlaces {
    std::size_t table = 0;  // a pointer to the first record, kRideRecordBytes each; their count, an int64, 8 after
};

constexpr std::size_t kRideRecordBytes = 0x50;
constexpr std::size_t kRideRiderAt = 0x10;    // int64: the rider's entry in the draw list, -1 without a rider
constexpr std::size_t kRideMachineAt = 0x18;  // int64: in the machine list

// Found where the game notes a rider's entry: `mov rdx, [r + draw count]; mov rax, [r + table]`, then `mov [rax + r +
// 0x10], rdx; cmp rdx, [r + draw room]`, and where it goes through the table before it draws, which has the count too:
// `cmp r, [r + count]; jae; mov rdx, r; mov rcx, the world; mov r, [r + table]; call` (build 27535554: table 0x17048,
// at 0xeac510 and 0xe867f1; docs/game-memory.md, "The rider"). Nothing when the first is not found once, or the second
// is not there for the same table.
std::optional<RidePlaces> findRides(const Program &program, const DrawListPlaces &list);

// The rider's entry in the draw list on that machine of the machine list, in the table's records, as int64s; nothing
// without a rider, or when the machine is no dirt bike or snowmobile.
std::optional<std::int64_t> riderEntryIn(std::span<const std::int64_t> records, std::int32_t machine);

// Whether that machine is a dirt bike or a snowmobile: it has a record in the table, with a rider or without.
bool isRideIn(std::span<const std::int64_t> records, std::int32_t machine);

// The game's function that sets the ray its tools on foot aim along, as bytes from the program's start:
// `void f(world *, const double origin[4], const float direction[4])`, the origin in the world in metres, the direction
// of any length. The play screen calls it in each frame the player walks, with its camera's place and direction; it
// keeps the ray in the world and works out at once what the ray meets, which every tool then uses. Found by its
// beginning, which reads the direction through r8, copies the origin from rdx into the world and stores whether the
// direction has a length, right before it (build 27535554: at 0xd26380, the ray's flag at world + 0x249d8;
// docs/game-memory.md, "The aim on foot"). Nothing when that code is not found once.
std::optional<std::size_t> findAimSetter(const Program &program);

// What the game works the aim out with, once the ray is set: `Record *f(Record *out, const world *)`, a function that
// reads the ray in the world and changes nothing there. For the spray can it looks for machines and trees along
// the ray as well as for the ground and rocks, as far as the spray reaches; for every other tool for the ground and
// rocks only, and where these are out of reach it gives the ground below the ray's farthest point in reach. The chain
// is used on what the player looks at, within a reach of its own (build 27535554: the function at 0xd258d0, called at
// 0xd26405; docs/game-memory.md, "What the ray meets").
struct AimWorkPlaces {
    std::size_t function = 0;  // as bytes from the program's start
    // Bytes from the start of the game's world:
    std::size_t tool = 0;        // int32: the tool in the player's hand on foot (src/common/aim_spot.h)
    std::size_t sprayReach = 0;  // float: how far the spray can reaches, metres
    std::size_t chainReach = 0;  // float: how far the player reaches with the chain (the setting `chain.reach`), metres
};

// The aim's record, as far as the mod reads it, and all its bytes.
constexpr std::size_t kAimRecordBytes = 0xB4;
constexpr std::size_t kAimRecordPointAt = 0x20;  // four doubles; the byte at 0 says whether there is a point

// Found by the call in the function that sets the ray (setter, from findAimSetter), then in the function called: where
// it compares the tool with the spray can's, and the load of the spray's reach. The chain's reach is found where its
// code compares a distance with it, and by the angle the chain's targets are looked for in, a setting of the same
// block. Nothing when one of them is not found as expected.
std::optional<AimWorkPlaces> findAimWork(const Program &program, std::size_t setter);

// How the game reads what the player pushes to walk. Its play screen, in each frame the player is on foot, asks one
// function for two controls, `float f(bindings *, uint8 control, uint8 layer, more *)`: how far ahead and how far to
// the right, 1 for all the way; then it takes the sine and cosine of its camera's yaw and makes the walk's direction
// in the world of them: ahead times (sin, -cos) plus right times (cos, sin), in x and z. That direction goes into the
// tick's inputs, which steer the walker (build 27535554: the reader at 0x10b90, called at 0x97ac2d and 0x97ac44 with
// controls 0x10 and 0x11, the yaw at world + 0x35ce0; docs/game-memory.md, "The walk on foot").
struct WalkControls {
    std::size_t reader = 0;  // the function, as bytes from the program's start
    std::uint8_t ahead = 0;  // the control's number
    std::uint8_t right = 0;
};

// Found by the play screen's code that reads the two and loads the yaw. Nothing when that code is not found once, the
// two calls go to different functions or outside the code, or the two controls are one.
std::optional<WalkControls> findWalkControls(const Program &program);

// The game's spot of the drill: a round spot its renderer draws in the world where the drill would be set up. The
// renderer asks one function for it in each run, `bool f(world *, double point[4], bool *good)`: whether there is a
// spot, where (the world, metres) and whether the drill can be set up there (white) or not (the colour of
// `drill_bad`). The function gives one only with the drill in the hand; the renderer then draws it with the radius it
// reads from the world right after (the game's setting `drill_dot`, metres, kept as wide to the eye from
// `drill_dot_far` on). Build 27535554: the function at 0xdc1ce0, called at 0xcbce82; docs/game-memory.md, "The
// drill's spot".
struct AimSpotPlaces {
    std::size_t function = 0;  // as bytes from the program's start
    // Bytes from the start of the game's world:
    std::size_t tool = 0;   // int32: the tool in the player's hand on foot (src/common/aim_spot.h)
    std::size_t aimed = 0;  // byte: the ray the tools aim along meets something within the player's reach
    std::size_t point = 0;  // four doubles: where, x, y, z in the world in metres, and one more
    std::size_t size = 0;   // float: the spot's radius, metres
};

// Found by the renderer's code that calls the function and works out the radius, then in the function itself: its
// beginning, its check of the tool for the drill, and where it gives the aim's point when the drill has no place.
// Nothing when the renderer's code is not found once, the call goes outside the code, or the function is not as
// expected.
std::optional<AimSpotPlaces> findAimSpot(const Program &program);

// The game's function that works out the matrix of one of its shadow maps, from the map's middle and width (build
// 27535554: 0xc63de0, called three times by the renderer; docs/game-memory.md, "The sun's shadow maps"), as bytes from
// the program's start. Found by its beginning, down to where it reads its arguments. Nothing when it is not found once.
std::optional<std::size_t> findShadowMatrix(const Program &program);

// The function that works out the camera of a machine's mirror (src/gamedata/mirror_hook.h), from the start of the
// program. Nothing when its beginning is not there, or more than once: another build of the game.
std::optional<std::size_t> findMirrorCamera(const Program &program);

// The functions that draw the machines' mirrors and that select the machines' parts a camera sees
// (src/gamedata/mirror_draw_hook.h), from the start of the program.
struct MirrorDrawPlaces {
    std::size_t draw = 0;
    std::size_t select = 0;
};

// The first by its beginning, the second by the renderer's call of it for the mirrors, with its arguments. Nothing when
// one of them is not as expected, with the places of the mirrors' list in the renderer, or is there more than once:
// another build of the game.
std::optional<MirrorDrawPlaces> findMirrorDraws(const Program &program);

// The game's digital action dispatcher and player.camera number, found together at startup.
struct ChangeView {
    std::size_t dispatch = 0;
    std::uint8_t action = 0;
};

std::optional<ChangeView> findChangeView(const Program &program);

// What the game's play screen keeps in its own stack frame, not in the world: the function runs as long as the player
// is on a site, and its local variables are the state of the play. Its action wheel, the circular menu of the key
// "Action wheel", is one of them: an object whose first byte is 1 while the wheel is open. The mouse and the right
// stick then move on the wheel, and the game gives its camera none of them (build 27535554: the play screen at
// 0x969d30, the wheel at its stack pointer + 0x20b0; docs/game-memory.md, "The action wheel").
struct PlayScreenPlaces {
    std::size_t code = 0;   // a place in the play screen's code, as bytes from the program's start
    std::size_t wheel = 0;  // byte: the wheel is open, as bytes from the play screen's stack pointer
};

// Found where the play screen names what the player is in for the game's F8 dump: `lea rdx, "play"; cmp byte [rsp +
// wheel], 0; lea rax, "wheel"; cmovne rdx, rax`. The two texts are the check: code of that shape with other texts is
// elsewhere. Nothing when it is not found once.
std::optional<PlayScreenPlaces> findActionWheel(const Program &program);

// The kind of machine, from its name: "large_loader_2" is a "large_loader", as the game's F8 dump says; the game cuts
// a last "_" and the digits after it.
std::string_view machineClass(std::string_view name);

// Whether a text read from the game looks like a machine's name: 1 to 63 small letters, digits and "_".
bool looksLikeName(std::string_view name);

}  // namespace dtvr::gamedata
