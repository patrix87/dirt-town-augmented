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
- **Headset:** when the game creates its SDL GPU device, the mod takes the Direct3D 12 queue out of it and starts an
  OpenXR session on it. SDL has no public way to the queue or to a texture's resource; the mod ships one SDL build,
  pinned by its hash, so a few offsets into its private structures are safe (`src/mod/game_gpu.cpp`). Without a runtime,
  a headset or after an error, the log says so and the game goes on, flat.
- **Stereo view:** the game draws its scene with one function, which takes a camera. The mod calls it once for each eye,
  with the eye's camera. The game then also leaves out only what that eye cannot see.
  1. *Finding the function* (`src/stereo/renderer_finder.cpp`): no addresses and no fingerprints of the game's code,
     which change with every game update. When the game uploads its view to the graphics card, the functions on the call
     stack are the candidates; they are watched for 60 frames, and the outermost one that gets a camera as its fourth
     argument is the renderer.
  2. *The eye's view:* the game's camera has no roll and even edges; an eye has a roll and uneven ones. So the camera
     gets the eye's place, direction and a field of view that covers it, and the matrices the game makes of it are
     replaced by the eye's exact ones wherever they go to a shader, in SDL's calls for shader constants. So are the
     products of the view-projection and an object's place, which the game draws single objects with: they keep the
     projection's relation between depth and distance, which tells them from other matrices.
     The width of the game's outlines, in pixels, is in the same constants. It is made smaller by as much as things are
     smaller in the eye's wide view; otherwise outlines stand beside thin things, such as poles, instead of around them.
  3. *The picture:* the last 8-bit image the renderer drew into is copied for each eye, with SDL's own functions, in the
     game's commands. Once the game has submitted them, both are copied into the images of the OpenXR runtime.
  4. *The size:* the game sets the size of its scene with another function, which the renderer's caller calls just before
     it, every frame. It is found like the renderer: the functions called there are watched for 30 frames, and the one
     given the same renderer and a size of the window's shape is it. The mod then gives it the size the OpenXR runtime
     asks for, which has the runtime's own resolution setting in it. The window, its menus and its mouse keep theirs.

  The headset sets the rhythm: each frame begins, and waits, where the game asks for its window image or draws the scene,
  whichever comes first. The window shows the left eye, stretched.
- **The camera in a cab:** the game knows where every cab is, also of new and modded machines, so its own camera is
  used as it is. The mod only keeps the driver's seat still, by changing `seat_travel` to 0 as the game reads its
  machines' data (`src/gamedata/driver_seat.cpp`). The function that reads it is found by the names of the values it is
  called with. Whether the view turns to the bucket is an option in the game's menu.
- **Axes:** world and room have x right, y up and -z forward, in metres. The room turns, tilts and leans with the
  game's camera. Where the head was at the last recenter stands for the game's camera. Depth is reversed, matrices are
  column by column (`src/common/geometry.h`).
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
| `src/mod/sdl_hooks.h`, `src/mod/sdl_hooks.cpp` | the SDL functions the mod replaces, to follow the game's device, frames, passes and shader constants |
| `src/mod/game_gpu.h`, `src/mod/game_gpu.cpp` | the Direct3D 12 objects inside SDL's GPU device and textures |
| `src/xr/openxr_d3d12.h` | OpenXR's headers for Direct3D 12, and owning handles for its objects |
| `src/xr/headset.h`, `src/xr/headset.cpp` | the OpenXR session on the game's queue: connecting, following its state, ending |
| `src/xr/headset_frame.cpp` | the headset's frames: waiting for each, where the eyes will be, showing their pictures |
| `src/xr/eye_swapchain.h`, `src/xr/eye_swapchain.cpp` | the images of one eye that the OpenXR runtime shows |
| `src/xr/image_copier.h`, `src/xr/image_copier.cpp` | copying images on the game's queue |
| `src/stereo/stereo_view.h`, `src/stereo/stereo_view.cpp` | one frame in the headset: the game's renderer once for each eye, and both pictures |
| `src/stereo/render_hook.h`, `src/stereo/render_hook.cpp` | the hooks on the game's renderer and its resize function |
| `src/stereo/renderer_finder.h`, `src/stereo/renderer_finder.cpp` | finding the game's renderer while the game runs |
| `src/stereo/resize_finder.h`, `src/stereo/resize_finder.cpp` | finding the game's function that sets the size of the scene |
| `src/stereo/game_code.h`, `src/stereo/game_code.cpp` | which game function an address is in, and which functions are called before it |
| `src/stereo/call_inspector.h`, `src/stereo/call_inspector.cpp`, `src/stereo/call_thunks.asm` | watching the calls of game functions of unknown signature |
| `src/stereo/game_camera.h`, `src/stereo/game_camera.cpp` | the game's camera and view block: recognising them, replacing the matrices (unit tested) |
| `src/stereo/eye_camera.h`, `src/stereo/eye_camera.cpp` | the camera and matrices of an eye, from the game's camera and the headset (unit tested) |
| `src/gamedata/driver_seat.h`, `src/gamedata/driver_seat.cpp` | keeping the driver's seat still |
| `src/gamedata/named_reader.h`, `src/gamedata/named_reader.cpp` | finding the function that reads a setting, by the settings' names (unit tested) |
| `src/common/geometry.h` | vectors, rotations and matrices |
| `src/common/eye_view.h` | where an eye is and what it sees |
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
| `tests/gamedata_test.cpp` | the unit tests of the search for the game's setting readers |
| `tests/windows/hook_test.cpp` | MinHook on a function with AVX instructions, as the game has |
| `tests/stereo_test.cpp` | the unit tests of the stereo view's maths |
| `tests/fake_game/fake_game.cpp` | a stand-in for the game, with a renderer like the game's; ctest runs it flat and in VR |
| `tests/fake_headset/fake_headset.h`, `tests/fake_headset/fake_headset.cpp` | an OpenXR runtime for tests: a headset nobody wears |
| `tools/smoke_test.py` | calls the built mod's entry point as the game does, without the game; run by CI |
| `tools/run_game.py` | starts Dirt Town with the mod from a build folder, for testing in the game |
| `tools/release_plan.py` | whether a merge into `main` is released, its version and notes (`tools/test_release_plan.py`) |
| `tools/hooks/` | the git pre-commit hook and the Claude Code format hook |
| `.github/workflows/build.yml` | CI: Windows build and tests, Linux tests, lint; also run by the release |
| `.github/workflows/release.yml` | continuous delivery: every merged pull request is tagged and released |
