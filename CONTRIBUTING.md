# Contributing to Dirt Town Augmented

Thank you for helping. Bug reports, translations and pull requests are all welcome. This page says how to send each;
the full rules for changing the code are in [AGENTS.md](AGENTS.md), which every change follows, whoever or whatever
writes it.

## Reporting a bug

1. In the launcher, tick **Verbose Logging**.
2. Play until the problem happens, then press **Save Bug Report** beside it. It writes
   `DirtTownAugmented-report.txt` beside the launcher: the mod's log, your versions of Windows and the game, your
   graphics card and your VR software, without your user folder's name. Read it before you send it.
3. [Open an issue](https://github.com/patrix87/dirt-town-augmented/issues) with what you did, what you saw, what you
   expected, in VR or on the desktop, and the report attached.

## Translating

The launcher and the settings menu in the game take their words from one file per language, in `lang`:
[`lang/en.txt`](lang/en.txt) is the English wording and the model for every translation.

- **A new language:** copy `lang/en.txt` (in a release, `mod/lang/en.txt`) to a file named after the language's code,
  such as `it.txt`, and change the words after each `=`. Keep the words in braces, such as `{key}`, which the launcher
  fills in, anywhere in the line. A line that is missing is shown in English. The language shows up in the launcher's
  list at once.
- **A correction:** change the line in that language's file.
- **Check it fits:** the tests draw the launcher and the menu in each language (below), and fail when a tab does not fit
  in the window; look at the pictures in `build/tests/Release`.

Send it as a pull request, or attach the file to an issue. `python tools/lint.py` checks that every translation has
every text of `lang/en.txt` and keeps its words in braces.

## Changing the code

### What you need

A 64-bit Windows 10 or 11 PC, and an internet connection for the first configure (below). Install:

- **Git**, from [git-scm.com](https://git-scm.com/download/win) or with `winget install --id Git.Git`.
- **Visual Studio 2022 or newer**, the free Community edition or the Build Tools (with winget:
  `Microsoft.VisualStudio.2022.Community` or `Microsoft.VisualStudio.2022.BuildTools`; for 2026,
  `Microsoft.VisualStudio.Community` or `Microsoft.VisualStudio.BuildTools`). In the Visual Studio Installer, tick the
  workload **Desktop development with C++**. Its default components are the ones needed; keep these three ticked:
  - **MSVC C++ x64/x86 build tools**: the compiler, and MASM (`ml64.exe`), which builds `src/stereo/call_thunks.asm`;
  - a **Windows 11 SDK**: Direct3D 12, DXGI and the rest of Windows;
  - **C++ CMake tools for Windows**: a CMake and Ninja; the lint's clang-tidy step needs Ninja.
- **CMake 3.25 or newer**, and 4.2 or newer with Visual Studio 2026, which older ones do not know. The one in Visual
  Studio's C++ CMake tools is new enough: it is on the PATH in the **x64 Native Tools Command Prompt for VS** (in the
  Start menu, in the Visual Studio folder), after any CMake installed on its own (`winget install --id Kitware.CMake`),
  which comes first. `cmake --version` says which one runs.
- **Python 3.12** (what CI uses), from [python.org](https://www.python.org/downloads/), with **Add python.exe to PATH**
  ticked. Building and `ctest` do not need it; the lint, the pre-commit hook, the smoke test, `tools/run_game.py` and
  `tools/bench.py` do.

To try the mod in the game, Dirt Town from Steam too, and for VR a PC VR headset with an OpenXR runtime, as for players
([README.md](README.md)).

### Get the code and set up once

```text
git clone https://github.com/patrix87/dirt-town-augmented.git
cd dirt-town-augmented
python -m pip install -r tools/requirements-lint.txt   # the pinned lint tools, clang-format and clang-tidy included
git config core.hooksPath tools/hooks                  # the pre-commit hook: formatting, Markdown, repository checks
```

The lint tools all come from pip: LLVM need not be installed. Pyright, a Node.js program, downloads Node.js on its first
run if it is not installed. The pre-commit hook runs the lint without clang-tidy (`python tools/lint.py --only
checks,format,docs,python,ci`) before every commit.

### Build, test and lint

In the x64 Native Tools Command Prompt, or any terminal where `cmake --version` answers, in the `dirt-town-augmented`
folder:

```text
cmake -S . -B build -A x64 -DDTVR_WARNINGS_AS_ERRORS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
python tools/smoke_test.py build/Release/mod   # calls the mod's entry point as the game does, as CI does
python tools/lint.py         # must pass before every commit
python tools/lint.py --fix   # formats every C++ and Python file first
```

**The first configure downloads** about 140 MB, each file checked by its SHA-256 hash in `CMakeLists.txt`: SDL 3.4.16
(17 MB), Dear ImGui, the OpenXR SDK and MinHook (4 MB together), SMAA's tables and shader (1 MB), NVIDIA's DLSS SDK
files (63 MB) and AMD's FSR SDK files (58 MB). They are kept in the build folder (`build/_deps` for the first four,
`build/smaa`, `build/dlss` and `build/fsr` for the others), so a later configure of the same folder does not download
them again; a new build folder downloads its own.

**What the build makes,** in `build/Release`:

- `Dirt Town Augmented.exe`, the launcher, with `SDL3.dll` beside it;
- `mod/DirtTownAugmented.dll`, the mod, with `SDL3.dll`, NVIDIA's `nvngx_dlss.dll`, AMD's
  `amd_fidelityfx_loader_dx12.dll` and `amd_fidelityfx_upscaler_dx12.dll`, and the languages in `mod/lang`.

`cmake --install build --config Release --prefix dist/dirt-town-augmented` gives the release layout in
`dist/dirt-town-augmented`: the launcher, `mod`, `licenses`, `README.md` and `LICENSE`. It is what players get: the
release workflow zips that folder, and builds the installer from it (below).

**What `ctest` runs:** the unit tests; the launcher drawn into pictures, each tab in each language, in
`build/tests/Release` (it fails when a tab does not fit in the window); and a fake game that loads the mod as Dirt Town
does, flat and with a fake headset, with each choice of smoothing and with the settings menu, without the game, a
headset or SteamVR. The DLAA and DLSS runs need an NVIDIA RTX graphics card, and the FSR run a graphics card that runs
FSR 3.1 (most do); elsewhere they count as skipped, not failed. [AGENTS.md](AGENTS.md), "Testing limits", lists the
pictures they write and how to run them at a real headset's size.

**The first lint** configures a second build, `build-lint`, with Ninja, for clang-tidy's compile commands: it downloads
the same files again. From a terminal without Visual Studio's tools, it loads them by itself (Visual Studio's
`vcvars64.bat`).

### Build the installer

The Windows installer, `dirt-town-augmented-setup-vX.Y.Z.exe`, is built by
[Inno Setup 6](https://jrsoftware.org/isinfo.php) from the release layout, with the script `installer/setup.iss`. Once,
install Inno Setup (for you alone, no administrator rights needed):
`winget install --id JRSoftware.InnoSetup -e --scope user`. Then, after building the Release build:

```text
python tools/build_installer.py   # dist/dirt-town-augmented-setup-v0.0.0.exe, from build/
python tools/installer_test.py dist/dirt-town-augmented-setup-v0.0.0.exe --layout build/installer/layout
```

- `tools/build_installer.py` installs the release layout afresh from the build (`cmake --install`, into
  `build/installer/layout`) and has Inno Setup build the installer from it. The product's name, version, publisher and
  address come from the build's `generated/dtvr_product.iss`, which CMake writes from `CMakeLists.txt`
  (`DTVR_PRODUCT_NAME`, the one place the name players see is set). `--build build-alt` takes another build folder,
  `--output` another folder for the installer, `--iscc` an Inno Setup it does not find by itself.
- `tools/installer_test.py` tests it as a player uses it, silently, in a temporary folder: an older version, which it
  builds with files the newer one no longer ships, updated over the settings, log and report the mod and the launcher
  write (they are kept, the dropped files are gone; every file where the zip has it, the shortcuts, the entry in
  Installed apps; the smoke test on the installed mod), uninstalled (they are kept, the rest is gone), and uninstalled
  with `/REMOVESETTINGS` (nothing is left). It finds Inno Setup and the build as `tools/build_installer.py` does
  (`--build`, `--iscc`). It refuses to run where the mod is
  installed already, as it would take over that install's entry in Installed apps. While it runs, a **Dirt Town
  Augmented** shortcut is in your Start menu and on your desktop; they go with the test's install.

CI builds and tests the installer on every push (the `dirt-town-augmented-setup-...` artifact of a run), and a release
attaches it beside the zip. Neither is signed: Windows SmartScreen warns about both until a player clicks **Run anyway**
([README.md](README.md), "Windows and antivirus warnings").

### Try it in the game

With Steam running and Dirt Town installed through it:

- `python tools/run_game.py` starts the game with the mod from `build/Release/mod`. It looks for the game in
  `C:\Program Files (x86)\Steam\steamapps\common\Dirt Town`; for another Steam library, give its folder:
  `python tools/run_game.py --game "D:/SteamLibrary/steamapps/common/Dirt Town"`. `--mod` takes another build's `mod`
  folder. The mod writes its log, `DirtTownAugmented.log`, beside its DLL.
- Or open `build/Release/Dirt Town Augmented.exe`, the launcher, as a player does: it finds the game in Steam's
  libraries and starts it with the mod in `build/Release/mod`.

Close the game and the launcher before building again: they hold the files the build writes (below).

### On Linux: the unit tests

The mod and the launcher are Windows only. On Linux, the pure code and its unit tests build with GCC, as CI does on
Ubuntu, without downloading anything. With Git, GCC and CMake 3.25 or newer (Ubuntu 24.04:
`sudo apt install git build-essential cmake`):

```text
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DDTVR_WARNINGS_AS_ERRORS=ON
cmake --build build --parallel
ctest --test-dir build --output-on-failure
```

### When something goes wrong

- **`LNK1104: cannot open file`** on `DirtTownAugmented.dll` or `Dirt Town Augmented.exe`: the game or the launcher is
  running from `build/Release` and holds the file. Close it, or build into another folder, which git ignores and which
  downloads its own copies: `cmake -S . -B build-alt -A x64 -DDTVR_WARNINGS_AS_ERRORS=ON`, then
  `cmake --build build-alt --config Release --parallel`.
- **A download fails, or a hash does not match:** the configure needs `github.com` and `raw.githubusercontent.com`.
  Check the connection (and a proxy), then configure again: a file in `build/smaa`, `build/dlss` or `build/fsr` that
  does not match is downloaded again. If one in `build/_deps` keeps failing, delete `build/_deps` and configure again.
  A hash that still does not match means the file on the server is not the one the project was made with: open an
  issue, and never change the hash to get past it.
- **`CMake 3.25 or higher is required`**, or a configure that cannot find Visual Studio 2026: the CMake that runs is too
  old. Update it, or uninstall it so that Visual Studio's own runs in the x64 Native Tools Command Prompt.
- **`lint: clang-format not found`** (or clang-tidy, or actionlint): the lint looks for its tools on the PATH, in the
  `Scripts` folders of the Python it runs with (pip's own and the one `pip install --user` uses) and in
  `C:\Program Files\LLVM\bin`. Install them with the same Python that runs the lint:
  `python -m pip install -r tools/requirements-lint.txt`.
- **`lint: configuring build-lint failed`**: the output above it is CMake's. Most often Ninja is missing: add **C++
  CMake tools for Windows** in the Visual Studio Installer.
- **The fake headset's runs fail in a terminal run as administrator:** there the OpenXR loader ignores the fake headset
  and takes the PC's own VR runtime (CI, which runs as administrator, sets it in the registry instead). Run `ctest` from
  a terminal that is not elevated.

### The rules

The short version; [AGENTS.md](AGENTS.md) has them all, with the coding practices and the code style.

- **The lint and CI pass.** `python tools/lint.py` passes before every commit, and CI passes on the branch: a build
  with warnings as errors, the unit tests and the lint. Nothing is done until both pass.
- **No lint debt, no disabled checks.** Any finding fails. A check is never turned off to get a change through; a false
  positive is silenced on its own line, with the reason.
- **One concern per commit,** with a message that says what changed and why. Refactors apart from behaviour changes.
- **Performance first.** The mod runs inside the game, on its render thread, every frame, and in VR a late frame is
  felt at once. A change to what runs in a frame states its cost on the processor and the graphics card in its commit
  message, and is benched with `python tools/bench.py` (see [docs/performance.md](docs/performance.md)). An optional
  feature that is off costs nothing.
- **Documentation in the same change:** [README.md](README.md) for everything a player can see,
  [docs/architecture.md](docs/architecture.md) for a new, moved or deleted source file and for how a part works,
  [AGENTS.md](AGENTS.md) when a rule or a tool changes.
- **Say what was not tested.** CI cannot run the game or a headset. When a change touches what players see or feel,
  say plainly in the pull request what was and was not tested in the game and in a headset.

### Pull requests

- Open the pull request against `main`. The maintainer reviews it and merges it once CI passes.
- It is squash merged: `main` has one commit per change.
- **Merging is releasing.** The pull request's title and description become the release notes, so write them for
  players: what changed for them, in plain words.

### AI coding tools

You may use AI coding tools. Commits and pull requests carry no AI attribution: no co-author trailers, no "generated
with" lines, no mention of a tool as an author. You are the author of what you send, and it follows the same rules as
any other change.
