# Dirt Town Augmented

![Dirt Town Augmented: the cab of a truck in first person, with its three mirrors](docs/images/header.jpg)

**Dirt Town in VR and first person, with sharper graphics.** DLSS and FSR, mirrors you can turn, and a smoother
camera. Works with or without a headset.

[![Build](https://github.com/patrix87/dirt-town-augmented/actions/workflows/build.yml/badge.svg)](https://github.com/patrix87/dirt-town-augmented/actions/workflows/build.yml)
[![Latest release](https://img.shields.io/github/v/release/patrix87/dirt-town-augmented?include_prereleases&label=release)](https://github.com/patrix87/dirt-town-augmented/releases)
[![Downloads](https://img.shields.io/github/downloads/patrix87/dirt-town-augmented/total)](https://github.com/patrix87/dirt-town-augmented/releases)
[![VirusTotal](https://img.shields.io/badge/dynamic/json?url=https%3A%2F%2Fgithub.com%2Fpatrix87%2Fdirt-town-augmented%2Freleases%2Flatest%2Fdownload%2Fvirus-scan.json&query=%24.badge&label=VirusTotal)](https://github.com/patrix87/dirt-town-augmented/releases/latest)
[![Licence](https://img.shields.io/github/license/patrix87/dirt-town-augmented)](LICENSE)

[![Download the latest release](https://img.shields.io/badge/Download-latest%20release-f2b321?style=for-the-badge)](https://github.com/patrix87/dirt-town-augmented/releases/latest)

Windows will probably warn you about the download: [here is why](#windows-and-antivirus-warnings).

## Features

### In VR

- **The whole game in your headset:** on foot, in every machine and in the menus.
- **Very well optimized:** both eyes are drawn in a single run of the game's renderer.
- **Comfortable:** a steady seat in the cab and a level horizon.
- **Tools aim where you look,** and you walk where you look. Sound follows your head.
- **Recommendations for your PC** after three minutes of play.
- **Spectator View** for streaming and recording.
- **Switch between VR and your monitor** while you play, with F10.

### In VR and on your monitor

- **Real anti-aliasing and upscaling:** NVIDIA DLSS and DLAA, AMD FSR, TAA or SMAA.
- **First person** on foot, in the cab and on the dirt bike.
- **Enhanced Mirrors:** wide mirrors that you can turn, with real depth in VR.
- **Sharper Shadows** twice as far around you.
- **A smoother camera,** on foot and driving, in first and third person.
- **Outlines** as thin as you like, or none.
- **Your keys and buttons:** keyboard, gamepad, wheel, flight stick or button box.
- **English, French and German.**

The mod starts light. Turn on anti-aliasing, Enhanced Mirrors and Sharper Shadows in the game, with **F3**.

## Screenshots

| In VR | On your monitor |
| --- | --- |
| ![A work site as both eyes see it in the headset](docs/images/vr.jpg) | ![The same work site in first person, with a wheel loader and grade sticks](docs/images/first_person.jpg) |
| **Cleaner picture** | **Mirrors you can turn** |
| ![Distant trees zoomed in: broken, dotted branches with the game's FXAA, clean ones with NVIDIA DLAA](docs/images/anti_aliasing.jpg) | ![The cab of a truck, with its three mirrors](docs/images/mirrors.jpg) |

### The launcher and the settings

Every setting is in the launcher, and in the game with **F3**. Click a picture to enlarge it.

| | |
| --- | --- |
| ![The launcher, with its buttons Play in VR and Play on Desktop](docs/images/ui_launcher.png) | ![The Graphics tab, with Advanced open](docs/images/ui_graphics.png) |
| ![The Comfort tab](docs/images/ui_comfort.png) | ![The Camera tab](docs/images/ui_camera.png) |
| ![The Controls tab](docs/images/ui_controls.png) | ![The Quality of Life tab](docs/images/ui_quality.png) |

## Install

Download the [latest release](https://github.com/patrix87/dirt-town-augmented/releases/latest):

- **Installer** (`dirt-town-augmented-setup-vX.Y.Z.exe`): the easy way, without administrator rights.
- **Zip** (`dirt-town-augmented-vX.Y.Z.zip`): unzip all of it anywhere, but not in the game's folder.

**Expect a warning from Windows: see [Windows and antivirus warnings](#windows-and-antivirus-warnings).**

## Windows and antivirus warnings

**Windows protected your PC:** expect this window from Windows SmartScreen the first time. The mod is not signed, and
Windows does not know the file yet. It does not mean that Windows found a virus. If you downloaded the file from this
project's [releases page](https://github.com/patrix87/dirt-town-augmented/releases) or from our Nexus Mods page, click
**More info**: only then does the button **Run anyway** show, as in this picture. Click it.

![The window "Windows protected your PC" after a click on More info: the app dirt-town-augmented-setup-v1.4.1.exe, from
an "Unknown publisher", and the buttons "Run anyway" and "Don't run"](docs/images/windows_warning.png)

**Your antivirus may flag the launcher or the mod.** We believe these are false positives. Harmful programs use some of
the same methods as this mod, and an antivirus cannot always tell the difference:

- The launcher starts the game with an extra DLL: the mod.
- The mod changes the game's functions in memory while the game runs, as a VR mod must. No game files are changed.
- The launcher from GitHub can download and start its own updates, but only when you press **Update**.
- The files are new, rare and not signed.

**Check for yourself:**

- Look for **Virus scan** in the [release notes](https://github.com/patrix87/dirt-town-augmented/releases). It says what
  VirusTotal's scanners found in the installer, the zips, the launcher and the mod, with a link to each report. Older
  releases do not have it.
- The source code is public, and GitHub builds the releases from it, not somebody's PC.

**If your antivirus names a threat or removes a file:**

1. Compare it with the results in the release notes.
2. Open an [issue](https://github.com/patrix87/dirt-town-augmented/issues) with the name of your antivirus, the name of
   the threat and the version of the mod.
3. Do not turn your antivirus off. If you decide to trust the file, allow that file only.

## Play

1. Start Steam. For VR, connect your headset.
2. Open **Dirt Town Augmented**.
3. Press **Play in VR** or **Play on Desktop**.

- **Always start the game from the launcher:** started from Steam, it runs without the mod. No game files are changed.
- **Headsets:** the mod uses OpenXR, so it should work with any PC VR headset. We test with SteamVR only: tell us how
  yours does. **VR Software,** at the top right of the launcher, chooses what shows the game in your headset.
- **VR motion controllers** are not supported: play with a gamepad, keyboard and mouse, wheel or flight stick.

## Controls

| Key | What it does |
| --- | --- |
| **F2** | Performance view. Again: its legend. Again: hide it. |
| **F3** | Settings menu |
| **F4** | Next anti-aliasing, to compare |
| **F5** | Recenter the view. Hold: reset the camera offset. |
| **F6** | Horizon Lock on or off |
| **F10** | Switch between VR and your monitor, or look for the headset again |
| **Left Ctrl** | Hold: crouch, on foot in first person |
| **Home**, **End**, **Delete**, **Page Down**, **Page Up**, **Insert** | Move the camera: forward, back, left, right, up, down |
| **Ctrl**, **Shift** or **Alt** + arrows | Turn the left, rearview or right mirror, with Enhanced Mirrors on |

Two of the game's own controls work with the mod too:

- **Change view** (**C**): first or third person, also on foot and on the dirt bike.
- **Look behind:** tap to recenter the view.

<details>
<summary>More about the controls</summary>

- Change the mod's keys in the **Controls** tab, and add a button of any controller. Hold one button and press another
  for a combo: the game does not see the second.
- Sticks, wheels and button boxes: buttons and hat switches work, axes do not. Two of the same model count as one.
- Each kind of machine keeps its own camera offset and mirrors. In a cab, the offset needs the Fixed Seat camera.
- **Look behind,** held, looks behind as in the game, but not in first person on the bike, nor with the Fixed Seat
  camera.
- If a tap of Look behind should not recenter your headset, turn off **Recenter Headset with the Game's Recenter**.
- **F3 with a gamepad:** give **Toggle Settings Menu** a button. In the menu, use the D-pad, A, B, LB and RB.

</details>

## Settings

Change them in the launcher, or in the game with **F3**. VR and Desktop have a column each. Point at a setting to see
what it does.

<details>
<summary>Comfort</summary>

| Setting | What it does | VR | Desktop |
| --- | --- | --- | --- |
| **First Person View** | First person on foot and on the dirt bike, and in the cab from the start. | On | On |
| **Horizon Lock** | Keeps the horizon level. | On | On |
| **Cab Camera** | **Fixed Seat** stays still above the seat. **Game's Own** moves with the driver's head. | Fixed Seat | Game's Own |
| **Seat Motion** | The seat bounces on its spring. Set it before you start the game. | Off | On |
| **Dominant Eye** | The eye that tools aim from, and that the monitor shows. | Right | |

</details>

<details>
<summary>Camera</summary>

| Setting | What it does | VR | Desktop |
| --- | --- | --- | --- |
| **Vertical Look on Foot** | The mouse and stick also look up and down. | Off | Always |
| **Sound Follows Your Head** | You hear the game from where you are. Made for headphones: turn it off with loudspeakers. | On | |
| **Free Look in Cab** | The mouse and stick turn the view. Fixed Seat only. | Off | |
| **Hide Driver Body** | Hides your character in the cab. Fixed Seat only. | On | |
| *First Person Damping* | | | |
| **Turn Damping: on Foot** | Softer turns. | 50 ms | 0 ms |
| **Bump Damping: on Foot** | Softer ups and downs. | 150 ms | 0 ms |
| **Turn Damping: Driving** | Softer turns, in the cab and on the dirt bike. | 50 ms | 0 ms |
| **Bump Damping: Driving** | The machine shakes and tilts your view less. | 150 ms | 0 ms |
| *Third Person Damping* | | | |
| **Turn Damping: on Foot** | Softer turns. | 50 ms | 0 ms |
| **Bump Damping: on Foot** | Softer ups and downs. | 500 ms | 0 ms |
| **Turn Damping: Driving** | Softer turns behind a machine. | 300 ms | 0 ms |
| **Bump Damping: Driving** | Softer ups and downs behind a machine. | 500 ms | 0 ms |

- **Damping** is how far the camera trails behind, like a tripod's fluid head. Higher is softer, and 0 ms is off. Your
  own head movements are never damped.
- On the dirt bike and the snowmobile in first person, you look where the vehicle goes.

</details>

<details>
<summary>Graphics</summary>

| Setting | What it does | VR | Desktop |
| --- | --- | --- | --- |
| **Anti-Aliasing & Upscaling** | Smoother edges, or a higher frame rate. See below. | Off | Off |
| **Render Scale** | Fewer pixels for speed, more for sharpness: 40 to 150 %. | 100 % | |
| **Enhanced Mirrors** | Wide, convex mirrors that you can turn. They need a strong graphics card. Changes after a restart. | Off | Off |
| **Sharper Shadows** | Shadows at twice the detail, for 160 MB of graphics memory and a little speed. | Off | Off |
| **Outline Width** | 100 % is the game's own, 0 % is none. Each type has its own under Advanced. | 80 %, grade sticks 0 % | 100 % |
| **Frame Rate Limit** | The most frames a second. **Monitor** is as many as yours can show. | | Monitor |
| **Spectator View** | What the monitor shows while you play in VR. See Recording and streaming, below. | Dominant eye | |
| **Streamer View Anti-Aliasing** | Smooths the Streamer View on your monitor: TAA, SMAA or Off. | TAA | |
| *Under Advanced* | | | |
| **Mirror Field of View** | How much Enhanced Mirrors show. | 250 % | 250 % |
| **Lens Mask** | Skips what your lenses never show. Faster. | On | |
| **Anisotropic Filtering** | Sharp ground ahead. Changes after a restart. | On | On |
| **Separate Headset Queue** | The game does not wait for the headset: fewer late frames. Changes after a restart. | On | |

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
- For DLSS and FSR, **Quality** looks better and **Performance** runs faster. In VR, choose them before you start the
  game, for the sharpest textures.
- AMD cards from the RX 6000 on run FSR 4, which we have **not tested** yet. All others run FSR 3.1.
- DLAA or DLSS can freeze the picture for two or three seconds the first time it starts.
- All but SMAA show each picture one frame later.

</details>

<details>
<summary>Enhanced Mirrors</summary>

- Turn them on in the **Graphics** tab, then restart the game. They need a strong graphics card.
- The mirrors in sight are drawn in turn, one each frame, so what they show can be a few frames old.
- **Mirror Field of View:** 100 % is as wide as the game's own mirrors, and 0 % is flat.
- VR and the desktop keep their own mirror positions. **Reset Mirrors** in the F3 menu puts them back.

</details>

<details>
<summary>Quality of Life</summary>

- **No Getting In with the Chain in Hand** (off): with the tow chain or a winch hook in your hand, the game does not
  offer to get into a vehicle.

</details>

<details>
<summary>Frame Timing (VR)</summary>

The defaults suit most PCs. Change these only to compare.

- **Steady Game Clock** (on): the game's time follows the headset's refreshes, so machines turn more evenly.
- **Wait for the Headset at Frame End** (on): the game moves the world closer to when you see it, but has less time to
  draw it.
- **Eye Drawing:** **One Run** draws both eyes at once and is the fastest, for about 250 MB more graphics memory. **Two
  Runs** draws each eye on its own. **Same Camera** is there for comparing.

</details>

## Help

<details>
<summary>Stutter in VR, and the recommendations</summary>

Your PC is probably just missing your headset's refresh rate. Play three minutes in VR, then open the **Comfort** tab:
it says what limits your PC, which settings to try and which refresh rate fits. Nothing is changed for you, and the
measurements stay on your PC.

You can also lower the **Render Scale**, or choose a lower refresh rate in SteamVR or your headset's app.

</details>

<details>
<summary>The performance view (F2)</summary>

It shows your refresh rate and frame rate, the time the processor (CPU) and the graphics card (GPU) take, and the last
four seconds as a graph.

- **Dropped:** a refresh had no new frame. You see it as a stutter.
- **Late** (red bars): the frame took longer than one refresh. A few are harmless.
- **Turn Steps:** how evenly a machine turns, with the Fixed Seat camera. Under 4 % is smooth.

fpsVR and SteamVR's own graph can show less graphics card time, as they see only a part of the work. Trust this view.

</details>

<details>
<summary>Recording and streaming</summary>

**Spectator View** chooses what your monitor shows while you play in VR: one eye, both eyes, nothing, or:

- **Dominant Eye, Full View:** all that your eye sees, with black bars at the sides. It costs no frames. If the corners
  are black, turn off **Lens Mask**.
- **Streamer View:** a normal game picture that follows your head and fills your monitor. The game is drawn once more
  for it, which lowers your frame rate.

</details>

<details>
<summary>Other problems</summary>

- **VR flickers, goes black or runs worse:** turn off **Separate Headset Queue** in the **Graphics** tab, under
  **Advanced**, and start the game again. Then please tell us in an
  [issue](https://github.com/patrix87/dirt-town-augmented/issues) which headset and VR software you use.
- **Slow with the headset off:** the game still runs in VR mode. Press **F10** to play on your monitor at full speed.
- **The main menu glitches on your monitor:** set **Frame Rate Limit** to **Monitor**.
- **The view does not follow the bucket:** the launcher turns that option off in the game.

</details>

<details>
<summary>Known issues</summary>

- Shadows flicker at some angles, as in the game without the mod.
- Distant shadows are coarse. **Sharper Shadows** doubles how far the sharp ones reach.
- Distant trees shimmer. TAA, DLAA, DLSS and FSR help, but moving machines then look softer or leave short trails.
- A mirror turned very far may miss some ground at its edge.

</details>

**Something else?** Tick **Verbose Logging** in the launcher, play until it happens, then press **Save Bug Report**.
Read the file, and add it to an [issue](https://github.com/patrix87/dirt-town-augmented/issues). Your user name is not
in it.

## Update and remove

- **Update:** close the game, then press **Update available** in the launcher. With the zip, close the launcher and
  unzip the new version over the old folder. Your settings are kept.
- **Update the Nexus Mods version:** it does not look for updates. Get new versions on Nexus Mods, or press **Get Easy
  Updates** in its launcher: it says where to find the version that does, and how to keep your settings.
- **Remove:** uninstall it in Windows' settings, or delete the unzipped folder.

Settings and logs are in the `mod` folder beside the launcher. The installer puts it in `%LOCALAPPDATA%\Programs\Dirt
Town Augmented`.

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
[dirttown-vr-mod](https://github.com/ecke101/dirttown-vr-mod) by Erik Abrahamsson (ecke101). And to
[rubezagel](https://github.com/rubezagel), who began the sound that follows your head, the game's Change view as the
mod's, the bike's view that keeps to the bike, and No Getting In with the Chain in Hand.</sub>
