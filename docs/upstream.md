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

## Stereo view

- Both mods now render at the size the headset asks for. DirtTownVR used the monitor's size until v1.0.19: on an
  ultrawide monitor that was 3840 x 1620 where SteamVR asked for 2092 x 2328, and SteamVR's resolution setting did
  nothing.
- When the game's image has another size than its window, its mouse aim is off: it compares the mouse position with the
  window's size in pixels. The window size the game reads and the mouse positions it gets (events, `SDL_GetMouseState`,
  warps) have to be scaled alike, across and down separately (DirtTownVR v1.0.8, v1.0.19).
- Filtering the image down from above 100 % made little difference; DirtTownVR removed it again (v1.0.15).

## Culling follows the headset

- The camera hook of our DirtTownVR fork has a flaw: its culling field of view depends on the compass heading and goes to
  170 degrees for half of all headings, so the game draws far more than needed. Fixed in DirtTownVR v1.0.14.
- The game needs its own camera back when the headset view stops (DirtTownVR v1.0.14).
- With the hook, the game's direction follows only the mouse and stick: walking and tools no longer follow the head.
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

## Vehicles

- Telling vehicles apart by the size of their HUD panels broke with the game update of 2026-12-14. DirtTownVR now
  recognises them by the layout of their cab parts (v1.0.15, v1.0.17).
- A seat position forward or back, for all vehicles and per vehicle (DirtTownVR v1.0.20, v1.0.21). It moves along the
  cab, not where the head points.
- Holding the seat still and keeping the cockpit view through a camera recenter came from our fork; both are in
  DirtTownVR since v1.0.18.
