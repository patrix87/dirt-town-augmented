# Architecture

How the mod works and where its code is. It grows with the code: every source file is in the source map below
(`tools/check_repo.py` fails otherwise).

## Overview

The mod is a Windows DLL, `DirtTownVR.dll`; under Linux it runs inside the game through Proton. The plan, refined as
each part is built:

- **Loading** (built): the game links SDL 3 into `dirttown.exe` with SDL's dynamic API on. When the `SDL3_DYNAMIC_API`
  environment variable names our DLL, the game's first SDL call loads it and calls its `SDL_DYNAPI_entry` to fill the
  game's table of SDL functions. The mod has the real SDL (SDL's official `SDL3.dll`, beside the mod) fill it, and
  writes `DirtTownVR.log`. If anything fails, the entry says so and SDL falls back to the copy inside the game: the game
  runs without the mod. The game files are never changed. Later items replace some table entries to see and change
  what the game does.
- **Headset:** OpenXR on the game's Direct3D 12 device; per-eye resolution from the runtime.
- **Rendering and game state:** hooks into the game's own functions, found at runtime by what they do rather than by
  fixed addresses, so a game update does not silently break them.
- **Launcher:** finds the game, installs the mod and starts the game with the environment set.

## Source map

| Path | What |
| --- | --- |
| `src/mod/dllmain.cpp` | the DLL entry point; starts nothing (Windows calls it under the loader lock) |
| `src/mod/sdl_entry.cpp` | `SDL_DYNAPI_entry`: where the game loads the mod; starts the log, has the real SDL fill the table |
| `src/mod/real_sdl.h`, `src/mod/real_sdl.cpp` | loading the real SDL and its two functions the mod needs |
| `src/mod/log.h`, `src/mod/log.cpp` | the log file, `DirtTownVR.log`: timestamped, flushed per line, any thread |
| `src/mod/module_paths.h`, `src/mod/module_paths.cpp` | where the mod and the game are on disk |
| `src/common/log_line.h` | the text of one log line (unit tested) |
| `src/common/sdl_version.h` | SDL's packed version number as text (unit tested) |
| `tests/common_test.cpp` | the unit tests of `src/common` |
| `tests/test.h` | the unit test harness: `TEST(name)`, `CHECK`, `CHECK_NEAR` |
| `tests/test_main.cpp` | runs every test and reports each one |
| `tools/lint.py` | the lint: repository checks, formatting, Markdown, Python (with its unit tests), workflows, clang-tidy |
| `tools/check_repo.py` | repository checks: CMake lists, file headers, documentation drift, text hygiene |
| `tools/smoke_test.py` | calls the built mod's entry point as the game does, without the game; run by CI |
| `tools/run_game.py` | starts Dirt Town with the mod from a build folder, for testing in the game |
| `tools/release_plan.py` | whether a merge into `main` is released, its version and notes (`tools/test_release_plan.py`) |
| `tools/hooks/` | the git pre-commit hook and the Claude Code format hook |
| `.github/workflows/build.yml` | CI: Windows build and tests, Linux tests, lint; also run by the release |
| `.github/workflows/release.yml` | continuous delivery: every merged pull request is tagged and released |
