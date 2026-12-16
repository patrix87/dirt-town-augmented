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
- Vehicles: view fixed to the cab, no seat bounce, horizon lock as a comfort option.
- On foot: comfortable with gamepad or keyboard and mouse; no fake input sent to the game.
- Menus, dialogs and the game HUD readable in VR, with a large mouse cursor visible in the headset. Laffer's mod is the
  reference for both; in ecke101's mod the cursor cannot be seen.
- Desktop mirror: one eye, cheap, good enough to stream.
- Update resilience: game hooks are found at runtime, and a failure names what was not found in the log.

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

Kept up to date during the sprint, so work can resume after an interruption. Branch: `sprint-2-launcher`.

**Goal:** a player unzips the mod, opens the launcher and starts Dirt Town with the mod, without any manual setup.

Decisions:

- **Nothing is installed in the game folder.** The launcher starts the game with `SDL3_DYNAMIC_API` naming the mod in
  the launcher's own folder. Installing is unzipping; updating is replacing the folder; removing is deleting it.
- The launcher's logic (finding the game, planning the start) is portable and unit tested; only the registry, process
  start and window are platform code.
- The window is Dear ImGui on SDL 3, kept simple: the game found or not, Steam running or not, and a start button.

Steps: [x] find the game through Steam's libraries, [x] start the game (the code; not yet used by a window), [x] the
window, [ ] product owner's test.

## Product Backlog

In order. Each item is refined when it comes up, not before. The current sprint's item is in "Current sprint".

1. **OpenXR session.** Instance and session on the game's D3D12 device, per-eye resolution from the headset, recenter.
2. **Stereo view.** Each eye rendered with its headset pose and field of view and submitted to the headset; one eye
   mirrored on the desktop.
3. **Culling follows the headset.** The game's renderer is found at runtime and gets a camera that covers each eye.
4. **Menus, dialogs and HUD in VR**, with a visible mouse cursor.
5. **Vehicles.** View fixed to the cab, seat travel off, horizon lock.
6. **On foot comfort.**
7. **Launcher: runtime check and log collection.**

Done:

- **Foundation** (sprint 0): repository skeleton, quality gates for all our code, CI on every branch, and continuous
  delivery (a merged pull request is a release). The launcher's build arrives with the launcher item.
- **The mod loads in the game** (sprint 1): through SDL's dynamic API, with SDL 3.4.0 (the game's version; a newer
  one crashed it) and `DirtTownVR.log`. Tested in game: the game plays unchanged.

Later: VR controllers, Linux, foveated rendering, the flat mode switch shown in the headset, hiding the driver in the
cockpit, right stick on the machine by default, the SimHub and force feedback mod.
