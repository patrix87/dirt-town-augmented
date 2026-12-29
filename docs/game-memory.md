# The game's memory

What the mod reads from Dirt Town's memory, how each place was found, and how to find it again when a game update
moves it. The mod never uses a fixed address: it finds each place at start in the shape of the game's code, so most
updates need nothing. When an update changes that code, the mod says so once in its log and goes back to what it did
before it read the game's memory: guesses from the camera and the figures; this page is the checklist to bring it back.

## Tools

`tools/game_memory.py` reads the game's exe (Steam's, or another with `--exe`). Addresses are relative to the exe's
start (RVAs), as in the mod's log.

```text
python tools/game_memory.py strings "Switch between chase and cab view"   # texts, and where they are
python tools/game_memory.py refs 0x1cd89b8                                # the code that uses an address
python tools/game_memory.py disasm 0xcb9f80                               # the function around an address
python tools/game_memory.py find "83 B9 ?? ?? ?? ?? 02 74 ??"             # a byte pattern in the code
```

The game's own texts are the anchors: messages, setting names and key names change less than code. Its key table
holds pointers, not code, so a key's text has no `refs`; look for its address stored as a pointer instead (in build
27366926 the keys are entries of 0x68 bytes from about `0x1c40000`: a name such as `player.camera`, a title, a text and
a group).

`tools/memory_watch.py` finds a value the code does not show: with the game running with the mod, it speaks the
steps, watches the key the player presses again and again, and compares pictures of the game's world, the player's
machine and the objects they point to. A place that takes two values in turn, once at each press, is a candidate; then
`refs` and `disasm` find the code that writes it, for a pattern. The mod's log gives the addresses it starts from:
the player's machine and the world (`the player controls ...`), and where the walker and the seat are read.

`tools/write_watch.py` then finds the code that changes it: it attaches to the game as a debugger, has the processor
watch the place (a debug register in every thread), and records each instruction that writes it, with the return
addresses on the stack, while the player presses the key. The game only stops for a moment at each write.

Keep the old exe before a game update (Steam's `steamapps/common/Dirt Town/dirttown.exe`, with its build from
`steamapps/appmanifest_5275590.acf`): comparing the same function in both builds shows what moved.

## What the mod reads

### The player's machine

`src/gamedata/player_places.cpp` finds, `src/gamedata/player_machine.cpp` reads. The game's world is the object its
renderer is given (`RenderCall::world`). In it:

| Place in the world | Build 27366926 | What |
| --- | --- | --- |
| controls | `0x154f0` | int32: what the player controls; 2 is a machine (a walker is a machine to the game) |
| index | `0x154ec` | int32: the player's machine, in the list below |
| machines | `0x15110` | the list of machines: pointers, begin and end at +8 |

Each machine has its name at +8 (a pointer to letters) and +16 (their count): `walker`, `dozer`, `excavator`,
`large_loader_2`. The kind is the name without its number. The name's places come from the game's F8 dump
(`class %.*s\nseated %d...`), which prints them.

How it was found: the game's check whether the player walks (`0xcb9f80`, 89 bytes, in build 27366926) reads all
three. Its start, `83 B9 [controls] 02 74 [jump]`, jumps to `8B 81 [index] 85 C0 78 ?? 4C 8B 81 [machines] 48 8B 91
[machines + 8]`; that pair is in the code once. In dirttown-vr-mod's staging build 27489676 the places are `0x1589c`
(index) and `0x154a0` (machines), and the same pattern finds them.

Build 27535554 (2026-12-20) moved them (controls `0x15b60`, index `0x15b5c`) and changed the list to a pointer and a
count (`0x15760`, `0x15768`): the check's second half became `8B 81 [index] 85 C0 78 ?? 48 3B 81 [count] 73 ?? 48 8B 91
[machines]`. The mod knows both shapes. The view (`0x15b70`) and its record (`0x35800`) were found again unchanged.

To find it again: `disasm` the old build's check, `find` its first bytes with the places as `??`, and follow the jump.
`tests/gamedata_test.cpp` holds the check's real bytes.

### The game's view

`findViewPlace` in `src/gamedata/player_places.cpp` finds it, `src/gamedata/player_machine.cpp` reads it: an int32 in
the world, `0x15500` in build 27366926, 0x10 after controls. It holds the player's machine index plus one in the cab
view, and 0 in the chase view; the mod reads it only in a machine, and stops when it holds anything else.

How it was found: `tools/memory_watch.py` while a player pressed C six times in a large loader (index 1): the
place took 2 and 0 in turn, once at each press, and nothing else in the world did. `find "?? ?? 00 55 01 00"` then
showed what reads and writes it (31 places); the code that gets the player into a machine loads it, takes one off and
jumps when below zero (`8B 96 [view] 83 EA 01 0F 88`, at `0x1047694`), and no other load of that shape has a place so
near controls. Written by the replay code (`0x975fc0`) and set to 0 on getting in (`0x104bd34`), read by the renderer.

That place is a copy: `tools/write_watch.py` caught two writes of it in every frame, by the play screen (`0x91013c`) and
by a function of the view (`0x8e75f9`). Both copy it from the game's own record of the view, also in the world, at
`+0x34a00` in build 27366926: an int32 kind (1 for the cab view, 0 for the chase view), a byte that is 1 for a machine
(`+0x34a04`), the machine's index (`+0x34a08`, int32) and a byte that must be 0 (`+0x34a25`). The copy is the index plus
one when the kind and the byte are 1 and that last byte is 0, else 0 (`cmp byte ptr [r12 + 0x34a25], 0; mov eax, [r12 +
0x34a08]; add eax, 1`, at `0x910da0`).

The mod sets the record's kind to 1 for the cab view instead of pressing the game's key (`findViewRecord` in
`src/gamedata/player_places.cpp`, `PlayerMachine::showCab`): only when the record holds the player's machine, its byte
at +4 is 1 and the one at +0x25 is 0, as in the test where that write gave the cab view at once, with nothing amiss.
A watch of writes to +0x34a04 while the player pressed C caught none: the key changes the kind only.

To find it again: the same `find` on the new exe with the new controls place, or a new watch; the unit tests hold the
bytes of the load and of the play screen's copy, `0x910da0`.

### The camera behind the player

Read in the exe of build 27535554 on 2026-12-25, code only; the sums are checked by the mod in each frame against the
camera the game's renderer gets (`isCameraOf` in `src/common/chase_math.h`), and nothing of it was watched in the
running game yet. The play screen has, in each frame drawn, every entry of the draw list worked out for a moment between
two ticks of 60 Hz (`0xe85e30`, called at `0x973f38`), then the camera (`0x946bb0`, `0x942d50`), then draws. The record
of the view (above, found by `findViewRecord`) begins at world +0x35800 in this build. The mod reads its first 0x2d0
bytes (`ViewRecord` in `src/gamedata/player_places.h`):

| At | What |
| --- | --- |
| +0 | int32: the kind of view, 1 the cab |
| +0x4 | byte: what the camera follows: 1 a machine, 2 the dirt bike or the snowmobile while the player gets on or off or is thrown, 3 the walker; while the player rides it is 1 |
| +0x8 | int32: which one, in the machine list |
| +0x18 | float: more tilt upwards, radians |
| +0x280 | three doubles: the point the camera turns around |
| +0x2a0 | three doubles: the point it looks at |
| +0x2c0, +0x2c4 | floats: yaw (0 looks along -z, positive to the right) and elevation, radians |
| +0x2c8 | float: the distance, metres |
| +0x2cc | float: the raise, metres |

The camera is at point + distance * (-sin yaw cos elevation, sin elevation, cos yaw cos elevation), raised straight up
(`0x37390`). The raise (`0x37550`) is the larger of what the ground needs, `chase.floor` above the ground under the
camera, taken at once, and an eased value (`chase.floor_ease`) that also clears the ground on the line to the player by
`chase.sight_clear` (`0x37890`). It tests the ground only, no wall, rock, tree or machine. The tilt is worked out at
`0x37ec0` and `0x380b0`. Behind the walker and the bike the point follows the feet with no easing, which is what shook
the view. The values of the `chase.*` settings are in the game's encrypted data and were not read. To find the numbers
again after an update: the sums above fail where one has moved, the log then never says that the camera behind the
player was steadied, and it stays the game's.

### The rider

Read in the exe of build 27535554 on 2026-12-25, code only; the mod trusts it once it has seen a figure drawn exactly
where the table says. While the player rides, the controlled place ("The player's machine") may name the walker, so the
view's record names what is ridden: its machine's index. Its kind is no sign of riding: the function that chooses it
(`0xe8adb6` to `0xe8b497`) says 2 only while the ride's `+0x104c` is not -1 or one of its two clocks at `+0x1408` and
`+0x142c` runs, which is getting on (2.07 s), getting off (0.82 s) and being thrown; in between it says 1, a machine
(seen in the product owner's log of 2026-12-27). So a ride is a machine with a record in the table below. The world has
a table of the dirt bikes and snowmobiles it draws: a pointer at +0x17048, the count at +0x17050, 0x50 bytes each: the
first entry in the draw list and the one after its last (int64, +0 and +0x8), the rider's entry (+0x10, -1 without one),
the machine's index (+0x18), the number of its pose (+0x20) and a pointer to its model (+0x48). The rider is not in the
figures' table (the loop at `0xea98b0` passes a walker that rides). In each frame drawn, `0xe85e30` writes the rider's
frame into that entry (at `0xe86a9e`) together with those of the bike's parts, for the same moment.

`findRides` in `src/gamedata/player_places.cpp` finds it where the rider's entry is noted, `0xeac510`, by the draw
list's count and room, which it reads there too, and checks it against the loop over the table, `0xe867f1`: the pattern
`kRiderNoted` and its neighbours, with the registers left open. The unit tests hold the bytes of two builds.

### Setting readers

`src/gamedata/named_reader.cpp` finds the functions the game reads its settings with, by the setting names they are
given, and `src/gamedata/reader_hook.cpp` changes what they return: seat travel (`src/gamedata/driver_seat.cpp`) and the
cab's following of the bucket (`src/gamedata/bucket_follow.cpp`). `docs/architecture.md` explains it.

In build 27700264 the camera's settings have no reader of their own: the compiler put it into the function that reads
them all, `0x53cc0`, `int f(settings (rcx), file's name (rdx))`, called at `0x56441`. It looks each name up itself:
`lea rax, "cab.follow_share"`, a call that finds it, `vmovss xmm1, [rbx + 0x138]` (what it is when missing), a call that
reads it, `vmovss [rbx + 0x138], xmm0`, with the settings in `rbx`. `findKeptSetting` finds that by the name, the mod
hooks the function and sets the float at +0x138 to 0 after it (0x138 in both builds). It is done only where Windows'
function table says that the code is in the function found, and the value read is a share, 0 to 1.

### The machines' mirrors

Read in the exe of build 27535554 on 2026-12-27, and used in the running game since. With Enhanced Mirrors only: without
the setting the mod looks for none of it.

**A mirror's camera** is made by one function, `0x128510`: `void *f(void *camera (rcx), const float *glass (rdx), float
reach (xmm2), float gap (xmm3), float wide (stack))`, called once for each mirror in sight, by `0xca2410` at `0xca2a5f`.
The glass is 20 floats, aligned to 32 bytes: its middle from the camera the scene is drawn from, at 0; its normal, at 4;
its two axes, at 8 and 12; half its size along each, at 16 and 17; and whether it is in a cab. `reach` is how far the
mirror draws, `gap` how far in front of the glass it begins, metres, and `wide` how many times as wide as a flat mirror
it shows (the settings `machine.mirror_reach`, `machine.mirror_wide` and `machine.cab_mirror_wide`). It writes and
returns the camera: the view, the projection and their product, 16 floats each, column by column (the product at float
32), and its place at float 48. With `wide` 1 the camera is at the reflection of the eye in the glass, which is how the
mod gets the camera it wants out of it (`src/gamedata/mirror_hook.cpp`): it moves the glass so that this reflection
falls there, and the matrices back.

`findMirrorCamera` in `src/gamedata/player_places.cpp` finds it by its first 130 bytes, once in the code: `48 81 EC 68
01 00 00`, the saving of `xmm6` to `xmm15`, a load of the constant 0.25, `movups xmm8, [rdx]` (the glass), and `reach`
and `wide` taken from their places.

**The list of the mirrors in sight** is in the renderer's object, the first argument of its functions: a pointer to the
entries at +0xae8, their count at +0xaf0 (three at most, those that look largest, in an order that may change from frame
to frame), the side of a mirror's picture in pixels as a float at +0x65c (the setting `machine.mirror_px`, held between
16 and 1024; 256 in play), and the image with the pictures side by side at +0xb58. An entry is 0x170 bytes: the glass as
above, its normal at +0x10, then its camera, the view-projection at +0xd0.

**The mirrors are drawn** by `0xca4460`: `void f(renderer, SDL command buffer, draws, view block, camera's place, int,
int, int)`, called by the renderer (`0xcb3b30`) at three places, one for each of its ways of drawing (`0xcb9f48`,
`0xcbaf11`, `0xcbc100`). It draws all of the list in one loop, each mirror in passes of its own, which begins at +0x3a0:
`imul r10, r13, 0x170`, then the pointer at +0xae8 added. Called with a count of 1 and the pointer on one entry, it
draws that mirror alone (`src/gamedata/mirror_draw_hook.cpp`).

**The parts of the machines a camera sees** are picked before that by `0xc80c90`: `uint32 f(renderer, const float
*viewProjection, const double *camera, uint32 kind, float least, draws, firsts, float reach, counts, uint32 shadows)`,
for each mirror with the view-projection of its entry, and for the scene and the shadow maps too. It returns the place
of the first part in the list they go into. Returning 0 at once, with the counts left as they are, picks nothing. Which
mirror it is asked for is known by the pointer it gets, into that mirror's entry.

`findMirrorDraws` finds the first by its beginning, 144 bytes, once in the code, and checks the loop and the places in
the renderer's object against it. The second it finds by the renderer's call for the mirrors (`0xcb5862`), after which
the entry's 0x170 bytes are added and the result kept in the entry; the arguments set before the call are checked, as
they are what the hook relies on. The unit tests hold the bytes.

### The sun's shadow maps

Read in the exe of build 27535554 on 2026-12-27, and used in the running game since. The game draws three maps
(`docs/architecture.md`, "The sun's shadows"): a sharp one, `shadow.extent` across, 120 m by what the function is given,
of 2048 texels; a coarse one, 600 m and 1024 texels (`shadow.far_extent`); and one around the machine the player is in,
2048 texels (`shadow.cab_extent`). One function makes the matrix of each, `0xc63de0`: `void *f(void *matrix (rcx), const
float *light (rdx), const double *centre (r8), const double *camera (r9), float extent, float back, float reach, int
texels)`, called by the renderer at `0xcb4545`, `0xcb7a39` and `0xcbe1ef`. `centre` is the middle of the map in the
world, which the function moves to a whole texel; `back` how far the light's camera is from there, and `reach` how far
it sees. The sharp map is the one of 2048 texels with `back` twice its `extent`; the machine's has its camera 30 m back.
Its centre, as the game has it, is half its width ahead of where the camera looks.

`findShadowMatrix` in `src/gamedata/player_places.cpp` finds it by its first 100 bytes, once in the code: `48 81 EC 08
01 00 00`, the saving of `xmm6` to `xmm13`, the load of `extent` from the stack, `vmovq xmm9, [rdx]`, and `extent` times
0.5. The mod changes `centre`, `extent` and `texels` of the sharp map (`src/gamedata/shadow_hook.cpp`); without the
function the shadows stay the game's own, and the log says so.

### The world's steps

Read in the exe of build 27535554 on 2026-12-27. The game moves its world on in steps, 60 a second, whatever the frame
rate, and draws for a moment between the last two. Each function takes the world in `rcx` and nothing else:

- **The first half**, `0x11b3e80`: calls the second half first, moves the world on, hands the ground to the graphics
  card and marks the step as begun, a byte at world +0x17588 (set at `0x11b9cf9`). Called by the play screen at
  `0x977bac`.
- **The second half**, `0x11ae400`: returns at once when that byte is 0 (read at `0x11ae464`), else takes it away, reads
  the ground back from the graphics card and counts the step. It may run in the frame after, so a frame can end one step
  and begin another.
- **The moment between two steps**, `0xe85e30`, called by the play screen in each frame drawn at `0x973f38` ("The camera
  behind the player", above).

The loose dirt, the grains in the air and in the bucket, is simulated on the graphics card: its compute passes go in
command buffers the game sends with the step, before the frame's drawing, and the game then waits for them on its main
thread with `SDL_WaitForGPUFences`. That was seen in the calls it makes, not in the code: where it does so in the exe
was not looked for further. The work is about 1 ms on the graphics card, with up to 11 000 grains; the game's own
performance log has it under `grains_ms`, with the wait in it (`grains_wait_ms`). Anything else that holds the same
queue makes that wait longer, which is why the headset has a queue of its own (`docs/architecture.md`, "The headset's
own queue").

`findStepFunctions` in `src/gamedata/player_places.cpp` finds the second half by how it reads the mark, `0F B6 81
[begun] 49 89 CC 88 84 24 ?? ?? ?? ?? 84 C0 75`; the first as the function that calls it early on and is the one with
the mark set further on (`C6 8? [begun] 01`, once in the code, at `0x11b9cf9`); and the third by the play screen's call,
`48 8B 05 ?? ?? ?? ?? ?? 89 ?? C5 FA 11 00 E8 [between]` (`0x973f2a`). Only their time is taken, and only with the debug
setting (`src/gamedata/step_hook.cpp`).

### The aim on foot

`findAimSetter` in `src/gamedata/player_places.cpp` finds it, `src/gamedata/aim_hook.cpp` hooks it, for the aim on
foot. Read in the exe of build 27535554 on 2026-12-20, code only: not seen at work in the game yet.

**One ray for every tool.** The world keeps the ray the player's tools on foot aim along: a byte at world +0x249d8 that
says there is one, its origin as four doubles at +0x249e0 (x, y, z in the world, metres, and one more) and its direction
as four floats at +0x24a00, of length 1. One function sets it, `0xd26380`: `void f(world *rcx, const double origin[4]
(rdx), const float direction[4] (r8))`. It copies the origin, stores whether the direction has a length (the byte), and
the direction made of length 1; then it works out at once what the ray meets (`0xd258d0`, which fills 0xb4 bytes) and
copies that to world +0xaa0: the record the F8 dump prints under `[spray]` (`aim_tree`, `aim_machine`, `aim_rock`,
`aim_wall`, `aim %.3f %.3f`): a byte at +0xaa0 when something is aimed at, the point as doubles at +0xac0, a machine's
number at +0xb10, a byte for a tree at +0xb14 (a wall is steep ground: `0xd2a520`). It ends in `0x11c6940` and
`0x1030290`, which follow the aim up. So a caller that gives another ray changes all of it, and nothing else has to be
written.

**The game gives it its camera.** The play screen (`0x969d30`) calls it at `0x9724f5`, in each frame in which the
player walks (the check `0xd14640`, the one the mod reads the player's places from): the origin is a copy of the
four doubles at world +0x35cc0, the direction is made by `0x939bc0` from the floats at world +0x35ce0 and +0x35ce4, a
yaw and a pitch. That is the layout of the camera the renderer is given (`GameCamera` in
`src/stereo/game_camera.h`: the place, then yaw and pitch 0x20 and 0x24 after it): the game's camera, kept in the
world. On foot it is behind the walker, so the game aims from behind the walker through the middle of its picture,
as DirtTownVR found by trying. The mouse's place is not read for it.

The other caller, `0xfac0e0` at `0xfb03fd`, applies recorded actions at a tick (`shoot`, `[[belt]]`, `[[bore]]`): its
ray starts at the walker's place plus 0.9 times the float at world +0x13884 upwards, towards a point of the action.

**Who reads the ray:** `0xe4c9f0` and `0xe18d70` (how far a point is along it and beside it), `0xe18bf0` (a copy of
it), `0xd26490` (where the drill can be set up: `no_aim`, `aim_past_reach`, `side_out_of_reach`), `0xd36e90` (a press
of the Tool control: sticks, chain, drill, dynamite, anchor, spray can, remote, race gate), `0xd94b80` (the belt),
`0xe1e0b0`, `0xd34b20`. Where the byte says there is no ray, they take the walker's own (`0xe17ce0`): from its place
plus the same 0.9 times world +0x13884 upwards, along its own yaw and pitch (walker +0x1210 and
+0x1214), when the walker's byte at +0x1218 is set.

**The hook** replaces the function's two arguments in first person on foot with the player's line of sight, the
fourth numbers kept (`docs/architecture.md`, "Aiming on foot"). The function is found by its first 86 bytes, the
places left out, once in the code:

```text
56 53 48 81 EC ?? ?? ?? ?? C4 C1 7A 7E 20 C4 C3 D9 22 48 08 01 C5 F0 59 C1 48 8D 74 24 ?? 48 89 CB 48 83 E6 E0
C5 FA 16 D8 C5 F8 12 D0 C5 F8 58 C3 C5 FA 10 1D ?? ?? ?? ?? C5 F8 58 C2 C5 FE 6F 12 C5 FE 7F 91 [origin]
C5 F8 2F D8 0F 92 C0 88 81 [flag]
```

`push rsi; push rbx; sub rsp, ..; vmovq xmm4, [r8]; vpinsrq xmm1, xmm4, [r8 + 8], 1; vmulps xmm0, xmm1, xmm1; lea
rsi, [rsp + ..]; mov rbx, rcx; and rsi, -32; vmovshdup; vmovhlps; vaddps; vmovss xmm3, [rip + ..]; vaddps; vmovdqu
ymm2, [rdx]; vmovdqu [rcx + origin], ymm2; vcomiss xmm3, xmm0; setb al; mov [rcx + flag], al`. The mod also wants
the flag 8 bytes before the origin. `tests/aim_test.cpp` holds the real bytes.

To find it again after an update: the middle of it alone, `C5 FE 6F 12 C5 FE 7F 91 ?? ?? ?? ?? C5 F8 2F D8 0F 92 C0
88 81`, is once in the code too; or from the F8 dump's `[spray]\npaint` text, whose code reads the record at world
+0xaa0 (`refs`), then the function that copies 0xb4 bytes there (`find "C5 FE 7F 83 A0 0A 00 00"`), then `refs` of
that function for the play screen's call.

What is sure: the code above. What is not, and what the log's `aim:` lines with `debug = on` tell: that the play screen
calls it once in every frame, and on which thread; that the camera at world +0x35cc0 is the one the renderer gets (the
game's ray then starts 0.000 m from it); and, for a player's eyes only, that no tool reads the camera by another way.

**The walker's camera** has settings of its own, which the function at `0x65e9a0` reads with the reader at
`0x657670` (`void f(table, name, float *value)`) into the figure's settings: `camera.distance` at +0x660,
`camera.elevation_deg` (+0x664), `camera.look_up_deg` (+0x668), `camera.look_up_pivot` (+0x66c), `camera.spray_lift`
(+0x670) and `camera.tool_side` (+0x674). A lead for a camera locked to the character (Quality of life), not used.

### What the ray meets

`findAimWork` in `src/gamedata/player_places.cpp` finds it, `src/gamedata/aim_work.cpp` calls it, for the chain's spot.
Read in the exe of build 27535554 on 2026-12-25, code only: not seen at work in the game yet.

`Record *f(Record *out (rcx), const world * (rdx))`, `0xd258d0`, called by the ray's setter alone, fills the aim's
record from the ray in the world and writes nothing else. What it looks for depends on the tool:

- **Every tool:** the ground (`0x4b4d00`) and rocks (`0x4b51a0`), each with a ray of the physics engine, 60 m long. The
  nearest of the two counts within the reach: the float at world +0x116dc, from the middle of the walker's body (the
  place plus 0.5 times world +0x13884 upwards; not from the camera, and not from the eyes, which are at 0.9 times).
- **The spray can (8)** also: the machines' parts in the draw list but not walkers, and the trees (world +0x10960)
  up to 12 m away, with `0xd20d20`, from 0.3 m before the body's middle on. The nearest of all counts, within a
  reach of its own, the float at world +0x118b4. Past it, nothing.
- **The drill (4)** past the reach: the point, with the byte at +1 instead of +0.
- **The others past the reach** (`0xd25ff4`): the point of the ray at the reach, then straight down from above it to the
  ground, and the byte at +0 is 1. So a stick or a flag can always be set as far as the arm goes, and the point is then
  *below* the line of sight, not on it. That is where the game sets them, so the spot shows it there.

So **the chain (3)** went through machines and trees, to the ground behind them or below the end of its reach: its spot
lay there. The game never uses that point for the chain: its code (`0xe4c9f0`, called by `0xe50d10`, which writes `hook the
chain onto the {0}`, and its neighbours) takes the hook point, log or tree nearest to the ray, within the angle
`chain.look_deg` of it (world +0x13da4) and `chain.reach` metres of the walker's place (world +0x13d88). Those follow the
player's sight already, as they read the same ray.

**What the mod does:** with the chain in the hand it calls the function once more, with 8 for the tool and the chain's
reach for the spray's in the world during the call, and both put back after it. The record is the mod's own; the game's
is left alone. The reach is then measured from the body's middle, the game's from its feet: up to some 20 cm apart.

It is found in the setter, by `48 89 DA 48 89 F1 C5 F8 77 E8 [function] C5 FE 6F 06 48 89 D9` (`mov rdx, rbx; mov rcx,
rsi; vzeroupper; call; vmovdqu ymm0, [rsi]; mov rcx, rbx`) and, within 48 bytes, `C5 FE 7F 83 [record]` (`vmovdqu [rbx +
record], ymm0`). It must begin `41 57 41 56 57 56 53 48 81 EC` and have in its first 0x600 bytes `83 BE [tool] 08` (the
tool compared with 8, always at the same place) and `C5 FA 10 B6 [spray's reach] B8 FF FF FF FF 4C 8D 84 24`. The
chain's reach is the place in `C5 FB 51 C0 C5 FB 5A C0 C5 F8 2F 8? [reach]` (a distance compared with it, four times in
the chain's code) that has the chain's angle 0x1c after it, from `C5 FA 59 8? [angle]` (`vmulss xmm0, xmm0, [angle]`, as
at `0xe4e307`). `tests/aim_test.cpp` holds the real bytes. To find it again after an update: `refs` of the setter's
calls, and `strings chain.reach`, whose code (`0x65fd5c`) has the settings' order.

**The ray is a frame old.** The play screen sets the ray (`0x9724f5`), then handles the Tool key (`0x973645`), then has
the frame drawn; the mod knows the head's place only when the frame is drawn. The ray is thus the last frame's sight,
which is right for the key, pressed on what that frame showed; but the spot in the new frame lagged by the head's turn in
one frame: at 100 degrees a second and 72 Hz 1.4 degrees, 7 cm at 3 m. The mod sets the ray again before the frame is
drawn, with the game's own setter (`aimNow` in `src/gamedata/aim_hook.cpp`). The setter only fills the record and the
stick (world +0x1b14) and flag (world +0x1328) looked at; the renderer itself asks for the same rays then, for the
drill's spot.

What only the game can tell, from the log's `aim:` lines with Verbose Logging on: how far the chain reaches, whether the
sight meets a machine with it, and how often the ray is set again.

### The drill's spot

`findAimSpot` in `src/gamedata/player_places.cpp` finds it, `src/gamedata/aim_spot_hook.cpp` hooks it, for the aim
on foot: the spot the game draws for its drill, for the other tools on foot too. Read in the exe of build
27535554 on 2026-12-21, code only: not seen at work in the game yet.

**The tool in the hand** is an int32 at world +0xa88, in the order of the game's own list (the message for a wrong
`[[belt]] tool` names them): 0 none, 1 sticks, 2 camera, 3 chain, 4 drill, 5 dynamite, 6 detonator, 7 anchor, 8 spray,
9 flags. The code agrees: it is compared with 4 where the drill is set up (`0xd36710`, which says `drill in hand · no
place to set it up here`) and with 8 where the aim is worked out (`0xd258d0`), beside the spray can's settings. The
other numbers are from the list's order alone. (dirttown-vr-mod has the tool at +0xa58 in build 27366926.)

**The aim's record, more of it** (world +0xaa0, "The aim on foot"; filled by `0xd258d0`, "What the ray meets"): the byte
at +0 (world +0xaa0) is 1 when there is a point to use the tool on; the byte at +1 is 1 when the ray meets something
past the reach and the drill is in the hand; the point is four doubles at +0x20 (world +0xac0) and the surface's normal
three floats at +0x40 (world +0xae0; the F8 dump prints both as `aim_wall %.3f %.3f %.3f normal %.3f %.3f %.3f`).

**One function says where the spot is**, `0xdc1ce0`: `bool f(world *rcx, double point[4] (rdx), bool *good (r8))`,
called once, by the renderer (`0xcb3b30`, at `0xcbce82`). It returns whether there is a spot, and writes the point
and the byte only then:

- with the drill set up (the byte at world +0x1b65, the player walking, tool 4): the place at world +0x1c00, good;
- not walking (`0xd14640`), or another tool than 4 in the hand, or the drill's phase (the byte at world +0x1b50) 1 to
  3: no spot;
- else it asks where the drill can be set up (`0xd26490`, whose record the F8 dump prints as `drill_spot valid %d why
  %s pos .. stand .. normal ..`: valid at +0, the place as doubles at +0x20, the normal at +0x40, where to stand at
  +0x440): a valid place is the spot, good;
- no valid place: the point of the aim's record (world +0xac0), not good, when its byte at +0xaa0 or the one at
  +0xaa1 is set.

**The renderer draws it** right after the call: the point less the camera's place (`r14`), as floats, and in the
fourth a radius: the distance divided by `drill_dot_far` (world +0x11810; at least 0.1), at least 1, times `drill_dot`
(world +0x1180c). So the spot has a radius of `drill_dot` metres up to `drill_dot_far` metres away, and stays as wide
to the eye farther off. The colour is white for a good spot and `drill_bad` (three floats at world +0x11814) for one
that is not. All four go to the shaders with the frame's other numbers, so the spot is part of the scene, drawn in
each run of the renderer: in each eye. The three settings are read from the game's files by `0xcefc60` (after `ghost`,
in the block with the explosives' colours; 0.03 m, 8 m and (0.92, 0.25, 0.2) when the file has none) and copied to
the world; `drill_dot` in the world is read by this one instruction of the renderer and no other code. The renderer
asks only when its byte at +0xa28 is set, which the play screen's call of it (`0x939e30`) sets from a number of its
own, 0 for yes, in each frame.

**The hook** calls the game's function and, where it gives no spot, gives the aim's point as a good one: when the
player's sight is the aim ("The aim on foot"), the tool in the hand is one that is aimed (not none, the camera or the
detonator) and the aim's byte at +0xaa0 is set; for the chain the point is the mod's own ("What the ray meets"). For
such a run of the renderer it writes `drill_dot` in the world 0.7 times as big, and puts the game's value back in the
next run that draws the drill's spot or none (`src/common/aim_spot.h`). The renderer's code is found once, by the call
and the radius, the places left out:

```text
48 8D 96 80 00 00 00 4C 8D 84 24 ?? ?? ?? ?? 48 89 E9 E8 [function] 84 C0 0F 84 ?? ?? ?? ?? C5 FD 10 8E 80 00 00 00
C4 C1 75 5C 0E C5 D8 57 E4 C5 FA 10 2D ?? ?? ?? ?? C5 FD 5A C9 C5 F0 59 D1 C5 FA 16 C2 C5 E8 12 DA C5 F8 58 C2
C5 F8 58 C3 C5 FA 10 9D [far] C5 D2 5F D3 C5 DA 10 C0 C5 FA 51 C0 C5 FA 5E C2 C5 FA 5F C6 C5 FA 59 85 [size]
C4 E3 71 21 C8 30
```

`lea rdx, [rsi + 0x80]; lea r8, [rsp + ..]; mov rcx, rbp; call; test al, al; je; vmovupd ymm1, [rsi + 0x80]; vsubpd
ymm1, ymm1, [r14]; ...; vmovss xmm3, [rbp + far]; ...; vmulss xmm0, xmm0, [rbp + size]; vinsertps xmm1, xmm1, xmm0,
0x30`. The order of the sums between is the compiler's, and is not looked at: the mod takes the beginning, down to the
`vsubpd`, and the last two within 96 bytes, and wants `far`, 4 bytes after `size`, read between them. The function
called must begin `55 57 56 53 48 81 EC` and have, in its first 0x180 bytes, `83 BB [tool] 04 0F 85` and `C5 FE 6F 83
[point] ?? 0F B6 8B [aimed] C5 FE 7F`: `vmovdqu ymm0, [rbx + point]`, `movzx r9d, byte [rbx + aimed]` and the point
stored, the point 0x20 after the byte. `tests/aim_spot_test.cpp` holds the real bytes.

To find it again after an update: `strings drill_dot`, `refs` of it for the function that reads the settings and where
it stores them; or `refs` of the function behind the F8 dump's `drill_spot valid` (`0xd26490`): its caller that is
called by the renderer is this one.

What is sure: the code above. What is not, and what the log's `aim spot:` line with `debug = on` tells: that the
renderer asks in every run on foot (its byte at +0xa28), and on the render thread. For a player's eyes only:
which surfaces the game's shaders draw the spot on (the ground, rock, machines, trees), and how it looks on them.

### The walk on foot

`findWalkControls` in `src/gamedata/player_places.cpp` finds it, `src/gamedata/walk_hook.cpp` hooks it, for the
walk on foot. Read in the exe of build 27535554 on 2026-12-21, code only: not seen at work in the
game yet.

**The play screen makes the walk's direction, from its camera's yaw.** Where the player is on foot (a branch of the
play screen, `0x969d30`, taken at `0x9723d0`), it reads two controls with one function, `0x10b90`: `float f(bindings
*rcx, uint8 control (dl), uint8 layer (r8b), more *r9)`, which adds up what three kinds of device give for a control
(three calls of `0x106b0`), 1 for all the way. Control 0x10 at `0x97ac2d` is how far ahead, control 0x11 at `0x97ac44`
how far to the right. Then, at `0x97ac55`, it takes the sine and the cosine (`0x19cf900`) of the float at world
+0x35ce0, the yaw of the game's camera kept in the world (the one "The aim on foot" starts from), and makes four
floats of which it keeps two:

```text
x = ahead * sin(yaw) + right * cos(yaw)
z = right * sin(yaw) - ahead * cos(yaw)
```

So ahead is (sin, -cos), along -z at a yaw of 0 and to +x a quarter turn to the right, as the camera looks, and right
is (cos, sin). The two floats (`[rsp + 0x5f0]` and `[rsp + 0x5d0]`) go into the record of the tick's inputs (0xe3
bytes, stored at `0x977acb` into the list at world +0x15958; x and z at +0xd8 and +0xdc of it), which steers the
walker when the world steps. The walker's own facing (walker +0x1190) and its camera's yaw and pitch (walker +0x1210,
+0x1214) are not read for it: the walker's step (`0x54c370`, the function at +0x18 of its class table `0x1f3f450`)
turns the facing itself, and reads neither +0x1210 nor +0x1214.

One exception: when the player's walker record (`0xd14420`, 0x7260 bytes a walker) has 1 or 4 in the int32 at
+0x18c4, the direction is made by `0x6566b0` instead, along the level direction kept at +0x18d0 and +0x18d8 of that
record, turned to the camera's side of it: ahead goes along that line, right across it. What those two states are is
not known (the record's writers are in `0x5f9da0` and `0x5faa50`).

**The lever.** No function takes the yaw for the walk: the sine and cosine are taken in the middle of the play
screen, by a function everything uses. Writing the camera's yaw at world +0x35ce0 would turn the game's camera, the
aim and the view with it. But the two controls are read by a function, and the direction is linear in them: a pair
turned by an angle gives exactly the direction the game would make with its camera's yaw plus that angle. So the hook
is on `0x10b90`: for the two walk controls, in first person on foot, it reads both and gives the pair turned by the
head's turn from the game's camera (`src/common/walk_way.h`). Only the play screen reads these two controls with it
(12 calls of it in the code, 6 in the play screen, 6 in `0x7bd50` with other controls). In the exception above the
game gets the turned pair too, and walks along its line by it.

The code is found once, by the two readings and the load of the yaw, the control numbers, the distances and the
places left out, and with the instructions between them free; the function is where both calls go. Here:

```text
BA [ahead] 00 00 00 48 89 F9 E8 ?? ?? ?? ?? 49 89 E9 45 89 E0 BA [right] 00 00 00 48 89 F9 C5 78 10 C0
E8 ?? ?? ?? ?? C5 F8 10 F0 4C 8D 84 24 ?? ?? ?? ?? C4 C1 7A 10 86 [yaw] 48 8D 94 24 ?? ?? ?? ?? E8
```

`mov edx, ahead; mov rcx, rdi; call reader; mov r9, rbp; mov r8d, r12d; mov edx, right; mov rcx, rdi; vmovups xmm8,
xmm0; call reader; vmovups xmm6, xmm0; lea r8, [rsp + ..]; vmovss xmm0, [r14 + yaw]; lea rdx, [rsp + ..]; call`.
`tests/walk_way_test.cpp` holds the real bytes.

To find it again after an update: `refs` of the camera's yaw in the world (the play screen reads it in eight places;
the one after two calls of the same small function is this), or `refs 0x10b90`'s like: the function is 152 bytes that
call one function three times with `r8d` 0, 1 and 2 and add the results.

What is sure: the code above. What is not, and what the log's `walk:` line with `debug = on` tells: that the play
screen reads the two controls once in every frame on foot, and on which thread; that reading a control twice in a
frame changes nothing (the reader's own writes seen are into its caller's buffers; the functions below it were not
all read); and, for a player's feet only, that left is left.

### Change view

`findChangeView` in `src/gamedata/view_controls.cpp`. Read in the code of both builds, not seen in the running game;
addresses of build 27535554, those of 27700264 are in the table below.

**The table of controls**, in the read-only data, has a row for each control: a pointer to its name (`player.camera`,
"Change view"), and among others the number of the action a press does at +0x28 (19), whether it does one at +0x29 (1)
and the control's number at +0x2a, which is 0 for those that do an action. A row is 0x70 bytes in build 27535554 and
0x78 in 27700264: so the mod looks for the one pointer to a name, not for the row's place in the table.

**An action** is done by one function, `void f(context, uint8 action, uint8 fromPad)` (`0x9669f0`), once for each press:
SDL's repeats of a held key are dropped before it (`0x97ff1f`). In build 27700264 it is a small function that refuses
some actions, not this one, and goes on into the large one (`0x915f00`): the hook is on the small one. For action 19 it
sets the kind in the record of the game's view, cab or chase (`0x9675eb`), if what the player is in has a cab view. Its
callers are the play screen and the functions that it calls for the gamepad, the joysticks and the action wheel, all on
the render thread. It is found by two of them:

```text
0F B6 5x 28 45 31 C0 48 8D 8C 24 ?? ?? ?? ?? E8 [f]                 a key, twice (0x97ff2f, 0x980863)
0F B6 1x 49 8B 4x 28 41 B8 01 00 00 00 (48 83 C3 01) E8 [f]         a gamepad's button, once (0x9695c8)
```

`movzx edx, byte [row + 0x28]; xor r8d, r8d; lea rcx, [rsp + ..]; call`, and `movzx edx, byte [r]; mov rcx, [r + 0x28];
mov r8d, 1; call`, with `add rbx, 1` before the call in build 27700264. All must call the same function, and the action
must not be 0. `tests/view_controls_test.cpp` holds the real bytes.

### Look behind

`findLookBehind` in `src/gamedata/view_controls.cpp`. Read in the code of both builds, not seen in the running game;
addresses of build 27535554, those of 27700264 are in the table below.

**The control** is `player.camera_behind` ("Hold to look behind. Tap to centre the view."), a control that is asked for
while it is held: its row has no action, and its number, 0x15, at +0x2a. The play screen asks `bool f(bindings, uint8
control, uint8 set, pressed)` (`0x10c30`), which answers for a key, the mouse, a gamepad and a joystick alike; it has 8
calls in the game, one for this control (`0x972047`). It is not the function the walk is read with (`0x10b90`).

**The clock** is a double in the play screen's stack frame (`+0x6e0`). While the answer is yes, the frame's time is
added to it, and over 0.25 s the view looks behind (+0x11 in the record of the game's view). At the first no it goes on
at `0x976340`: with the clock above 0 and under 0.25 s, that was a tap, and the game puts its camera ahead at once, in
the cab, in chase and on foot, before it draws the frame; then the clock is 0. So a yes for one frame is a tap, and a no
in the middle of a hold is one too. Both places are found by their code, once in each build:

```text
BA [control] 00 00 00 .. E8 [f] 84 C0 0F 84 [let go]                 asked for (the first within 20 bytes of the call)
C5 FB 10 xx 24 [clock] C5 xx 58 xx 24 [time] C5 FB 11 xx 24 [clock]  and added up, right after it

C5 FB 10 xx 24 [clock] C5 F9 57 C0 C5 F9 2F Cx 0F 86 ?? ?? ?? ??     let go: was it down
C5 FB 10 05 [limit] C5 F9 2F Cx 0F 87 ?? ?? ?? ??                    and for less than the limit
48 C7 84 24 [clock] 00 00 00 00
```

The clock must be the same place in all four, the control the row's, and the limit a number up to 1 s.
`tests/view_controls_test.cpp` holds the real bytes.

### The actions nearby

What the game offers a player to do with the things near them, the one it shows and that Use does.
`src/gamedata/nearby_actions.cpp` finds the two functions. Read in the code of both builds, not seen in the running
game; the addresses are build 27535554's, the beta's are under "Two builds side by side":

- **The list** is made by `list *f(list *, const world *)` (`0x124e200`): a pointer to the actions, their count and how
  many there is room for, 8 bytes each. An action is 24 bytes, its kind in the first. The game's names for the kinds
  (18 pointers at `0x1e45f40`, the same in both builds): none, exit, rock_drop, stick, pole, tow_end, tailgate_chain,
  rock, enter (8), board (9), locked (10), lash, hitch, crusher_panel, station, winch, tense, panel. When the player
  does not walk, the function gives getting out alone.
- **Who calls it:** one function only (`0x1250420`), which puts the new list in the place of the old one in the world
  and looks for the action that was chosen in it; when it is gone the first is chosen. So a shorter list is as good as
  any. That one is called at the end of each step of the world (`0x11afe6d`), some 60 times a second; once as a site is
  loaded (`0xfcf233`); and as a machine is taken away (`0x10b8e7e`, in the function that logs `remove: ..`).
- **Who reads the list** (every place in the code that uses its place in the world): Use (`0x96736a`), the choice of the
  next one (`0x976390`, `0x1249bb0`), the prompt (`0x1289942`), the outline of what is chosen (`0x11c99dd`,
  `0x124a5fc`), and a written report of the game's state (`0x1164269`). Nothing found sends it to other players.
- **The chain in hand:** `bool f(const world *)` (`0xe19030`) only reads. Yes when the tool is 3, the chain, or when a
  line has one end on a winch (byte 0 is 2 and byte 8 is 4) and the other in a hand (byte 0x60 is 0) of this player
  (int32 at +0x64). The lines, 0x420 bytes each, are not kept in the same way in both builds; asking the function needs
  none of it. The game asks it as Tool is pressed (`0x967281`), which is what hooks a chain: Use does not.

Pattern for the first, once in the code of both builds, where its caller takes the new list from the stack (`mov rax,
[rsp + 0x40]; vmovdqu xmm0, [rsp + 0x48]; xor ecx, ecx; mov [..], rax`), and within the 0x20 bytes before it the call
(`lea rcx, [rsp + 0x40]; call; mov .., [..]`), which alone is in the code some 80 times:

```text
48 8B 44 24 40 C5 FA 6F 44 24 48 31 C9 48 89
48 8D 4C 24 40 E8 ?? ?? ?? ?? 48 8B
```

Pattern for the second, once in both, its first bytes (`mov eax, 1; cmp dword [rcx + tool], 3; je`):

```text
B8 01 00 00 00 83 B9 ?? ?? ?? ?? 03 74
```

The jump must go to a `ret`, and the two comparisons of a winch's line follow within 0x180 bytes (`80 78 08 04` and
`80 78 60 00`, the register left open). `tests/nearby_actions_test.cpp` holds the real bytes.

### The action wheel

`findActionWheel` in `src/gamedata/player_places.cpp` finds it, `src/gamedata/play_screen.cpp` reads it, so that the
view stands still while the game's circular menu is open (in first person on foot the view
still tilted with the mouse while that menu was open, where the game's camera does not turn). Read in the exe of build
27535554 on 2026-12-22, code only: not seen at work in the game yet.

**The play screen's state is in its stack frame, not in the world.** The play screen (`0x969d30` to `0x98285e`) runs
as long as the player is on a site: one call, with a frame of 0x50ea8 bytes, and what the play is in lives in its local
variables. The world itself is one of them (`lea rax, [rsp + 0x1b0af]; and rax, -32; mov r14, rax` at `0x969db3`), as
dirttown-vr-mod knows, which reads the pause menu's flag the same way. The names below are the game's own: for its F8
dump (`inputs %s`, then `look, as picked for this situation`) the play screen names the situation, at `0x97a584` and
`0x97e9c7`:

| Situation | When |
| --- | --- |
| `esc menu` | the byte at `[rsp + 0xaad]` is set |
| `prompt` | the byte at `[rsp + 0xab8]`, `[rsp + 0xa9b]` or `[rsp + 0xa9c]` is set |
| `ride` | the int32 at `[rsp + 0x800]` is 0 or more |
| `wheel` | the byte at `[rsp + 0x20b0]` is set |
| `play` | none of them |

**The wheel** is the menu of the control `player.wheel` ("Action wheel", "Open or close the action wheel."): an object
at `[rsp + 0x20b0]`, 0xa8 bytes or more. Its first byte is 1 while it is open; the int32 at +4 is the item the pointer
is on, the one at +0x18 the count of items. `0x138a990` opens it with a list of items (it sets the byte at
`0x138ab3f`), called by the play screen's handler of a pressed control (`0x9669f0`, at `0x966f1b`) and by the pick of
an item that opens another list (`0x968790`, at `0x96894a`: one wheel for every list). `0x968790` closes it (`mov
byte [rax], 0` at `0x9687c5` and `0x96885a`), on Esc, on a pick, and on the number keys 1 to 9 and 0, which pick an
item. `0x1396050` draws it.

**While it is open the game's camera gets nothing.** A mouse motion event (SDL's `0x400`) with the mouse captured
(`[rsp + 0x250]`) goes to the wheel's pointer instead of the look (`0x97091f`: the two floats at `[rsp + 0xae8]`, kept
within a circle), and after the controls are read the play screen clears all 0x400 bytes of its readings, the look
among them (`0x9719a2`), and gives the stick and the pointer to the wheel (`0x1387890`). The cursor stays hidden and
the mouse stays captured, which is why SDL does not tell (`StereoView::inPlay`). The d-pad and the arrows move on the
wheel too (the hint `Arrows or d-pad: move on the wheel.`).

**Finding the frame.** The mod's hook on the renderer runs below the play screen on the same stack: the play screen
calls `0x9a3fd0` (at `0x97526e`), which calls the play screen's own closure (`0x939e30`, through `0x93a200`), which
calls the renderer (`0xcb3b30`, at `0x93a0c8`). So the mod goes up the stack from its hook, a caller at a time, with
Windows' own unwinding (`RtlLookupFunctionEntry`, `RtlVirtualUnwind`: `src/gamedata/caller_frame.cpp`), until a
return address is in the play screen's code: the stack pointer there is the `rsp` of the offsets above. All three
functions have unwind tables, with no frame register. It does so when the world or the place of the renderer's return
address on the stack change, that is when the player gets to a site, and the log says what it found; each frame then
reads one byte. A byte that is neither 0 nor 1 turns the reading off, with a line in the log. In a menu the play
screen is not among the callers, and nothing is read.

The code is found once, by the two texts it names (code of the same shape names other pairs: `world` and `owned` at
`0xa7b284`, `disable` and `enable` at `0xb27384`):

```text
48 8D 15 [to "play"] 80 BC 24 [wheel] 00 48 8D 05 [to "wheel"] 48 0F 45 D0
```

`lea rdx, [rip + "play"]; cmp byte [rsp + wheel], 0; lea rax, [rip + "wheel"]; cmovne rdx, rax`, at `0x97e9f9`. The
play screen is the function that code is in, by Windows' table. `tests/gamedata_test.cpp` holds the real bytes,
`tests/windows/caller_frame_test.cpp` goes up a real stack.

To find it again after an update: `strings wheel` for the text between `esc menu` and `prompt`, `refs` of it for the
play screen's code, and the `cmp byte [rsp + ..], 0` before it.

What is sure: the code above. What is not, and what the log tells: that the renderer's hook runs on the play screen's
thread, below it (`the game's play screen calls its renderer, its stack frame at ...`), and that the byte follows the
wheel (with `debug = on`: `stereo: the game's action wheel is open` at each opening and `closed` at each closing).
Not decoded: which other controls open the wheel (the tool belt's menu, `player.belt`, may be the same wheel), and
whether the game lets the walker walk while it is open.

### The sound

One function updates the game's sound, `void f(audio *, const world *, const camera *, float seconds)`: `0xbb2720` in
build 27535554. Read in the code of both builds, not measured in the running game:

- **What it reads of the camera:** its place (+0, doubles), yaw (+0x20), pitch (+0x24) and roll (+0x2c), radians. The
  angles only make the listener's right. It keeps no pointer to the camera and writes nothing into it.
- **What it does with it** (`0xb87bf0`, `0xb8ca60`): left and right by the direction to the sound along that right, in
  the middle within 0.5 m; the loudness, and a filter of the high tones, by the distance. Nothing for front and back,
  and no Doppler effect found. The loudness is a reference over the distance (`0xb8b00`), the distance held above a
  least one and 0.1 m, so half as far is twice as loud. These are where each side's loudness goes to: the mixer takes it
  there softly, sample by sample (`0xb8ced0`), so a step from one frame to the next is no click by itself. The ambience
  takes the ground and the trees around the place.
- **The dirt bike's landings** (`dirtbike_landings` in the game's sound settings, played at `0xba7969`): one of some
  recordings each time what the game measures of a landing is above `land_from`, never softer than `land_floor` of its
  loudness, from the bike's own place. So a row of small bumps can repeat it. The numbers are in the game's encrypted
  data and were not read, nor how the landing is measured.
- **What it keeps of the place** (audio +0xed80; `0xb93310`): the last one. 32 points around the listener, kept relative
  to it, are moved back by as much as it moved since; after more than 50 m they are started anew.
- **Who calls it:** the play screen, once in each frame it draws, before the renderer and on the same thread
  (`0x974311`), with the game's camera (world +0x35cc0); and the player of clips (`0x9dcd9c`), with one of its own (world
  +0x35d20), which its renderer gets too (`0x9df17b`). So the camera the renderer gets does not tell the two apart. The
  play screen's call does: it has the camera from its stack frame, `4C 8B 84 24 ?? ?? ?? ??` (`mov r8, [rsp + ..]`) 23
  bytes before the call, where the other has it in a register.

Pattern, once in the code of both builds, 0xd4 bytes into the function (`mov dword [rsp + ..], 20.0; vmovdqu [rsp + ..],
ymm0`, twice, `; vmovss xmm0, [r13 + 0x20]`), with the register left open:

```text
C7 84 24 ?? ?? ?? ?? 00 00 A0 41 C5 FE 7F 84 24 ?? ?? ?? ?? C5 FE 7F 84 24 ?? ?? ?? ?? C4 C1 7A 10 45 20
```

After it the roll and the pitch are read through the same register (`C4 C1 7A 10 45 2C` and `.. 24`), and before it
that register gets the third argument (`4D 89 C5`). The function begins `41 57 B8 [stack] 41 56 41 55 41 54 55 57 56 53
E8`: it takes more than a page of the stack, which the call at the end makes sure of.
`src/gamedata/sound_places.cpp` looks for all of these; `tests/sound_test.cpp` holds the real bytes.

### The game's SDL

The game's SDL calls go to the SDL the mod ships (`SDL3_DYNAMIC_API` names the mod's DLL), so that one must be the
release the game's own is built from: another numbers some controllers' axes otherwise, and the game's saved bindings
then point at other axes (with SDL 3.4.0 a tester's pedals were "pedal x" and "pedal y" where the game without the mod
names them "pedal y" and "pedal axis3"), or crashes the game at start-up where it looks up its graphics adapter
(3.4.22). The game's own SDL is inside the exe, which exports nothing, so the mod cannot pass the calls to it.

The exe says "SDL-vendored" and has no version text; its strings tell the release. In build 27535554 it has every
string that SDL's releases up to 3.4.16 added, such as the hint `SDL_ENABLE_STEAM_SCREEN_KEYBOARD` (3.4.12) and the
"ZUIKI EVOTOP AXIS" controller (3.4.16), none that 3.4.18 added, and the ones 3.4.18 removed, such as
`SDL_JOYSTICK_CHECK_EZFRD64`: SDL 3.4.16, which `CMakeLists.txt` downloads.

To check it again after an update: `strings` for the hints and controller names that SDL's release notes and its
`SDL_hints.h` and controller database add and remove from one release to the next, the newest found and the oldest
missing; then the same release in `CMakeLists.txt`, with its hash. The mod reads SDL's Direct3D 12 structures as 3.4.16
has them (`src/mod/game_gpu.cpp`): a newer release is checked for a change in the fields it reads.

## Two builds side by side

The public build and Steam's beta `staging5` of 2026-12-28, read in both exes, code only: nothing here was seen in the
running game of the beta yet. The beta's compiler put far more functions into their callers and gave the registers other
uses, so that 11 of the 17 searches made for the public build failed on it. They now look for what both have in common,
short pieces near each other with the registers left open (`src/gamedata/code_search.h`), and find in the public build
what they found before.

| What | Build 27535554 | Build 27700264 |
| --- | --- | --- |
| controls, index, machines | `0x15b60`, `0x15b5c`, `0x15760` | `0x11a50`, `0x11a4c`, `0x11820` |
| view, its record | `0x15b70`, `0x35800` | `0x11a60`, `0x23820` |
| draw list, its count | `0x16cb0`, `0x16cb8` | `0x124a0`, `0x124a8` |
| step: first, second, between | `0x11b3e80`, `0x11ae400`, `0xe85e30` | `0x109f9e0`, `0x109be50`, `0xd797b0` |
| step begun | `0x17588` | `0x12a20` |
| figures, the player's walker, the walkers | `0x17090`, `0x15c14`, `0x15690` | `0x12678`, `0x11b14`, `0x11750` |
| rides | `0x17048` | `0x12630` |
| aim's setter; flag, origin, direction | `0xd26380`; `0x249d8`, `0x249e0`, `0x24a00` | `0xc44ec0`; `0x132c0`, `0x132e0`, `0x13300` |
| what the aim meets, its record | `0xd258d0`, `0xaa0` | `0xc44380`, `0x840` |
| tool, the spray's reach, the chain's | `0xa88`, `0x118b4`, `0x13d88` | `0x820`, `0xe2bc`, `0xfe60` |
| the walk's reader, ahead, right | `0x10b90`, 0x10, 0x11 | `0x100c0`, 0x11, 0x12 |
| the drill's spot, its size | `0xdc1ce0`, `0x1180c` | `0xdb7190`, `0xe214` |
| the shadow maps' matrix | `0xc63de0` | `0xba6ae0` |
| a mirror's camera | `0x128510` | `0x10fff0` |
| the mirrors drawn, their parts picked | `0xca4460`, `0xc80c90` | `0xbf6c00`, `0xbcf030` |
| the action wheel, in the play screen's frame | `0x20b0` | `0x26f0` |
| Change view: what does an action, the rows of the table | `0x9669f0`, 0x70 bytes | `0x917ad0`, 0x78 bytes |
| Look behind: is a control down, its number, asked for, let go | `0x10c30`, 0x15, `0x972047`, `0x976340` | `0x10160`, 0x16, `0x9216ef`, `0x92336d` |
| the sound's update, where the play screen's call returns | `0xbb2720`, `0x974316` | `0xb1fef0`, `0x9245de` |
| the actions nearby: the list's maker, its caller, the chain in hand | `0x124e200`, `0x1250420`, `0xe19030` | `0x1132c00`, `0x1135cc0`, `0xd0da10` |
| the list, in the world | `0x11398` | behind the pointer at `0xdfb8` |
| the camera's settings: reader, or loader | `0x4f0e0` | `0x53cc0`, no reader |
| the machines' reader | `0x3d2480` | `0x3fc160` |
| the renderer | `0xcb3b30` | `0xbf79e0` |

**What did not change**, compared one by one: the sizes and layouts of a draw list's entry, of a figure's, a ride's and
the aim's records and of the view's record; a machine's name at +8 and +16; the renderer's places for the mirrors and a
mirror's entry; the arguments of every function hooked; the numbers of the tools; the camera the renderer is given; the
image of the shadow maps, 5120 x 2048. The public build's shaders were not kept to compare with, but the view block of
the beta's 63 shaders that have it is as this project's notes say of the public build's: 2128 bytes, each constant the
mod changes at the same place, and read by the same number of shaders. `outline_fs` is the same file. The controls'
numbers moved by one, as a control was added before them: they are read from the code. The shadow maps' matrix and a
mirror's camera are the same instruction for instruction.

## Leads

Not read yet. Each one would replace a guess the mod makes now; in order of value.

- **The walker and the seat.** The walker's place and the seat's place are now found by the figures the game draws and
  by a search of memory (`src/stereo/figure_finder.cpp`, `src/stereo/figure_memory.cpp`). The player's machine is
  known now (above), but the places the mod reads the figures at are not in its object: they are in a list the game
  draws from. The game's F8 dump has a machine's place from one of the machine's own functions: the call at
  `0x111879c` in build 27366926 (`call qword ptr [rax + 0xe0]`, the machine's table of functions in `rax`), which
  writes four doubles (x, y, z and one more, as the game's camera keeps its place) before the dump prints `position`.
  Found in the exe since: every machine gives its seat's frame itself, and the player's walker is in the machine
  list ("The seat's frame and the walker", below). `tools/pointer_path.py` looks for the path of pointers from the
  player's machine (three steps) or the world (two) to the places the mod reads the seat and the walker at, in two
  machines and on foot.
- **The driver's eyes, from the machine's data.** Measured now from the game's camera at the first boarding
  (`src/stereo/seat_view.cpp`). Each machine's file has its own `eye` (three numbers, in the
  machine's frame), from the seat of its model, as the official modding examples show (`eye = [0.0, 1.753, 0.4935]`
  for the wheel loader); hence a different height in each. With the machine's place, the eyes are known without
  measuring. (`figure.sit_eye`, also three numbers, is the walker's own setting, in the code that reads `figure.*`.)
  The seat's frame, below, has the eye in it already.
- **In play or in a menu.** dirttown-vr-mod reads Dear ImGui's `WantCaptureMouse` and `WantCaptureKeyboard`, and the
  pause menu's flag in the play screen's code. The mod guesses from SDL's cursor now (`StereoView::inPlay`), and reads
  the action wheel from the play screen's stack frame ("The action wheel", above, which names the other flags: the
  Esc menu at `[rsp + 0xaad]`, the prompts). Read the same way, they would replace the guess.

### The seat's frame and the walker

Read in the exe of build 27535554 on 2026-12-20, code only, then checked in the running game with
`tools/seat_layout.py`, a spoken session of three minutes in a large loader, on foot and in a dozer, which writes
`seat_layout.txt` beside the mod's log. The result (2026-12-20): the seat's frame is not in step with the driver the
game draws while the machine moves. In the dozer the driver stayed within 4 mm of it while still, and was up to 8 cm
and 1 degree off while driving; in the large loader up to 15 degrees, as its frame turns halfway to the front (the
manual's `face_between`), which the mod's view does not follow. So the view stays on the drawn driver, and nothing
here is used by the mod. Read from outside the game, at any moment of its frame, part of that may be the timing of
the read: the mod, reading in the game's own frame, could look again.

**A frame** is 0x60 bytes: the three axes of a body in the world (x, y, z; three floats and a fourth, 16 bytes each),
16 bytes more, then the place in the world as three doubles and a fourth, at +0x40. It is the layout
`src/stereo/figure_memory.cpp` already reads the figures in. The game's function for a physics body's frame fills
it (`0x4b4180`, called by the F8 dump before it prints `position` and `rotation` of each body).

**Every machine gives its seat's frame itself**: the function at +0x148 in the machine's table of functions (the
pointer at the machine's start), `frame *f(frame *out, const machine *)`, with `out` in `rcx` and the machine in
`rdx`. The game has 19 classes of machine (tables from `0x1f3ee90` to `0x1f43a20`), each with its own. All of those
decoded only read: the turn of the body the seat is on, and its place plus the eye turned into the world, the eye's
height first raised by how far the seat's spring is in. So one call, or the same reads, gives what the mod wants in
a cab, in every machine, a mod's too, without the height it measures now.

| Class table | Function | Seat's frame |
| --- | --- | --- |
| `0x1f3f870` | `0x1bcfa20` | a machine made from a file (a mod's): see below |
| `0x1f40cd0` | `0x1bdeec0` | body frame at +0x1b80, eye at `[+0x1090] + 0x470`, spring at +0x1d14 (the dozer?) |
| `0x1f41c30` | `0x1be3600` | body frame at +0x12a0, faces halfway to the frame at +0x1240, eye at `[+0x1210] + 0x8c0`, spring at +0x14a4 (the large loader?) |
| `0x1f43a20` | `0x1beb920` | body frame at +0x17a0, eye at `[+0x1620] + 0x4e0`, no spring (the excavator) |
| `0x1f41930` | `0x1be2d80` | body frame at +0x1300, eye at `[+0x11b8] + 0x7c0`, spring at +0x10a4 |
| `0x1f41330`, `0x1f42a00`, `0x1f43720` | `0x1be0980`, `0x1be79e0`, `0x1beadc0` | body frame at +0x10c0, +0x10c0, +0x1120; eye at `[+0x1090]` + 0x3c0, 0x420, 0x3d0 |
| `0x1f3ee90`, `0x1f40140`, `0x1f40650`, `0x1f40990`, `0x1f42590`, `0x1f43060` | | a copy of the frame at +0x10c0, +0x10c0, +0x1080, +0x1400, +0x1420, +0x1520: no seat |
| `0x1f3f450`, `0x1f41f30`, `0x1f42d00` | `0x1bcd210`, `0x1be3d80`, `0x1be8190` | the walker and two like it: see below |
| `0x1f41630`, `0x1f433a0` | `0x1be1bd0`, `0x1be9350` | not decoded: a pitched seat, and a frame made by `0x1be9420` |

The eye is three floats, in the frame of the seat's body, metres. Halfway is the turn midway between the two bodies
(`0x19e2040`: the place from the first frame and the eye, the two turns mixed half and half), the manual's
`face_between`. Which class is which machine is a guess, except the excavator: the F8 dump prints its joints (slew,
boom, stick) from the class it reads +0x1864 of, as that class's own functions do.

How it was found: the game's own "seat's frame of a machine" at `0xe89620` (`out`, world, machine) calls it; when the
player rides as a passenger it takes another way. To find it again, `find` its end, where the slot is:
`48 8B 07 48 89 FA 48 89 F1 FF 90 [slot] 48 89 F0 48 83 C4 20 5B 5E 5F C3` (once in the code).

**A machine made from a file** keeps a pointer to its definition at +0x1d70 and to its bodies' frames at +0x1d80:
0x100 bytes for each body, in the file's order, the frame 0x20 in. The definition has what the file's `[[seat]]` says,
put there by the function that reads it (`0x24ce40`, which names `body`, `eye`, `spring`, `part`, `fov_deg`): a byte
at +0x510 when it has a seat, the seat's body as an int32 at +0x400 (its number among the bodies: `0x249580` looks
the name up in the list at +0x20, +0x28 of the definition, 0x1d0 bytes a body, the name first), the eye as three
floats at +0x410, the name at +0x428, the spring (hz, damping, travel) at +0x448, the part's name at +0x458, the
field of view at +0x478, and the body of `face_between` at +0x4e0, -1 without. The spring's travel now is a float in
the machine, +0x1148. The seat's function starts `48 83 EC 38 4C 8B 82 [frames] 48 89 C8 48 8B 8A [definition] 80
B9 [has seat] 00 75` (once in the code), then `movsxd rdx, [rcx + 0x400]`, `vaddps xmm0, xmm0, [rcx + 0x410]` and
`shl rdx, 8`. The game's own machines are not made from files: their eyes are in each class's own settings, as in
the table.

**The machine's place**, the four doubles the F8 dump prints as `position`, is the function at +0xf0 of the same
table, with the same two arguments (`48 8D 8F ?? ?? 00 00 FF 90 [slot] C5 FE 6F 87`, once in the code, at
`0x116dac5`); it was +0xe0 in build 27366926. The function at +0x100 lists the numbers of the machine's physics
bodies (`48 89 D9 48 C7 84 24 ?? ?? 00 00 00 00 00 00 FF 90 [slot] 48 85 FF`, at `0x116db6f`).

**A physics body** is found from its number as the F8 dump does (`0x4b4180`, then `0x16feac0`): the physics at
world +0x4a40 (`4D 8D A7 [physics] 4C 89 E2 44 8B 00`), the pointer at +0x28 of it, the pointer at +0x38 of that,
then at +0xf8 a pointer, and at +8 of what it points to the list of bodies: a count, and at +0x10 a pointer to
pointers. The body is the entry at the number's low 23 bits, when its low bit is clear and the number at +0x80 of
the body is the same. In the body: the centre of mass as doubles at +0, the turn as four floats (x, y, z, w) at
+0x20, the shape at +0x50. The body's own place is the centre less the shape's centre of mass turned into the world,
which the shape's function at +0x18 gives; so reading a machine's frames, as above, is simpler than reading bodies.

**The walker.** The player's own walker is always in the machine list, in a machine too: the entry numbered by
the int32 at world +0x15c14 plus the int64 at world +0x15690 (`48 63 93 [player] 48 03 93 [walkers] 4C 39 C2`, 48
times in the code with the same two places, one of them in `0xe89620` above). In the walker: the place as doubles
at +0x1140, the velocity as floats at +0x1160, the yaw as a float in radians at +0x1190 (the F8 dump prints `facing`
as pi less it, in degrees), the machine it rides as an int32 at +0x1200 (-1 on foot; `48 63 80 [rides] 4C 39 C0`)
and the seat in it at +0x1204, the camera's yaw and pitch at +0x1210 and +0x1214. The walker's function at +0x148
gives its frame as any machine's: the place less a small offset (`[+0x1220] + 0x3c0`, three floats) turned by the
walker's turn, which `0x1be02f0` makes from the yaw, or copies from +0x1080 when the byte at +0x1062 is set. From
the F8 dump's `walker %zu\nposition` (`0x116438e`).

**A lead: the cab's rig.** The function at +0x158 (`48 8B 01 48 89 DA C5 F8 77 FF 90 [slot] 84 C0 74`, in
`0xe763a0`) fills 0x540 bytes that begin with a frame and returns whether the machine has a rig; `0xe763a0` uses that
frame, and the seat's frame when there is none. Ten classes have one. It may be the driver's head, with the cab's
following of the bucket in it; not decoded.

What is sure: the code above, and that the layout of a frame is the one the mod reads its figures in. What is not:
which class is the loader and which the dozer; whether these frames are those of the frame being drawn or of the
last physics step (a machine at 5 m/s moves 8 cm in a frame at 60 Hz); how the mod's driver sits in the seat's
frame. `tools/seat_layout.py` writes all three: the class of each machine, and the driver in the seat's frame,
moving and still.

For the mod: calling the machine's function is one call for every class, but it is the game's code run by the mod;
the functions decoded are plain reads, the two not decoded are not known to be. Reading the same places needs the
table above for each build. Either way `src/stereo/figure_memory.cpp` and the third run of the renderer could go.

### The draw list

Read in the exe of build 27535554 on 2026-12-20, code only; `tools/pointer_path.py` had found, in the running game,
that the places the mod reads the seat and the walker at are entries of it. The mod looks for the player's figure in it
first, before all of the game's memory: `findDrawList` in `src/gamedata/player_places.cpp` finds it by the F8 dump's
pair below, `src/stereo/figure_memory.cpp` searches it. With the figures' table below (`findFigures`), the mod reads
the player's figure from its entry with no search at all, once that entry was the drawn figure in one frame; where it
never is in the first 30 frames (as may be for a driver), it searches the list. A rider has a table of its own ("The
rider", above).

The world keeps what it draws in one list: a pointer at world +0x16cb0, the count of its entries at +0x16cb8 (a
count, not an end) and the room it has at +0x16cc0. The entries lie one after the other, 0x120 bytes each: entry
`i` is at pointer + `i` * 0x120. An entry begins with a frame as above: the three axes (16 bytes each) at +0, the
place as doubles at +0x40. It also has a kind as an int32 at +0x6c (the F8 dump counts the entries of kind 6 and 7
under `[wood]`) and two bytes at +0xa8 and +0xb0 that later code sets; nothing in it was seen to name a machine.

The function at `0xea53e0` builds it, the world in `rcx`: it sets the count to 0 (`0xea662c`) and the functions it
calls add entries, about 70 places in the code. So the list is made again in every call, and an entry's number can
change from frame to frame. The F8 dump reads it at `0x116907b`, both places in one pair of instructions:
`49 8B 97 [count] 49 8B 87 [list] 48 8D 14 D2 48 C1 E2 05` (once in the code: `mov rdx, [r15 + count]; mov rax,
[r15 + list]; lea rdx, [rdx + rdx*8]; shl rdx, 5`, the count times 0x120). A second place with both, in a function
of 77 bytes at `0x124af30`: `48 3B 81 [count] 73 ?? 48 8D 04 C0 48 C1 E0 05 48 03 81 [list]` (once in the code).

**Whose entry it is: the figures' table.** The same function keeps a table of the walkers it draws, emptied at
`0xea95f7` and filled at `0xeab937`: a pointer at world +0x17090, a count at +0x17098, 0x20 bytes a figure: the
walker's number (int64; the player's own is the int32 at world +0x15c14, and its entry in the machine list is that
plus the int64 at world +0x15690), the number of its entry in the draw list (int64, +8), the number of its pose in
another list (+0x10) and a pointer to its model (+0x18). `0xdcd1a0` reads a figure's frame through it: the entry's
axes and its place at +0x40. Pattern, once in the code: `48 8B 86 [count] 48 3B 86 [room] 0F 84 ?? ?? ?? ?? 48 8B
BC 24 ?? ?? ?? ?? 48 89 C2 48 C1 E2 05 48 03 96 [table] 48 89 3A`, followed by `4C 89 6A 08 48 89 7A 10 48 89 6A 18`,
the three other stores; the mod leaves the registers open and the reloads (`48 8B BC 24`) out.

So the mod can read the player's figure with no search: the figure in the table whose walker is the player's, then
that entry of the draw list. Not known from the code: whether a walker in a seat is in the table as one on foot is
(the driver is the player's walker, riding), and whether the figure's entry is the very one the mod reads now or
another part of the same figure. A look at the running game settles both: the table's entry for the player beside
the address in the mod's log. Failing that, searching the draw list alone (the count times 0x120 bytes, the place at
+0x40 of each entry) already replaces the search of all memory.

dirttown-vr-mod keeps every place it reads in a table for each build, with its functions known by their hash
(`vr/game_builds.cpp`). Its table is a good check of an offset found here: for build 27366926 it has the equipped tool
at world `+0xa58`, loaders at `+0x11800` and `+0x11808`, dozers at `+0x117e0`.
