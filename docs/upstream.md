# Upstream findings

What the two reference mods found out that can help us, by backlog item. These are leads, not decisions: look into each
one, and compare the solutions, before using it. Remove a note once its item is done.

## Keeping it up to date

At the start of each session, in a clone of each mod's `main` branch:

```text
git pull
git log --oneline <reviewed up to>..HEAD
```

Read what is new, note what matters to us below, and update this table.

| Mod | Reviewed up to |
| --- | --- |
| [DirtTownVR](https://github.com/Laffer/DirtTownVR) by Laffer | `9183880` (v1.0.21, 2026-12-15) |
| [dirttown-vr-mod](https://github.com/ecke101/dirttown-vr-mod) by ecke101 | `5804c88` (1.6.0, 2026-12-15) |

## Monitor

- DirtTownVR's mirror has three modes: nothing, one eye (default) and both eyes side by side. The eye's middle is cropped
  to the window's shape, as ours is. Each is one or two blits, so a choice would cost nothing.

## On foot

- With the camera hook, the game's direction follows only the mouse and stick: walking and tools no longer follow the head.
- Game build 27366926 (2026-12-14) changed the code that dirttown-vr-mod finds by signatures; its commit `8fe79b5` has
  the new ones, and shows what moved.

## Menus, dialogs and HUD

- dirttown-vr-mod shows the game's HUD in VR since 1.6.0 (`06c3cc1`): the HUD's windows are grouped by ninth of the
  screen, enlarged and pulled towards the centre as groups, so they do not overlap. It is hidden by default and toggled
  by a key (`d2d016f`).
- In play the game keeps the mouse in relative mode and draws its own cursor for tools; Windows' cursor is shown only in
  menus. The cursor on a floating panel and the spot a tool hits drift apart, because the game aims from its own camera.
  DirtTownVR tried a marker in the world and aiming where the player looks (v1.0.9 to v1.0.13) and removed both
  (v1.0.16): the spray can did not land where the marker was.

## Camera modes

DirtTownVR's cab view is very stable. It takes the cab's place and turn from the machine's own parts, not from the game's
camera:

- The game gives each part's place relative to the camera, in world axes, in two ways: a 240 byte block for single objects
  (floats 0 to 15 the view-projection times the object, 16 to 31 the object's matrix, by columns), and a storage buffer
  for machine bodies (rows of 24 floats, the first 12 a 3 x 4 matrix by rows).
- The cab's parts are those that keep still around the camera: within 3 m, at least 5 with the same turn (0.026 rad). Their
  places in the cab are remembered, and each frame the parts vote for one place and turn (within 0.0035 rad and 1.2 cm);
  a part that disagrees for long is dropped. Machines with a turning upper body need the group that turns with the seat.
- Guessing the cab's movement ahead shook the view: the game moves machines in steps of its own 60 Hz clock, uneven at the
  headset's rate. Best is the place from the parts of the same frame. Since we call the renderer ourselves, we may know
  the parts before we choose the camera; then no smoothing and no guessing is needed.
- First person in a cab is told by the camera's near distance: 0.05 m there, 0.3 m elsewhere. The game uses the other one
  for a moment when the camera is recentered and on hard bumps.

Others:

- Telling vehicles apart by the size of their HUD panels broke with the game update of 2026-12-14. DirtTownVR now
  recognises them by the layout of their cab parts (v1.0.15, v1.0.17).
- A seat position forward or back, for all vehicles and per vehicle (DirtTownVR v1.0.20, v1.0.21). It moves along the
  cab, not where the head points.
- Holding the seat still and keeping the cockpit view through a camera recenter came from our fork; both are in
  DirtTownVR since v1.0.18.
