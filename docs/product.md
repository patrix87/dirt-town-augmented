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
  default, which is nauseating in a headset, so the launcher switches them off each time it starts the game.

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
  request's description as release notes (see "Branches and releases" in `AGENTS.md`). Releases are on since the first
  beta (2026-12-18); a pull request labelled `release:skip` is merged without one. The download is
  `dirt-town-vr-vX.Y.Z.zip`, with our own name everywhere.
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
- A pull request whose description tells players what changed, merged into `main` by the product owner or at their
  word, which releases it.

## Current sprint

Kept up to date during the sprint, so work can resume after an interruption: the goal, the decisions, the steps done.

None open. Sprint 11 was merged and released as v0.2.0 on 2026-12-19. The next sprint starts from the proposed order at
the top of the Product Backlog, once the product owner has chosen.

## Product Backlog

Set by the product owner on 2026-12-19: the next sprints each take their goal from one of four themes, below in no
fixed order. The order of the items inside a theme is the order of work. Each item is refined when it comes up, not
before. The current sprint's item is in "Current sprint".

Sources: the product owner's headset tests, and a first outside tester on 2026-12-18 (a streamer, Agathos_Deimon, with a
weaker PC, comparing with Laffer's mod in the same places at the same resolution).

Proposed order of the next sprints (development team, 2026-12-19; for the product owner to decide):

1. **Performance:** the stutter when the cab turns, the processor's time while digging and the spikes after a map loads,
   starting with one session in Valley with `debug = on` to see where the time goes since sprint 11.
2. **Quality:** anisotropic filtering for the shimmering trees, and the white lines on the beach.
3. **Quality of life:** the launcher stays open, and keys chosen in the launcher.
4. **Stability:** getting out in one frame, and the driver's eyes from the machine's data.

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
2. **The processor's time while digging**, about 1.5 ms over Laffer's mod, though ours is better sitting still (tester,
   v0.1.0). Sprint 11 removed the cab search, most of the figure work in each draw and the copy of every uniform block,
   so to measure again first; then whether the game does work twice, once for each eye, that it could do once.
3. **Spikes for 20 to 30 s after a map loads**, on the graphics card and the processor. First: whether the flat game
   has them too.
4. Give the runtime the depth as well, so it can do better when a frame is late.
5. Leave out the corners that the lenses never show. Last: they differ between headsets, and it relies on each runtime
   to report them (OpenXR's visibility mask).

### Stability and compatibility

The mod knows the machine, the seat and the walker at once, every time. Since sprint 11 it reads from the game's memory
which machine the player is in and which view the game shows, and sets the cab view itself; the seat and the walker are
still found from what the game draws first.

1. **Getting out in one frame.** First person comes 1 to 3 frames after getting out, while the walker's place is found
   again (headset test of 2026-12-19). Wanted: the walker's place read from its machine, which the mod knows now; the
   places it reads today are in a list the game draws from (`docs/game-memory.md`).
2. **The driver's eyes from the machine's data**, so the first boarding of each kind of machine needs no measuring
   either (`docs/game-memory.md`).

### Quality of life

1. **The launcher stays open**, as an option: now it closes as soon as the game starts, so every game needs it opened
   again. Wanted: it waits, out of the way, and comes back when the game closes.
2. **Keys chosen in the launcher** for every key of the mod (recenter, horizon, first person, the six eye keys).
3. **A countdown before recentering**, as an option, as in Laffer's mod: time to sit back and look ahead after pressing
   the key.
4. **A better first person on foot:** the view tilts up and down with the mouse and the stick, as an option (it now
   turns only to the sides with them, and up and down with the head), and the tools point where the player looks
   (product owner, 2026-12-19). DirtTownVR tried aiming where the player looks and removed it (`docs/upstream.md`):
   read why first.
5. **The bucket layer by default:** the right stick works the bucket from the start instead of looking around. The game
   has a button for it (LB, which its options can make a toggle). To look at first: whether the game's own controls page
   can swap the two layers, as its settings have a name for each (`loader.orbit` with `pad` and `pad_alt`).
6. **A camera locked to the character in third person.** The game's camera floats behind the character and rises and
   sinks with the ground where it stands, which is what makes it jarring in a headset; its tilt is fine, as in a
   machine. Wanted: the camera at a fixed place from the character, moving only as the character does, perhaps still
   stopping at walls. Later, as an option: the up and down movement smoothed, only while the character moves. The
   game's settings for its own camera have names (`chase.floor`, `chase.floor_ease`, `chase.sight_clear`). The mod's
   earlier answer, a view that tilts only when the player does, did not help and is gone.
7. **First person on the dirt bike**, as an option: the game has only a chase view on it. The view fixed to the
   rider's seat, as in a cab, with the rider hidden; the bike leans in turns, so a level horizon matters there.

Decided: holding F5 puts the eye offset back; the controller does not, as the offset is set with the keyboard (product
owner, 2026-12-19).

Watched, not planned: the game once started behind the launcher for the tester, and not the second time.

### Quality

The picture as good as the flat game's, in both eyes. The tester found it sharp, with clean outlines and grade sticks
that look right: kept as it is.

1. **Shimmering trees in the distance**, the foliage flickering the tester saw too. Thin leaves far away cover less than
   a pixel, and the game smooths no edges. Ways: the samplers of the game's textures made anisotropic, which the mod
   can ask for where the game creates them (cheap, for textures seen at a slant); or smoothing over frames (TAA), which
   dirttown-vr-mod has, off by default (more work, and the two eyes must each keep their own history).
2. **White boundary lines on the beach** show with our mod and not with Laffer's. To find out: whether the flat game
   draws them; if not, we draw something we should not.

Known, not ours: the shadows flicker at some camera angles in the flat game too (product owner, 2026-12-19); the
README says so.

Not a problem: SteamVR gives both mods the same settings, as it keeps them for the game's program, which both run in.
One virus scanner of many on VirusTotal (SecureAge) flags the launcher; a false positive, as for both other mods.

Not worth it, for performance:

- Shadows once for both eyes: at most 0.3 ms.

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

Later: the monitor's picture (the left eye, stretched, while the headset is worn), VR controllers, Linux, foveated
rendering, the flat mode switch shown in the headset, right stick on the machine by default, the SimHub and force
feedback mod.
