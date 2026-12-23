# Dirt Town VR

A VR mod for **Dirt Town**: install it in one step and play the whole game in VR, on foot, in every machine and in the
menus, with any PC VR headset that has an OpenXR runtime (SteamVR, Meta Quest Link, Virtual Desktop, Pimax, WMR).

**Status: beta, playable; in development.** The plan and the order of the work are in `docs/product.md`. Releases,
with what changed in each, are on the [releases page](https://github.com/patrix87/dirt-town-vr/releases).

## Using it

1. Unzip the whole mod anywhere, for example in your documents. Nothing goes into the game's folder.
2. With Steam running, open `Dirt Town VR.exe`. It finds Dirt Town by itself and says if anything is missing.
3. Press **Play in VR**, or **Play flat** to play on your monitor with the mod's choices (below).

If something does not work, press **Save a report** in the launcher. It writes `DirtTownVR-report.txt` beside the
launcher, with the mod's log, your versions of Windows and the game, your graphics card and your VR software. Your user
folder's name is left out. Read it, then add it to your bug report.

**Playing flat.** **Play flat** starts the game on your monitor, without the headset, and so does taking the headset
off while you play: the game goes on flat with what the mod adds that helps there, and putting the headset back on
returns to VR.

- The smoothing of edges: SMAA, TAA, DLAA, DLSS and AMD FSR, at your window's size. With DLSS or an AMD FSR that
  enlarges, the game draws fewer pixels and it fills the window. TAA, DLAA, DLSS and FSR show each picture a frame
  later than the game would.
- The game's outlines by type, as in VR.
- First person on foot (F7) and in the cab, with the mouse and the stick looking around, up and down too; the tools
  aim where the camera looks.
- The mod's keys (F4, F6, F7, the eyes' and the mirrors' keys), the improved mirrors, sharp textures and the fixes
  (the seat, the bucket).
- VR only: head tracking, the lens mask, the panel for menus and the HUD, the messages of the keys.

In the headset (the keys are those the mod starts with; the launcher's Keybinds tab changes them):

- **F5** recenters the view.
- **F7** switches between first and third person on foot. In first person, getting into a machine takes you to its cab
  view: the mod sets the game's view for you, whatever key changes it. Only if a game update stops that, the log says
  so and the mod presses the game's key instead: if you gave that key another letter, set it as `view_key` in
  `DirtTownVR.ini`, beside the mod.
- On foot in first person, the game's tools (the spray can, the grade sticks, the drill and the others) can aim
  **where you look**: along a line from your dominant eye, straight ahead of your head, instead of from the game's own
  camera behind your character. Turn your head to aim; the mouse and the stick still turn you. It is on by default;
  untick it in the launcher ("On foot, tools aim where you look") to aim as the game does. The game's own crosshair,
  on the panel of the HUD, does not show that spot: a small round spot in the world does, where the tool in your hand
  would hit the ground or an object within your reach, as the game shows for its drill, a little smaller.
- On foot in first person, you can also **walk where you look**: forward is where your head points, not where the
  game's camera does, as in most VR games. The mouse and the stick still turn you, and looking up or down changes
  nothing. It is on by default too ("On foot, walk where you look" in the launcher). Both options can be chosen
  with first person off at the start, as F7 turns it on in play.
- While the game's action wheel is open, the view stands still: the mouse and the stick pick on the wheel, as in the
  game.
- **F6** switches between a view that leans with the cab and one that keeps the horizon level.
- **F4** switches the smoothing of edges, to compare: off, SMAA, TAA, DLAA where your graphics card has it, and off
  again (the launcher's "Smooth edges" choice is where it starts). The first time it gets to DLAA the picture stands
  still for two or three seconds, while NVIDIA's software starts. After DLAA, F4 goes through every DLSS, Ultra Quality,
  Quality, Balanced and Performance, and then every AMD FSR, Native AA to Performance; the message names each; started
  with DLSS or FSR from the launcher, the textures are set up for it.
- Each of these keys shows what it did for two seconds, below the middle of your view, such as "First person: on",
  in the launcher's language.
- In a cab, the view stays with the driver's seat. Look around with your head, and turn the view with the mouse or the
  right stick if you like, as fast as the game's own settings say; F5 or the left stick's button looks ahead again. The
  launcher has a setting to switch that off.
- The game's menus and HUD hang in front of you as a large panel, with a large mouse cursor. F5 brings the panel back in
  front of you when you have turned away from it.
- The picture has the resolution your VR software asks for. If the game does not run smoothly, lower the resolution in
  the launcher: at 70 % the graphics card draws 70 % of the pixels. It works with every headset.
- The corners of the picture that the lenses of your headset never show are left out, where your VR software tells
  them: less work for the graphics card. On the monitor those corners are black; if you show your monitor to others,
  you can switch it off in the launcher's Graphics tab.
- **Outlines** around grade sticks and pickets stay whole far away, where the game alone draws two lines beside them.
  **The game's outlines** (launcher, Graphics) sets the game's types of outline apart: the **black ink**, the dark
  lines along the edges of things, with a width for **everything else**, **machines**, **the ground and nature**
  (trees, rocks, grass, water) and **grade sticks** (and pickets, and the round spot your tool aims at); the **white
  edge** of what you are about to use (a truck, a button); the **coloured highlights**. Each has a **width**, as a share
  of the game's width on a monitor, in whole pixels: from 1 to 100 % it is one pixel at most headsets' resolutions, the
  width that keeps thin sticks outlined, and two or more only at very high resolutions, where distant sticks then get
  lines beside them again. **0 % draws none of that type**: with all four black ink sliders at 0 the game has no dark
  lines at all, and the white edge and the highlights stay. A type of the black ink at 0 also leaves the edges against
  it without a line; the dark ring the game draws on the ground around the spot your tool aims at stays.

  All are as the game draws them until you change them, at 80 %. The black ink's widths cost nothing more; a width of
  the grade sticks, the white edge or the highlights that differs from the others costs the graphics card a little
  more; everything else costs what the game's own outlines do, or less. **Sharp textures at a slant** (on) keeps the
  ground ahead sharp.
- **Improved mirrors** (launcher, Graphics, on by default) is heavy on the graphics card: the game draws each mirror
  five times as wide for it. Untick it on a weaker PC: the mirrors are then as the game makes them, and the mod costs
  nothing for them; the game's own graphics settings can also turn its mirrors off altogether. With it on:
- **The machines' mirrors** are convex mirrors, as real truck mirrors are: the world in them smaller, and further away
  than it is, and they move as a real mirror does when you move your head. **Wide mirrors** (launcher, Graphics) sets
  how wide: 100 % is as wide as the game's own, 200 % (the default) twice as much wider, up to 400 %; 0 % is a flat
  mirror, which shows little, as if through binoculars. **Turn each mirror** in a cab with the **arrow keys** and
  **Ctrl** for the left mirror, **Shift** for the one in the middle and **Alt** for the right one; the view does not
  turn meanwhile, and each kind of machine keeps its own. All twelve keys can be changed in the launcher's Keybinds
  tab, under Mirrors; gamepad buttons for them can be set in `DirtTownVR.ini` (`pad_left_mirror_left` and the
  others). The side mirrors start turned 10 degrees further out than
  the game has them. The game draws each mirror wider than it is shown, so a turned mirror shows everything it should.
- The monitor shows your dominant eye in the window's shape, not stretched: the middle of what that eye sees. For
  streaming, **Monitor shows** (launcher, Graphics) can show both eyes side by side instead, each in half the window,
  or nothing (black), which spares the graphics card the copy. The game's menus and HUD stay on the monitor in each.
- **Smoother edges**, if your graphics card has time to spare: choose **SMAA**, **TAA**, **DLAA**, **DLSS** or **AMD
FSR** beside
  **Smooth edges** in the launcher's Graphics tab. Each takes the place of the game's own FXAA, which blurs more, and
  shows on the monitor too. All are off by default.
  - **SMAA** smooths the jagged edges of each picture on its own: three more passes over every picture, which a fast
    card hardly notices and a slower one does. Edges still crawl and thin lines still flicker while your head moves.
  - **TAA** is the mod's own smoothing over several frames, on **every graphics card**: it steadies the edges that
    shimmer in the distance and the thin lines that flicker while your head moves, which SMAA cannot. Try it first. It
    costs little: about 0.35 ms of the graphics card's time in every frame for a Valve Index at 100 % on an RTX 4090, a
    seventh of DLAA, and some 280 MB of the card's memory. The picture is a little softer than DLAA's while you move,
    and things that move on their own (other machines, your own machine seen from behind, the boom and the bucket) get
    softer while they move, as the game does not tell how they move. It is new and not yet tested in a headset.
  - **DLAA** is NVIDIA DLSS at the picture's full size: it smooths each eye over several frames, which is what steadies
    crawling edges and flickering lines. It needs an **NVIDIA RTX** graphics card with a recent driver; on any other
    card the choice does nothing, and the mod's log says why. It is heavy: about 2.5 ms of the graphics card's time in
    every frame for a Valve Index at 100 % on an RTX 4090, several times that on older RTX cards, and some 850 MB of the
    card's memory. Things that move on their own (other machines, your own machine seen from behind, the boom and the
    bucket) may leave short trails or lose their smoothing, as the game does not tell how they move.
  - **DLSS Ultra Quality, Quality, Balanced** and **Performance** (NVIDIA RTX too) have the game draw fewer pixels,
    0.77, two thirds, 58 % or half of each side, and NVIDIA DLSS makes the full picture of them, smoothed over frames
    like DLAA: less work for the graphics card than DLAA, with a picture that is a little softer. The resolution setting
    still says how large the picture in the headset is. DLSS's own work costs about as much as DLAA's, whatever the
    choice; what you save is the game's own drawing. Ultra Quality is the sharpest of them and keeps thin things best;
    so try Ultra Quality or Quality first, and compare it with DLAA and with Off by the frame timing of your VR
    software. Choose it in the launcher: the game's textures are set up for it when the game starts. With another
    choice, F4 still gets to every DLSS after DLAA, with the textures a little softer. It is new and not yet tested in a
    headset: the same trails as with DLAA may show, and the game's black outlines may be a little wider.
  - **AMD FSR Native AA, Quality, Balanced** and **Performance** work like DLAA and DLSS, on **every graphics card**:
    AMD FSR 4 on an AMD Radeon RX 6000, 7000 or 9000 card, AMD FSR 3.1 on any other, NVIDIA's and Intel's too; the
    mod's log says which runs. Native AA smooths at the picture's full size; Quality, Balanced and Performance have the
    game draw two thirds, 59 % or half of each side, which FSR enlarges. FSR 3.1 costs a little less than DLAA: about
    2 ms of the graphics card's time in every frame for both eyes of a Valve Index at 100 % on an RTX 4090 with Native
    AA, 1.3 ms with Quality, 1.1 ms with Performance. FSR 4 on an AMD card is new and **not yet tested by us** on one:
    AMD's own figures put it near 3 ms on an RX 9070 XT and near 7 ms on the RX 6000 and 7000 cards, which is a lot in
    VR. As with DLSS, choose a choice that enlarges in the launcher, for the game's textures; F4 gets to every FSR after
    the last DLSS. It is new and not yet tested in a headset.
  If the game no longer runs smoothly with one of them, switch it off again or lower the resolution.
- **Choosing your headset's refresh rate.** Pick the highest rate your PC holds without dropping frames. The game moves
  its world 60 times a second; while you dig, one of those steps can take longer than a frame lasts at 120 Hz or more,
  so frames come late there. At rates that are not a multiple of 60 (80, 90 Hz) the world moves on most frames but not
  all, which some players notice.
- The **six keys above the arrows** move your eyes in the cab: Home and End ahead and back, Delete and Page Down to
  the left and right, Page Up and Insert up and down. Holding F5 for a second puts them back. Each kind of machine
  keeps its own place. In third person they do nothing.
- The view does not follow the bucket: the launcher switches off the game's options for it ("Cab follows the bucket"
  and "Chase follows the bucket") each time it starts the game.

The launcher has its settings in three tabs:

- **Comfort:** first person view, also on foot; vertical camera movement on foot with the mouse and the stick; tools on
  foot that aim where you look, and walking where you look (both on by default); horizon lock; the mouse
  and the gamepad looking around in the cab; the driver hidden in the cab; the driver's seat bouncing; your dominant
  eye, which the monitor shows (the right one by default).
- **Graphics:** the resolution; smoother edges, with SMAA, TAA, DLAA, DLSS or AMD FSR; whether what the lenses hide is
drawn;
  what the monitor shows;
  sharp textures at a slant; improved mirrors, and how wide they show; the game's outlines by type: the black ink on
  everything else, on machines, on the ground and nature and around grade sticks, the white edge, the coloured
  highlights.
- **Keybinds:** every action of the mod, with a key and gamepad buttons. Press the key's box, then the key you want,
  with Ctrl, Shift or Alt if you like; Escape keeps the old one. Every key of your keyboard can be chosen, on any
  layout (AZERTY, QWERTZ, Nordic, Japanese), and the launcher shows letters and signs as printed on yours. Press the
  gamepad's box, then a button, or hold one and press another (the game does not see the second while the first is
  held); Backspace takes them away. Actions have no buttons until you give them some. A key the game or Steam uses, or
  one used twice, shows in red. **Reset keybinds** puts them all back.

Under the tabs, always there: the language, Windows' own by default; whether the launcher stays open while you play,
and comes back when the game closes; a detailed log for problem reports.

When a newer version is out, the launcher says **Update available** beside its version; it opens the download page.
The mod, its settings and its log are in the `mod` folder beside the launcher. To update, unzip the new version over
the old one, which keeps them; to remove the mod, delete its folder. Started from Steam, the game runs without the mod.
To report a problem, tick the detailed log, play until it happens, then press **Save a report**: the log,
`DirtTownVR.log` beside the mod, then also tells where each frame's time goes and what the mod's searches saw, and
`DirtTownVR-frames.csv` beside it has the times of every frame.

The launcher is in English, French and German: it follows Windows' language, or the one chosen under **Language**.
To translate it, copy `mod/lang/en.txt` to a file named after your language, such as `mod/lang/it.txt`, and change the
words after each `=`; keep words in braces, such as `{key}`, which the launcher fills in. It shows up in the launcher's
list of languages at once. Send it to us to have it in the next version.

## Known issues

- Shadows flicker at some camera angles. The game does it without the mod too, so the mod cannot fix it.
- Trees far away shimmer: their leaves are thinner than a pixel there, which shows more in a headset. Smoothing
  edges with SMAA (above) helps the edges of larger things, not that; DLAA, on an NVIDIA RTX card, is made for it.
- With the sun to your left or right, shadows right around you can turn lighter or disappear: the game places its
  detailed shadows ahead of where you look, and the headset's wide view pushes them too far ahead. It will stay so.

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
