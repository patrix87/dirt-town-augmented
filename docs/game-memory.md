# The game's memory

What the mod reads from Dirt Town's memory, how each place was found, and how to find it again when a game update
moves it. The mod never uses a fixed address: it finds each place at start in the shape of the game's code, so most
updates need nothing. When an update changes that code, the mod says so once in its log and goes back to what it did
before it read the game's memory: guesses from the camera and the figures, and the view key pressed;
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
holds pointers, not code, so a key's text has no `refs`; look for its address stored as a pointer instead (in build
27366926 the keys are entries of 0x68 bytes from about `0x1c40000`: a name such as `player.camera`, a title, a text and
a group).

`tools/memory_watch.py` finds a value the code does not show: with the game running with the mod, it speaks the
steps, watches the key the player presses again and again, and compares pictures of the game's world, the player's
machine and the objects they point to. A place that takes two values in turn, once at each press, is a candidate; then
`refs` and `disasm` find the code that writes it, for a pattern. The mod's log gives the addresses it starts from:
the player's machine and the world (`the player controls ...`), and where the walker and the seat are read.

`tools/write_watch.py` then finds the code that changes it: it attaches to the game as a debugger, has the processor
watch the place (a debug register in every thread), and records each instruction that writes it, with the return
addresses on the stack, while the player presses the key. The game only stops for a moment at each write.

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

Build 27535554 (2026-12-20) moved them (controls `0x15b60`, index `0x15b5c`) and changed the list to a pointer and a
count (`0x15760`, `0x15768`): the check's second half became `8B 81 [index] 85 C0 78 ?? 48 3B 81 [count] 73 ?? 48 8B 91
[machines]`. The mod knows both shapes. The view (`0x15b70`) and its record (`0x35800`) were found again unchanged.

To find it again: `disasm` the old build's check, `find` its first bytes with the places as `??`, and follow the jump.
`tests/gamedata_test.cpp` holds the check's real bytes.

### The game's view

`findViewPlace` in `src/gamedata/player_places.cpp` finds it, `src/gamedata/player_machine.cpp` reads it: an int32 in
the world, `0x15500` in build 27366926, 0x10 after controls. It holds the player's machine index plus one in the cab
view, and 0 in the chase view; the mod reads it only in a machine, and stops when it holds anything else.

How it was found: `tools/memory_watch.py` while the product owner pressed C six times in a large loader (index 1): the
place took 2 and 0 in turn, once at each press, and nothing else in the world did. `find "?? ?? 00 55 01 00"` then
showed what reads and writes it (31 places); the code that gets the player into a machine loads it, takes one off and
jumps when below zero (`8B 96 [view] 83 EA 01 0F 88`, at `0x1047694`), and no other load of that shape has a place so
near controls. Written by the replay code (`0x975fc0`) and set to 0 on getting in (`0x104bd34`), read by the renderer.

That place is a copy: `tools/write_watch.py` caught two writes of it in every frame, by the play screen (`0x91013c`) and
by a function of the view (`0x8e75f9`). Both copy it from the game's own record of the view, also in the world, at
`+0x34a00` in build 27366926: an int32 kind (1 for the cab view, 0 for the chase view), a byte that is 1 for a machine
(`+0x34a04`), the machine's index (`+0x34a08`, int32) and a byte that must be 0 (`+0x34a25`). The copy is the index plus
one when the kind and the byte are 1 and that last byte is 0, else 0 (`cmp byte ptr [r12 + 0x34a25], 0; mov eax, [r12 +
0x34a08]; add eax, 1`, at `0x910da0`).

The mod sets the record's kind to 1 for the cab view instead of pressing the game's key (`findViewRecord` in
`src/gamedata/player_places.cpp`, `PlayerMachine::showCab`): only when the record holds the player's machine, its byte
at +4 is 1 and the one at +0x25 is 0, as in the test where that write gave the cab view at once, with nothing amiss.
A watch of writes to +0x34a04 while the player pressed C caught none: the key changes the kind only.

To find it again: the same `find` on the new exe with the new controls place, or a new watch; the unit tests hold the
bytes of the load and of the play screen's copy, `0x910da0`.

### Setting readers

`src/gamedata/named_reader.cpp` finds the functions the game reads its settings with, by the setting names they are
given, and `src/gamedata/reader_hook.cpp` changes what they return: seat travel (`src/gamedata/driver_seat.cpp`) and
the cab's following of the bucket (`src/gamedata/bucket_follow.cpp`). `docs/architecture.md` explains it.

## Leads

Not read yet. Each one would replace a guess the mod makes now; in order of value.

- **The walker and the seat.** The walker's place and the seat's place are now found by the figures the game draws and
  by a search of memory (`src/stereo/figure_finder.cpp`, `src/stereo/figure_memory.cpp`). The player's machine is
  known now (above), but the places the mod reads the figures at are not in its object: they are in a list the game
  draws from. The game's F8 dump has a machine's place from one of the machine's own functions: the call at
  `0x111879c` in build 27366926 (`call qword ptr [rax + 0xe0]`, the machine's table of functions in `rax`), which
  writes four doubles (x, y, z and one more, as the game's camera keeps its place) before the dump prints `position`.
  Next: call or read the same with the player in the game, and compare with the walker's place the mod reads now.
  `tools/pointer_path.py` looks for the path of pointers from the player's machine (three steps) or the world (two)
  to the places the mod reads the seat and the walker at, in two machines and on foot.
- **The driver's eyes, from the machine's data.** Measured now from the game's camera at the first boarding
  (`src/stereo/seat_view.cpp`). Each machine's file has its own `eye` (three numbers, in the
  machine's frame), from the seat of its model, as the official modding examples show (`eye = [0.0, 1.753, 0.4935]`
  for the wheel loader); hence a different height in each. With the machine's place, the eyes are known without
  measuring. (`figure.sit_eye`, also three numbers, is the walker's own setting, in the code that reads `figure.*`.)
- **In play or in a menu.** dirttown-vr-mod reads Dear ImGui's `WantCaptureMouse` and `WantCaptureKeyboard`, and the
  pause menu's flag in the play screen's code. The mod guesses from SDL's cursor now (`StereoView::inPlay`).

dirttown-vr-mod keeps every place it reads in a table for each build, with its functions known by their hash
(`vr/game_builds.cpp`). Its table is a good check of an offset found here: for build 27366926 it has the equipped tool
at world `+0xa58`, loaders at `+0x11800` and `+0x11808`, dozers at `+0x117e0`.
