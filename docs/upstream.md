# Upstream findings

What the reference mods found out that can help us, by backlog item. These are leads, not decisions: look into each
one, and compare the solutions, before using it. Remove a note once its item is done.

## Keeping it up to date

At the start of each session, in a clone of DirtTownVR's `main` branch:

```text
git pull
git log --oneline <reviewed up to>..HEAD
```

Read what is new, note what matters to us below, and update this table.

| Mod | Reviewed up to |
| --- | --- |
| [DirtTownVR](https://github.com/Laffer/DirtTownVR) by Laffer | `b150bf4` (v1.1.6, 2026-12-20; nothing new on 2026-12-23) |
| [dirttown-vr-mod](https://github.com/ecke101/dirttown-vr-mod) by ecke101 | `6903c5e` (1.8.0, 2026-12-20); no longer followed since 2026-12-23 (product owner: too far behind) |

To see DirtTownVR in the game: `cmake -S . -B build -A x64` and `cmake --build build --config Release` in its clone,
then its launcher, `build\Release\DirtTown vr launcher.exe`.

## The game's memory

- dirttown-vr-mod 1.8.0 (`df9dfba`) supports build 27535554, the game's update of 2026-12-20: its machine and job
  lists became a pointer and a count, as ours has known since sprint 12.
- dirttown-vr-mod reads the game's world through a table for each build (`vr/game_builds.cpp`): the player's machine,
  loaders, dozers, the equipped tool (world `+0xa58` in 27366926), and on a dozer its grade hold and tilt lock. It
  calls the game's own functions too: whether the player walks, find the loader or dozer, select a tool. Its functions
  are known by size and hash with their addresses blanked, which needs a new table after each game update (a script
  of its own prepares one); ours are found by the shape of their code. Our notes: `docs/game-memory.md`.
- dirttown-vr-mod knows a menu from play by Dear ImGui's `WantCaptureMouse` and `WantCaptureKeyboard`, and by the
  pause menu's flag in the play screen's code. Both mods tell the cab view from the chase view by the camera's near
  distance; neither reads the game's view mode, which we read and set since sprint 11.
- DirtTownVR follows the game's run log (its path is in `%APPDATA%\Dirt Town\dirttown.log`) to know when a site is
  loading (`site '...' loaded in`), and which tool is in hand.

## Performance

- DirtTownVR v1.0.35 (`4956d43`) removed a hitch every 3.3 s: a summary written every 300th frame. v1.0.36 (`9f25e14`)
  removed GPU waits of about 5 ms a frame with more command allocators (3 to 16) and upload buffers (1 to 3). v1.0.32
  copies from write-combined memory with streaming loads. Worth checking for the stutter items.
- DirtTownVR v1.0.34 has its own horizontal and vertical field of view; a narrower one also renders fewer pixels.

## Quality of life

- DirtTownVR v1.1.3 to v1.1.5: cab body sway, "stay level on slopes", the cockpit always locked to the seat, a
  launcher that updates itself with signed updates, French, German, Spanish and Italian.
- dirttown-vr-mod 1.7.0 to 1.7.1: works with the Dirt Town Mod Loader's patched play screen (`mod_loader.hpp`), blocks
  play controls while a menu has the input, reconnects OpenXR after an interrupted frame, supports staging build
  27489676.

## Monitor

- DirtTownVR's mirror has three modes: nothing, one eye (default) and both eyes side by side. The eye's middle is
cropped
  to the window's shape, as ours is. Each is one or two blits, so a choice would cost nothing.

## On foot

- With the camera hook, the game's direction follows only the mouse and stick: walking and tools no longer follow the
head.
  Ours (sprint 14, `walk_where_you_look`): the game's camera is left alone, and the two walk controls are turned by
  the head's turn as the game reads them (`docs/game-memory.md`, "The walk on foot").
- **Aiming** (read on 2026-12-20, for `aim_from_eye`). Neither mod makes the tools aim where the player looks.
  - dirttown-vr-mod does nothing for it: its `aim` is the VR controller's pointer on the menu panel
    (`vr/xr_input.hpp`). It knows the tool in hand (the world's `equippedTool`) and changes it with the controller
    (`vr/tool_belt.hpp`).
  - DirtTownVR tried four ways, by its CHANGELOG. v1.0.9 and v1.0.10: a ring in the world where the game's mouse ray
    meets the scene, read from the depth buffer. v1.0.11: "tools aim where you look": the depth at the middle of the
    view gives the point looked at, and the game's mouse point is put where that point is on the game camera's screen.
    Removed in v1.0.12: "the game does not aim the spray can with the mouse point the mod set, so the spray did not land
    under the ring"; the ring itself, kept for the spray can, went in v1.0.16. v1.0.25 and v1.0.26 moved the mouse point
    again, as a crosshair offset, and v1.0.27 found why nothing moved: "the game does not aim the spray can at the mouse
    in play: it sprays along its own direction". Since v1.0.28 (its `aim_math.h`), still in v1.1.6: the game aims as it
    does, "along its own camera's centre line, starting at its own camera", and a yellow ring shows where that line
    meets the scene: 64 points along it, each compared with the left eye's depth buffer, two or three frames behind;
    v1.0.29 hides the game's own crosshair under it. The player aims with the ring, by turning the game's camera with
    the mouse.
  - Ours (`docs/game-memory.md`, "The aim on foot"): the game's code confirms DirtTownVR's finding, one ray from the
    camera's place along its direction, set by one function in each frame; we give that function the player's line of
    sight, so no depth is read and nothing is drawn. If the headset test shows a mark is wanted, DirtTownVR's ring is
    the model: where the ray meets the scene, from the depth buffer.
- Game build 27366926 (2026-12-14) changed the code that dirttown-vr-mod finds by signatures; its commit `8fe79b5` has
  the new ones, and shows what moved.

## Menus, dialogs and HUD

- dirttown-vr-mod shows the game's HUD in VR since 1.6.0 (`06c3cc1`): the HUD's windows are grouped by ninth of the
  screen, enlarged and pulled towards the centre as groups, so they do not overlap. It is hidden by default and toggled
  by a key (`d2d016f`).
- In play the game keeps the mouse in relative mode and draws its own cursor for tools; Windows' cursor is shown only in
  menus. The cursor on a floating panel and the spot a tool hits drift apart, because the game aims from its own camera.
  DirtTownVR's tries at a marker and at aiming where the player looks are under "On foot".

- DirtTownVR gives the game's HUD the monitor's shape when the 3D view has another one (v1.0.22). Ours has it already:
  the window keeps its size.

## Messages in the headset

- dirttown-vr-mod draws its notices (`vr/headset_hud.hpp`) with Windows GDI into a 512 x 136 bitmap, shown 1.5 m ahead
  and 0.32 m below the middle of the view, fixed to the head, with the runtime's own eyes so it stays at a comfortable
  reading depth.

## Outlines

- DirtTownVR v1.1.6 (`f0a1588`, its `outline_math.h`) scales the game's outline width by the eye's vertical view
  against the game's own on a monitor (55 degrees): `own * (1/tan(eye's half view)) / 1.921 * percent / 100`, never
  wider than the game's own, at least a pixel; 100 % by default, 50 to 300 % as a setting. On a Valve Index that is
  about 0.36 of the game's width. Its test works the geometry of the game's ring of 8 taps for a 3 cm grade stick at 1
  to 8 m and finds the outline whole at 100 %. Ours scaled the same way (`pictureScale`), then to a third, from a
  screenshot of 2026-12-16 with double lines beside distant pickets: about 0.12 of the game's width, so 1 pixel, the
  least, in the product owner's log, and lines that thin flicker while the head moves (shimmering on vehicles,
  2026-12-21). Our launcher's outline width (sprint 14) is that share: its 100 % is DirtTownVR's 100 %. To try in the
  headset: 100 % against the third, on vehicles and on distant grade sticks.
- DirtTownVR v1.1.6 hides serial numbers and the Windows user name in its log report. Ours leaves the user folder out;
  the mod's log names no device serials.

## Smoothing edges

- DirtTownVR had its own edge smoothing in the style of SMAA for each finished eye image (v1.0.2: off, low, high,
  ultra; 0.3 to 0.5 ms of the graphics card for an eye of 4472 x 1872 on an RTX 5090, with its downscale), made it off
  by default in v1.0.4 and removed it in v1.0.5: it ran after the game's own FXAA and "made little visible difference
  in testing". What it kept is a sharp downscale of a picture drawn above 100 %. Ours (sprint 14) is SMAA's
  reference implementation, as a setting, in the place of the game's FXAA.
- dirttown-vr-mod has a smoothing over frames (TAA), off by default (`vr/temporal.hlsl` and `vr/inject.cpp`, read at
  1.8.0): each eye's camera is shifted by less than a pixel, eight shifts in turn (Halton 2 and 3); one pass takes each
  pixel's place in the frame before from its depth (the alpha of the game's image of normals and depth) and the two
  cameras, drops the history where the depth there differs or the place is outside the picture, holds it to the colours
  of the nine pixels around, as the game gives no motion of its own, and mixes 65 to 88 % of it in, less the faster the
  pixel moves; a history of colour and depth for each eye. A lead for the step after SMAA (`docs/product.md`, Quality,
  item 1, way 3).
- Read again for our DLAA (sprint 14): the history counts only for the frame just before and a camera less than 2 m from
  where it was, and is dropped on recentering, on the horizon lock's key and on a change of the eyes' distance; ours has
  the same kind of rules (`isCut`), and DLSS keeps the history itself. It takes depth from the game's image of normals
  and depth, in metres, where ours copies the game's depth image, which DLSS wants. It has one motion for every pixel,
  the camera's, and nothing for the inside of a cab, which moves with the player: its clamp to the colours around hides
  the error; ours gives pixels near the seat the seat's motion. Neither has the motion of machines that move on their
  own.

## Mirrors

- DirtTownVR lets the cab mirrors follow the head (v1.0.22, its `mirror_math.h`): the game reflects each mirror from its
  camera's position, and a shear of the scene along the mirror corrects that for the eye's position.

## Camera modes

DirtTownVR's cab view is very stable. It takes the cab's place and turn from the machine's own parts, not from the
game's camera:

- The game gives each part's place relative to the camera, in world axes, in two ways: a 240 byte block for single
objects
  (floats 0 to 15 the view-projection times the object, 16 to 31 the object's matrix, by columns), and a storage buffer
  for machine bodies (rows of 24 floats, the first 12 a 3 x 4 matrix by rows).
- The cab's parts are those that keep still around the camera: within 3 m, at least 5 with the same turn (0.026 rad).
Their
  places in the cab are remembered, and each frame the parts vote for one place and turn (within 0.0035 rad and 1.2 cm);
  a part that disagrees for long is dropped. Machines with a turning upper body need the group that turns with the seat.
- Guessing the cab's movement ahead shook the view: the game moves machines in steps of its own 60 Hz clock, uneven at
the
  headset's rate. Best is the place from the parts of the same frame. Since we call the renderer ourselves, we may know
  the parts before we choose the camera; then no smoothing and no guessing is needed.

Our own findings in the game's program (build 27366926), by the names of its settings; not yet seen at work:

- The figure's head, neck and spine each take a share of a look to the side and up (`figure.look_head`,
  `figure.look_neck`, `figure.look_spine`, `figure.look_pitch_neck`, `figure.look_pitch_spine`), and beyond an angle the
  body leans (`look_back.from_deg`, `look_back.side_m`, `look_back.forward_m`, `look_back.up_lean_deg`).
- The seated figure has idle movements (`figure.sit_idles`, `figure.sit_look_idles`) and a setting for its eye
  (`figure.sit_eye`).

The developers' modding manual (in the example mods zip on their Discord server; the README, with the game's dozer,
hauler, truck, loader and excavator as readable examples) describes every key of a machine's file. A model's parts that
only the cab view shows are listed there under `inside`.

Others:

- A seat position forward or back, for all vehicles and per vehicle (DirtTownVR v1.0.20, v1.0.21). It moves along the
  cab, not where the head points.
- Eye height in the cab, for all vehicles and per vehicle, and not drawing the driver, also not in mirrors and shadows
  (DirtTownVR v1.0.23).
- It dropped dynamic resolution (v1.0.23): every change of size stalled the picture.
- Holding the seat still and keeping the cockpit view through a camera recenter came from our fork; both are in
  DirtTownVR since v1.0.18.

## rubezagel's camera work on DirtTownVR

Read on 2026-12-17: his copy of DirtTownVR v1.0.23 with camera changes, and a separate camera analyzer. Learned from it,
nothing copied; he has not been asked about its terms. By his own notes much of it still has to be tested in the game.

- **The game's controls for looking around** each have a name for a kind of machine: `player.look`, `loader.orbit`,
  `dozer.orbit`, `excavator.orbit` and `machines.orbit`, in `bindings.toml`, with a second one for the gamepad's other
  layer (`pad_alt`). By default: the mouse and the arrow keys, and the right stick; in an excavator the mouse and the
  d-pad. `player.camera` (C) changes the view.
- **A third person camera of its own:** it follows the player's or the driver's figure from 10 m behind and 3 m above,
  always level. Looking up and down changes its height instead of tilting it. An idea for comfort on foot and outside a
  machine.
- **A free camera** (F7): it starts where the view is, stays there, and moves only while Alt is held. Turning goes
around
  the player's head, so the world does not swing when the player has moved from the middle of the room.
- **World scale**, 0.1 to 30: how large the player is in the world.
- What the game leaves out as out of sight has to follow such a camera; he hands it to the game's renderer, as we do.
- **Looking away** makes the game stop drawing the player's figure, so that is no sign of having got into a machine.
- Nothing on the place of the view in a cab. The analyzer looks for the game's camera in its memory from outside, which
  we do not need: the mod is given it.
