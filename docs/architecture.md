# Architecture

How the mod works and where its code is. It grows with the code: every source file is in the source map below
(`tools/check_repo.py` fails otherwise).

## Overview

The mod is a Windows DLL, `DirtTownVR.dll`; under Linux it runs inside the game through Proton. The plan, refined as
each part is built:

- **Loading:** the game links SDL3 with SDL's dynamic API, so the `SDL3_DYNAMIC_API` environment variable can name our
  DLL. It loads the real SDL and passes most calls through. The game files are never changed.
- **Headset:** OpenXR on the game's Direct3D 12 device; per-eye resolution from the runtime.
- **Rendering and game state:** hooks into the game's own functions, found at runtime by what they do rather than by
  fixed addresses, so a game update does not silently break them.
- **Launcher:** finds the game, installs the mod and starts the game with the environment set.

## Source map

| Path | What |
| --- | --- |
| `src/mod/dllmain.cpp` | the DLL entry point; starts nothing (Windows calls it under the loader lock) |
| `tests/test.h` | the unit test harness: `TEST(name)`, `CHECK`, `CHECK_NEAR` |
| `tests/test_main.cpp` | runs every test and reports each one |
| `tools/lint.py` | the lint: repository checks, formatting, Markdown, Python (with its unit tests), workflows, clang-tidy |
| `tools/check_repo.py` | repository checks: CMake lists, file headers, documentation drift, text hygiene |
| `tools/release_plan.py` | whether a merge into `main` is released, its version and notes (`tools/test_release_plan.py`) |
| `tools/hooks/` | the git pre-commit hook and the Claude Code format hook |
| `.github/workflows/build.yml` | CI: Windows build and tests, Linux tests, lint; also run by the release |
| `.github/workflows/release.yml` | continuous delivery: every merged pull request is tagged and released |
