# Dirt Town VR: product

## Product Goal

Anyone with a PC VR headset can install Dirt Town VR in one step and play the whole game comfortably in VR: on foot,
in every machine and in the menus. When a game update breaks it, the fix ships in one session.

## Scope

### Essential (first release)

- Launcher: finds the game, installs and updates the mod, checks the OpenXR runtime, launches, collects logs.
- OpenXR only, on the game's D3D12 device. This covers SteamVR, Meta Quest Link, Virtual Desktop, Pimax and WMR.
- Per-eye resolution follows the runtime's recommended size, so the runtime's own render scale (SteamVR's resolution
  setting and the like) is the one control, as in ecke101's mod.
- Stereo rendering, with the game culling for what the headset sees (no missing edges, no world vanishing on turns).
- Head tracking and recenter.
- Camera modes the player can choose from, and a still seat (see "Camera modes").
- On foot: comfortable with gamepad or keyboard and mouse; no fake input sent to the game.
- Menus, dialogs and the game HUD readable in VR, with a large mouse cursor visible in the headset. Laffer's mod is the
  reference for both; in ecke101's mod the cursor cannot be seen.
- Desktop mirror: one eye, cheap, good enough to stream.
- Update resilience: game hooks are found at runtime, and a failure names what was not found in the log.

#### Camera modes

How the view moves with the game's camera; the head always moves freely on top of it. Tilting forward and back is pitch,
left and right is roll.

| Mode | Third person | First person (in the cab) |
| --- | --- | --- |
| Native | as in the flat game | as in the flat game |
| Horizon locked | as in the flat game, but no roll | no pitch and no roll |
| Cab locked | as in the flat game | fixed to the cab |

Separate options, for every mode:

- **Seat travel:** on (the driver's seat bounces, as in the game) or off.
- **Camera follows the bucket:** the game's own options, for the cab and for third person. They are on in the game by
  default, which is nauseating in a headset. To decide: whether the mod switches them off for new players.

Cab locked with seat travel off is the default. Until the player can choose, the mod always works like that.

### Nice to have (later releases)

- VR motion controllers.
- A world scale, and a camera the player can fly around with.
- Linux through Proton. The mod stays a Windows DLL there; keep the launcher portable when it costs little.
- Foveated rendering.
- Flat mode switch: a key that switches between VR and the normal flat game, with the flat game still shown in the
  headset (on a virtual screen) as well as on the monitor.
- Right stick controls the machine by default (the game's alternate control layer), not the camera.
- SimHub motion and force feedback, probably as a separate mod.

### Out

Music player, the demo, the OpenVR backend, performance overlay, image dump, the flat edition (Laffer's separate
no-VR launcher for SimHub players).

## How we work

- The product owner is Patrick; Claude is the development team.
- A session is a sprint: one sprint goal, one done increment, on its own branch.
- Continuous delivery: merging an increment's pull request into `main` releases it, with a new version and the pull
  request's description as release notes (see "Branches and releases" in `AGENTS.md`). Releases start once the mod is
  playable in VR.
- QA: the product owner tests in game and in the headset (Windows 11, Valve Index, SteamVR); the development team
  starts the game only when asked, and says what to check for each test.
- Test platform: Windows 11 with a Valve Index on SteamVR. Other headsets and runtimes are supported through OpenXR
  but not tested by us; player reports and logs cover them.
- Laffer's DirtTownVR and ecke101's dirttown-vr-mod (both MIT) are references for how things can be done. Learn from
  them, then implement it cleanly; never copy code as-is. Both are credited in the licence notices.

## Definition of Done

- Builds with warnings as errors, unit tests pass, CI is green.
- All our code is checked by a tool where one exists (C++, Python, Markdown, CI workflows, repository checks) and the
  lint is clean. The repository starts with no lint debt and keeps none.
- Unit tests where they pay off, mainly pure logic; no coverage target. A change players can see is tested in the
  headset by the product owner.
- Functions stay under 80 lines and complexity 25; files are split by concern.
- Docs change in the same commit: `README.md` for players, `docs/architecture.md` for developers. No dead code.
- One topic per commit, and no AI attribution anywhere.
- A pull request whose description tells players what changed, merged into `main` by the product owner, which releases
  it.

## Current sprint

Kept up to date during the sprint, so work can resume after an interruption. While an increment waits for its headset
test, the next one is built on a branch on top of it, with work that can be tested without a headset.

### Sprint 6: interface, waiting for the headset test

Branch: `sprint-6-ui`. The build to test is in `dist/headset-test`, with sprints 7 and 8 in it.

**Goal:** the game's menus, dialogs and HUD can be read and used in the headset, with a mouse cursor that is easy to
see.

Decided: the monitor keeps its interface, and the headset shows the same on a panel fixed in the room, as Laffer's mod
does. In play that panel also has the HUD. Size and distance are set after the first headset test.

Steps: [x] how the game draws its interface and both mods show it, [x] the interface on a panel, [x] a large mouse
cursor in front of it, [x] headset test: the interface is good, the cursor far too large, [x] a cursor of the size and
shape of Laffer's, [ ] the product owner's look at it.

### Sprint 7: launcher

Branch: `sprint-7-launcher`, on top of sprint 6.

**Goal:** the launcher says which VR software will show the game, or that none is set up, and saves one file with all we
need when a player has a problem.

Steps: [x] OpenXR runtime in the checklist, [x] the report with the mod's log, [ ] the product owner's look at it.

### Sprint 8: level horizon

Branch: `sprint-8-camera`, on top of sprint 7.

**Goal:** the player can choose a view that stays level, and a driver's seat that bounces, and the choice is kept.

Decided: F5 recenters (F7 until sprint 7) and F6 switches the horizon in the game. The game is known to use F1, F8 (debug
dump) and F9 (record), Steam F12 (screenshot) and Shift+Tab. The seat is an option in the launcher only, as the game
reads it once, when it loads its machines. Not built: a Native mode apart from Cab locked. The mod uses the game's own
cab camera, so the two are the same until the cab view is held still against the mouse and the bucket, which needs the
cab's own place and turn.

Steps: [x] settings file, [x] level horizon and F6, [x] options in the launcher, [ ] headset test: F6 on a slope in a
cab, on foot and in third person: in a cab the view slides when the mouse moves up and down, see sprint 9, [x] thinner
outlines, as distant pickets still had lines beside them, [ ] the product owner's look at them.

### Sprint 9: a view fixed to the cab

Branch: `sprint-9-cab`, on top of sprint 8.

**Goal:** in a cab, the view stays where the driver's eyes are and looks where the cab does, whatever the driver's body or
the bucket do. The mouse turns it around that fixed point, when the player wants so.

Decided:

- The cab is where the driver's seat is, found through the driver the game draws (the product owner's idea). How, and why
  it does not depend on the machine, is in `docs/architecture.md`.
- The view does not follow the bucket, in a loader or an excavator, with the game's options on or off.
- The eyes' place is above the seat, and has nothing to do with the driver's head, apart from the height, taken on
  getting in. When the driver cannot be found, the view is the game's camera.
- Level horizon is the same place with the cab's heading only.
- The mouse and the right stick turn the view in a cab around the eyes, as far as they turn the game's camera, as an
  option, on by default. F5 looks ahead again, and so does pushing in the left stick, as in the game.
- Outside a cab, the view tilts only when the player tilts it, not when the game avoids the ground.

Recorded on 2026-12-16 (branch `spike-seat`, not to be merged), in seven machines: the seat's place moved 0.0 mm while
parked, also while the mouse moved; the game's camera breathed by 1 mm and moved by up to 24 cm with the mouse; a
bending loader turned it by up to 20 degrees from the cab.

Steps: [x] recordings, [x] a first version that worked the seat's place out from the frames before: it jittered, [x] a
second one, with the game's camera and its settings for the head: the camera still moved by 11 cm to each side, [x] a
third that asks the game's renderer for the seat before each frame: flawless in the headset, but it costs 0.3 to 1 ms of
each frame on a fast PC, [x] the seat read from the game's memory, where it was right before the drawing in all of 2000
frames, [x] headset tests of that with several machines and in Valley: pretty good, [x] looking around with the gamepad,
[x] a camera on foot that does not tilt by itself, [ ] headset test: on foot against walls while turning, and the bucket
with the right stick.

### Sprint 10: fixes and wishes

Branch: `sprint-10-fixes`, on top of sprint 9, whose end is the tag `good-sprint-9`.

**Goal:** the flaws and wishes that came up during sprint 9, one commit each, then one test of all of them.

Decided: a Native mode waits. The lenses' corners come last. A first person view, also on foot, matters more.

Steps: [x] the world stays when tracking is lost, [x] no extra drawing while parked, [x] a resolution setting, [x] the
driver hidden in the cab, [x] keys to move the view in each cab, [x] lights whole in both eyes, [x] mirrors right up
close, [x] first person on foot, and the cab view after getting into a machine, [x] headset test: on foot the walker was
never found, the driver stayed whole, the cab view did not come by itself, the view stayed still with the bucket, [x]
the camera behind the player that tilted only with the player removed, [x] keys above the arrows instead of the keypad,
[x] the launcher switches the bucket cameras off, [x] every part of the driver hidden (a guess) and logged, [x] the
walker search logged, [x] second to fourth headset tests: the driver hidden, the walker found on foot, the cab view by
itself, the keys; the walker needed its lean, the view behind a machine its own camera, [x] fifth headset test: first
person on foot, the cab view by itself and third person behind a machine work; the eye offset comes back in most
machines, not all. Released as it is, at the product owner's word.

### Sprint 11: a machine known by its name

Branch: `sprint-11-machine-name`. Theme: stability and compatibility.

**Goal:** the mod knows from the game's memory, at once and for certain, whether the player walks and which machine
they are in, and keeps the eye offset for each kind of machine. The more the mod reads from the game, the less it
guesses: simpler, faster, without visible transitions.

Found: the game's own check whether the player walks reads, in its world (the object its renderer is given), what the
player controls, its index and the machine list; a walker is a machine to the game. dirttown-vr-mod keeps these places
in a table for each build; they moved in the staging build, so the mod finds them in that check's code instead. Each
machine has its name at +8 (letters) and +16 (count), as the game's F8 dump reads it: `large_loader_2`, `walker`.

Steps: [x] the player's machine read from the game's world and logged, [x] the eye offset kept by the kind of machine
(the cab signature gone, and the offsets kept by it until now), [x] on foot and in a machine from the name (no more
guess by the nearest figure; seated, no search for the walker), [x] headset test: every machine named, offsets back most
of the time; getting out showed third person for 0.3 s, and the offset came in as a step, [x] first person at once on
getting out, [x] the view and offset in place from the first frame at the seat, [x] the cab view asked after 0.1 s
instead of 0.6, [x] how to find what the mod reads in the game's memory, written down (`docs/game-memory.md`,
`tools/game_memory.py`), [x] headset test: every first frame right after the first visit of a kind; getting out 1 to 3
frames late, [x] a guided watch of the game's memory (`tools/memory_watch.py`), [x] the view (chase or cab) read from
memory: found by the watch at world +0x15500, the machine's index plus one in the cab, [ ] the walker and the seat read
from the player's machine, [x] headset test: the view read in nine machines, 7 ms after each press; the game shows the
cab view it remembers from the first frame, and the mod's press then threw the player out of it, [x] C pressed at once
on the game's chase view, never on its cab view, [x] the eye keys do nothing in third person, [x] the game's record of
its view found by watching its writes (world +0x34a00), and set by hand in the game: the cab view at once, [x] the mod
sets that record instead of pressing C, so a rebound key does not matter, [x] headset test: the cab view set six times,
shown 5 to 7 ms later, no key pressed; the remembered cab view kept; in the hauler the seat came 0.26 s late, [x] the
seat asked each frame once the cab view is shown, [ ] headset test.

## Product Backlog

Set by the product owner on 2026-12-19: the next sprints each take their goal from one of four themes, below in no
fixed order. The order of the items inside a theme is the order of work. Each item is refined when it comes up, not
before. The current sprint's item is in "Current sprint".

Sources: the product owner's headset tests, and a first outside tester on 2026-12-18 (a streamer, Agathos_Deimon, with a
weaker PC, comparing with Laffer's mod in the same places at the same resolution).

### Performance

The game writes its own times in its log when it closes (`gpu cost`, `tick cost`), for both eyes together. On an RTX
4090 at 2468 x 2740 pixels for each eye, graphics "ultra", on 2026-12-17, typical and slow (5 of 100) frames:

| | Graphics card | of it the scene | shadows | One step of the game's world, 60 a second |
| --- | --- | --- | --- | --- |
| Test map | 5.4 to 6.3 ms, 8.1 | 4.0 to 4.7 ms | 0.4 to 0.5 ms | 2.7 to 5.7 ms, 8.2 |
| Valley, on foot and driving | 6.1 to 10.5 ms, 12.3 | 5.0 to 8.0 ms | 0.3 to 0.7 ms | 2.7 to 4.9 ms, 9.6 |

A frame at 144 Hz has 6.9 ms, at 120 Hz 8.3, at 90 Hz 11.1. So in Valley both the graphics card and the frames with a
step of the world are over it at 144 Hz, and SteamVR halves the rate.

The outside tester, big map, sitting in the excavator, then digging, medium settings, in SteamVR's frame times:

| | Graphics card, still | Processor, still | Graphics card, digging | Processor, digging |
| --- | --- | --- | --- | --- |
| Laffer's mod | 8.8 to 9.1 ms | 7.2 to 7.4 ms | 10.0 to 10.2 ms | 12.6 to 12.8 ms |
| Ours | 8.8 to 9.1 ms | 6.8 to 7.0 ms | 8.8 to 9.2 ms | 13.8 to 15 ms |

1. **The view stutters when the cab turns**, more while streaming, hardly at all with Laffer's mod in the same place.
   Felt in the headset and seen by viewers. To measure first: whether the seat is found a frame late for the view fixed
   to the cab, or the frame comes late.
2. **The processor's time while digging**, about 1.5 ms over Laffer's mod, though ours is better sitting still. To look
   at: what our hook does for every draw (the figure and cab searches), and whether the game does work twice, once for
   each eye, that it could do once.
3. **Spikes for 20 to 30 s after a map loads**, on the graphics card and the processor. First: whether the flat game
   has them too.
4. Give the runtime the depth as well, so it can do better when a frame is late.
5. Leave out the corners that the lenses never show. Last: they differ between headsets, and it relies on each runtime
   to report them (OpenXR's visibility mask).

### Stability and compatibility

The mod knows the machine, the seat and the walker at once, every time. Now it guesses them from what the game draws,
with waits between steps.

1. **A machine known by its name.** The game's debug dump (F8) lists every machine with its class (`large_loader`,
   `excavator`, `dirtbike`) and whether the player is seated in it, so both are in its memory. Until then a machine is
   known by the meshes of its cab.
2. **The eye offset does not come back in every machine** (fifth headset test, 2026-12-17). Some cabs gave small keys
   such as `132 3 0`, `228 228 0` and `456 3 0` next to full ones such as `16062 16062 2190`: their largest meshes are
   not always among those found, so the key changes between visits. Item 1 would end it.
3. **Getting in and out of a machine in one clean step.** Now the view goes through several stages, with a pause
   between each: a large camera move to third person, back to first, the game's third person camera moving while the
   player gets in, then the cab view, then the eye offset. Wanted: in the right view at the right place at once on
   getting in, or else one smooth transition. That needs the machine and its seat known sooner: the mod waits 0.6 s
   before pressing the key for the cab view, 0.1 s for the driver's eyes to settle, and a second before it knows the
   machine and its offset.
4. **The cab view without pressing the game's key.** The mod presses C once after the player gets into a machine,
   which the product owner finds a bit janky. Something better: the game's own view setting, if it can be found.
5. **First person on the dirt bike.** The rider leans with the bike, so the walker's view stops there; a view fixed to
   the rider, as the cab's is to the seat, would do.

### Quality of life

1. **The launcher stays open**, as an option: now it closes as soon as the game starts, so every game needs it opened
   again. Wanted: it waits, out of the way, and comes back when the game closes.
2. **Keys chosen in the launcher** for every key of the mod (recenter, horizon, first person, the six eye keys).
3. **A countdown before recentering**, as an option, as in Laffer's mod: time to sit back and look ahead after pressing
   the key.
4. **A download with our own name.** The release zip is called as Laffer's (`DirtTownVR-v0.1.0.zip`); for example
   `dirt-town-vr-v0.1.0.zip`, as the repository. The product owner agreed with the tester.
5. **A better first person on foot:** the view tilts up and down with the mouse and the stick, as an option (it now
   turns only to the sides with them, and up and down with the head), and the tools point where the player looks
   (product owner, 2026-12-19). DirtTownVR tried aiming where the player looks and removed it (`docs/upstream.md`):
   read why first.
6. **The bucket layer by default:** the right stick works the bucket from the start instead of looking around. The game
   has a button for it (LB, which its options can make a toggle). To look at first: whether the game's own controls page
   can swap the two layers, as its settings have a name for each (`loader.orbit` with `pad` and `pad_alt`).
7. **A camera locked to the character in third person.** The game's camera floats behind the character and rises and
   sinks with the ground where it stands, which is what makes it jarring in a headset; its tilt is fine, as in a
   machine. Wanted: the camera at a fixed place from the character, moving only as the character does, perhaps still
   stopping at walls. Later, as an option: the up and down movement smoothed, only while the character moves. The
   game's settings for its own camera have names (`chase.floor`, `chase.floor_ease`, `chase.sight_clear`). The mod's
   earlier answer, a view that tilts only when the player does, did not help and is gone.

8. **First person on the dirt bike**, as an option: the game has only a chase view on it. The view fixed to the
   rider's seat, as in a cab, with the rider hidden; the bike leans in turns, so a level horizon matters there.

Decided: holding F5 puts the eye offset back; the controller does not, as the offset is set with the keyboard (product
owner, 2026-12-19).

Watched, not planned: the game once started behind the launcher for the tester, and not the second time.

### Quality

The picture as good as the flat game's, in both eyes. The tester found it sharp, with clean outlines and grade sticks
that look right: kept as it is.

1. **Shadows in the headset** (seen in sprint 5, cause not known): they are wrong at some camera angles, when looking at
   distant trees. The game has three shadow maps, one far away (`farShadow` in its shaders), and draws them for each eye,
   fitted to a camera that sees more than its own. To find out: a picture of it, and whether both eyes show the same.
2. **Flickering**, foliage first. The tester sees it in the flat game too. To find out: whether the headset makes it
   worse, and whether the game smooths edges over frames in a way the two eyes break.
3. **White boundary lines on the beach** show with our mod and not with Laffer's. To find out: whether the flat game
   draws them; if not, we draw something we should not.

Not a problem: SteamVR gives both mods the same settings, as it keeps them for the game's program, which both run in.
One virus scanner of many on VirusTotal (SecureAge) flags the launcher; a false positive, as for both other mods.

Not worth it, for performance:

- Shadows once for both eyes: at most 0.3 ms.
- One copy of each eye's picture instead of two: calculated, not measured, 0.1 ms for both eyes on an RTX 4090 and
  0.3 ms on an RTX 3060, for a risk that the two eyes are treated differently.

Left to the game's developers:

- **A loader's cab view moves with the bucket**, with the game's "Cab follows the bucket" on or off, and also without
  the mod; an excavator's does not. The option (read at game+0x8efe4f) only decides whether the bucket is added to the
  view, by `cab.follow_share`, and the mod setting that share to 0 did not help. The cab may tilt on its tyres. The
  view fixed to the cab (sprint 9) ends this in the headset. The half turn is in the game's code, not a number it reads.
  In the official mod format it is an option, `face_between`: the example loader without that line would be a loader
  whose view does not turn, as a separate machine.

Done:

- **Foundation** (sprint 0): repository skeleton, quality gates for all our code, CI on every branch, and continuous
  delivery (a merged pull request is a release). The launcher's build arrives with the launcher item.
- **The mod loads in the game** (sprint 1): through SDL's dynamic API, with SDL 3.4.0 (the game's version; a newer
  one crashed it) and `DirtTownVR.log`. Tested in game: the game plays unchanged.
- **Launcher MVP** (sprint 2): finds the game in Steam's libraries, shows what is missing and starts the game with the
  mod, without writing to the game's folder. Tested by the product owner.
- **OpenXR session** (sprint 3): the headset connects with the game, or the log says why not. Tested with a Valve Index.
- **Stereo view** (sprint 4): the game in the headset in 3D, looking around, recenter with a key, culling that follows the
  headset. Tested with a Valve Index.
- **The headset's resolution and the cab's camera** (sprint 5): each eye has the resolution SteamVR asks for, outlines
  keep their width, the view leans with the cab and the driver's seat stays still. Tested with a Valve Index.

Later: the monitor's picture (the left eye, stretched, while the headset is worn), VR controllers, Linux, foveated
rendering, the flat mode switch shown in the headset, right stick on the machine by default, the SimHub and force
feedback mod.
