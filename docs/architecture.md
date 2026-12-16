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
- **Headset** (connected, not drawn yet): when the game creates its SDL GPU device, the mod takes the Direct3D 12 queue
  out of it and starts an OpenXR session on it. SDL has no public way to the queue; the mod ships one SDL build, pinned
  by its hash, so two offsets into its private structures are safe (`src/mod/game_gpu.cpp`). Each time the game asks
  for its next window image, the headset gets a frame, in the headset's rhythm. Without a runtime, a headset or after
  an error, the log says so and the game goes on, flat. Resolution comes from the runtime.
- **Rendering and game state:** hooks into the game's own functions, found at runtime by what they do rather than by
  fixed addresses, so a game update does not silently break them.
- **Launcher:** finds the game in Steam's libraries and starts it with `SDL3_DYNAMIC_API` naming the mod in the
  launcher's own folder. Nothing is written to the game folder. Its logic is portable and unit tested; the registry,
  the process start and the window are platform code.

## Source map

| Path | What |
| --- | --- |
| `src/mod/dllmain.cpp` | the DLL entry point; starts nothing (Windows calls it under the loader lock) |
| `src/mod/sdl_entry.cpp` | `SDL_DYNAPI_entry`: where the game loads the mod; starts the log, has the real SDL fill the table |
| `src/mod/real_sdl.h`, `src/mod/real_sdl.cpp` | loading the real SDL and its two functions the mod needs |
| `src/mod/log.h`, `src/mod/log.cpp` | the log file, `DirtTownVR.log`: timestamped, flushed per line, any thread |
| `src/mod/module_paths.h`, `src/mod/module_paths.cpp` | where the mod and the game are on disk |
| `src/mod/sdl_table.h` | the game's table of SDL functions, and replacing functions in it |
| `src/mod/sdl_hooks.h`, `src/mod/sdl_hooks.cpp` | the SDL functions the mod replaces: the headset starts, draws and stops with the game |
| `src/mod/game_gpu.h`, `src/mod/game_gpu.cpp` | the Direct3D 12 queue inside the game's SDL GPU device |
| `src/xr/openxr_d3d12.h` | OpenXR's headers for Direct3D 12, and owning handles for its objects |
| `src/xr/headset.h`, `src/xr/headset.cpp` | the OpenXR session on the game's queue: connecting, following its state, ending |
| `src/xr/headset_frame.cpp` | the headset's frames, and the head's pose in the log |
| `src/common/head_angles.h` | where a head looks, as yaw, pitch and roll in degrees (unit tested) |
| `src/common/log_line.h` | the text of one log line (unit tested) |
| `src/common/sdl_version.h` | SDL's packed version number as text (unit tested) |
| `src/common/utf8.h` | file paths to and from UTF-8 text |
| `src/launcher/key_values.h`, `src/launcher/key_values.cpp` | parser of Valve's KeyValues format, Steam's file format |
| `src/launcher/steam_library.h`, `src/launcher/steam_library.cpp` | finding a game in Steam's libraries |
| `src/launcher/game_start.h`, `src/launcher/game_start.cpp` | how the game is started with the mod: executable, folder, environment |
| `src/launcher/windows_steam.h`, `src/launcher/windows_steam.cpp` | Windows: Steam's registry keys, starting the game's process |
| `src/launcher/launcher_status.h`, `src/launcher/launcher_status.cpp` | what the launcher knows before starting, and the checklist the player sees (unit tested) |
| `src/launcher/launcher_view.h`, `src/launcher/launcher_view.cpp` | the launcher's look: title, checklist, error text and start button, with Dear ImGui |
| `src/launcher/launcher_window.h`, `src/launcher/launcher_window.cpp` | opening, drawing and closing the launcher's window, with SDL 3 |
| `src/launcher/main.cpp` | the launcher's entry point: keeps the checklist current and starts the game with the mod |
| `tests/common_test.cpp` | the unit tests of `src/common` |
| `tests/launcher_test.cpp` | the unit tests of the launcher's portable code |
| `tests/launcher_preview/launcher_preview.cpp` | draws the launcher's view into PNG files without a window, to look at it and as a test |
| `tests/test.h` | the unit test harness: `TEST(name)`, `CHECK`, `CHECK_NEAR` |
| `tests/test_main.cpp` | runs every test and reports each one |
| `tools/lint.py` | the lint: repository checks, formatting, Markdown, Python (with its unit tests), workflows, clang-tidy |
| `tools/check_repo.py` | repository checks: CMake lists, file headers, documentation drift, text hygiene |
| `tests/fake_game/fake_game.cpp` | a stand-in for the game that loads the mod as the game does; run by ctest without a headset |
| `tools/smoke_test.py` | calls the built mod's entry point as the game does, without the game; run by CI |
| `tools/run_game.py` | starts Dirt Town with the mod from a build folder, for testing in the game |
| `tools/release_plan.py` | whether a merge into `main` is released, its version and notes (`tools/test_release_plan.py`) |
| `tools/hooks/` | the git pre-commit hook and the Claude Code format hook |
| `.github/workflows/build.yml` | CI: Windows build and tests, Linux tests, lint; also run by the release |
| `.github/workflows/release.yml` | continuous delivery: every merged pull request is tagged and released |
