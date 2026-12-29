# Performance

What each part of the mod costs in a frame: where it runs, the work it does, what that work should cost, and what it
does cost. And how to measure it: a bench that repeats, the timing in the game, and other tools for a closer look.
`docs/architecture.md` says how each part works; the rule that every change says its cost is in `AGENTS.md`.

The numbers are for an NVIDIA RTX 4090 and a Valve Index at 100 %: 2848 x 3168 pixels for each eye, 9.02 million, and
a window of 3840 x 2160, 8.29 million. A picture of an eye is 36 MB (4 bytes a pixel), as are its depth image and the
image of its pixels' motion; the window's picture is 33 MB.

## A frame, in the order the graphics card works on it

1. The game's commands before its renderer draws the eyes: the loose dirt's simulation, in a frame with a step of its
   world. The card may be done with them, and idle, before the next ones come.
2. The game's renderer for the eye drawn first, into the mod's texture; then the mod's passes for that eye, in the
   game's commands: SMAA, or the copy of its depth for DLSS, as the setting has it.
3. The same for the dominant eye, drawn last into the game's own image, and the lens mask's black corners in it. (With
   One Run, the default, both eyes come from one run, pass by pass in turn, and the mod's passes for both after it.)
4. The game's copy of the dominant eye into its window, its interface on the window, and the window shown.
5. The mod's copy of the interface, for its panel in the headset.
6. With DLAA or DLSS, the mod's command list: for each eye the motion pass, then DLSS.
7. The mod's command list with the copies for the headset: both eyes, then the panels, into images of the mod's own;
   then, on the headset's own queue, from those into the headset's images. With Separate Headset Queue off, straight
   into the headset's images.
8. The frame is handed to the headset, by a thread of its own with that queue.

On the processor, the game's render thread does all of it, in the same order, from the game's own SDL calls: it waits
for the headset, runs the renderer with the mod's hooks in it, records the mod's passes and lists, and gives the frame
to the thread that hands it over, or hands it over itself with Separate Headset Queue off.

## The cost model

**The graphics card.** A pass that only moves pixels costs what its bytes take to move: the bytes read plus the bytes
written, over the speed of the card's memory, 1008 GB a second on an RTX 4090 (384 wires at 21 Gbit a second), so one
millisecond for each 1008 MB. That is what "expected" means below, for a picture with detail everywhere. The fake
game's pictures are flat colours, and the card moves those faster than their size says (it most likely keeps them
compressed), so the bench is below the expected cost where a part reads or writes such a picture; the game's pictures
will be nearer to it. "Bench" is the median of the bench below, for both eyes together where a part runs for each.

| Part | Column | Where, how often | The work | Expected | Bench |
| --- | --- | --- | --- | --- | --- |
| The Streamer View | `gpu_streamer` | the game's commands; one more run of its renderer, with Spectator View on Streamer View only | all the game draws for an eye, at the window's own size (3840 x 2160 has 0.92 of the pixels of a Valve Index's eye at 100 %, and 3.7 times those of DLSS Performance), and its shadow maps | about one more `gpu_eye_first`, by the pixels; nothing with another choice | 0.034 beside 0.031 for an eye |
| The Streamer View's anti-aliasing | `gpu_streamer_smoothing` | the game's commands with SMAA, the mod's list with TAA; with the Streamer View only | the mod's SMAA or TAA once more, on a picture of the window's size | 0.1 ms with SMAA, 0.2 with TAA, at 3840 x 2160, from an eye's in the bench; Off nothing | not benched |
| Enhanced Mirrors | in `gpu_eye_first` | the game's commands, before the scene; one mirror a frame, in turn, with any in sight | the game's scene drawn from the mirror's camera, 256 x 256 pixels, for each eye; its picture copied out and those in sight copied back, 0.3 MB each | by the draws: three mirrors of a pickup had 5226 a frame until 2026-12-27, 511 with cameras that see only what is shown, and about half of that in turn; the copies under 0.01 ms | not in the bench |
| Sharper Shadows | in `gpu_eye_first` | the game's commands; the passes of its shadow maps, with the setting only | a depth image of 10240 x 4096 in the place of 5120 x 2048 cleared and drawn into, four times the ground in the sharp map | not worked out: by what stands 60 to 120 m away | not in the bench, not measured in the game |
| Lens mask, into depth | in `gpu_eye_first`, `gpu_eye_last` | the game's commands; one draw in each pass of an eye that clears a depth image of the scene's size | a few hundred corners; depth written where the lenses hide the picture; it saves the game's shading there | 0.005 ms a pass if a seventh of the picture were hidden (5 MB), and a saving | not apart |
| Lens mask, black corners | `gpu_lens_black` | the game's commands; one pass, the dominant eye | the same corners, colour written | 0.005 ms, likewise | 0.001 |
| Copy of the eye drawn first | `gpu_eye_copy` | the game's commands; only in a frame in which the game's final image is not the expected one | 36 MB read, 36 MB written | 0.07 ms, then | 0.000 |
| SMAA | `gpu_smaa` | the game's commands; three passes an eye | edges: the picture read, 2 bytes a pixel written; weights: the edges read, 4 bytes written, with up to some 40 reads at an edge pixel; blend: the picture and the weights read, the picture written: 217 MB an eye | 0.43 ms | 0.202 |
| Depth kept for DLSS | `gpu_depth_copy` | the game's commands; one copy an eye, of the size drawn | 36 MB read, 36 MB written, an eye | 0.14 ms | 0.068 |
| Motion pass | `gpu_motion` | the mod's list; one compute dispatch an eye, of the size drawn | a pixel: its depth read, two matrices applied, two 16-bit floats written; 72 MB an eye | 0.14 ms | 0.131 |
| DLAA or DLSS | `gpu_smoothing_left`, `gpu_smoothing_right` | the mod's list; one evaluation an eye | NVIDIA's network, by the pixels shown, not by those drawn | cannot be worked out | 2.32 (DLAA), 2.28 (Quality), 2.27 (Balanced), 2.91 (Performance) |
| AMD FSR | `gpu_smoothing_left`, `gpu_smoothing_right` | the mod's list; one dispatch an eye | AMD's passes (FSR 3.1 here; FSR 4 a network on AMD cards) | cannot be worked out | 1.97 (Native AA), 1.34 (Quality), 1.11 (Performance), FSR 3.1.6, one run on 2026-12-23 |
| The monitor's picture | `gpu_monitor` | the game's commands; one blit | the part of the dominant eye in the window's shape read (18 MB), the window written (33 MB) | 0.05 ms | 0.028, 0.046 with DLAA's picture |
| The interface's panel | `gpu_panel` | the mod's SDL commands; once, when the game draws its interface | the panel's picture cleared (33 MB written) and the game's interface drawn again | 0.03 ms and the interface | 0.031 |
| The eyes into the headset's images | `gpu_headset_eyes` | the mod's list; two copies | 36 MB read, 36 MB written, an eye, of the size shown | 0.14 ms | 0.088 |
| The same once more, on the headset's own queue | in none | the session's queue; a copy of each picture, with Separate Headset Queue only | the eyes and the panels again, from the mod's images into the headset's | 0.14 ms and the panels | some 0.07, by hand; the marks of time are on the game's queue alone |
| The panels into the headset's images | `gpu_headset_panels` | the mod's list; the interface each frame it is shown, the cursor and a message once | 33 MB read, 33 MB written | 0.07 ms | 0.031, 0.037 with DLSS |
| The settings menu, only while it is open | not apart | the game's window commands, flat | one copy pass: some 20 000 vertices and 30 000 indices (0.5 MB); one render pass over the menu's place, 0.9 of the window's height, some 2 M pixels blended at 1080p | 0.02 to 0.05 ms; nothing while closed | 0.035 in all while it changes, in the headset with its panel's copy (`menu_open`, before it settled); settled, 0.004 (no new frame, its panel not copied again) |
| The performance view, only while it is shown | not apart: its window pass in `gpu_game_interface`, its panel's copy in `gpu_headset_panels` | the game's window commands; in the headset, its picture (616 x 350) and the same triangles on the window | one copy pass: some 2 000 vertices (four lines of text, two graphs of a few hundred rectangles at most); a render pass over its corner, a fifth of the window's height, and in the headset its picture cleared and drawn, and copied to its panel each frame (0.9 MB); with its legend 2.3 times the pixels (616 x 809, 2.0 MB) and some 4 000 vertices more | 0.01 ms; 0.02 with the legend; nothing while hidden | 0.012 more in `gpu_game_interface` at 3840 x 2160, 0.002 in `gpu_headset_panels` (`performance_view`, 2026-12-23); the legend not benched |
| The headset's own | `gpu_headset_end` | the game's queue, when the frame is handed over | whatever the headset's software puts there | none with the fake headset | 0.003 |

DLSS is the one part that cannot be worked out, and by far the largest: 1.16 ms an eye for 9.02 million pixels shown,
0.13 ns a pixel, nearly the same with DLAA, Quality and Balanced; Performance took 1.45 ms with NVIDIA's model for it,
M, and takes 1.12 ms with the model of the others, K, which the mod now asks for every choice. It goes by the pixels
shown: for 2468 x 2740 (6.76 million) that is 0.87 ms an eye, and with the motion passes and the
depth copies about 1.9 ms a frame for DLAA. A slower RTX card takes several times that.

AMD FSR 3.1.6 on the same card (`python tools/bench.py --only dlaa,fsr_native,dlss_quality,fsr_quality,fsr_performance
--runs 1`, 2026-12-23, with SteamVR's compositor beside it): 0.98 ms an eye with Native AA, where DLAA took 1.23 ms in
the same run; 0.67 ms with Quality and 0.55 ms with Performance, which, unlike DLSS's, go by the pixels drawn. The whole
frame's median: DLAA 3.03 ms, DLSS Quality 2.70, FSR Native AA 2.54, FSR Quality 1.74, FSR Performance 1.45. FSR 4 runs
only on AMD cards and was not measured: AMD's own figures, scaled to two eyes of this size, are some 2.9 ms on an RX
9070 XT and some 7 ms on an RX 7900 XTX or 6900 XT. The bench has the FSR choices (`fsr_native`, `fsr_quality`,
`fsr_balanced`, `fsr_performance`).

What changes the game's own drawing, inside `gpu_eye_first` and `gpu_eye_last`, and has no part of its own: DLSS, by
the fewer pixels drawn (the fake game's renderer falls from 0.034 to 0.019, 0.016 and 0.013 ms); the 16 times
anisotropic filtering and DLSS's finer textures, in the game's texture reads; the lens mask's saving; the game's FXAA
left out with the mod's smoothing. They are measured by a run with the setting and one without.

The game's outline pass is in there too, once an eye, with the mod's copy of the game's shader
(`src/stereo/outline.hlsl`), and the fake game has none: `py -3.12 tools/outline_check.py --time 2016x2240` draws it
alone, over a busy made-up picture, the clock not held, so rough (RTX 4090, 2026-12-22). The game's own shader: 0.27 ms.
The mod's, by the player's choices (2026-12-23, game's 0.28 ms): every type of outline of one width (as by default, but
for none around grade sticks in VR), 0.27 ms, the same without the black ink around grade sticks and with things tagged;
no ink 0.24; no outlines at all 0.20; a second width among the grade sticks, the white edge and the highlights 0.34 and
a third 0.42: each such width has its own ring of 8 reads, which the default and most headsets never need (every share
from 1 to 100 % is one pixel there, drawn fainter below it: 0.28 ms with the strengths, against 0.27 before them, within
this rough measure). The black ink's widths on everything else, machines and the ground and nature cost nothing more:
each pixel takes its own type's, read with its own place. In the shader the rings are a loop the compiler keeps as one;
with the three written out, the first ring alone took 0.04 ms more.

**The processor,** the game's render thread. The work is counted in calls; roughly, a call of SDL's GPU functions
takes a few tenths of a microsecond, a pass begun one to two, a command list sent ten or more.

| Part | Column | How often | The work | Bench |
| --- | --- | --- | --- | --- |
| The Streamer View | not apart, in `drawing_ms` | once a frame, with Spectator View on Streamer View only | the game's renderer run once more, with all it does for an eye: its culling, its shadow maps, its draws, and the hooks above; with another choice one comparison | 0.012 more of `drawing_ms` (0.044 against 0.032, one pass of one draw); in the game a third run beside Two Runs' two, or a second beside One Run's one: not measured |
| Shader constants | `uniforms_ms` | each block of constants the game gives a shader while its renderer runs | a few numbers compared to tell a view block; in an eye, the block looked through in steps of 4 floats for the view's matrices, and copied where one is replaced. In the game some 550 blocks and 50 000 floats a frame: tens of microseconds expected | 0.003, 0.005 with DLSS (10 blocks a frame) |
| Draws | `draws_ms` | each of the game's draws in the renderer | two flags read; the player's figure compared while the view is on it | 0.000 (a few draws) |
| Passes | `passes_ms` | each pass the game begins in the renderer | two sizes compared; in a pass that clears the scene's depth, the lens mask: three SDL calls | 0.005 |
| The mod's passes after an eye | `eye_passes_ms` | once an eye | the black corners (5 SDL calls); SMAA (15 an eye); the depth copy for DLSS (3 an eye) | 0.002, 0.016 with SMAA, 0.014 with DLSS |
| One Run's replay | `replay_ms`, in `drawing_ms` | each pass of the eye, with Eye Drawing on One Run, and of the mirrors in sight, with Enhanced Mirrors on | its calls made again with SDL for the other eye: the pass begun into the twins, the lens mask, every bind and draw, each constants block made the other eye's, every slot's constants given back | 0.000 in the fake game (one pass of one draw); 0.2 for a mirror of 600 draws and 1200 blocks (the fake game with that many, 2026-12-25, by hand); in the game SDL's own share of the eye's passes, which the census of a run tells |
| The mirrors' cameras and turns | not apart, in `drawing_ms` | each mirror in sight, in each run of the renderer, with Enhanced Mirrors on | the camera that sees what the mirror shows: twelve halvings, the game's function called for it at most three times a run; which mirror's turn it is: a few comparisons; the copies: some ten SDL calls | some 5 microseconds a mirror, by hand; the drawing itself is the game's |
| The sun's shadow maps | not apart, in `drawing_ms` | three calls in each run of the renderer | the numbers of one map compared, its middle put at the camera; with Sharper Shadows each texture read and each viewport of the run compared, and two numbers of the view block changed | computed, not measured: well under a microsecond; with Sharper Shadows a few more, by the calls |
| The same hooks elsewhere | `outside_ms` | each block, draw and pass of the game outside its scene's renderer | as above, without the scan | 0.000 |
| The interface's panel | `panels_ms` | each SDL call the game draws with, and those of its interface twice | a comparison in each call; the interface's calls made again; one SDL command buffer acquired and sent | 0.027 |
| DLSS's commands | `smoothing_ms` | once a frame | one Direct3D 12 list: 12 changes of state, 2 dispatches, NVIDIA's 2 evaluations; sent, and a fence signalled | 0.15 to 0.19 |
| The copies | `copies_ms` | once a frame | the headset's images acquired, waited for and released, three or four of them; one list with their copies | 0.03 to 0.04 |
| Handing over | `submit_ms` | once a frame | with Separate Headset Queue, on by default, the frame's layers copied for the thread that makes the call, and that thread woken; without it `xrEndFrame` itself, 0.65 to 0.75 ms with SteamVR | 0.001 (the fake headset does nothing) |
| The hand-over thread | not of the game's thread | once a frame, with Separate Headset Queue | `xrEndFrame`, then `xrBeginFrame` of the next frame, on a thread of the highest priority | in the game the same 0.65 to 0.75 ms, beside the game's thread |
| Waiting for the headset | `headset_ms` | once a frame | `xrWaitFrame`: the headset's rhythm, not a cost; with Wait for the Headset at Frame End at the end of the frame before, counted in the next | 0.001; `wait_at_end` within the noise of `off` (processor 0.322 against 0.315, runs up to 0.046 apart; graphics card sum 0.323 against 0.315, the difference in `gpu_game_before_ms`, the card waiting, 2026-12-24) |
| The settings menu | not apart | each of the game's input calls; open, once a frame | closed: one relaxed atomic load in each of the game's input hooks (`SDL_PollEvent`, `SDL_GetKeyboardState`, `SDL_GetGamepadAxis`, `SDL_GetGamepadButton`, and, if the game calls them, its readings of the mouse's state, the modifiers and joysticks) and one bit more of the mod's keys read; open: a Dear ImGui frame of the tab shown, its texts filled anew (a few allocations), its events, and its two passes' SDL calls | closed: within the bench's noise (off, TAA, DLAA, 2026-12-23); open, in the headset: 0.04 while it changes (0.1 to 0.3 ms expected), 0.002 once settled (`menu_open`, the Comfort tab, no input: four frames after the last input no frame of the menu is made) |
| The controllers' buttons | not apart | once a frame, and in each of the game's readings of a controller | without a bound button of a joystick no call to SDL; with one, SDL's state of that button read once a frame, and a joystick taken from SDL once (50 to 58 ms, as it is first used, nothing where the game has it open); in the game's readings, a comparison with the buttons to hide | about 0.000002 a frame without one, 0.000035 with one (two VKB sticks, 2026-12-28); nothing on the graphics card |
| The watch for a lost graphics card | not apart | each command buffer sent and each window image | one branch on the call's result; a thread that sleeps until the card is lost; the settings written out as text as one changes, never in a frame where none does | computed, not measured: next to nothing; nothing on the graphics card |
| The performance view | not apart | hidden, once a frame; shown, once a frame | hidden: one flag read in the key's handling, in the seat's reading and in each of the window's paths, nothing measured, nothing made; shown: the measuring of the debug setting (the hooks' clock, the graphics card's marks, the hand-over's clock; below), the frame's numbers kept, the seat's heading (one rotation and an arc tangent), a Dear ImGui frame of four lines and two graphs, its words made four times a second (a few allocations then), and its two passes' SDL calls | hidden: within the bench's noise (`off`, 2026-12-23); shown: 0.04 ms more of the processor than `off` in the bench (0.330 against 0.293, runs 0.06 apart), on top of the measuring's 0.02 when the debug setting is off |
| The recommendations' measuring | not apart | VR: each frame; flat: never | the waits' clock read (two readings for each of two waits), some comparisons, three counts into tables; in one frame in ten the graphics card's marks of a frame, two command lists and their queries, as the debug setting has them in every frame; every five minutes of play a copy of some kilobytes handed to another thread, which writes the file; the menu open, once a second some hundreds of additions | computed, not benched apart: under a microsecond a frame, and a tenth of the measuring's 0.02 ms below, so some 0.002 ms on average; it is in every VR run of the bench |
| The player's turning evened out | not apart | VR: once a frame; flat: never | two angles, each an exponential and some twenty additions and multiplications | computed, not measured: well under a microsecond |
| The sound heard from the head | not apart | VR: once a frame; flat: once a frame, the hook's comparison; off: no hook | the middle of two places and of two rotations, and its three angles, some hundred additions and multiplications and a few arc tangents; on the dirt bike a sine, a cosine, two roots and some sums more; in the game's sound update a comparison, a reading of Windows' tick count and 56 bytes copied; no lock, no memory taken | computed, not measured: well under a microsecond; nothing on the graphics card |
| The game's Change view | not apart | once a frame; each press that does an action | one flag read a frame; one comparison for a press | computed, not measured: next to nothing; nothing on the graphics card |
| A missing texture replaced | not apart | each texture the game binds for a pixel shader; once at the start | one comparison for each texture, with no copy, lock or memory taken; at the start a texture of one pixel made and cleared | computed, not measured: next to nothing; on the graphics card that one clear |
| The game's Look behind | not apart | the game's 8 questions a frame whether a control is down; once a frame | one comparison in each; for this control a reading of Windows' tick count and a few comparisons more; one flag read as the view is made | computed, not measured: a few tens of nanoseconds a frame; nothing on the graphics card |
| No getting in with the chain in hand | not apart, in the game's step | on: each step of the game's world, some 60 a second; off from the start: no hook | one flag and the first byte of each action near the player read; with a vehicle among them the game's own look at the tool in hand and, without the chain, at two bytes of each chain or winch line of the site; with the chain the few actions of 24 bytes moved up; no lock, no memory taken | computed, not measured: some tens of nanoseconds a step, nothing on the graphics card |
| The view on foot, on the dirt bike, in a cab and behind the player | not apart | once a frame; flat behind the player only with a damping | the record of the game's view copied, 720 bytes; on foot three springs, some thirty additions and three exponentials, one more while crouching, and two drags with Turn Damping; in or on a machine three more copies, less than a kilobyte in all with few bikes on the site; on a bike and in a cab four drags with Turn or Bump Damping; behind the player, in the headset or with a damping on the desktop, three springs, three drags with Turn Damping, a raise and five tilts | computed, not measured: one to three microseconds on the processor, nothing on the graphics card; no renderer run added |
| The Steady Game Clock | not apart | off: once a frame; on: each of the game's readings of SDL's clocks, and once a frame | off: one branch, and the game's clocks are SDL's own (the hooks are not in its table); on: in each reading SDL's own and a relaxed load, an atomic add and a compare-exchange, some 10 to 20 ns more, a few microseconds a frame at the game's some 150 readings (DirtTownVR's count); at each frame's start three readings of SDL's clocks and a few stores | `steady_clock` within the noise of `off` (processor 0.300 against 0.303, graphics card sum 0.298 both, 2026-12-24; the fake game reads three clocks a frame) |
| The notice while the headset is off | not apart | once a frame in VR | two comparisons; its picture drawn once, and while it shows one triangle more in the message's pass on the window | computed, not measured: next to nothing |
| Waiting for the window | `window_ms` | once a frame | the game's wait for its window image: not a cost; in the bench, the wait for the graphics card | |
| The pace of the frames | `limit_ms` | once a frame | the window's mode: nothing, chosen as the game claims its window. The Frame Rate Limit, while the headset does not pace the game: off, a few comparisons and an atomic load; on, by default at the refresh rate of the window's monitor, a reading of the clock and the wait to the frame's deadline, not a cost (`limit_ms`), the timer asleep, then at most 0.75 ms of spinning, 4.5 % of one core of the processor at most at 60 frames a second; nothing on the graphics card | off: within the noise (the bench sets no limit; not benched apart); on: the fake game's `flatcap` run makes 144.0 frames a second at a limit of 144, `vrcap` 72.0 at 72 with the headset off (2026-12-24) |

`drawing_ms` is the game's renderer for both eyes with the first four parts and `replay_ms` in it, `seat_ms` the
renderer asked where the seat is, which runs only until the mod has found the seat in the game's memory. With the game's
own cab camera it runs only for the Enhanced Mirrors, with a mirror in sight and four times a second at most until then;
after that the seat is read each frame, and the game's figures compared as the eyes are drawn, as with the fixed view:
microseconds (computed, not measured).

**Once, or on a change,** never in a frame: NVIDIA's NGX starts in 2.2 s, with the game when DLAA or DLSS is the
setting; DLSS is made for a size of picture in 0.1 s; the textures of SMAA, of DLSS and of the eyes are made at the
first frame and at a change of the scene's size; the game's functions are found in the first hundred frames; the lenses'
hidden area goes to the graphics card when the headset tells a new one; a message's picture when a message changes; the
game's samplers are changed, and its outline shader replaced by the mod's copy, as the game makes them; the settings
menu's Dear ImGui context, Windows' font read from its file and the letters' atlas when the menu first opens (some tens
of milliseconds, once), and the same for the performance view when it is first shown, with its graphics card's marks if
the debug setting has not made them, and its settings applied when the player changes one (a copy of the settings; a new
resolution or smoothing as their keys or the headset's own change do). The mirrors' kept pictures are made as a mirror
is first drawn, the copy of the shadow maps as Sharper Shadows is turned on (and released with it), the headset's queue,
its thread and its images between the copies as a session opens.

## The bench

`python tools/bench.py` runs the fake game (`tests/fake_game/fake_game.cpp`) with the mod, as `ctest` does, with the
fake headset's eyes at 2848 x 3168 and the window at 3840 x 2160, with `debug = on`: once for each choice of the
smoothing (off, SMAA, DLAA, DLSS Quality, Balanced and Performance, and off and DLAA without the lens mask, and with the
settings menu open in the headset, `menu_open`: 0.04 ms more of the processor and 0.035 ms of the graphics card than off
while it changes, next to nothing once it has settled, 2026-12-23; with the same picture drawn again on the monitor
since, settled, 0.016 ms more of the graphics card in the game's interface part, `gpu_game_interface_ms` 0.056 against
0.040, the processor within the noise, SteamVR's compositor running beside it; and with the performance view shown,
`performance_view`: 0.04 ms more of the processor and 0.014 of the graphics card than off, 0.012 of it its pass over the
window at 3840 x 2160 and 0.002 its panel's copy (the rest of the sum's 0.043 more, 0.028 in `gpu_game_before_ms`, is
the card waiting for the processor's longer frame, not work), 2026-12-23, where off measured as before to 0.001 ms in
the graphics card's sum, 0.295), 1600 frames each, of which the last 1000 count, three runs of each. Nothing holds the
frames back, so the graphics card works on one frame after the other. The graphics card's clock is held still for the
run: Direct3D 12's `SetStablePowerState`, which needs Windows' developer mode, asked by the fake game only
(`DTVR_FAKE_STABLE`), never by the mod. The table goes to `build/tests/Release/bench.md`. It does not run while the game
does. `steady_clock` has the Steady Game Clock on: the fake headset does not hold the frames back, so the clock is held
at its 30 ms limit, and only what it costs is measured (within the noise of `off`, 2026-12-24); `wait_at_end` the wait
for the headset at the end of each frame (the same, 2026-12-24); `same_camera` both eyes drawn from one camera (Eye
Drawing: Same Camera; the same to 0.001 ms in every part, 2026-12-24: the fake game's scene leaves nothing out, so the
wider camera costs nothing here, where in the game each eye draws what the other sees too); `one_run` both eyes from
one run of the renderer, each pass of the eye played again for the other (2026-12-24: the processor the same, the fake
game's renderer being one pass of one draw, with nothing of the game's own work to save, `drawing_ms` 0.041 against
0.040 and the hooks on its constants 0.003 against 0.005; the graphics card 0.006 ms more of 0.324, the eyes' parts
0.068 against 0.065, `gpu_eye_first_ms` now holding both eyes and `gpu_eye_last_ms` none). `streamer` the game drawn
once more for the monitor (Spectator View: Streamer View; 2026-12-27: `gpu_streamer_ms` 0.034 beside 0.031 for an eye,
at the window's 3840 x 2160, `drawing_ms` 0.044 against 0.032, the graphics card's sum 0.334 against 0.315). What either
does to a turn's steps and to late frames is for the headset to tell (the performance view's Turn Steps).

The fake game's scene costs next to nothing (0.03 ms an eye), so the bench tells the mod's parts, not the game's
drawing. Its interface is one sheet over the whole window.

Measured on 2026-12-21, RTX 4090, with SteamVR running beside it. The median of 1000 frames and,
after the stroke, what 95 of 100 frames stay under, each the median of three runs; milliseconds a frame.

| Part | off | SMAA | DLAA | DLSS Quality | DLSS Balanced | DLSS Performance |
| --- | --- | --- | --- | --- | --- | --- |
| `gpu_eye_first_ms` | 0.034 / 0.034 | 0.034 / 0.035 | 0.036 / 0.037 | 0.019 / 0.020 | 0.016 / 0.017 | 0.013 / 0.013 |
| `gpu_eye_last_ms` | 0.031 / 0.032 | 0.032 / 0.032 | 0.035 / 0.036 | 0.018 / 0.018 | 0.016 / 0.016 | 0.013 / 0.013 |
| `gpu_lens_black_ms` | 0.001 / 0.001 | 0.001 / 0.001 | 0.001 / 0.001 | 0.000 / 0.001 | 0.000 / 0.001 | 0.000 / 0.001 |
| `gpu_smaa_ms` | 0 | 0.202 / 0.203 | 0 | 0 | 0 | 0 |
| `gpu_depth_copy_ms` | 0 | 0 | 0.068 / 0.070 | 0.033 / 0.034 | 0.027 / 0.028 | 0.023 / 0.024 |
| `gpu_monitor_ms` | 0.028 / 0.028 | 0.028 / 0.028 | 0.046 / 0.049 | 0.037 / 0.038 | 0.036 / 0.038 | 0.035 / 0.036 |
| `gpu_game_interface_ms` | 0.040 / 0.046 | 0.040 / 0.041 | 0.041 / 0.042 | 0.039 / 0.040 | 0.039 / 0.040 | 0.039 / 0.040 |
| `gpu_game_before_ms`, `gpu_game_rest_ms` | 0.009 / 0.067 | 0.009 / 0.011 | 0.016 / 0.019 | 0.016 / 0.019 | 0.016 / 0.019 | 0.016 / 0.018 |
| `gpu_panel_ms` | 0.031 / 0.032 | 0.031 / 0.031 | 0.031 / 0.032 | 0.031 / 0.032 | 0.031 / 0.032 | 0.031 / 0.032 |
| `gpu_motion_ms` | 0 | 0 | 0.131 / 0.134 | 0.079 / 0.081 | 0.060 / 0.062 | 0.045 / 0.047 |
| `gpu_smoothing_left_ms` | 0 | 0 | 1.164 / 1.442 | 1.142 / 1.505 | 1.138 / 1.655 | 1.462 / 1.738 |
| `gpu_smoothing_right_ms` | 0 | 0 | 1.156 / 1.426 | 1.134 / 1.502 | 1.128 / 1.662 | 1.446 / 1.729 |
| `gpu_headset_eyes_ms` | 0.088 / 0.089 | 0.089 / 0.091 | 0.084 / 0.086 | 0.086 / 0.087 | 0.086 / 0.087 | 0.077 / 0.078 |
| `gpu_headset_panels_ms` | 0.031 / 0.032 | 0.032 / 0.033 | 0.037 / 0.038 | 0.037 / 0.038 | 0.037 / 0.038 | 0.037 / 0.038 |
| `gpu_headset_end_ms` | 0.003 / 0.004 | 0.003 / 0.004 | 0.003 / 0.004 | 0.003 / 0.004 | 0.003 / 0.004 | 0.003 / 0.004 |
| The graphics card, the medians' sum | 0.296 | 0.501 | 2.849 | 2.674 | 2.632 | 3.242 |
| `uniforms_ms` | 0.003 / 0.004 | 0.003 / 0.004 | 0.005 / 0.007 | 0.005 / 0.009 | 0.005 / 0.009 | 0.006 / 0.009 |
| `passes_ms` | 0.005 / 0.007 | 0.006 / 0.008 | 0.006 / 0.009 | 0.007 / 0.011 | 0.007 / 0.011 | 0.008 / 0.012 |
| `eye_passes_ms` | 0.002 / 0.004 | 0.016 / 0.023 | 0.014 / 0.020 | 0.015 / 0.024 | 0.015 / 0.024 | 0.017 / 0.028 |
| `panels_ms` | 0.027 / 0.045 | 0.024 / 0.040 | 0.026 / 0.039 | 0.033 / 0.048 | 0.033 / 0.048 | 0.036 / 0.052 |
| `smoothing_ms` | 0 | 0 | 0.147 / 0.210 | 0.168 / 0.244 | 0.170 / 0.246 | 0.192 / 0.280 |
| `copies_ms` | 0.031 / 0.055 | 0.029 / 0.042 | 0.031 / 0.044 | 0.038 / 0.055 | 0.038 / 0.056 | 0.042 / 0.062 |
| `submit_ms` | 0.001 / 0.001 | 0.001 / 0.001 | 0.001 / 0.002 | 0.001 / 0.002 | 0.001 / 0.002 | 0.001 / 0.002 |
| `drawing_ms`, the fake game's renderer with the first three | 0.030 / 0.045 | 0.045 / 0.066 | 0.052 / 0.075 | 0.059 / 0.089 | 0.059 / 0.090 | 0.062 / 0.100 |
| The mod on the processor, the medians' sum | 0.07 | 0.08 | 0.23 | 0.27 | 0.27 | 0.30 |

Without the lens mask, off and DLAA measure the same to 0.002 ms in every part of the graphics card, and
`passes_ms` is 0: the fake headset's lenses hide a fortieth of a picture that costs nothing to draw. What the mask
saves in the game has to be measured in the game.

**How well it repeats.** Over the three runs, the medians of the graphics card's parts are 0.007 ms apart at most
(DLSS, of 1.16 ms; the other parts 0.001), those of the processor's parts 0.014 at most (DLSS's commands; the others
0.003). Three sessions of three runs, within two hours, gave the same medians to 0.01 ms for the graphics card's parts;
the processor's parts differ by up to 0.04 ms between sessions, with what else the PC does. What does not repeat is what
95 of 100 frames stay under, and the median of a whole frame: another program that draws gets the graphics card for a
quarter of a millisecond or more, in the middle of whichever part is running, most often the longest. In one session
the real game was started beside the bench: DLAA's median for an eye was then 2.7 to 5.3 ms in place of 1.16, while
the short parts kept their medians to 0.002 ms. So a part's cost is its median, a frame's the sum of them, and a bench
is run with nothing else drawing.

**What the measuring costs,** with `debug = on`, or while the performance view is shown (in VR else in one frame in ten,
for the recommendations). On the processor 0.020 to
0.023 ms a frame in the bench (the fake game's frame without smoothing, 0.31 ms without it and 0.33 with it, in four
sessions of three runs each; one run alone has said 0.04): two command lists of the mod's own, 29 queries then and up to
50 now, the times read back, a row of the table (37 numbers then, 55 now), and two readings of the processor's counter
in each hooked call, which `measuring_ms` tells: 0.001 ms in the fake game, more in the game, by its thousands of calls.
On the graphics card the queries and the two lists: nothing that can be told, as the frame with DLAA, whose pace the
graphics card sets, took 2.88 ms with it and 2.91 without. The census of each run of the renderer
(`src/stereo/run_census.h`) adds, with `debug = on` only, a hook on the end of each pass, the binds, compute passes,
copies and mipmaps, two readings of the counter in each of those and in each draw and constants, a few comparisons a
call and a hash of the run's passes at its end: nothing on the graphics card, on the processor within the bench's noise
in the fake game (a handful of calls a run), some 50 ns a call in the game, so tens of microseconds a run by its
thousands of calls (estimated, not measured). The hooks on the game's three functions of its world's step and on its
wait for the graphics card (`src/gamedata/step_hook.cpp`), with `debug = on` only, read the clock some ten times a
frame. Without the setting, and the performance view hidden, none of it runs but the marks of one frame in ten in VR: a
comparison in each hook, and flat the graphics card's marks, once made for the view, paused.

## What is not measured

- **One Run in the game:** the game's renderer once instead of twice saves the game's own work in a run, outside SDL's
  calls, and costs SDL's calls of the eye's passes again plus their recording. The census of a run (`debug = on`)
  logs a run's time and how much of it is in SDL's calls in the eye's passes and elsewhere: the saving is about the
  run's time less what is in the eye's passes' calls. Estimated from the product owner's cab (the renderer 4.7 ms for
  both eyes, 6.6 to 6.9 with Enhanced Mirrors): 1.4 to 2.5 ms of the processor a frame; on the graphics card the
  shadow maps, probes and mirrors drawn once, 0.4 to 1.2 ms less, and the wider camera 0.1 to 0.4 ms more. With Enhanced
  Mirrors on the mirrors in sight are drawn for each eye, which takes back some of it: one mirror a frame, some 0.2 ms
  of the processor for one of 600 draws (`docs/architecture.md`, Mirrors). To measure with the performance view, in the
  cab, Two Runs against One Run.

- **The lens mask's draw into the depth image** is inside the game's own passes, one small draw in each, and the game
  has several such passes an eye: a mark of time around one draw tells little, as the graphics card works on what
  comes after it at the same time. Its cost and its saving are the difference of `gpu_eye_first_ms` and
  `gpu_eye_last_ms` with `lens_mask` on and off.
- **Sharper Shadows in the game:** how long the graphics card takes to fill the larger maps, which goes by what stands
  around the player. The difference of `gpu_eye_first_ms` with the setting on and off, in the same place, tells it. Its
  memory is known: 96 MB, or 160 with a machine's own map.
- **What the mod changes in the game's own drawing** (above): inside the renderer's parts.
- **The game's renderer, if it sends commands of its own.** Each eye's marks are in the command buffer the game gives
  its renderer. If the renderer acquires and sends others, their work is in `gpu_game_before_ms`. Not seen in the
  fake game; to be checked in the game: the two eyes should take about as long as the game's own `gpu cost` says.
- **The headset's software.** Its compositor draws in its own process: its work is in none of the parts, and a part
  it interrupts is longer by it. `queue_ms` tells how long a frame's first commands waited for the graphics card.
  SteamVR's own frame timing (its settings, Developer) shows the compositor's time and the frames that came late. **It
  and fpsVR show too little for the game's own work** with Separate Headset Queue on: they time the queue the session is
  on, and the game's and the mod's drawing are on another. In the product owner's session of 2026-12-27 fpsVR said 4.0
  ms where the marks said 7.9; with the setting off, on the game's queue, 6.3 against 6.0 (medians, 2026-12-28). The
  game's own log agreed with the marks. So believe `graphics_ms`, or the performance view; or turn the setting off to
  compare. Whether SteamVR does anything with its too short time is not known.
- **The parts added in 1.4.0** (the game's Change view and Look behind, the missing texture, the sound from the head):
  too small for the bench. The same fake game with 1.3.1's mod and with 1.4.0's, in turn, four runs each of two runs a
  frame and of One Run (2026-12-29, eyes of 1024 x 1024): every median within 0.006 ms, less than the runs of one mod
  are apart (up to 0.02 ms), and nothing on the graphics card. The fake game has no vehicles and binds few textures.
- **Other hooks on the processor:** the texture replaced while the eye drawn first is drawn (a read and a comparison
  in each SDL call that names a texture), the mouse and the gamepad, and the hooks on the game's own thread (the aim,
  the walk, the settings the game reads). All a few instructions a call; none is timed.
- **Memory.** DLSS holds 663 MB of the graphics card's memory (992 MB with Performance's own model, M, no
  longer used); the headset's own queue takes some 220 MB for its images between the two copies, Sharper Shadows 96 or
  160, the kept pictures of the mirrors 3 for each viewer, the Streamer View's TAA 127 at 3840 x 2160; the mod's other
  textures are in `docs/architecture.md`. A card whose memory is full slows down in ways no part shows.

## How to profile

**A change to the mod:** `python tools/bench.py` before and after it, with the game closed, and the two tables
compared part by part. `--only dlaa,off --runs 1` is quicker; `--eye 2468x2740` another headset.

**The game,** with **Verbose Logging** ticked in the launcher (`debug = on`). Every ten seconds the log has three lines
that begin with `timing`: the frame as a whole (frames a second and what the headset wants, the graphics card, the
processor, the waits), the mod's parts on the processor, and the graphics card's parts with its wait on the queue; each
with the average and, in brackets, what 95 of 100 frames stay under. `DirtTownAugmented-frames.csv` beside the log has a
row for each frame with every part as a column. Two ways to sum it up (the columns that are no part are below):

```text
python tools/profile_session.py                  # a spoken session: sitting, turning, digging, walking
python tools/profile_session.py --by-smoothing   # the frames by the smoothing that ran: off, SMAA, DLAA or DLSS
```

For the second, play half a minute with each smoothing in the same place, with the key that switches it (F4), and wait
ten seconds before closing the game or running the tool, as the rows are written every ten seconds. `--log` names
the log when the mod is not in `build/Release/mod`.

The columns that are no part of the mod's or of the game's drawing, `nan` where a thing is not told or not timed:

- `queue_ms`: how long the frame's first commands waited before the graphics card began them.
- `gpu_idle_ms`: how long the card then stood idle in the middle of the frame, waiting for the game's next commands. In
  no part, and not in `graphics_ms`; until 2026-12-27 it was, some 3.5 ms in a frame with loose dirt.
- `headset_hz`: the rate the headset wants frames at, checked against its display times (`src/common/display_period.h`);
  `display_ms`: when the frame is shown. A step of two periods between two rows is a refresh missed: the count to trust.
- `lead_ms`: how long before its display time the frame before was with the headset, where the VR software tells its
  clock. Small or below 0: it came late.
- `ticks`, `ticks_begun`: the steps of the game's world that ended and that began in the frame; `step_first_ms`,
  `step_second_ms`, `step_between_ms`: the time in the two halves of a step and in working out what is drawn between two
  (`docs/game-memory.md`, "The world's steps"). They lie within the game's own time.
- `fence_ms`: the game's thread waiting for the graphics card, for its loose dirt. With the headset on the game's queue
  this is what grew: the game's own log had 10.5 ms at the 95th percentile, and 0.8 with a queue of the headset's own.
  It lies within the other times.
- The three headings: of the game's camera, of the view shown and of the seat, degrees.

**The fake game** shows two of the game's habits by hand, in a run of its own with the fake headset (`AGENTS.md`,
"Testing limits"): `DTVR_FAKE_GRAINS=1`, its loose dirt simulated on the graphics card and waited for, and
`DTVR_FAKE_HOLD_US=3000`, SteamVR's hold on the session's queue. With both, the wait was 3.08 ms with the session on the
game's queue and 0.22 with one of its own (2026-12-27).

**A closer look,** when a part is long and the reason is not clear:

- PIX on Windows: a timing capture of `dirttown.exe` shows each command list on the game's queue against the
  processor's threads, and the other programs' work on the graphics card. Start the game from PIX with the
  environment `tools/run_game.py` gives it (`SDL3_DYNAMIC_API` naming the mod's DLL, and Steam's two app ids).
- NVIDIA Nsight Graphics: its frame profiler tells the time of each draw and dispatch of a frame, DLSS's own
  dispatches among them. The same start.
- SteamVR's frame timing and fpsVR: the compositor's time on the graphics card, and reprojected and dropped frames,
  those of loading included. The game's time on the card is too short there with Separate Headset Queue on ("What is not
  measured", above).

Neither PIX nor Nsight has been run on the game with the mod yet.

## DLAA in the game: what the bench cannot tell

In the headset, DLAA felt much heavier than off and than DLSS (a test on 2026-12-21), while the log's timing of
that session said 2.8 to 4.5 ms of the graphics card a frame with DLAA at 144 Hz, at 2468 x 2740 for each eye. The
bench says what DLAA's own parts should take there: about 1.9 ms on the graphics card and 0.15 ms on the processor.
That session's timing had one number for the whole frame; the timing now has the parts. What to look at in a session
with DLAA, off and DLSS in the same place:

- Frames a second against what the headset wants: whether frames are late at all, and in which setting.
- `gpu_smoothing_left_ms` and `gpu_smoothing_right_ms` against 0.87 ms: longer means the graphics card was given to
another
  program in the middle of them, the compositor most likely, which SteamVR's frame timing then shows too.
- `queue_ms`: how long the frame waited for the graphics card before it began.
- `gpu_eye_first_ms` and `gpu_eye_last_ms` with DLAA and with off: the game draws the same pixels, so they should be
  the same; with DLSS they should fall with the pixels drawn.
- `smoothing_ms`, `copies_ms`, `submit_ms` and `headset_ms`: whether the render thread waits somewhere with DLAA that
  it does not without.
- Whether it is the time at all: DLAA gives what moves on its own the motion of something that stands still, and the
  cab's inside by a guess of its depth (`docs/architecture.md`), which can show as smearing while the head or the
  machine moves, and feel like late frames.
