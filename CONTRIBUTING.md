# Contributing to Dirt Town VR

Thank you for helping. Bug reports, translations and pull requests are all welcome. This page says how to send each;
the full rules for changing the code are in [AGENTS.md](AGENTS.md), which every change follows, whoever or whatever
writes it.

## Reporting a bug

1. In the launcher, tick **Verbose Logging (for bug reports)**.
2. Play until the problem happens, then press **Save Bug Report** in the launcher. It writes `DirtTownVR-report.txt`
   beside the launcher: the mod's log, your versions of Windows and the game, your graphics card and your VR software,
   without your user folder's name. Read it before you send it.
3. [Open an issue](https://github.com/patrix87/dirt-town-vr/issues) with what you did, what you saw, what you expected,
   in VR or on the desktop, and the report attached.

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

### Set up once

Windows with Visual Studio 2022 or newer (MSVC), CMake 3.25 or newer and Python 3.12. The unit tests also build on Linux
with GCC.

```text
python -m pip install -r tools/requirements-lint.txt   # the pinned lint tools
git config core.hooksPath tools/hooks                  # the pre-commit hook: formatting, Markdown, repository checks
```

### Build, test and lint

```text
cmake -S . -B build -A x64 -DDTVR_WARNINGS_AS_ERRORS=ON
cmake --build build --config Release --parallel
ctest --test-dir build -C Release --output-on-failure
python tools/lint.py         # must pass before every commit
python tools/lint.py --fix   # formats every C++ and Python file first
```

`python tools/run_game.py` starts the game with the mod from the build folder, to try a change in the game.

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
