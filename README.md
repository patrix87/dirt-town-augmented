# Dirt Town VR

A mod for **Dirt Town**, in VR and on your monitor.

- **In VR:** play the whole game in a headset, on foot, in every machine and in the menus. It is made for any PC VR
  headset with an OpenXR runtime (SteamVR, Meta Quest Link, Virtual Desktop, Pimax, WMR). We test it on a Valve Index
  with SteamVR.
- **Flat, on your monitor:** **Play flat** gives the game the mod's graphics and comfort without a headset: smoother
  edges with SMAA, TAA, NVIDIA DLAA and DLSS or AMD FSR; the game's outlines set by type; convex truck mirrors you can
  turn; first person on foot and in the cab; sharp textures.

It installs in one step, writes nothing into the game's folder, and is free and open source (MIT). Releases, with what
changed in each, are on the [releases page](https://github.com/patrix87/dirt-town-vr/releases).

## Install and play

1. Unzip the whole mod anywhere, for example in your documents. Nothing goes into the game's folder.
2. With Steam running, open `Dirt Town VR.exe`. It finds Dirt Town by itself and says if anything is missing.
3. Press **Play in VR**, or **Play flat** to play on your monitor with the mod's choices. Play flat needs no VR
   software.

Taking the headset off while you play in VR goes on flat, with the same choices; putting it back on returns to VR.

When a newer version is out, the launcher says **Update available** beside its version; it opens the download page. To
update, unzip the new version over the old one: the mod's settings and log, in the `mod` folder beside the launcher,
are kept. To remove the mod, delete its folder. Started from Steam, the game runs without the mod.

If something does not work, tick **Detailed log for problem reports** in the launcher, play until it happens, then
press **Save a report**. It writes `DirtTownVR-report.txt` beside the launcher, with the mod's log, your versions of
Windows and the game, your graphics card and your VR software. Your user folder's name is left out. Read it, then add
it to your bug report. With the detailed log, `DirtTownVR.log` beside the mod also tells where each frame's time goes
and what the mod's searches saw, and `DirtTownVR-frames.csv` beside it has the times of every frame.

## Keys

The keys the mod starts with. The launcher's Keybinds tab changes each of them, and gives them gamepad buttons.

| Key | What it does |
| --- | --- |
| **F5** | Recenter the view; in VR it also brings the panel of menus back in front of you. Held for a second: undoes what the eyes' keys moved. |
| **F6** | Horizon lock: the view leans with the cab, or keeps the horizon level. |
| **F7** | First or third person, on foot. |
| **F4** | The next way of smoothing edges, to compare: off, SMAA, TAA, DLAA, each DLSS, each AMD FSR, off; what your graphics card cannot run is skipped. |
| **Home**, **End** | Move your eyes ahead, back. |
| **Delete**, **Page Down** | Move your eyes to the left, to the right. |
| **Page Up**, **Insert** | Move your eyes up, down. |
| **Ctrl+Left**, **Ctrl+Right**, **Ctrl+Up**, **Ctrl+Down** | Turn the left mirror left, right, up, down. |
| **Shift+Left**, **Shift+Right**, **Shift+Up**, **Shift+Down** | Turn the middle mirror left, right, up, down. |
| **Alt+Left**, **Alt+Right**, **Alt+Up**, **Alt+Down** | Turn the right mirror left, right, up, down. |

The eyes' keys work in the cab and on foot in first person, in VR and flat: each kind of machine keeps its own place,
and on foot one of its own, the same in VR and flat. The mirror keys work with
**Improved mirrors** on; the view does not turn while they are held, and each kind of machine keeps its own mirrors. The
arrows alone still look around, as in the game. In the cab, the left stick's button looks ahead again, as in the game.
Gamepad buttons for the mirror keys are set in `DirtTownVR.ini`, beside the mod (`pad_left_mirror_left` and the
others).

## In VR

- **Head tracking**, at the resolution your VR software asks for. If the game does not run smoothly, lower the
  **Resolution** in the launcher: at 70 % the graphics card draws 70 % of the pixels. It works with every headset.
- **In a cab**, the view stays with the driver's seat. Look around with your head, and turn the view with the mouse or
  the right stick if you like, as fast as the game's own settings say. The launcher has a setting to switch that off.
  The driver is hidden, and the seat does not bounce, unless you choose so.
- **The game's menus and HUD** hang in front of you as a large panel, with a large mouse cursor.
- **The lens mask:** the corners of the picture that your headset's lenses never show are not drawn, where your VR
  software tells them: less work for the graphics card. On the monitor those corners are black; if you show your
  monitor to others, you can switch it off in the launcher's Graphics tab.
- **The monitor** shows your dominant eye in the window's shape, not stretched. For streaming, **Monitor shows**
  (launcher, Graphics) can show both eyes side by side instead, each in half the window, or nothing (black), which
  spares the graphics card the copy. The game's menus and HUD stay on the monitor in each.
- **Your headset's refresh rate:** pick the highest rate your PC holds without dropping frames. The game moves its
  world 60 times a second; while you dig, one of those steps can take longer than a frame lasts at 120 Hz or more, so
  frames come late there. At rates that are not a multiple of 60 (80, 90 Hz) the world moves on most frames but not
  all, which some players notice.

## In VR and flat

- **A short message** for two seconds says what each of the mod's keys did, such as "First person: on", in the
  launcher's language: in VR below the middle of your view, flat in the lower middle of the window, over the game's
  menus and HUD.
- **First person on foot** (F7) and **in the cab**. In first person, getting into a machine takes you to its cab view:
  the mod sets the game's view for you, whatever key changes it. Only if a game update stops that, the log says so and
  the mod presses the game's key instead: if you gave that key another letter, set it as `view_key` in
  `DirtTownVR.ini`, beside the mod. Flat, the mouse and the stick look around, up and down too.
- **Tools aim where you look**, on foot in first person: the spray can, the grade sticks, the drill and the others aim
  along a line from your dominant eye, straight ahead of your head, instead of from the game's own camera behind your
  character; flat, where the middle of the screen looks. A small round spot in the world shows where the tool in your
  hand would hit the ground or an object within your reach, as the game shows for its drill, a little smaller. In VR
  the game's own crosshair, on the panel of the HUD, does not show that spot. On by default ("On foot, tools aim where
  you look" in the launcher); untick it to aim as the game does.
- **Walk where you look**, on foot in first person: forward is where your head points, as in most VR games, or flat
  where the camera looks. The mouse and the stick still turn you. On by default too ("On foot, walk where you look").
  Both can be chosen with first person off at the start, as F7 turns it on in play.
- **The action wheel:** while the game's action wheel is open, the view stands still: the mouse and the stick pick on
  the wheel, as in the game.
- **Smoother edges** (launcher, Graphics, **Smooth edges**; off by default): SMAA, TAA, DLAA, DLSS or AMD FSR, each in
  the place of the game's own FXAA, which blurs more. F4 switches between them in play, to compare (below). What your
  PC cannot run is greyed in the list, with why when you point at it: DLAA and DLSS without an NVIDIA RTX graphics
  card.
- **The game's outlines by type** (launcher, Graphics).
- **Improved mirrors**: convex truck mirrors that you can turn (below).
- **Sharp textures at a slant** (anisotropic filtering, on by default) keeps the ground ahead sharp.
- **The fixes:** the view does not follow the bucket: the launcher switches off the game's options for it ("Cab follows
  the bucket" and "Chase follows the bucket") each time it starts the game.

### Smoother edges

Each choice costs some of the graphics card's time; if the game no longer runs smoothly with one of them, switch it off
again or lower the resolution. The times below are for both eyes of a Valve Index at 100 % on an RTX 4090.

- **SMAA** smooths the jagged edges of each picture on its own: three more passes over every picture, which a fast
  card hardly notices and a slower one does. Edges still crawl and thin lines still flicker while your head moves.
- **TAA** is the mod's own smoothing over several frames, on **every graphics card**: it steadies the edges that
  shimmer in the distance and the thin lines that flicker while your head moves, which SMAA cannot. Try it first. It
  costs little: about 0.35 ms in every frame, a seventh of DLAA, and some 280 MB of the card's memory. The picture is a
  little softer than DLAA's while you move.
- **DLAA** is NVIDIA DLSS at the picture's full size: it smooths each eye over several frames, which is what steadies
  crawling edges and flickering lines. It needs an **NVIDIA RTX** graphics card with a recent driver; on any other card
  the choice does nothing, and the mod's log says why. It is heavy: about 2.5 ms in every frame, several times that on
  older RTX cards, and some 850 MB of the card's memory. The first time it starts, the picture stands still for two or
  three seconds, while NVIDIA's software starts.
- **DLSS Ultra Quality, Quality, Balanced** and **Performance** (NVIDIA RTX too) have the game draw fewer pixels, 0.77,
  two thirds, 58 % or half of each side, and NVIDIA DLSS makes the full picture of them, smoothed over frames like
  DLAA: less work for the graphics card than DLAA, with a picture that is a little softer. The resolution setting still
  says how large the picture in the headset is. DLSS's own work costs about as much as DLAA's, whatever the choice;
  what you save is the game's own drawing. Ultra Quality is the sharpest of them and keeps thin things best; so try
  Ultra Quality or Quality first, and compare it with DLAA and with Off by the frame timing of your VR software.
- **AMD FSR Native AA, Quality, Balanced** and **Performance** work like DLAA and DLSS, on **every graphics card**: AMD
  FSR 4 on an AMD Radeon RX 6000, 7000 or 9000 card, AMD FSR 3.1 on any other, NVIDIA's and Intel's too; the mod's log
  says which runs. Native AA smooths at the picture's full size; Quality, Balanced and Performance have the game draw
  two thirds, 59 % or half of each side, which FSR enlarges. FSR 3.1 costs a little less than DLAA: about 2 ms in every
  frame with Native AA, 1.3 ms with Quality, 1.1 ms with Performance. FSR 4 is **not yet tested by us** on an AMD card:
  AMD's own figures put it near 3 ms on an RX 9070 XT and near 7 ms on the RX 6000 and 7000 cards, which is a lot in
  VR.

Choose a DLSS or an AMD FSR that enlarges in the launcher, rather than with F4: the game's textures are then set up for
it as the game starts. With another choice, F4 still gets to every DLSS after DLAA and every FSR after the last DLSS,
with the textures a little softer; flat, the textures are always as the game has them.

Flat, the smoothing works at your window's size; with DLSS or an AMD FSR that enlarges, the game draws fewer pixels and
they fill the window. TAA, DLAA, DLSS and FSR show each picture a frame later than the game would.

### The game's outlines

**Outlines** around grade sticks and pickets stay whole far away, where the game alone draws two lines beside them.

**The game's outlines** (launcher, Graphics) sets the game's types of outline apart: the **black ink**, the dark lines
along the edges of things, with a width for **everything else**, **machines**, **the ground and nature** (trees, rocks,
grass, water) and **grade sticks** (and pickets, and the round spot your tool aims at); the **white edge** of what you
are about to use (a truck, a button); the **coloured highlights**.

Each has a **width**, as a share of the game's width on a monitor, in whole pixels: from 1 to 100 % it is one pixel at
most headsets' resolutions, the width that keeps thin sticks outlined, and two or more only at very high resolutions,
where distant sticks then get lines beside them again. **0 % draws none of that type**: with all four black ink sliders
at 0 the game has no dark lines at all, and the white edge and the highlights stay. A type of the black ink at 0 also
leaves the edges against it without a line; the dark ring the game draws on the ground around the spot your tool aims
at stays.

All start at 80 %. The black ink's widths cost nothing more; a width of the grade sticks, the white edge or the
highlights that differs from the others costs the graphics card a little more; everything else costs what the game's
own outlines do, or less.

### Improved mirrors

**Improved mirrors** (launcher, Graphics, on by default) is heavy on the graphics card: the game draws each mirror five
times as wide for it. Untick it on a weaker PC: the mirrors are then as the game makes them, and the mod costs nothing
for them; the game's own graphics settings can also turn its mirrors off altogether. With it on:

- **The machines' mirrors** are convex mirrors, as real truck mirrors are: the world in them smaller, and further away
  than it is, and they move as a real mirror does when you move your head.
- **Wide mirrors** (launcher, Graphics) sets how wide: 100 % is as wide as the game's own, 200 % (the default) twice
  as much wider, up to 400 %; 0 % is a flat mirror, which shows little, as if through binoculars.
- **Turn each mirror** in a cab with the arrow keys and **Ctrl** for the left mirror, **Shift** for the one in the
  middle and **Alt** for the right one (Keys, above). The side mirrors start turned 10 degrees further out than the
  game has them. The game draws each mirror wider than it is shown, so a turned mirror shows everything it should.

## Settings

The launcher has its settings in three tabs:

- **Comfort:** first person view, also on foot (on by default); vertical camera movement on foot with the mouse and the
  stick; tools on foot that aim where you look, and walking where you look (both on by default); horizon lock; the
  mouse and the gamepad looking around in the cab; the driver hidden in the cab; the driver's seat bouncing; your
  dominant eye, which the monitor shows and the tools aim from (the right one by default).
- **Graphics:** the resolution, from 40 to 150 %; smoother edges, with SMAA, TAA, DLAA, DLSS or AMD FSR; whether what
  the lenses hide is drawn; what the monitor shows; sharp textures at a slant; improved mirrors, and how wide they
  show; the game's outlines by type: the black ink on everything else, on machines, on the ground and nature and around
  grade sticks, the white edge, the coloured highlights.
- **Keybinds:** every action of the mod, with a key and gamepad buttons. Press the key's box, then the key you want,
  with Ctrl, Shift or Alt if you like; Escape keeps the old one. Every key of your keyboard can be chosen, on any layout
  (AZERTY, QWERTZ, Nordic, Japanese), and the launcher shows letters and signs as printed on yours. Press the gamepad's
  box, then a button, or hold one and press another (the game does not see the second while the first is held);
  Backspace takes them away. Actions have no buttons until you give them some. A key the game or Steam uses, or one
  used twice, shows in red. **Reset keybinds** puts them all back.

Under the tabs, always there: the language, Windows' own by default; whether the launcher stays open while you play,
and comes back when the game closes; a detailed log for problem reports.

The launcher is in English, French and German: it follows Windows' language, or the one chosen under **Language**.
To translate it, copy `mod/lang/en.txt` to a file named after your language, such as `mod/lang/it.txt`, and change the
words after each `=`; keep words in braces, such as `{key}`, which the launcher fills in. It shows up in the launcher's
list of languages at once. Send it to us to have it in the next version.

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

## Acknowledgements

This mod builds on two earlier Dirt Town VR mods. They showed what works and how; their ideas are reimplemented here,
not copied. Thank you to their authors:

- [DirtTownVR](https://github.com/Laffer/DirtTownVR) by **Laffer**: the SDL3 dynamic-API approach that needs no
  injection, the launcher, the cockpit lock, and much of what makes the mod comfortable to use.
- [dirttown-vr-mod](https://github.com/ecke101/dirttown-vr-mod) by **Erik Abrahamsson (ecke101)**: rendering through
  the game's own renderer with hooks found at runtime, resolution that follows the headset, horizon lock, held seat,
  VR controllers and Linux support.

The edges are smoothed with [SMAA](https://github.com/iryoku/smaa) by Jorge Jimenez, Jose I. Echevarria, Belen Masia,
Fernando Navarro and Diego Gutierrez, whose reference implementation and tables the mod uses.

DLAA and DLSS are both NVIDIA DLSS, which the mod runs through NVIDIA's NGX software, from the
[NVIDIA DLSS SDK](https://github.com/NVIDIA/DLSS). © NVIDIA Corporation. NVIDIA, NVIDIA RTX and DLSS are trademarks
and/or registered trademarks of NVIDIA Corporation in the U.S. and other countries. This mod is not sponsored or
endorsed by NVIDIA.

AMD FSR comes from the [AMD FSR SDK](https://github.com/GPUOpen-LibrariesAndSDKs/FidelityFX-SDK) (formerly the
FidelityFX SDK), v2.4.0. © Advanced Micro Devices, Inc. AMD and FSR are trademarks of Advanced Micro Devices, Inc. This
mod is not sponsored or endorsed by AMD.

## Building

Developers: see `AGENTS.md` for the build, the tests and the lint.

## Licence

MIT, see `LICENSE`, for the mod's own code. The mod ships SDL 3 (zlib licence), Dear ImGui (MIT), the OpenXR loader
(Apache 2.0), MinHook (BSD) and SMAA (MIT); their licences are in the release's `licenses` folder. It also ships
NVIDIA DLSS (`mod/nvngx_dlss.dll`, and NVIDIA's NGX library inside `DirtTownVR.dll`), which is not open source: it is
NVIDIA's, under the NVIDIA RTX SDKs licence in `licenses/NVIDIA-DLSS-LICENSE.txt`, which lets it be passed on only as
a part of an application such as this one, and only for use with NVIDIA graphics cards; the notices of the third-party
code in it are in `licenses/NVIDIA-DLSS-third-party-notices.txt`. Without `nvngx_dlss.dll` the mod runs as before,
without DLAA and DLSS. It ships AMD FSR (`mod/amd_fidelityfx_loader_dx12.dll` and
`mod/amd_fidelityfx_upscaler_dx12.dll`, signed by AMD), under the MIT licence in `licenses/AMD-FSR-LICENSE.txt`;
without them the mod runs as before, without AMD FSR.
