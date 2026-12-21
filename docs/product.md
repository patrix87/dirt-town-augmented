# Dirt Town VR: product

## Product Goal

Anyone with a PC VR headset can install Dirt Town VR in one step and play the whole game comfortably in VR: on foot,
in every machine and in the menus. When a game update breaks it, the fix ships in one session.

## Scope

### Done (v0.1.0 and v0.2.0)

A launcher that finds the game, checks the VR software and starts the game with the mod; OpenXR on the game's own
graphics device, at the resolution the runtime asks for; stereo with the game culling for the headset; head tracking
and recentering; the view fixed to the cab's seat, with a level horizon as an option (F6) and the seat's bounce off;
first person on foot (F7) and the cab view on getting in; menus, dialogs and the HUD on a panel with a large cursor; the
left eye in the game's window; hooks found at runtime, with the log naming what was not found. Details in "Done" at the
end of the backlog.

### Essential, still open

- The launcher updates the mod: it finds a new release and installs it, keeping the settings.

### Nice to have (later releases)

- VR motion controllers, for the mod's actions too: their bindings beside the keyboard's and the gamepad's
  (`src/common/keys.h`), read through OpenXR actions.
- A world scale, and a camera the player can fly around with.
- Linux through Proton. The mod stays a Windows DLL there; keep the launcher portable when it costs little.
- Foveated rendering.
- Flat mode switch: a key that switches between VR and the normal flat game, with the flat game still shown in the
  headset (on a virtual screen) as well as on the monitor.
- A native camera mode: the game's own cab camera, moving with the driver's head, as in the flat game.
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

### Sprint 12: performance

Branch: `sprint-12-performance`. Theme: performance. Built while the product owner is away (2026-12-20), tested after.

**Goal:** the mod does no work it does not need in a frame, and where a frame's time goes is known, frame by frame,
with a session that shows whether the stutter when the cab turns is the mod's or the game's.

Feedback of the outside tester on v0.2.0 (2026-12-20): distant grade poles and vehicle outlines flicker as if drawn in
one eye, new since v0.1.0; the stutter is still there, and the frame times are no better, perhaps worse while digging;
some controls (throttle and brake axes) need binding again when the game starts through the launcher; Windows Defender
flags v0.1.0 (`Behavior:Win32/DefenseEvasion.A!ml`); the game smooths edges from its Medium settings (FXAA, in its
shaders).

Steps: [x] each eye copied right after it is drawn again (the left eye taken from the game's image showed the game's
FXAA in one eye only), [x] each frame's times in a file with `debug = on` (`DirtTownVR-frames.csv`), [x] a guided
session for them (`tools/profile_session.py`), [x] the per-draw hooks looked at: a few nanoseconds, left as they are,
[x] how much uniform data the mod looks through in a frame, in the log with `debug = on`, [x] where the game has a
machine's place: one of the machine's own functions, from its F8 dump (to use with the product owner in the game), [x]
the tester's feedback in the backlog: smoothing edges (FXAA, SMAA, FSR, DLSS), forgotten controls, Windows Defender, [x]
how often the game draws into the eyes' image after its renderer, in the log with `debug = on` (whether its FXAA is the
cause), [x] the seat asked in every frame only for half a second after the cab view shows, then four times a second
until found, as in v0.1.0 (v0.2.0 asked in every frame as long as it was not found: a third run of the game's renderer
each frame, a likely cause of the tester's slower digging), [x] the product owner's rule written into the backlog: every
piece of work in a frame asked whether it has to run; two runs of the renderer a frame, no more, [x] the keys from SDL's
keyboard state, not thirty calls to Windows a frame, [x] where the view's matrices are in the game's data, in the log
with `debug = on`, [x] a spoken session that finds the path to the seat and the walker (`tools/pointer_path.py`), [x]
the game's update of 2026-12-20 (build 27535554) handled: its machine list is now a pointer and a count, and the mod
knows both shapes, [x] the pointer path session: the seat and walker places are entries of the game's draw list, rebuilt
each frame, so no fixed path; the machine keeps its parts' places, [x] the profile session: the digging stutter is the
game's own world steps (8.6 ms), the mod's drawing about a millisecond, [x] the dominant eye taken from the game's image
again (the game draws nothing into it after its renderer), its Direct3D resource held until the headset's copy (a crash
on leaving a site, fixed and tested), [x] headset test: no crash leaving a site; digging feels the same at 120 Hz (its
slowest frames 9.1 to 9.5 ms, over 8.3).

### Sprint 13: the launcher

Branch: `sprint-13-launcher`, on top of sprint 12, which waits for the product owner's headset test and its two
guided sessions (`tools/pointer_path.py`, then `tools/profile_session.py`, with `debug = on`, already set in
`build/Release/mod/DirtTownVR.ini`). Theme: quality of life. Built while the product owner is away (2026-12-20).

**Goal:** every option of the mod in the launcher, its keys chosen there, and a launcher that is clear for every
player, with SteamVR or another VR software, and can stay open while the game runs.

Decided (product owner, 2026-12-20): keys chosen in the launcher; an option to look up and down with the mouse and the
stick on foot; an option to keep the launcher open while the game runs, back when it closes; a nicer look; the
development team proposes what else should be set there.

Steps: [x] the mod's keys in the settings, [x] the mod reads them, [x] looking up and down on foot, as an option
(relative to the game's camera's tilt when the walk began, or at the last recentering), [x] the launcher kept open while
the game runs, as an option, [x] the launcher's new look: the checklist in one line when ready, the options in tabs
(View, Keys, More), each key chosen by pressing it, clashes in red, [x] the dominant eye as a setting: the monitor shows
it, drawn last (right by default), [x] "Update available" beside the version when a newer release is out (one request to
GitHub's public API at start, out of the window's way; never for a local build), opening its page, [x] the launcher on
one page, its wording the product owner's, larger buttons, "Reset keybinds" as a plain button, no button for the mod's
folder (product owner, 2026-12-20), [x] an icon: our goggles, in the exe and in the window (none of the game's art
shipped), [x] local builds show the last release and the commits since ("0.2.0+28, local build"), [x] the launcher's
text in one file per language (`lang/en.txt` the English, built in as the fallback), chosen in the launcher or Windows'
own, [x] French and German (the lint checks that they are complete), [x] key combos (Ctrl, Shift, Alt) and gamepad
buttons for every action, one or one held and another pressed, none by default (product owner, 2026-12-20; VR
controllers later, kept in mind), [x] the fake game and the smoke test on their own copies of the mod, so they keep the
log of the last game for a report, [x] the cursor's picture copied to the headset once, not in every frame, [x] the
first eye drawn into the mod's own image, one full-size copy fewer a frame (not tested in a headset yet), [x] the
lenses' hidden area not shaded (OpenXR visibility mask; not tested in a headset yet), [x] the player's figure found in
the game's draw list and read from its table of figures, instead of searching all its memory 4 MB a frame for seconds;
the seat's frame from the machine was checked in the game and is not in step with the drawn driver while moving
(`tools/seat_layout.py`), so the view stays on the driver, [x] headset test (2026-12-20: all of it right; the table of
figures was not found, fixed), [x] the product owner's asks after it: the monitor's picture in the window's shape, not
stretched; the lenses' hidden area black on the monitor; the hidden area a setting, on by default, [x] the shadows that
lighten around the player: the game's shadow shaders read, the lead (the view the pixels keep) ruled out, and what the
game's three shadow maps cover around each eye in the log with `debug = on`, to find the cause in one session (backlog,
Quality, item 2), [ ] headset test of those.

Added (product owner, 2026-12-20): every performance improvement left in the backlog, in this sprint, released tonight.
The development team first left some for after the release, and the product owner asked for all of them: the draw list,
the table of figures, the first eye and the lenses' hidden area are in. Left out, as they save nothing while playing:
the interface copied only when it changes (the game draws it anew in every frame, and telling a change costs about what
the copy does), the renderer found in the game's code (only the first 60 frames at start, and fingerprints of code break
with updates), the depth to the runtime (one more copy a frame, for runtimes that use it when a frame is late, not
SteamVR's).

## Product Backlog

Set by the product owner on 2026-12-19: the next sprints each take their goal from one of four themes, below in no
fixed order. The order of the items inside a theme is the order of work. Each item is refined when it comes up, not
before. The current sprint's item is in "Current sprint".

Sources: the product owner's headset tests, and a first outside tester on 2026-12-18 (a streamer, Agathos_Deimon, with a
weaker PC, comparing with Laffer's mod in the same places at the same resolution).

Proposed order of the next sprints (development team, 2026-12-19; for the product owner to decide):

1. **Performance:** the seat and the walker read from the player's machine (item 1): the machine keeps its parts' places
   and turns, and the seat is its `cab_seat` part; no third run of the renderer and no search, and out of a machine in
   one frame.
2. **Quality:** the shadows around the eyes with the sun to the side, smoothing edges (the game's FXAA in each eye, then
   SMAA, DLAA some day), the white lines on the beach.
3. **Quality of life:** a message in the headset when a key changes something, the monitor's picture in its own shape.
4. **Stability:** the driver's eyes from the machine's data, the controls the game forgets (with the tester's logs).

### Performance

The mod uses no more of the processor and the graphics card than its task needs (product owner, 2026-12-19 and 20):
every piece of work in a frame is asked whether it has to run, and whether it is done the best way; nothing runs in a
frame that does not need to. The game's renderer runs twice a frame, once for each eye, and never a third time; what the
mod needs to know is read from the game's memory, not worked out from what the game draws. Measuring comes after, for
what is left. What runs now, and what it should be:

1. **The renderer a third time, for the seat or the walker, and the memory search for their place.** Until the mod has
   found where the game keeps them, it calls the game's renderer once more in a frame (every frame for half a second in
   a cab, then four times a second) and reads 4 MB of the game's memory in each frame: after each map loads, the first
   time in each kind of machine, and wherever the driver is not drawn where the mod looks. Found in sprint 12: the
   places it reads now are entries of the game's draw list, rebuilt each frame (0x120 bytes an entry, the place at
   +0x40; the list at world +0x16cb0, its count at +0x16cb8), so no fixed path leads to them; the player's machine keeps
   its parts' places (doubles) and turns itself, the way the game's F8 dump reads them (place at +0x40 of a part).
   Wanted: the seat as the machine's `cab_seat` part, and the walker as its own machine's, read directly, with no
   renderer call and no search, which also gets the player out of a machine in one frame (Stability, item 1).
2. **Three copies of the full picture a frame.** Done in sprint 13: two, both into the headset's images. The dominant
   eye, drawn last, is taken from the game's image (sprint 12), and the eye drawn first is drawn into an image of the
   mod's own, given to the game's SDL calls in the place of its final image. To check in the headset: both eyes alike
   (edges, outlines, colours, nothing of the other eye or of an earlier frame), also after a change of resolution, and
   in the log "the eye drawn first is drawn into the mod's own image".
3. **The player's figure looked for in each push** in first person and in a cab, to leave it out of the eyes. Wanted:
   one matrix compared with the place read from memory (with item 1).
4. **The interface panel copied to the headset in every frame**, and the cursor's picture too. Wanted: the panel only
   when the interface was drawn anew, the cursor once.
5. **The game's renderer and its resize found by watching its calls** for 60 and 30 frames at start, with a memory read
   at every call of every candidate. Wanted: found in its code, as the player's places are.
6. Give the runtime the depth as well, so it can do better when a frame is late.

Measured in sprint 12 (product owner's session, game build 27535554, 144 Hz): sitting 0.4 % of the frames late,
turning the cab 3.4 %, digging 26.4 %, walking 2.4 %. The mod's two renderer calls take 0.8 to 1.1 ms of a frame, most
of it the game's own drawing; the renderer was never asked for the seat. While digging, a frame is late every two or
three, at the rhythm of the game's 60 steps of its world a second: in those frames the game's own work outside the
renderer reaches 8.6 ms, more than a frame at 144 Hz (6.9 ms). So that stutter is the game's; 120 or 90 Hz gives each
frame 8.3 or 11.1 ms. The view's matrices are looked for in some 550 uniform blocks and 50 000 floats a frame, tens of
microseconds: not worth narrowing (they are at places 0, 16, 48 and 100 of the 532-float view block, and at 0 of the
20- and 60-float ones).

Done in sprint 12: the keys from SDL's keyboard state (about thirty calls to Windows a frame before), the seat asked in
every frame only for half a second. Looked at and left: each of the game's draws goes through the mod's hooks, a read
of the thread's number and a flag, a few nanoseconds.

Felt in the headset, cause not known from the code; to look at again once the items above are done:

- **The view stutters when the cab turns**, more while streaming, hardly at all with Laffer's mod in the same place
  (outside tester, v0.1.0; still there in v0.2.0). `tools/profile_session.py` shows in which step frames come late,
  and whose time it is.
- **The processor's time while digging**, about 1.5 ms over Laffer's mod, though ours was better sitting still (outside
  tester, v0.1.0); no better in v0.2.0, perhaps worse. Items 1 and 2 are the mod's work in each frame. The tester's
  `DirtTownVR.log` with `debug = on` would show the mod's part.
- **Spikes for 20 to 30 s after a map loads**, on the graphics card and the processor (outside tester). Item 1 runs
  then.

For reference, the game's own times (its log, `gpu cost` and `tick cost`) on an RTX 4090 in Valley before sprint 11:
6.1 to 10.5 ms on the graphics card for both eyes, 2.7 to 4.9 ms for a step of the world; a frame at 144 Hz has 6.9 ms.

### Stability and compatibility

The mod knows the machine, the seat and the walker at once, every time. Since sprint 11 it reads from the game's memory
which machine the player is in and which view the game shows, and sets the cab view itself; the seat and the walker are
still found from what the game draws first.

1. **Getting out in one frame.** First person comes 1 to 3 frames after getting out, while the walker's place is found
   again (headset test of 2026-12-19). The same work as Performance item 1: the walker's place read from its machine,
   which the mod knows now; the places it reads today are in a list the game draws from (`docs/game-memory.md`).
2. **The driver's eyes from the machine's data**, so the first boarding of each kind of machine needs no measuring
   either (`docs/game-memory.md`).
3. **Controls the game forgets when started through the launcher** (outside tester, v0.1.0 and v0.2.0): some bindings,
   such as the throttle and brake axes of every machine, need binding again. The launcher only changes the three
   "follows the bucket" lines of `settings.machine.toml`, so not that. A guess: with the mod the game's SDL calls go to
   our SDL, which may name some devices (a wheel, pedals) otherwise than the SDL inside the game, so the game does not
   match them to its saved bindings. The game's log names each device it opens: the tester's, with and without the
   mod, would tell.
4. **Windows Defender flags the download** (outside tester, v0.1.0: `Behavior:Win32/DefenseEvasion.A!ml`, a guess by
   its machine learning on what the program does, as it once did for UEVR). Not seen on the product owner's Windows 11.
   First: submit the zip to Microsoft as a false positive; later: signing the launcher and the mod.

### Quality of life

1. **A countdown before recentering**, as an option, as in Laffer's mod: time to sit back and look ahead after pressing
   the key.
2. **A better first person on foot:** the tools point where the player looks (product owner, 2026-12-19); looking up and
   down with the mouse and the stick is an option since sprint 13. Aiming is hard now: the game aims from its own camera
   behind the walker, while the player sees from the walker's eyes. The aim should come from the player's dominant eye
   (product owner, 2026-12-20), which is a setting since sprint 13 (OpenXR cannot tell it; right by default). DirtTownVR
   tried aiming where the player looks and removed it (`docs/upstream.md`): read why first.
3. **A camera locked to the character in third person.** The game's camera floats behind the character and rises and
   sinks with the ground where it stands, which is what makes it jarring in a headset; its tilt is fine, as in a
   machine. Wanted: the camera at a fixed place from the character, moving only as the character does, perhaps still
   stopping at walls. Later, as an option: the up and down movement smoothed, only while the character moves. The
   game's settings for its own camera have names (`chase.floor`, `chase.floor_ease`, `chase.sight_clear`). The mod's
   earlier answer, a view that tilts only when the player does, did not help and is gone.
4. **First person on the dirt bike**, as an option: the game has only a chase view on it. The view fixed to the
   rider's seat, as in a cab, with the rider hidden; the bike leans in turns, so a level horizon matters there.

More for the launcher (product owner, 2026-12-20):

- Smoothing edges, once it is there (Quality, item 1): DLAA some day.
- Not wanted: an option for the bucket cameras, eye positions to see or put back. Maybe later: the interface panel's
  size and distance (the layout is fine now).

More for the headset (product owner, 2026-12-20):

- **A message in the headset when a key changes something**, such as "First person: on". The mod draws nothing of its
  own in the headset yet; the countdown before recentering (item 1) needs the same.

Decided: holding F5 puts the eye offset back; the controller does not, as the offset is set with the keyboard (product
owner, 2026-12-19).

Watched, not planned: the game once started behind the launcher for the tester, and not the second time.

### Quality

The picture as good as the flat game's, in both eyes. The tester found it sharp, with clean outlines and grade sticks
that look right: kept as it is.

1. **Shimmering trees in the distance**, the foliage flickering the tester saw too. Thin leaves far away cover less than
   a pixel. The game smooths edges with FXAA from its Medium settings (`fxaa_fs` in its shaders; the tester saw jagged
   edges on Low). Ways, in order:
   1. Each eye with the game's FXAA: first, find whether the eyes get it at all, or only the game's window.
   2. SMAA for each eye: better edges than FXAA, from one frame, so no ghosting and no motion vectors.
   3. Later, behind the same inputs: FSR 3.1 (every graphics card, open source) and DLSS or DLAA (NVIDIA RTX), as
      smoothing over frames or to draw fewer pixels. They need the depth, a small shift of the camera each frame and a
      motion for every pixel, which the game does not make (only what stands still could be worked out), and a history
      for each eye. FSR 4 only runs on AMD's RX 9000 cards. dirttown-vr-mod has its own smoothing over frames (TAA),
      off by default.
   4. Anisotropic samplers: the mod can ask for them where the game creates its samplers (cheap, for textures seen at a
      slant, less for thin leaves).
2. **Shadows that lighten or vanish around the eyes**: standing in a truck's shadow with the sun 90 degrees to the left
   or right, the shadow turns lighter or goes (product owner, 2026-12-20; terrain not tried). Read in the game's shaders
   (sprint 13, `docs/architecture.md`): pixels do not use the view for the sun's shadows, only their place relative to
   the camera and three light matrices, which the mod does not touch. Found with the log's "stereo: shadows" lines
   (product owner's session, 2026-12-20): the game fits its sun map, 120 m wide, ahead of the camera, along the view.
   Facing the sun that is along the light, and the player stays in the middle (0.01 across the map); with the sun 87 to
   112 degrees to a side it is across the map, and the player is at its edge (0.92 to 0.99). From 0.9 of that edge the
   game's shaders take the far map, 600 m wide, whose shadow of a truck is coarse or gone. Both eyes alike. The game
   fits it so far ahead because the mod gives its renderer a camera with a field of view that covers the eye, much wider
   than the flat game's. Ways to a fix, to find first in the game's code: give the function that fits the maps a
   narrower field of view than the renderer's culling gets, or move the sun map's matrix back over the player in every
   use within the eye's renderer call (the maps' drawing and the pixels' lookup), if the game draws the casters near the
   player.
3. **White boundary lines on the beach** show with our mod and not with Laffer's. To find out: whether the flat game
   draws them; if not, we draw something we should not.

Known, not ours: the shadows flicker at some camera angles in the flat game too (product owner, 2026-12-19); the
README says so. So do distant grade sticks and some vehicle outlines (product owner and outside tester, 2026-12-20).

Not a problem: SteamVR gives both mods the same settings, as it keeps them for the game's program, which both run in.
One virus scanner of many on VirusTotal (SecureAge) flags the launcher; a false positive, as for both other mods.

Not worth it, for performance:

- Shadows once for both eyes: at most 0.3 ms.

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
- **A loader's cab view that turned with the bucket**, with the game's options on or off and also without the mod: the
  view fixed to the cab (sprint 9) ended it in the headset. The turn is in the game's code (`face_between` in the
  official mod format).
- **The right stick on the bucket from the start:** the game's own controls page maps it (`loader.curl` and
  `loader.lift` on the right stick), so the mod needs nothing.

Later: see "Nice to have" in the scope; the bucket layer by default is in Quality of life.
