# AGENTS.md

How to work on this repository: the rules every change follows, whoever writes it. `README.md` says what the mod
does for players, `docs/architecture.md` how it works; `CONTRIBUTING.md` is the short version of this file, with how
to set up a PC.

## How we work

- Work comes in increments: one change players or contributors can use, developed on its own branch and merged into
  `main` as one squashed commit, which releases it ("Branches and releases", below).
- An increment is done when:
  - it builds with warnings as errors, `ctest` passes, the smoke test passes, and CI is green on its branch;
  - `python tools/lint.py` finds nothing;
  - its pure logic has unit tests where they pay off; a change players can see or feel has been tried in the game,
    in a headset where it touches VR, and what was not tried is said;
  - its cost on the processor and the graphics card is stated, and benched when it changes what runs in a frame;
  - its documentation is in the same commit, and it leaves no dead code;
  - its pull request tells players what changed.
- Another VR mod for this game, Laffer's [DirtTownVR](https://github.com/Laffer/DirtTownVR), shows how some things can
  be done: learn from it, then implement it cleanly to the rules below. Never copy its code as-is.

## Set up once

```text
python -m pip install -r tools/requirements-lint.txt   # the pinned lint tools (C++, Markdown, Python, CI)
git config core.hooksPath tools/hooks                  # pre-commit hook: formatting, Markdown, repository checks
```

Editors format on save: VS Code through `.vscode/settings.json` (C++ with clang-format, Python with ruff; it also shows
clang-tidy and Pylance findings), every editor through `.editorconfig` and `.clang-format`.

## Build and test

Windows: Visual Studio 2022 or newer (MSVC) and CMake 3.25 or newer (4.2 with Visual Studio 2026). The unit tests also
build on Linux with GCC. `CONTRIBUTING.md` says how to set up a new PC.

```text
cmake -S . -B build -A x64 -DDTVR_WARNINGS_AS_ERRORS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
```

Output: the launcher, `build/Release/Dirt Town Augmented.exe`, and the mod, `build/Release/mod/DirtTownAugmented.dll`,
each with SDL's `SDL3.dll` beside it (downloaded at configure time, checked by its hash), and the mod with NVIDIA's
`nvngx_dlss.dll` (the same way, with the library the mod calls it through; 63 MB at the first configure) and AMD's
`amd_fidelityfx_loader_dx12.dll` and `amd_fidelityfx_upscaler_dx12.dll` (the same way, with the headers; 58 MB more).
The launcher's window is also drawn into `build/tests/Release` by the tests, to look at it without opening it, a picture
for each tab (`launcher_ready.png`, `launcher_camera.png`, `launcher_graphics.png`, `launcher_keys.png`,
`launcher_quality.png`; `launcher_graphics_advanced.png` is the Graphics tab with Advanced open, `launcher_desktop.png`
is the first without VR software installed, `launcher_short.png` the Graphics tab scrolling on a monitor too low for the
window, `launcher_update.png` and `launcher_update_zip.png` the panel about a newer version, for an installed copy and
an unzipped one, `launcher_get_installer.png` the Nexus Mods version's panel about the installer; `page_launcher.png`,
`page_comfort.png`... are the clean ones for the README), and in each translation (`launcher_ready_fr.png`,
`launcher_graphics_fr.png`, `launcher_keys_fr.png`, `launcher_choosing_fr.png`, `launcher_get_installer_fr.png`...), to
see that its words fit, and so is the mod's in-game menu, each tab in each language
(`menu_comfort.png`, `menu_camera.png`, `menu_graphics.png`, `menu_keys.png`, `menu_quality.png`,
`menu_comfort_fr.png`...), and the performance view without and with its legend (`performance.png`,
`performance_legend.png`, `performance_legend_fr.png`...); the test fails when a tab does not fit in the window or the
menu, the VR software's name beside the tabs' names, or the legend in the view. `cmake --install build --config Release
--prefix dist/dirt-town-augmented` gives the release layout, defined once by the install rules in `CMakeLists.txt`.
`python tools/build_installer.py` builds the Windows installer from that layout with Inno Setup 6
(`installer/setup.iss`), into `dist/dirt-town-augmented-setup-v0.0.0.exe`, and `python tools/installer_test.py
dist/dirt-town-augmented-setup-v0.0.0.exe --layout build/installer/layout` installs, updates and uninstalls it silently
in a scratch folder (`CONTRIBUTING.md` says how to install Inno Setup). The name players see is set once,
`DTVR_PRODUCT_NAME` in `CMakeLists.txt`. Local builds are version 0.0.0; releases get theirs from the release workflow.
`-DDTVR_UPDATER=OFF` gives the Nexus Mods version, whose launcher cannot go online: it is built without the updater's
code, and its **Get Easy Updates** says where the installer of the version with updates is.
The code builds at `/W4` (GCC: `-Wall -Wextra -Wpedantic -Wshadow -Wconversion`) with warnings as errors.

## Lint and validate

```text
python tools/lint.py         # everything; must pass before every commit
python tools/lint.py --fix   # formats every C++ and Python file first
```

- **Formatting**: every C++ file with clang-format (`.clang-format`), every Python file with ruff, whole files.
- **Markdown** (`.pymarkdown.json`): every `.md` file; prose wrapped at 120 columns, a language on every code block;
  no inline HTML but `<details>`, `<summary>` and `<sub>`, which the README uses.
- **Repository checks** (`tools/check_repo.py`): every file in `src` starts with `// <name> - <what it is>.`, is listed
  in `CMakeLists.txt` and is described in `docs/architecture.md`; every path the documents name, link to or show as a
  picture exists; every translation in `lang` has every text of `lang/en.txt` and keeps its words in braces; UTF-8, LF
  line endings, no tabs or trailing spaces.
- **Python** (`pyproject.toml`): ruff for lint rules, likely bugs and unused code; pyright (the engine of Pylance)
  for types.
- **CI workflows**: actionlint on `.github/workflows`.
- **clang-tidy** (`.clang-tidy`): bug-finding checks, the Core Guidelines and readability rules, and the compiler's
  unused and unreachable code warnings. The first run configures a Ninja build in `build-lint/`.

All our code is checked by a tool where one exists; unit tests are added where they pay off, not for coverage. The
repository has no lint debt and keeps none: any finding fails. Never turn a check off to get a change through. A
false positive is silenced on its own line, with the reason: `// NOLINTNEXTLINE(check-name): why it is wrong here`.

CI (`.github/workflows/build.yml`) builds with warnings as errors on Windows, builds and runs the unit tests on Linux,
and runs the lint, on every push to a branch. Nothing is done until CI passes.

## Testing limits: say what was not tested

`ctest` runs a fake game (`tests/fake_game/fake_game.cpp`) that loads the mod as Dirt Town does, flat, with a fake
headset, with it and the mod's smoothing of edges, with it and the mod's own smoothing over frames (TAA), with it and
NVIDIA's DLAA, with it and NVIDIA's DLSS, with it and AMD's FSR Native AA, flat with the mod's TAA on the flat picture,
and flat with the mod's settings menu opened by its key, a setting changed with the keyboard, a key pressed that the
game must not see go down but must see go up, and closed, which writes the settings file (keys sent to the game's window
as Windows sends them), and the same with the fake headset, the menu on a panel of its own; and flat and with the fake
headset with the performance view, its legend shown and both hidden by its key, which in the headset must count exactly
the frames the fake headset drops (`fake_game_vrperf_view.png` and `fake_game_vrperf_legend.png` are its panel); and
with the fake headset at 90 Hz in real time and the Steady Game Clock, where the game's clocks must never go back nor
stray beyond the mod's limit, or the headset waited for at the end of each frame, by a player who is on a map from the
first frame (`vrwait`), whose eyes must have the headset's size all the same, or how long the frames worked kept in a
file for the recommendations (`vradvice`), in the place of a damaged one; and with the fake headset and the eyes told
apart by a pole's parallax, drawn each from its own place (`pair`, which keeps both eyes' pictures), both from one
camera (`samecam`, Same Camera) and both from one run of the renderer (`onerun`, One Run, with the debug setting: its
log must say what was played again, and the census of a run), which must show each eye as the pair run did; their
renderer draws a shared depth pass, its scene into an image of the eye with a pole from a vertex buffer uploaded anew
before and after that pass, a row of clods of dirt that a compute shader leaves out where its view does not see them, as
the game's does, and a last pass that reads that image into the final picture; and with the fake headset while the game
makes pictures of its modded machines (`vrpictures`), which the mod must leave alone; and with the Frame Rate Limit,
flat (`flatcap`) and with the fake headset while it is off (`vrcap`), where the game must make no more frames a second
than the limit, and in `vrcap` the limit stop and the mod play in VR (with VR's mirror turns) once the headset is put
on, and the notice that the headset is off show once before that; both have the game's own cab camera on the desktop,
with the driver's head turned aside, and two mirrors, which must be placed by the seat all the same; and with a fake
headset that is not there at first, of a runtime with another name, no hidden area and pictures with red first only
(`late`), where the player must be told once and the game go on in VR by itself once it is there; that drops out and
comes back, has a call that fails, and whose runtime then closes (`lost`), where nothing may be created again until F10
is pressed; launched flat and switched by F10 to VR, to the desktop and to VR again, also with a runtime that never
answers the request to end the session (`switch`), where OpenXR must not be called before the first press, nor anything
be created between two; and whose eyes are turned 10 degrees outwards each (`canted`, and `cantedrun` in One Run), where
each pixel must be what a ray cast from that eye meets, with posts near the outer edges that only one eye sees; and with
two mirrors to look into, Enhanced Mirrors on and a pole behind the player in each, whose pictures the renderer draws as
the game does (a pass with a depth of its own, a pass over it, a copy beside the other mirror's), by functions that
begin as the game's do, beside a copy of the renderer's call of one of them, so that the mod finds and hooks them, with
each pole drawn only if the mirror's own camera sees it, one of the two mirrors drawn in each frame, in turn and the
same for both eyes, and nothing picked for the one left out, in two runs (`mirrorpair`) and in One Run (`mirrorrun`),
where each eye must see the poles where its own place has them, by a sum made without the mod's code, and `mirrorrun`
must show each eye as `mirrorpair` did; and with the Streamer View on the monitor, in two runs (`streamer`) and in One
Run (`streamerrun`), where each pixel of the window, wider than an eye, must be what a ray cast from the middle of the
head meets, though the game's own camera looks aside, the eyes be as the `pair` run's, and the renderer run once more a
frame, which it must not in the other runs; and the same with that picture's edges smoothed, by SMAA in two runs
(`streamersmaa`) and by TAA in One Run (`streamertaa`), where each pixel away from an edge must be as before and some of
those at the edges mixed. With the fake headset the graphics card is also taken away while the game plays (`gpulost`):
the log must say so once, with the settings of that moment, and the game still close; every other run's log must name
the graphics card once and not a word of a loss. `flattaa` is launched as Play on Desktop does, and must not call OpenXR
at all. The runs set what they test themselves, so that the mod's defaults may change without changing what they cover.
The runs that draw both eyes, but for `pair`, `mirrorpair` and `canted`, have Sharper Shadows on and must show the same
as those without it: the scene looks its shadow maps up as the game's shaders do. In every run the game updates its
sound as Dirt Town does, by a function that begins as the game's: in the headset the sound must be heard from midway
between the eyes, flat and in the `smooth` run, with the setting off, from the game's own camera, and a clip's always
from the clip's. In every run the game's control to change the view is pressed once, by a function and a table of
controls like the game's, which the mod must find and pass on. In `flat`, `vr` and `smooth` the control to look behind
is then tapped and held, asked for by code like the game's: the game must see both, and the mod's view must go ahead
with the tap once, the headset recentered with it in `vr` but not in `smooth`, with that setting off. In every run the
game lists what the player can do nearby, by functions that begin as the game's, with the chain in hand in every other
frame: only then must the vehicles be left out, and never in the `smooth` run, with the setting off. In `flat` and
`onerun` the interface also draws with a texture that does not exist, which must not be seen nor crash SDL, and which
the log must tell once. In every run the game's window must never wait for the monitor. In every run with the fake
headset, each frame's calls must come in their order, and none that creates or ends something beside another, which it
checks as a runtime does. The session is on a queue of the mod's own and the frames are handed over on a thread of their
own, but in `samecam` and `late`, with the setting off, where both must be the game's. The `smooth` run also has all of
the eye on the monitor (Spectator View's Full View), copied into an image of another shape, which must hold the whole
eye and black beside it (`fake_game_smooth_monitor.png`). The runs with the fake headset write what the left eye saw to
`build/tests/Release/fake_game_vr.png`, `fake_game_smooth.png`, `fake_game_taa.png`, `fake_game_dlaa.png`,
`fake_game_dlss.png`, `fake_game_fsr.png`, `fake_game_vrmenu.png`, `fake_game_vrperf.png`, `fake_game_vrclock.png`,
`fake_game_vrwait.png`, `fake_game_vradvice.png`, `fake_game_pair.png`, `fake_game_samecam.png`, `fake_game_onerun.png`,
`fake_game_vrcap.png`, `fake_game_late.png`, `fake_game_lost.png`, `fake_game_switch.png`, `fake_game_canted.png`,
`fake_game_cantedrun.png`, `fake_game_mirrorpair.png`, `fake_game_mirrorrun.png`, `fake_game_streamer.png`,
`fake_game_streamerrun.png`, `fake_game_streamersmaa.png` and `fake_game_streamertaa.png`, the last four beside what the
monitor showed, `fake_game_streamer_monitor.png`... (and `fake_game_taa_parked.png`, `fake_game_dlaa_parked.png`,
`fake_game_dlss_parked.png` and `fake_game_fsr_parked.png`, before the camera moves, and `fake_game_taa_slid.png`, while
the wall moves on its own), to look at. The DLAA and DLSS runs need an NVIDIA RTX graphics card: elsewhere, as on CI,
they check that the eyes are as the game drew them and count as skipped; the FSR run runs FSR 3.1 on most graphics cards
and is skipped the same way where it cannot (CI's software card); the TAA run runs everywhere; `gpulost` is skipped
where Direct3D 12 cannot take the card away. CI runs the fake headset's runs in a step of their own, as its
administrator's OpenXR loader takes the runtime from the registry only: they have the label `fake_headset`, which
`CMakeLists.txt` gives each run that uses it. For a look at the mod's pictures and its cost at a real headset's size, by
hand, in `build/tests/Release`, with the environment of the test (`ctest -V` shows it): `DTVR_FAKE_EYE=2848x3168` gives
the fake headset eyes of that size (the pictures are then written and not checked), `DTVR_FAKE_DEBUG=1` the mod's debug
setting, which writes the time of each part of each frame, on the processor and on the graphics card, to
`mod/DirtTownAugmented-frames.csv`, and `DTVR_FAKE_DLSS=balanced` or `performance` gives the DLSS run that DLSS in the
place of Quality. Three more imitate what the real game and SteamVR do to the time of a frame: `DTVR_FAKE_GRAINS=1` has
the fake game send work to the graphics card first in each frame and wait for it, as the game does for its loose dirt
(in the runs with clods of dirt), and prints the waits; `DTVR_FAKE_HOLD_US=3000` has the fake headset hold the session's
queue for that many microseconds after each frame, as SteamVR does; `DTVR_FAKE_HANGS=250` has it never come back from
the hand-over of that frame, for what the mod does then. And three are for the real game with the fake headset, to
measure what the mod adds to a frame: `DTVR_FAKE_FREE=1` never waits for a display, `DTVR_FAKE_INDEX=1` gives the eyes
the edges of a Valve Index's, and `DTVR_FAKE_WOBBLE=45` turns the head 45 degrees to each side every 6 seconds, and 15
up and down every 4, after 20 seconds of keeping still. `DTVR_FAKE_LOOK=<a file>` writes both eyes' pictures there when
another program sets the event `DtvrFakeHeadsetLook`.

`python tools/bench.py` does that for every choice of the smoothing, three runs each, with the graphics card's clock
held still (Windows' developer mode), and writes each part's median to `build/tests/Release/bench.md`: the medians
repeat to a few thousandths of a millisecond, so the cost of a change can be told before and after it.
`docs/performance.md` has the cost model of every part of the mod, the last bench, what cannot be measured and how to
profile the real game. A change to what runs in a frame is benched, and the document's numbers are kept true.
`python tools/smoke_test.py build/Release/mod` calls the mod's entry point the way the game does (CI runs it), and
`python tools/run_game.py` starts the game with the mod from the build folder, for a test in the game.
The fake game and the smoke test load their own copies of the mod, so they never overwrite the log or the settings of
your last game in `build/Release/mod`.
`tools/installer_test.py` tests the installer silently: its pages, the question it asks at uninstall and Windows
SmartScreen's warning are tested by hand only.

CI cannot run the game or a headset. When a change touches what players see or feel, say plainly that it was not tested
in a headset, list what should be tested in the game, and never claim behaviour is unchanged on the strength of a
build.

## Source layout

| Folder | What |
| --- | --- |
| `src/mod` | the mod DLL |
| `src/stereo` | the game in the headset: its renderer once for each eye |
| `src/gamedata` | the game's own settings, changed as the game reads them |
| `src/xr` | the headset: the OpenXR session and its frames |
| `src/ui` | the game's interface and the mouse cursor in the headset |
| `src/common` | pure code shared by the mod, the launcher and the tests: headers, no platform calls |
| `src/advice` | the measuring of a VR session for the recommendations |
| `src/joysticks` | the buttons of joysticks, read for the mod and for the launcher |
| `src/steam` | where Steam is, and SteamVR's settings, only read |
| `src/launcher` | the launcher: finds the game, checks that everything is ready, starts the game with the mod |
| `src/settings_ui` | the settings' tabs, drawn by the launcher and by the mod's in-game menu, with Dear ImGui |
| `lang` | the launcher's text, one file per language: `lang/en.txt` is the English wording and the model for a translation |
| `tests` | unit tests: every `tests/*.cpp` goes into `dtvr_tests` |
| `tools` | the lint, the repository checks, the hooks, the installer's build and test |
| `installer` | the Windows installer's script, for Inno Setup 6, built from the release layout |
| `docs` | the README's pictures (`docs/images/`), the architecture (`docs/architecture.md`), what the mod reads in the game's memory (`docs/game-memory.md`), what each part of the mod costs and how to measure it (`docs/performance.md`) |

Each feature is a module: a folder under `src` with a small public header, its state private, its files one concern
each, every source file listed in `CMakeLists.txt`. Code shared by the mod and the launcher goes in a common folder of
headers.

## Documentation

Documentation is part of the change, in the same commit: `docs/architecture.md` for a new, moved or deleted source file
and for how a part works, `README.md` for everything a player can see, this file when a rule or a tool changes,
`CONTRIBUTING.md` when what it says of them changes (it is the contributors' short version of this file and links here
for the rest). Drift is fixed when it is found, even outside the task, and said so.

The README is the project's page on GitHub, for players in VR and on the desktop: the pitch, the badges and the download
link, the features in short, the screenshots, how to install and play, then the reference in collapsible `<details>`
blocks, and at the very end the licences and the credits. Its pictures live in `docs/images/`, a few hundred
kilobytes each at most:

- **The interface** (`ui_launcher.png`, `ui_comfort.png`, `ui_camera.png`, `ui_graphics.png`, `ui_controls.png`,
  `ui_quality.png`): a settings tab beside a title and short lines, over a game picture. When the look or the words
  change, build, run `ctest`, then `python tools/readme_images.py`, which draws them from the tests' `page_*.png` with
  Microsoft Edge, and commit the new ones.
- **Game pictures** (`header.jpg`, `vr.jpg`, `first_person.jpg`, `anti_aliasing.jpg`, `mirrors.jpg`) are added by
  hand: a JPEG or PNG in `docs/images/`, at most some 1920 pixels wide and a few hundred kilobytes.
  `tools/check_repo.py` fails when the README shows a picture that is not there.
- **The Windows warning** (`windows_warning.png`), a screenshot of SmartScreen's message after a click on More info, is
  added by hand too.

## Dead code

Code that is no longer used or reachable is deleted, not commented out (git keeps the history). When a feature or
setting is removed, all of it goes: code, settings, menu rows, launcher options, documentation.

## Coding practices

C++20, MSVC, Win32. The mod runs inside someone else's game, on its render thread, every frame: robustness and
predictability matter more than cleverness.

- **One responsibility per file and per function.** Functions stay under 80 lines and a cognitive complexity of 25
  (enforced). Files have no size limit, but a long file usually mixes concerns: split it by concern.
- **Narrow interfaces, no mutable globals.** A module keeps its state private and exposes functions.
- **Pure logic apart from side effects.** Maths, parsing and decisions go in functions without I/O, logging or graphics
  calls, with unit tests that need no game or headset.
- **Units and frames are stated** for every vector or matrix that crosses a function boundary: space, direction,
  storage order, units.
- **Named constants** with their unit and where the value came from. No assumed frame rate: headsets run at 72 to
  144 Hz.
- **Types say what they mean:** `const` wherever possible, named casts, explicit comparisons, every variable
  initialised, one declaration per line, `std::size_t` for sizes.
- **Checked input:** numbers from files, the network or the user are parsed with checks, never `atoi` or `sscanf`.
- **RAII:** no raw `new` or `delete`; COM objects, handles and SDL objects are released on every path.
- **Never take the game down:** check every SDL, D3D12, OpenXR and Win32 result; on failure log once and turn the
  feature off. No exceptions, no asserts that fire in release builds.
- **Per-frame code stays cheap** (no allocation, file I/O or unbounded logging), and logging is rate-limited.
- **Performance first:** in VR a late frame is felt at once, and the other VR mods for
  this game perform very well. Every change is chosen by its cost per frame first, and says it (CPU and GPU) in its
  commit message and, where it matters, in `docs/architecture.md`. Read what the mod needs from the game's memory
  rather than working it out from what the game draws; do not touch the frame buffer (no depth reads, no passes over
  the picture) unless that is the feature; nothing runs each frame that can run once or only on a change; an optional
  feature that is off costs nothing (no passes, no hooks installed). The game's renderer runs at most twice a frame,
  but for the Streamer View, a third run the player chooses and is told the cost of.
- **Threads:** a comment says which thread a function runs on; never block the game thread; shared data through a lock
  or `std::atomic`.

## Code style

- Formatting is `.clang-format`, applied automatically.
- Names: `k` prefix for constants, `camelCase` functions and variables, `PascalCase` types. Single letters only for
  loop counters and maths coordinates (`i`, `j`, `k`, `n`, `x`, `y`, `z`, `w`).
- Comments say why, in plain English, with the measurements behind a choice.

## Branches and releases

Continuous integration and delivery:

- Each increment is developed on its own branch and reaches `main` as one squashed commit, through a pull request that
  the maintainer reviews and merges once CI passes.
- CI runs on every push to the branch.
- **Merging is releasing**, while releases are switched on (the repository variable `DTVR_RELEASES` set to `on`).
  `.github/workflows/release.yml` runs every check again, builds with the new version, tags the merge commit `vX.Y.Z`
  and publishes a GitHub release with the installer (`dirt-town-augmented-setup-vX.Y.Z.exe`) and the zip
  (`dirt-town-augmented-vX.Y.Z.zip`). Releases are immutable: a published one's files cannot be changed, so a bad
  release is fixed by a new version.
  Before publishing, `tools/virus_scan.py` has VirusTotal scan the files: the results go into the release notes, and
  into the release's `virus-scan.json`, which the README's badge reads. A scan that fails or flags a file never stops
  the release. Its key is the secret `VT_API_KEY` of the environment `virustotal`; without it the files are marked "not
  scanned".
  While the repository variable `DTVR_NEXUS` is `on`, it then uploads the version without the updater
  (`dirt-town-augmented-nexus-vX.Y.Z.zip`) to Nexus Mods, but for a pre-release.
  `tools/release_plan.py` picks the version: the last release plus a minor bump, or as the pull request's label says:
  `release:patch`, `release:major`, or `release:skip` for a merge that should not be released.
- **Secrets stay out of reach of a pull request.** No workflow uses `pull_request_target`; a secret is kept in an
  environment that only `main` can use, never in the repository's own secrets; every action is pinned to a commit, with
  its version in a comment, which Dependabot proposes to update (`.github/dependabot.yml`). Read what a pull request
  changes in `.github`, `CMakeLists.txt` and `tools` before its branch is pushed to this repository: from there it runs
  as ours.
- A merge pushed without a pull request is released by hand: Actions > Release > Run workflow on `main`, with the bump,
  whether it is a pre-release (a beta), and the commit whose message is the notes.
- **The pull request's title and description are the release notes**, so they are written for players: what changed
  for them, in plain words. The GitHub releases page is the changelog.
- Squash merge, so `main` has one commit per increment.

On the branch:

- One concern per commit, with a message that says what changed and why; refactors apart from behaviour changes.
- No co-author trailers or "generated with" lines in commits, pull requests or files: whoever sends a change is its
  author (`CONTRIBUTING.md`).
- Push branches freely, so CI runs on them. Only the maintainer merges into `main` or pushes to it.
