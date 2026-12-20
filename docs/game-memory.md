# The game's memory

What the mod reads from Dirt Town's memory, how each place was found, and how to find it again when a game update
moves it. The mod never uses a fixed address: it finds each place at start in the shape of the game's code, so most
updates need nothing. When an update changes that code, the mod says so once in its log and turns the feature off;
this page is the checklist to bring it back.

## Tools

`tools/game_memory.py` reads the game's exe (Steam's, or another with `--exe`). Addresses are relative to the exe's
start (RVAs), as in the mod's log.

```text
python tools/game_memory.py strings "Switch between chase and cab view"   # texts, and where they are
python tools/game_memory.py refs 0x1cd89b8                                # the code that uses an address
python tools/game_memory.py disasm 0xcb9f80                               # the function around an address
python tools/game_memory.py find "83 B9 ?? ?? ?? ?? 02 74 ??"             # a byte pattern in the code
```

The game's own texts are the anchors: messages, setting names and key names change less than code. Its key table
holds pointers, not code, so a key's text has no `refs`; look for its address stored as a pointer instead (the table
of keys is below).

`tools/memory_watch.py` finds a value the code does not show: with the game running with the mod, it speaks the
steps, watches the key the player presses again and again, and compares pictures of the game's world, the player's
machine and the objects they point to. A place that takes two values in turn, once at each press, is a candidate; then
`refs` and `disasm` find the code that writes it, for a pattern. The mod's log gives the addresses it starts from:
the player's machine and the world (`the player controls ...`), and where the walker and the seat are read.

Keep the old exe before a game update (Steam's `steamapps/common/Dirt Town/dirttown.exe`, with its build from
`steamapps/appmanifest_5275590.acf`): comparing the same function in both builds shows what moved.

## What the mod reads

### The player's machine

`src/gamedata/player_places.cpp` finds, `src/gamedata/player_machine.cpp` reads. The game's world is the object its
renderer is given (`RenderCall::world`). In it:

| Place in the world | Build 27366926 | What |
| --- | --- | --- |
| controls | `0x154f0` | int32: what the player controls; 2 is a machine (a walker is a machine to the game) |
| index | `0x154ec` | int32: the player's machine, in the list below |
| machines | `0x15110` | the list of machines: pointers, begin and end at +8 |

Each machine has its name at +8 (a pointer to letters) and +16 (their count): `walker`, `dozer`, `excavator`,
`large_loader_2`. The kind is the name without its number. The name's places come from the game's F8 dump
(`class %.*s\nseated %d...`), which prints them.

How it was found: the game's check whether the player walks (`0xcb9f80`, 89 bytes, in build 27366926) reads all
three. Its start, `83 B9 [controls] 02 74 [jump]`, jumps to `8B 81 [index] 85 C0 78 ?? 4C 8B 81 [machines] 48 8B 91
[machines + 8]`; that pair is in the code once. In dirttown-vr-mod's staging build 27489676 the places are `0x1589c`
(index) and `0x154a0` (machines), and the same pattern finds them.

To find it again: `disasm` the old build's check, `find` its first bytes with the places as `??`, and follow the jump.
`tests/gamedata_test.cpp` holds the check's real bytes.

### Setting readers

`src/gamedata/named_reader.cpp` finds the functions the game reads its settings with, by the setting names they are
given, and `src/gamedata/reader_hook.cpp` changes what they return: seat travel (`src/gamedata/driver_seat.cpp`) and
the cab's following of the bucket (`src/gamedata/bucket_follow.cpp`). `docs/architecture.md` explains it.

## Leads

Not read yet. Each one would replace a guess the mod makes now; in order of value.

- **The view: chase or cab.** The C key is the action `player.camera` ("Change view", group `CAMERA`) in the game's
  key table: entries of 0x68 bytes from about `0x1c40000` in build 27366926, each a name, a title, a text and a group.
  The replay editor's texts (`view chase`, `clip view cab: '{0}' is a player on foot`) lead to the replay's own view in
  functions `0x9682d0` and `0x96cb80`, not the player's. Next: find the mode by watching memory while C is pressed.
  It would replace the camera's near distance (`src/stereo/steady_camera.cpp`) and pressing C for the player
  (`src/stereo/cab_entry.cpp`, `src/mod/key_press.cpp`).
- **The walker and the seat.** The walker's place and the seat's place are now found by the figures the game draws and
  by a search of memory (`src/stereo/figure_finder.cpp`, `src/stereo/figure_memory.cpp`). The player's machine is
  known now (above); its place and the seat are probably at fixed offsets in it.
- **The driver's eyes.** The eye height in each machine is measured from the game's camera at the first boarding
  (`src/stereo/seat_view.cpp`); the game must keep it in the machine's data.
- **Changing the view without a key.** Once the mode is found, the mod can write it, or call the function the C key
  calls, instead of pressing C for the player; a rebound key would then not matter.
- **The driver's eyes, from the machine's data.** Each machine's file has its own `eye` (three numbers, in the
  machine's frame), from the seat of its model, as the official modding examples show (`eye = [0.0, 1.753, 0.4935]`
  for the wheel loader); hence a different height in each. With the machine's place, the eyes are known without
  measuring. (`figure.sit_eye`, also three numbers, is the walker's own setting, in the code that reads `figure.*`.)
- **In play or in a menu.** dirttown-vr-mod reads Dear ImGui's `WantCaptureMouse` and `WantCaptureKeyboard`, and the
  pause menu's flag in the play screen's code. The mod guesses from SDL's cursor now (`StereoView::inPlay`).

dirttown-vr-mod keeps every place it reads in a table for each build, with its functions known by their hash
(`vr/game_builds.cpp`). Its table is a good check of an offset found here: for build 27366926 it has the equipped tool
at world `+0xa58`, loaders at `+0x11800` and `+0x11808`, dozers at `+0x117e0`.
