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
- Linux through Proton. The mod stays a Windows DLL there; keep the launcher portable when it costs little.
- Foveated rendering.
- Flat mode switch: a key that switches between VR and the normal flat game, with the flat game still shown in the
  headset (on a virtual screen) as well as on the monitor.
- Hide the driver in the cockpit.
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
  never starts the game, and hands over the command and what to check for each test.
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

Kept up to date during the sprint, so work can resume after an interruption. Branch: `sprint-6-ui`.

**Goal:** the game's menus, dialogs and HUD can be read and used in the headset, with a mouse cursor that is easy to
see.

Steps: [ ] how the game draws its interface and both mods show it, [ ] the rest is planned from that.

## Product Backlog

In order. Each item is refined when it comes up, not before. The current sprint's item is in "Current sprint".

1. **Menus, dialogs and HUD in VR**, with a visible mouse cursor.
2. **Camera modes**: Native, Horizon locked and Cab locked, with seat travel on or off. Cab locked is the default. To
   look into: the view also shifts a little at some angles and in first person, perhaps because of how the figure is
   rigged; and DirtTownVR's camera position, which is very stable.
3. **On foot comfort.**
4. **Launcher: runtime check and log collection.**

Bugs, to fix later:

- **Lights and shadows in the headset** (seen in sprint 5, causes not looked into): the light that a truck's warning
  light throws shows only partly in one eye, from a certain distance; shadows are wrong at some camera angles, when
  looking at distant trees.

Left to the game's developers:

- **A loader's cab view moves with the bucket**, with the game's "Cab follows the bucket" on or off, and also without
  the mod; an excavator's does not. The option (read at game+0x8efe4f) only decides whether the bucket is added to the
  view, by `cab.follow_share`, and the mod setting that share to 0 did not help. The cab may tilt on its tyres.

Done:

- **Foundation** (sprint 0): repository skeleton, quality gates for all our code, CI on every branch, and continuous
  delivery (a merged pull request is a release). The launcher's build arrives with the launcher item.
- **The mod loads in the game** (sprint 1): through SDL's dynamic API, with SDL 3.4.0 (the game's version; a newer
  one crashed it) and `DirtTownVR.log`. Tested in game: the game plays unchanged.
- **Launcher MVP** (sprint 2): finds the game in Steam's libraries, shows what is missing and starts the game with the
  mod, without writing to the game's folder. Tested by the product owner.
- **OpenXR session** (sprint 3): the headset connects with the game, or the log says why not. Tested with a Valve Index.
- **Stereo view** (sprint 4): the game in the headset in 3D, looking around, recenter with F7, culling that follows the
  headset. Tested with a Valve Index.
- **The headset's resolution and the cab's camera** (sprint 5): each eye has the resolution SteamVR asks for, outlines
  keep their width, the view leans with the cab and the driver's seat stays still. Tested with a Valve Index.

Later: the monitor's picture (it can be stretched while the headset is off), mirrors up close (their angle is right,
their field of view is not), VR controllers, Linux, foveated rendering, the flat mode switch shown in the headset,
hiding the driver in the cockpit, right stick on the machine by default, the SimHub and force feedback mod.
