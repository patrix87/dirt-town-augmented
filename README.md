# Dirt Town Augmented

**Play in VR, or in first person on your monitor. Sharper picture, mirrors you can use.**

[![Build](https://github.com/patrix87/dirt-town-augmented/actions/workflows/build.yml/badge.svg)](https://github.com/patrix87/dirt-town-augmented/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/patrix87/dirt-town-augmented?include_prereleases&label=release)](https://github.com/patrix87/dirt-town-augmented/releases)
[![Downloads](https://img.shields.io/github/downloads/patrix87/dirt-town-augmented/total)](https://github.com/patrix87/dirt-town-augmented/releases)
[![Licence](https://img.shields.io/github/license/patrix87/dirt-town-augmented)](LICENSE)

[![Download the latest release](https://img.shields.io/badge/Download-latest%20release-f2b321?style=for-the-badge)](https://github.com/patrix87/dirt-town-augmented/releases/latest)

A free, open-source mod for **Dirt Town** on Windows. Play the whole game in a PC VR headset, or get better graphics
and first person on your monitor.

## Features

### In VR

- **The whole game in your headset:** on foot, in every machine and in the menus. It uses OpenXR, so it
  should work with SteamVR, Meta Quest Link, Virtual Desktop, Pimax, Varjo and WMR. We test on a Valve Index with
  SteamVR only: tell us how yours does.
- **A steady seat in the cab,** with the horizon kept level.
- **Tools aim where you look,** the chain too, and you walk where you look.
- **Take the headset off** and the game goes on on your monitor. Put it back on and you are in VR again.
- **Switch between VR and the desktop** while you play, with F10. A headset that connects late or drops out is found
  again by itself.
- **Recommendations** after three minutes of play: what limits your PC, which settings to try and which refresh rate
  fits.
- **Spectator View** for streaming and recording: the monitor shows one eye cut to its shape, all that the eye sees, both
  eyes, the game as on a monitor, or nothing.

### In VR and on the desktop

- **First person** on foot, in the cab and on the dirt bike.
- **Anti-aliasing and upscaling:** SMAA, TAA, NVIDIA DLAA and DLSS, AMD FSR.
- **Enhanced Mirrors:** wide, convex mirrors that you can turn, with real depth in VR.
- **A camera that rough ground does not shake,** as soft as you like.
- **Outlines** as thin as you like, or none, by type.
- **A settings menu in the game** (F3), and a **performance view** (F2).
- **Keys and gamepad buttons** of your choice, on any keyboard layout.
- **English, French and German.**

The mod starts light, for the best frame rate. Anti-aliasing and Enhanced Mirrors are off until you turn them on.

## Screenshots

| Anti-aliasing: the game's FXAA, and NVIDIA DLAA |
| --- |
| ![Distant trees twice: broken, dotted branches with the game's FXAA, clean ones with NVIDIA DLAA](docs/images/anti_aliasing.png) |
| Distant trees at 4K, not zoomed in. |

| First person in the cab, with Enhanced Mirrors | First person on foot |
| --- | --- |
| ![The cab in first person, with three mirrors, the left one being turned with its keys](docs/images/cab_mirrors.jpg) | ![A work site with a wheel loader and grade sticks, seen in first person](docs/images/first_person.jpg) |
| Turn each mirror with its own keys. | On your monitor, or all around you in VR. |

| The launcher | The settings menu in the game (F3) |
| --- | --- |
| ![The launcher's Comfort tab, ready to play in VR](docs/images/launcher_ready.png) | ![The settings menu's Comfort tab, with the camera offset and the mirrors of the machine the player sits in](docs/images/menu_comfort.png) |
| Two buttons: in VR, or on the desktop. | In a machine, the menu shows its camera offset and mirrors. |
| ![The Graphics tab, with a choice this PC cannot run greyed out](docs/images/menu_graphics.png) | ![The Controls tab, with a key used twice in red](docs/images/menu_keys.png) |
| Graphics: what your PC cannot run is greyed out. | Controls: a key used twice shows in red. |

## Install

Download the [latest release](https://github.com/patrix87/dirt-town-augmented/releases/latest):

- **Installer** (`dirt-town-augmented-setup-vX.Y.Z.exe`), the easy way. It needs no administrator rights.
- **Zip** (`dirt-town-augmented-vX.Y.Z.zip`): unzip all of it anywhere.

If Windows says it **protected your PC**, click **More info**, then **Run anyway**. The mod is not signed.

## Play

1. Start Steam. To play in VR, connect your headset first.
2. Open **Dirt Town Augmented**. It finds the game and says if anything is missing.
3. Press **Play in VR** or **Play on Desktop**.

- **Play in VR** starts your VR software if it needs to. If no headset answers, the game goes on on your monitor and
  tells you. Connect the headset, and VR starts by itself.
- **Play on Desktop** never starts your VR software, unless you press **F10** in the game.
- **VR Software,** at the top right, chooses what shows the game in your headset, such as SteamVR or your headset's own
  app. It is for Dirt Town only: Windows' default stays as it is.

Started from Steam, the game runs without the mod.

## Controls

You can change every key in the **Controls** tab, and add gamepad buttons.

| Key | What it does |
| --- | --- |
| **F2** | Performance view. Again: add its legend. Again: hide it. |
| **F3** | Settings menu |
| **F4** | Next anti-aliasing, to compare |
| **F5** | Recenter the view. Hold: reset the camera offset. |
| **F6** | Horizon Lock on or off |
| **F7** | First or third person, on foot and on the dirt bike |
| **F10** | Switch between VR and the desktop, or look for the headset again |
| **Home**, **End** | Camera offset: forward, back |
| **Delete**, **Page Down** | Camera offset: left, right |
| **Page Up**, **Insert** | Camera offset: up, down |
| **Ctrl** + arrows | Turn the left mirror |
| **Shift** + arrows | Turn the rearview mirror |
| **Alt** + arrows | Turn the right mirror |

- Each kind of machine keeps its own camera offset and mirrors. In a cab, the offset needs the Fixed Seat camera.
- The mirror keys need **Enhanced Mirrors**.
- Pushing in the left stick also recenters the view in a cab with the Fixed Seat camera. To recenter everywhere from
  the gamepad, choose another button.

## Settings

Change them in the launcher, or in the game with F3. **VR** and **Desktop** have a column each, so the two can differ.
Greyed settings do not apply to that mode. Point at a setting to see what it does. The ones most players never need are
under **Advanced**, at the bottom of each tab.

<details>
<summary>Comfort</summary>

| Setting | What it does | VR | Desktop |
| --- | --- | --- | --- |
| **First Person View** | First person on foot and on the dirt bike, and in the cab from the start. | On | On |
| **Horizon Lock** | Keeps the horizon level. | On | On |
| **Cab Camera** | **Fixed Seat** stays still above the seat. **Game's Own** moves with the driver's head. | Fixed Seat | Game's Own |
| **Seat Motion** | The seat bounces on its spring. Set it before you start the game. | Off | On |
| **Dominant Eye** | The eye that tools aim from, and that the monitor shows. | Right | |
| *Under Advanced* | | | |
| **Vertical Look on Foot** | The mouse and stick also look up and down. | Off | Always |
| **Free Look in Cab** | The mouse and stick turn the view. Fixed Seat only. | Off | |
| **Hide Driver Body** | Hides your character in the cab. Fixed Seat only. | On | |
| **Smooth Movement** | How softly the camera follows you over rough ground, 0 to 100 %. | 50 % | 35 % |
| **Smooth Turning** | How softly the camera turns with the mouse and stick, 0 to 100 %. Your own head is never smoothed. | 25 % | 0 % |

</details>

<details>
<summary>Graphics</summary>

| Setting | What it does | VR | Desktop |
| --- | --- | --- | --- |
| **Anti-Aliasing & Upscaling** | Smoother edges, or a higher frame rate. See below. | Off | Off |
| **Render Scale** | Fewer pixels for speed, more for sharpness: 40 to 150 %. | 100 % | |
| **Enhanced Mirrors** | Wide, convex mirrors. Heavy. Changes after a restart. | Off | Off |
| **Outline Width** | 100 % is the game's own, 0 % is none. Each type has its own under Advanced. | 80 %, grade sticks 0 % | 100 % |
| **Frame Rate Limit** | The most frames a second. **Monitor** is as many as yours can show. | | Monitor |
| **Spectator View** | What the monitor shows while you play in VR. **Full View** is all that your eye sees. **Streamer View** is a normal game picture that follows your head, for a lower frame rate. | Dominant eye | |
| *Under Advanced* | | | |
| **Mirror Field of View** | How much Enhanced Mirrors show. | 250 % | 250 % |
| **Lens Mask** | Skips what your lenses never show. Faster. | On | |
| **Anisotropic Filtering** | Sharp ground ahead. Changes after a restart. | On | On |

**If the game's main menu glitches on the desktop,** it is running at hundreds of frames a second. Set **Frame Rate
Limit** to **Monitor**. If you had 1.0 before, yours is still **Off**.

</details>

<details>
<summary>Anti-Aliasing & Upscaling: which one to choose</summary>

| Choice | Graphics card | In short | Time per frame |
| --- | --- | --- | --- |
| **SMAA** | Any | Smooths edges. Thin lines still flicker. | |
| **TAA** | Any | Steadies flicker, a little softer. **Try it first.** | 0.35 ms |
| **NVIDIA DLAA** | NVIDIA RTX | The steadiest picture, and heavy. | 2.5 ms |
| **NVIDIA DLSS** | NVIDIA RTX | Draws fewer pixels and enlarges them, so the game itself draws faster. | About as DLAA |
| **AMD FSR Native AA** | Any | Like DLAA. | 2 ms |
| **AMD FSR** | Any | Like DLSS. | 1.1 to 1.3 ms |

- The times are for both eyes of a Valve Index at 100 % on an RTX 4090. Slower cards take longer.
- For DLSS and FSR, **Quality** looks better and **Performance** runs faster.
- For the sharpest textures in VR, choose DLSS or FSR before you start the game.
- AMD cards from the RX 6000 on run FSR 4, all others FSR 3.1. We have **not tested FSR 4** yet.
- DLAA or DLSS can freeze the picture for two or three seconds the first time it starts.
- All but SMAA show each picture one frame later.

</details>

<details>
<summary>Enhanced Mirrors</summary>

The mirrors become convex, as on real trucks, and you can turn each one with its keys. They are heavy: the game draws
a much wider picture for each mirror. Turn them on in the **Graphics** tab, then restart the game.

**Mirror Field of View** at 100 % is as wide as the game's own mirrors, and 0 % is flat. VR and the desktop keep their
own mirror positions. **Reset Mirrors** in the F3 menu puts them back.

</details>

<details>
<summary>Performance view (F2)</summary>

It shows your refresh rate and frame rate, late and dropped frames, how long the processor (CPU) and the graphics card
(GPU) take, and a graph of the last four seconds.

- **Late:** the frame took longer than one refresh.
- **Dropped:** a refresh had no new frame. You see it as a stutter.
- **Turn Steps:** how evenly a machine turns, with the Fixed Seat camera. Under 4 % is smooth.

Red bars are late frames. Press F2 again for the full legend.

</details>

<details>
<summary>Recommendations (VR)</summary>

Play three minutes in VR, then open the **Comfort** tab. It says whether your PC holds your refresh rate, what limits
it, up to two settings to try, and a refresh rate that fits.

A rate fits when 98 % of frames are ready in time. Nothing is changed for you. The measurements stay on your PC.

</details>

<details>
<summary>Frame Timing (VR)</summary>

The defaults suit most PCs. Change these only to compare.

- **Steady Game Clock** (on): the game's time follows the headset's refreshes, so machines turn more evenly.
- **Wait for the Headset at Frame End** (on): the game moves the world closer to when you see it, but has less time to
  draw it.
- **Eye Drawing:** **One Run**, the default, draws both eyes at once and is the fastest. Its mirrors have depth with
  Enhanced Mirrors on, and it uses about 250 MB more graphics memory. **Two Runs** draws each eye on its own. **Same
  Camera** is there for comparing.

</details>

<details>
<summary>Good to know</summary>

- **Stutter in VR?** Your PC is probably just missing your headset's refresh rate. Follow the Recommendations, lower
  the **Render Scale**, or choose a lower refresh rate in SteamVR or your headset's app.
- **Recording or streaming in VR?** Two choices of **Spectator View** are made for it:
  - **Dominant Eye, Full View** has the same shape and field of view as in the headset, with black bars at the sides,
    which you can crop in your recorder. It costs no frames. If the corners are black, turn off **Lens Mask**, under
    Advanced.
  - **Streamer View** is what you see as a normal game picture: it follows your head, fills your monitor and has its
    full resolution, with the game's own field of view. The game is drawn once more for it, which lowers your frame
    rate. If you stutter, set **Eye Drawing** to **One Run**, make the game's window smaller, or go back to another
    choice.
- **Taking the headset off** switches to the Desktop column's settings. The frame rate stays at the headset's.
- **Your view in VR** follows the stick and the mouse smoothly, for comfort.
- **The view does not follow the bucket:** the launcher turns that option off in the game.
- **F3 with a gamepad:** give **Toggle Settings Menu** a button in the Controls tab. In the menu, use the D-pad, A, B,
  LB and RB.
- **Broken pictures of modded machines** come from version 1.0, which could spoil them in VR. Close the game, delete
  the `mod-pictures` folder in `%APPDATA%\Dirt Town`, inside the folder with your number, and the game makes them again.
- **If your key for changing the view is not C,** set it as `view_key` in `DirtTownAugmented.ini`.

</details>

## Update, remove and report a bug

- **Update:** the launcher says when a new version is out. Close the game, press **Update available** to read what is
  new, then **Update** to install it. Nothing is downloaded before you do. With the zip, close the launcher and unzip
  the new version over the old folder. Your settings are kept.
- **From Dirt Town VR (0.4.0 or older):** the mod has a new name, so your settings do not carry over. Install it, then
  delete the old folder.
- **Remove:** uninstall it in Windows' settings, or delete the unzipped folder.
- **Report a bug:** tick **Verbose Logging**, play until it happens, then press **Save Bug Report**. Read the file,
  and add it to an [issue](https://github.com/patrix87/dirt-town-augmented/issues). It has your log and your versions
  of Windows, the game, the graphics card and the VR software, without your user name.

Settings and logs are in the `mod` folder beside the launcher. The installer puts it in `%LOCALAPPDATA%\Programs\Dirt
Town Augmented`.

## Known issues

- Shadows flicker at some angles, and distant ones switch between sharp and coarse. The game does it without the mod
  too.
- In VR, with the sun to your side, shadows close to you can fade.
- Distant trees shimmer. TAA, DLAA, DLSS and FSR help.
- With those four, moving machines look softer or leave short trails.
- A mirror turned very far may miss some ground at its edge.

## Translate and contribute

Copy `mod/lang/en.txt` to a file named after your language, such as `it.txt`, and translate the words after each `=`.
Keep the words in braces. The launcher lists it at once. Send it to us, and it comes with the next version.

Bug reports, translations and pull requests are welcome: see [CONTRIBUTING.md](CONTRIBUTING.md).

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
