# Dirt Town Augmented

**Play in VR, or in first person on your monitor. Sharper picture, mirrors you can use.**

[![Build](https://github.com/patrix87/dirt-town-augmented/actions/workflows/build.yml/badge.svg)](https://github.com/patrix87/dirt-town-augmented/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/patrix87/dirt-town-augmented?include_prereleases&label=release)](https://github.com/patrix87/dirt-town-augmented/releases)
[![Downloads](https://img.shields.io/github/downloads/patrix87/dirt-town-augmented/total)](https://github.com/patrix87/dirt-town-augmented/releases)
[![Licence](https://img.shields.io/github/license/patrix87/dirt-town-augmented)](LICENSE)

[![Download the latest release](https://img.shields.io/badge/Download-latest%20release-f2b321?style=for-the-badge)](https://github.com/patrix87/dirt-town-augmented/releases/latest)

A mod for **Dirt Town** on Windows: the whole game in a PC VR headset, and on your monitor the same graphics and
comfort without one. Install it in one step, or unzip it anywhere, and start the launcher; nothing is written into the
game's folder. It is free, and its code is open source (MIT). Until version 1.0 it was called Dirt Town VR. What
changed in each version is on the [releases page](https://github.com/patrix87/dirt-town-augmented/releases).

## Features

### In VR

- **The whole game in a headset:** on foot, in every machine and in the menus, with head tracking at the resolution
  your VR software asks for. Any PC VR headset with an OpenXR runtime: SteamVR, Meta Quest Link, Virtual Desktop,
  Pimax, WMR. We test it on a Valve Index with SteamVR.
- **Seated in the cab:** the view stays at the driver's seat; look around with your head, and with the mouse or the
  stick if you like. **Horizon Lock** keeps the horizon level; the driver's body is hidden and the seat still, unless
  you choose otherwise.
- **Head-based aiming and movement on foot:** tools aim where your head points, and you walk where you look.
- **The game's menus and HUD** on a large panel in front of you, with a large mouse cursor.
- **Comfort for your PC and your audience:** **Render Scale** from 40 to 150 %, the **Lens Mask** that skips
  what your lenses never show, and a **Spectator View** for streaming.
- **Take the headset off** and the game goes on on your monitor; put it back on and you are back in VR.

### On the desktop and in VR

- **Play on Desktop:** every feature below without a headset, and without any VR software.
- **First person** on foot (F7) and in the cab; on the desktop the mouse and the stick look around, up and down too.
- **Camera Offset:** move your view in the cab or on foot; each kind of machine keeps its own.
- **Enhanced Mirrors:** convex truck mirrors, wider than the game's, and each one turns with its own keys.
- **A settings menu in the game (F3):** change the mod's settings while you play, with the mouse, the keyboard or a
  gamepad.
- **A performance view (F2):** the refresh rate against your frames a second, late and dropped frames, the processor's
  and the graphics card's times, and a graph of the last seconds where every stutter shows as a spike.
- **Controls your way:** every key of the mod can be changed, on any keyboard layout, and given gamepad buttons.
- **Fixes:** the view no longer follows the bucket.
- **A launcher in English, French and German** that checks everything is ready, says when an update is out, and saves a
  bug report in one click.

### Graphics

- **Anti-Aliasing & Upscaling** in the place of the game's FXAA, which blurs more: **SMAA**, the mod's own **TAA**
  (any graphics card), **NVIDIA DLAA** and **DLSS** (RTX cards), **AMD FSR** Native AA and upscaling (any graphics
  card). **F4** cycles through them in play, to compare.
- **Outline Width** by type: thinner, or none, for Vehicles, Terrain & Foliage, Grade Sticks and Everything Else, and the
  Interaction and Colored Highlights.
- **Anisotropic Filtering** (16x) keeps the ground ahead sharp.

## Screenshots

| The launcher | The settings menu in the game (F3) |
| --- | --- |
| ![The launcher's Comfort tab, ready to play in VR](docs/images/launcher_ready.png) | ![The settings menu's Comfort tab, with the camera offset and the mirrors of the machine the player sits in](docs/images/menu_comfort.png) |
| Ready to play in VR, or on the desktop. | In a machine, the menu shows its camera offset and mirrors. |
| ![The Graphics tab, with a choice this PC cannot run greyed out](docs/images/menu_graphics.png) | ![The Controls tab, with a key used twice in red](docs/images/menu_keys.png) |
| Graphics: what your PC cannot run is greyed out, with why. | Controls: keys and gamepad buttons; a key used twice shows in red. |

## Install and play

The [latest release](https://github.com/patrix87/dirt-town-augmented/releases/latest) has two downloads, the same
mod in each:

- **The installer, `dirt-town-augmented-setup-vX.Y.Z.exe`**, the simplest: run it. It installs the mod for you alone,
  without administrator rights, in `%LOCALAPPDATA%\Programs\Dirt Town Augmented`, with a shortcut in the Start menu
  and one on the desktop (untick its box if you do not want it), and can start the launcher when it is done.
- **The zip, `dirt-town-augmented-vX.Y.Z.zip`**: unzip the whole of it anywhere, for example in your documents.

Either way, nothing goes into the game's folder. Then:

1. With Steam running, open **Dirt Town Augmented**: its shortcut once installed, or `Dirt Town Augmented.exe` in the
   unzipped folder. It finds Dirt Town by itself and says if anything is missing.
2. Press the button at the bottom, which says how the game will start: **Play in VR** when SteamVR is running, **Play on
   Desktop** when it is not. To play in VR, start SteamVR first: the button changes within a second or two. The desktop
   needs no VR software. With another OpenXR runtime (Meta Quest Link, Virtual Desktop, Pimax, WMR), the launcher cannot
   tell whether a headset is ready, so the button says **Play in VR**, and the game goes on the desktop if none answers.

**"Windows protected your PC":** the installer and the launcher are not signed, so the first time you open one,
Windows SmartScreen may stop it with that message. Click **More info**, then **Run anyway**. It is the same for the
installer and for `Dirt Town Augmented.exe` from the zip.

**Your settings** are kept in `DirtTownAugmented.ini`, in the `mod` folder beside the launcher: once installed, in
`%LOCALAPPDATA%\Programs\Dirt Town Augmented\mod`. The mod's log and the bug report are written there too.

**Updating:** when a newer version is out, the launcher says **Update available** beside its version; it opens the
release page. Close the launcher and the game first.

- **Installed:** download the new installer and run it. It installs over the old version, in the same folder, and
  keeps your settings and log. If the launcher or the game is still open, it offers to close them.
- **From the zip:** unzip the new version over the old one: your settings and log, in the `mod` folder beside the
  launcher, are kept.
- **From the zip to the installer:** install, then copy `DirtTownAugmented.ini` from the zip's `mod` folder into the
  installed one, and delete the zip's folder.
- **From Dirt Town VR 0.4.0 or earlier:** the mod is renamed, and its launcher, its folder and its files with it, so
  your settings do not carry over. Install the new version (or unzip it), choose your settings again in the launcher,
  and delete the old folder with its `Dirt Town VR.exe`.

**Removing:**

- **Installed:** in Windows' **Settings**, **Apps**, **Installed apps**, choose **Dirt Town Augmented**, then
  **Uninstall**. It asks whether to remove your settings, log and bug report too: **No** keeps them, for when you
  install it again.
- **From the zip:** delete the mod's folder.

Started from Steam, the game runs without the mod.

**If something does not work:** tick **Verbose Logging** in the launcher, play until it happens, then
press **Save Bug Report** beside it. It writes `DirtTownAugmented-report.txt` beside the launcher, with the mod's log, your
versions of Windows and the game, your graphics card and your VR software; your user folder's name is left out. Read it,
then add it to your [bug report](https://github.com/patrix87/dirt-town-augmented/issues). With verbose logging,
`DirtTownAugmented.log` beside the mod also tells where each frame's time goes and what the mod's searches saw, and
`DirtTownAugmented-frames.csv` beside it has the times of every frame.

## Controls

The keys the mod starts with. The launcher's **Controls** tab, or the settings menu in the game, changes each of them
and gives them gamepad buttons.

| Key | What it does |
| --- | --- |
| **F2** | Show or hide the performance view. |
| **F3** | Open or close the settings menu in the game. |
| **F4** | Cycle anti-aliasing, to compare: Off, SMAA, TAA, NVIDIA DLAA, each NVIDIA DLSS, each AMD FSR, Off; what your graphics card cannot run is skipped. Like F6 and F7, it changes the setting of the mode you play in, VR or the desktop. |
| **F5** | Recenter the view; in VR it also brings the panel of menus back in front of you. Hold for a second: reset the camera offset. |
| **F6** | Horizon Lock: the view leans with the cab, or keeps the horizon level. |
| **F7** | First or third person, on foot. |
| **Home**, **End** | Camera offset: forward, back. |
| **Delete**, **Page Down** | Camera offset: left, right. |
| **Page Up**, **Insert** | Camera offset: up, down. |
| **Ctrl** + arrows | Turn the left mirror. |
| **Shift** + arrows | Turn the rearview mirror. |
| **Alt** + arrows | Turn the right mirror. |

- **Camera offset** keys work in the cab and on foot in first person, in VR and on the desktop. Each kind of machine
  keeps its own offset, and on foot one of its own, the same in VR and on the desktop.
- **Mirror** keys work with **Enhanced Mirrors** on. The view does not turn while they are held, and each kind of
  machine keeps its own mirrors, one set in VR and another on the desktop: taking the headset off switches to the
  desktop's at once, putting it back on to VR's. The arrows alone still look around, as in the game. Gamepad buttons
  for the mirror keys are set in `DirtTownAugmented.ini`, beside the mod (`pad_left_mirror_left` and the others).
- **On a gamepad, pushing in the left stick** is Recenter View's button to begin with. It is the game's own button to
  look ahead again in a cab, so with it one press does both, in the cab with the Fixed Seat camera only: on foot and
  outside a machine the game uses it for something else. Held, it does not reset the camera offset, as a stick is easily
  held in by accident. Give Recenter View another button in the Controls tab and that one works everywhere, held too,
  as F5 does; the left stick then only does what the game does with it.
- **A short message** says for two seconds what each of these keys did, such as "First Person: On": in VR below the
  middle of your view, on the desktop in the lower middle of the window.

## Settings

The launcher has its settings in three tabs, and the game's settings menu (F3) has the same ones. In the Comfort and
Graphics tabs each setting has two columns, **VR** and **Desktop**, so that VR and the desktop can differ: DLSS in the
headset and TAA on the monitor, say, or the horizon locked in VR only. Taking the headset off switches to the Desktop
column's settings at once, putting it back on to VR's. A setting that is only for one of the two shows in the other
column greyed, as it is there, and its tooltip says why; one setting for both shows one box, **Both**. A settings file
from before the two columns gives each of its choices to both.

- **Comfort:** for each mode, First Person View, also on foot (on by default), Horizon Lock, the Cab Camera, Free Look
  in Cab, with the mouse and the gamepad, and Hide Driver Body. The **Cab Camera** is **Fixed Seat** by default, the
  mod's view fixed above the driver's seat, which VR needs; **Game's Own** is the game's camera on the driver's head,
  which sways and looks over the shoulder when you look back, fine on a monitor (and in VR if you want to feel it).
  With it, Free Look in Cab, Hide Driver Body, the camera offset and the mirror keys do nothing in that mode. In VR
  only: Vertical Look on Foot, with the mouse and the stick (on the desktop they always look up and down), and your
  Dominant Eye, which the monitor shows and the tools aim from (the right one by default). **Seat Motion**, the
  driver's seat bouncing on its spring and your view with it, is off in VR and on for the desktop, as in the game. The
  game takes it only as it starts, so the column of the mode you start in counts until you close the game, also when
  you take the headset off or put it on.
- **Graphics:** for each mode, Anti-Aliasing & Upscaling, the Mirror Field of View, and the Outline Width for Vehicles,
  Terrain & Foliage, Grade Sticks and Everything Else, the Interaction Highlight and the Colored Highlights. In VR
  only: Render Scale, from 40 to 150 %; Lens Mask; Spectator View, what the monitor shows. On the desktop only (and in
  VR while the headset is off): Frame Rate Limit (Off by default) and V-Sync (As the Game Asks by default). For both:
  Performance View (off by default), Anisotropic Filtering and Enhanced Mirrors. Under **Frame Timing
  (Experimental)**, VR only: Steady Game Clock and Wait for the Headset at Frame End (both off by default) and Eye
  Drawing (Two Runs by default).
- **Controls:** every action of the mod, with a key and gamepad buttons. Press the key's box, then the key you want,
  with Ctrl, Shift or Alt if you like; Escape keeps the old one. Every key of your keyboard can be chosen, on any layout
  (AZERTY, QWERTZ, Nordic, Japanese), and the launcher shows letters and signs as printed on yours. Press the gamepad's
  box, then a button, or hold one and press another (the game does not see the second while the first is held);
  Backspace takes them away. Only Recenter View has a button until you give the others some. A key the game or Steam
  uses, or one used twice, shows in red. **Reset to Defaults** puts them all back.

Under the tabs: the **Language**, Windows' own by default (**System Default**); **Keep Launcher Open**, whether the
launcher stays open while you play and comes back when the game closes; **Verbose Logging**, for bug reports.

<details>
<summary>The settings menu in the game (F3)</summary>

F3 opens the launcher's three tabs while you play: over the middle of the window on the desktop, and in VR on a panel
1 m ahead of where you looked as it opened, a little below your eyes, and on the monitor too, for whoever watches. F3
again or Escape closes it. The column of the mode you play in is marked, such as **VR (now)**.

- **Mouse:** point and click; the menu draws its own pointer while the game holds the mouse.
- **Keyboard:** the arrows, Space and Enter; or the keypad: 8, 2, 4, 6 to move, 5 to act, 7 and 9 for the tabs.
- **Gamepad:** the D-pad, A to act, LB and RB for the tabs, B to close. To open the menu from the gamepad, give
  **Toggle Settings Menu** buttons in the Controls tab, such as View+Menu. In the menu, an action's gamepad buttons are
  chosen with the gamepad itself.

In a cab, or on foot in first person, the Comfort tab also shows where you are, the camera offset there and the
mirrors' turns in VR or on the desktop, whichever you play in, with **Reset Camera Offset** and **Reset Mirrors**,
which puts back that mode's mirrors only.

What you change applies at once, except what the game can only take as it starts, marked "(after restart)": Seat
Motion, Anisotropic Filtering and Enhanced Mirrors. Mirror Field of View changes the mirrors as you drag it. The
settings are saved when the menu closes. While it is open the game does not see your keys, mouse or gamepad, and in VR
the game's cursor is hidden. While the game runs, the launcher's tabs are read-only and say to change them in the game.

</details>

<details>
<summary>The performance view (F2)</summary>

F2, or **Performance View** in the Graphics tab, shows how smoothly the game runs: in VR on a small panel low in the
left of your view, which moves with your head, and on the monitor too; on the desktop in the top left corner of the
window. It is off by default, and costs nothing while hidden.

- **The top line:** the headset's refresh rate (on the desktop, the monitor's, or the Frame Rate Limit when it is
  lower), the frames a second, the share of late
  frames in the last second, and the frames dropped since it was shown. Each is green when all is well, yellow when it
  is close, red when not.
- **CPU:** the processor's time of a frame: the game's own, the mod's, and the total. **GPU:** the graphics card's
  time of a frame, and the mod's share of it.
- **Turn Steps,** while you drive a machine round a turn: how much its turn from one frame to the next varies. An even
  turn is under 4 % (green); a judder you feel is some 7 % or more.
- **Two graphs** of the last four seconds, the processor's and the graphics card's, a bar for each frame, with a
  yellow line at the time one refresh allows. A bar over the line is red, and a red mark at the top is a frame after
  dropped ones: every stutter shows as a spike.

A frame is **late** when the processor or the graphics card took longer than one refresh for it; a frame is
**dropped** when the headset showed a refresh without a new frame (in VR counted exactly from the times the headset
gave each frame; on the desktop, from frames that took one and a half refreshes or more).

</details>

<details>
<summary>Frame Rate Limit and V-Sync (on the desktop, and in VR while the headset is off)</summary>

On the desktop the game can run at hundreds of frames a second in its menus, and its picture then glitches. In the
Graphics tab's Desktop column, or in the game's menu (F3), where they apply at once:

- **Frame Rate Limit:** the most frames a second the game draws: Off (the default), or 30 to 240. The game waits for
  each frame's turn just before it reads your input, so the limit adds as little delay as it can.
- **V-Sync:** whether the window waits for the monitor's refresh. **As the Game Asks** (the default) is On, as the game
  asks for it; **Off** shows each picture at once, which may tear on some monitors. With a limit, V-Sync Off and a
  limit just under your monitor's refresh rate is a common choice.

In VR both apply only while the headset is off, as when you take it off with the game running. With the headset on,
its refresh rate sets the pace and the window never waits for the monitor, which would hold up the headset; to play at
a lower rate in VR, choose a lower refresh rate in SteamVR (or your headset's app).

</details>

<details>
<summary>Frame Timing (experimental, VR only)</summary>

Some players feel vehicles stutter when turning in a cab, while turning the head stays smooth. The game moves its
vehicles by how long its last frame took, and in VR that time varies a little from frame to frame even when no frame is
late, so a vehicle turns in uneven steps. These switches, in the Graphics tab under **Frame Timing (Experimental)**, are
experiments to find what helps; they are off by default, apply at once, and do nothing on the desktop. Show the
performance view (F2), drive a vehicle round a turn, and compare its **Turn Steps** and late and dropped frames with a
switch on and off.

- **Steady Game Clock:** the game's clock moves on by exactly one refresh of the headset each frame (two after a
  dropped frame), instead of by the real time the frame took. It never runs backwards and never strays more than 30 ms
  from the real time.
- **Wait for the Headset at Frame End:** the game waits for the headset's next frame right after handing it this one,
  instead of when it starts drawing the next. The game then moves the vehicles closer to when the frame is shown, but
  has less time to draw it: on a PC that is short of time, watch the late frames. Laffer's DirtTownVR does both.
- **Eye Drawing:** how the game draws both eyes. **Two Runs**, the default: the game draws the world once for each eye,
  from that eye. **Same Camera:** still once for each eye, but both from one camera just behind the middle of your eyes,
  so the game works out its shadows and what it draws once for both: the shadows and what is far away are the same in
  both eyes. The mirrors then show no depth. **One Run:** the game draws the world once, from that camera, and the mod
  draws each part of the picture again for the other eye right after it: less work for the processor, the same shadows
  and no depth in the mirrors, as Same Camera. If the game does something in a frame that cannot be drawn again this
  way, that frame is drawn as Same Camera and the log says why (send it to us).

</details>

## How it plays

<details>
<summary>In VR</summary>

- **Head tracking**, at the resolution your VR software asks for. If the game does not run smoothly, lower the
  **Render Scale**: at 70 % the graphics card draws 70 % of the pixels. It works with every headset.
- **In a cab**, the view stays with the driver's seat. Look around with your head, and turn the view with the mouse or
  the right stick if you like, as fast as the game's own settings say (**Free Look in Cab** switches that off). The
  driver is hidden, and in VR the seat does not bounce, unless you choose so. **Cab Camera: Game's Own** gives the
  game's own cab camera instead, which moves with the driver's head.
- **The game's menus and HUD** hang in front of you as a large panel, with a large mouse cursor.
- **Lens Mask:** the corners of the picture that your headset's lenses never show are not drawn, where your VR
  software tells them: less work for the graphics card. On the monitor those corners are black; if you show your
  monitor to others, you can switch it off.
- **The monitor** shows your dominant eye in the window's shape, not stretched. For streaming, **Spectator View** can
  show both eyes side by side instead, each in half the window, or nothing (**Off**, black, the game's menus and HUD
  too), which spares the graphics card the copy. The game's menus and HUD stay on the monitor with the other two.
- **Taking the headset off** while you play in VR switches to the desktop, with the Desktop column's settings; putting
  it back on returns to VR and its own.
- **Your headset's refresh rate:** pick the highest rate your PC holds without dropping frames. The game moves its
  world 60 times a second; while you dig, one of those steps can take longer than a frame lasts at 120 Hz or more, so
  frames come late there. At rates that are not a multiple of 60 (80, 90 Hz) the world moves on most frames but not
  all, which some players notice.

</details>

<details>
<summary>First person, aiming and movement (in VR and on the desktop)</summary>

- **First person on foot** (F7) **and in the cab.** In first person, getting into a machine takes you to its cab view:
  the mod sets the game's view for you, whatever key changes it. Only if a game update stops that, the log says so and
  the mod presses the game's key instead: if you gave that key another letter, set it as `view_key` in
  `DirtTownAugmented.ini`, beside the mod. On the desktop, the mouse and the stick look around, up and down too.
- **Aiming with your head**, on foot in first person: the spray can, the grade sticks, the drill and the others aim
  along a line from your dominant eye, straight ahead of your head, instead of from the game's own camera behind your
  character; on the desktop, where the middle of the screen looks. A small round spot in the world shows where the tool
  in your hand would hit the ground or an object within your reach, as the game shows for its drill, a little smaller.
  In VR the game's own crosshair, on the panel of the HUD, does not show that spot.
- **Walking where you look**, on foot in first person: forward is where your head points, as in most VR games, or on
  the desktop where the camera looks. The mouse and the stick still turn you.
- **The action wheel:** while the game's action wheel is open, the view stands still: the mouse and the stick pick on
  the wheel, as in the game.
- **The bucket:** the view does not follow it. The launcher switches off the game's options "Cab follows the bucket"
  and "Chase follows the bucket" each time it starts the game.

</details>

<details>
<summary>Anti-Aliasing & Upscaling (off by default)</summary>

Each choice takes the place of the game's own FXAA, which blurs more. What your PC cannot run is greyed in the list,
with why when you point at it: DLAA and DLSS without an NVIDIA RTX graphics card. Each choice costs some of the graphics
card's time; if the game no longer runs smoothly with one of them, switch it off again or lower the render scale. The
times below are for both eyes of a Valve Index at 100 % on an RTX 4090.

- **SMAA** smooths the jagged edges of each picture on its own: three more passes over every picture, which a fast
  card hardly notices and a slower one does. Edges still crawl and thin lines still flicker while your head moves.
- **TAA** is the mod's own smoothing over several frames, on **every graphics card**: it steadies the edges that
  shimmer in the distance and the thin lines that flicker while your head moves, which SMAA cannot. Try it first. It
  costs little: about 0.35 ms in every frame, a seventh of DLAA, and some 280 MB of the card's memory. The picture is a
  little softer than DLAA's while you move.
- **NVIDIA DLAA** is NVIDIA DLSS at the picture's full size: it smooths each eye over several frames, which is what
  steadies crawling edges and flickering lines. It needs an **NVIDIA RTX** graphics card with a recent driver; on any
  other card the choice does nothing, and the mod's log says why. It is heavy: about 2.5 ms in every frame, several
  times that on older RTX cards, and some 850 MB of the card's memory. The first time it starts, the picture stands
  still for two or three seconds, while NVIDIA's software starts.
- **NVIDIA DLSS Ultra Quality, Quality, Balanced** and **Performance** (NVIDIA RTX too) have the game draw fewer pixels,
  0.77, two thirds, 58 % or half of each side, and NVIDIA DLSS makes the full picture of them, smoothed over frames like
  DLAA: less work for the graphics card than DLAA, with a picture that is a little softer. The render scale still says
  how large the picture in the headset is. DLSS's own work costs about as much as DLAA's, whatever the choice; what you
  save is the game's own drawing. Ultra Quality is the sharpest of them and keeps thin things best; so try Ultra Quality
  or Quality first, and compare it with DLAA and with Off by the frame timing of your VR software.
- **AMD FSR Native AA, Quality, Balanced** and **Performance** work like DLAA and DLSS, on **every graphics card**: AMD
  FSR 4 on an AMD Radeon RX 6000, 7000 or 9000 card, AMD FSR 3.1 on any other, NVIDIA's and Intel's too; the mod's log
  says which runs. Native AA smooths at the picture's full size; Quality, Balanced and Performance have the game draw
  two thirds, 59 % or half of each side, which FSR enlarges. FSR 3.1 costs a little less than DLAA: about 2 ms in every
  frame with Native AA, 1.3 ms with Quality, 1.1 ms with Performance. FSR 4 is **not yet tested by us** on an AMD card:
  AMD's own figures put it near 3 ms on an RX 9070 XT and near 7 ms on the RX 6000 and 7000 cards, which is a lot in
  VR.

Choose a DLSS or an AMD FSR that enlarges in the launcher's VR column, rather than with F4: the game's textures are then
set up for it as the game starts. With another choice, F4 still gets to every DLSS after DLAA and every FSR after the
last DLSS, with the textures a little softer; on the desktop, the textures are always as the game has them.

On the desktop, anti-aliasing works at your window's size; with DLSS or an AMD FSR that enlarges, the game draws fewer
pixels and they fill the window. TAA, DLAA, DLSS and FSR show each picture a frame later than the game would.

</details>

<details>
<summary>Outline Width</summary>

The game's outlines, by type, each slider for its own lines alone (hover a row for what it covers): the **Outline
Width** of the dark lines along the edges of things, for **Vehicles** (their parts, paint and glass), **Terrain &
Foliage** (the ground, soil, rocks, trees, grass, water), **Grade Sticks** (the dark ring around them, pickets and the
round spot your tool aims at) and **Everything Else** (buildings, objects, pipes, people, tools); the **Interaction
Highlight**, the white edge of what you are about to use (a truck, a button); and the **Colored Highlights**. All of
them change at once in the in-game menu.

Each width is a share of the game's width on a monitor, drawn on whole pixels, which keeps grade sticks and pickets
outlined whole far away, where the game alone draws two lines beside them: a line thinner than a pixel is drawn a pixel
wide and as much fainter, so in a headset, where the whole width is about one pixel, 25 % is a faint line, 50 % a
half-strong one and 100 % the full line. On a monitor the widest lines are two or three pixels, also a little fainter
where the width is rounded up. **0 % draws none of that type**: with all four Outline Width sliders at 0 the game has no
dark lines at all, and the highlights stay. An Outline Width at 0 also leaves the edges against its type without a line;
the dark ring the game draws on the ground around the spot your tool aims at stays.

All start at 80 %. The widths of Vehicles, Terrain & Foliage and Everything Else cost nothing more; a width of Grade
Sticks, the Interaction Highlight or the Colored Highlights that differs from the others costs the graphics card a
little more; everything else costs what the game's own outlines do, or less.

</details>

<details>
<summary>Enhanced Mirrors (on by default, heavy on the graphics card)</summary>

The game draws each mirror five times as wide for them. Untick **Enhanced Mirrors** on a weaker PC: the mirrors are
then as the game makes them, and the mod costs nothing for them; the game's own graphics settings can also turn its
mirrors off altogether. With it on:

- **The machines' mirrors** are convex mirrors, as real truck mirrors are: the world in them smaller, and further away
  than it is, and they move as a real mirror does when you move your head.
- **Mirror Field of View** sets how wide: 100 % is as wide as the game's own, 200 % (the default) twice as much wider,
  up to 400 %; 0 % is a flat mirror, which shows little, as if through binoculars. It changes at once in the game's
  menu. Wider than when the game started, a mirror turned far out may miss some ground at its edge until the next
  start.
- **Turn each mirror** in a cab with the arrow keys and **Ctrl** for the left mirror, **Shift** for the rearview mirror
  and **Alt** for the right one, kept for each kind of machine, in VR and on the desktop apart. The side mirrors start
  turned 10 degrees further out than the game has them. The game
  draws each mirror wider than it is shown, so a turned mirror shows everything it should.

</details>

## Known issues

- Shadows flicker at some camera angles. The game does it without the mod too, so the mod cannot fix it.
- Distant shadows switch between sharp and coarse as you turn: the game does it without the mod too, where its sharp
  shadows end and its coarse far ones begin.
- In VR, with the sun to your left or right, shadows right around you can turn lighter or disappear: the game places
  its detailed shadows ahead of where you look, and the headset's wide view pushes them too far ahead. It will stay so.
- Trees far away shimmer: their leaves are thinner than a pixel there, which shows more in a headset. SMAA helps the
  edges of larger things, not that; the smoothings over frames (TAA, DLAA, DLSS, AMD FSR) are made for it.
- With TAA, DLAA, DLSS or AMD FSR, things that move on their own (other machines, your own machine seen from behind,
  the boom and the bucket) get softer while they move, or may leave short trails, as the game does not tell the mod how
  they move.
- AMD FSR 4 has not been tested by us on an AMD card. FSR 3.1 has no masks for transparent things here, and may smear
  them a little.

## Translations

The launcher and the settings menu are in English, French and German (in French and German, a few of the newest texts
are still in English): they follow Windows' language, or the one chosen under **Language**.

To translate them, copy `mod/lang/en.txt` to a file named after your language, such as `mod/lang/it.txt`, and change
the words after each `=`; keep words in braces, such as `{key}`, which the launcher fills in. It shows up in the
launcher's list of languages at once. Send it to us to have it in the next version (see
[CONTRIBUTING.md](CONTRIBUTING.md)).

## Contributing

Bug reports, translations and pull requests are welcome. [CONTRIBUTING.md](CONTRIBUTING.md) says how to build, test
and send a change, and the rules a change follows.

## Licence and third-party software

The mod's own code is under the MIT licence: see [LICENSE](LICENSE). The release's `licenses` folder holds the licence
of everything it ships:

- [SDL 3](https://github.com/libsdl-org/SDL) (zlib licence), [Dear ImGui](https://github.com/ocornut/imgui) (MIT),
  the [OpenXR loader](https://github.com/KhronosGroup/OpenXR-SDK) (Apache 2.0) and
  [MinHook](https://github.com/TsudaKageyu/minhook) (BSD).
- [SMAA](https://github.com/iryoku/smaa) (MIT), by Jorge Jimenez, Jose I. Echevarria, Belen Masia, Fernando Navarro and
  Diego Gutierrez, whose reference implementation and tables smooth the edges.
- **NVIDIA DLSS** (`mod/nvngx_dlss.dll`, and NVIDIA's NGX library inside `DirtTownAugmented.dll`), from the
  [NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS), runs DLAA and DLSS. It is not open source: it is NVIDIA's, under
  the NVIDIA RTX SDKs licence in `licenses/NVIDIA-DLSS-LICENSE.txt`, which lets it be passed on only as a part of an
  application such as this one, and only for use with NVIDIA graphics cards; the notices of the third-party code in it
  are in `licenses/NVIDIA-DLSS-third-party-notices.txt`. Without `nvngx_dlss.dll` the mod runs without DLAA and DLSS.
  © NVIDIA Corporation. NVIDIA, NVIDIA RTX and DLSS are trademarks and/or registered trademarks of NVIDIA Corporation
  in the U.S. and other countries.
- **AMD FSR** (`mod/amd_fidelityfx_loader_dx12.dll` and `mod/amd_fidelityfx_upscaler_dx12.dll`, signed by AMD), from
  the [AMD FSR SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK) (formerly the FidelityFX SDK), v2.4.0,
  under the MIT licence in `licenses/AMD-FSR-LICENSE.txt`. Without them the mod runs without AMD FSR. © Advanced Micro
  Devices, Inc. AMD and FSR are trademarks of Advanced Micro Devices, Inc.

This mod is not sponsored or endorsed by NVIDIA or AMD.

<sub>Thanks to the two earlier VR mods for Dirt Town this one learnt from, their ideas reimplemented here, not copied:
[DirtTownVR](https://github.com/Laffer/DirtTownVR) by Laffer and
[dirttown-vr-mod](https://github.com/ecke101/dirttown-vr-mod) by Erik Abrahamsson (ecke101).</sub>
