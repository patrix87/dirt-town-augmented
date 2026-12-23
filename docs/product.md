# Dirt Town VR: product

## Product Goal

Anyone with a PC VR headset can install Dirt Town VR in one step and play the whole game comfortably in VR: on foot,
in every machine and in the menus. When a game update breaks it, the fix ships in one session.

## Scope

### Done (v0.1.0 to v0.3.0)

A launcher that finds the game, checks the VR software and starts the game with the mod, with every option of the mod,
keys and gamepad buttons, in English, French and German; OpenXR on the game's own graphics device, at the resolution the
runtime asks for; stereo with the game culling for the headset, and the corners the lenses hide not drawn; head tracking
and recentering; the view fixed to the cab's seat, with a level horizon as an option (F6) and the seat's bounce off;
first person on foot (F7) and the cab view on getting in; menus, dialogs and the HUD on a panel with a large cursor; the
dominant eye in the game's window, in its shape; the player's machine, seat and walker read from the game's memory;
hooks found at runtime, with the log naming what was not found. Details in "Done, by sprint" at the end of the backlog.

### Essential, still open

None: what is essential is done. An update in the launcher is a wish, never automatic (Quality of life,
item 6).

### Nice to have (later releases)

- VR motion controllers, for the mod's actions too: their bindings beside the keyboard's and the gamepad's
  (`src/common/keys.h`), read through OpenXR actions. dirttown-vr-mod has full VR controller support (not tried yet by
  the product owner, 2026-12-20): read how first.
- A world scale, and a camera the player can fly around with.
- Linux through Proton. The mod stays a Windows DLL there; keep the launcher portable when it costs little.
- Foveated rendering.
- SimHub motion and force feedback, probably as a separate mod.

### Out

Music player, the demo, the OpenVR backend, performance overlay, image dump, the flat edition (Laffer's separate
no-VR launcher for SimHub players; the mod's own flat mode, from the same launcher, is in release 1.0.0).

## How we work

- The product owner is Patrick; Claude is the development team.
- A session is a sprint: one sprint goal, one done increment, on its own branch.
- Continuous delivery: merging an increment's pull request into `main` releases it, with a new version and the pull
  request's description as release notes (see "Branches and releases" in `AGENTS.md`). Releases are on since the first
  beta (2026-12-18); a pull request labelled `release:skip` is merged without one. The downloads are the installer,
  `dirt-town-vr-setup-vX.Y.Z.exe`, and `dirt-town-vr-vX.Y.Z.zip`, with our own name everywhere.
- QA: the product owner tests in game and in the headset (Windows 11, Valve Index, SteamVR); the development team
  starts the game only when asked, and says what to check for each test.
- Test platform: Windows 11 with a Valve Index on SteamVR. Other headsets and runtimes are supported through OpenXR
  but not tested by us; player reports and logs cover them.
- Laffer's DirtTownVR (MIT) is the reference for how things can be done; ecke101's dirttown-vr-mod (MIT) was one until
  2026-12-23, when the product owner dropped it as too far behind. Learn from them, then implement it cleanly; never
  copy code as-is. Both are credited in the licence notices.

## Definition of Done

- Builds with warnings as errors, unit tests pass, CI is green.
- All our code is checked by a tool where one exists (C++, Python, Markdown, CI workflows, repository checks) and the
  lint is clean. The repository starts with no lint debt and keeps none.
- Unit tests where they pay off, mainly pure logic; no coverage target. A change players can see is tested in the
  headset by the product owner.
- Functions stay under 80 lines and complexity 25; files are split by concern.
- Docs change in the same commit: `README.md` for players, `docs/architecture.md` for developers. No dead code.
- One topic per commit, and no AI attribution anywhere.
- A pull request whose description tells players what changed, merged into `main` by the product owner or at their
  word, which releases it.

## Current sprint

Kept up to date during the sprint, so work can resume after an interruption: the goal, the decisions, the steps done.

### Sprint 15: the first-person camera, the launcher's tabs, the outlines by type

Branch: `sprint-15`, from `main` after v0.4.0 beta (2026-12-22).

**Goal:** first person on foot behaves as a head over the walker: it tilts and turns in place, level with the horizon,
and stands still while the game's circular menu is open; the launcher has three tabs, Comfort, Graphics and Keybinds;
the game's outlines can be set by type; F4 goes through every DLSS choice and names it.

Asked by the product owner after playing v0.4.0 beta (2026-12-22), in his order: (1) the first-person camera: it tilts
while the circular menu is open, where it does not turn (it should stand still); and a tilt also moved the eyes forward
and back on an arc around the walker (they should stay above the walker's middle, only tilt and turn, always level); (2)
F4 does not go through the DLSS choices, and its message says only "DLSS"; (3) a Graphics tab: the launcher in three
tabs, Comfort, Graphics and Keybinds; (4) the outlines by type (the black ink, the white edge of what the player is
about to use, the coloured highlights): a width for each from 0 (none, as the 0 % he liked, removed in sprint 14),
around or on the edge for each, and a width that scales with distance as an option. The outside tester checks the pedals
(SDL 3.4.16). Then (5) the machines' mirrors look zoomed in, and follow the head, but not quite. After testing the
outlines (2026-12-22): keep the widths; take out the place, "thinner far away" and real size; (6) a box for no black
outline around grade sticks; and maybe none on vehicles, or on the terrain and nature (asked, see below). Then (7)
more realistic mirrors: they are "way too tight, like looking into binoculars"; and after trying them, (8) mirrors
turned out by default and by keys, up and down too, seen from the headset's eye.

Steps: [x] the eyes above the walker while the view tilts: the offset to the eyes is turned with the heading only, not
the tilt (unit tested; not tested in a headset yet), [x] still while the circular menu is open: the game's action wheel
is read from the game's memory, a local variable of its play screen, and while it is open the mouse, the stick and the
arrows do not move the view, on foot and in a cab (`docs/game-memory.md`, "The action wheel"; from the game's code only,
unit tested, not tested in a headset yet: with `debug = on` the log says `stereo: the game's action wheel is open` and
`closed`), [x] F4 through the DLSS choices after DLAA, Ultra Quality to Performance, and the message names each (unit
tested; not tested in a headset yet), [x] the launcher's tabs: Comfort (first person and its options on foot, horizon
lock, looking around in the cab, the hidden driver, the seat's travel, the dominant eye), Graphics (resolution, smooth
edges, the lens mask, anisotropic filtering, the outlines) and Keybinds; the checklist, the language, "keep the launcher
open", the detailed log and the two buttons are outside of them; the window is 900 x 960 (840 until the mirror keys),
and the test that draws it (each tab in English, French and German) fails when a tab would scroll, [x] the outlines by
type (below; checked on the graphics card against the game's shader; the widths tested by the product owner, the rest
taken out after that test), [x] no black outline around grade sticks (below; checked the same way, not tested in a
headset yet), [x] no black outline on machines, or on the ground and nature (below; checked the same way, not tested in
the game; replaced by the sliders below), [x] the black ink's width by type, a slider each for everything else,
machines, the ground and nature and grade sticks (below; checked the same way, not tested in the game), [x] the
mirrors (below; unit tested, not tested in a headset yet), [x] wide mirrors (below; tested by the
product owner), [x] mirrors turned and curved, with keys (below; unit tested, not tested in a headset yet), [ ] headset
test.

**The mirrors** (2026-12-22). The game draws each mirror's picture in a pass of its own before the scene, from the eye's
place reflected in the glass, with a camera that has the game's projection (its shaders `mirror_vs` and `mirror_fs`: the
glass looks each of its points up through that camera's matrix). So each object in a mirror's picture comes with that
camera's matrix times its place, which looks to the mod like the view's times an object's place: the mod moved them to
the eye's view as it does in the eye's picture, which enlarges the mirror's picture by as much as the game's view is
wider than the eye's and moves it with the head's turn and lean, while the glass looks it up as the game drew it: what
the product owner saw, as far as the game's shaders and the mod's code tell (to be confirmed in the headset). Now,
in a pass with a colour image and a depth image of another size than the scene's, the objects stay as the game drew
them (DirtTownVR found the mirror passes so: square, before the scene); the eye's own view is still put in. The log
says once `stereo: the game draws a camera of its own into ...`. Nothing more a frame (one comparison a pass).

**Wide mirrors** (2026-12-22). In the headset the flat mirrors were "way too tight, like looking into binoculars"
(product owner). They were flat because the mod set the game's `machine.mirror_wide` (3) and
`machine.cab_mirror_wide` (2) to 1 since the first beta, as the game's wide ones looked wrong with two eyes, most
likely the objects in them moved, fixed above. A slider in the Graphics tab, **Wide mirrors**, a share of the game's
widening. Tested (product owner, 2026-12-22): 200 % "kinda the minimum"; the projection odd, things seem to go further
as the head comes closer, not like real mirrors; and the main issue, the mirrors point inwards too much: fixed once
for everyone, or keys to turn them, and up and down too; and the mirror aligned with the headset, not the driver's
head.

**Mirrors turned and curved** (2026-12-22). The game's mirror is drawn from a camera nearer the glass than the eye's
reflection: from each eye the world in it is at a distance that changes with the eye's, and moves a third as much as
the head, which is the odd projection. The mod now changes each mirror's picture (`docs/architecture.md`, Mirrors): from
the eye's own reflection, as a flat mirror, then squeezed towards the glass as a real convex mirror is, as wide from
1 m as the game's, and turned about the glass's axes. Both are done once for everyone (10 degrees further out than the
game's, the slider at 200 % by default, 0 to 400 %) and with keys: Mirrors Out, In, Up and Down, Ctrl and the keys
that move the eyes by default, held, 5 degrees a second, kept for each kind of machine. The launcher's window is
taller for the four keys. The maths unit tested on a mirror built as the game's; not tested in the game or a headset:
which pass is which mirror is found by matching its view block's last row with the glasses of the last scene, as
DirtTownVR does, from the game's shaders and DirtTownVR's notes. Cost: on the processor each block of a mirror's pass
copied and looked through (a few hundred small blocks a frame); nothing on the graphics card.

To test, in a truck with mirrors (`debug = on` not needed):

1. The log says `mirrors: the picture of mirror 1 is changed: the glass ... m from the eye`, and no
   `the game draws a picture out of no glass`.
2. The mirrors are wide, the world in them smaller and a little behind the glass; it stays put as the head comes
   closer or leans, as in a real mirror, the same in both eyes.
3. They point 10 degrees further out than before; Ctrl+Home and Ctrl+End turn them out and in, Ctrl+Page Up and
   Ctrl+Insert up and down; on letting go a message says how far, and another truck of the same kind has the same.
4. Nothing in the mirrors flickers or is cut off; the cab, the windows and the scene as before; the frame rate holds.

**Each mirror on its own, nothing cut off** (2026-12-23). The product owner's test of the turned and curved mirrors:
the pickup's mirror in the middle turned with the side ones, so each mirror needs keys of its own (his choice: four keys
and three modifiers, Ctrl for the left mirror, Alt for the right one, Shift for the middle one); and grey zones in the
mirrors when turned out, and the ground behind the truck not drawn. The cause: the game cuts off what is behind its
glass's plane, and with the view turned a wedge of the world fell behind the unturned glass; and it draws only what its
own, narrower, mirror camera sees. Built: the arrows (Mirror Left, Right, Up and Down in the Keybinds tab, with a note
under them) turn the mirror the modifier held picks, and the view does not turn meanwhile (the game does not see those
keys); each mirror is known by where it is across the machine; the side mirrors start 10 degrees further out, the
middle one as the game has it; the turn is the reflection in the turned glass, exactly; the game's cut is moved to the
turned glass; and the game draws each mirror 5 times as wide as shown. Unit tested (the cut on both sides of a turned
glass, the places, the modifiers); not tested in the game. Cost: on the graphics card, more of the world drawn in each
mirror's pass, not measured; on the processor, one more call in each keyboard read.

To test, in the pickup:

1. The log says, for each mirror once, `mirrors: the picture of mirror N, the left one` (or `middle`, `right`) with
   how far to the right of the eye it is: the place right for each mirror; no `the game draws a picture out of no
   glass` (if it does, it says where the picture looks: send the log).
2. Ctrl with the arrows turns only the left mirror, Alt only the right one, Shift only the one in the middle; the view
   does not turn meanwhile; the arrows alone still look around; a message says how far on letting go.
3. Turned far out, no grey wedge and the ground behind the truck drawn.
4. The frame rate with the mirrors in sight and away from them: with `debug = on`, the renderer's time per eye in the
   log's `timing` lines.

**The left mirror showed the middle one** (product owner's test, 2026-12-23: "in the pickup truck the left mirror
display also the center mirror image"; the places were right in the log: left -0.62 m, middle 0.48 m, right 1.52 m).
The cause: a mirror's pass was matched to its glass by the way its picture looks out only, and the pickup's left
mirror and its inside one look out nearly the same way, so a small turn of the machine since the last frame was
enough to take one for the other; and the mirror was picked once, at the first view block of a pass, which is wrong
for a pass that draws more than one mirror. Fixed: the pass's whole view-projection is matched with the one each glass
was drawn with in the eye's last scene (it holds where the glass is, as well as its way), within 5 % of its largest
value, and a mirror is picked again at each view block of another camera. Unit tested with the pickup's two glasses
one degree apart; not tested in the game. Cost: 16 comparisons for each glass at a mirror's view block: nothing. To
test: in the pickup, each mirror shows its own picture, turned with its own keys.

**Twelve mirror keys** (product owner, 2026-12-23: the mirror keys "pre-mapped as 12 separate entries: that is so much
more obvious and simple"). Each mirror has four actions of its own, left, right, up and down, the arrows with Ctrl for
the left mirror, Shift for the middle one and Alt for the right one, each a key combo the player can change like any
other, in a grid under Mirrors in the Keybinds tab (a row for each mirror, a column for each way). The four shared keys
and the modifier that picked the mirror are gone; their names in an older settings file are left out. Gamepad buttons
for the twelve are not in the grid, to fit the window, and can be set in `DirtTownVR.ini`. Unit tested; not tested in
the game. Cost: none in a frame beyond reading twelve more actions (bits). Kept (product owner, 2026-12-23): the arrows
with Ctrl, Shift or Alt by default; Home, End, Page Down and Delete with them were proposed instead and rejected, as
they are the keys that move the eyes.

**Improved mirrors, a choice** (product owner, 2026-12-23: "leave a checkbox to use improved mirrors (GPU Heavy
warning) this way people can enjoy the game with less lag if they have a bad computer. The game also gives an option
to disable mirrors entirely."). A box in the Graphics tab, beside Wide mirrors, which it greys when off: "Improved
mirrors (heavy on the graphics card)", `improved_mirrors`, on by default. Off, the mirrors are as the game makes them:
no hook on their widths (no five times wider drawing), no change of their passes and no copy of their blocks (only the
eye's own view where a block has it, the first mirror fix), and the mirror keys do nothing (the game sees them). The
fake game's smooth run has it off and checks the game's own widths. Cost: none when off; when on, as measured in the
headset. To test: off, the mirrors as in the game without the mod, the log says `mirrors: as the game makes them
(improved mirrors off)`, and the frame rate with mirrors in sight against on.

**The outlines by type** (built 2026-12-22, cut down after the product owner's test the same day). The launcher's
Graphics tab has a width for each of the three types the product owner sees: the black ink (the game's kind 4 marks,
grade sticks and the spot the tools aim at, and the dark lines along every other edge), the white edge of what the
player is about to use (kind 1) and the coloured highlights (kinds 2 and 3); and a box for no black outline around
grade sticks. In `DirtTownVR.ini`:

- **Width**, 0 to 100 %, 80 by default: `outline_width` (the ink's, the setting there was), `outline_white_width`,
  `outline_colour_width`. As before it is a share of the game's width in whole pixels, at least one, so 1 to 100 % is
  one pixel at most headsets' resolutions; **0 is none of that type**, the 0 % the product owner liked, now for each
  type apart. "The width sliders are really neat" (product owner).
- **No black outline around grade sticks**, `outline_sticks = off` (on by default): asked after the test ("set black
  outline on grade sticks to 0 %"). The ink's ring, which only finds kind 4, is not walked, and the ink along every
  other edge leaves out the pixels of kind 4 beside it, so nothing is drawn beside a stick and every other line is as
  before. Kind 4 is also the round spot the tools aim at, which loses its outline too; the dark ring the game's ground
  shaders draw around it stays.
- Tried and taken out after the test (icebox): the place of each type (around things or on the edge: "only makes stuff
  harder to see"), "thinner far away", and lines of real size ("it does not look good ... it's just what it is"). A
  file of v0.4.0 with `outline_ink = off` still reads as the ink's width of 0; its `edge` is ignored.

How: one shader of the mod's for every choice, in the place of the three there were. The ink's width stays where the
game has its one width (its ground shaders draw the dark ring of the tools' spot with it); the other choices are one
number in a float of the game's view block that none of its 63 shaders with that block reads, written with the constants
the mod replaces anyway, only when the game got the mod's shader. With another build of the game's shader the game keeps
its own, and every outline has the ink's width.

Checked with `py -3.12 tools/outline_check.py`: the copy without the choices and with the game's ring is the game's
shader in 28 pictures, no difference; 25 copies with one number changed all fail; what the mod ships, with one width and
the ink around sticks, is that shader with the mod's ring in 40 pictures, no difference; each type on sticks of its
kind: none of the 450 pixels of the sticks and 1056 beside them, at 0 none anywhere, and every pixel of the other two
types as before; a width each of 1, 2 and 3 pixels puts each type where that width does; without the ink around grade
sticks none of the 1056 pixels beside them in front of a wall is drawn, the 1220 pixels that change in the other
pictures are all next to a stick, and sticks of the other kinds are as they were; 6 copies with one change in those
parts all fail.

Cost a frame: on the processor a few sums each time the game gives its view block. On the graphics card, an eye, at 2016
x 2240 on the RTX 4090 (rough, `--time`): the game's own pass 0.27 ms; the default, one width, 0.27; without the ink
around grade sticks the same; no ink 0.24; no outlines 0.19; two widths 0.34, three 0.43 (a ring of 8 reads for each
other width; only above some 3300 pixels of height do shares give different widths).

Tested by the product owner (2026-12-22): the widths, as above. Still to test: **no black outline around grade
sticks**: sticks and pickets near and far have no dark line, every other edge (machines, buildings, the ground) has its
line as before, and the log says `outlines: ... the black ink 80 %, not around grade sticks; ...`.

**No black outline on machines, or on the ground and nature** (asked after the test, 2026-12-22, "yes go" to the
investigation): two boxes, `outline_vehicles = off` and `outline_nature = off`. The outline pass cannot tell them
apart: in the image it reads, every ordinary thing has a normal of length 1, a machine part, a building and a tree
alike (`part_fs`, `mesh_fs` and `tree_fs` write it so, `dxc -dumpbin`), and the marks of machine parts are in the
game's part rows, not in a draw's constants. What was found instead: only `outline_fs` reads that image, of the game's
135 shaders; the game names each pixel shader as it makes it; and SDL sets the blend constant to 1 as each pass
begins. So the mod notes the pixel shaders of machines (`part_fs`, `part_fade_fs` and the meshes with a machine's
paint and glass) and of the ground and nature (the terrain, the soil's clods and grains, the trees and logs, the rocks,
the grass and the water) as the game makes them, and makes their pipelines scale the normals they write by the blend
constant, which it sets to 1/64 in the eyes' scene passes. Its outline shader takes such a short normal as a quieted
thing's, makes it whole again, so the marks stay (the white edge of the truck about to be used), and draws no ink on it
nor against it. Off, nothing changes; on, one call a scene pass and a blend where those things are drawn.

Checked with `tools/outline_check.py`: with the left half of each picture quieted, no ink there but the lines around
marked things, every white and coloured pixel as before, nothing changed beyond the reach of the ink, and beside the
half no pixel with more ink than before; the bit alone changes nothing; 11 copies with one change in the choices all
fail. Unit tested: the shaders by name, and the settings. Not tested in the game: which draws really are machines and
nature is a guess from the shaders' names. To test, in a headset, each box on its own:

1. **The log** says `outlines: ... the white edge ...` as before, and no line `outlines: a pipeline of ... cannot be
   quieted` or `SDL refused a quieted pipeline`.
2. **No black outline on machines:** the trucks and loaders have no dark lines, outside or in the cab, also where they
   stand against the ground or the sky; buildings, poles and figures keep theirs; the white edge of a truck about to
   be used is still there. Are the wheels, the bucket or anything of a machine still outlined (it would be drawn with
   another shader: `mesh_fs`, buildings and single objects, was left out)?
3. **No black outline on the ground and nature:** no dark lines on hills, holes, piles, trees, rocks or water; the
   machines' lines along their edges against the ground go too (no ink against a quieted thing), their lines inside
   stay. Grade sticks keep theirs (their own box).
4. **The frame rate** as before.

**The black ink's width by type** (product owner, 2026-12-23: "I still want to split the outlines by type with
different sliders too"). The three boxes above become sliders: the black ink has a width for everything else (the
setting there was, `outline_width`), machines (`outline_machines_width`), the ground and nature
(`outline_nature_width`) and grade sticks (`outline_sticks_width`, kind 4: the sticks, pickets and the spot the tools
aim at), beside the white edge and the coloured highlights; 0 % is none of that type, as a box did, and also no line
against it. A file of the builds with the boxes: a box's `off` gives that type 0, `on` the default.
Built so (`docs/architecture.md`, item on the outlines): each pixel draws the black ink of edges at the width of its
own type, read from its own place in the normals image, so no more reads; grade sticks keep their ring. Machines and the
ground and nature are told apart in that image by their pipelines, only when their width differs from everything
else's: a machine's normal 64 times as short (the blend constant, one call a scene pass, as the boxes had), the
ground's and nature's depth negated (a blend that needs no constant). A second scale, 1/1024, was tried first: it
failed the check, as a machine's thing without a normal, scaled, falls where the ground's would be; a depth is never
below 0. The choices are one number of 6 widths and a bit, whole in a float.
Checked with `tools/outline_check.py`: the same as the game's shader with one width, 25 of 25 faults of the game's
parts caught; with the left half of each picture tagged as machines, then as the ground and nature, their type at 0
gives no ink on them but the lines around marked things, their marks as before, and at 2 pixels the ink on them as on
untagged things at 2 pixels; 13 of 13 faults in the choices caught (a fourteenth, the test that skips a pixel of no
width, only saves work: such a pixel is compared with itself and gets no ink). Cost on an RTX 4090 at 2016 x 2240: the
default 0.27 ms, as the game's 0.28; the black ink's widths nothing more; a second and third ring width 0.34 and 0.42.
To test, in a headset:

1. **The log** says `outlines: the game draws them with the mod's shader ... the black ink 80 % on everything else, ...
   on machines, ... on the ground and nature` with your widths, and no line `outlines: a pipeline of ... cannot be
   tagged` or `SDL refused a tagged pipeline`.
2. **Each slider changes only its type:** machines at 0 (no dark lines on trucks and loaders, nor against them;
   buildings, poles and figures keep theirs; the white edge of a truck about to be used stays), then at 100 % beside
   everything else at 50 %; the same for the ground and nature (hills, holes, piles, trees, rocks, water); grade sticks
   at 0 (no line around them) and at another width than the white edge.
3. Are the wheels, the bucket or anything of a machine drawn as everything else (another shader: `mesh_fs` was left
   out)?
4. **The frame rate** as before.

**Flat mode** (release 1.0.0, built while the product owner was away, 2026-12-23; not tested in the game): what the
mod adds that helps flat players works in the flat game too, launched flat or with the headset taken off. The product
owner: "headset on and off midgame already works fine, it's just that we don't apply our modded image to the flat
game". Steps, each its own commit: [x] the mod works on the frames without the headset: the scene drawn once from the
mod's camera (first person on foot and in the cab, the mouse looking around, up and down too), the keys, the tools
aiming along the camera in first person on foot, the player's figure hidden, the outline choices (they go into the
flat picture as into an eye's); [x] smoothing flat: SMAA, TAA, DLAA and DLSS on the flat picture (the fake game runs
flat with TAA; TAA, DLAA and DLSS show a frame later than the game would, as for the monitor in VR); [x] the
launcher's "Play flat": a second button beside "Play in VR" (the first renamed from "Start Dirt Town VR"), which needs
no VR software and starts the game with `DTVR_PLAY=flat`; [x] the mirrors flat: the improved mirrors, their keys
and the game's mirror passes inside the flat picture go through the same path as an eye's, with the camera at the
origin (nothing to build); [x] the headset off and on mid-game: each frame takes the flat path when the headset gives
no views, the VR path when it does (nothing to build beyond the flat path); [ ] product owner's test.

To test flat, with the build in `build/` (`py -3.12 tools/run_game.py` starts in VR; for flat, start the launcher,
`build/Release/Dirt Town VR.exe`, and press **Play on Desktop**):

1. The launcher: "Play in VR" and "Play on Desktop" side by side; "Play on Desktop" works with SteamVR closed.
2. The log, `build/Release/mod/DirtTownVR.log`: `flat: the launcher asked to play flat; the headset is not started`,
   `flat: the game is played flat, with the mod's choices` and `stereo: the flat picture: ...` once.
3. On foot: F7 to first person; the mouse turns and tilts the view; the walker's body is not in the way; the tools
   aim where the middle of the screen looks; the walk goes where the camera looks.
4. In a cab: the view at the driver's seat, the mouse looks around; F6 levels the horizon; the eye keys move it.
5. Smoothing: F4 through SMAA, TAA, DLAA and DLSS (and each DLSS from the launcher): edges smoothed, the picture
   whole in the window; the frame rate; the one frame of latency of TAA, DLAA and DLSS, if it is felt.
6. Outlines: the sliders change the flat game's outlines as the headset's.
7. Mirrors: wide, turned, and their keys, as in VR.
8. With "Play in VR": take the headset off while playing, then put it back on: the game goes on flat with all of the
   above, then back in VR; nothing breaks in the switch (DLSS changes the size it draws at).
9. VR as before.

Decided (product owner, 2026-12-23): in flat first person the mouse and the stick always tilt the view up and down, as
in a first-person shooter (no head to do it); "Play flat" a second button beside Play; flat smoothing over frames (TAA,
DLAA, DLSS and AMD FSR) shown a frame late, as it is made after the game's commands (accepted: one frame more between
the mouse and the screen, 7 to 17 ms; SMAA has none); the head offset moves the flat camera too (below, "The head offset
flat"). Still to confirm (development team, 2026-12-23): the flat field of view is the game's own; the recentering key
flat brings the view back ahead; with DLSS flat the game's textures are not made finer (only at a start with the
headset).

**AMD FSR, 4 and 3.1** (release 1.0.0, last; built while the product owner was away, 2026-12-23; not tested in the game
or a headset): four more choices of "Smooth edges", **AMD FSR Native AA**, **Quality**, **Balanced** and **Performance**
(`smoothing = fsr_native`, `fsr_quality`, `fsr_balanced`, `fsr_performance`), on every graphics card: AMD's one library
runs FSR 4 on an AMD Radeon RX 6000 or newer and FSR 3.1 on any other, and the log names which (`fsr: AMD FSR can run
here: ...` and `... with AMD FSR Native AA; AMD FSR (3.1.6) was made for them ...`). Built the twin of DLSS
(`docs/architecture.md`, Stereo view, item 10): the same picture, depth, motion and shift, plus the camera's near and
far planes, field of view and frame time; AMD's SDK 2.4.0 downloaded and checked by its hashes, its two DLLs (58 MB)
beside the mod, its MIT licence in the release. Steps: [x] a refactor first, the names DLSS and FSR share made neutral;
[x] FSR, in VR and flat, with F4 through every FSR after the last DLSS, the launcher's list, the fake game's run
(`dtvr_fake_game_fsr`, FSR 3.1.6 on the RTX 4090: the wall as smooth and steady as with DLAA) and the bench; [ ] product
owner's test; [ ] a tester with an AMD card for FSR 4, after the release (product owner, 2026-12-23). Measured on the
RTX 4090 (FSR 3.1.6, both eyes of 2848 x 3168): Native AA 1.97 ms against DLAA's 2.47, Quality 1.34, Performance 1.11
(`docs/performance.md`).

Decided (product owner, 2026-12-23): one family of choices named as AMD asks ("AMD FSR Native AA", no version numbers),
FSR 4 or 3.1 picked by AMD's library, not by the player; FSR 4 tested on a new AMD card after the release. Still to
confirm (development team, 2026-12-23): F4 goes through every FSR after the last DLSS (off, SMAA, TAA, DLAA, the DLSS,
the FSR, off); no exposure (the picture is the finished one, its colours as shown), no sharpening; the textures' mip
bias NVIDIA's (AMD asks for one level finer still); the shift with DLSS's signs (the other sign blurred the moving wall
in the fake game); the motion with DLSS's (AMD's documented convention; the fake game cannot tell it, FSR drops what
does not fit).

Risks: FSR 4 was not tried on an AMD card: its picture on the game's 8-bit, tone-mapped picture, its cost in VR (AMD's
figures: some 3 ms for both eyes on an RX 9070 XT, some 7 ms on RX 6000 and 7000 cards) and Windows 10 (FSR 4 wants
Shader Model 6.6; without it AMD's library should take FSR 3.1) are unknown; it is to be tested on a new AMD card after
the release (product owner, 2026-12-23), and until then the README says FSR 4 is not yet tested by us. FSR 3.1 has no
masks for transparent things here and may smear them a little. The release zip grows by some 33 MB.

To test, on the RTX 4090 (FSR 3.1):

1. In the launcher's Graphics tab, "Anti-Aliasing & Upscaling" lists the four AMD FSR choices; with **AMD FSR
   Quality** chosen, the log says `fsr: AMD FSR can run here: 3.1.6, ...`, `fsr: AMD FSR is ready` and `... with AMD
   FSR Quality ...` once.
2. In the headset: edges smoothed and steady while the head moves, as with DLAA; no trails behind the cab's edges when
   the head turns (the motion's sign), nor on what moves on its own beyond what DLAA shows.
3. F4 goes after the last DLSS through Native AA, Quality, Balanced and Performance, and names each; then off.
4. Flat ("Play on Desktop"): the same choices work on the flat picture.
5. The frame rate against DLAA and DLSS, with `debug = on` (the `timing` lines' "the smoothing over frames of the left
   eye").

**Review of 2026-12-23** (a read-only review of the day's work, then fixed while the product owner was away; not tested
in the game). Fixed, a commit each:

- Flat, TAA, DLAA, DLSS and FSR were told of a shift the picture never got: the flat picture now gets the game's own
  matrices moved in clip space by the shift (`shiftedMatrices`), and the flat TAA run checks the log says so.
- The twelve mirror combos were kept from the game everywhere with the improved mirrors on, so Shift (the game's run
  key) with an arrow never reached it: now only in a cab with the view at its seat and mirrors drawn.
- An older settings file lost the player's black ink on machines, nature and grade sticks (back to 80 %, tagged
  pipelines on); v0.4.0's `outline_ink = off` gave ink back to them: the file is now read whole for those.
- A mirror's place (left, middle, right) is told from the seat, not the leaning head.
- A shader the game releases loses its outline tag.
- FSR's contexts are no longer made again on a change of the far plane alone, when nothing had waited for the graphics
  card.
- The image of normals and depth's format is logged once, and the widths by type are left out where it cannot keep a
  negative depth.
- The mod's outline shader makes a negative depth whole in any picture; nature is not tagged once the game is known to
  use its own outline shader.
- Small: the black monitor's texture is tried once, not each frame; FSR's message counter is safe across threads; a
  flat picture the smoothing cannot read keeps the game's FXAA.

Checked and not a fault: the "Recentered" message in flat (the left stick's look ahead is told once per push).
Left, as known risks:

- The game may make the ground's and nature's pipelines before its outline shader: if a game update makes the mod's
  shader unusable, those would still be tagged, and the game's shader would read their depth negated.
- Read between pixels (if the game's sampler for the normals image filters, not known), a tagged thing and its
  neighbour mix: a stray line along their border. Reading at whole pixels gave other pixels than the game's own.
- A half float normals image keeps the sky's depth as infinity; a tagged blend multiplies it by 0 (NaN in IEEE, 0 as
  Direct3D 12 is expected to do): to look at, trees and machines against the sky with a width of their own.
- Flat with DLSS or FSR, the game's textures are not made finer (they are only at a start with the headset).
- `aim_from_eye` and `walk_where_you_look` are on by default now, but a v0.4.0 file wrote them off, so an upgraded
  player keeps them off (the launcher's boxes turn them on). Decided (product owner, 2026-12-23): no migration of
  older settings files, he does not care; what is built already for the outlines' older lines stays.
- The launcher's key labels are made at its start: a change of keyboard layout while it is open shows the old ones.
- CI downloads AMD's FSR files, 57.7 MB, at each fresh configure, without a cache.

To test because of these fixes:

1. Flat with TAA, DLAA, DLSS and FSR ("Play on Desktop"): edges smoothed and steady, no half-pixel wobble; the log
   says once `stereo: the flat picture is shifted by less than a pixel in each frame`.
2. On foot and behind a machine, Shift with the arrows runs and turns as without the mod; in a cab with mirrors,
   Ctrl/Alt/Shift with the arrows turn the mirrors and the view stays.
3. A v0.4.0 settings file (or the current one): the black ink sliders by type show the widths the player had.
4. Leaning towards the left mirror: it keeps its own turn.
5. The log line `outlines: the image of normals and depth has the format ...` (29 is SDL's 16-bit float RGBA); the
   ground and nature with their own width: their outlines, also against the sky, as on other things.

**Flat: the messages, the head offset, the greyed choices, the shadows** (product owner, 2026-12-23, after reading the
day's work; built while he was away, not tested in the game). Steps, each its own commit: [x] the keys' messages on the
flat window (below); [x] the head offset flat (below); [x] DLAA and DLSS greyed out in the launcher where they cannot
run (below); [x] the shadows' log flat, for comparing with VR (Quality, the shadows that reach further); [x] the
decisions of the day in the backlog (below).

**The product owner's decisions of 2026-12-23**, each written where it was open: flat first person always looks up and
down with the mouse, as a first-person shooter does (yes); "Play flat" a second button (yes); TAA, DLAA, DLSS and FSR a
frame late flat (accepted); the default mirror keys, Ctrl, Shift or Alt with the arrows (kept: Home, End, Page Down
and Delete were rejected, as they move the eyes); the head offset flat (below); DLAA and DLSS greyed where they cannot
run (below); one "AMD FSR" family without version numbers (yes); older settings files of v0.4.0 not migrated (he does
not care); the shadows to be checked (below); FSR 4 tested on a new AMD card after the release. New in the backlog,
not started (Quality of life, items 9 and 10): the flat game on the monitor while in VR, a third run of the renderer,
opt-in with a warning; and changing the mod's settings while the game runs, decision pending.

**Messages flat.** The message a key of the mod shows for two seconds in the headset now shows flat too, launched flat
or with the headset off: the same picture, in the lower middle of the window, a fifteenth of its height (72 pixels at
1080p, its letters 36), over the game's menus and HUD (`docs/architecture.md`, Messages). Unit tested: its place in
windows of three shapes. Not tested in the game (the fake game cannot press a key). Cost: nothing while no message
shows; for its two seconds one small pass on the window, a few microseconds of the graphics card. To test, flat:

1. F7, F6, F4 and F5 each show their message in the lower middle of the window for two seconds, readable, its plate
   half transparent with rounded corners, over the HUD and over a menu; with the headset on, none on the monitor.
2. The log says once `window: the mod's messages are drawn on the window, format ...`, and no `window: no messages on
   the window`.
3. Take the headset off in a VR game: the messages show on the window; put it back on: in the headset again.

**The head offset flat.** Found already there: the eyes' keys and holding F5 work in every frame, flat too, and the
offset goes into the seat's and the walker's camera, which both the eyes and the flat picture are drawn from; the
`eyes` line of each machine and of `walker` is the one setting for both. The only message is the one for the offset
put back, which now shows flat too. Unit tested (the walker's camera with an offset, drawn flat and as a headset's eye,
at the same place); not tested in the game. The README said the keys work in the cab only: they work on foot in first
person too, fixed. Cost: none. To test, flat:

1. In a cab, Home, End, Delete, Page Down, Page Up and Insert move the view; on foot in first person (F7) too.
2. Holding F5 for a second puts it back, with the message "Camera offset reset" on the window.
3. A place set in VR is the same flat in that kind of machine, and the other way round.

**Greyed choices in the launcher.** In the Graphics tab, DLAA and the four DLSS are greyed and cannot be picked on a
PC without an NVIDIA graphics card named RTX; the AMD FSR ones only on a PC with no graphics card for games (Windows'
software one only); either also when its files are missing beside the mod. Pointing at a greyed one says why; a saved
choice this PC cannot run shows greyed, with why in red under the list, and stays in the file until the player picks
another. Decided (development team): the launcher reads the cards through DXGI, part of Windows, on a thread of its
own at start (tens of milliseconds; nothing is greyed before), and does not start NVIDIA's or AMD's library: NVIDIA's
takes two to three seconds and 59 MB for an answer the card's name gives too (only RTX cards have the tensor cores
DLSS needs), it would put the vendor's driver code into the launcher, and a driver too old for DLSS is still told by
the mod's log and skipped by F4. Three new texts, in English, French and German. Unit tested (the cards of an RTX, a
GTX, a Radeon and Windows' software card, and the files); the cards as DXGI reads them here (an RTX 4090 and the
Basic Render Driver). To test: on the RTX 4090 every choice can be picked; if someone has a PC without an RTX card, DLAA
and DLSS greyed with "Requires an NVIDIA RTX GPU." (the launcher's pictures show it
in each language, with a DLSS choice saved).

**The launcher's and the messages' wording** (product owner, 2026-12-23, approved). The English words of the launcher
and of the mod's messages are the names players and VR users know: the tabs Comfort, Graphics and Controls; **Play on
Desktop**; **Render Scale**, **Anti-Aliasing & Upscaling** (Off, SMAA, TAA, NVIDIA DLAA, NVIDIA DLSS Ultra Quality to
Performance, AMD FSR Native AA to Performance), **Hidden Area Mesh**, **Spectator View**, **Enhanced Mirrors**,
**Mirror Field of View**, **Outline Width** for General, Vehicles, Terrain & Foliage and Grade Sticks, **Interaction
Highlight** and **Colored Highlights**; the keys **Camera Offset: Forward** and so on, **Rearview Mirror** for the
middle one, **Cycle Anti-Aliasing**; messages such as "First Person: On" and "Anti-Aliasing: NVIDIA DLSS Quality".
US spelling, Title Case for labels, a verb first for actions; the checklist's problems and the hints short sentences.
A choice this PC cannot run says "Requires an NVIDIA RTX GPU." (or "Requires a hardware GPU.") instead of a suffix in
the list. The settings file keeps its names (`smoothing`, `monitor_view`, `eyes <machine>`), so players' files read as
before, and so do the texts' names in the language files, which follow the settings' names. French and German keep
their words until the product owner redoes them (French next, then German). The README and these documents use the
new names. Cost: none. To test: the launcher in English reads well and nothing is cut off (its pictures fit); the
messages in the headset and on the desktop (F4 names each choice as the launcher's list does).

**The in-game menu** (product owner, 2026-12-23: Quality of life, item 10, decided: an in-game menu of the mod's own).
The mod's settings changed while playing, in the headset and on the desktop (launched flat or with the headset off),
mainly to make testing fast, and for players: the launcher's own Comfort, Graphics and Controls tabs drawn by the mod
with the same words, no second set of widgets. What a running game can take applies at once; the rest says so and waits
for the next start. Saved to `DirtTownVR.ini` when the menu closes. While the game runs, the launcher's tabs are
read-only, with a note to change them in the game (decided by the development team; easy to revisit). Closed, it costs
the graphics card nothing and the processor one atomic load in each input hook, and nothing is made before it first
opens. Steps, each its own commit: [x] the live settings, with nothing a player sees (`docs/architecture.md`, Settings;
unit tested over every line of the file; the bench the same before and after: 0.30, 0.36 and 0.48 ms of the processor
with off, TAA and DLAA, against 0.34, 0.39 and 0.57 before, which is noise), [x] the tabs in a module of their own,
shared by the launcher and the mod (`src/settings_ui`; the launcher's pictures the same, byte for byte), [x] the menu on
the desktop (below), [x] in the headset (below), [x] the gamepad and the keypad (below), [x] the current machine's
section and no drawing while idle (below), [x] other input hidden from the game (below).

**The menu on the desktop** (development team, 2026-12-23; not tested in the game). F3 by default (`key_menu`, a row
of its own in the Controls tab, which made the launcher's window 990 pixels high, 960 before), free in the game as far
as the code and the documents tell: the game uses F1, F8, F9, F12 and Shift+Tab. The launcher's tabs over the middle of
the window; the mod's other keys wait while it is open; Escape or F3 closes it; what a running game cannot take says
"(after restart)". Departed from the design (`local/menu_design.md`): the menu is drawn straight onto the window's
image at its place, not into a picture of its own copied over it (one pass instead of two, sharper); the mirrors' field
of view waits for a restart, not the next map (whether the game reads it again then is not known); the launcher's note
takes the checklist's line, which is done with while the game runs, so the window keeps its size; the texts with
`{key}` are filled in each frame while the menu is open, not kept. Checked by the fake game (a run of its own: opened,
First Person turned off with Down and Space, W not seen going down nor held but seen going up, closed, the file
written), unit tested (what the game keeps, the pointer, the place), and the launcher's pictures and the menu's in each
language fit. New texts in English, French and German (English words in the last two for now): `key_menu`,
`settings_in_game`, `menu_hint`, `after_restart`. To test, on the desktop (Play on Desktop, and with the headset off):

1. F3 opens the menu over the middle of the window, readable; F3 or Escape closes it. Does the game use F3 for
   anything (the menu would open with it)?
2. The mouse: with the game holding the mouse (playing), the menu's own pointer moves with the mouse; in a game menu,
   Windows' cursor points in it. Clicks, the wheel over a list, a slider dragged.
3. The keyboard: the arrows, Space and Enter go through the settings; a key chosen for an action in the Controls tab,
   F3 too, Escape cancels the choice and does not close the menu.
4. Nothing reaches the game while it is open (no walking, turning, honking, no game menu on Escape) and nothing stays
   held after it closes; the gamepad neither.
5. Each setting's effect at once: First Person, Horizon Lock, Free Look, Hide Driver, Vertical Look, Head-Based Aiming
   and Movement, Dominant Eye, Render Scale (when the slider is let go), Anti-Aliasing (a choice that cannot run goes
   back, greyed), Hidden Area Mesh, Spectator View, the outlines; the "(after restart)" ones after a restart.
6. The file has the changes after closing (`DirtTownVR.ini`); the launcher kept open shows them, read-only, with
   its line about F3; its language and options still change.
7. The frame rate with the menu closed is as before; open, a little lower at most.

**The menu in the headset** (development team, 2026-12-23; not tested in a headset). The same menu on a panel of its
own, a fourth one after the interface and its cursor and before a key's message: 1 m ahead of where the player looked
as it opened (or as the headset was put on with it open), turned with the heading only, 0.1 m below the eyes, 1 m wide,
drawn 1.25 times as large as the launcher (1125 x 1000 pixels, letters some 1.05 degrees high): numbers to tune in the
headset. The game's cursor panel is hidden while it is open; the mouse moves the menu's own pointer. Taking the headset
off moves it to the window, and back. Checked by the fake game (a vrmenu run: the panel 1 m wide, nearer than the
interface's, no cursor; the rest as the menu run), unit tested (its place). Bench with it open (`menu_open`, the Comfort
tab, no input): 0.04 ms more of the processor and 0.035 ms of the graphics card than off. To test, in the headset:

1. F3 opens the menu ahead, a little low, in front of the game's interface; readable without effort? Too near, too
   far, too large (`kMenuDistance`, `kMenuBelow`, `kMenuWidth` in `src/ui/panel_layout.cpp`, `kHeadsetScale` in
   `src/menu/menu.cpp`)?
2. It stays where it is in the room when the head turns; it opens again where the player looks.
3. The pointer moves with the mouse at a comfortable speed; clicks and sliders work; the game's cursor is gone.
4. Taking the headset off shows it on the window; putting it back on shows it in the headset.
5. Live settings in the headset: Render Scale, Anti-Aliasing (DLAA, DLSS, FSR; the hitch when one is first chosen),
   Hidden Area Mesh, Spectator View, Dominant Eye (also the monitor), the outlines.

**The gamepad and the keypad in the menu** (development team, 2026-12-23; not tested in the game). Dear ImGui's
keyboard and gamepad navigation: the D-pad and A, LB and RB for the tabs, B to close; the keypad as in DirtTownVR's
menu: 8, 2, 4, 6 to move, 5 to act, 7 and 9 for the tabs. Escape or B closes an open list first. While an action's key
or buttons are chosen, the navigation is off, so each key or button is only that; the gamepad's buttons for an action
are chosen with the gamepad, the A that started the choice counting once let go. The gamepad is the one the game reads,
as for the mod's own buttons: found when the game first reads one of its buttons. Checked by the fake game (the vrmenu
run with the keypad's 2 and 5), unit tested (the keypad's steps, the tabs round, the capture after A). Not checked: a
gamepad (the fake game has none). To test:

1. With a gamepad: the D-pad goes through the settings, A toggles and opens a list, B closes the list then the menu,
   LB and RB change the tab; a slider moves with the D-pad's left and right.
2. Give Toggle Settings Menu gamepad buttons (View+Menu, say) in the menu itself: press its gamepad box with A, then
   the buttons; the menu then opens and closes with them.
3. The keypad, with Num Lock on and off: 8, 2, 4, 6, 5, 7, 9.

**Where the player is, and no drawing while idle** (development team, 2026-12-23; not tested in the game). In play
the menu's Comfort tab shows the kind of machine (as the settings file names it) or On Foot, the camera offset there,
and with the enhanced mirrors the player's own turn of each mirror, with **Reset Camera Offset** and **Reset Mirrors**
(written when the menu closes). Four frames after the player's last input the menu makes no new frame: on the window
its last triangles are drawn again without a copy pass; in the headset its panel is kept, not copied. Bench with it
open and settled (`menu_open`): 0.295 ms of the processor and 0.299 of the graphics card, against 0.293 and 0.295 with
it closed. Five new texts in English, French and German (English words in the last two). To test:

1. In a cab: the machine's name, the offset as the keys move it (close and open the menu), the mirrors' turns; each
   reset button puts them back at once, and they stay back after a restart.
2. On foot in first person: On Foot and its offset; no mirrors.
3. Nothing looks stale: a hover, a list opened and closed, a slider dragged then held still, the pointer.

**The game's other input hidden** (development team, 2026-12-23; not tested in the game). The design's step 0, to count
which other input functions the game reads, needs the game: instead the mod hides them all while the menu is open, and
its log says once which of them the game read then (`menu: the game reads ... while the menu is open`): the mouse's
buttons and relative motion (`SDL_GetMouseState`, `SDL_GetRelativeMouseState`, `SDL_GetGlobalMouseState`), the
modifiers (`SDL_GetModState`), joysticks' buttons and hats, and their axes at rest as SDL found them when the joystick
was opened, so a pedal reads let go and a wheel straight (`SDL_GetJoystickAxis`, `SDL_GetJoystickButton`,
`SDL_GetJoystickHat`). Checked by the fake game's menu run (the modifiers and the relative motion read while open, and
the log). Cost closed: one atomic load in each of those calls, if the game makes any. Not hidden: events the game might
take with `SDL_PeepEvents` or `SDL_WaitEvent` instead of `SDL_PollEvent` (none expected: the mod's mouse look relies on
`SDL_PollEvent` already). To test: with the menu open, the mouse does not turn the camera, a wheel or pedals do not
drive; then send the log's `menu:` lines.

**The README for 1.0.0** (product owner, 2026-12-23): the GitHub page rewritten for players in VR and on the desktop:
badges and a download button, the features in short, the launcher's and the menu's pictures from the tests
(`docs/images/`, made by `tools/readme_images.py`), the reference in collapsible blocks, a new `CONTRIBUTING.md`, the
licences in one section and the credits in one line at the end. Game screenshots to be added by the product owner
(AGENTS.md, Documentation, says how). No change to the mod or the launcher. Then `CONTRIBUTING.md`'s build
instructions made complete for a new Windows PC (what to install, the downloads, the outputs, trying it in the game,
Linux, what to do when something goes wrong), each checked against `CMakeLists.txt`, CI and `tools/`.

**The installer** (product owner, 2026-12-23; built, tested silently, not tested by hand). A Windows installer released
beside the zip, as the simpler way to install, decided by the product owner: Inno Setup; for the player alone, without
administrator rights, in `%LOCALAPPDATA%\Programs\Dirt Town VR`, as the mod writes beside itself; a Start menu
shortcut and a desktop one, ticked by default; a new version over the old one keeps what the mod and the launcher
wrote (`DirtTownVR.ini`, `DirtTownVR.log`, `DirtTownVR-frames.csv`, `DirtTownVR-report.txt`); uninstalling, from
Installed apps, keeps them unless the player says Yes to "Remove my settings" (No by default); the launcher started at
the end, if ticked; the launcher's icon; not signed, and the README says what to do about SmartScreen. The name players
see is now set once, `DTVR_PRODUCT_NAME` in `CMakeLists.txt`, for the launcher and the installer alike, ahead of a
possible rename. Built by `tools/build_installer.py` from a fresh `cmake --install`; `tools/installer_test.py`
installs it silently, checks every file is where the zip has it and runs the smoke test on it, installs it again over
run-time files, uninstalls it with and without `/REMOVESETTINGS`, and checks what is left each time. CI builds and
tests it on every push; a release attaches `dirt-town-vr-setup-vX.Y.Z.exe` beside the zip (the release workflow runs
only on a merge: to watch at the first release). In English, French and German, as the launcher; 32 MB, the zip 69.
Nothing in the mod or the launcher changes; nothing in a frame. To test, with the installer of a CI run (its
`dirt-town-vr-setup-...` artifact) or one built locally:

1. Run it from the Downloads folder: SmartScreen's "Windows protected your PC", then **More info**, **Run anyway**, as
   the README says. No question for administrator rights. The wizard in Windows' language (English, French or German),
   the folder `%LOCALAPPDATA%\Programs\Dirt Town VR`, the desktop shortcut's box ticked.
2. On the last page, "Launch Dirt Town VR" starts the launcher; it finds the game, plays in VR and on the desktop as
   from the zip; **Save Bug Report** writes the report in the installed folder.
3. The Start menu and the desktop shortcuts open the launcher, with its icon; **Dirt Town VR** is in Installed apps
   with the icon, the version and the publisher.
4. Change a setting, play, close; install the same or a newer installer over it: the setting is kept. With the
   launcher open, the installer offers to close it.
5. Uninstall from Installed apps, answer **No**: the Start menu and desktop shortcuts are gone, the folder keeps only
   `mod\DirtTownVR.ini`, the log and the report. Install again: the settings are back.
6. Uninstall again, answer **Yes**: the folder is gone.
7. The zip's `Dirt Town VR.exe`, once unzipped from a download: SmartScreen's warning, the same way past it.

## Product Backlog

Set by the product owner on 2026-12-19: the next sprints each take their goal from one of four themes, below in no
fixed order. The order of the items inside a theme is the order of work. Each item is refined when it comes up, not
before. The current sprint's item is in "Current sprint".

Sources: the product owner's headset tests, and a first outside tester on 2026-12-18 (a streamer, Agathos_Deimon, with a
weaker PC, comparing with Laffer's mod in the same places at the same resolution).

Sprint 15 takes the product owner's asks after playing v0.4.0 beta, in the order of "Current sprint" (2026-12-22).

### Release 1.0.0

The next release that is not a preview is 1.0.0, "with all of the features" (product owner, 2026-12-23). What goes in,
after sprint 15, in this order:

1. **Flat mode** (Quality of life, item 8): what the mod adds that helps flat too, from one launcher with a choice to
   play flat; it also answers Stability and compatibility, item 2: the headset lost or taken off, the game goes on flat
   as if launched flat.
2. **Keys of European keyboards** (Quality of life, item 7): built without the tester's list (below); to test.
3. **The monitor for streamers** (Quality of life, item 5): the dominant eye, both eyes side by side, or nothing.
   Built (below); to test.
4. **The shadows reaching further in VR** (Quality, below): measured first. The product owner wants them checked
   (2026-12-23); the log is ready for his comparison in VR and flat at one spot (Quality, below).
5. **AMD FSR, 4 and 3.1**, at the end, if it can be done in time; built (above), to test; FSR 4 on a new AMD card
   after the release (product owner, 2026-12-23). (Product owner: "I would however like to ship FSR4 in this release if
   possible. Keep it for the end."; and to support every graphics card, FSR 3 too: "FSR 3.1 should be
   simple enough", 2026-12-23). Found on 2026-12-23 (AMD's FSR SDK 2.4.0, its documentation and licence): FSR 4 runs on
   AMD's RX 9000 cards, and since the SDK's 2.3 and 2.4 also on the RX 7000 and RX 6000 cards (a smaller model); FSR 4
   and FSR 3.1 come in one signed, MIT-licensed library (`amd_fidelityfx_upscaler_dx12.dll`, loaded through
   `amd_fidelityfx_loader_dx12.dll`), whose API takes FSR 4 where the card has it and FSR 3.1 on every other card,
   NVIDIA's and Intel's too. So one choice, "AMD FSR" (Native AA, Quality, Balanced, Performance, as AMD names them),
   covers every card: FSR 3.1 is part of this item. The same inputs as DLSS (the shift, the depth, the motion), plus
   the camera's near and far planes and field of view. FSR 3.1 can be tested on the product owner's RTX 4090; FSR 4
   needs a Radeon card. On a PC without an NVIDIA RTX card the launcher greys DLAA and DLSS (decided by the product
   owner, 2026-12-23; built in sprint 15).

Everything else in this backlog comes after 1.0.0 (product owner, 2026-12-23: "D. I agree with all of that").

### Performance

The mod uses no more of the processor and the graphics card than its task needs (product owner, 2026-12-19 and 20):
every piece of work in a frame is asked whether it has to run, and whether it is done the best way; the game's renderer
runs twice a frame, once for each eye; what the mod needs to know is read from the game's memory. Sprints 12 and 13 did
that work (see Done, by sprint). Nothing is planned.

The outside tester on v0.3.0 (2026-12-21, a weaker PC than the product owner's, Valve Index at 80 Hz, reprojection off):
performance and the picture better than v0.2.0, the stutters much reduced, the graphics card's times very steady, the
game's settings raised to High. The processor's times spike while moving dirt, the game's own world steps (measured in
sprint 12). With the world still, v0.3.0 and DirtTownVR v1.1.6 gave exactly the same frame times, depending only on
where the player looked: the limit is the game's drawing, not the mods'.

Measured in sprint 12 (product owner's session, game build 27535554, 144 Hz): sitting 0.4 % of the frames late, turning
the cab 3.4 %, digging 26.4 %, walking 2.4 %. The mod's two renderer calls take 0.8 to 1.1 ms of a frame, most of it the
game's own drawing. While digging, a frame is late every two or three, at the rhythm of the game's 60 steps of its world
a second: in those frames the game's own work outside the renderer reaches 8.6 ms, more than a frame at 144 Hz (6.9 ms).
So that stutter is the game's; 120 or 90 Hz gives each frame 8.3 or 11.1 ms. The view's
matrices are looked for in some 550 uniform blocks and 50 000 floats a frame, tens of microseconds: not worth narrowing.

For reference, the game's own times (its log, `gpu cost` and `tick cost`) on an RTX 4090 in Valley before sprint 11: 6.1
to 10.5 ms on the graphics card for both eyes, 2.7 to 4.9 ms for a step of the world.

### Stability and compatibility

1. **The driver's eye height from the machine's data.** Not done: it is measured from the drawn driver in the first 0.1
   s of the first boarding of each kind of machine, and kept while the game runs. Sprint 13 read the seat's frame from
   the machine and found it not in step with the drawn driver while moving, so it is not used; its eye, as a height
   only, could still be. Small: one tenth of a second, once per kind of machine.
2. **OpenXR after an interrupted frame**: dirttown-vr-mod reconnects (`docs/upstream.md`); ours stops the headset and
   the game goes on flat. In release 1.0.0 with flat mode: the game then goes on as if launched flat.

### Quality of life

1. **A message in the headset when a key changes something**: done in sprint 14 (Done, by sprint).
2. **Aiming in first person** (product owner, 2026-12-19 and 20: "a huge quality of life"): the tools point where the
   player looks, from the dominant eye (a setting since sprint 13). Aiming is hard now: the game aims from its own
   camera behind the walker, while the player sees from the walker's eyes. DirtTownVR tried aiming where the player
   looks and removed it (`docs/upstream.md`): read why first, and how dirttown-vr-mod does it.
   Built in sprint 14, off by default, not tested in a headset yet. Found in the game's code (`docs/game-memory.md`,
   "The aim on foot"): every tool on foot aims along one ray, which the play screen sets in each frame from its
   camera's place along its direction, never from the mouse's place, which is why DirtTownVR's moved mouse point did
   nothing; dirttown-vr-mod does nothing for aiming. The mod gives the function that sets the ray the player's line of
   sight: from the dominant eye, straight ahead of the head. Decided after the product owner's headset test
   (2026-12-23: tested and working, "the tool aim need some finetuning but is good enough for 1.0"): on by default,
   and the box can be ticked with first person off at the start, as F7 turns it on in play; the aim to fine-tune
   after 1.0. The spot
   aimed at is shown by the game itself, as its drill's spot is: a round spot in the world where the tool would hit,
   in both eyes (DirtTownVR draws a ring of its own where the ray meets the scene, from the depth buffer; the game's
   crosshair stays on the HUD's panel).
   **Walking where the player looks** (product owner, 2026-12-21: "do it this sprint"): built in sprint 14, off by
   default (`walk_where_you_look`), not tested in a headset yet. Found in the game's code (`docs/game-memory.md`, "The
   walk on foot"): the play screen reads the two walk controls and turns them into a direction with its camera's
   yaw; the mod turns the two controls by the head's turn from that camera as the game reads them, so forward is
   where the head looks and the game's camera and the mouse are left alone. Decided after the same test
   (2026-12-23, tested and working): on by default.
3. **A camera locked to the character in third person.** The game's camera floats behind the character and rises and
   sinks with the ground where it stands, which is what makes it jarring in a headset; its tilt is fine, as in a
   machine. Wanted: the camera at a fixed place from the character, moving only as the character does, perhaps still
   stopping at walls. Later, as an option: the up and down movement smoothed, only while the character moves. The game's
   settings for its own camera have names (`chase.floor`, `chase.floor_ease`, `chase.sight_clear`). The mod's earlier
   answer, a view that tilts only when the player does, did not help and is gone.
4. **First person on the dirt bike**, as an option: the game has only a chase view on it. The view fixed to the rider's
   seat, as in a cab, with the rider hidden; the bike leans in turns, so a level horizon matters there.
5. **The monitor for streamers**: DirtTownVR offers nothing, one eye, or both eyes side by side (`docs/upstream.md`);
   ours showed the dominant eye in the window's shape. Built (2026-12-23): **Spectator View** in the Graphics tab, the
   dominant eye (default), both eyes side by side, or nothing (Off, black). Both: the other eye, as the headset gets it,
   copied into its half first, each half in its own shape; one copy more a frame (a few hundredths of a millisecond at
   1080p, not measured) and the other eye's hidden corners blackened. Nothing: the window filled from one black pixel,
   no copy of an eye. The game's menus and HUD stay on the monitor in each. Not checked by the fake game (its window
   picture is not saved). Decisions to confirm: the choice in the Graphics tab; both eyes left eye left, whichever is
   dominant. To test: each choice in the headset with the monitor in view; the menus over each; the frame rate.
6. **An update button in the launcher**, never automatic (product owner, 2026-12-20: an automatic update is a supply
   chain risk): the launcher already says when a release is out; the button would show its release notes and ask, and
   only install when the player accepts, keeping the settings.

7. **Keys of European keyboards** (the outside tester, 2026-12-23): some keys cannot be bound in the launcher. Built
   (2026-12-23) without the tester's list, from the code: the launcher took keys from Dear ImGui, which knows letters
   and signs by what they type on the layout (so on AZERTY or QWERTZ a letter was stored at another place than the
   one pressed) and has no names for a German keyboard's Ü, Ö, Ä, ß, ´, ^, # or < keys; and the mod's table had no
   names for the sign keys, CapsLock, NumLock, the keypad's period, the ISO key, Application, F13 to F24 and the
   Japanese and Korean keys. Now the launcher takes the key from SDL by where it is, every one of those has a name
   (US-style, by place: `Minus`, `LeftBracket`, `NonUSBackslash`...; earlier names unchanged), and the launcher shows
   letters and signs as printed on the player's layout. Decision to confirm (product owner): the names in the file
   are the US places; AltGr counts as the right Alt (with Ctrl if Windows adds it). To test: on a German or French
   layout, bind Ü, Ö, <, # and a letter, and check the box shows them as printed and the key works in the game.
8. **Flat mode** (product owner, 2026-12-23; release 1.0.0): what the mod adds that helps flat too (DLAA and DLSS, the
   outline choices, first person on foot and in the cab, the fixes) working in the flat game, from one launcher with a
   choice to play flat, and taking the headset off goes on flat as if launched flat. How to name and present the mod
   then (a graphics and comfort mod for flat players as well as a VR mod) is the product owner's to decide. Later, as
   a wish from before (it was under Nice to have): a key that switches between VR and flat, with the flat game also
   shown in the headset on a virtual screen.
9. **The flat game on the monitor while in VR** (product owner, 2026-12-23; not started): a fourth choice of **Spectator
   View**, "the flat game", the game as it draws it for a monitor, with its own camera and field of view, for
   streamers and onlookers. It needs a third run of the game's renderer each frame, which the rule of two runs a frame
   forbids for everyone else: opt-in only, with a warning in the launcher of what it costs (about another eye's drawing
   at the window's size).
10. **Changing the mod's settings while the game runs** (product owner, 2026-12-23): an in-game menu of the mod's
    own. Started in sprint 15 (Current sprint, "The in-game menu").

Maybe later, in the launcher: the interface panel's size and distance (the layout is fine now).

Decided: holding F5 puts the eye offset back; the controller does not, as the offset is set with the keyboard (product
owner, 2026-12-19).

Watched, not planned: the game once started behind the launcher for the tester, and not the second time.

### Quality

The picture as good as the flat game's, in both eyes. The tester found it sharp, with clean outlines and grade sticks
that look right: kept as it is.

1. **Smoothing edges, and the shimmering trees in the distance**: done in sprint 14 (Done, by sprint, and
   `docs/architecture.md`, Stereo view): SMAA, the mod's own TAA, NVIDIA's DLAA and DLSS (Ultra Quality to
   Performance), and anisotropic filtering, all in the launcher's Graphics tab and on F4. AMD FSR, FSR 4 on the cards
   that have it and FSR 3.1 on every other card, built for release 1.0.0 (above), to test. Still open: the
   motion of machines that move on their own, which DLSS and TAA now take as still and which needs every moving thing
   drawn again with its last place (after 1.0.0).

Fixed: the white boundary lines on the beach, which showed with our mod and not with Laffer's: gone, says the outside
tester (product owner, 2026-12-20).

Known, not ours: the shadows flicker at some camera angles in the flat game too (product owner, 2026-12-19); the README
says so. So do some vehicle outlines (product owner and outside tester, 2026-12-20). Distant grade sticks too, which
the mod now fixes in the headset (sprint 14, below).

Known, ours, not to be fixed (product owner, 2026-12-20): with the sun to a side, the shadows right around the player
turn lighter or go. The game fits its sun map, 120 m wide, ahead of the camera along the view, and the wide field of
view the mod gives its renderer puts the player at the map's edge (0.92 to 0.99 across it, against 0.01 facing the sun),
where the game's shaders take the coarse far map. Found with the log's "stereo: shadows" lines (sprint 13); a fix would
mean changing how the game fits its maps. The README says so.

Known, not ours (product owner, 2026-12-23): distant shadows that switch between sharp and coarse as the head turns.
The game does it without mods too, at the limit between its sharp map and its coarse far map.

To look into, to be checked before 1.0.0 (product owner, 2026-12-23): the shadows seem to reach further in VR than flat.
Likely the game fits its maps to the wider view the mod gives it (112 degrees upright against 55); what it costs the
graphics card is to be measured. Prepared, nothing changed in the shadows: the log's `stereo: shadows` lines come in VR
and flat alike, and now say which picture they are of and the camera the game was given for it. How to compare:

1. In the launcher, tick **Verbose Logging (for bug reports)** (`debug = on`), and press **Play in VR**.
2. In the game, on foot in first person (F7), stand in the sun at a spot with shadows around, such as by a building or
   trees, and look one way, still, for 15 seconds: the log writes the lines every ten seconds.
3. Take the headset off and lay it down without moving: the game goes on flat at the same spot, at the same time of
   day. Do not touch the mouse; wait 25 seconds (the first flat line can wait for the next ten seconds). Put the
   headset back on if you like.
4. In `build/Release/mod/DirtTownVR.log` (or the mod's folder), compare the last `stereo: shadows, eye 1` line (eye 0
   if your left eye is dominant) before the headset came off with the first `stereo: shadows, the flat picture` line
   after it. Each says `drawn ... degrees upright, ... as wide as high, to ... m`: the camera the game drew with (in
   VR about 112 degrees and nearly as wide as high, flat the game's own, about 55 and 1.78 at 16:9). Then, for the
   **sun** map (the sharp one around the camera) and the **far** map (the coarse one beyond): `... m wide and ... m
   deep`, `the eye at x, y` (where the camera is in the map, -1 to 1) and `reaching ... m towards the sun`.
5. Shadows reach further in VR when the sun map is wider there, or the far map is used in VR and not flat, or reaches
   further. If the maps are the same, the difference is elsewhere (say what you saw, and send the log).

Cost: nothing without the setting; with it, a few comparisons per uniform block while a picture is drawn, as before,
and one line per picture every ten seconds.

Not a problem: SteamVR gives both mods the same settings, as it keeps them for the game's program, which both run in.
One virus scanner of many on VirusTotal (SecureAge) flags the launcher; a false positive, as for both other mods.

### Icebox

Explored, or proposed, and decided against: kept so that nobody explores them again without a new reason. Each says what
it was, why it was left, and who decided when. An item comes back to the backlog only by the product owner's word.

- **Windows Defender and signing:** submitting the zip to Microsoft as a false positive (the outside tester saw
  `Behavior:Win32/DefenseEvasion.A!ml` on v0.1.0), and later signing the launcher and the mod. Left: "we don't care
  about this being signed, the code is open-source". (product owner, 2026-12-23)
- **Intel XeSS:** an upscaler that runs on every graphics card, faster on Intel's Arc cards (suggested by the product
  owner beside FSR). Left: "forget XeSS for now", AMD FSR 3.1 already covers every card. (product owner, 2026-12-23)
- **The Dirt Town Mod Loader:** finding out whether the mod works with the game's own mod loader, as dirttown-vr-mod
  1.7 does with its patched play screen. Left: "we don't care about the game own mod loader". (product owner,
  2026-12-23)

- **An automatic update of the mod:** the launcher finding a release and installing it by itself. Left: a supply chain
  risk: whoever takes over the release takes over every player's PC. At most a button that shows the release notes and
  asks (Quality of life, item 6). (product owner, 2026-12-20)
- **A countdown before recentering:** as Laffer's mod has, time to sit back after pressing the key. Left: instant is
  good. (product owner, 2026-12-20)
- **The view from the machine's seat frame:** every machine has a function that gives its seat's frame, the seat body's
  turn and place plus the eye (`docs/game-memory.md`, `tools/seat_layout.py`). Left: not in step with the driver the
  game draws while the machine moves: up to 8 cm and 1 degree in the dozer, 15 degrees in the large loader, whose frame
  turns halfway to the front. The view stays on the drawn driver. (development team, sprint 13, from the product owner's
  session of 2026-12-20)
- **The renderer's one extra run on getting in:** left from sprint 13: one frame, or 20 where the game's table of
  figures does not hold the driver, as a check before the table is trusted. Left: about 0.4 to 0.5 ms once per boarding,
  which nobody can feel. (product owner, 2026-12-20)
- **The player's figure found by one matrix instead of looked for in each push:** in a cab and in first person the mod
  copies 60 floats and compares 16 for each of the game's object blocks, and works out a pose for each figure, to know
  which draws to leave out. Left: an estimated tens of microseconds a frame, never measured; the fix saves part of it.
  (product owner, 2026-12-20)
- **The interface copied to the headset only when it changes:** skipping the panel's copy in frames where the game's
  menus and HUD look the same. Left: the game draws its interface anew in every frame, and telling a change would cost
  about what the copy does. (development team, sprint 13)
- **The game's renderer and its resize found in its code:** instead of watching their calls for the first 60 and 30
  frames. Left: it only spares the first frames after start, never play, and patterns of code break with game updates.
  (development team, sprint 13)
- **The depth given to the runtime:** `XR_KHR_composition_layer_depth`, so a runtime can repair a late frame better.
  Left: one more full-size copy a frame, for runtimes that use it, not SteamVR's: a cost, not a saving. (development
  team, sprint 13)
- **Shadows drawn once for both eyes:** the game draws its shadow maps in each eye's run of its renderer. Left: at most
  0.3 ms a frame, and the maps are fitted to each eye's camera. (development team, sprint 12)
- **Fixing the shadows with the sun to the side:** found: the game fits its sun map ahead of the wide view the mod gives
  it (Quality, known issues). Left: a fix means changing how the game fits its maps; kept as a known issue. (product
  owner, 2026-12-20)
- **An option for the bucket cameras, and eye positions to see or put back in the launcher:** proposed for the launcher.
  Left: not wanted. (product owner, 2026-12-20)
- **The game's own cab camera as an option:** the camera in the driver's head, which sways with the driver and slides up
  to 24 cm as the mouse looks around, as in the flat game; the mod's view is fixed above the seat. Left: not wanted.
  (product owner, 2026-12-20)
- **Cab mirrors corrected for the head:** DirtTownVR shears each mirror's scene for the eye's place, as the game
  reflects it from its own camera's (`docs/upstream.md`). Left: not needed: the mod gives the game's renderer each eye's
  own camera, so the game reflects each mirror from each eye already, and its view changes as the head moves (the
  product owner saw it). (product owner and development team, 2026-12-20) Still true; what was wrong in the mirrors
  was the mod's own correction of the objects in them, fixed in sprint 15.
- **A launcher hint to set the headset to 90 Hz:** built in sprint 14 from the measurements of digging (the game's steps
  take up to 8.6 ms, more than a frame at 120 Hz). Left: too simple. 90 Hz helps late frames but no rate under 120 moves
  the game's 60 steps evenly, and a PC that cannot hold 90 frames a second does worse at 90 Hz (the outside tester, at
  80 Hz). The README explains the choice instead. (product owner, 2026-12-21)

- **Outlines on the edge, thinner far away, and of real size:** built in sprint 15 for each type of outline: on the
  pixels of the thing instead of around it; fainter beyond 10 m; as wide as millimetres on the thing (wider close up,
  up to 8 pixels, fainter under one), which needed one more ring of reads around near things (0.08 ms an eye). Left:
  on the edge "only makes stuff harder to see", and real size "does not look good ... it's just what it is" (product
  owner, after a test, 2026-12-22). The widths stayed.

### Done, by sprint

#### Sprint 14: messages in the headset, smoothing edges, aiming (merged as v0.4.0 beta, PR #5, 2026-12-22)

Branch: `sprint-14`, from `main` after v0.3.0 (2026-12-20). Theme: quality of life and the picture.

**Goal:** the mod tells the player in the headset what a key changed, suggests the refresh rate the game runs smoothly
at, smooths edges in each eye as a setting, and aims the tools from the player's dominant eye.

Priorities, in this order (product owner, 2026-12-20):

1. A message in the headset when a key changes something, such as "First person: on" (Quality of life, item 1).
2. 90 Hz suggested, with the reason: the game steps its world 60 times a second, and digging takes more than a frame at
   120 or 144 Hz. Built, then removed at the product owner's word (2026-12-21; the icebox says why).
3. Smoothing edges in each eye, a setting in the launcher, as it is heavy (Quality, item 1).
4. Aiming in first person from the dominant eye (Quality of life, item 2).

Decided at the planning (product owner, 2026-12-20): the controls the game forgets wait for the next sprint (pulled into
this one on 2026-12-21, below), and the product owner can check them with controllers of his own; the game's own cab
camera goes to the icebox; the cab mirrors already follow the head (below).

Steps: [x] the message in the headset (recentering, first person, the level horizon, the head offset put back; in the
player's language; not tested in a headset yet), [x] 90 Hz suggested in the launcher, then removed for a fair
explanation in the README (product owner, 2026-12-21), [x] smoothing edges (SMAA in each eye, a launcher option under
More, off by default; not tested in a headset yet: what to check is in Quality, item 1), [x] aiming in first person on
foot along the player's line of sight, from the dominant eye, as a setting that is off (`aim_from_eye`; from the game's
code only, not tested in a headset yet: `tools/aim_session.py` is the product owner's session for it), [x] walking where
you look, as a setting that is off (`walk_where_you_look`; from the game's code only, not tested in a headset yet), [x]
a spot in the world where the tools on foot aim, drawn by the game as its drill's, in the place of the dot fixed to the
head (with `aim_from_eye`; from the game's code only, not tested in a headset yet), [x] DLAA, NVIDIA's DLSS at the
picture's own size, as a third choice of the smoothing, on NVIDIA RTX graphics cards (`smoothing = dlaa`, off by
default; it runs in the fake game on an RTX 4090, not tested in the game or a headset yet: below), [x] the controls the
game forgets (below), [x] headset test (most of the list, product owner, 2026-12-21: all fine; the pedals are the
outside tester's), and asked next: DLSS, the outlines of distant grade sticks, profiling (below), [x] the outlines of
distant grade sticks (below; not tested in a headset yet), [x] DLSS: the game draws each eye with fewer pixels and
NVIDIA's DLSS enlarges the picture, as three more choices of the smoothing (`smoothing = dlss_quality`, `dlss_balanced`,
`dlss_performance`; it runs in the fake game on an RTX 4090, not tested in the game or a headset yet: below), [x]
profiling: with `debug = on` every part of a frame is measured, on the processor and on the graphics card, and a bench
of the fake game gives each part's cost the same from run to run (below; the timing in the game is not tested in the
game yet), [x] TAA, the mod's own smoothing over frames, on every graphics card, as one more choice of the smoothing
(`smoothing = taa`; it runs in the fake game, on CI too; not tested in the game or a headset yet: below), [x] the
game's outlines drawn by a shader of the mod's own, the same as the game's pixel for pixel, with the black ink where
the player chooses: around things, on their edge, or off (`outline_ink`; checked against the game's shader on the
graphics card, not tested in the game or a headset yet: "The black ink", below). Found in the
headset test (product owner, 2026-12-21), and done: the messages much smaller (0.45 m wide instead of 0.8); smoothing
could not be told apart, so F4 switches it on and off in play, with a message, to compare; the tools aim where the
player looks, but the game's crosshair stays on the interface's panel, so a dot of the mod's shows the aim to the
dominant eye; on foot the view tilted down with the back to a hill, as the game's camera does by itself: the mouse and
stick's tilt now counts only while the player tilts. Asked for in this sprint, and built as a setting that is off:
walking where the player looks. Wished for: DLSS and DLAA, with SMAA as the first step (Quality, item 1).

Second look (product owner, 2026-12-21), done: the messages 1 m ahead, in front of the interface, which they went
through at 1.5 m; on foot the view's tilt is now the mouse's and the stick's own, at the game's speed, as the game's
camera's tilt also stopped at its limits ("I can't always look up"). Asked: the jackhammer's round spot in the world for
every tool, smaller, instead of the dot (done, below); SMAA seems to switch FXAA off and smooth nothing ("everything is
sharper, the shimmering is still there"): being looked into.

The spot (product owner, 2026-12-21): "the jackhammer already has a nice round spot in 3D
space; why not use the same thing for the other tools, maybe a bit smaller". Done, from the game's code: the game's
renderer draws the drill's spot where one function tells it, and the mod has that function give the point the game's
aim meets for the other tools, 0.7 times as big (`docs/game-memory.md`, "The drill's spot"). The dot fixed to the
head, for the dominant eye only, is deleted.

Third look (product owner, 2026-12-21): the edges shimmer most on vehicles. The game's outlines were 1 pixel wide in
the log, the mod's least, and lines that thin flicker while the head moves: the outline width is now a launcher setting,
a third (as before) to all of the game's width. Asked: anisotropic filtering: on by default, 16 times, set once as the
game makes its samplers (it sharpens textures at a slant, not the edges of things).

The outside tester on the outline width (2026-12-21, in DirtTownVR, whose percent is ours): 80 % looks best; from 90 to
130 % the grade sticks start to break up, from 140 % vehicles' edges too. Our default, 33 %, gives 1-pixel lines that
shimmer.

DLSS and DLAA (product owner, 2026-12-21: "try to implement DLSS and DLAA"; the shimmering of edges, most on vehicles,
is what SMAA cannot steady). Built as far as it can be tested without the game: **DLAA**, which is DLSS at the picture's
own size, as a third choice of the smoothing (launcher, More: Off, SMAA, DLAA; F4 goes through what the graphics card
has). `docs/architecture.md`, Stereo view, item 7, says how it works; in short: each frame's pictures are shifted by
less than a pixel; each eye's depth image is kept; once the game's commands are sent, the mod works out each pixel's
motion from depth and the eye's two cameras, and DLSS makes the smoothed picture of each eye, which the headset then
takes.

Decisions. *DLAA first, DLSS not yet:* drawing fewer pixels and letting DLSS enlarge them is the same pipeline with a
smaller scene, and what a slower RTX card needs (the outside tester's, at 80 Hz); but the outline's width, the lenses'
hidden area, the monitor's crop and the detail of textures all take the scene's size for the picture's, and none of it
can be judged without a headset. It waits for the product owner's verdict on DLAA. *The picture after the game's tone
mapping:* DLSS is given the finished 8-bit picture, which it takes as it is (its guide: "DLSS can process color data
stored as either LDR (aka SDR) or HDR values"), so the mod needs nothing inside the game's post-processing; the game's
outlines and bloom are smoothed with the rest. *Motion without the game's help:* from depth and the cameras, which is
right for what stands still; with the view fixed to a cab's seat, what is nearer than 2.5 m moves with the seat, which
the mod knows in both frames. *One DLSS for each eye,* as NVIDIA's guide says for VR.

The licence (NVIDIA RTX SDKs licence of 14 March 2024, `LICENSE.txt` of the DLSS SDK, release 310.9.16): passing DLSS on
with the mod **is allowed**. It grants the right to "Distribute any software and materials within the SDK, other than
developer tools provided for your internal use, as incorporated in object code format into a software application
subject to the distribution requirements indicated in this license", and those are: "An application must have material
additional functionality, beyond the included portions of the SDK", and "You agree to distribute the SDK subject to the
terms at least as protective as the terms of this license". It forbids to "distribute or sublicense the SDK as a
stand-alone product", and to "use the SDK in any manner that would cause it to become subject to an open source software
license": the mod's own code stays MIT, NVIDIA's two parts (`nvngx_dlss.dll`, and the NGX library linked into
`DirtTownVR.dll`) stay NVIDIA's, with their licence in the release's `licenses` folder, and the README says so. It is
"licensed for you to develop applications only for their use in systems with NVIDIA GPUs": the mod starts it on NVIDIA
cards only. Read and accepted by the product owner on 2026-12-21, with the decisions below. (1) "you must attribute the
use of the applicable SDK and include the NVIDIA Marks on splash screens, in the about box of the application (if
present), and in credits for game applications": the README's acknowledgements name NVIDIA DLSS in words; the mod has no
splash screen and no about box, and uses no NVIDIA logo, as a use of the marks is to be shown to NVIDIA first ("submit a
sample of each proposed use of NVIDIA's Marks at least two (2) weeks prior to the desired implementation"). (2) "You are
required to notify NVIDIA prior to commercial release of an application": the mod is free; a notice is still a courtesy.
(3) The mod is called an application here, though it is a mod of someone else's game, made without an NVIDIA application
ID (the SDK allows a project ID of one's own); NVIDIA can "temporarily disable the DLSS integration" of one that has
faults. (4) The release grows by `nvngx_dlss.dll`, 59 MB (some 25 MB in the zip). A release with it waits for the
product owner's test of DLAA in the headset (decided 2026-12-21). Attribution stays the README's plain-text credit and
the licence in the `licenses` folder, with no NVIDIA logo (decided 2026-12-21).

Cost, measured in the fake game with eyes of 2848 x 3168 on the product owner's kind of card (RTX 4090): 2.4 ms of the
graphics card in every frame for both eyes (2.62 ms a frame against 0.26 without, 0.33 with SMAA), 0.2 ms of the
processor, 850 MB of the graphics card's memory, 2.5 s once to start NVIDIA's software (at the game's start when DLAA is
chosen in the launcher; in play when F4 first gets to it) and 0.1 s at the first frame. With the game's own 3 to 4 ms
that fits 90 Hz on that card (11.1 ms), by this measure. On an older RTX card it is several times as much, by NVIDIA's
own figures: too much at 80 Hz at the full size, which is what DLSS proper would be for. Nothing at all while it is off
and was never asked for.

Known faults, before any test in the headset: things that move on their own (other machines, the player's machine in
third person, the boom and the bucket, the walker's hands and tools) get the motion of things that stand still, so DLSS
finds its history does not fit there: they may lose their smoothing while they move, or leave a short trail. Shimmering
on vehicles, the reason for all this, is steadied where the vehicle stands and the head moves, and where the player sits
in it (the cab's inside by the seat, the world by the camera); a vehicle driving past is the open case. The 2.5 m that
count as the cab's inside are a guess. The monitor shows the smoothed picture of the frame before. The game's interface
is on its own panel and is not touched.

The controls the game forgets when started through the launcher (outside tester, v0.1.0 to v0.3.0; pulled into this
sprint by the product owner, 2026-12-21): the throttle and brake axes of every machine needed binding again. Found by
the tester (2026-12-21, Thrustmaster T3PM pedals, T248 wheel, two TCA sticks): with our mod the pedals' axes had other
names, "pedal x" and "pedal y", where the flat game and DirtTownVR name them "pedal y" and "pedal axis3", so the saved
bindings pointed at other axes. The cause was ours: the game's SDL calls go to the SDL the mod ships, 3.4.0, which
numbers some controllers' axes otherwise than the SDL built into the game. That one is SDL 3.4.16 ("SDL-vendored" in the
exe, with no version text): the exe has every string that SDL's releases up to 3.4.16 added, such as the hint
`SDL_ENABLE_STEAM_SCREEN_KEYBOARD` (3.4.12) and the "ZUIKI EVOTOP AXIS" controller (3.4.16), none that 3.4.18 added, and
the ones 3.4.18 removed, such as `SDL_JOYSTICK_CHECK_EZFRD64`. The game's own copy cannot be the one the mod passes the
game's calls to: it is inside the exe, which exports nothing. Done: the mod and the launcher ship SDL 3.4.16, the same
code as the game's. Its function table is 3.4.0's (two parameters made `const`), and SDL's Direct3D 12 structures that
the mod reads are the same up to the fields it reads (one flag added after them). No cost per frame. It runs in the fake
game, DLAA included; not tested in the game yet. The tester's pedals are the check, as the product owner has none.

Profiling (product owner, 2026-12-21: "measure the theoretical impact of every part of the mod based on the compute it
requires and where it does that compute", in a way that gives the same data each time; and DLAA felt much heavier in
the headset than off and DLSS, while the log's one number for the graphics card said 2.8 to 4.5 ms a frame at 144 Hz).
Done: `docs/performance.md` has the cost model, one row for each part of the mod: where it runs, the work it does, what
that should cost and what it costs. With `debug = on` the mod now measures 18 parts of a frame on the graphics card,
with marks of time between them, also inside the game's own commands (each eye's run of the renderer, the mod's passes
there, the monitor's picture, the interface), and 14 on the processor; the log has them every ten seconds, and
`DirtTownVR-frames.csv` frame by frame. `python tools/bench.py` runs the fake game at 2848 x 3168 for each eye and a
window of 3840 x 2160 for every choice of the smoothing, with the graphics card's clock held still; the medians repeat
to 0.007 ms on the graphics card. Measured on an RTX 4090, both eyes: DLAA 2.32 ms for DLSS itself (1.16 an eye, the
same with DLSS Quality and Balanced, 1.45 with Performance), 0.13 for the motion passes, 0.07 for the depth copies, and
0.15 ms of the processor to record it; SMAA 0.20 ms; the copies into the headset's images 0.09 for the eyes and 0.03
for the interface's panel; the interface drawn again for its panel 0.03; the monitor's picture 0.03 to 0.05; the lens
mask's black corners 0.001. All of the mod without smoothing: 0.15 ms of the graphics card and 0.07 of the processor
a frame. So DLAA's own parts explain about 1.9 ms at the product owner's 2468 x 2740, not a headset that feels much
heavier: what else it is has to be measured in the game, where the compositor shares the graphics card (a session with
the game started beside the bench showed DLSS's time more than doubled by another program's drawing). For the product
owner: tick the detailed log, play half a minute each with off, SMAA and DLAA in one place (F4), then
`py -3.12 tools/profile_session.py --by-smoothing`; `docs/performance.md` says what to look at. The measuring costs
0.02 ms of a frame with `debug = on`, and nothing without. Not tested in the game: the marks inside the game's commands
were only run in the fake game.

Headset test, for the product owner (2026-12-21), with `py -3.12 tools/run_game.py`:

1. **The launcher:** the new options (tools aim where you look, under View; smooth edges, under More: Off, SMAA or
   DLAA) in English, French and German; no scroll bar.
2. **Messages in the headset:** F5 ("Recentered"), F6 (horizon lock on, off), F7 (first person on, off), and F5 held
   a second in a cab (head offset reset): readable, below the middle of the view, following the head, gone after two
   seconds, in the launcher's language.
3. **Smoothing edges** (again, after the first test found the picture sharper and the edges shimmering as before; the
   view of the edges used here was removed on 2026-12-23): with
   `debug = on`, press F4 until the headset says "SMAA: edges found" (off, SMAA, edges, DLAA, off), standing still in
   front of a machine against the sky. The picture is dark; every jagged edge must be a thin bright line, cyan, magenta
   or white, in both eyes and on the monitor: SMAA finds the edges and mixes them. Red or green alone is normal on lines
   exactly along the pixels. A dark picture with no lines, or lines in one eye only, is a fault of the mod: send the
   log. Bright speckles all over flat surfaces mean the game's picture is noisy and SMAA works on the noise. Then F4 to
   "SMAA" and "off" in the same place, looking at one long, nearly level edge without moving the head: the steps must be
   gone with it on. Shimmering while the head moves is expected to stay (Quality, item 1). The timing line's graphics
   card time, on against off.
4. **Aiming on foot:** "tools aim where you look" on and `debug = on`, first person (F7), facing open ground; then
   `py -3.12 tools/aim_session.py` and its six spoken steps (spray can ahead, far left and right with the head only,
   head leaned, at the feet, two grade sticks). Note where the paint and sticks land, and send `aim_session.txt`.
   Third person and the cabs as before; with the option off, as in v0.3.0.
   **The spot:** with the same option, in first person, take each tool in turn (grade sticks, chain, dynamite,
   anchor, spray can, flags) and look at the ground near the feet, at a rock, at a machine, at a tree, then far
   away: a white round spot, a little smaller than the drill's, in both eyes, lying on what the tool would hit, and
   the paint or the stick lands on it; no spot past the reach of the tools, with nothing in the hand, with the camera
   or the detonator; the drill's own spot as before, and as big as before, after another tool was in the hand; no
   spot in third person or in a cab; the spot is not left in a place after the tool is put away. The log (with
   `debug = on`) has `aim spot:` lines: send it if no spot shows.
5. **Walking where you look:** "walk where you look" on and `debug = on`, first person (F7), on open ground, the
   mouse and the stick untouched: push forward looking straight ahead, then with the head turned left, then right
   (the walker should go where the head points each time, and the view should not turn by itself); look over a
   shoulder and push forward; push right while looking left; turn with the mouse while walking (one turn, not two);
   walk while looking at the feet. Then a ladder or stairs, the dirt bike, third person (F7) and a cab: as before.
   The log's `walk:` lines say what the game read. With the option off, as in v0.3.0.
6. **As before:** the cab view in two machines, first person after getting out, the black lens corners, the monitor
   in the window's shape.
7. **DLAA** (NVIDIA RTX card; `debug = on` for the timing): choose DLAA beside "Smooth edges" in the launcher; the
   game then starts 2 to 3 seconds later. The log must have `dlss: NVIDIA DLSS is ready` and `dlss: each eye's 2848 x
   3168 pixels are smoothed over frames with DLAA`; any other `dlss:` line says why not: send the log. (a) Standing
   still on foot in front of a machine against the sky, head still, then moving the head slowly: edges, the game's
   outlines, wires and grade sticks must be smooth and must not crawl or flicker, against F4 to "off" and to "SMAA"
   in the same place (F4 goes off, SMAA, edges with the debug setting, DLAA, off). A picture that shakes, swims or
   is blurred all over while nothing moves is a fault of the shift: send the log. (b) Walking and turning with the
   mouse: no trails behind edges, no smearing of the ground. (c) In a cab, driving: the dashboard, levers and window
   frames sharp and without trails while the world goes by; the bonnet, the mirrors, the boom and the bucket while
   they move; the ground close beside the cab. (d) Third person behind a driving machine, and another machine driving
   past: trails or lost smoothing on the machine are the known fault; say how bad. (e) Getting in and out, F7, F6,
   F5, a new site: no ghost of the last view for more than a moment. (f) The monitor: the smoothed picture, steady,
   black corners. (g) The HUD and menus as before. (h) The timing line's graphics card time and missed frames at the
   headset's rate, DLAA against off: 2 to 3 ms more is expected on the RTX 4090. (i) F4 from off to DLAA when DLAA
   was not the launcher's choice: the picture stands still for 2 to 3 seconds, once. With the choice Off or SMAA and
   F4 never at DLAA, everything as before, and no `dlss:` line in the log.
8. **The controls** (SDL 3.4.16): the log's second line says `SDL 3.4.16 handles the game's SDL calls`. The Xbox pad,
   the keyboard and the mouse in the game's menus, on foot and in a cab, as before; the game's controls screen shows the
   pad's buttons and sticks under the same names with the mod as in the flat game. The launcher's window, its key
   choices with the pad, and starting the game, as before. The outside tester, with the pedals: the throttle and brake
   work through the launcher without binding them again, and the controls screen names the pedals' axes as the flat game
   does ("pedal y", "pedal axis3").
9. **Tilt on foot** (look up on foot on, first person, F7): the mouse and the right stick tilt the view up and down to
   the limits, at every place, with the back to a hill and on a slope, and the view does not tilt by itself; with the
   spray can, holding the button and moving the mouse draws curves, up and down too, not only straight lines; the cab's
   mouse look as before.
10. **Outlines and filtering** (under More: outline width 80 %, anisotropic filtering on): the game's ink outlines and
   the grade sticks a little wider than in v0.3.0 and steadier while the head moves, the grade sticks not broken up; the
   ground and roads at a slant sharp into the distance; then outline width 33 % and anisotropic off, the same place, to
   compare. The timing line's graphics card time, both ways.

Result (product owner, 2026-12-21): he went through most of the list and everything looked fine; DLAA had very few
missed frames in SteamVR, at a cost that is high, as expected. Still seen: the outline beside instead of around grade
sticks at very long distances, as in the flat game without mods. Asked for next: DLSS; that outline fixed entirely; the
cost of every part of the mod, worked out from its compute and where it runs, and measured in a repeatable way.

Distant grade sticks (product owner, 2026-12-21: lines beside them instead of an outline, as in the flat game; "fix it
entirely"). The log of his game: the outline pass works on the eye's picture, 2016 x 2240, the game's width is 2.91
pixels, the mod's 1 (0.82 at 80 %, raised to its least). The game's outline shader looks on a ring: 4 places at twice
the width, and 4 diagonals at 0.707 of that, between pixels, so a stick one or two pixels wide is missed by the pixel
next to it. Chosen by the product owner over thinner outlines: the mod gives the game its own shader with the diagonals
at half (the same work on the graphics card), and the width in whole pixels. Checked: Direct3D builds a pipeline with
the changed shader, and refuses one with a bit changed. Not tested in a headset yet: distant grade sticks and pickets
with an outline around them, near ones and vehicles as before; the log says `outlines: the game's outline shader looks
for edges on whole pixels`. At 2848 x 3168 the width at 80 % is still one pixel (1.16).

DLSS (product owner, 2026-12-21: "I would like to see DLSS working... we already have DLAA so it should not be that much
work"). Built on DLAA, as far as it can be tested without the game: three more choices beside "Smooth edges" in the
launcher, DLSS Quality, Balanced and Performance (`smoothing = dlss_quality`, `dlss_balanced`, `dlss_performance`), now
a list to choose from, as six choices are more than a row holds. The game draws each eye at the size NVIDIA's software
names as its best for the choice (for a Valve Index at 100 %, 2848 x 3168: 1900 x 2112, 1652 x 1838 or 1424 x 1584), and
DLSS makes the picture of the full size of it, which the headset, the monitor and everything after get, as with DLAA.
`docs/architecture.md`, Stereo view, item 8, says how it works.

Decisions. *More values of `smoothing`, not a setting of its own:* SMAA, DLAA and DLSS exclude each other, and one
choice in the launcher says it all. *The `resolution` setting stays the size shown:* DLSS draws less than it, so both
can be used together, and DLSS's own cost goes by the size shown. *DLSS is the launcher's choice, and F4 gets to it only
when the game started with it:* the detail of the game's textures has to follow the size drawn (a mip bias of -0.58,
-0.79 or -1 on the game's texture samplers, as NVIDIA's guide says), and a sampler can only be set as the game makes it,
at its start. The mod itself handles a change of the size in play, as when the headset is put on, so when the game
started with DLSS, F4 goes off, SMAA, DLAA, that DLSS, off, to compare in the same place; the textures keep their finer
detail through the round. *The sizes are NVIDIA's, asked at run time,* not ratios written into the mod; each side is
made even, as the eye's own size is. *The shifts* are in pixels of the size drawn, 18, 24 or 32 of them (8 for each
pixel drawn times the pixels shown, as the guide says), where DLAA keeps 16. *The outline's width is left as it is*
(another task): the game draws the outlines in the smaller picture and DLSS enlarges them.

Cost, measured in the fake game with eyes of 2848 x 3168 on the RTX 4090, with SteamVR running beside it: the graphics
card's time of a frame, the median of 195 frames and in brackets the quietest tenth of them, of five runs each: off 0.23
ms (0.20), SMAA 0.34 (0.33), DLAA 3.0 (2.5), DLSS Quality 2.6 (2.25), Balanced 2.6 (2.2), Performance 3.4 (2.8). Memory:
DLSS holds 663 MB with DLAA, Quality and Balanced and 992 MB with Performance, and the mod's own textures are 120, 108
and 99 MB where DLAA has 180 MB. 2.6 s once to start NVIDIA's software and 0.1 s at the first frame, as with DLAA; the
processor as with DLAA. What this says: **DLSS's own work costs about what DLAA's does,** as it goes by the pixels
written, and Performance costs more than Quality, as NVIDIA's model for it is a heavier one (since, every choice has
the same model, K: Performance is then the cheapest, below). The fake game's scene is
free at any size, so the saving does not show there: it is the part of the game's own 3 to 4 ms that goes by the pixels
drawn, which only the game can tell. At best DLSS Quality comes out about level with no smoothing on that card and 2 ms
under DLAA, with DLAA's steadiness; Performance looks like a poor trade on that card. For a slower RTX card, lowering
`resolution` is what makes DLSS's own share smaller. Nothing while another choice is set: NVIDIA's software is not
started for it, no sampler is changed, the scene keeps its size.

Known faults and doubts, before any test in the headset: DLAA's (things that move on their own, the 2.5 m of the cab);
the outlines may be wider on the picture shown than without DLSS, as they are drawn in the smaller one (unless the
game's own width goes by the size of its scene); the game's bloom, tone mapping and outlines are enlarged with the rest,
where NVIDIA's guide would have them drawn after DLSS; whether the finer detail of textures shimmers with F4 at off or
SMAA; whether the game makes all its texture samplers at its start (one made later gets the bias too, one made before
the mod starts cannot be); how long the game takes to make its images anew when F4 changes the size. A frame at another
size than DLSS was told is shown as drawn; after a second of them DLSS is off until the game ends, and the log says so.

Headset test of DLSS, for the product owner, with `py -3.12 tools/run_game.py` (NVIDIA RTX card; `debug = on`):

1. **The launcher:** "Smooth edges" is a list with Off, SMAA, DLAA and the three DLSS choices, in English, French and
   German; the longest fits; no scroll bar.
2. **Start with DLSS Quality.** The log must have `dlss: for DLSS Quality, the game draws each eye at 1900 x 2112
   pixels`, `the first of the game's texture samplers gets -0.58 added to its mip bias`, `stereo: 1900 x 2112 pixels per
   eye` and `dlss: each eye's 1900 x 2112 pixels are enlarged to 2848 x 3168`; any `dlss:` line that says "not" tells
   why it does not run: send the log.
3. **The picture,** standing still, then moving the head, on foot and in a cab, against DLAA in the same place: the
   dashboard and the levers as sharp, or how much softer; edges as smooth and steady; the textures of the ground and of
   machines as detailed, not blurrier and not shimmering; the game's outlines, a little wider than before: say whether
   that is fine. Compare with F4: off, SMAA, DLAA, DLSS, off. Each change between DLAA and DLSS, and between DLSS and
   off, makes the game draw at another size: say how long the picture stands still, and whether anything is wrong after
   it.
4. **The lens corners, the monitor and the panels:** black corners where the lenses hide the picture, in both eyes, at
   the same place as without DLSS; the monitor shows the dominant eye, in the window's shape, not stretched and not a
   part of the picture only; the menus, the HUD, the cursor and the messages where they were.
5. **Motion:** walking and turning with the mouse, driving in a cab, a machine driving past, third person behind a
   machine: trails and lost smoothing as with DLAA, or worse?
6. **The cost:** the timing line's graphics card time and SteamVR's missed frames in the same place with off, DLAA, DLSS
   Quality, and after a restart each with Balanced and Performance. Expected on the RTX 4090: Quality about level with
   off and well under DLAA; Performance no better than Quality.
7. **Off costs nothing:** with Off, SMAA or DLAA chosen in the launcher, F4 never gets to DLSS, the log has no line
   about a mip bias, and everything is as before.

DLSS's first headset test (product owner, 2026-12-21): every DLSS choice looks much better than the game with no
smoothing, and costs about 15 % more of a frame than it (some 7 ms against 6, as he remembers it); DLAA much more than
either. The mod's own timing line, in a session with DLAA at 2468 x 2740 an eye, said 2.8 to 4.5 ms of the graphics card
at 144 frames a second: what makes up the difference is for the profiler (asked: a deterministic one, part by part). Not
the game drawing the whole screen first: its log has each eye drawn once, at the eye's size, and only the game's
interface at the monitor's 3840 x 2160. The likely reason DLSS does not pay off here: its own cost goes by the size it
makes, some 2 to 2.5 ms, and the game's drawing saves only some 1 to 1.5 ms with fewer pixels. Distant grade sticks lose
their outline more with DLSS, most with Performance, seen when F4 changes the choice: the outline pass works on the
smaller picture, so sticks fall under a pixel at a shorter distance. To try: a DLSS of the mod's own between Quality and
DLAA, some 0.8 of each side.

The plan for the shimmering of distant edges (product owner, 2026-12-21: "I just want the best quality and the best
performance... losing a lot of frames is not a compromise everyone is ready to do"): (1) the profiler, part by part
(building); (2) a smoothing over frames of the mod's own (TAA; built, below), on the motion the mod already works out,
one pass of some 12 texture reads a pixel, an estimated 0.3 to 0.6 ms for both eyes on an RTX 4090, on every graphics
card: most of DLAA's steadiness for a fraction of its cost; (3) for DLSS: a choice of the mod's own at about 0.77 of
each side (NVIDIA's Ultra Quality), F4 to DLSS from any start (with softer textures when the game did not start with
it), and the same NVIDIA model for every choice, as Performance was slower than Quality. Each measured with the bench.
Why DLSS saves little here: the game's drawing is light (3 to 4 ms for both eyes), and each eye is more pixels than a 4K
screen, which DLSS's own cost goes by. Kept for later: AMD's FSR 3.1 at the picture's own size (open source, on every
card, some 1 ms; as much work as DLAA was), if the mod's TAA is not good enough; supersampling (the `resolution` setting
above 100 %), to measure against the others; MSAA, which would change how the game makes its pictures and does not
smooth its outlines.

TAA, step 2 of that plan: built, as far as it can be tested without the game. One more choice beside "Smooth edges" in
the launcher (Off, SMAA, TAA, DLAA, the three DLSS), `smoothing = taa`, off by default, on every graphics card; F4 goes
off, SMAA, TAA, DLAA where it runs, off; the headset says "Smooth edges: TAA". `docs/architecture.md`, Stereo view, item
9, says how it works.

Decisions. *Another maker of the same picture, not a second pipeline:* TAA is given what DLAA is given (the picture
drawn with the frame's shift, the eye's depth, the cameras of two frames, the same frames told as fresh), by the same
code; only what makes the smoothed picture differs. *One pass, no image of motion:* the pass works out each pixel's
motion from the depth itself, so DLAA's motion pass is left out. *The result is its own history,* at the picture's 8
bits: half the memory and half the writing of a history with more bits; what 8 bits lose is made up by rounding with
noise. *In sRGB values,* as luma and two differences of colour: near what the eye takes as even steps, and what the 8
bits are spent on. *A twentieth of each frame at rest, a tenth from a pixel a frame on:* at rest the picture is then as
steady as DLAA's in the fake game; with a tenth everywhere it was nearly twice as unsteady. *No sharpening pass:* the
last result is read with a curve a little sharper than Catmull-Rom's, which costs nothing; a pass of its own would be a
second write of both eyes. *No guess at what moves on its own:* choosing between two places for a pixel's last colour by
which fits better cannot tell a thin line on a machine that moves from an edge of the world that the head moves past,
and would bring the flicker back to the second to mend the first.

Measured in the fake game at 2848 x 3168 for each eye on an RTX 4090, with SteamVR running beside it: the graphics
card's time of a whole frame, as the median of some 180 frames and, in brackets, the quietest tenth of them. Off 0.27 ms
(0.23), SMAA 0.34 (0.33), **TAA 0.61 (0.60)**, DLAA 2.63 (2.44). So TAA costs 0.35 ms for both eyes, under the 0.6 ms
aimed at, and a seventh of DLAA's 2.4 ms: 0.15 ms for the two copies of depth and the writing of two pictures, 0.2 ms
for the pass's own 20 reads a pixel. The processor: 0.03 to 0.05 ms more than off. Memory: 275 MB of textures (four
depth copies and four pictures of that size), where DLAA has 663 MB of NVIDIA's and 180 MB of the mod's. Nothing while
it is off. A slower card pays in proportion to its speed at reading textures; a lower `resolution` makes it cheaper, as
it goes by the pixels.

What the fake game's pictures show (`fake_game_taa_parked.png`, `fake_game_taa.png`, `fake_game_taa_slid.png` in
`build/tests/Release`; the run is `dtvr_fake_game_taa`, on CI too, where Windows' software graphics card gives the same
numbers): a striped wall that stands has edges as smooth as with DLAA (291 pixels between light and dark, DLAA 299) and
as steady but for the rounding's noise (two pictures ten frames apart differ by 0.21 of 255, DLAA 0.17); while the
camera moves by more than a pixel a frame the stripes stay clear and are a little softer than DLAA's (190 such pixels,
DLAA 164); a wall that moves on its own, which the mod takes for standing, leaves no trail and is softer while it moves.
The fake scene's thin line and the edge of its ground are fixed to the picture and not shifted, so no smoothing over
frames can smooth them; TAA draws that line a little lighter than DLAA does, as it weighs each frame's pixels as if they
were shifted.

Known faults and doubts, before any test in the headset. *What moves on its own* (other machines, the player's machine
seen from behind while it drives, a boom, a bucket, the walker's hands) has the camera's motion only, as with DLAA: no
trail, but softer while it moves, and a line a pixel wide on it, as the game's outlines, may fade or flicker; DLAA is
expected to do better there. That is most of a vehicle seen from behind while it drives, which is where the product
owner sees the shimmering: the headset has to say whether TAA is good enough there. *The 2.5 m of the cab,* as DLAA.
*Softer in motion* than DLAA; whether that shows in a headset is not known. *The game's real picture:* its noise, bloom,
particles and transparent things are not in the fake game; the box of colours may flicker in a noisy picture. *Other
graphics cards:* it ran on NVIDIA's and on Windows' software card; not on AMD's or Intel's.

What the product owner should test in the headset (any graphics card; `debug = on` for the timing):

1. **The launcher:** "Smooth edges" lists Off, SMAA, TAA, DLAA and the three DLSS, in English, French and German, with
   no scroll bar in the open list (the tests' previews only show the list closed).
2. **It runs:** choose TAA and start; the log has `taa: each eye's ... pixels are smoothed over frames with TAA`. Any
   other `taa:` line says why not: send the log.
3. **The shimmering,** standing still and looking at distant edges, fences, wires and machines, then turning the head
   slowly: are the edges steady where they crawl and flicker with Off and SMAA? Compare with F4 (off, SMAA, TAA, DLAA)
   in the same place. A picture that shakes or swims is a fault: say with which view.
4. **Sharpness:** standing still, then walking and turning the head at a normal pace: is the picture as sharp as with
   Off, or softer; much softer than DLAA?
5. **What moves on its own:** a machine that drives past; the player's own machine from behind while driving; the boom
   and the bucket from the cab; the hands on foot. Trails behind them, outlines that fade or flicker, a smear? Against
   DLAA in the same place.
6. **In a cab,** driving: the dashboard, the levers and the window frames against the world going by: steady, or
   smeared? (The 2.5 m guess, as with DLAA.)
7. **Jumps of the view:** F7, getting in and out of a cab, a new site, recentering: one frame may look rough; anything
   longer is a fault.
8. **The monitor** shows the smoothed picture too, a frame late.
9. **The cost:** the timing line's graphics card time and SteamVR's missed frames in the same place with Off, TAA and
   DLAA: TAA is expected some 0.3 to 0.4 ms over Off on the RTX 4090 at the Index's size.
10. **Off costs nothing:** with any other choice, the log has no `taa:` line; F4 back to Off, everything as before.

The bench after TAA was merged with the profiler (2026-12-21, 2848 x 3168 an eye, RTX 4090, clock held still, one run
each; the graphics card's parts of a frame, summed): off 0.30 ms, SMAA 0.50, TAA 0.79, DLAA 2.85, DLSS Quality 2.67.
TAA's own: 0.07 for the depth copies and 0.40 for its two passes, against DLAA's 0.2 for depth and motion and 2.3 for
DLSS. The fake scene costs nothing to draw, so the game's own drawing, and what DLSS saves of it, is for the game's
timing (`docs/performance.md`).

TAA's headset test (product owner, 2026-12-21, 2468 x 2740 an eye, 144 Hz): all went well, no trails, no issues, the
cost as expected. Measured with the profiler, medians a frame: the game's drawing 2.6 ms an eye; the graphics card's
whole frame 6.87 ms with SMAA and 6.87 with TAA (TAA's own some 0.32 ms, SMAA's 0.18), 7.16 with DLAA (DLSS 0.86 ms an
eye, as the bench foretold, while looking at cheaper places). The outline width at 0 %: "looks amazing", but the white
edge that shows what the player is about to use (a truck, a button) goes too. Read in outline_fs: it keeps the strongest
of four kinds it finds on its ring, white for the first (that edge), two colours of the game's constants for the next
two, and for the fourth the black ink, shaded with distance. The black ink alone cannot be left out by a constant or a
change in place; a copy of the shader of the mod's own could, checked pixel for pixel against the game's by a test.

Done after the plan: every DLSS choice with the same NVIDIA model, K, the default of DLAA, Quality and Balanced
(Performance's own, M, cost more than Quality). The bench: DLSS 1.12 ms an eye with Performance instead of 1.46, the
frame's parts 2.57 ms against Quality's 2.65, which is as before; not seen in the headset yet.

The black ink (product owner, 2026-12-21: without outlines the game "looks amazing", but the white edge must stay; and
"why does the outline go outside the edge and not right on it", which would fix distant grade sticks). Built: the
game's outline shader written again from its compiled code (`src/stereo/outline.hlsl`), which the mod hands the game in
the place of its own, with a headset, when the game's file is the known one. Read in the game's shader, and now
written down in `docs/architecture.md`: the outline of a marked thing (kind 4 of four: grade sticks by what is seen,
and the round spot the tools aim at by the game's code) is drawn *around* it, on a ring two widths away, and never on
the thing; every other edge is inked on both of its sides. Three choices, `outline_ink` in `DirtTownVR.ini`:

- `around`, the default: the game's look, with the ring on whole pixels as since the step before (the change in place
  of the game's file is deleted: the copy has it).
- `edge`: the ink on the thing itself. A stick one or two pixels wide is a whole dark line with nothing beside it; a
  wider thing of kind 4 has its two sides inked, a width each; every other edge is inked only on the nearer thing
  (a truck's edge on the truck, not on the ground behind it), so those lines are half as wide.
- `off`: no black ink. The white edge of what the player is about to use and the game's two coloured edges stay.

Checked with `py -3.12 tools/outline_check.py`, on the graphics card, without the game: the copy with the game's ring
beside the game's own shader, 28 made-up pictures (every kind of mark, sticks one and two pixels wide, steps in depth,
noise; 7 sets of constants): the largest difference is 0.00000012, one step of a float; 25 copies with one number
changed all fail; "around" is also the same as the game's file with the earlier change in place. With "edge" all 150
pixels of the sticks one and two pixels wide are inked and none beside them; with "around" none of the sticks and the
pixels beside them; "off" changes nothing but keeps every white and coloured pixel. Cost: none on the processor in a
frame; the graphics card's pass is the game's own (0.27 ms for the game's, around and edge, 0.24 for off, at 2016 x
2240 on the RTX 4090, rough; the bench cannot show it, the fake game has no outlines). Which kind is what in the game
is partly a guess, and "edge" is a look nobody has seen yet.

The launcher has the choice under More, below the outline width: "Black outlines: Around things, On the edge, Off",
in English, French and German; its window is 30 pixels taller for the row, and its pictures show no scroll bar.

Not tested in the game or a headset yet. To test, each choice in the same places (the launcher's "Black outlines",
or `outline_ink = around`, `edge`, `off` in `DirtTownVR.ini` beside the mod):

1. **The log** says `outlines: the game draws them with the mod's shader, on whole pixels, the black ink around` (or
   `edge`, `off`). If it says the game's shader is not the one the mod knows, the game was updated: say so.
2. **Around:** everything as before this step: distant grade sticks and pickets with an outline around them,
   vehicles, the white edge on a truck and on a button, the two coloured highlights (a tool's ring, a gate's), the
   round spot the tools aim at with its dark ring.
3. **Edge:** distant grade sticks and pickets are one dark line each, with no lines beside them, near and far; near
   ones keep their colour between two dark sides; vehicles' and buildings' edges are thinner and sit on the thing; the
   white edge and the coloured highlights as with "around"; the round spot: its rim dark, nothing around it. Do thin
   lines flicker more than with "around"? Is anything without an edge that should have one?
4. **Off:** no dark lines anywhere; the white edge on a truck and on a button and the coloured highlights still
   there; grade sticks in the distance still readable without their outline?
5. **Outline width** from 33 to 100 % with each choice, and each smoothing (F4) once with "edge".

The outline width's 0 % is gone: it was a test, it took the white edge and the coloured highlights away with the ink,
and "Off" now does what it was for. The width goes from a third again; a file that says 0 gives a third.

Also done after the plan: DLSS Ultra Quality, 0.77 of each side, a size of the mod's own (NVIDIA's Ultra Quality, which
drivers often do not name a size for), and F4 to DLSS from any start: after DLAA it gets to the DLSS the game started
with, else to Ultra Quality, with the textures a little softer (the log says so). The bench at 2848 x 3168: 2.69 ms,
between Quality's 2.65 and DLAA's 2.82, the game drawing 0.59 of the pixels. Not seen in the headset yet: sharpness and
distant grade sticks against Quality and DLAA.

- **Foundation** (sprint 0): repository skeleton, quality gates for all our code, CI on every branch, and continuous
  delivery (a merged pull request is a release). The launcher's build arrives with the launcher item.
- **The mod loads in the game** (sprint 1): through SDL's dynamic API, with SDL 3.4.0 (the game's version; a newer
  one crashed it) and `DirtTownVR.log`. Tested in game: the game plays unchanged.
- **Launcher MVP** (sprint 2): finds the game in Steam's libraries, shows what is missing and starts the game with the
  mod, without writing to the game's folder. Tested by the product owner.
- **OpenXR session** (sprint 3): the headset connects with the game, or the log says why not. Tested with a Valve Index.
- **Stereo view** (sprint 4): the game in the headset in 3D, looking around, recenter with a key, culling that follows
the
  headset. Tested with a Valve Index.
- **The headset's resolution and the cab's camera** (sprint 5): each eye has the resolution SteamVR asks for, outlines
  keep their width, the view leans with the cab and the driver's seat stays still. Tested with a Valve Index.
- **The interface in the headset** (sprint 6): menus, dialogs and the HUD on a panel fixed in the room, with a mouse
  cursor of the size and shape of Laffer's.
- **Launcher checks** (sprint 7): which VR software will show the game, and one report file for a player's problem.
- **Level horizon and settings** (sprint 8): F5 recenters, F6 levels the horizon, a settings file, the options in the
  launcher, thinner outlines.
- **A view fixed to the cab** (sprint 9): the eyes above the driver's seat whatever the driver or the bucket do, the
  seat read from the game's memory, looking around with the mouse and the right stick.
- **Fixes and wishes** (sprint 10): the world kept when tracking is lost, a resolution setting, the driver hidden, eye
  keys for each machine, lights and mirrors right, first person on foot (F7) and the cab view on getting in. Released
  as the first beta, v0.1.0, on 2026-12-18 (its release was removed when v0.2.0 came).
- **The game's memory, and performance** (sprint 11): which machine the player is in and which view the game shows,
  read at once from the game's memory, and the cab view set without a key; the eye offset kept for each kind of
  machine; first person at once on getting out. Less work in each frame, what only feeds the log behind `debug = on`,
  one search of the game's code at start, one full-size copy less a frame. Tools and notes to find the game's places
  again after an update (`docs/game-memory.md`). Released as v0.2.0 on 2026-12-19, as `dirt-town-vr-v0.2.0.zip`.
- **Performance** (sprint 12): where each frame's time goes, frame by frame (`debug = on`, `tools/profile_session.py`):
the stutter while digging is the game's own world steps; the seat asked of the renderer only for half a second; the keys
from SDL; the game's update of 2026-12-20 handled; a crash leaving a site fixed. Tested in the headset.
- **The launcher, and the rest of the performance work** (sprint 13): every option of the mod on one page, keys with
combos and gamepad buttons, the launcher kept open, an update notice, English, French and German (`lang`), its own icon;
the player's figure read from the game's draw list and its table of figures, with no search; the first eye drawn into
the mod's own image; the lenses' hidden area not drawn (a setting), black on the monitor; the monitor not stretched; the
cursor copied once. Tested in the headset. Released as v0.3.0 on 2026-12-20.
- **A loader's cab view that turned with the bucket**, with the game's options on or off and also without the mod: the
  view fixed to the cab (sprint 9) ended it in the headset. The turn is in the game's code (`face_between` in the
  official mod format).
- **The right stick on the bucket from the start:** the game's own controls page maps it (`loader.curl` and
  `loader.lift` on the right stick), so the mod needs nothing.

Later: see "Nice to have" in the scope; the bucket layer by default is in Quality of life.
