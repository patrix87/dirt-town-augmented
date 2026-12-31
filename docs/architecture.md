# Architecture

How the mod works and where its code is. It grows with the code: every source file is in the source map below
(`tools/check_repo.py` fails otherwise). What each part of the mod costs in a frame is in `docs/performance.md`.

## Overview

The mod is a Windows DLL, `DirtTownAugmented.dll`; under Linux it runs inside the game through Proton. The plan, refined
as each part is built:

- **Loading** (built): the game links SDL 3 into `dirttown.exe` with SDL's dynamic API on. When the `SDL3_DYNAMIC_API`
  environment variable names our DLL, the game's first SDL call loads it and calls its `SDL_DYNAPI_entry` to fill the
  game's table of SDL functions. The mod has the real SDL (SDL's official `SDL3.dll`, beside the mod) fill it, and
  writes `DirtTownAugmented.log`. If anything fails, the entry says so and SDL falls back to the copy inside the game:
  the game runs without the mod. The game files are never changed. Later items replace some table entries to see and
  change what the game does.
- **Headset:** when the game creates its SDL GPU device, the mod takes the Direct3D 12 queue out of it and starts an
  OpenXR session on the same device, on a queue of the mod's own (The headset's own queue, below). SDL has no public way
  to the queue or to a texture's resource; the mod ships one SDL build, pinned by its hash, so a few offsets into its
  private structures are safe (`src/mod/game_gpu.cpp`). Without a runtime, a headset or after an error, the log says so
  and the game goes on, flat, with the mod's choices (below), until a headset connects (Connecting the headset, below).
  The log's last lines say when the game ends as it should: it releases its graphics device, then calls `SDL_Quit`
  (hooked for that line alone, in `src/mod/sdl_hooks.cpp`), and a quit asked of the game by Windows (its window closed,
  Alt+F4) is said once as the game reads it; a log that stops without them was cut short.
- **A lost graphics card:** when the card hangs, is reset or goes away, the game ends moments later, often in SDL, which
  goes on with a device that is gone. The mod does not try to survive that; it says so in the log first
  (`src/mod/graphics_loss.cpp`): why, with Windows' number, and how the game was played at that moment, in VR with
  which size of picture or on the desktop, with the settings that change what the card is given, as the mod runs with
  them, not as the file had them (`src/common/graphics_loss.h`, unit tested). *How it knows:* Direct3D 12 sets every
  fence of a lost device to its highest value. A fence of the mod's own, which nothing else signals, has an event set
  at that value, and a thread sleeps on it; it is ready from the start and ahead of the game's threads, as it has to
  write before they go on. And when a call of the game's to send its commands or to get its window's image fails, the
  same is looked at right there, before the game or the mod goes on; whoever comes second waits until the lines are
  written, and they are written once for each device. *What it shares:* `StereoView` hands it the line's text as the
  mode played or a setting changes (`noteForLoss`), under a lock held only for that or for writing the lines. *Its end:*
  as the game releases its device, after the headset and all of the mod's work on it and before SDL destroys it, the
  thread is woken by a second event and waited for, then the fence and the device are let go: a normal end, and going
  from VR to the desktop, write nothing. Nothing runs in a frame but a branch on the result of each of those calls. The
  card's name and its driver's version are in the log from the start, as the game makes its device. A VR session's own
  queue is on the same device, so one fence tells for both. Neither DRED nor the debug layer is on.
- **A missing texture:** the game's interface may draw with a texture that does not exist (a crash as its menu with the
  map opened, 2026-12-28: the null texture was in the game's own call), and SDL, without its debug mode, reads through
  the null pointer. The hook of `src/mod/missing_texture.cpp` on `SDL_BindGPUFragmentSamplers` puts a transparent
  texture of 1 x 1 pixel in its place, so that the draw shows nothing, and the log says so once a session. *Where:* it
  goes into the game's table before every other hook, and before the copies of the table the mod draws with: what the
  game binds, what `src/ui/interface_hooks.cpp` repeats of it for the headset and what `src/stereo/pass_replay.cpp`
  plays again all end in it. *The texture* is made as the game's device is, on the render thread and with commands of
  its own, which clear it; it goes with the device. Without it the call is left out. *Cost:* one comparison for each
  texture bound (computed), nothing on the graphics card but that one clear at the start.
- **Connecting the headset:** a headset that is not there as the game starts, or drops out later, connects while the
  game runs, in a game started for VR; and a key of the mod (F10 by default, `KeyAction::switchVr`,
  `StereoView::switchVr`) goes from VR to the desktop and back, in a game launched either way. *What is done next* is
  pure logic (`ConnectionState` in `src/xr/connection_state.h`, unit tested): results, a session's end, the player's
  asking and the time go in; one step and what to tell the player come out. Its rule: creating an OpenXR instance starts
  the player's VR software, so one is created only when the player asks for VR, by starting the game for it, then by
  that key while no headset is connected. One attempt for each press; while one runs, or while VR is being left, a press
  does nothing and is not kept. A living instance starts nothing, so it is asked for a headset (`xrGetSystem`) every 2
  seconds. After a *lost session* the mod looks again by itself; after a *failing call* too, but the third failure in a
  minute ends that, and a session lost before the headset took a frame counts as one. When the *VR software closes* or
  asks the game to leave VR, the instance is destroyed, so that nothing keeps that software open, and only the player's
  key goes on; so too for a headset on another graphics card than the game's. *Leaving VR by the key*
  (`ConnectionState::playerLeaves`, `Headset::leave`): the mod asks the runtime to end the session
  (`xrRequestExitSession`) and goes on with its frames, which the runtime may still show, until it is told to stop; then
  `xrEndSession`, and the session is destroyed at the state EXITING. A runtime that has not come that far after 2
  seconds is not waited for: the session is destroyed as the next frame begins. Nothing waits on the render thread but
  what the runtime's own calls take. The instance is destroyed, so that the VR software may close, the game goes on with
  the Desktop column, and only the key goes on, also when the headset drops out meanwhile. *Threads:* the first attempt
  of a game started for VR is made on the render thread as the graphics device is made, the game still loading. After
  it, and always in a game launched flat, `HeadsetFinder` (`src/xr/headset_finder.cpp`) creates instances, asks for the
  headset and destroys instances on a thread of its own, started the first time it has something to do; the session,
  which needs the game's queue, is opened on the render thread at the start of a frame. An instance belongs to one of
  the two threads at a time and is handed over under a lock, which is never held during an OpenXR call. The thread is
  joined as the game releases its graphics device: a game that ends during an attempt waits for the call it is in.
  `HeadsetLink` (`src/xr/headset_link.cpp`) carries the steps out; nothing in `src/xr` knows how the game was launched.
  *Once connected* (`StereoView::headsetConnected` in `src/stereo/stereo_connection.cpp`) what depends on the headset is
  set anew: where the view starts from, the interface's panels, whether one camera covers both eyes, the
  recommendations' count; the rest follows it each frame. VR's smoothing library, when the game was launched flat, is
  loaded then (`loadSmoothing`), only once there is a headset and before it shows the game: the first time, the game
  stands still for the two to three seconds NVIDIA's takes, with "Looking for a headset..." on its window; AMD's is a
  file of 58 MB; none for SMAA and TAA. *What stays* as the game loaded, launched flat or without a headset, said in the
  log at the first connection: the driver's seat (below, The seat's bounce), and the finer detail of the textures for
  DLSS and FSR, which goes into the game's samplers as it makes them. *Its images* are destroyed only when the graphics
  card has done the copies into them, also when a picture changes size. *The log* has, for each connection, the runtime,
  the headset, the eyes' size, each eye's turn and field of view and the angle between the eyes, the images' format and
  the time between frames, and why a connection failed or ended. The images' format is the first the runtime offers that
  fits; the interface's picture has blue first, as the window, and is copied to one with red first for a runtime that
  takes no such images (`InterfaceMirror::redFirst`). *Cost:* connected, or launched flat and VR never asked for, one
  branch a frame, and the key's check among the others'; not connected, an atomic load more, and `xrGetSystem` every 2
  seconds on the other thread; without blue first, one copy of the interface's picture a frame on the graphics card.
  Never tried with a real runtime yet: opening a session, or destroying one, may take long enough to be seen as a pause.
- **The headset's own queue,** the **Separate Headset Queue** of the Graphics tab, under Advanced (`own_headset_queue`,
  on by default with any VR software; taken as the game starts): OpenXR's session is given a Direct3D 12 queue of the
  mod's own on the game's device (`Headset::createQueue` in `src/xr/headset.cpp`: direct, of normal priority), not the
  queue the game's commands go through, and each frame is handed over on a thread of its own, which runs exactly when
  the session has that queue. When the queue cannot be made the log says so, and the session is on the game's queue with
  the frames handed over on the game's thread, as with the setting off. The log says which it is as a session opens.
  *Why:* the game simulates its loose dirt on the graphics card, and waits for it on its main thread in each step of its
  world (`docs/game-memory.md`, "The world's steps"). The VR software puts waits, signals and work of its own on the
  session's queue; on a queue shared with the game, SteamVR's held up everything the game sent after them, the loose
  dirt's work too, and with it the game's thread. In the product owner's sessions of 2026-12-27 (Valve Index, 90 Hz) the
  game's own log had its loose dirt at 10.5 ms at the 95th percentile with the shared queue and 0.8 ms with a queue of
  the mod's own; the frames that worked too long on the processor went from 12 in a hundred to 28 of 32 356. *Copying in
  two steps* (`ImageCopier::copyAcross` in `src/xr/image_copier.cpp`): the pictures are first copied, on the game's
  queue, into images of the mod's own, three for each picture in turn; then, on the session's queue, from those into the
  runtime's images. The second step waits, on the graphics card, for the fence the first one signals. Nothing on the
  game's queue ever waits for the VR software, and no thread waits for either copy. *The hand-over* (`FrameThread` in
  `src/xr/frame_thread.cpp`, unit tested on Windows): one thread for a session, of the highest priority, makes
  `xrEndFrame`, which takes 0.65 to 0.75 ms with SteamVR, then `xrBeginFrame` of the next frame, while the game's thread
  goes on with its next frame; with Wait for the Headset at Frame End (Frame timing, below) `xrWaitFrame` runs on the
  game's thread beside it, which OpenXR allows. A frame that shows nothing, or that was never begun, is ended on the
  game's thread. Every other OpenXR call that needs the session waits for the thread first (`Headset::settle`), so none
  runs beside another. A runtime that does not come back from its call within 10 seconds is let go (`letGo`): its
  objects are never destroyed, as a call is still in them, the game goes on flat, and VR is over until the game starts
  again. *Tried in a headset* with SteamVR only (Valve Index); with other VR software it has not been tried yet, and the
  setting is there to go back to the shared queue. **Cost:** a second copy of each picture, some 0.07 ms of the graphics
  card and 220 MB for two eyes of a Valve Index; on the processor the few microseconds of a second command list, and the
  0.7 ms of the hand-over less on the game's thread. fpsVR and SteamVR's own graph then show less than the card's real
  work (`docs/performance.md`, "What is not measured").
- **Flat** (release 1.0.0): the mod works on the game's frames with or without the headset (`StereoView::start` always
  works on a Direct3D 12 device; `hasHeadset()` says whether one is connected). Launched flat (the launcher's "Play on
  Desktop" puts `DTVR_PLAY=flat` in the game's environment, `playsFlat()` in `src/mod/sdl_hooks.cpp`), without a
  headset, or in any frame the headset gives no views (taken off), the scene's renderer runs once, from the mod's
  camera, for the game's window (`StereoView::renderFlat`): first person on foot and in the cab with the mouse and the
  stick looking around, up and down too, at the game's own field of view; the tools aim along that camera's line of
  sight in first person on foot (`aimFlat`, `cameraRay` in `src/stereo/eye_camera.h`); the walk goes where the camera
  looks, as in the game. The picture goes through the eye's path as one eye (`flatEye`: the game's camera seen straight
  ahead, `drawPicture`, `flatPicture_`): the player's figure is hidden in first person, and the outline choices go into
  the view block at the scale of the game's own picture, with the view itself left as the game made it. The keys work
  flat, and their messages show on the window (below, Messages); the recentering key then brings the view back ahead.
  Launched flat, the mod never calls OpenXR until the player asks for VR with its key (Connecting the headset, above).
  The eyes' keys move the flat camera as they move the eyes, by an offset kept for each kind of machine and on foot,
  apart in VR and on the desktop (`eyes_vr` and `eyes_desktop` in `DirtTownAugmented.ini`,
  `src/common/machine_values.h`; an older file's `eyes` gives both modes theirs, but not the dirt bike's, whose place
  has moved): `StereoView::moveEyes` gives it to the seat's and the walker's view (`SeatView`, `WalkView`), whose camera
  both the eyes and the flat picture are drawn from, so a seat is seen the same way in VR and flat. What stays VR only:
  head tracking, the lens mask, the interface panel, the window cut to the eye's shape; the Frame Rate Limit is the
  player's choice flat (below, The pace of the frames). Cost flat: the game's own frame, the mod's camera (microseconds)
  and the looking through the shader constants of the picture's renderer call (tens of microseconds), as for an eye. The
  flat picture is smoothed as an eye's (`keepFlat`, `smoothFlat`): SMAA in the game's commands, which the window shows
  in the same frame; TAA, DLAA and DLSS once the game's commands are on their way, with one picture
  (`FrameSmoothing::smoothOne`); the picture is shifted in each frame as they are told, by the game's own matrices moved
  in clip space (`shiftedMatrices` in `src/stereo/eye_motion.h`, in `startReplacement`), so the window shows the
  smoothed picture of the frame before, a frame later than the game would (`flatWindowBlit` swaps the copy into the
  window for it, whole). With DLSS the scene is drawn at the size DLSS names for the window's (`flatSceneSize`); the
  game's texture samplers are not made finer flat, as they are made before the window's size is known. Only from the
  game's own picture where it can be sampled, as the game's is; else the log says it is shown as drawn. Cost flat: SMAA,
  TAA, DLAA and DLSS as for one eye at the window's size (at 4K about one eye of the Index's: DLAA some 1.2 ms of an RTX
  4090); the second eye's textures of the frame smoothing are made too and not used (about 130 MB at 4K with TAA), to
  trim. The game's mirror passes inside the flat picture are changed as in an eye's (Mirrors, below; their eyes are the
  one flat camera), and taking the headset off and putting it on switches between the two paths frame by frame. The
  player's settings of how the game looks and feels (Settings, below) and turns of the mirrors are kept apart for VR and
  the desktop as well (`PerMode` in `src/common/play_mode.h`, below, Mirrors): the mode is VR while the headset shows
  the game, by the one test the frame rate limit and the menu also follow (`StereoView::worn`), read once as each frame
  begins (`notePlayMode`).
- **Stereo view:** the game draws its scene with one function, which takes a camera. The mod calls it once for each eye,
  with the eye's camera. The game then also leaves out only what that eye cannot see.
  1. *Finding the function* (`src/stereo/renderer_finder.cpp`): no addresses and no fingerprints of the game's code,
     which change with every game update. When the game uploads its view to the graphics card, the functions on the call
     stack are the candidates; they are watched for 60 frames, and the outermost one that gets a camera as its fourth
     argument is the renderer. A compiler may split a function into pieces, so watching one leaves every register and
     the stack as they were (`src/stereo/call_thunks.asm`).
  2. *The eye's view:* the game's camera has no roll and even edges; an eye has a roll and uneven ones. So the camera
     gets the eye's place, direction and a field of view that covers it, and the matrices the game makes of it are
     replaced by the eye's exact ones wherever they go to a shader, in SDL's calls for shader constants. So are the
     products of the view-projection and an object's place, which the game draws single objects with: they keep the
     projection's relation between depth and distance, which tells them from other matrices.
     Pixel shaders keep the game's view-projection: they only find the lights near a pixel with it, which the game has
     sorted into 16 x 9 x 16 cells of its own view. With the eye's, a light was cut off in one eye.
     The sun's shadows do not go through the view at all (read in the game's compiled shaders, `mesh_fs.dxil` and
     the others that sample `shadowMap`, with `dxc -dumpbin`): a pixel takes its place relative to the camera to a
     place in one of three maps with three light matrices of the view block (`lightViewProj` at byte 128 around the
     camera, `farLightViewProj` at 1616 beyond its edge, `cabLightViewProj` at 1520 for a finer box in which that
     map replaces the first), and is lit outside of them. The game draws the three maps anew in each run of its
     renderer, so once for each eye, with the same matrices (to vehicle parts in an 80-byte block, to terrain and
     trees in the view block, to single objects multiplied with their place). Light matrices have no perspective, so
     they pass the mod's replacing as the game made them: in a session's log the only places changed in a view block
     were 0, 16, 48 and the outline's width at 100 (and the outlines' choices from 471 on, below). Where the sharp one
     of the three lies, and how fine they are, the mod does change, before the game makes them (The sun's shadows,
     below). The width of the game's outlines, in pixels, is in the same constants: 1.3 pixels for every 1000 of the
     picture's height (2.91 for 2240), for the game's narrow view. It is made smaller by as much as things are smaller
     in the eye's wide view (0.35 on a Valve Index), then to a share the player chooses in the launcher, and rounded to
     whole pixels, at least one: 1 at most headsets' resolutions; a share of 0 is no width, none of that outline
     (`src/stereo/outline_choices.cpp`). A line thinner than its whole pixels is drawn as much fainter: a quarter of
     a pixel is a pixel at a quarter of its strength, 2.81 is 3 pixels at 0.94, so in a headset, where all of it is
     about a pixel, the share is the line's strength and every percent shows (rounded alone, 1 % and 100 % were the
     same line: product owner, 2026-12-23); rounded down, as 1 to 1.5 pixels are, the line is all of its pixel. The
     player sets each type of outline's width (0 to 100 %; by default 100 % on the desktop, and in VR 80 %, the outside
     tester's best, in DirtTownVR whose percent is ours, but 0 around grade sticks): the black ink, **Outline Width** in
     the launcher, on everything else (**Everything Else**, `outline_width`), on machines (**Vehicles**,
     `outline_machines_width`), on the ground and nature (**Terrain & Foliage**, `outline_nature_width`) and around
     grade sticks (**Grade Sticks**, `outline_sticks_width`); the white edge of what the player is about to use
     (**Interaction Highlight**, `outline_white_width`) and the coloured highlights (**Colored Highlights**,
     `outline_colour_width`). An older settings file is read whole (`olderOutlines` in `src/common/settings.h`): without
     the widths by type, its one ink width is every type's; the boxes of 1.0.0's development builds (`outline_sticks`,
     `outline_vehicles`, `outline_nature`) set to off leave their type at 0; v0.4.0's `outline_ink = off` had no black
     ink at all, so every type's is 0; its `edge` and `around` are gone (the ink on the edge only made things harder to
     see). *The game's outline shader,* `outline_fs`, is one pass over the picture, with an image of normals and depth
     in which the length of a normal says what a thing is (read in its compiled code with `dxc -dumpbin`, and in
     `part_fs`, which writes it): 1 for an ordinary thing, and 1.5, 2, 2.5 or 3 for a marked thing of kind 1 to 4. A
     pixel that is not marked looks for marked things on a ring of 8 places around it, 4 straight across at twice the
     width and 4 at the diagonals, and takes the strongest kind it finds: white for kind 1, a colour of the game's
     constants for kind 2 (`toolRing`) and for kind 3 (`gateRing`), the black ink for kind 4. Every other pixel, but
     those of kind 4, is inked where the depth bends or the normal turns between it and the 4 pixels a width beside it:
     the dark lines along the edges of everything, on both sides of an edge. What the kinds are in the game is not all
     known: kind 4 is what `part_fs` gives the round spot the tools aim at, and by what is seen in the game the grade
     sticks and pickets; kind 1, white, by what is seen the edge of what the player is about to use; kinds 2 and 3 by
     their constants' names a tool's and a gate's ring (guesses). The game's diagonals are 0.707 of the ring across and
     up: between pixels at a width of one, where the texture is filtered, so the pixel next to a stick a pixel or two
     wide misses it and the one two pixels away does not, and distant sticks get lines beside them, in the flat game
     too. *The mod's copy:* with a headset the mod hands the game a shader of its own in the place of that one
     (`src/stereo/outline.hlsl`, compiled by hand into `src/stereo/outline_shaders.cpp`; given as the game makes its
     shaders, in `src/mod/sdl_hooks.cpp`): the game's shader written again from its compiled code, step for step, with
     the same inputs, constants, textures and samplers, so the game's pipeline takes it. Only when the game's file is
     the one the copy was written from, by its size and the checksum Direct3D checks (build 27535554), else the game
     keeps its own, the log says so, and every outline has the ink's width (at 0, none at all). It differs in three
     things. The ring's diagonals are at half of it: at 1 pixel every place is on a pixel, and the pixels next to any
     stick find it. It draws each type as the player chose, one shader for every choice, which reads the choices in the
     view block. And it paints the aim's spot on machines, logs and trees too, for the chain (The spot where the tools
     aim, below). *Where the choices are:* the black ink's width on everything else is the game's own constant, at float
     100, which the game's ground shaders read too, for the dark rings they draw on the ground (the spot the tools aim
     at). The rest is one number in a float of the view block that no shader of the game reads, the fourth of
     `toolRing`, at float 471 (looked for with `dxc -dumpbin` in the 63 shaders that have the block): a mark (2^23) that
     says the number is the mod's, 4 bits each for the widths of the white edge, the coloured highlights, and the black
     ink around grade sticks, on machines and on the ground and nature, and a bit for machines tagged: under 2^24, so a
     float holds it exactly (`src/stereo/outline_choices.h`). The strength of each type's line is in the fourth float of
     `gateRing`, at 475, which no shader of the game reads either: 4 bits each for the six types, 16 less sixteenths of
     the line, so 0 is all of it. The mod writes both with the constants it replaces anyway, only when the game got the
     mod's shader; without the mark the shader draws as the game's does. The ink's width at float 100 stays in whole
     pixels, as the game's ground shaders read it. *A width each:* the white edge, the coloured highlights and the black
     ink around grade sticks (kind 4) are found on a ring of their own width. Types of one width share a ring, so with
     one width for all three the pass reads the game's 8 places; a type of no width needs none; each other width is a
     ring of 8 more. The black ink of every other edge is drawn by each pixel against the 4 beside it, at the width of
     the pixel's own type: everything else, machines, or the ground and nature, read from the pixel's own place in the
     image, so no more reads. A type of no width gets no ink, and the pixels of a type of no width (grade sticks too)
     are left out of the edges of the pixels beside them, as a thing without a normal is: so a type at 0 has no line on
     it nor against it, and every other edge is as before. *Machines, and the ground and nature:* the outline pass
     cannot tell them apart, as every ordinary thing has a normal of length 1 in the image it reads. The mod tells them
     by the pixel shader they are drawn with (`src/stereo/outline_tags.cpp`: `part_fs` and the meshes with a machine's
     paint and glass; the terrain, the soil, the trees, the rocks, the grass and the water), notes those shaders as the
     game makes them (and forgets each as the game releases it, so that a later shader at the same address is not taken
     for it), and always, whatever the widths, makes their pipelines mark what they draw in that image, so that each
     slider covers its own type alone, also when the player changes it in play (product owner, 2026-12-23: tagged only
     when a width differed at start, those types followed Everything Else's slider until the next start)
     (`src/mod/sdl_hooks.cpp`): a machine's normal scaled by the blend constant, the depth as it is; the ground's and
     nature's depth negated (a reverse subtract of the alpha), the normal as it is. SDL sets the constant to 1 as each
     pass begins; in the eyes' scene passes, and only when the game got the mod's outline shader and a machine's
     pipeline was tagged, the mod sets it to 1/64 (`passBegun` in `src/stereo/stereo_view.cpp`). Nothing else of the
     game reads that image: of its 135 shaders only `outline_fs` has it (`dxc -dumpbin`). Only a signed float image with
     an alpha keeps a negative depth and a scaled normal: the image's format is logged once, and with another the widths
     by type are left out. In a half float image the sky's depth, 100000, is kept as infinity; a tagged pipeline's blend
     multiplies what was there by 0, which IEEE makes NaN where a tree or a machine is drawn over the sky; Direct3D 12's
     blend is expected to give 0 there, which is not verified: to look at in the game, the outline of trees and machines
     against the sky with their own width. The mod's shader makes a depth below 0 whole in any picture, also one whose
     block has not its choices (a mirror's, if mirrors get an outline pass); the ground and nature are not tagged once
     the game is known to use its own outline shader, which would read the depth as it is, but the game may make those
     pipelines before that shader. Read between two pixels (if the game's sampler for that image filters, which is not
     known), a tagged thing's and its neighbour's would mix into neither: a stray line could show along their border;
     reading at whole pixels was tried and gives other pixels than the game's own nearest reads for the ring's steps, so
     it is left. The mod's outline shader takes a normal 0.005 to 0.06 long as a machine's and a depth below 0 as the
     ground's and nature's, makes it whole again, so its marks are as before (the white edge of the truck about to be
     used), and gives it its type's width. Why not a second scale for the ground and nature: anything under 0.3 long is
     a thing without a normal, and a machine's without one, scaled, falls under 0.005, where a second scale's things
     would be; a depth is never below 0. With a type as wide as everything else, its tagged things are drawn as untagged
     ones are, with either sampler (`tools/outline_check.py`). The pipelines are made once as the game loads, and in a
     frame one call a scene pass and a blend where those things are drawn, the ground, nature and machines being most of
     the picture (not measured; the fake game has no such pipelines), and the outline pass's test of each read for a
     machine's normal (0.28 ms with machines tagged as without, `outline_check.py --time`). *Checked* by
     `tools/outline_check.py`, where the game is installed (the game's file is not ours to ship, so not on CI): it
     compiles `outline.hlsl` with the game's diagonals and without the player's choices, and draws it and the game's own
     shader with Direct3D 12 into float pictures, over made-up images with every kind of mark, sticks one and two pixels
     wide, steps in depth and noise, 7 sets of the game's constants and both ways of reading textures: 28 pictures of 96
     x 72, no difference at all. 25 copies of the shader with one number changed, one for each of its parts, all fail
     that comparison. What the mod ships, with one width for every type and the ink around sticks, or with the game's
     own constants, draws what that shader does with the mod's ring: 40 pictures, no difference. Then the choices, for
     each type: it is on the pixels beside a stick and not on the stick, with a width of 0 nowhere while every pixel of
     the other types stays as it was; with a width each (1, 2 and 3 pixels) each type is where that width puts it;
     without the ink around grade sticks none of the 1056 pixels beside them in front of a wall is drawn, the 1220
     pixels that change in the other pictures are all within 4 of a stick, and sticks of the other kinds are as they
     were; on things tagged (the left half of each picture, as machines and as the ground and nature), with their type
     at 0 no ink but the lines around marked things and their marks as before, and with their type 2 pixels wide the ink
     on them as on untagged things at 2 pixels. 13 copies with one change in those parts all fail these checks. The
     chain's spot is where its place in the world says, on whatever has a depth, at five places, and nowhere when it is
     not asked for. Last, the bytes in `outline_shaders.cpp` are what `outline.hlsl` compiles to. *Cost:* on the
     processor, six widths rounded and two numbers put together where one width was rounded, each time the game gives
     its view block, and one shader handed over while the game loads. On the graphics card the game's own pass with the
     same reads of textures, measured by the same tool at 2016 x 2240 on an RTX 4090 (a busy made-up picture, the clock
     not held, so rough): the game's 0.27 ms; one width for every type 0.27, also without the ink around grade sticks;
     no ink 0.24; no outlines 0.19; a second width 0.34 and a third 0.43, a ring each. The chain's spot adds a
     comparison for each pixel, and some sums while it shows: 0.311 ms against the game's 0.314 in the same tool, on
     another day. The rings are a loop the compiler keeps as one: with three written out the same pass took 0.04 ms more
     for the first alone. The fake game has no outline pass, so the bench does not show it.
  3. *The picture:* an eye is in the last 8-bit image the renderer drew into, the game's final image. The eye drawn
     last (the dominant one) stays in that image, which the game draws nothing more into before the headset takes it
     (counted with `debug = on`: 0 passes a frame), when SDL leaves it in the state the copy needs. The eye
     drawn first cannot stay there, so the game draws it into a texture of the mod, made like the game's image: while
     the renderer runs for that eye, every SDL call of the game that names its final image gets the mod's texture in
     its place, as a target, to sample, to blit or to copy (`src/stereo/image_redirect.cpp`), so what the game draws
     and reads is one image. Which image is the final one shows only after the eye, so it is taken to be the last
     frame's, and forgotten when the game releases it. After the eye it is checked: when the game drew into another
     image, as after a change of size, that one was left alone and holds the whole eye, which is copied from there with
     SDL's own functions, in the game's commands; the log tells each change between the two. So
     no copy of the full size is made in the game's commands. Once the game has submitted them, both eyes are copied
     into the images of the OpenXR runtime.
  4. *The size:* the game sets the size of its scene with another function, every frame, with the same renderer and the
     window's size. The game calls its renderer from many places, one for each of its screens (11 in both of its builds
     of 2026-12), and in 5 of them this function is what it calls last before. So the mod reads the game's program once,
     when the renderer is found, for what is called last before it at each place, watches the three most frequent for 30
     frames, and the one given the renderer and a size of the window's shape is it, also while the headset is off. The
     place the renderer is called from at that moment does not matter: until 1.4.0 only that one was read, and on a map,
     which sets the size elsewhere, the function was not found when the player got there within some 2 seconds of the
     menu; the eyes then had the window's resolution, and DLSS nothing to enlarge. The mod gives the function the size
     the OpenXR runtime asks for, which has the runtime's own resolution setting in it, times the launcher's. The
     window, its menus and its mouse keep theirs. With DLSS the scene is smaller than that, and DLSS enlarges each eye's
     picture to that size (item 8).
  5. *What the lenses hide:* the corners of each eye's picture that the headset's lenses never show are not shaded.
     The OpenXR runtime tells them (`XR_KHR_visibility_mask`, where it has it: `src/xr/headset_mask.cpp`) as triangles
     on the plane 1 ahead of the eye, when the session begins and again when it says they changed. With the eye's own
     edges they become corners in its picture (`src/stereo/hidden_mesh.cpp`), kept in one buffer on the graphics card,
     which is filled again only when they change. In each pass the game begins while an eye is drawn, with a depth
     image of the scene's size that the pass clears, the mod draws the eye's triangles first, with a pipeline of its
     own that writes only depth (`src/stereo/hidden_area.cpp`, its shaders in `src/stereo/hidden_area.hlsl`): the
     depth nothing is in front of, so the game's depth test drops what it draws there later. Which depth that is, is
     read from the game: the end of the range opposite to what the pass clears its depth to, and only when more of the
     game's pipelines for that kind of depth image let that side pass than the other (the mod sees each pipeline the
     game creates); the log says what was found. Else, and when the runtime tells no hidden area or anything fails,
     the log says so once and all of each picture is drawn. What does not test depth is still drawn there, such as the
     game's passes over the whole picture after the scene, and those corners hold whatever that leaves. So in the
     dominant eye, which the monitor shows, the mod then draws the same triangles black, in a pass of its own on the
     game's picture (`HiddenArea::blacken`, a second pixel shader). One draw of a few hundred corners for each such
     pass; nothing is allocated in a frame. It is a setting, on by default (`lens_mask`), as a player who shows the
     monitor to others may rather not have black corners on it.
  6. *Smoothing edges:* a setting, off by default (`smoothing = smaa`), as it costs the graphics card three more passes
     over each eye's picture. While it is off it costs nothing in a frame: no pass, no texture touched, and its textures
     and pipelines are only made when it first smooths. The game's renderer smooths each eye itself with FXAA, the last
     pass of its post-processing (its Medium graphics settings and up). The mod's is SMAA 1x (Jimenez, Echevarria, Sousa
     and Gutierrez, 2012), which follows each edge along its length and rebuilds the line the stair steps stand for,
     from one frame, so with no ghosting. It takes the place of the game's FXAA in the eyes: SMAA is made for a picture
     as it was drawn, and DirtTownVR's own smoothing after the game's FXAA showed hardly at all. The game's FXAA pass
     always runs, and gives the picture as it is when the first of the `flags` in the view block its pixels get is below
     0.5; no other shader of the game reads that value. So while an eye is drawn and the smoothing works, the mod gives
     the game's pixel shaders their view block with it at 0 (`withoutFxaa` in `src/stereo/game_camera.cpp`). Once an
     eye's picture is kept (item 3), `src/stereo/edge_smoothing.cpp` draws it again in the game's commands: the edges,
     where the brightness steps by more than a tenth (the game's bytes are sRGB values, as SMAA wants them for that);
     how much of each edge pixel the edge covers, with SMAA's two tables; and the picture with each edge pixel mixed
     with its neighbour, in linear light, into a texture of the mod for that eye. Pixels beside no edge keep their
     bytes. The headset takes that texture in the eye's place, and the game's window shows the dominant eye's, so the
     monitor has the smoothed picture too; the game's own image is only read. The lenses' hidden area is smoothed with
     the rest: its edge is never seen. The first two passes are the reference implementation's `SMAA.hlsl` and its
     tables (MIT licence, [iryoku/smaa](https://github.com/iryoku/smaa)), which the build downloads, checked by their
     hashes; the third is the mod's own, as the reference lets the sampler mix, which is only right for a texture the
     graphics card knows as sRGB. The shaders (`src/stereo/edge_smoothing.hlsl`) take the picture's size from the
     texture, so no constants go through the game's commands. The textures are made once for a size of picture: 14 bytes
     a pixel, 126 MB for two eyes of 2848 x 3168. When anything fails the log says so once and the eyes are shown as the
     game drew them. With `debug = on` the log's timing tells SMAA's own time on the graphics card, between two marks of
     time in the game's commands (Timing, below). The smoothing key goes from off to SMAA, to TAA (item 9), to DLAA and
     every DLSS where they run (items 7 and 8), to every AMD FSR (item 10), and back to off (`kSmoothingRound` in
     `src/common/settings.h`). A view of the edges SMAA found, with `debug = on`, was a third value before 1.0.0; it is
     gone, and `smoothing = edges` in an older file is read as SMAA.
  7. *Smoothing over frames:* a third choice of the same setting (`smoothing = dlaa`), off by default, on NVIDIA RTX
     graphics cards only: NVIDIA's DLSS at the picture's own size, which NVIDIA calls DLAA. SMAA cannot steady what
     crawls and flickers while the head moves (outlines a pixel wide, most on vehicles); a smoothing that keeps a
     history of each eye over frames can. DLSS comes with NVIDIA's DLSS SDK (release 310.9.16, pinned by a commit and
     each file's hash in `CMakeLists.txt`): NGX's library, linked into the mod, and `nvngx_dlss.dll`, which goes beside
     the mod. Their licence (NVIDIA RTX SDKs) lets them be passed on as parts of an application, and the release has it
     in `licenses`. What DLSS needs of each eye and where it comes from: **Colour:** the eye's finished 8-bit picture,
     sRGB values, as the headset would take it; DLSS takes such a picture when it is not told of a high range, and works
     at 8 bits then. The game's FXAA is left out as with SMAA (`withoutFxaa`); its outlines and bloom are in the
     picture. **Shift:** each frame's picture is shifted by less than a pixel, another way in each of 16 frames (the
     Halton sequence of 2 and 3, `shiftOf` in `src/stereo/eye_motion.cpp`): the mod makes each eye's matrices anyway,
     and makes them of a view whose edges are moved (`shifted`). Only the matrices the shaders get are shifted, not the
     camera the game leaves things out with, nor the lenses' hidden area. DLSS is told the shift as the picture's
     content moved, in pixels; with the other sign a still wall came out blurred and unsteady in the fake game.
     **Depth:** the game's depth image of the scene's size (32-bit float, reversed, cleared to 0), the one the last pass
     of an eye's renderer call drew with. Both eyes are drawn into the same image, so the mod copies it after each eye,
     in the game's commands, into a texture of its own that can be read (SDL makes such a depth texture without a format
     of its own, where the game's cannot be read as a float). **Motion:** the game makes no image of how its pixels
     move. `src/stereo/motion_pass.cpp` works one out for each eye, in one compute shader (`motion_pass.hlsl`): from a
     pixel's depth and a matrix made of the eye's camera in this frame and the one before (`motionMatrix`, in doubles,
     as the motion is a small difference of two places far from the world's middle), where the same point of the world
     was in the last picture, in pixels, without the two frames' shifts. That is right for all that stands still. What
     moves with the player is the hard case: with the view fixed to a cab's seat, the cab's inside keeps its place in
     the picture while the world goes by. The mod knows the seat's place and turn in both frames, so pixels nearer than
     2.5 m (1.1 m on the dirt bike, fixed to the rider) then get a second matrix, which takes a point as fixed to the
     seat (a guess of what is the cab's inside, by
     depth alone: a long bonnet is beyond it, the ground beside an open cab within it). What moves on its own (other
     machines, the player's machine seen from behind, a boom, a bucket, the walker's hands) gets the motion of something
     that stands still, which is wrong; DLSS then finds that the history does not fit and drops it there, which leaves
     those pixels unsmoothed or with a short trail. To do better the mod would have to draw every moving thing again
     with its last place, which it does not. **History:** DLSS keeps its own, one for each eye (two DLSS features). It
     is told to start anew (`fresh`) when an eye has no frame just before it: after a frame without the eye, a quarter
     of a second without a picture, another kind of view (fixed to the seat or not, on foot or not), or a jump of the
     camera by more than 3 m or over a quarter turn (`isCut`). **Exposure:** none; the picture is as shown. When it
     runs: both eyes are smoothed once the game has sent its commands to the graphics card, just before the headset's
     copy, in one command list of the mod's own on the game's queue (`src/stereo/frame_smoothing.cpp`, with
     `src/xr/queue_commands.cpp`, which the headset's copy uses too). DLSS changes the list's state as it likes, which
     rules out the game's own commands. For each eye the list has: the picture, the depth copy and the smoothed picture
     taken from the state SDL leaves them in (ALL_SHADER_RESOURCE, as they can be sampled) to the ones a compute shader
     reads and writes; the motion pass; DLSS (`src/stereo/dlss.cpp`); and the states back. The headset then takes the
     smoothed pictures. The game's window is drawn before that list runs, so it shows the dominant eye's smoothed
     picture of the frame before. Cost: nothing while it is off, and until the setting or its key first asks for it: NGX
     is not started, nothing is made, no picture is shifted. When DLAA is the player's choice, NGX starts with the game
     (2.5 s, it loads and checks 59 MB; when the key first gets to it in play, the picture stands still that long,
     once), and DLSS is made at the first frame (0.1 s). In a frame, measured in the fake game at a Valve Index's 2848 x
     3168 for each eye on an RTX 4090 (`DTVR_FAKE_EYE`, `AGENTS.md`): 2.4 ms of the graphics card for both eyes, with
     the two copies of depth and the two motion passes (2.62 ms a frame against 0.26 without; SMAA 0.33), and 0.2 ms of
     the processor to record the list. NVIDIA's own figures put older RTX cards at several times that. Memory: 663 MB
     that DLSS holds, and 180 MB of the mod's textures (two depth copies, two smoothed pictures, one image of motion).
     They stay once made, also while the key has switched it off. When anything fails (no NVIDIA card, an old driver,
     the DLL missing, a depth image of another kind, an error of NGX) the log says so once, under `dlss:`, nothing is
     shifted, and the eyes are shown as the game drew them, with its FXAA: as without the setting. Drawing fewer pixels
     and letting DLSS enlarge the picture is item 8.
  8. *Fewer pixels, enlarged:* four more choices of the same setting (`smoothing = dlss_ultra`, `dlss_quality`,
     `dlss_balanced`, `dlss_performance`), on NVIDIA RTX graphics cards only: NVIDIA's DLSS as it is known from flat
     games, and Ultra Quality at 0.77 of each side, a size of the mod's own (`Dlss::bestSize`); after DLAA the key goes
     through every DLSS, Ultra Quality to Performance, and names it; when the game started without DLSS, with the
     textures' samplers as they were. The game
     draws each eye with fewer pixels, and DLSS makes the picture of the full size of them, smoothed over frames as DLAA
     does: item 7's command list, with a smaller scene and smoothed pictures of the full size. **The sizes:** the size
     shown is the headset's times the `resolution` setting, as without DLSS (`StereoView::shownSize`). The size drawn is
     the one DLSS names as its best for the mode and the size shown (`Dlss::bestSize`: asked of NGX, once for each mode
     and size, not worked out by the mod), each side made even (`drawnSize` in `src/stereo/enlarging.cpp`). For a Valve
     Index's 2848 x 3168: 1900 x 2112 with Quality (two thirds of each side, 44 % of the pixels), 1652 x 1838 with
     Balanced (58 % of each side, 34 % of the pixels) and 1424 x 1584 with Performance (half of each side, 25 % of the
     pixels). The game's resize function is given that size (item 4), so everything the game draws for an eye has it:
     the scene, its depth, its outlines, its post-processing. The mod's eye textures, its depth copies and its image of
     motion follow the picture, as at every change of the scene's size. **What DLSS is given:** the picture, the depth
     and the motion at the size drawn; the motion in pixels of that size (a scale of 1) and the frame's shift in pixels
     of that size; the smoothed picture it writes has the size shown. **The shifts:** an enlarged picture needs more of
     them before they repeat, so that every pixel shown is covered as often. NVIDIA's guide asks for 8 times the pixels
     shown for each pixel drawn (`shiftCount`): 18 with Quality, 24 with Balanced, 32 with Performance, where DLAA keeps
     its 16. In the fake game a wall's stripes came out clearest and steadiest with the shift told in pixels of the size
     drawn and with DLAA's sign; told in pixels of the size shown, the other way round or not at all, more of the wall's
     pixels were mixed and two pictures ten frames apart differed more (`tests/fake_game/fake_game.cpp` has the
     numbers). **The detail of textures:** the graphics card picks how fine it reads a texture by the pixels drawn,
     which would give the enlarged picture the blurrier textures of a small one. So the game's texture samplers get the
     base 2 logarithm of the width drawn over the width shown added to their mip bias, as NVIDIA's guide says
     (`textureBias`): -0.58 with Quality, -0.79 with Balanced, -1 with Performance. A sampler cannot be changed once it
     is made, so that is done where the game makes its samplers (`createSampler` in `src/mod/sdl_hooks.cpp`, for the
     same samplers as the anisotropic filtering), which is at its start: **DLSS is a choice the game starts with.**
     `StereoView::prepareEnlarging` works the bias out when the mod starts, if DLSS is the setting and runs on the
     graphics card; otherwise it is 0 and no sampler is changed for it. **The key for the smoothing** gets to the DLSS
     the game started with, after DLAA, and to no other: off, SMAA, TAA, DLAA, that DLSS, off. When the game started
     with another choice, the key leaves DLSS out. With the key the size the game draws at changes from one frame to the
     next, which the game and the mod handle as when the headset is put on: the game makes its images anew, the mod its
     eye textures, its depth copies and DLSS (0.1 s). The fake game went four times round that way, by hand, without a
     fault. The samplers keep their bias through the round, so with off, SMAA and DLAA the textures are then read finer
     than the game means them to be, which may show as shimmering far away. **What follows the size:** the lenses'
     hidden area is told in the eye's own edges, not in pixels, and goes into the smaller depth image as before; the
     dominant eye's corners are made black in the smaller picture, before DLSS. The headset takes the smoothed pictures,
     and its images follow their size (`Swapchain::fit`). The game's window shows the dominant eye's smoothed picture of
     the frame before, which is larger than the game's own, so the part of it to show is worked out in the pixels of the
     picture that is shown (`StereoView::windowBlit`). The interface, the cursor and the messages are on panels of their
     own, at the window's size. **What does not:** the game draws its outlines in the smaller picture, at the width the
     mod works out as before, in pixels of that picture, and DLSS enlarges them with the rest: on the picture shown they
     are wider than without DLSS, by the picture's enlarging, unless the game's own width goes by the size of its scene,
     which only the headset can tell. The game's bloom and tone mapping are in the picture DLSS gets, as with DLAA. In a
     frame whose picture does not have the size DLSS was told, as in the frame of a change, nothing is smoothed and the
     headset is shown the picture as it was drawn; after a second of such frames DLSS is off until the game ends, and
     the log says so. **Cost,** measured in the fake game at 2848 x 3168 for each eye on an RTX 4090, with SteamVR
     running beside it: the graphics card's time of a whole frame, as the median of 195 frames and, in brackets, the
     quietest tenth of them. Off 0.23 ms (0.20), SMAA 0.34 (0.33), DLAA 3.0 (2.5), DLSS Quality 2.6 (2.25), Balanced 2.6
     (2.2), Performance 3.4 (2.8). So DLSS itself costs about what DLAA costs: its work goes by the pixels it writes,
     not by those it reads. Performance cost more than Quality with NVIDIA's own model for it, M, and 992 MB of the
     card's memory against 663: every choice now has the model of DLAA, Quality and Balanced, K, and Performance is the
     cheapest, 2.57 ms in the bench against Quality's 2.65 (`src/stereo/dlss.cpp`). The fake game's
     scene costs next to nothing at any size, so these numbers do not show what DLSS is for. That is the game's own
     drawing, 3 to 4 ms for both eyes of this size on that card, of which the part that goes by the pixels drawn falls
     to 44 % with Quality and to 25 % with Performance; how large that part is has not been measured, as it needs the
     game. At best, by these numbers, DLSS Quality costs about as much as no smoothing at all on that card, and 2 ms
     less than DLAA. On a slower RTX card DLSS's own share is several times as large; a lower `resolution` makes it
     smaller, as it goes by the size shown. The processor's time is DLAA's, 0.05 to 0.1 ms more than off, to record the
     list. The mod's own textures: 120 MB with Quality, 108 MB with Balanced, 99 MB with Performance (two depth copies
     and the image of motion at the size drawn, two smoothed pictures at the size shown), where DLAA has 180 MB. With
     any other setting it costs nothing: NGX is not started for it, no sampler is changed, the scene keeps its size. Not
     tested in the game or a headset yet.
  9. *Smoothing over frames, the mod's own (TAA):* one more choice of the same setting (`smoothing = taa`), off by
     default, on every graphics card: no vendor's software. It steadies what crawls and flickers while the head moves,
     as DLAA does (item 7), for a seventh of DLAA's cost. It is given the same of each eye as DLSS, by the same code
     (`src/stereo/frame_smoothing.cpp`): the picture drawn with the frame's shift, one of 16, and without the game's
     FXAA; the copy of the eye's depth image; and the eye's camera in this frame and the last, as the two matrices of
     item 7 (for what stands still, and for what moves with the cab's seat, nearer than 2.5 m), with the same frames
     told as fresh. What makes the smoothed picture is chosen for each frame (`FrameMode`: the mod's own pass, or DLSS
     in one of its modes); the textures are made again when that changes, as with the key. **The pass**
     (`src/stereo/taa.cpp`, `taa.hlsl`): one compute shader over each eye's picture, in the mod's command list after the
     game's commands, where DLSS runs. It needs no image of motion: it works out where a pixel's point was from the
     depth and the matrices itself, so the motion pass is left out. For each pixel: (1) *this frame's colour:* the nine
     pixels around it, each weighed by how far its middle is from the pixel's once the frame's shift is taken off (a
     bell curve 0.4 pixels wide; the six weights are worked out once a frame, `sampleWeights`), so the result does not
     shake with the shifts. (2) *Where its point was:* by the nearest depth of the pixel and the four beside it, so that
     an edge's pixels go with the edge. (3) *The last result there,* read between its pixels with a cubic curve over 4 x
     4 of them, as five mixes of four (Jimenez 2016); the curve is a little sharper than Catmull-Rom's (-0.75 where that
     has -0.5), which keeps stripes four pixels wide at 0.97 of their contrast for 0.88, and still makes no detail
     stronger than it was. (4) *Held to this frame's colours:* the last colour is brought into a box around the mean of
     the nine colours, one deviation each way and within their least and most (variance clipping, Salvi 2016), along the
     line from the box's middle. A colour that belongs to something else, as where a machine has moved on, is gone at
     once on a plain surface. (5) *Dropped where it was hidden:* the mod keeps the last frame's depth copy too; where
     the farthest of the four depths around the point's last place is nearer than 0.9 of the point's own distance then,
     something stood before it, and the last result counts less, at 0.75 not at all. (6) *The mix:* a twentieth of this
     frame where nothing moves, a tenth from a pixel a frame on, up to three tenths at 40 pixels a frame, and all of it
     where there is no last result: hidden, outside the picture, or a fresh frame. Each colour counts less the brighter
     it is (Karis 2014), against the flicker of a thin bright line. (7) *Rounded with noise:* the picture has 8 bits a
     colour, and so has the last result; a mix of a twentieth moves a colour by less than half a step when the two are
     within ten steps, and plain rounding would leave it there for ever, as the faint shape of a shadow that has moved
     on. So each colour is rounded up or down by chance, as often as the rest is large (interleaved gradient noise,
     another in each frame). **The colour space:** the bytes' own sRGB values, as luma and two differences of colour
     (YCoCg), for the box and the mix alike. sRGB values are near what the eye takes as even steps, so the box and the
     weights mean the same in the dark and in the light and the 8 bits are spent evenly; a mix in linear light would be
     truer to the light of a thin bright line, and banded in the dark. **No sharpening pass:** the curve of (3) is what
     keeps the picture sharp in motion; a pass of its own would be a second write of both eyes, and a second smoothed
     picture to keep. **History:** the result is its own history: two smoothed pictures for each eye, written in turn,
     and two depth copies in turn. The headset takes the one just written, the game's window the one of the frame
     before; its alpha is the picture's. The lenses' hidden area (depth 1) is passed on as it is, with one read and one
     write. **The sums** are in `src/stereo/taa_maths.h`, one number at a time, in what HLSL and C++ both read: the
     shader includes the file, and so do the unit tests (`tests/taa_test.cpp`), which then test the shader's own sums.
     **Cost:** nothing while it is off: its pipeline is made when the setting or the key first asks for it
     (milliseconds), its textures at the first frame, and without it no picture is shifted. In a frame, measured in the
     fake game at 2848 x 3168 for each eye on an RTX 4090, with SteamVR running beside it, as in item 8 (the median of
     some 180 frames and the quietest tenth): 0.61 ms (0.60) for the whole frame, where off has 0.27 (0.23), SMAA 0.34
     (0.33) and DLAA 2.63 (2.44). So 0.35 ms for both eyes, of which 0.15 ms are the two copies of depth and the writing
     of two pictures (measured with a pass that only copies), and 0.2 ms the pass's own work: 20 reads a pixel (nine of
     the picture, five of depth, five mixes of the last result, the four last depths in one). The processor: 0.03 to
     0.05 ms more than off, to record the list. Memory: 275 MB of textures at that size (four depth copies and four
     pictures), and nothing else. **In the fake game** (`dtvr_fake_game_taa`, which runs on CI: Windows' software
     graphics card gives the same numbers): a striped wall that stands has 291 pixels between light and dark where DLAA
     has 299, and two pictures ten frames apart differ by 0.21 of 255 (DLAA 0.17); once the camera moves by more than a
     pixel a frame the wall has 190 such pixels (DLAA 164): a little softer in motion. A wall that moves on its own by a
     pixel a frame, which the mod takes for standing, leaves no trail: 1517 pixels have its colours, 1499 while it
     stood; its stripes are softer while it moves (464 pixels between them). **Known weak points:** what moves on its
     own (other machines, the player's machine seen from behind while it drives, a boom, a bucket) has the camera's
     motion only, as with DLAA; the box keeps it from leaving a trail, but it is softer while it moves, and a line a
     pixel wide on it may fade, where DLAA is expected to do better. The 2.5 m of the cab are DLAA's guess. When
     anything fails (no pass, no textures, a picture that is not of 8 bits a colour, a depth image of another kind) the
     log says so once, under `taa:`, nothing is shifted, and the eyes are shown as the game drew them. Not tested in the
     game or a headset yet.
  10. *AMD FSR:* four more choices of the same setting (`smoothing = fsr_native`, `fsr_quality`, `fsr_balanced`,
     `fsr_performance`), on every graphics card: AMD's FSR at the picture's own size (Native AA, as DLAA) or from a
     picture drawn with fewer pixels, which it enlarges (as DLSS: item 8, with AMD's ratios of each side, 1.5, 1.7 and
     2, `fsrBestSize` in `src/stereo/enlarging.cpp`, each side made even). It comes from AMD's FSR SDK, v2.4.0 (MIT,
     every file, its signed DLLs too), pinned by a commit and each file's hash in `CMakeLists.txt`: five headers, the
     loader `amd_fidelityfx_loader_dx12.dll` and the upscaler `amd_fidelityfx_upscaler_dx12.dll` (58 MB), which go
     beside the mod. `src/stereo/fsr.cpp` loads both by their full path only when an FSR choice is asked for, the
     upscaler first so that the loader takes it and no other of its name, and calls AMD's five functions by their
     addresses: no import library. The API takes the newest FSR the graphics card can run, without being told: FSR 4
     on an AMD Radeon RX 6000 or newer, FSR 3.1 on any other card, NVIDIA's and Intel's too; the log names the versions
     it can run and the one that runs (`fsr:`). It is given what DLSS is given, by the same code
     (`FrameSmoothing::recordUpscale`, `src/stereo/upscale_picture.h`): the 8-bit picture, told as sRGB values (AMD's
     flags for a picture after the tone mapping), the depth copy (reversed; SDL's typeless textures are told as typed,
     as FSR makes its views with their formats), the motion of item 7 and the frame's shift, with DLSS's signs, in
     pixels of the size drawn. FSR needs besides what DLSS does without: the camera's near and far plane, from how the
     depth tells distance (`describeCamera`), the angle the view spans upright, and the time since the eye's last
     picture. One FSR context for each eye, each with its own history, made at the first picture and again for another
     size or mode, once the frame smoothing has waited for the graphics card; a change of the far plane alone keeps
     them, with the depth's kind they were made with, as nothing waited then. No exposure, no
     sharpening, no masks for transparent things (FSR 4 needs none; FSR 3.1 may smear such things a little more). The
     textures' mip bias is NVIDIA's (item 8): AMD asks for a level finer still. In the fake game (`dtvr_fake_game_fsr`,
     FSR 3.1.6 on an RTX 4090; skipped where FSR cannot run, as on CI's software card) a striped wall that stands has
     258 pixels between light and dark where DLAA has 287, and two pictures ten frames apart differ by 0.24 of 255 (DLAA
     0.21); once the camera moves, 176 (DLAA 169). With the shift's other sign the moving wall blurred (220); the
     motion's other sign made little difference (186), as FSR drops a history that does not fit, so the motion's sign
     rests on AMD's documents (from this frame's pixel to its place in the last, as DLSS) and is to be watched in the
     headset. **Cost,** measured in the bench at 2848 x 3168 for each eye on an RTX 4090 (FSR 3.1.6), the graphics
     card's time of a whole frame, median, with SteamVR's compositor beside it: DLAA 3.03 ms, FSR Native AA 2.54, FSR
     Quality 1.74, FSR Performance 1.45; FSR itself 0.98 ms an eye with Native AA, 0.67 with Quality, 0.55 with
     Performance, where DLAA is 1.23. FSR 4 on AMD cards: AMD's own figures put it at some 3 ms for both eyes on an RX
     9070 XT and some 7 ms on the RX 6000 and 7000 cards; not measured, as no AMD card was at hand. With any other
     setting it costs nothing: the DLLs are not loaded. When anything fails (the DLLs missing, no FSR for the card,
     Windows' software graphics card, as on CI, an error of the API) the log says so once, under `fsr:`, and the eyes
     are shown as the game drew them. Not tested in the game or a headset yet.

  The headset sets the rhythm: each frame begins, and waits, where the game asks for its window image or draws the
  scene, whichever comes first. The window shows the player's dominant eye, drawn last (a setting, the right one by
  default): where the game copies its picture into its window, the mod takes the largest part of the eye with the
  window's shape, around where the eye looks straight ahead (`src/stereo/mirror_crop.cpp`), so it is not stretched
  (an eye of the Valve Index is taller than wide). The player can choose instead (`monitor_view`, for streamers): all
  of that eye, in its own shape and with its whole field of view, as large as the window has room for, the rest of it
  cleared to black by the same copy (`wholeInside` in `src/stereo/mirror_crop.cpp`; a monitor 1080 pixels high shows a
  Valve Index's eye at a third of its size, by one filtered copy, so its thinnest lines may shimmer); both
  eyes side by side, the other eye copied into its half of the window first (one copy more, of the picture the headset
  gets, smoothed or not; its hidden corners blackened as the dominant eye's), each half cut to its own shape
  (`windowHalves` in `src/stereo/mirror_crop.cpp`); or nothing: the game's copy is left out and the window cleared to
  black as its commands go (`blackenWindow`), so the game's interface, drawn onto the window after the copy, is not
  shown either (product owner, 2026-12-23: Off still showed the HUD); one clear of the window where the copy was a pass
  over it. **The Streamer View** (`streamer`, `src/stereo/stereo_streamer.cpp`) is what the player sees as a
  monitor shows a game (product owner, 2026-12-27): it takes one more run of the game's renderer in each frame, before
  the eyes'. Its view is placed as an eye's (`headView` in `src/stereo/eye_camera.cpp`, unit tested): from the middle of
  the two eyes, where the head looks and as it leans, on the same steadied camera, so it moves exactly as the headset's
  view does; with the game's own field of view upright and the window's shape. The player's figure is left out as in the
  eyes, and there is no lens mask. The game's images have an eye's shape and size, and are not made anew twice a frame:
  in this run each of them, and each half of it down to the bloom's last, is replaced by a copy of the window's size,
  halved as often (`src/stereo/sized_images.cpp`, by the hooks of `src/stereo/image_redirect.cpp`), so the window gets a
  pixel for each of its own, whatever Render Scale, DLSS or FSR have the eyes drawn at. That this gives the game's
  picture was read in its census (nine passes of the eye, which draw into such images and read only them, no copy among
  them) and in its shaders: none asks a texture for its size or reads one by a pixel's place, and the sizes the passes
  over the whole picture step by are five pairs of the view block, which get the copies' (`resizePictures`); the lights
  are found by the game's own view, not by the pixel (above). A viewport or a scissor the game sets is scaled. A copy, a
  blit, an upload or a compute pass that names one of these images could not be: the picture is then given up, the
  monitor shows the dominant eye and the log says so, until the choice is made again. **Its smoothing** is a choice of
  its own, **Streamer View Anti-Aliasing** (`streamer_smoothing`: `taa` by default, `smaa` or `off`), as a video shows
  other faults than a headset: the mod's own two smoothings run on this picture as on an eye's, with an `EdgeSmoothing`
  and a `FrameSmoothing` of their own, so a history of its own at the window's size (`SmoothedPictures::streamer`). SMAA
  is in the game's commands; TAA mixes once they are on their way (`mixStreamer`), so the window shows the frame
  before's picture. Off is the game's own FXAA, where the game has it on. There is no DLAA or FSR for it: each would
  keep some 500 MB more, and the vendors' libraries are made once, for the two eyes. The copies are some 320 MB at 3840
  x 2160 (estimated from the census; the log says it), made with this choice only, again when the window's size changes.
  Its cost is in `docs/performance.md`: with it the renderer runs three times a frame, or twice with One Run, which is
  why it is a choice and says so. In a frame without it, as the first, the dominant eye is shown. The marks the game's
  interface puts over things are placed by the game's own camera, so they are beside them here as in the other choices.
  Not tried in the game yet. The game's interface goes on top in all but Off, and the settings menu, while open, over
  all of them (`src/menu/menu.h`). While the headset is off, the game draws for its window, at the window's size. When
  tracking is lost, the eyes stay where they were last, and still turn with the head if that is known.
- **Interface:** the game draws its menus, dialogs and HUD last, with Dear ImGui, onto the image of its window. The mod
  repeats each of those SDL calls at once in commands of its own, which draw on a transparent picture of the window's
  size (`src/ui/interface_mirror.cpp`). So the monitor keeps its interface, and the headset gets one without the scene.
  The OpenXR runtime shows it as a panel fixed in the room, 1.8 m wide, 1.5 m ahead of where the player last recentered;
  it draws panels sharper than a picture inside the eyes' images would be. The mouse cursor is a second, small panel
  just in front, at the mouse's place in the window; its picture never changes, so it goes to the headset's images
  once, and the runtime shows it from there. It is there when the game shows Windows' cursor; in play the game
  hides that one and may draw its own, which is part of the interface. Both also show without a scene, as while loading.
- **Messages:** when a key of the mod, the game's Change view or its Look behind changes something (recentering, first
  person, the level horizon, the smoothing, a mirror turned, the camera offset put back), a short message shows for two
  seconds (`src/ui/key_message.cpp`). A sentence on the headset's connection (looked for, none found, lost, VR
  closed...: `connectionWords` in `src/xr/connection_words.h`, with the VR software's name when known) shows for nine,
  but for two when the player has just left VR by the key, on the window, once the game draws a scene: while it loads,
  its window may be black. Its picture is drawn on the processor with Windows' own font, white on a dark plate, a long
  one on two lines, only when a message changes (`src/ui/message_image.cpp`), and sent to the graphics card in commands
  of its own; the frames only show it. Its words are the launcher's language files, in the player's language
  (`src/mod/mod_texts.cpp`). A mirror's turn, and the camera offset in the Camera tab, are told as "11° left, 2° down"
  (`turnWords` and `offsetWords` in `src/common/direction_words.h`, unit tested): each direction a text of its own with
  the number in it, never a minus sign, one that rounds to nothing left out. *The notice while the headset is off*
  (`followVrNotice` in `src/stereo/stereo_connection.cpp`): with a headset connected that has not shown the game for two
  seconds, and no menu open, the window says that VR is on, that the game runs better with the headset on, and which key
  goes to the desktop: SteamVR then holds the game to half the headset's rate, 45 frames a second at 90 Hz. It stays
  until the headset is put on or VR is left, at the top of the window, under the performance view (`windowNoticePlace`
  in `src/ui/panel_layout.cpp`, unit tested), with a picture of its own beside the message's. In the headset a message
  is a panel fixed to the head, 1 m ahead and 0.21 m below the middle of the view, in front of the interface's panel,
  which the headset copies once; 0.3 m wide: 0.8 m was far too big in a headset. Flat, launched so or with the headset
  off, the same picture goes on the window, over everything the game drew, its interface too
  (`src/ui/window_message.cpp`): as the game submits the commands that draw its window (`StereoView::submitting`), one
  render pass of the mod's own on the window's image for all that shows, the notice too, a viewport for each, the
  message's a fifteenth of the window's height and in shape, its middle three quarters of the way down
  (`windowMessagePlace` in `src/ui/panel_layout.cpp`), one triangle with the picture mixed by its alpha
  (`src/ui/window_message.hlsl`); the pipeline is made at the first message, for the window's format. Cost: nothing
  while no message shows (a comparison as the game submits, two more for the notice); while one shows, one pass over
  some 40 000 pixels at 1080p, a few microseconds of the graphics card.
- **The panels** keep their place in the list the headset gets (the interface, the cursor, a message), as it keeps
  one picture for each; a panel can be fixed to the head (OpenXR's view space).
  The mod's own pictures go to the graphics card once, when they change (`src/ui/panel_picture.cpp`).
- **The view in a cab** is at a fixed place above the driver's seat, and looks where the seat does. The game's own cab
  camera is not used for it: that one is on the driver's head, which the mouse turns and slides by up to 24 cm.
  - *The seat* is found through the driver the game draws (`src/stereo/figure_finder.cpp`). A figure comes with one
    matrix for the whole of it, then its joints; the head only moves joints, so the matrix is the place on the seat. The
    driver is the figure whose head is at the game's camera. Once found, its place is read from the game's memory. The
    seat needs no name, shape or address of a machine, so new and modded machines work too.
  - *In time:* the game tells the seat's place while it draws, when the view is settled already. But it keeps the place
    and the turn of what it draws in a list in its memory, before it draws. So just after getting in, the mod learns
    where (`src/stereo/figure_memory.cpp`): its renderer runs once more in each frame, before the eyes, looking straight
    down at the driver, and what that draws into images of the scene's size is dropped (`StereoView::figureNow`). With
    the seat from that, the mod looks for the same numbers in that list, found in the game's code at start
    (`findDrawList` in `src/gamedata/player_places.cpp`; `docs/game-memory.md`), a few hundred kilobytes in one frame;
    only where it is not there, or not found, through all of the game's memory, 4 MB in a frame, which took seconds.
    Better still, the game keeps a table of the figures it draws, with the walker each one is and its entry in the list
    (`findFigures`): the player's entry is read there with no search, as soon as it was the drawn figure in one frame,
    as it is never a copy from the frame before. Otherwise it takes a place that was right before the drawing in 20
    frames. While parked, a place that is a frame behind looks right too; it shows in the first frame in which the
    machine moves. From then on it only reads there. Each frame it compares that with the driver the eyes' drawing
    shows, and learns again when they differ, as when the game puts its list in another order. If it finds nothing, it
    goes on asking the renderer. No address is built in, only that the turn is 64 bytes before the place. Working the
    place out from the frames before was tried: the game's frames are not evenly long, and the cab jittered.
  - *The view* (`src/stereo/seat_view.cpp`) takes its height above the seat from the driver in the first 0.1 s after
    getting in, as it differs between machines, and keeps it. The mod remembers it for each kind of machine while the
    game runs, so the next time in that kind the view is in its place from the first frame, the player's offset too.
    It is the Cab Camera setting's **Fixed Seat**, kept for each mode (`ModeSettings::seatCamera`, `cab_camera_vr` and
    `cab_camera_desktop`: `seat` or `game`, by default `seat` in VR and `game` on the desktop; test session 3 and the
    product owner, 2026-12-24). With **Game's Own** in the mode played, `StereoView::steadyCamera` gives the seat view
    no seat: the view is the game's own cab camera, on the driver's head, as behind a machine (in VR the head's moves on
    top of it), and Free Look in Cab, Hide Driver Body and the camera offset, all built on the fixed view, do nothing;
    the tabs grey the first two in that mode's column. The game's camera still does not follow the bucket: the mod turns
    that off for the whole game at its start (`src/gamedata/bucket_follow.cpp`). Cost: one flag read a frame; with the
    game's camera, the driver is looked for only with the Enhanced Mirrors, for where the mirrors are placed from
    (`StereoView::seatForMirrors`, below).
  - *Looking around* with the mouse, the gamepad or the arrow keys turns the view in its place
    (`src/stereo/look_around.cpp`), as an option. It turns as far as the game turns its own camera against the seat, so
    the game's sensitivity, inverted axes and limits count; but only while the player does it, and only in the direction
    the player does it, sideways or up and down (`src/stereo/look_input.cpp`), as a bending loader turns that camera by
    itself. The game can give the right stick to a control instead, such as the bucket: when the stick is up or down,
    the camera has to tilt by more than 3.7 degrees in a quarter of a second to count as the player's. By itself it
    tilted by up to 3.3, as it lags behind a machine that pitches, and about 1.7 with the bucket. What was followed
    until that is clear is taken back. The mouse does not count while a button is held, as it works a control then, nor
    while the game shows a cursor. Recentering looks ahead again, and so does a tap of the game's Look behind (below).
  - *The bucket:* the game's cab camera also follows it up and down, seen in the large loader by up to 19 degrees, just
    when the stick works it. The mod changes `cab.follow_share` to 0 as the game reads it
    (`src/gamedata/bucket_follow.cpp`), so "Cab follows the bucket" does nothing with the mod: with a hook on the
    function that reads one setting, or, in a build of the game without one, on the function that reads them all. The
    large loader's half turn to the side is in the game's code and stays, but the view does not follow it.
  - *The player* can move the view from there with the six keys above the arrows, and put it back by holding F5
    (`src/stereo/eye_mover.cpp`). It is kept for each kind of machine (`src/common/machine_values.h`), apart in VR and
    on the desktop, known by the name of the machine the player controls in the game's world
    (`src/gamedata/player_machine.cpp`): `large_loader_2` is a `large_loader`, as the game's F8 dump says. The game's
    own check whether the player walks reads that from the world the renderer is given; the mod finds that check in the
    game's code (`src/gamedata/player_places.cpp`), so the places may move with an update; `docs/game-memory.md` says
    how to find them again. The log names the machine on getting in.
  - *The driver* is not drawn for the eyes, as an option: the game's draw calls between the constants of that figure and
    those of the next object are left out, in images of the scene's size only. So it keeps its shadow, and is in the
    mirrors. An object in the very place of the figure is part of it, as the game gives the joints with the first part
    only (a guess: the driver stayed whole in the first headset test). A second after the view is on the figure, the
    log says how many draws were left out.
  - *Without a driver*, which a mod may leave out, the view is the game's camera, and the log says which it is.
  - *The seat's bounce* (**Seat Motion**, `seat_travel_vr` off and `seat_travel_desktop` on by default; product owner,
    2026-12-24): the driver sits on the part that bounces, so it shows with either Cab Camera. Off, the mod changes
    `seat_travel` to 0 as the game reads its machines' data (`src/gamedata/driver_seat.cpp`), on several threads: the
    choice is an atomic. The function that reads it is found by the names of the values it is called with. The game
    reads its machines as it starts (some 4 seconds after its graphics device is made, in the logs) and mods again at
    RELOAD on its Mods page, never while a site is open (its modding manual), so the value cannot follow the headset:
    the choice is that of the mode the game started in, VR with the headset connected by then, else the desktop, set as
    the graphics device is made (`chooseSeat` in `src/mod/sdl_hooks.cpp`) and kept until the game ends, also when a
    headset connects later or the player switches between VR and the desktop, as the setting's tooltip says. At a RELOAD
    too: else some machines would bounce and others not. The hook is left out when nothing asks for a still seat
    (`mayHoldSeat` in `src/common/settings.h`). Cost: nothing in a frame; one load for each value read of a machine.
- **Sharper textures at a slant:** with the setting `anisotropic` (on by default), each sampler the game makes for
  its textures, filtered with mipmaps and not comparing depth, filters at 16 times anisotropy (`createSampler` in
  `src/mod/sdl_hooks.cpp`): the ground ahead stays sharp. Set once as the game makes its samplers, nothing in a frame;
  a little of the graphics card's time where the textures are seen at a slant.
- **Mirrors:** the game draws up to three mirrors for each camera it is given, so for each eye: before the scene, each
  mirror's picture in a pass of its own, 256 x 256 pixels, by a camera behind the glass that looks out through it; then
  the pictures side by side in one image, where each glass of the scene looks its points up with the matrices of a block
  of its own (`MR`, 384 bytes: three view-projections, centres, normals and axes). The first fix of the mirrors is
  always on: the objects in a mirror's picture are left as the game made them, not moved with the eye's. All that
  follows is the player's **Enhanced Mirrors** (`improved_mirrors`, off by default, as mirrors in depth cost more: the
  player's to turn on). Off, the mod installs no hook on the mirrors' functions, copies no block of their passes,
  changes nothing in their pictures and leaves the mirror keys to the game, so it costs nothing.
  - *A camera that sees what the mirror shows, and no more.* The game's camera for a mirror is at c - k (c - E'), c
    being the glass's centre, E' the eye's reflection in it and k one over how much wider than flat the mirror shows.
    What the mod shows in a mirror, turned, curved and from each eye's own place, is another picture than that camera's.
    Until 2026-12-27 the mod had the game draw every mirror five times as wide as shown, so that whatever it showed had
    been drawn: 130 to 150 degrees across, and nearly the whole site three times over. Now the game's function that
    makes a mirror's camera is hooked (`src/gamedata/mirror_hook.cpp`; `docs/game-memory.md`, "The machines' mirrors"),
    and `src/stereo/mirror_cone.cpp` (pure, unit tested) works out the camera the mirror needs: the one farthest behind
    the glass, from 2.5 cm to 1 m, whose pyramid through the glass still holds everything the mirror shows to every eye
    that looks into it, out to 2000 m, with a tenth more to each side. The game's own function is then called with the
    glass moved to where a flat mirror's camera falls on that place, and the matrices are moved back, so the game's own
    code makes them, cut and depth included. The pickup's left mirror is 76 degrees across that way, and its three
    mirrors take 511 draws a frame where they took 5226. *Cost:* twelve halvings a mirror and run of the renderer, some
    5 microseconds on the processor.
  - *What a mirror shows* is made of the game's picture by changing its view-projection M to M T, for a T that keeps the
    glass's plane, so that the glass still finds its points where the game expects them (`src/stereo/mirror_turn.h`,
    unit tested). The game's own wide mirror moves its camera towards the glass, so from two eyes the world in it is at
    a distance that changes with the eye's, and moves a third as much as the head (in a headset: "when I get closer to
    the mirror stuff looks like it is going further"). T takes the camera to the reflection of the eye the picture is
    for (a strain along E' - c), squeezes the world towards the glass as a convex mirror does (a point d in front of it
    is seen at f d / (d + f) behind it, f / (d + f) as large, f such that from 1 m far things look as small as in a
    mirror this many times as wide as a flat one), and turns it by twice the player's turn of the glass about the
    glass's own axes. The game cuts off what is behind its glass's plane, which with a turned mirror cut a wedge of the
    world away; so T also maps the turned glass's plane onto the glass's, moving no point off its line from E', as an
    oblique near plane does. In the mirror's pass every block gets the change (`src/stereo/mirror_pass.cpp`): the view
    block's matrix and its inverse, the machine parts' block with the matrix alone, and single objects' matrix times
    their place, told by the matrix's inverse (`otherPicture_` in `src/stereo/stereo_view.cpp`); the eye's own
    correction of such products stays out of a mirror's picture (`Picture` in `src/stereo/game_camera.h`).
  - *Which mirror a pass draws* is known from the hook: `MirrorPictures` (`src/stereo/mirror_pictures.cpp`) keeps, for
    each run of the renderer, the glass of every camera the game made and the view-projection it gave, and a pass is the
    mirror whose matrix its first view block has, to a ten-thousandth of its largest value.
  - *How wide.* The **Mirror Field of View** (`mirror_view_vr` and `mirror_view_desktop`, 250 % by default) is a share
    of the game's own widening, which the game's function is given with each camera (`mirrorWidth` in
    `src/common/settings.h`). It changes at once, wider too; the game's own settings of it are not touched. *The outside
    mirror farther from the driver is curved more* (`src/stereo/mirror_fit.cpp`, unit tested), as the passenger's mirror
    of a real pickup is, since the same glass shows less from farther away: of a machine's left and right mirror, the
    one that shows the most keeps the player's width, and the other is widened, twice at most, until it shows as much.
    It is measured from the driver's eyes when upright on the seat and kept until the player takes another machine, so
    leaning changes nothing.
  - *One mirror a frame, in turn* (`src/stereo/mirror_rota.cpp`, unit tested). A mirror's pass is a scene of its own, on
    the processor and on the graphics card. So with more than one in sight the game draws one of them in each frame:
    each every third frame with three, every second with two. A mirror that has no picture to show, as it was not in
    sight in the last frame, is drawn at once, also beside the one whose turn it is, and so is one passed over for more
    frames than there are mirrors. The runs of the renderer in one frame draw the same mirror, so both eyes see it at
    the same moment. The game's function that draws its mirrors is hooked (`src/gamedata/mirror_draw_hook.cpp`) and
    called once for each mirror to draw, with the game's list cut down to that one; its function that picks the
    machines' parts a camera sees is told that a mirror left out sees none, so nothing is picked for it. A machine with
    one mirror has it drawn in every frame. *The others keep their picture* (`src/stereo/mirror_keeper.cpp`): the game
    clears the image with the pictures side by side in each run, so after a mirror is drawn its picture is copied into a
    texture of the mod's, one for each viewer (the two eyes and the Streamer View), and once the mirrors are drawn every
    picture in sight is copied back to its place, in One Run into the other eye's image too. A glass then looks its
    points up in a picture one or two frames old with this frame's matrix, so the mirror itself stays in its place on
    the machine, and only what it shows is that much older. All of it is forgotten, and every mirror drawn anew, when
    the machine, the mode, a setting that changes the pictures or the scene's size changes.
  - *Turned by the player.* Each mirror is turned on its own, with four keys of its own (twelve actions in
    `src/common/keys.h`: the arrows with Ctrl for the left mirror, Shift for the middle one and Alt for the right one by
    default, each a combo the player can change in the Controls tab's grid), 5 degrees a second, kept for each kind of
    machine and apart in VR and on the desktop (product owner, 2026-12-23) in `DirtTownAugmented.ini` as `mirrors_vr
    <machine>_left = right up 0` and `mirrors_desktop <machine>_left = ...` (and `_centre`, `_right`), added to the
    mod's 10 degrees out for the side mirrors. The mode is the frame's (`StereoView::notePlayMode`, at the frame's start
    on the render thread, which owns the turns). An older file's `mirrors <machine>_left` gives both modes their turn
    where they have none of their own. A mirror is known by where its glass is across the machine, along the seat's
    right, from the driver's eyes when upright on the seat (`src/stereo/mirror_seat.h`, unit tested): more than 0.6 m to
    a side, the left or right one, else the middle one; so neither leaning nor looking around makes the left mirror the
    middle one. With the game's own cab camera, which looks around with the player, the seat is read for this alone:
    from the game's memory in each frame; until it is found there, the game's renderer is asked, only with a mirror in
    sight and four times a second at most, and what the eyes draw shows which place in the memory is right
    (`StereoView::checkFigure`). While the seat is missed the mirrors are placed by the last one; before it was found
    once in a cab, no mirror is turned. While a mirror's key is held with its modifiers, that key is hidden from the
    game (`SDL_GetKeyboardState` and `SDL_PollEvent` in `src/mod/sdl_hooks.cpp`) and the mod's looking around stands
    still, as the arrows alone turn the game's camera; only while the keys turn mirrors (`mirrorKeysTurn`: Enhanced
    Mirrors on, in a cab whose seat is known, mirrors drawn in the last frame), which the render thread tells the
    keyboard's readers through an atomic: elsewhere Shift, the game's run key, and the arrows are the game's.
  - **In One Run** (Eye drawing, below) the game draws each mirror once, from the camera between the eyes, and T makes
    each eye's picture of it from that eye's own reflection, so each eye sees the mirror from its own place, in depth.
    The mirror's place, left, middle or right, is told from the camera, the same for both eyes.
  - *When the game changes:* the functions are found by their beginnings as the game starts. Where the camera's is not
    found, the mirrors stay the game's own; where only the one that draws them is not, they are all drawn in every
    frame. The log says so.
  - **Cost,** with Enhanced Mirrors on and mirrors in sight: on the render thread, the camera of each mirror, each block
    of a drawn mirror's pass copied and looked through, and in One Run its calls made again for the other eye; on the
    graphics card the drawn mirror's scene and the copies; at most 3 MB for each of the three viewers' kept pictures. In
    the product owner's sessions of 2026-12-27 (RTX 4090, Valve Index at 90 Hz, One Run, DLAA) the refreshes missed with
    mirrors in sight went from 1246 in 12 500 frames to some 40 in 25 000 with cameras that fit, and the turns about
    halved the mirrors' drawing once more (14 missed in 20 700). With no mirror in sight: nothing but the key's check.
- **The sun's shadows** (VR only; `src/gamedata/shadow_hook.cpp`, `src/common/shadow_fit.h`, unit tested). The game
  lights the world with three shadow maps (Stereo view, item 2): a sharp one 120 m wide, a coarse one 600 m wide beyond
  it, and one for the machine the player is in. It centres the sharp one half its width ahead of where the camera looks,
  which is right for a monitor: the player stands at its edge, and it turns with the camera. In a headset it turned with
  the head, so the sharp shadows beside the player came and went as they looked around. The mod hooks the function that
  makes the maps' matrices (`docs/game-memory.md`, "The sun's shadow maps") and gives it the camera's own place as the
  middle of the sharp map: 55 to 60 m of sharp shadows each way, wherever the head looks. It still moves by whole
  texels, as the game has it, so edges do not swim. Always on in VR and never for the flat picture; no cost. **Sharper
  Shadows** (`sharper_shadows_vr` and `sharper_shadows_desktop`, off by default, in the Graphics tab, taken at once):
  the three maps are parts of one depth image, 5120 x 2048 texels (3072 without a machine's), and the mod puts one of
  its own, twice as wide and high, in its place (`src/stereo/shadow_atlas.cpp`, through `redirectShadows` in
  `src/stereo/image_redirect.cpp`). The passes that draw the maps get their viewports and scissors doubled, the shaders
  that read them the copy; the sharp map then covers 240 m, some 110 m each way, at the detail it had, and the coarse
  one has texels half as long. The game's shaders know the size of a texel from two numbers of the view block, which the
  mod changes with it: the fourth float of `params` (float 71, one over the map's height) and the clouds' corner texels
  in the fourth of `cabShadowB` (float 403). It does so only once a view block has shown the size it expects
  (`countsShadowTexels`); otherwise, or when the graphics card has no room, it gives up and the log says why. In One Run
  the copy serves both eyes, as the game's own does (`PassReplay`, `shared()`). **Cost:** off, nothing. On, 96 MB of
  graphics memory without a machine's map and 160 with it, four times the texels to clear and fill, and the things
  between 60 and 120 m drawn into the sharp map too; its time on the graphics card in the game has not been measured.
  The copy is released once the setting is off.
- **The game's own Change view** switches between first and third person on foot and on the dirt bike and the snowmobile,
  in the place of a key of the mod's (F7 until 1.3.1), whatever key or button the player gave it in the game. The game
  does an action for each press with one function, which the mod finds by its calls, and the action's number in the
  game's table of controls (`src/gamedata/view_controls.cpp`; `docs/game-memory.md`, "Change view"). A hook on it notes
  the press and passes everything on (`src/gamedata/change_view_hook.cpp`): in a machine the game changes between its cab
  and its chase view itself, on foot it does nothing with it. The next frame's keys take the note
  (`StereoView::followChangeView`): it changes the First Person View of the mode played where the game has one view, and
  is used up in a cab, behind a machine, in the mod's menu and where the player's place is not known, so that nothing
  happens later. All of it is on the game's render thread, so nothing is locked. Where the function is not found the log
  says so once, and the setting in the menu switches it. Cost: one flag read a frame, and a comparison for each press.
- **The game's own Look behind** recenters (product owner, 2026-12-28), whatever key or button the player gave it: in
  the game a tap of it, up to a quarter of a second, puts the camera ahead, and holding it turns the view back. The play
  screen asks one function whether the control is down, once a frame; the mod finds that place, the function, the
  control's number and the game's limit for a tap (`findLookBehind` in `src/gamedata/view_controls.cpp`;
  `docs/game-memory.md`, "Look behind"). A hook on the function (`src/gamedata/look_behind_hook.cpp`) passes every
  answer on and notes the taps (`TapWatch` in `src/gamedata/look_behind.h`, unit tested), by the clock: a control let go
  while the game does not ask, as in its own menu, is no late tap.

  In the frame in which the game centres its camera, the mod's view goes ahead too (`StereoView::recenterWithGame`,
  before that frame's view is made): ahead of the seat in a cab, of the bike on a bike, whatever the game's camera does
  there, and as the game centres its camera on foot and behind a machine. Nothing that trails the game's camera swings
  after it: the player sees one cut. In the headset the middle of the room is taken anew too, as F5 does and with its
  message, unless `recenter_headset_with_game` is off (on by default; under Recenter View in the Controls tab, one
  switch, for VR; product owner, 2026-12-29): then the player's head counts from there as before, without a message. F5
  always does both, and does not trigger the game's own recentering. Nothing recenters by itself as the player gets into
  or out of a vehicle: that was tried and found very annoying.

  *Held*, in VR too, it is the game's alone (product owner, 2026-12-29): the view looks behind where it follows the
  game's camera, on foot, behind a machine and with the game's own cab camera, each way in one cut. It stays as it is
  where it does not: fixed to the seat in a cab, and on a bike. The camera's jumps are no looking around of the
  player's: neither `LookAround` in the cab nor `FootLook`, which learns the mouse's speed, takes more than 40 degrees
  in a frame, so the view is as before once the control is let go. Where the function is not found the log says so once,
  and F5 remains. Cost: 8 calls of the function a frame, by its places in the game's code, a comparison more in each;
  for this control also a reading of Windows' tick count and a few comparisons; and one flag read a frame.
- **First person on foot**, as an option: the view is at the walker's eyes, 1.65 m above the feet,
  and looks to the side where the game's camera does (`src/stereo/walk_view.cpp`). Up and down is for the player's own
  head, and as an option also for the mouse and the stick: then the mod tilts the view itself, from the mouse's counts
  up and down and the right stick, at the game's own speed: as far for a count as the game turns its camera for a count
  sideways, learned while the mouse moves sideways (`src/stereo/foot_look.cpp`). Also while a mouse button is held, as
  the player paints and digs while looking around (in a cab a held button works a control, and the mouse does not look
  then). Not from the game's camera, which tilts by itself, down over a hill behind the walker, and stops at its own
  limits. While the game's action wheel, its circular menu, is open, the mouse, the
  stick, the d-pad and the arrows move on the wheel and the game's camera stands still: the view then stands still
  too, on foot and in a cab (`LookInput::still`). SDL does not tell, as the cursor stays hidden; the game's memory
  does: the wheel is a local variable of the game's play screen, whose stack frame the mod finds among the callers of
  the renderer, once for each site (`src/gamedata/play_screen.cpp`, `src/gamedata/caller_frame.cpp`;
  `docs/game-memory.md`, "The action wheel"). A frame costs two comparisons and one byte read on the processor,
  nothing on the graphics card. The walker is found like the driver: it is the figure that stands upright,
  to 0.01 degrees, 0.5 to 7 m ahead of the game's camera and within 1.5 m of the middle of its view, of any size (the
  game draws it 4 to 6 % larger at times), and once found, the upright figure within 0.5 m of where it was a frame
  before, wherever the camera looks. As the walk begins there is no frame before, and the game's camera can stand
  farther behind than 7 m (7.05 m in a log of 2026-12-28): the walker is then also the upright figure drawn within 0.5 m
  of where the game's table of figures has the player (`FigureMemory::listedNow`), read once for each time the renderer
  is asked; where that table is wrong, only the figure ahead of the camera counts. A press of Change view asks at once,
  not up to 0.25 s later. The walker is not drawn for the eyes. The game's camera behind a machine is the walker's,
  so a driver is told apart by its lean: in the headset tests the walker leaned 0.0000 degrees, a parked loader's driver
  0.26, 9 to 13 m ahead, and the rider of the dirt bike 0.14 and more; the rider has a way of its own, below. Until it
  is found, the log says every 10 seconds what the search saw. Whether the player walks or sits in a machine is read
  from the game's world (`src/gamedata/player_machine.cpp`); seated, the walker is not looked for. When the player sits
  in a machine with a cab, not the dirt bike, and the game shows its chase view (`src/stereo/cab_entry.cpp`): at once by
  the game's memory, which has the cab view the game remembers from the first frame; else after 0.1 seconds by the
  camera; the mod then sets the game's own record of its view to the cab, as its key does
  (`src/gamedata/player_machine.cpp`). Where that record is not found or not as expected the log says so once, and the
  view stays behind the machine until the player changes it to the cab with the game's own control: no key is pressed for
  them. Behind a machine the renderer is not asked for anything: seated, the walker is not looked for, and the seat only
  in the cab view.
- **Crouching** on foot in first person, while its key is held (`KeyAction::crouch`, Left Ctrl by default, `key_crouch`;
  no gamepad button by default, `pad_crouch`): the eyes go 0.85 m down on a spring of 0.2 s, and up again once it is let
  go (`WalkView::lowered`), to look under a machine or along a grade. Only the view: the walker the game moves stays as
  tall. Left Ctrl is not one of the game's keys. A modifier alone can be an action's key, chosen in the tabs as it comes
  up with no other key pressed meanwhile (`KeyChooser` in `src/common/keys.h`). Cost: a spring a frame.
- **The eyes over rough ground**, on foot: the game's ground is made of blocks, and the walker's feet follow every edge
  of it in one frame. The view goes after the feet instead of being nailed to them (`SteadyFeet` in
  `src/common/steady_feet.h`). The height hangs on a critically damped spring that trails by the player's Bump Damping
  (below; 0.15 s in VR by default, 0 the game's own), solved exactly over each step, so it is the same at 72 as at 144
  Hz (`PacedSpring`); it is stiffer the farther it trails, twice at 0.4 m, so that a slope or a fall is followed without
  a limit at which the view would jerk, and it slackens again little by little. A kerb of 0.2 m becomes a rise with no
  overshoot, nor does the view dip after a fall: the spring never goes in faster than it can stop. Sideways, uneven
  steps are evened out over the same time, a tenth of a second at most, with the walking speed learned, so at a steady
  speed the view is right over the feet. A step of more than 1.2 m beyond where that speed leads, a pause of more than
  half a second, and getting on foot start it over. The time of a step is the one the game's own frame was made for
  (`footSeconds`). Only the view's place is steadied: what is read as the walker's place stays raw (`WalkView::walker`),
  so the figure left out and the one followed are as before; the aim and its spot come from the camera the frame is
  drawn with, the walk's direction from headings only, recentring from the head, and the smoothing over frames (TAA,
  DLAA, DLSS, FSR) gets the eye's place as drawn. Cost: some thirty additions and three exponentials a frame on the
  processor, nothing on the graphics card (computed).
- **The camera's damping** is the player's choice (the Camera tab; product owner, 2026-12-27), as a tripod's fluid head
  has it: eight sliders for each mode, in milliseconds, for turning and for bumps, in first and in third person, on foot
  and driving (`kDampings` in `src/common/settings.h`; the file's names are `turn_damping_first_person_on_foot_vr` and
  so on). The number is how long the camera trails behind a steady turn or a steady climb; 0 is the game's own, exactly.
  By default 0 everywhere on the desktop, as a hand on a mouse feels any delay, and in VR 50 for each turn but 300
  behind a machine, and for bumps 150 in first person and 500 in third. A turn goes to 1000, a bump to 1500. The head's
  own turning is added afterwards and never damped: a view that trails the head makes one sick. *Turn* (`SoftTurn` in
  `src/common/soft_turn.h`, unit tested) is what the mouse and the stick turn on foot, on the dirt bike, looking around
  in a cab and behind the player, and in a cab the machine's own turning. Each angle has one drag at every speed, so
  that a slow turn and a fast one trail by the same time; it starts at once, builds up gently and glides to a stop
  without swinging past; solved exactly over a frame, so the same at any frame rate. More than 40 degrees in a frame is
  a cut, shown at once. In the headset the walk follows the view as shown (Walking where the player looks, below).
  *Bump* on foot is the height over rough ground, above; in third person the camera's, below; driving, `SoftRide`
  (`src/common/soft_ride.h`, unit tested): the machine's pitch and roll go through the same drag, and of its height only
  the jolts are left out, so a steady climb is not trailed and the eyes never stray more than 6 cm from their place in
  the cab. *In a cab* (`StereoView::dampedCab`) this comes before Horizon Lock and the eyes: the view is fixed to the
  seat but for those centimetres. The machine's heading goes by Turn, its pitch, roll and jolts by Bump; with the game's
  own cab camera the pitch goes by Turn too, as there the player's looking up and down is in it. **Cost:** at 0 a
  comparison; else a few exponentials for each angle a frame, computed, well under a microsecond.
- **First person on the dirt bike and the snowmobile**, with the same control and setting: the view is from the rider's
  eyes, along the rider's own axis: in VR 1.69 m up and 0.21 m behind it, on the desktop 1.38 m up and 0.48 m behind, as
  a monitor's narrow view needs more of the handlebars (`kRiderEyes`, `WalkView::ride`; product owner, 2026-12-27). So
  it goes aside and down with the lean as the head does. With Horizon Lock its horizon is level; without, it leans,
  climbs and dips with the bike. It looks ahead of the bike, and from there as far as the player has turned it since
  they got on or recentered. The game's camera is not used for it: it turns with the bike by itself or not, as the
  game's setting "Camera turns with the machine" has it. So the mod turns the view itself, by the mouse at the speed
  learned on foot (not on the bike, where that camera's turn may be the bike's), by the right stick and the arrow keys
  at 115 degrees a second as it tilts on foot, close to the 120 the game's stick was simulated with
  (`src/common/even_turn.h`); the game's own stick speed follows its look settings and is not read. The d-pad is left
  out, as by the game's default bindings it looks around in an excavator only. The bike's turning and the player's go
  through the evening out and Turn Damping together, as the machine's does in a cab (product owner, 2026-12-29: "we
  don't want to remove the damping"): in a bend of 120 degrees a second the view trails the handlebars by 8.4 degrees
  with the default 50 ms, 2.4 of them the evening out's (computed, and unit tested). Getting on and off is a cut, with
  nothing of the last turn going on. While the bike is over by more than 120 degrees, as in a flip, a level view keeps
  its last heading, as the bike's turns right round there; a view that turns over with the bike does not go softly after
  that turning round either (`WalkView::followBike`). Which machine the game's camera follows is read from the game's
  record of its view (`src/gamedata/view_record.h`), and that it is a ride from the game's table of dirt bikes and
  snowmobiles: the record itself says so only while the player gets on or off. The rider is read from that table
  (`findRides`, `rideOn`; `docs/game-memory.md`, "The rider"), the very entry of the draw list the game then draws,
  which it writes with the bike's parts in the same frame: so the view does not shake against the bike. Of its movement
  only the bike's jolts, pitch and roll are damped, by Bump Damping for driving, and by a few centimetres at most
  (above), as trailing shows against the handlebars. That table is trusted once a figure was drawn exactly there, looked
  for in the ordinary pictures: so in each game the first ride begins with a frame or two from behind; if none is drawn
  there in 5 s the log says so and the view stays behind the bike. The rider is left out of the eyes' pictures by that
  same place. A bike that lies on its side (more than 62 degrees and slower than 1.5 m/s for 0.3 s,
  `src/common/ride_fall.h`) is seen from behind until it is up again (50 degrees). The aim and the steering stay the
  game's. For the smoothing over frames, what is nearer than 1.1 m moves with the bike, as a cab's inside does with the
  seat. The camera offset on the bike is kept apart, under `dirtbike`. Cost: three reads of memory of less than a
  kilobyte in all and some sums, a few microseconds on the processor (computed), nothing on the graphics card.
- **Aiming on foot**, always (its setting `aim_from_eye` is gone: product owner, 2026-12-23, after the headset test;
  an older file's line is left out): in first person the game's tools aim along the
  player's line of sight. The game aims every tool on foot along one ray, which its play screen sets in each frame the
  player walks, from its camera's place along its camera's direction: the camera behind the walker, not the walker's
  eyes the player sees from. The game's function that sets the ray is found by its beginning (`findAimSetter` in
  `src/gamedata/player_places.cpp`; `docs/game-memory.md`, "The aim on foot") and hooked (`src/gamedata/aim_hook.cpp`):
  in first person on foot it is given the player's sight instead, and works out what that ray meets itself, as it does
  for its own. The sight is from the dominant eye, straight ahead of the head: midway between where the two eyes'
  pictures face, as a headset may turn each picture outwards (`sightRay` in `src/stereo/eye_camera.cpp`). The mod knows
  it when it draws a frame, and the game aims before the next one, when its camera may have moved and turned: so the
  sight is kept as that frame's camera saw it, from its place and turned with its heading, and put back into the world
  from the camera the game aims with (`src/common/aim_ray.h`). The render thread writes it and the game's thread reads
  it under a lock, for a few copies. It counts for a quarter of a second at most, and not in third person, in a machine
  or in a menu's scene: there, and where the function is not found (the log says so once), the game aims as it always
  does. As the game aims before the headset's pose for the frame is known, its ray is the last frame's sight, and the
  spot lagged behind the turning head by a frame (1.4 degrees at 100 degrees a second and 72 Hz, 7 cm at 3 m): before a
  frame is drawn, flat too, the mod sets the ray again along the sight the frame is drawn with (`aimNow`), with the
  game's own function. Only with a tool in the hand that is aimed, and only when the two rays are more than 2 mm or 0.05
  degrees apart (`apart` in `src/common/aim_ray.h`): with the head still it costs a few comparisons, else what the
  game's aim costs, once more, two rays of its physics engine (with the spray can the machines' parts too; processor
  only, not measured in the game). With `debug = on` the log says every two seconds what the game asked for and what it
  got.
- **The spot where the tools aim**, with the same option. The game's own crosshair is part of its interface, on the
  panel, which hangs still in the room, and does not show where the tools aim. But the game draws a round spot in the
  world where its drill would be set up: its renderer asks one function where the spot is and whether it is a good
  place, and draws it into the scene, in each run, so in each eye, at its place in depth. A hook on that function
  (`src/gamedata/aim_spot_hook.cpp`; found by the renderer's call of it, `findAimSpot` in
  `src/gamedata/player_places.cpp`; `docs/game-memory.md`, "The drill's spot") gives the renderer, where the drill has
  no spot, the point the game's own aim meets: what the game worked out for the player's sight, so the spot is where the
  tool will hit. Only while the player's sight is the aim (first person on foot), the tool in the hand is one that is
  aimed (sticks, the chain, dynamite, an anchor, the spray can, flags; not the camera, whose pictures it would be in,
  nor the detonator) and the game has a point for it. For most tools the game's ray meets the ground and rocks only, and
  past the player's reach the game takes the ground below the ray's end, where the tool is then used: the spot is there
  too. **The chain** is used on machines, logs and trees, and the game never uses that point for it, so its spot lay on
  the ground behind or under them: for the chain the mod asks the game's function what the sight meets as for the spray
  can, machines and trees too, within the chain's own reach, and past it there is no spot (`src/gamedata/aim_work.cpp`;
  `docs/game-memory.md`, "What the ray meets"). That is once a frame, only with the chain in the hand, and costs what
  the game's aim costs with the spray can. Where the function is not found, the log says so once, the chain's spot is
  the game's point and the ray is not set again. The game's shaders paint its spot on the ground only, so for the chain
  it did not show on a machine or a log. So the mod's outline shader paints the spot too (Stereo view, item 2;
  `showsAimDot` in `src/stereo/outline.hlsl`), on whatever has a depth there, from the game's own constants for it in
  the view block: its place, its width and its colour. The spot is the drill's, a little smaller: the game's radius for
  it (its setting `drill_dot`, 0.03 m, kept as wide to the eye from 8 m on) is written 0.7 times as big for a run of the
  renderer that draws the mod's spot, and the game's own again for the next that draws the drill's or none
  (`src/common/aim_spot.h`); the renderer reads it right after the function returns and nothing else of the game does.
  Where the function is not found the log says so once and only the drill has a spot. It costs, in each run of the
  renderer, the game's own function and a few reads of the world (the tool, the aim's byte, four doubles, one float): no
  picture is read, no panel is shown and nothing is drawn by the mod. With `debug = on` the log's `aim spot:` line says
  every two seconds how often the renderer asked and what it was given.
- **Walking where the player looks**, always (its setting `walk_where_you_look` is gone, as `aim_from_eye`): in
  first person on foot,
  forward is where the player's head looks, seen from above, and the mouse and the stick turn the walker as before.
  The game turns the two walk controls, ahead and right, into a direction of the world with its camera's yaw, in the
  middle of its play screen (`docs/game-memory.md`, "The walk on foot"), so the walker goes where the game's camera
  looks, whatever the head does. No function takes that yaw, and writing it would turn the game's camera, its aim and
  the view; but the direction is linear in the two controls, so the pair turned by an angle is the direction for the
  camera's yaw plus that angle. The function the game reads a control with is found by the play screen's code that
  reads the two (`findWalkControls` in `src/gamedata/player_places.cpp`) and hooked (`src/gamedata/walk_hook.cpp`):
  for those two controls it reads both and gives the pair turned by the head's turn (`src/common/walk_way.h`); every
  other control passes through. The head's turn is that of the sight straight ahead of the head (`sightRay`) from
  the yaw of the game's camera in the frame the mod draws, so what the mouse turned is counted once: the view is the
  game's yaw and the head, the walk the same two. The render thread writes it and the game's thread reads it under
  a lock, for one copy. It counts for a quarter of a second at most, and not while the head looks straight up or
  down, in third person, in a machine or in a menu's scene: there, and where the code is not found (the log says so
  once), the walker walks as it always does. With `debug = on` the log says every two seconds how often the game
  read the two controls, on which thread, and the last push and what was given for it.
- **The sound is heard from the player's head** in the headset, with the setting `sound_follows_head`, on by default
  (Camera tab, VR only; off is for loudspeakers that stand in the room). The game works out how loud each sound is and
  how far to the left or the right from the camera its sound update is given, its own one: on foot in first person that
  is metres behind the player, and it never turns with the head. It tells left from right only, not front from back. The
  function is found by how it begins and reads the camera (`src/gamedata/sound_places.cpp`; `docs/game-memory.md`, "The
  sound") and hooked (`src/gamedata/sound_hook.cpp`): it gets a copy of the camera, never the game's own changed, with
  the place midway between the eyes and the turn midway between the ways their pictures face (`headCamera` in
  `src/stereo/eye_camera.cpp`), whatever the view is. The game updates its sound before it draws, so these are the last
  frame's: at 10 m/s and 90 Hz the sound is heard from 11 cm behind. *In first person on the dirt bike and the
  snowmobile* the place is not the eyes: a sound is as much louder as it is nearer, and the bike's own come from right
  under them, a few times nearer than the game's camera behind the bike. They were much louder than in the game, above
  all a knock that comes again and again (product owner, 2026-12-29). So the sound is heard with the head's turn from as
  far behind the head as the game's camera is, at that camera's height (`heardFromBehind` in
  `src/gamedata/head_listener.h`, unit tested): the bike is as loud as in the game and in the middle, and everything
  around turns with the head. That place goes along with the game's camera from the last frame to this one, so the
  bike's distance does not waver with its speed. In a cab the game's own camera is at the driver's head too, and on foot
  nothing was amiss: both stay at the eyes. Cost: a sine, a cosine, two roots and some sums a frame while riding. The
  game's player of clips calls the same function and gives its renderer the same camera, the clip's; so the two are told
  apart by where the call returns to, and a clip is heard as in the game. A pose holds for half a second
  (`src/gamedata/head_listener.h`), through a slow frame or a picture the headset misses; then, as with the headset off,
  on the desktop or as a site loads, the game's own camera counts again. The place then jumps by as much as between the
  game's own two views: within 50 m the game takes what it keeps of the surroundings along, and beyond starts it anew.
  All of it runs on the game's render thread, as its play screen updates the sound and runs the renderer, so nothing is
  locked. The hook goes on or off as the player changes the setting only, since MinHook stops the other threads for it;
  off from the start there is none. Where the function is not found, the log says so once and the sound is the game's.
- **No getting in with the chain in hand** (`no_getting_in_with_chain`, in the Quality of Life tab, off by default; one
  setting for VR and the desktop; product owner, 2026-12-28: players who want to hook the chain press Use and get into
  the vehicle). In each step of its world the game lists what the player can do with the things near them; it shows one,
  and Use does it. A hook on the function that makes the list (`src/gamedata/nearby_hook.cpp`; found by
  `findNearbyActions`, `docs/game-memory.md`, "The actions nearby") takes getting into a vehicle, boarding one and the
  word that it is locked out of it while the game's own function says that this player has the chain, or a winch's hook,
  in hand. The rest stays in its order, getting out above all, and the game finds its choice again in the shorter list
  as in any other. Hooking the chain is the game's Tool control, before and after. The list is this player's alone. What
  is no list (no memory, more actions than room, more than 1024) is left alone. The hook goes on the first time the
  setting is on, off with it, and is never there when the setting is off from the start; where the functions are not
  found the log says so once and the game offers what it does. Nothing is locked; two flags are atomic, as nothing says
  on which thread the game loads a site. **Cost:** nothing in a frame; in each step, some 60 a second, the first byte of
  each action read, and with a vehicle near the game's question, which goes through the chains and winch lines of the
  site at most.
- **In third person** the view is the game's camera, and in the headset it is locked to the character
  (`src/stereo/chase_view.cpp`). The game keeps its camera behind the player as an arm: a point at the player's feet, a
  heading and an elevation the player turns, a distance, and a raise straight up that takes the camera out of the ground
  and over ground that hides the player (`docs/game-memory.md`, "The camera behind the player"). The arm is kept as it
  is, so it turns and moves as the character does; the point it hangs on goes through `SteadyFeet`, as the eyes on foot
  do, with the Bump Damping of third person, on foot or driving, and the raise through `CalmRaise`
  (`src/common/chase_math.h`), which takes at most 0.6 s: changes of 3 cm up and 30 cm down are not shown, larger ones
  go softly, and what is left when nothing needs it sinks by 0.1 m a second. The tilt is the game's own sum for the
  camera before it is raised: the game tilts it down to the player as the ground lifts it, which in a headset tilts the
  world (product owner's test, 2026-12-27); lifted only, the player's head looks down. The camera is never more than 0.6
  m below the game's, nor more than 0.2 m where the game raises it, so it stays out of the ground. The game avoids
  nothing but the ground: walls, rocks and trees it goes through, and so does this. Behind a machine it is steadied
  alike, so to the sides it stays within 5 cm of a machine that speeds up by 3 m/s each second (unit tested). Damped as
  it turns, it swings around the character at the arm's length, so the character stays in the middle; the raise it needs
  there is worked out from the ground the game last raised its own camera to (`raiseFor`). It is used only while the
  record gives the very camera the game draws with, to 10 mm and 0.002 radians (`isCameraOf`); otherwise, as in a menu,
  the camera is the game's. On the desktop it is the game's own, as its interface marks places in the world by it,
  unless the player gives third person a damping there: the marks may then sit a little off while the camera trails,
  which the setting's tooltip says. Cost: one read of 720 bytes and some dozens of additions with a few sines, one or
  two microseconds on the processor (computed), nothing on the graphics card.
- **The pictures of modded machines** are the game's alone. After an update of the game or of a mod, the game draws
  each modded machine once and keeps the picture for its menus. It does so with a renderer of its own, whose picture of
  2560 x 1440 is larger than many a headset's eye with DLSS: up to 1.0.1 the mod took that renderer for the scene's,
  drew the machine from the headset's eyes, and the game kept the broken picture until it was deleted (reported by
  players, 2026-12-27). Now `StereoView::render` passes these calls on untouched, in VR and on the desktop, and never
  takes their renderer for the scene's. They are known by who calls the renderer (`src/stereo/picture_maker.cpp`): the
  one function that uses the game's log texts beginning with `mod picture:`. Each place that calls the renderer is
  looked at once (`usesText`, some 25 KB of code for that function); a frame then costs a comparison or a few.
- **Level horizon:** an option; the camera loses its roll before the eyes are placed, and the view fixed to the seat its
  pitch too (`src/stereo/steady_camera.cpp`). Whether the game shows its cab view or its chase view is read from the
  game's world (`src/gamedata/player_machine.cpp`): the player's machine index plus one in the cab, 0 behind it. Where
  that is not found, the camera's near distance tells it, and the seat at the camera.
- **The pace of the frames** (product owner, 2026-12-24: on the desktop the game ran at 355 frames a second in its main
  menu and its picture glitched, with or without the mod; in VR with the headset off, 112 to 119 while the headset asked
  for 72). **The window should not wait for the monitor,** in VR and on the desktop: SDL shows its images as they come,
  immediate where the graphics card has it (the monitor's picture may tear), else mailbox. Mailbox too can make the
  graphics card wait for the monitor on the queue the headset's pictures go through: on a 60 Hz monitor, a Quest 3
  at 72 Hz ran at 60 FPS with mailbox and about 72 FPS with immediate, in both VirtualDesktopXR and SteamVR.
  The hooks on `SDL_ClaimWindowForGPUDevice` and `SDL_SetGPUSwapchainParameters` (`presentMode` in
  `src/mod/sdl_hooks.cpp`) give the game that mode in the place of the one it asks for, once, as it claims its window or
  asks; the log says which, with the refresh rate of the window's monitor. V-Sync was a setting in release 1.0.0
  (`vsync`), taken out after it: a line of it in an older file is passed over, and gone at the next save. While the
  headset does not pace the game (launched flat, VR left, or the headset off, `StereoView::worn()`: it showed no picture
  in the last second), one setting does, in the Graphics tab's Desktop column, where VR's says that the headset does,
  greyed; taken at once: the **Frame Rate Limit** (`frame_rate_limit`: `monitor` by default, `off` or `0` for none, or
  frames a second, 20 to 1000 in the file, a list of the usual rates from 30 to 240 in the tab). `monitor` is the
  refresh rate of the monitor the window is on: as the window never waits for it, the game otherwise makes hundreds of
  frames a second that nobody sees, at the graphics card's full load. The rate is read as the game claims its window,
  and again only when SDL says that the window is on another monitor or that a monitor's mode changed
  (`src/mod/monitor_rate.h`, from the hook on `SDL_PollEvent`); one that is not known is no limit (`mostFrames` in
  `src/common/settings.h`, unit tested). A file of release 1.0.0 has `off`, its default then, and keeps it. A lower
  rate in the headset is the runtime's refresh rate's, set in SteamVR or the headset's app. **The limit**
  (`src/mod/frame_limiter.h`): at the end of each frame, once it went to the window and the headset
  (`StereoView::limitFrameRate`, in `endFrame`, before the wait for the headset at the frame's end), so that the game
  reads its input and its clock for the next frame after the wait, the render thread waits until the frame's deadline:
  one period after the last one, a frame late by less than a period not waiting and the next one keeping the pace, a
  frame later than that starting the pace anew from its end, so that a slow frame never brings a burst (`FramePace`,
  unit tested). On a high-resolution waitable timer (`CREATE_WAITABLE_TIMER_HIGH_RESOLUTION`, made the first time a
  limit is set, kept until the game ends), set 0.75 ms short of the deadline, then a spin: here the timer woke 0.02 to
  0.56 ms late. The wait is its own part of a frame's times (`limit_ms`), not the processor's work. With the Steady Game
  Clock it never runs: that clock moves the game's clock only in frames the headset shows. **Cost:** no limit, one
  branch a frame; with one, a reading of the clock, the timer's wait and at most 0.75 ms of spinning on the processor,
  nothing on the graphics card; the window's mode, nothing in a frame.
- **Debug:** with `debug = on` in the settings (on in debug builds), and only then, the mod logs what is there only to
  be read: the timing below, what a search for the walker saw, and how much of the player's figure was left out, and
  each frame's times in `DirtTownAugmented-frames.csv` beside the log (one row a frame, a column for each part of the
  timing, written with the log's timing lines every ten seconds; `tools/profile_session.py` sums them up by step, or by
  the smoothing that ran; `docs/performance.md` names the columns that are not parts of a frame). Without it none of
  that is done, and nothing is measured but while the performance view is shown (above), and in VR what the
  recommendations count (above). With those lines the log also says, for one run of the renderer for each eye, or for
  the flat picture, where the game's three shadow maps lay (`src/stereo/shadow_probe.cpp`): which picture and the camera
  the game was given for it (its field of view, shape and far plane), the sun's bearing from the eye, each map's width
  and depth, the eye's place in it and how far towards the sun it reaches, whether the eye is in the cab map's box, and
  whether the light matrices the maps were drawn with are the ones the pixels look the shadow up with. **The census of a
  run** (`src/stereo/run_census.cpp`): what the game does inside one run of its renderer, for drawing both eyes from one
  run, which only the real game can tell. Each pass, with its colour and depth images (size, format, cleared or loaded,
  cycled), its draws and shader constants, how many of the eye's images it reads (drawn by the eye's passes earlier in
  the run, or of the eye's size from before: kept from the last frame), and what it is to the eyes
  (`src/stereo/eye_passes.h`, unit tested): of the eye when a colour image has the scene's size or a half of it down to
  a 64th (the bloom), or its depth the scene's own size; a camera of its own when it has colour and depth of another
  size (the mirrors); shared otherwise (the shadow maps, the probes). Then every compute pass, copy, upload, download,
  blit and mipmap in the run, after which pass and whether it touches an image of the eye; the shader constants by stage
  and slot, in the eye's passes and elsewhere, and their sizes; and the run's time with the share in SDL's calls (the
  draws, constants, binds and passes, timed with the processor's counter), in the eye's passes and elsewhere. A run is
  logged when its passes are not like any logged before (a hash of their kinds, sizes and formats and of the other
  operations), at most 12 times a session: entering a cab with mirrors gives a new one. The calls only the census needs
  (the end of a pass, the binds of pipelines, buffers and textures, compute passes, copies, uploads, downloads and
  mipmaps) are hooked in `src/mod/record_hooks.cpp`, put into the game's table only with the setting.
- **The game's steps timed** (`src/gamedata/step_hook.cpp`), with `debug = on` only, like the rest of the timing: the
  game moves its world on in steps of its own, 60 a second, whatever the frame rate, so at 90 Hz two frames in three
  begin one, and in the product owner's sessions one frame in three took some 6 ms more of the processor than the
  others. Hooks on the game's three functions for it (`docs/game-memory.md`, "The world's steps") tell in the table of
  frames how many steps a frame ended and began, and the time in each half of them and in working out what is drawn
  between two. A function that calls another of them is not counted twice, and the mod's own end of a frame, which falls
  inside the first half as the game sends its commands there, is left out (`StepPause`). `SDL_WaitForGPUFences` is timed
  too, which the game calls to wait for its loose dirt. Without the setting neither is hooked.
- **Timing:** every ten seconds the log has three lines on where the time of a frame goes (`src/common/frame_times.h`),
  each part with its average and what 95 of 100 frames stay under; `docs/performance.md` names every part, works out
  what it should cost and says what it does cost. **The graphics card:** the mod puts marks of time, Direct3D 12
  timestamp queries, between the parts of a frame's commands (`src/xr/graphics_marks.cpp`), 50 in a frame, 16 of them
  for idle times: on the game's queue before the game's first commands and once the frame is handed to the headset; in
  the game's own commands around each run of its renderer, after each of the mod's passes there (the black corners,
  SMAA, the depth kept for the smoothing over frames), around the copy into the window and where the interface begins;
  and in the mod's own command lists, around the interface's panel, each eye's motion pass and DLSS, and the copies into
  the headset's images. The game records both eyes, its interface and its window into one SDL command buffer, so the
  marks between them have to go into the Direct3D 12 command list SDL records that buffer into: it is read from SDL's
  private structure, as the queue is, after checking that the buffer names the game's device and its renderer
  (`commandList` in `src/mod/game_gpu.cpp`); a mark changes nothing of the list's state. Where that check fails the log
  says so once, and only the whole frame and the mod's own lists are told. A frame's marks are read back once the
  graphics card has passed the last one, a few frames later, and each part gets the time from the mark before it to its
  own, in the order the graphics card passed them (`src/common/graphics_parts.h`). *Idle time is left out.* The game
  sends its loose dirt's work with its world's step, long before it draws, and the card may finish it and then wait for
  the drawing: some 3.5 ms in a frame that were counted as work until 2026-12-27, and made frames late that were not (a
  true 7.5 ms). So the end of any commands sent before the drawing, and the start of the next ones, have marks of their
  own, for up to 8 such gaps a frame (`kIdleGaps`; `workEnds` and `workBegins` in `src/xr/graphics_marks.h`), and the
  time between them is told apart (`gpu_idle_ms`), in no part and not in the whole. The time is the clock's: when
  another program gets the graphics card in the middle of a part, such as the headset's compositor, the part is that
  much longer, and that program's own work is in none of them. The line also tells how long a frame's first commands
  waited on the queue before the graphics card began them, from the graphics card's clock matched with the processor's:
  the card was busy with the frame before, or with another program. On the desktop, launched flat or with the headset
  off, the frames have their marks too (`Headset::measure` and `flatFrameBegins`; before, the graphics card's line said
  0.0 for every part there): the flat picture's renderer is the dominant eye's part. **The processor,** on the game's
  render thread: the waits for the headset and the window; the game's renderer for both eyes and for the seat; in them,
  the mod's hooks on the game's shader constants, draws and passes, and in One Run the eye's passes played again for the
  other eye (`replay_ms`); the mod's own passes after each eye; the interface repeated for its panel; DLSS's commands;
  the copies into the headset's images; handing the frame to the headset, on the game's thread (with a thread of its own
  for that, next to nothing). The long parts are timed with Windows' clock; the hooks on the game's many short calls
  with the processor's counter of cycles (`src/mod/hook_clock.h`), as such a call takes less than a tick of that clock,
  and the reading's own share is taken off and told as a part of its own. **What the measuring costs,** with `debug =
  on`, or while the performance view is shown, only (`StereoView::setMeasuring`; the marks are paused,
  `GraphicsMarks::pause`, and the hooks get no clock when it ends): two more command lists a frame on the game's queue,
  up to 50 queries written and read back, two readings of the counter in each hooked call, and with `debug = on` a row
  of the table; in the bench 0.02 ms of a frame (`docs/performance.md`).
- **Settings:** `DirtTownAugmented.ini` beside the mod, read when the game starts. The launcher writes it, and the mod
  when the player changes a setting in the game (`src/common/settings.h`). The mod keeps three copies (`StereoView`, on
  the render thread): the settings the game started with, those the player wants now, which the file gets, and those it
  runs with, the wanted ones but what a running game cannot take (`runningSettings` in `src/common/live_settings.h`,
  unit tested over every line of the file): the seat's travel of each mode, anisotropic filtering, the enhanced mirrors
  (not their field of view, which changes at once), the Separate Headset Queue, and the launcher's own options. When it
  writes the file, those options are taken from the file as it is (`settingsToSave`): the launcher lets them change
  while the game runs, and the mod's copy of them, from the start, put back what the player had just changed there. The
  launcher, the other way, writes only the lines the player changed in it since it last read the file, over the file as
  it is (`launcherChanges`): the mod may have written it meanwhile, also in a game the launcher did not start (one
  started from another launcher, which closed), and written whole, the launcher's copy put back what the game's menu
  changed. `StereoView::applySettings` takes the wanted ones between frames: the smoothing through `chooseSmoothing`,
  the path of its key, which keeps the one before when the new one cannot run; the keys published under a lock for the
  keyboard's readers on other threads (`StereoView::modKeys`, read by the mirror keys' check in `src/mod/sdl_hooks.cpp`
  only while mirrors can turn). Nothing of it runs in a frame: only when the player changes a setting. **Two modes:**
  what makes how the game looks and feels in a mode is kept for each mode, VR and the desktop (product owner,
  2026-12-24: "two sets of settings, maybe two columns, one for VR and another for flat"): `ModeSettings` in
  `src/common/settings.h`, `Settings::modes`, a `PerMode`. They are first person on foot, Horizon Lock, the Cab Camera
  (Stereo view, the seat, above), Free Look in Cab, Hide Driver Body, Seat Motion, the eight dampings of the camera,
  Sharper Shadows, the smoothing, the Mirror Field of View and the six outline widths, each written as `<name>_vr` and
  `<name>_desktop` (`smoothing_vr = dlaa`); an older file's line without a mode gives both modes its value, and a mode's
  own line wins over it (unit tested). The rest of `Settings` is one value: of VR only (the resolution, the lens mask,
  the spectator view and the Streamer View's smoothing, the dominant eye, Vertical Look on Foot, as the desktop always
  looks up and down, the Separate Headset Queue and the frame timing), of the desktop only (the Frame Rate Limit, as the
  headset paces VR), or one for both (anisotropic filtering and the enhanced mirrors, which the game takes only as it
  starts; the performance view, which measures the mode played; No Getting In with the Chain in Hand; the keys, the
  launcher's options). The camera offsets and the mirrors' turns are kept for each kind of machine and each mode, on
  lines of their own. The running mod uses the mode played now (`StereoView::mode()`, of `playMode_`), which
  `notePlayMode` sets between frames, as each frame begins: taking the headset off, or leaving VR by the key, switches
  every per-mode setting to the desktop's from that frame on, and the log says it with the mode's smoothing. A smoothing
  over frames that the new mode has and the other had not is made as it is first used, as by its key (NVIDIA's NGX two
  to three seconds, once); the one the game starts with is made at start for the mode played first, VR, or the desktop
  when launched flat, and VR's then as a headset first connects. The sizes the game draws at are each mode's own
  (`sceneSize` VR's, `flatSceneSize` the desktop's), also in a frame whose start has not yet noted a new mode. DLSS's
  finer textures are set at start from VR's choice, as before. F4, F6 and the game's Change view change the mode played.
  **Cost:** on a change of mode, a division for the mirrors' width and a log line; otherwise reads through one more
  index; nothing on the graphics card but what the mode's own choices cost. The settings' tabs show them in two columns
  (`src/settings_ui/settings_tabs.cpp`), VR's and the desktop's: a setting of one mode shows in the other's column what
  it is there, greyed (`GreyedOut` in `src/settings_ui/style.cpp`, faded and without the yellow, for every control the
  player cannot use), with why in a tooltip; a box has four states, told apart by their shape too (on, off, forced on,
  not available: `drawCheckbox` and `drawFixedCheckbox`), and every tooltip is wrapped and stays inside the window
  (`drawTooltip`); one for both has one box named for both; in the game's menu the column of the mode played is marked
  "(now)" (`SettingsView::playing`). **Sliders** go in round steps (`src/common/slider_steps.h`: 5 % for shares, 10 ms
  for Turn Damping, 25 ms for Bump Damping), with the mouse, the arrows and the gamepad alike; Ctrl and a click type an
  exact value, in the launcher, where there is a keyboard to type with. **Camera** is a tab of its own: Vertical Look on
  Foot, Sound Follows Your Head, Free Look in Cab, Hide Driver Body and the dampings, with a button at its end that puts
  them back, greyed when none is changed. **Quality of Life** is the last tab: small improvements to the game itself,
  the same in VR and on the desktop, that may go once the game has its own (product owner, 2026-12-28), so that
  nothing else moves when they do; a line at its top says so. It has No Getting In with the Chain in Hand. In the
  launcher the tabs' names leave the rest of their row to the list of the VR software, 300 pixels at most
  (`drawTabRow` in `src/launcher/launcher_view.cpp`). **Advanced:** the Graphics tab shows what a player may want to
  change for their experience, and keeps the rest, for special cases and for tinkering, under a fold at its end,
  closed at first (product owner, 2026-12-25; `drawAdvanced`, `drawFold` in `src/settings_ui/style.cpp`). Open or
  closed is a setting, `show_advanced`, which the launcher and the game's menu both change. Closed, its heading says
  how many of the settings in it are not at the defaults of their mode's column, and a button in it puts those back
  (`src/common/advanced_settings.h`, which has the Camera tab's list too, unit tested). The Outline Width in sight
  sets three types at once, vehicles, terrain and foliage, and everything else, and says "Mixed" where their own
  sliders under Advanced made them differ; only then do the three count as changed there and are put back. The file
  has the mod's keys by their place on the keyboard, as SDL's scancodes name them (`src/common/keys.h`), so they mean
  the same on every layout, each with the Ctrl, Shift or Alt held for it. Every key of a US, ISO (European) or
  Japanese keyboard has a name, US-style by its place (`NonUSBackslash` is the ISO key beside the left Shift); the
  launcher takes the key pressed from SDL's events by its scancode, not from Dear ImGui, which knows some keys by what
  they type on the layout and has no names for others (`src/launcher/launcher_window.cpp`), and shows a letter or sign
  as printed on the player's own layout, from SDL's keymap (`keyLabels` in `src/launcher/main.cpp`; the file keeps the
  place's name). AltGr is the right Alt; the mod reads them from SDL's keyboard state, which the game's window fills,
  with no call to Windows in a frame. Each action can also have a controller's buttons: one, or one held and another
  pressed, on one controller or on two. None has one by default. Recenter View had the left stick pushed in until the
  game's Look behind recentered (above), and every file said so without the player's choice: its buttons are now
  `pad_recenter_view`, and an older file's `pad_recenter` is read too, but for the left stick alone, which would
  recenter twice in a cab and do two things at once on foot. A player who wants that very button chooses it again, and
  it is kept. The mod reads the buttons on the gamepad the game reads (`src/mod/pad_buttons.cpp`), only those the
  actions have: one SDL call for the gamepad and one for each button in a frame, none without a gamepad or a button.
  **Any other joystick** (a flight stick, a wheel, a button box, a pad SDL does not know as a gamepad) gives its
  buttons and the four directions of its hats too (`src/common/controller_button.h`): in the file by the model, USB's
  vendor and product, and the number from 1, as `231D:0200/Button5` or `231D:0200/Hat1Up`, joined by `+` as the
  gamepad's. Two joysticks of one model are not told apart: either one's button counts. Axes are not read. A joystick
  that SDL also calls a gamepad is read as the gamepad only, so one press is never two buttons. `JoystickReader`
  (`src/joysticks`) reads them for the mod and the launcher, each with its own of SDL's functions. In play only the
  models with a bound button are open and only the bound buttons are read, through SDL's own functions, below the
  mod's hooks; the connected joysticks are listed anew only when SDL says that one came or went, when the actions'
  buttons change, or when the player starts or ends choosing one. While the player chooses, every joystick is open and
  read; the launcher closes them again after, as each tremble of an open one's axes would wake its window. A switch of
  a flight stick may stay on: what is on as its joystick is opened, or as the choice starts, counts as pressed only
  once it has been let go, and the choice does not wait for it (`PadCapture`); in play the held one of a combo counts
  as it is, so a switch can give the other buttons a second use. **Cost** (two VKB sticks, SDL 3.4.16, 2026-12-28):
  without a bound joystick button no call to SDL; with one, 35 ns a frame, a call for each button; 10 us a frame while
  the player chooses, for 256 buttons; opening a joystick takes SDL 50 ms, once, and nothing where the game has it
  open already. Nothing on the graphics card. The game is told a combo's second button is up while its first is held
  (`Controllers` in `src/mod/controllers.cpp`), the gamepad's and the joysticks' as it asks for them
  (`src/mod/input_hiding.cpp`: it reads 8 axes, 128 buttons and 4 hats of each joystick), and it does not get the
  event of such a button going down, on which it acts too (`src/mod/sdl_hooks.cpp`); its release always goes to it. A
  hat's event does too: the game takes it only where the player chooses its own bindings. So does the joystick's event
  that SDL sends beside a gamepad's: the game looks its joystick up among those it opened, where it keeps no gamepad
  (all read from the game's code, 2026-12-28). Without a combo that has a held button, an event costs a few
  comparisons and no call to SDL. Which actions are down is pure code (`src/common/mod_input.h`): the combo with the
  most modifiers or a held button wins, so a plain key still works with Shift held to run.
- **In-game menu** (`src/menu`): the launcher's own tabs (`src/settings_ui`) drawn by the mod in the running game,
  opened and closed by its key (F3 by default, `KeyAction::menu`), on the render thread in `StereoView::handleMenu`. The
  mod links Dear ImGui's core (`imgui_core`, no SDL) and has a context of its own, apart from the game's: a copy of Dear
  ImGui of its own, which never touches the game's. It has no platform backend: the game's events reach it through the
  mod's hook on `SDL_PollEvent` (`MenuInput`), and nothing of SDL's state is changed (no cursor, no relative mode):
  while the game holds the mouse the menu draws a pointer of its own, which the mouse's motion moves; while the game
  shows Windows' cursor, that points in the menu. The keyboard and the gamepad go through it with Dear ImGui's
  navigation, the keypad's 8, 2, 4, 6 and 5 as the arrows and Space (`keypadStep` in `src/common/menu_input.h`, as
  DirtTownVR's menu), its 7 and 9 and the gamepad's LB and RB to the tabs, B to close; the gamepad the game reads is
  read each frame while the menu is open, through SDL's own functions (`PadButtons::down`), and its buttons fed to Dear
  ImGui as they change. Escape or B closes a list first, then the menu. While the player chooses an action's key or
  buttons, the navigation is off, so that each key or button is only that, and the button that started the choice counts
  once let go (`PadCapture`); joysticks do not go through the menu, they only give buttons to choose. Its renderer is
  the mod's own (`MenuDrawing`, with `menu.hlsl` compiled to DXIL), through SDL's functions, as Dear ImGui's SDL_GPU
  backend calls SDL's exports, which the mod never links: the textures Dear ImGui asks for
  (`ImGuiBackendFlags_RendererHasTextures`: its letters' atlas, made as it draws new sizes), the vertices and indices
  through one transfer buffer SDL cycles, grown by doubling, and one render pass with Dear ImGui's scissors. Flat it is
  drawn straight onto the game's window image, after the game's interface and before a key's message, centred, 0.9 of
  the window's height (`windowMenuPlace` in `src/ui/panel_layout.cpp`), its layout (900 x 800, `kMenuWidth` and
  `kMenuHeight`) scaled to it with its letters drawn at their size. The menu is dark glass (`setGlass` in
  `src/settings_ui/style.cpp`), so that what a setting changes is seen through it: clear, not blurred, as a blur would
  hide just that, and cost a pass; its tooltips and lists are opaque. In the headset it is drawn into a picture of its
  own (1125 x 1000 pixels, the layout 1.25 times as large, `R8G8B8A8_UNORM`, cleared to transparent, its colours
  premultiplied by the pipeline's blend), in the game's window commands before they go, and shown on a third panel
  (`xr::Headset::kMostPanels`), between the interface's cursor and the performance view: fixed in the room where the
  player looked as it first showed there, 1 m ahead turned with the heading only, 0.1 m below the eyes, 1 m wide
  (`menuPanel` in `src/ui/panel_layout.cpp`, unit tested); the game's cursor panel is not shown while it is open. The
  same picture's triangles are drawn again onto the window, over the spectator view, at the window's place for the menu,
  scaled to it (the scissors with it), without sending them twice: someone watching, or the player lifting the headset,
  sees it too (product owner, 2026-12-23); one more small pass a frame while it is open. Taking the headset off moves it
  to the window alone, as when started flat, once the headset has shown nothing for a second (`worn`), and back. While
  it is open the game gets none of the player's input but what lets go (`src/common/menu_input.h`): its key presses,
  typed text, the mouse's motion, buttons and wheel, the gamepad's and joysticks' presses and axes go to the menu; key
  and button releases, quitting, the window's events and devices coming and going still reach the game; its keyboard
  state reads every key up, its gamepad's axes at rest and its buttons up (`src/mod/sdl_hooks.cpp`), and its other
  readings tell it the player does nothing: the mouse's buttons and relative motion, the keyboard's modifiers,
  joysticks' buttons and hats, and their axes where they rest, such as a pedal let go (`src/mod/input_hiding.cpp`; the
  log says once which of them the game reads while the menu is open). The mod's other keys wait while it is open. What
  the player changes the mod takes at once (`applySettings`, Settings above); the file is written when it closes, if
  anything changed. The launcher's tabs are read-only while the game it started runs, with a line saying to change them
  in the game, and read the file again every second; its own options are written into the file as the game left it.
  **Cost:** closed, one relaxed atomic load in each of the game's input hooks (`SDL_PollEvent`, `SDL_GetKeyboardState`,
  `SDL_GetGamepadAxis`, `SDL_GetGamepadButton`, and the other readings above, if the game makes them), nothing on the
  graphics card, and nothing is made before it first opens: then its context, Windows' font and its bold one read from
  their files, and their atlas, some tens of milliseconds once (measured with the first alone); about 6 MB of graphics
  memory stay until the game ends. Open, a Dear ImGui frame on the render thread and one copy pass and one render pass
  on the graphics card, and in the headset its panel's copy: in the bench 0.04 ms of the processor and 0.035 ms of the
  graphics card while it changes; once it has settled, four frames after the player's last input, no new frame is made:
  on the window the last triangles are drawn again without a copy pass, and in the headset its panel is kept as it is,
  not copied (`unchanged`), next to nothing (`docs/performance.md`). In play the Comfort tab also shows where the player
  is (`CurrentPlace`): the kind of machine or on foot, its camera offset and the player's own turn of each mirror, each
  with a button that puts them back (`StereoView::currentPlace` and `resetPlace`).
- **Performance view** (`src/menu/performance_view.h`): for the product owner's tests and for players, the refresh rate
  against the frames a second, the dropped and the late frames, the processor's and the graphics card's times and a
  graph of the last four seconds. Its key (F2 by default, `KeyAction::performance`, free in the game as far as is known)
  goes through three steps, the view, the view with its legend, neither (`StereoView::nextPerformance`); the Graphics
  tab's switch (`performance_view`, off by default) shows and hides the view. The settings file keeps whether the view
  is shown, not the legend.
  **Its numbers** (`src/common/performance_stats.h`, unit tested) come from the timing below, which is measured only
  while it is shown or with the debug setting (`StereoView::setMeasuring`: the hooks' clock, the graphics card's marks,
  made the first time it is shown, and the headset's hand-over, `Headset::measure`); hidden, it measures nothing, draws
  nothing and its context is not made, at the cost of one branch a frame. At each frame's end (`notePerformance`) the
  frame's times (`FrameTimes::last`): the time since the frame before, the render thread's time without its waits, the
  mod's own parts of it (`FrameTimes::kModParts`: its hooks, its passes after each eye, the interface's panel, the
  smoothing's commands, the copies and the hand-over to the headset; the game's renderer, also when asked for the seat,
  is the game's), and the graphics card's work on it (`workOf`: its whole time, without what it stood idle (Timing,
  above), but for what comes after the pictures are in the headset's images, where it mostly waits for the headset's
  software, 5 of 13.9 ms at 72 Hz in a session of 2026-12-24) and the mod's share of it (`isModsPart` in
  `src/common/graphics_parts.h`: the lens mask's black, the copies, SMAA, the smoothing, the panel and the headset's
  images and its own commands), from the last frame whose marks came in. **Dropped frames** are counted exactly in the
  headset from the display times OpenXR predicts in `xrWaitFrame` (`Headset::displayTimeNs`), which are whole periods
  apart: a step of n periods between two frames is n - 1 refreshes without a new frame (`droppedFrames`). A stop of 250
  ms or more is the game loading, not a stutter, and is left out of the count (`isPause`), though the graph still marks
  it: in a session of 2026-12-27 loading missed 43 refreshes at once, and hundreds; play 10 at most. **The headset's
  period** is checked against those display times (`DisplayPeriod` in `src/common/display_period.h`, unit tested;
  `Headset::periodMs`), as SteamVR's word for it is not always right: it goes on reporting the rate the session started
  at when the player changes it, and reports two periods or more after a frame missed alone. So the mod takes the
  smallest of its last 32 reports, and where the last 32 steps between display times are no whole number of those, the
  smallest step that comes again and again. Its limit: a rate that is a whole part of the one reported (72 after 144)
  looks like every second frame missed. On the desktop, from the time between frames against the monitor's refresh
  (`SDL_GetCurrentDisplayMode` of the window's display, 60 Hz when unknown), or against a frame at the Frame Rate Limit
  when that is longer (`desktopBudgetMs` in `src/common/frame_pace.h`): one of 1.5 of them or more is one the monitor
  showed again. **A late frame** took longer than a refresh on the processor or the graphics card (`isLate`): it could
  not be shown in time but for the two overlapping, so late frames warn of dropped ones before they come. **How evenly a
  machine turns,** the measure of the game's clock running apart from the headset's (Laffer's DirtTownVR measured 6.6 to
  8.2 % at 72 Hz with the game's own clock and 3.8 to 5.3 % with a steady one): while the view is shown, the heading of
  the driver's seat the mod reads each frame (`headingOf` of the seat's turn, in `StereoView::steadyCamera`), its step
  from the frame before, over the refreshes the frame took, and over the last second the root mean square of the change
  from one step to the next, over the square root of two, as a share of the mean step (`TurnSteps`): for steps that vary
  at random their spread over their mean, while a turn that speeds up or slows down adds next to nothing; shown only
  while the machine turns 10 degrees a second or more, at the right end of the graphics card's line (green under 4 %,
  yellow under 8 %, red over). **What it shows** (`src/menu/performance_window.cpp`): a top line, the refresh rate, the
  frames a second (green within 3 % of the rate, yellow within 10 %, red below), the frames dropped since it was shown
  (red when one was dropped in the last second, yellow in the graph's four, green else), what the player sees, and then
  its warning, the late share of the last second (green under 1 %, yellow under 5 %); the processor's line, the game's,
  the mod's and the total, and the graphics card's, the total and the mod's (each green under 80 % of a refresh, yellow
  up to it, red over), its words made four times a second; and a graph for each, a bar for each frame as wide as its
  time on the clock and as high as its time to twice a refresh, the refresh's line in yellow in the middle, the bar in
  yellow or red as the line's colours, and a red mark at the top of a frame after dropped ones, so that every stutter
  shows as a spike; frames narrower than a pixel go together in one bar, so a graph has some hundreds of rectangles at
  most. **The legend** (`drawLegend`), under the graphs: what each line, colour and number means, beside a drawing of it
  or its name, in the player's language; its texts are drawn as they are kept, so nothing is made for it in a frame.
  **Where:** its own Dear ImGui context, apart from the game's and the menu's, as its frames are made in every frame of
  the game and the menu's are not, drawn with the menu's renderer (`MenuDrawing`, a second instance of it, which logs as
  "performance view"). Flat, at the top of the game's window, in the middle, a fifth of its height
  (`windowPerformancePlace` in `src/ui/panel_layout.cpp`, unit tested), after the menu and before a key's message; in
  the headset into a picture of its own (616 x 350 pixels, its 440 x 250 layout 1.4 times as large), shown on a panel of
  its own (`xr::Headset::kMostPanels`) between the menu's and a key's message, fixed to the head at the top of the view,
  in its middle, 1 m ahead, 0.25 m above the eyes, 0.4 m wide (`performancePanel`, unit tested), above the road ahead;
  and its triangles drawn again at the window's top, for the monitor. With the legend it is 2.3 times as high (616 x 809
  pixels) and grows downwards only, the rest staying where it is; it has a second picture and a panel of its own then,
  as a panel's images are made for one size and a frame on its way may still use them. When the menu is open both show.
  **Cost:** hidden, one branch a frame in the key's handling and in each of the window's paths. Shown, the measuring
  (below) and a Dear ImGui frame of four lines and two graphs, one copy pass and one render pass on the graphics card,
  and in the headset its panel's copy (`docs/performance.md`).
- **Recommendations** (under the Comfort tab's settings, in the launcher and the in-game menu; VR only; product owner,
  2026-12-24): from how long the frames of the last VR session worked, or of this one, which refresh rate of the headset
  fits the PC, what keeps it from a faster one, and which settings may help. Only words: they change no setting, of the
  mod's or of SteamVR's. **What is measured** (`src/advice/play_watch.h`): each frame's work, not the frames a second,
  which SteamVR holds to a whole part of the headset's rate when the game misses it: the render thread's time without
  its waits, and in one frame in ten, 5 to 15 frames apart, the graphics card's (`FrameSampler`, `workOf`). Counted in
  steps of 0.25 ms (`src/common/work_history.h`); left out are the frames the headset did not show, the main menu, a
  frame of over 100 ms and the 2 s after it. A change of a setting that changes the cost starts the count afresh. **What
  is kept:** `DirtTownAugmented-performance.txt` beside the settings (`src/common/play_record.h`), once three minutes
  tell enough: as the headset is taken off, every five minutes of play and as the game ends, whole into another file
  first, on a thread of Windows' pool. It has the counts, the rate and the settings the frames were drawn with, nothing
  about the player. **SteamVR's settings** (`src/steam/steam_folder.cpp`, `src/common/steamvr_settings.h`) are only
  read, from `config/steamvr.vrsettings` in Steam's folder: the render resolution, the refresh rate and whether the
  headset is a Valve Index; with another OpenXR runtime they are not, and the headset's rate is told from how often it
  wants a frame (`HeadsetRate`). **The advice** (`src/common/performance_advice.h`, unit tested on sessions like
  recorded ones): a rate fits when 98 % of the frames are done within a refresh less 5 %; one faster than the headset is
  set to, less 10 %, so that two sessions a little apart do not take turns. The headset's own rate comes first: when it
  does not fit, at most two settings that may help the side that is slow (the processor, the graphics card, or one for
  each), then a rate that fits; without any, the rate every second refresh of which the PC holds. The launcher and the
  menu both work it out from the same counts, the menu once a second while it is open, and
  `src/common/advice_words.h` puts it into the player's words. **Limits:** while SteamVR slows the game down the chips
  clock down, and the work reads some 10 to 20 % long: the advice is cautious then. **Cost,** in VR only: some
  comparisons and three counts a frame, and in one frame in ten the graphics card's marks (two more command lists);
  nothing flat (`docs/performance.md`).
- **Frame timing** (VR only; product owner, 2026-12-23): two switches under Frame Timing in the Graphics tab, both on by
  default (product owner, 2026-12-24), taken at once (the third there, Separate Headset Queue, is above), to compare in
  the headset with the performance view's turn steps: a machine that turns in uneven steps while no frame is late.
  **Steady Game Clock** (`steady_game_clock`; `src/mod/game_clock.h`, its maths in `src/common/steady_clock.h`, unit
  tested), on by default: the game moves its machines by the time its clock says its last frame took. It reads three of
  SDL's clocks, by DirtTownVR's count in the game (its log, 2026-12-23): `SDL_GetTicksNS` some 145 times a frame,
  `SDL_GetTicks` some 3 and `SDL_GetPerformanceCounter` once, its frame timer. Every one of those calls goes through the
  game's table of SDL functions, which SDL's dynamic API reads anew in each call (the game calls the stubs in
  `dirttown.exe`, which jump through the table; a pointer the game kept would be a stub's too), so the hooks go into the
  table at the first frame with the setting in the headset (`game_clock::frameStarts`, each pointer stored whole, as
  other threads read them), and come out again once the setting is off, the game's clock has been SDL's for a whole
  frame and no reading handed out is later than SDL's now: off, the game's clocks are SDL's own, untouched. At each
  frame's start, right after `xrWaitFrame` (`StereoView::startClockFrame`), the game's clock, all three by the same
  offset, is set to where it was at the last start plus the step between this frame's predicted display time and the
  last one's (whole periods of the headset: two after a dropped frame), less 2 % of its distance from SDL's, so that it
  keeps SDL's speed over seconds; between two starts it runs at real speed. A display step that does not move forward or
  is over 100 ms (a hitch, loading) is not followed: the clock goes on at real speed from where it is (resynced). It is
  held within 30 ms of SDL's; in a frame the headset does not show (taken off) it comes back to SDL's by 1 ms a frame at
  most; and no reading is ever below the last one handed out (`neverBack`, a compare-exchange). These are Laffer's
  rules, but for the pull, which there was on the frame's error, not on the distance: his log shows his clock 95 ms
  ahead after a long session. What it removes is the jitter of the frame's start, the wait for the headset's own: what
  the game does between that start and its reading of its frame timer still counts at real speed, so where that start is
  matters too. The log says when it starts and stops, and 10 s after it starts, then every minute (30 times at most) and
  as the game ends: the frames, the steady and resynced steps, how often the game read each clock a frame, how long
  after the frame's start it read its counter on average (where in its frame the game reads its frame timer), and the
  clock's farthest distance from SDL's. **Cost:** off, one branch a frame; on, in each of the game's readings SDL's own
  and a relaxed load, an atomic add and a compare-exchange (some 10 to 20 ns more, a few microseconds a frame at the
  game's 150 readings, estimated: the fake game reads three); at each frame's start three readings of SDL's clocks and a
  few stores; nothing on the graphics card. **Wait for the Headset at Frame End** (`wait_at_frame_end`;
  `xr::Headset::waitAhead`, `StereoView::waitAtEnd`), on by default: without it the mod waits for the headset
  (`xrWaitFrame`, then `xrBeginFrame`) as the game asks for its window image or draws its scene, whichever comes first,
  after the game has moved its world for the frame; with the setting it waits at the end of each frame instead, once the
  frame is handed over and its times are counted, beside `xrEndFrame` where a thread of its own makes that call (The
  headset's own queue, above) (the wait's time is the next frame's), and the next frame's beginning only locates the
  eyes, for the display time that wait predicted. So the wait no longer falls between the game's moving of its world and
  the mod's drawing: the mod's variable work of a frame (the renderer twice, the mirrors, the smoothing, the hand-over)
  is before the wait, which absorbs it, and with the Steady Game Clock the frame's start, where the clock is set, comes
  right before the game's next frame, as in DirtTownVR, which does both. **Latency:** the eyes are located as the game
  draws, as before, now after the game's own work since the wait, so for the same display time the prediction is shorter
  by that work: the head's pose is no older. The game moves its world after the wait, closer to when the frame is shown;
  but its frame's work now all comes after the wait, where without the setting part of it comes before, so a frame that
  needs more than the headset leaves after its wait comes late: on a PC short of time, compare the late frames. **Taken
  off:** a frame the headset shows nothing of (`shouldRender` false) is ended at once in the wait, as before, and the
  game's frame is flat; the wait still paces the game as before; a frame waited for and not yet begun by the game is
  begun as the next game frame begins (`Headset::waitedAhead`), also when the switch has just gone off; the headset's
  events are polled before each wait, as before. The log says when the mod starts and stops waiting at the end.
  **Cost:** none: the same calls, in another place; one flag a frame.
- **The player's turning evened out** (VR only, always, no setting; product owner, 2026-12-24, for comfort): the
  player's own turning of the view, with the stick or the mouse, on foot (heading and tilt, `WalkView`) and looking
  around in a cab (`LookAround`), is shown in even steps. The game turns its camera by the time of a frame as its clock
  has it, by default the frame before's, and by whole counts of the mouse: around a dropped frame a steady turn goes at
  half its speed for a frame, then at double (a session of 2026-12-24). `EvenTurn` (`src/common/even_turn.h`, unit
  tested) learns the turn's speed from the game's steps, over 80 ms, and shows the view at that speed by the headset's
  display time, 20 ms behind it, never past the game's own angle, so it does not swing back, at most 10 degrees behind
  it, and a jump of over 40 degrees in a frame at once. In that session the shown turn strayed 8 % from even around a
  changed step and 4 % in steady frames, the game's 37 and 12 %. It does not hide dropped frames: side by side the
  product owner saw no difference in their stutter. The head's own turning is not touched, nor the machine's: a cab
  turns as the game turns it. After a pause of over 100 ms, and flat, the view is as the game has it. With `debug = on`
  the table of frames has each frame's display time and the headings of the game, of the view and of the seat, and the
  log says every ten seconds how even each was (`src/stereo/stereo_turns.cpp`, `src/common/turn_evenness.h`). **Cost:**
  two exponentials and some additions a frame on the processor; nothing on the graphics card.
- **Eye drawing** (VR only, `eye_drawing`; product owner, 2026-12-24): how the game's renderer draws both eyes, a choice
  under Frame Timing in the Graphics tab, taken at once, One Run by default. **Two Runs** (`two_runs`): the renderer
  once for each eye, from the eye's own place, as described above. **Same Camera** (`same_camera`): once for each eye,
  both from one camera (`pairCamera` in `src/stereo/eye_camera.cpp`, unit tested): it looks along the middle of the two
  eyes' ways, with the head's lean, from behind the eyes' middle by as much as its field of view needs for each eye's
  own place to be inside it, and its field of view, symmetric as the game's, covers every corner of both pictures as
  they go out from each eye (every corner ray from 5 cm to 1 km inside it, in the tests), with an eye's 5 % margin, at
  most 170 degrees upright. A headset whose eyes need more, very wide or far turned apart, gets Two Runs, told once for
  each connection by a level head's eyes (`oneCameraCovers`), and the log says so. Eyes turned outwards, as an angled
  display's, are right in one camera: with 10 degrees each and the fake headset's angles it sees 125 degrees upright,
  and each pixel is what a ray from the eye meets (the `canted` and `cantedrun` runs, whose renderer leaves out what its
  camera does not see); the wider camera costs the game more to draw, not measured. For a Valve Index at 0.9 of width
  over height that is some 126 degrees upright and 18 mm behind the middle; the fake headset's eyes 106 degrees and 24
  mm (its log). The game then works out its shadow maps, its culling and its level of detail once, the same for both
  eyes: the product owner saw the right eye's sharp shadows reach farther than the left's, as the game fitted its sun
  map ahead of each camera it was given (The sun's shadows, above). Each eye keeps its own picture: the game's shaders
  get places relative to the camera it was given, so the eye's view takes them on by the eye's offset from it,
  `drawnFrom` (`eyeMatrices`: the view R⁻¹ T(-d), its inverse T(d) R P⁻¹, so the view at float 48 of the view block is
  no longer a rotation alone), and a place on the screen is where it is from the eye's own camera (the clip positions
  equal, in the tests; the fake game's `samecam` run shows each eye exactly as its `pair` run, which draws each eye from
  its own place: 0 pixels apart). What is not the eye's own any more: what the game works out from its camera's place in
  its shaders (the light on water, specular highlights: from 18 to 35 mm off), the level of detail, which may change
  with the wide view (to look at in the headset), and the mirrors, which the game draws from that camera's reflection,
  so both eyes see the same picture in them, without depth, but in One Run with Enhanced Mirrors on (below). Where the
  mod needs the eye's own place (TAA's, DLSS's and FSR's motion, the mirrors' places) it takes `eyePlace`, the camera's
  place and `drawnFrom`. **One Run** (`one_run`): the renderer once a frame, for the dominant eye, from that camera
  (`StereoView::drawPair`, `src/stereo/stereo_pair.cpp`); each pass of the eye is played again for the other eye right
  after the game ends it, in the same command buffer (`src/stereo/pass_replay.cpp`), so that what the game uploads
  between its passes, cycled or not, is what each pass had (the fake game uploads its pole's places again after its
  scene's pass). The shadow maps and the probes are drawn once, for both eyes, and the mirrors with Enhanced Mirrors
  off. The clods of dirt are left out where they are not in view by a compute shader of the game (`clods_crust`, by the
  view block's first matrix), once a run: it gets the game's own view, the camera's between the eyes, which sees all
  that both see (`StereoView::computeConstants`). Up to 1.0.1 it got the dominant eye's, and the other eye had no clods
  in the strip only it sees, at its outer edge (reported by players, 2026-12-27). On the graphics card the clods in that
  strip are now drawn, which is what two runs draw. *Which passes:* those of the eye by their images' sizes
  (`src/stereo/eye_passes.h`, as the census): a colour image of the scene's size or a half of it down to a 64th, or a
  depth of the scene's own size. *Recorded* (`src/stereo/pass_recorder.h`, unit tested): one pass's calls, each a code
  and its bytes, in an arena that keeps its largest size (recording the same pass again allocates nothing), at most 64
  MB a pass: the pass's targets first, then the constants each stage and slot had as the pass began (SDL keeps them from
  one pass to the next in a command buffer), then every call that sets its state, every draw the game made (a draw left
  out, as the hidden driver, is left out of both eyes) and every constants block as the game gave it. The calls no other
  hook of the mod sees are hooked in `src/mod/record_hooks.cpp`, put into the game's table the first time One Run is
  chosen (or at start with the debug setting, for the census). *Played again* with the real SDL, so no hook sees it: the
  pass begun into the twins of what it drew into, loaded or cleared as the eye's was, never cycled (a twin is drawn into
  in this command buffer only); the lenses' hidden area of the other eye and the machines' blend constant, as an eye's
  pass begins (`otherPassBegun`); every call again, each texture bound to be read that has a twin given its twin, each
  constants block made the other eye's by the same replacement as the eye's own (`otherConstants`, `eyeBlock`, with a
  second `ViewReplacement` made at the first view block from the other eye's matrices); then every slot given again what
  SDL got for the eye drawn, which the game's next passes expect. *Twins* (`src/stereo/eye_twins.cpp`): each made like
  the game's image the first time a pass is played into it, kept, made again when the game made another texture at its
  address, released as the game releases its own (on any thread: at the next pass played), all once Eye Drawing is
  changed from One Run; the twin of the game's final image is the mod's own eye texture of the other eye, so its picture
  needs no copy, unless the game drew into another image than the expected one, which is then copied. The other eye's
  picture is then kept as an eye drawn first in two runs (SMAA, the depth for TAA, DLSS and FSR, from its twins:
  `keepReplayed`), then the dominant eye's from the game's own images. *The mirrors* are played again too with Enhanced
  Mirrors on (`improved_mirrors`, off by default), only in the runs the game draws them in: with it off the mod changes
  nothing of a mirror, and one picture serves both eyes, at no cost. A mirror's pass is recorded and played again as an
  eye's, into twins of its images, its constants made for the other eye's place (`StereoView::inMirror`); then, as the
  game does, the pass over that picture, and the copy of it into the image that has the three mirrors side by side,
  whose twin first gets all of the game's image, then each mirror as it is copied (`src/stereo/mirror_twins.cpp`, which
  knows which twins differ in this run). A mirror that is not drawn in this frame, as it is another's turn, gets the
  picture kept for each eye (`src/stereo/mirror_keeper.cpp`; Mirrors, above). The scene's glasses then read the twin in
  the other eye. What cannot be played again of them (another operation on such an image, one of several layers or
  levels, a pass too large) leaves both eyes the one picture, until One Run is chosen anew, and the log says it once
  (`one run: both eyes see one picture of the mirrors, without depth: ...`); else it says once that each eye sees the
  mirrors from its own place, with the passes, the copies and their megabytes. *What cannot be played again* of the eye
  (a copy, upload, blit or mipmaps of an image of the eye, a compute pass that writes or reads one, a pass shared by
  both eyes that reads one, a pass too large to keep, a twin SDL cannot make) breaks the run: the dominant eye is kept,
  the other drawn in a run of its own as Same Camera, its final image the mod's texture as in two runs, and One Run is
  tried again after 600 frames; a frame whose picture is in no image of the eye (as the picture's size changes) is drawn
  so too, and One Run goes on at the next. The log says each reason once (`one run: a frame is drawn as Same Camera:
  ...`), and once what One Run plays again: its passes, the twins and their megabytes. The census of a run (with the
  debug setting) names the passes and operations. The marks of time: the run with both eyes is the first eye's part
  (`gpu_eye_first_ms`), the last eye's empty. What the fake game checks: its `onerun` run, with a shared depth pass, a
  scene pass into an image of the eye with the pole uploaded anew before and after it, and a last pass that reads that
  image into the final picture, shows each eye exactly as its `pair` run (0 pixels apart; one pass's textures not
  swapped for their twins gives 32 pixels apart, and fails; the row of clods culled for the dominant eye gives 12, and
  fails); its `mirrorrun` run, with two mirrors drawn as the game's, shows each eye exactly as its `mirrorpair` run in
  two runs, and the pole behind the player in each mirror within a pixel of where a convex mirror's image of it is from
  that eye (one picture for both eyes is 1 to 3.5 pixels off, and fails). The log says which way the eyes are drawn as
  it changes, with the camera's distance behind the eyes and its field of view. **Cost:** Same Camera, on the processor
  a few hundred sums a frame for the camera; on the graphics card, in the game, each eye's run draws what the wider
  camera sees, the other eye's part too (estimated 0.1 to 0.4 ms a frame), and the same shadows; in the bench, nothing
  told apart (the fake game's scene leaves nothing out). One Run, on the processor: the game's renderer once instead of
  twice, and for each pass of the eye its calls kept (a copy of a few dozen bytes a call, a constants block copied
  twice) and made again with SDL directly (SDL's own cost of each call, without the game's work around it), each
  constants block made the other eye's (as each eye's in two runs); on the graphics card the same draws as two runs but
  for the shared passes, drawn once (the shadow maps, the probes, and the mirrors with Enhanced Mirrors off). With it
  on, a mirror drawn in the frame, one of those in sight, costs its passes once more, nothing with none in sight: on the
  processor 0.15 to 0.25 ms for a mirror of 600 draws and 1200 constants blocks (the fake game with that many,
  2026-12-25, not in the bench; a pickup's three mirrors had 511 draws a frame before they took turns; a block the mod
  changes for neither eye is given again without being looked through), on the graphics card the mirror's draws again,
  not measured since a mirror's camera sees no more than it shows, in memory some 3 to 4 MB. In memory the twins, some
  250 MB at 2848 x 3168 (estimated: the game's images of the eye); in the bench (`one_run` against `off`, 2026-12-24)
  the processor the same (the fake game's renderer is one pass of one draw, nothing to save: `drawing_ms` 0.041 against
  0.040, the hooks on its constants 0.003 against 0.005), the graphics card 0.006 ms more of 0.324 (the eyes' parts
  0.068 against 0.065: the other eye's pass begun again, the slots' constants given again). What it saves in the game is
  the game's own work in its renderer outside SDL's calls, which only the game can tell: the census of a run gives its
  time and its share in SDL's calls.
- **Axes:** world and room have x right, y up and -z forward, in metres. The room turns, tilts and leans with the
  game's camera. Where the head was at the last recenter stands for the game's camera. Depth is reversed, matrices are
  column by column (`src/common/geometry.h`).
- **Launcher:** finds the game in Steam's libraries and starts it with `SDL3_DYNAMIC_API` naming the mod in the
  launcher's own folder. Nothing is written to the game folder. Before the start it switches off the game's three
  options for cameras that follow the bucket, in each account's `settings.machine.toml` under `%APPDATA%\Dirt Town`
  (`src/launcher/game_options.cpp`): the view in a cab does not follow it with the mod, and the one from outside then
  should not either. **Two buttons to play**, side by side: "Play in VR", whenever VR software is installed
  (`canStartInVr` in `src/launcher/launcher_status.cpp`, unit tested), and "Play on Desktop", which never touches
  OpenXR (`DTVR_PLAY=flat`). The VR software need not run: the mod's connecting to it starts it, and the mod goes on
  flat until a headset answers (Connecting the headset, above). The launcher never asks OpenXR itself, as creating an
  instance starts SteamVR. **VR Software**, a list at the right of the tabs' names, has the OpenXR runtimes installed on
  the PC (`vrSoftware` in `src/launcher/vr_runtime.cpp`, unit tested): Windows' default (`XR_RUNTIME_JSON` in the
  launcher's own environment, else `ActiveRuntime` in the registry, as the mod's OpenXR loader looks for it), those
  registered under `AvailableRuntimes` and not switched off, and SteamVR when it is in a Steam library, registered or
  not. A manifest whose file is gone is left out, and the same file is listed once. The choice is `vr_software` in the
  settings file, the manifest's path, or `auto` for Windows' default; one that is not installed any more is the default
  again, and without a default the first one installed is used. Another than the default is given to the game alone, as
  `XR_RUNTIME_JSON` in its environment (`planStart`): the registry is never written, so no administrator's rights are
  needed and other games keep theirs. What a start puts in the environment is taken out of the launcher's again
  (`startGame`), so that one start does not change the next. **Cost:** none in the game; the launcher reads a few
  registry values and small files more once a second, with the rest of its checklist. It also saves a report for support
  on request: one text file beside the launcher with the versions, the checklist, the VR software and the mod's log,
  without the player's user folder. In the Graphics tab it greys the choices of smoothing this PC cannot run, with why
  in a tooltip, and under the list when the saved one is such (the file is left as it is: the mod then shows the game as
  drawn, and its log says why): DLAA and DLSS without an NVIDIA graphics card named RTX, AMD FSR without a card that
  draws games, either without its files beside the mod (`upscalerSupport` in `src/common/upscalers.h`). The cards come
  from DXGI, part of Windows, on a thread of their own at start, before which nothing is greyed (`graphicsAdapters` in
  `src/launcher/windows_system.cpp`, tens of milliseconds): no device is made and neither vendor's library is loaded in
  the launcher, as NVIDIA's takes two to three seconds to start and loads 59 MB, for a rare answer the name gives too
  (only an RTX card has the tensor cores DLSS needs); a driver too old for DLSS is told by the mod's log, and F4 skips
  it. Its logic is portable and unit tested; the registry, DXGI, the process start and the window are platform code. Its
  settings' tabs are a module of their own (`src/settings_ui`, built on Dear ImGui's core alone, without SDL), which the
  mod's in-game menu draws too.
- **Update of the launcher:** at start the launcher asks GitHub's API for the latest release, once, on a thread; when it
  is newer, "Update available: vX" stands beside the version. It opens a panel (`src/launcher/update_panel.cpp`) with
  the notes, which came in the same answer, as plain lines without Markdown's marks (`plainNotes` in
  `src/launcher/release_notes.cpp`, unit tested), and the choice: Update, Open the Release Page, Not Now. **Nothing is
  ever downloaded or installed by itself** (product owner: an automatic update is a supply chain risk). Update is
  offered only over a copy the installer put there: its entry in Installed apps (the `AppId` in `installer/setup.iss`,
  which CMake writes to `dtvr_version.h`) must name the launcher's own folder (`isInstalledCopy` in
  `src/launcher/install_place.h`, unit tested); a copy the player unzipped is told to unzip the new version over it. It
  is greyed while a game has the mod loaded, whoever started it (`isLoaded` in `src/launcher/windows_system.cpp`),
  looked at once a second while the panel is open, and again before the installer runs. **What is trusted:** GitHub's
  answer over HTTPS, for three things only: the version, three numbers from which every address and the file's name are
  made (`src/launcher/release_check.cpp`), and the installer's size and SHA-256 (`digest`) in the release's list of
  files; without a digest there is no Update. No address, path or name is taken from the answer, and its notes are only
  drawn. Requests go to `github.com`, `api.github.com` and `*.githubusercontent.com` alone, each redirect checked
  (`src/launcher/web_address.cpp`, unit tested). The digest comes from the same place as the file: it shows a file
  damaged or changed on its way, not a release made by somebody who took over the repository. The file goes into a new
  folder with a random name under the user's temporary folder, no more bytes than expected; it is then read back, hashed
  with Windows' BCrypt and held open against any change until it runs (`src/launcher/update_file.cpp`, unit tested). On
  any failure, or when the player cancels, the file goes and the panel says why (`src/launcher/update_download.cpp`).
  The installer runs with `/SILENT` (its progress window, no questions), `/NOCANCEL`, as the installed version is
  removed first, and `/STARTLAUNCHER`, which starts the new launcher at the end; the launcher closes for its files to be
  replaced. The folder is removed at a later start. **Cost:** none in the game, and no request more at start.
- **The Nexus Mods version** cannot go online, as Nexus Mods forbids updaters. What the launcher does about updates is
  behind one interface, `src/launcher/updater.h`, with two makers in a library each: `src/launcher/github_updater.cpp`,
  with the web requests and the download, and `src/launcher/installer_link.cpp`. CMake's `DTVR_UPDATER=OFF` links the
  second: the launcher then holds none of the updater's code, nor WinHTTP. Beside the version it shows "Get Easy
  Updates", which opens a panel (`src/launcher/installer_panel.cpp`): that this version does not look for updates, the
  address of the installer's page on GitHub, and which file to copy to keep the settings. Its button opens that page in
  the player's browser. The mod is the same. Every build compiles both makers. The build workflow builds this second
  layout after the normal one; the release workflow zips it as `dirt-town-augmented-nexus-vX.Y.Z.zip` and, once the
  GitHub release is out, uploads it to Nexus Mods, when the repository variable `DTVR_NEXUS` is `on` and it is not a
  pre-release (secret `NEXUSMODS_API_KEY` of the environment `nexus`, which only `main` can use, and variable
  `NEXUS_FILE_ID`). **Cost:** none in the game.
- **The virus scan** of a release: before it is published, the job `scan` of the release workflow has VirusTotal scan
  the installer, the two zips, the launcher of each version and the mod (`tools/virus_scan.py`, unit tested). What the
  scanners say of each file, with a link to its report, goes at the end of the release notes, and `virus-scan.json`
  beside the release's files, where the README's badge reads the worst file's count. The scan never stops a release: a
  file that could not be scanned is written down as "not scanned", and a flagged one is a warning of the workflow. The
  key is the secret `VT_API_KEY` of the environment `virustotal`, which only `main` can use, in a job that cannot write
  to the repository. VirusTotal keeps the files and shares them with the makers of the scanners.
- **Version details:** the launcher's exe and the mod's DLL say in their Properties what they are, their version, who
  makes them and the licence (`src/version.rc.in`, filled in by `dtvr_version_details` in `CMakeLists.txt`).
- **The product's name**, as players see it, is set once, `DTVR_PRODUCT_NAME` in `CMakeLists.txt`: the launcher's exe
  (`Dirt Town Augmented.exe`), its window and heading, the report's first line, the log's first line and the application
  name the VR software is given take it from the generated `dtvr_version.h`. The mod's own files have the name without
  spaces, written where they are read (`DirtTownAugmented.dll`, `DirtTownAugmented.ini`, `DirtTownAugmented.log`,
  `DirtTownAugmented-performance.txt`, `DirtTownAugmented-frames.csv`, `DirtTownAugmented-report.txt`). The code's
  `dtvr` and `DTVR_` prefixes are from the name before 1.0.0, Dirt Town VR; no player sees them.
- **Installer** (`installer/setup.iss`, Inno Setup 6): the release layout, the files where the zip has them, installed
  for the player alone and without administrator rights, in `%LOCALAPPDATA%\Programs\<product name>`: the mod and the
  launcher write beside themselves (`DirtTownAugmented.ini`, `DirtTownAugmented-performance.txt`,
  `DirtTownAugmented.log` and `DirtTownAugmented-frames.csv` in `mod`, `DirtTownAugmented-report.txt` beside the
  launcher), which Program Files would not allow. A Start menu shortcut, a desktop one ticked by default, and the
  launcher started on the last page if the player leaves that ticked, or by itself at the end of an update from the
  launcher (`/SILENT /STARTLAUNCHER`). Its `AppId` is fixed for good, a rename included:
  Windows finds the earlier install by it, so a new version goes into the same folder, replaces every file of the
  program, whatever their version numbers, and leaves the files written at run time alone, as they are not the
  installer's. Just before the new files go in, after the launcher and the game, if open, were offered to be closed, the
  installed version's own uninstaller runs silently, which keeps the run-time files: so a program file the new version
  no longer ships does not stay behind. Its log lists exactly what that version installed, where a pattern could not
  tell a dropped language file from a player's own translation. Uninstalling (Installed apps; the entry is the player's
  own, under `HKEY_CURRENT_USER`) removes the installer's files and shortcuts; when the player answers Yes to its
  question (No by default), or silently with `/REMOVESETTINGS`, the whole folder too. In English, French and German, as
  the launcher. The name, version, publisher and address come from the build's generated `dtvr_product.iss`, which CMake
  writes; `tools/build_installer.py` builds it from a fresh `cmake --install`, and `tools/installer_test.py` updates an
  older version it builds with files the newer one drops, uninstalls and installs it again, silently in a scratch
  folder. Not signed. Nothing in the mod changes for it.
- **Languages:** every text the launcher shows has a name (`src/common/texts.h`) and its words in a language file,
  `lang/en.txt` for English: the one place to change the wording. CMake builds that file into the launcher, so every
  text has words even without it, and copies `lang` beside the mod (`mod/lang` in the release). A translation is a copy
  of it, such as `fr.txt` and `de.txt`; what it lacks stays English, and the lint checks that ours lack nothing. The
  launcher shows the player's choice, else Windows' own language, else English (`src/launcher/language_files.cpp`).
  The report for support stays in English. The preview draws each translation, to see that its words fit.

## Source map

| Path | What |
| --- | --- |
| `src/mod/dllmain.cpp` | the DLL entry point; starts nothing (Windows calls it under the loader lock) |
| `src/mod/sdl_entry.cpp` | `SDL_DYNAPI_entry`: where the game loads the mod; starts the log, has the real SDL fill the table |
| `src/mod/real_sdl.h`, `src/mod/real_sdl.cpp` | loading the real SDL and its two functions the mod needs |
| `src/mod/hotkey.h` | a press of one of the mod's actions |
| `src/mod/controllers.h`, `src/mod/controllers.cpp` | the gamepad's and the joysticks' buttons for the mod's actions, and which of them the game must not see |
| `src/mod/pad_buttons.h`, `src/mod/pad_buttons.cpp` | the buttons of the gamepad the game plays with, for the mod's actions |
| `src/mod/input_hiding.h`, `src/mod/input_hiding.cpp` | the game's other readings of the player's input (the mouse's state and motion, the modifiers, joysticks), at rest while the menu is open; and a joystick's button up while it is the second of a combo |
| `src/mod/log.h`, `src/mod/log.cpp` | the log file, `DirtTownAugmented.log`: timestamped, flushed per line, any thread |
| `src/mod/module_paths.h`, `src/mod/module_paths.cpp` | where the mod and the game are on disk |
| `src/mod/sdl_table.h` | the game's table of SDL functions |
| `src/mod/sdl_hooks.h`, `src/mod/sdl_hooks.cpp` | the SDL functions the mod replaces, to follow the game's device, frames, passes and shader constants |
| `src/mod/record_hooks.h`, `src/mod/record_hooks.cpp` | the game's calls inside its renderer only the census of a run and One Run need: the end of a pass, every call that sets its state, compute passes, copies and mipmaps; in the game's table only when needed |
| `src/mod/game_gpu.h`, `src/mod/game_gpu.cpp` | the Direct3D 12 objects inside SDL's GPU device, textures and command buffers |
| `src/mod/graphics_loss.h`, `src/mod/graphics_loss.cpp` | says in the log that the graphics card was lost, why, and how the game was played then: a thread that sleeps until it happens |
| `src/mod/missing_texture.h`, `src/mod/missing_texture.cpp` | an empty texture in the place of one the game draws with though it does not exist, which would crash SDL |
| `src/mod/frame_limiter.h`, `src/mod/frame_limiter.cpp` | the Frame Rate Limit's wait at the end of each frame, on a high-resolution waitable timer and a short spin, while the headset does not pace the game |
| `src/mod/monitor_rate.h`, `src/mod/monitor_rate.cpp` | the refresh rate of the monitor the game's window is on, read again only when SDL says it may have changed, for the Frame Rate Limit's choice "Monitor" and its name in the menu |
| `src/mod/game_clock.h`, `src/mod/game_clock.cpp` | the Steady Game Clock: the game's three SDL clocks hooked in its table while the setting is on, moved on by the headset's display step at each frame's start, and what the log says of them |
| `src/mod/hook_clock.h`, `src/mod/hook_clock.cpp` | how long the mod's hooks on the game's many short calls take, by the processor's counter of cycles, with the debug setting or while the performance view is shown |
| `src/xr/openxr_d3d12.h` | OpenXR's headers for Direct3D 12, and owning handles for its objects |
| `src/xr/connection_state.h` | what to do next about the headset: look for it, open its session, leave it, wait until the player asks again (unit tested) |
| `src/xr/connection_words.h` | what the player is told of the connection, with the VR software's name and the key (unit tested) |
| `src/xr/openxr_check.h`, `src/xr/openxr_check.cpp` | an OpenXR call's result checked, and its failure logged |
| `src/xr/headset_finder.h`, `src/xr/headset_finder.cpp` | creates the OpenXR instance and asks it for a headset, on a thread of its own after the first attempt |
| `src/xr/headset_link.h`, `src/xr/headset_link.cpp` | carries out the connection's steps, between that thread and the session |
| `src/xr/headset.h`, `src/xr/headset.cpp` | the OpenXR session on the game's device, on a Direct3D 12 queue of the mod's own or the game's: opening it with a headset that was found, following its state, ending |
| `src/xr/headset_frame.cpp` | the headset's frames: waiting for each, as the game begins to draw or at the end of the frame before, where the eyes will be, showing the pictures and panels |
| `src/xr/headset_mask.cpp` | the part of each eye's picture the lenses never show, from OpenXR's visibility mask |
| `src/xr/frame_thread.h`, `src/xr/frame_thread.cpp` | the thread that hands the headset its finished frames and begins the next one, one for a session; what it does with a runtime that does not answer |
| `src/xr/swapchain.h`, `src/xr/swapchain.cpp` | the images of one picture, an eye's or a panel's, that the OpenXR runtime shows |
| `src/xr/graphics_marks.h`, `src/xr/graphics_marks.cpp` | marks of time in the graphics card's work on a frame, read back as each part's time and the time it stood idle, in each frame with the debug setting or while the performance view is shown, else in one in ten in VR |
| `src/xr/queue_commands.h`, `src/xr/queue_commands.cpp` | commands of the mod's own on a Direct3D 12 queue, the game's or the session's, after the work already on it or once another queue has signalled a fence: a list, three allocators and a fence |
| `src/xr/image_copier.h`, `src/xr/image_copier.cpp` | copying the pictures into the runtime's images, in such commands: at once on the game's queue, or in two steps, on the game's and then on the session's |
| `src/ui/interface_mirror.h`, `src/ui/interface_mirror.cpp` | the game's interface as a picture of its own, and the panels for it and the cursor |
| `src/ui/interface_hooks.h`, `src/ui/interface_hooks.cpp` | the SDL functions the game draws its interface with, repeated for that picture |
| `src/ui/panel_layout.h`, `src/ui/panel_layout.cpp` | where the interface and the cursor are in the room, the menu, a message and the performance view in the headset and on the window (unit tested) |
| `src/ui/message_image.h`, `src/ui/message_image.cpp` | a message's picture, drawn with Windows' font: white letters on a dark plate, a long message on two lines |
| `src/stereo/foot_look.h`, `src/stereo/foot_look.cpp` | the player's own turning of the view in first person: up and down on foot, every way on the dirt bike; the mouse at the game's speed (unit tested) |
| `src/ui/key_message.h`, `src/ui/key_message.cpp` | a message for two seconds when a key of the mod changes something, longer for a sentence on the headset's connection: its picture, and its panel in the headset |
| `src/ui/window_message.h`, `src/ui/window_message.cpp` | that message, and the notice while the headset is off, on the game's window, over the game's interface |
| `src/ui/window_message.hlsl`, `src/ui/window_message_shaders.h`, `src/ui/window_message_shaders.cpp` | the two shaders that draw it, and their compiled code with the commands that make it |
| `src/ui/panel_picture.h`, `src/ui/panel_picture.cpp` | a picture of the mod's own sent to the graphics card for a panel |
| `src/mod/mod_texts.h`, `src/mod/mod_texts.cpp` | the words of the mod's messages, from the launcher's language files in the player's language |
| `src/ui/cursor_image.h`, `src/ui/cursor_image.cpp` | the cursor's picture, a white arrow with a black edge (unit tested) |
| `src/stereo/stereo_view.h`, `src/stereo/stereo_view.cpp` | one frame in the headset: the game's renderer once for each eye, and both pictures |
| `src/stereo/stereo_connection.cpp` | the headset coming and going while the game runs, and the key between VR and the desktop: what is set up as one connects, and what the player is told, the notice while the headset is off included |
| `src/stereo/run_census.h`, `src/stereo/run_census.cpp` | with the debug setting, what one run of the game's renderer does (passes, compute, copies, constants, time in SDL), logged for each new kind of run |
| `src/stereo/stereo_pair.cpp` | One Run: the renderer once for both eyes, the other eye's passes played again, both pictures kept, a frame that cannot be played drawn as Same Camera |
| `src/stereo/stereo_turns.cpp` | the player's turning of the view: the times it is evened out by, and what the log and the table of frames say of it |
| `src/stereo/pass_replay.h`, `src/stereo/pass_replay.cpp` | the eye's passes recorded as the game makes them and played again for the other eye right after each, into its twins, with its constants, and the mirrors' passes and copies with Enhanced Mirrors on; what cannot be played again, and why |
| `src/stereo/eye_twins.h`, `src/stereo/eye_twins.cpp` | the other eye's copies of the game's images of the eye, made the first time, released with the game's; the final one the mod's own eye texture; the same at another size, for the Streamer View |
| `src/stereo/mirror_twins.h`, `src/stereo/mirror_twins.cpp` | the other eye's copies of the mirrors' images in One Run, and which of them differ from the game's in this run |
| `src/stereo/pass_recorder.h`, `src/stereo/pass_recorder.cpp` | one pass's calls and each slot's constants, kept in arenas that keep their largest size, to be played again for the other eye (unit tested) |
| `src/stereo/eye_passes.h`, `src/stereo/eye_passes.cpp` | which passes of a run draw the eye's own picture, a mirror's, or what both eyes share, by their images' sizes, and those sizes for a picture of another size (unit tested) |
| `src/stereo/stereo_streamer.cpp` | the Streamer View: the game drawn once more in each frame from the player's head, at the window's size and smoothed on its own, for the monitor while the headset is worn |
| `src/stereo/sized_images.h`, `src/stereo/sized_images.cpp` | the game's images of the eye, each made anew at the window's size, that the Streamer View's run draws into and reads |
| `src/stereo/eye_textures.h` | how the mod's textures for a picture are made, like the game's image it is drawn into |
| `src/stereo/image_redirect.h`, `src/stereo/image_redirect.cpp` | a texture of the mod in the place of one of the game's images in the game's SDL calls: the eye drawn first goes straight into it; or of several, for the Streamer View; or of the sun's shadow maps, for Sharper Shadows |
| `src/stereo/shadow_atlas.h`, `src/stereo/shadow_atlas.cpp` | Sharper Shadows: the copy of the game's shadow maps at twice their size, and the two numbers of the view block that count its texels |
| `src/stereo/render_hook.h`, `src/stereo/render_hook.cpp` | the hooks on the game's renderer and its resize function |
| `src/stereo/renderer_finder.h`, `src/stereo/renderer_finder.cpp` | finding the game's renderer while the game runs |
| `src/stereo/resize_finder.h`, `src/stereo/resize_finder.cpp` | finding the game's function that sets the size of the scene |
| `src/stereo/picture_maker.h`, `src/stereo/picture_maker.cpp` | telling the pictures the game makes of modded machines from its scene: the mod leaves them alone |
| `src/stereo/game_code.h`, `src/stereo/game_code.cpp` | which game function an address is in, what the program calls just before a function, and whether it uses a text |
| `src/stereo/call_inspector.h`, `src/stereo/call_inspector.cpp`, `src/stereo/call_thunks.asm` | watching the calls of game functions of unknown signature |
| `src/stereo/game_camera.h`, `src/stereo/game_camera.cpp` | the game's camera and view block: recognising them, replacing the matrices (unit tested) |
| `src/stereo/hidden_mesh.h`, `src/stereo/hidden_mesh.cpp` | the lenses' hidden area as corners in an eye's picture, and the depth to draw it at, from how the game uses depth (unit tested) |
| `src/stereo/hidden_area.h`, `src/stereo/hidden_area.cpp` | the lenses' hidden area drawn into the eyes' depth images, so the game shades nothing there, and black in the eye the monitor shows |
| `src/stereo/edge_smoothing.h`, `src/stereo/edge_smoothing.cpp` | the edges in each eye's picture, or in the Streamer View's, smoothed with SMAA, in three passes after the game has drawn it, as a setting |
| `src/stereo/edge_smoothing.hlsl`, `src/stereo/edge_smoothing_shaders.h`, `src/stereo/edge_smoothing_shaders.cpp` | the shaders of those passes, around SMAA's reference implementation, and their compiled code with the commands that make it |
| `src/stereo/eye_motion.h`, `src/stereo/eye_motion.cpp` | what smoothing over frames needs of an eye's camera: each frame's shift of the picture by less than a pixel, and the matrix from a pixel to where it was in the last picture, for what stands still and for what moves with the seat (unit tested) |
| `src/stereo/frame_smoothing.h`, `src/stereo/frame_smoothing.cpp` | each eye smoothed over frames, as a setting: by the mod's own pass (TAA), with NVIDIA's DLAA, or drawn with fewer pixels and enlarged with its DLSS; the size the game draws at, the eye's depth kept in the game's commands, and after them one command list with each eye's pass of the mod's own, or its motion pass and DLSS |
| `src/stereo/taa.h`, `src/stereo/taa.cpp` | the mod's own smoothing over frames (TAA): a Direct3D 12 compute pipeline that mixes an eye's picture with its last result, read where each pixel's point was |
| `src/stereo/taa.hlsl`, `src/stereo/taa_shaders.h`, `src/stereo/taa_shaders.cpp` | the compute shader of that pass, and its compiled code with the command that makes it |
| `src/stereo/taa_maths.h` | the sums of that pass, one number at a time, read by the shader and by C++: the colour space, the weights, the box, the mix, the rounding (unit tested) |
| `src/stereo/enlarging.h`, `src/stereo/enlarging.cpp` | what drawing fewer pixels for DLSS to enlarge needs worked out: the size the game draws at, from the one DLSS names; how many shifts of the picture there are; the mip bias of the game's texture samplers (unit tested) |
| `src/stereo/motion_pass.h`, `src/stereo/motion_pass.cpp` | the image of each pixel's motion since the frame before, from the eye's depth and its two cameras: a Direct3D 12 compute pipeline |
| `src/stereo/motion_pass.hlsl`, `src/stereo/motion_pass_shaders.h`, `src/stereo/motion_pass_shaders.cpp` | the compute shader of that pass, and its compiled code with the command that makes it |
| `src/stereo/fsr.h`, `src/stereo/fsr.cpp` | AMD's FSR API: its DLLs loaded from the mod's folder, which FSR runs on the game's graphics device, one FSR context for each eye, and each frame's dispatch in a command list |
| `src/stereo/upscale_picture.h` | what a vendor's smoothing over frames (DLSS, FSR) is given of one eye: the picture, its depth, the motion of its pixels, the mode, the sizes and the frame's shift |
| `src/stereo/dlss.h`, `src/stereo/dlss.cpp` | NVIDIA's NGX: started on the game's device, asked whether DLSS can run and which size it draws best from, one DLSS feature for each eye, and their evaluation in a command list |
| `src/stereo/mirror_crop.h`, `src/stereo/mirror_crop.cpp` | the part of the dominant eye the game's window shows, in the window's shape, or where all of it goes (unit tested) |
| `src/stereo/mirror_seat.h` | where a machine's mirrors are placed from: the driver's eyes when upright on the seat and the machine's right, kept while the seat is missed (unit tested) |
| `src/stereo/mirror_turn.h`, `src/stereo/mirror_turn.cpp` | the machines' mirrors turned and curved: which of a machine's mirrors a glass is, the change of its picture's view-projection for an eye with the cut at the turned glass, the keys of each mirror (unit tested) |
| `src/stereo/mirror_pass.h`, `src/stereo/mirror_pass.cpp` | a mirror's picture changed in every block of shader constants of its pass (unit tested) |
| `src/stereo/mirror_pictures.h`, `src/stereo/mirror_pictures.cpp` | the mirrors in a run of the game's renderer: the camera the game is to draw each from, which mirror a pass draws, and the change of its picture for the eye it is drawn for |
| `src/stereo/mirror_cone.h`, `src/stereo/mirror_cone.cpp` | the camera that sees what a mirror shows every eye, and little more (unit tested) |
| `src/stereo/mirror_fit.h`, `src/stereo/mirror_fit.cpp` | how much more the outside mirror farther from the driver is curved, to show as much as the nearer one (unit tested) |
| `src/stereo/mirror_rota.h`, `src/stereo/mirror_rota.cpp` | which of the mirrors in sight is drawn in this frame, in turn (unit tested) |
| `src/stereo/mirror_keeper.h`, `src/stereo/mirror_keeper.cpp` | the mirrors' pictures kept for each viewer and put back where the game cleared them, for those not drawn in this frame |
| `src/stereo/hidden_area.hlsl`, `src/stereo/hidden_area_shaders.h`, `src/stereo/hidden_area_shaders.cpp` | the two shaders that draw it, and their compiled code with the command that makes it |
| `src/stereo/eye_camera.h`, `src/stereo/eye_camera.cpp` | the camera and matrices of an eye, from the game's camera and the headset, the player's head between the two, and the line of sight (unit tested) |
| `src/stereo/outline_tags.h`, `src/stereo/outline_tags.cpp` | which of the game's draws are machines and which the ground and nature, by their pixel shader, for no black ink on either (unit tested) |
| `src/stereo/outline_choices.h`, `src/stereo/outline_choices.cpp` | the width of each type of the game's outlines in the eye's picture, in whole pixels and a strength below them, and the player's other choices for them as the two numbers the mod's outline shader reads |
| `src/stereo/outline.hlsl`, `src/stereo/outline_shaders.h`, `src/stereo/outline_shaders.cpp` | the mod's copy of the game's outline shader, with the steps of its ring on whole pixels, so distant grade sticks keep their outline, each type of outline as the player chooses: its width, and the black ink around grade sticks or not, and the chain's spot on machines and logs; its compiled code, with the command that makes it; and how the game's own file is known |
| `src/stereo/steady_camera.h`, `src/stereo/steady_camera.cpp` | telling a cab from other views, and the level horizon (unit tested) |
| `src/stereo/shadow_probe.h`, `src/stereo/shadow_probe.cpp` | where the game's shadow maps lie around an eye or the flat picture, from its shader constants, for the log (unit tested) |
| `src/stereo/figure_finder.h`, `src/stereo/figure_finder.cpp` | where the player's own figure is, driver, walker or rider, from what the game draws (unit tested) |
| `src/stereo/eye_mover.h`, `src/stereo/eye_mover.cpp` | the actions that move the view in a cab |
| `src/stereo/figure_memory.h`, `src/stereo/figure_memory.cpp` | the player's own figure from the game's memory, before the game draws |
| `src/stereo/walk_view.h`, `src/stereo/walk_view.cpp` | first person on foot, crouching there, and first person on the dirt bike and the snowmobile (unit tested) |
| `src/stereo/chase_view.h`, `src/stereo/chase_view.cpp` | the camera behind the player, locked to the character in the headset, and damped (unit tested) |
| `src/stereo/cab_entry.h`, `src/stereo/cab_entry.cpp` | when to ask the game for the cab view (unit tested) |
| `src/stereo/seat_view.h`, `src/stereo/seat_view.cpp` | the view from a fixed place above the driver's seat (unit tested) |
| `src/stereo/look_input.h`, `src/stereo/look_input.cpp` | whether the player is looking around, or the game moves its camera by itself (unit tested) |
| `src/stereo/look_around.h`, `src/stereo/look_around.cpp` | looking around in a cab with the mouse, the gamepad or the arrow keys, damped (unit tested) |
| `src/gamedata/reader_hook.h`, `src/gamedata/reader_hook.cpp` | a hook on the function the game reads some of its settings with, one or all of them |
| `src/gamedata/bucket_follow.h`, `src/gamedata/bucket_follow.cpp` | a cab camera that does not follow the bucket |
| `src/gamedata/mirror_hook.h`, `src/gamedata/mirror_hook.cpp` | the game's function that makes a mirror's camera, given the camera the mod wants, with Enhanced Mirrors only |
| `src/gamedata/mirror_draw_hook.h`, `src/gamedata/mirror_draw_hook.cpp` | the game's functions that draw its mirrors and pick the machines' parts for each, so that only the mirrors whose turn it is are drawn, with Enhanced Mirrors only |
| `src/gamedata/shadow_hook.h`, `src/gamedata/shadow_hook.cpp` | the game's function that makes the matrices of its shadow maps, so that the sharp one lies around the player in VR |
| `src/gamedata/head_listener.h` | where the player's head is for the game's sound, how long that holds, and the game's camera with the head in its place (unit tested) |
| `src/gamedata/sound_hook.h`, `src/gamedata/sound_hook.cpp` | a hook on the game's function that updates its sound: heard from the player's head in VR |
| `src/gamedata/sound_places.h`, `src/gamedata/sound_places.cpp` | finding that function, and the play screen's call of it (unit tested) |
| `src/gamedata/nearby_actions.h`, `src/gamedata/nearby_actions.cpp` | what the game offers to do nearby: finding the function that lists it and the one that knows the chain in hand, and the list without the vehicles (unit tested) |
| `src/gamedata/nearby_hook.h`, `src/gamedata/nearby_hook.cpp` | a hook on that function: no vehicle offered with the chain or a winch's hook in hand |
| `src/gamedata/change_view_hook.h`, `src/gamedata/change_view_hook.cpp` | a hook on the game's function that does an action: a press of its Change view noted for the mod |
| `src/gamedata/look_behind_hook.h`, `src/gamedata/look_behind_hook.cpp` | a hook on the game's function that says whether a control is down: a tap of its Look behind noted for the mod |
| `src/gamedata/look_behind.h` | a tap of that control told from a hold (unit tested) |
| `src/gamedata/view_controls.h`, `src/gamedata/view_controls.cpp` | finding the game's own controls for the view: those two functions, the action's and the control's number, and the longest tap (unit tested) |
| `src/gamedata/step_hook.h`, `src/gamedata/step_hook.cpp` | the time the game's steps of its world take, with the debug setting only |
| `src/gamedata/driver_seat.h`, `src/gamedata/driver_seat.cpp` | the driver's seat still or bouncing, as chosen for the mode the game started in |
| `src/gamedata/code_search.h`, `src/gamedata/code_search.cpp` | looking for short pieces of machine code in the game's program, with the bits of a register left open: what the searches below are made of (unit tested through them) |
| `src/gamedata/named_reader.h`, `src/gamedata/named_reader.cpp` | finding the function that reads a setting, or keeps it in an object, by the settings' names (unit tested) |
| `src/gamedata/player_places.h`, `src/gamedata/player_places.cpp` | where the game's world keeps what the player controls, the function that sets the aim on foot, the one for the drill's spot, the one that reads the walk's controls, the play screen's action wheel, the functions that make and draw the mirrors, the shadow maps' and the world's steps, found in the game's code (unit tested) |
| `src/gamedata/aim_hook.h`, `src/gamedata/aim_hook.cpp` | a hook on the game's function that sets the ray its tools on foot aim along: the player's line of sight in its place |
| `src/gamedata/aim_work.h`, `src/gamedata/aim_work.cpp` | the game's function that works out what its aim on foot meets, asked for the chain as for the spray can (unit tested) |
| `src/gamedata/aim_spot_hook.h`, `src/gamedata/aim_spot_hook.cpp` | a hook on the game's function that says where its renderer draws the drill's spot: a spot where the other tools on foot aim |
| `src/gamedata/walk_hook.h`, `src/gamedata/walk_hook.cpp` | a hook on the game's function that reads a control: the two walk controls turned by the head's turn, so the walker walks where the player looks |
| `src/gamedata/player_machine.h`, `src/gamedata/player_machine.cpp` | the name of the machine the player controls, read from the game's world |
| `src/gamedata/view_record.h`, `src/gamedata/view_record.cpp` | what the game's record of its view says: what its camera follows, and its arm behind the player (unit tested) |
| `src/gamedata/play_screen.h`, `src/gamedata/play_screen.cpp` | whether the game's action wheel is open, read from the stack frame of the game's play screen |
| `src/gamedata/caller_frame.h`, `src/gamedata/caller_frame.cpp` | the stack frame of a function among the callers, found by unwinding the stack as Windows does (unit tested) |
| `src/common/geometry.h` | vectors, rotations and matrices |
| `src/common/steady_feet.h` | the place under a view that goes with the player's feet, without the shaking of the ground (unit tested) |
| `src/common/soft_ride.h` | a vehicle's turning, tilt and jolts softened for the view of who sits in it (unit tested) |
| `src/common/soft_turn.h` | an angle of the view with the drag of a tripod's fluid head (unit tested) |
| `src/common/chase_math.h` | the game's camera behind the player as the game works it out, and its raise without unrest (unit tested) |
| `src/common/shadow_fit.h` | where the game's sharp shadow map lies around the player and how much it covers (unit tested) |
| `src/common/ride_fall.h` | whether the bike the player rides lies on its side (unit tested) |
| `src/common/aim_ray.h` | the ray the game's tools on foot aim along, and the player's sight in its place as the game's camera moves (unit tested) |
| `src/common/aim_spot.h` | the spot where the tools on foot aim: which tools have one, and its size beside the drill's (unit tested) |
| `src/common/walk_way.h` | the head's turn from the game's camera, and the walk's two controls turned by it (unit tested) |
| `src/common/eye_view.h` | where an eye is and what it sees, and where the player last recentered |
| `src/common/direction_words.h` | how far a mirror is turned or the camera moved, each direction a word (unit tested) |
| `src/common/eye_angles.h` | an eye's turn and field of view in degrees, and the angle between the eyes, for the log (unit tested) |
| `src/common/pad_capture.h` | the combo the player chooses, from the buttons pressed and let go on any controller, beside switches that stay on (unit tested) |
| `src/common/controller_button.h` | a gamepad's button, or a joystick's button or hat direction by its model and number, and its name in the settings file (unit tested) |
| `src/common/button_words.h` | an action's buttons in the player's words, short and with the controllers' names (unit tested) |
| `src/common/panel.h` | a flat picture that hangs in the room |
| `src/common/machine_values.h` | what the player has set for each kind of machine: how far the view is moved in its cab, how far its mirrors are turned (unit tested) |
| `src/common/play_mode.h` | VR or the desktop, and a value the player keeps for each of them (unit tested) |
| `src/common/keys.h` | the mod's actions, their key combos and controllers' buttons, and their names in the settings file (unit tested) |
| `src/common/live_settings.h` | which settings the running mod takes at once and which at the next start, and what the mod and the launcher each write to the settings file (unit tested) |
| `src/common/advanced_settings.h` | the settings of the Camera tab, and those of the Graphics tab under Advanced: how many are not at their defaults, all of them put back, and the one Outline Width for three types of outline (unit tested) |
| `src/common/slider_steps.h` | the round values the settings' sliders stop at (unit tested) |
| `src/common/menu_input.h` | what the game still gets of the player's input while the menu is open, and the menu's pointer (unit tested) |
| `src/common/mod_input.h` | which actions are down from the keyboard and the controllers, and which buttons the game must not see (unit tested) |
| `src/common/frame_times.h` | where the time of a frame goes, part by part, summed up for the log and frame by frame for a table (unit tested) |
| `src/common/graphics_loss.h` | the log's words for why the graphics card was lost, and the settings that change what it is given (unit tested) |
| `src/common/graphics_parts.h` | the parts of the graphics card's work on a frame, the marks of time between them, each part's time from the marks, the time it stood idle, and which parts are the mod's (unit tested) |
| `src/common/performance_stats.h` | the performance view's numbers: dropped frames from the headset's display times or the monitor's refresh, late frames, the last second's rates and times, how evenly a machine turns, how each fares, the frames kept for its graph (unit tested) |
| `src/common/display_period.h` | how often the headset wants a frame: its software's word, checked against the display times it predicts (unit tested) |
| `src/common/performance_advice.h` | the recommendations: which refresh rate a session's frames fit, what limits the PC, which settings may help (unit tested) |
| `src/common/advice_words.h` | the recommendations in the player's words, a line each (unit tested) |
| `src/common/work_history.h` | how long a VR session's frames worked, as counts, what of the session counts, the frames the graphics card is timed in, the headset's rate (unit tested) |
| `src/common/play_record.h` | the last VR session's measurements and the settings it was played with, and the file they are kept in (unit tested) |
| `src/common/steamvr_settings.h` | SteamVR's render resolution, refresh rate and headset, out of its settings file's text (unit tested) |
| `src/common/even_turn.h` | the player's turning of the view shown in even steps by the headset's display times (unit tested) |
| `src/common/turn_evenness.h` | how even a turn is as the game gives it and as it is shown, for the log (unit tested) |
| `src/common/frame_pace.h` | the pace of the frames while the headset does not set it: the Frame Rate Limit's deadlines, the performance view's budget on the desktop (unit tested) |
| `src/common/steady_clock.h` | the game's clock in the headset's rhythm: each frame's step by the display times, resynced past a hitch, held near the real clock and pulled back to it, never going back (unit tested) |
| `src/common/log_line.h` | the text of one log line (unit tested) |
| `src/common/sdl_version.h` | SDL's packed version number as text (unit tested) |
| `src/common/settings.h` | what the player can choose, and the file it is kept in (unit tested) |
| `src/common/upscalers.h` | NVIDIA's and AMD's files beside the mod, and whether a PC's graphics cards can run DLSS and FSR, for the launcher (unit tested) |
| `src/common/text_file.h` | reading a whole text file |
| `src/common/texts.h` | every text the player reads, by name; a language file's words read over them, words in braces filled in, the language chosen (unit tested) |
| `src/common/utf8.h` | file paths to and from UTF-8 text |
| `src/launcher/key_values.h`, `src/launcher/key_values.cpp` | parser of Valve's KeyValues format, Steam's file format |
| `src/launcher/steam_library.h`, `src/launcher/steam_library.cpp` | finding a game in Steam's libraries |
| `src/launcher/game_start.h`, `src/launcher/game_start.cpp` | how the game is started with the mod: executable, folder, environment |
| `src/launcher/windows_steam.h`, `src/launcher/windows_steam.cpp` | Windows: whether Steam runs, starting the game's process |
| `src/steam/steam_folder.h`, `src/steam/steam_folder.cpp` | Windows: where Steam is installed, and SteamVR's settings read from there, for the launcher and the mod |
| `src/launcher/windows_system.h`, `src/launcher/windows_system.cpp` | Windows: the active OpenXR runtime, those registered and the layers, the Windows version and language, the graphics cards, by name and through DXGI with their makers |
| `src/launcher/vr_runtime.h`, `src/launcher/vr_runtime.cpp` | the VR software installed, by the names in its OpenXR manifests, and the one to use (unit tested) |
| `src/launcher/game_options.h`, `src/launcher/game_options.cpp` | switches off the game's options for cameras that follow the bucket (unit tested) |
| `src/launcher/report.h`, `src/launcher/report.cpp` | the text of the report for support (unit tested) |
| `src/launcher/launcher_status.h`, `src/launcher/launcher_status.cpp` | what the launcher knows before starting, whether the game can start, on the desktop and in VR, and the checklist the player sees (unit tested) |
| `src/launcher/launcher_view.h`, `src/launcher/launcher_view.cpp` | the launcher's window: title and version, the checklist in one line when ready, the settings' tabs, beside their names the list of the VR software, under them the language and the launcher's own options, error text and buttons, with Dear ImGui |
| `src/settings_ui/settings_tabs.h`, `src/settings_ui/settings_tabs.cpp` | the settings in five tabs, Comfort, Camera, Graphics, Controls and Quality of Life, with Dear ImGui, for the launcher and the mod's in-game menu, whose window is here too: the first three in a column for VR and one for the desktop, Graphics with what few players need to change in a fold at its end, Advanced; in the game, "(after restart)" after what the game takes only as it starts |
| `src/menu/menu.h`, `src/menu/menu.cpp` | the in-game menu: its Dear ImGui context, made when it first opens, its frames, where it is drawn |
| `src/menu/menu_input.h`, `src/menu/menu_input.cpp` | the game's SDL events into the menu's Dear ImGui context: keys by where they are, the mouse and its pointer, the wheel, typed text |
| `src/menu/menu_drawing.h`, `src/menu/menu_drawing.cpp` | the menu's renderer, and the performance view's: Dear ImGui's textures and triangles drawn through SDL's own functions, in a copy pass and a render pass |
| `src/menu/performance_view.h`, `src/menu/performance_view.cpp` | the performance view: its Dear ImGui context, made when it is first shown, its frames, its picture for the headset and its place on the window |
| `src/menu/performance_window.h`, `src/menu/performance_window.cpp` | what the performance view shows: its lines in colour, its two graphs and its legend, with Dear ImGui |
| `src/advice/play_watch.h`, `src/advice/play_watch.cpp` | follows a VR session's frames for the recommendations, and writes their file out of the frames' way |
| `src/menu/menu.hlsl`, `src/menu/menu_shaders.h`, `src/menu/menu_shaders.cpp` | the shaders that draw the menu, and their compiled DXIL code |
| `src/joysticks/joystick_reader.h`, `src/joysticks/joystick_reader.cpp` | which joysticks are open and which of their buttons are down, for the mod in play and for the player's choice in the launcher and the menu (unit tested) |
| `src/settings_ui/style.h`, `src/settings_ui/style.cpp` | the look of both: the fonts, the colours, and the small widgets both draw (a switch's box, a tooltip, a link, a heading) |
| `src/settings_ui/key_labels.h` | what is printed on the keys of the player's layout, from SDL's keymap, for the launcher and the menu |
| `src/settings_ui/key_capture.h`, `src/settings_ui/key_capture.cpp` | the gamepad buttons the player presses to choose an action's, from Dear ImGui's, and the keys that cancel or clear |
| `src/launcher/language_files.h`, `src/launcher/language_files.cpp` | the launcher's languages: English built in from `lang/en.txt`, the files in the mod's `lang` folder (unit tested) |
| `src/launcher/release_check.h`, `src/launcher/release_check.cpp` | whether a newer release is out: GitHub's answer read, with the installer's size and SHA-256, the versions compared, and the addresses made from a version (unit tested) |
| `src/launcher/json.h`, `src/launcher/json.cpp` | a strict reader of JSON, for GitHub's answer (unit tested) |
| `src/launcher/release_notes.h`, `src/launcher/release_notes.cpp` | a release's notes from Markdown to plain lines (unit tested) |
| `src/launcher/web_address.h`, `src/launcher/web_address.cpp` | the web addresses the launcher may ask: HTTPS on GitHub's hosts (unit tested) |
| `src/launcher/install_place.h` | whether this copy was installed by the installer or unzipped by the player (unit tested) |
| `src/launcher/windows_web.h`, `src/launcher/windows_web.cpp` | HTTPS requests to GitHub with Windows's own web client, for the update notice and the download |
| `src/launcher/updater.h` | what the launcher does about newer versions, behind one interface with two makers, one of them linked |
| `src/launcher/github_updater.cpp` | the updater of the usual version: asks GitHub at start, downloads and runs the installer when the player says so |
| `src/launcher/installer_link.cpp` | in its place in the Nexus Mods version, which never goes online: the panel about the installer, and its page in the browser |
| `src/launcher/update_file.h`, `src/launcher/update_file.cpp` | Windows: the downloaded installer on the disk: written to a folder of its own, checked, run, removed |
| `src/launcher/update_download.h`, `src/launcher/update_download.cpp` | Windows: the download of an update on a thread, with its progress and how it ended |
| `src/launcher/update_panel.h`, `src/launcher/update_panel.cpp` | the panel about a newer version, with Dear ImGui: its notes and the choice to install it |
| `src/launcher/installer_panel.h`, `src/launcher/installer_panel.cpp` | the Nexus Mods version's panel, with Dear ImGui: where the installer of the version with updates is |
| `src/launcher/panel_window.h`, `src/launcher/panel_window.cpp` | the frame of a panel over the launcher's window, for the two above |
| `src/launcher/launcher_window.h`, `src/launcher/launcher_window.cpp` | opening, drawing and closing the launcher's window, with SDL 3, no taller than its monitor's room |
| `src/version.rc.in` | the details Windows shows of the launcher and the mod in their Properties, filled in by CMake |
| `src/launcher/launcher.rc`, `src/launcher/launcher.ico` | the launcher's icon, drawn by `tools/make_icon.py`: in its exe, and in its window and taskbar button |
| `src/launcher/main.cpp` | the launcher's entry point: keeps the checklist current, starts the game with the mod, saves the report |
| `tests/common_test.cpp` | the unit tests of `src/common` |
| `tests/launcher_test.cpp` | the unit tests of the launcher's portable code |
| `tests/update_test.cpp` | those of its update: GitHub's answer, the notes, the addresses, the installed copy |
| `tests/launcher_preview/launcher_preview.cpp` | draws the launcher's view into PNG files without a window, each tab in each language, the panels about a newer version and about the installer, and the performance view with its legend, and the clean pictures for the README, to look at it and as a test: it fails when a tab does not fit in the window and would scroll, or the VR software's name beside the tabs' names |
| `tests/test.h` | the unit test harness: `TEST(name)`, `CHECK`, `CHECK_NEAR` |
| `tests/test_main.cpp` | runs every test and reports each one |
| `tools/lint.py` | the lint: repository checks, formatting, Markdown, Python (with its unit tests), workflows, clang-tidy |
| `tools/check_repo.py` | repository checks: CMake lists, file headers, documentation drift, text hygiene |
| `tests/gamedata_test.cpp` | the unit tests of finding what the mod reads and hooks in the game's code: its setting readers, its world, its tables and its functions |
| `tests/windows/hook_test.cpp` | MinHook on a function with AVX instructions, as the game has |
| `tests/windows/caller_frame_test.cpp` | finding a caller's stack frame from three calls below it |
| `tests/windows/update_file_test.cpp` | that only the released file passes, that nobody can change it then, and that nothing is left behind |
| `tests/windows/adapters_test.cpp` | the graphics cards as DXGI lists them, with their makers, the VR software registered on the PC, and that starting the game leaves the launcher's environment as it was |
| `tests/windows/frame_thread_test.cpp` | the thread that hands the headset its frames: the order of its calls, and a runtime that does not answer |
| `tests/windows/graphics_loss_thread_test.cpp` | that a lost graphics card is told once, by itself and before a failed call returns, and one let go of never, on Windows' software card |
| `tests/windows/joystick_reader_test.cpp` | the reading of joysticks, over made-up ones: no call without a bound button, only the bound model open, joysticks that come and go, switches that stay on |
| `tests/windows/slider_test.cpp` | the settings' sliders under the mouse and the keyboard, in the Camera tab |
| `tests/stereo_test.cpp` | the unit tests of the stereo view's maths |
| `tests/eye_motion_test.cpp` | the unit tests of each frame's shift and of where a pixel was in the frame before |
| `tests/enlarging_test.cpp` | the unit tests of the size drawn for DLSS, the count of shifts and the textures' mip bias |
| `tests/taa_test.cpp` | the unit tests of the sums of the mod's own smoothing over frames, which its shader reads from the same file |
| `tests/pair_camera_test.cpp` | the unit tests of the one camera both eyes are drawn from: it sees all of both eyes, and each eye's picture through it is the eye's own |
| `tests/connection_state_test.cpp` | the unit tests of the headset's connection: when it is looked for, when only the player's asking goes on, and the words |
| `tests/direction_words_test.cpp` | the unit tests of a turn's and an offset's words: directions, rounding, nothing at all |
| `tests/eye_angles_test.cpp` | the unit tests of the eyes' angles, straight and turned outwards |
| `tests/pass_recorder_test.cpp` | the unit tests of keeping one pass's calls and each slot's constants, and of allocating nothing the second time |
| `tests/eye_passes_test.cpp` | the unit tests of telling the eye's passes from the shared ones by their images' sizes |
| `tests/shadow_probe_test.cpp` | the unit tests of reading the game's shadow maps from its view block |
| `tests/steady_clock_test.cpp` | the unit tests of the steady game clock's steps |
| `tests/even_turn_test.cpp` | the unit tests of the player's turning evened out, on foot and in a cab |
| `tests/performance_advice_test.cpp` | the unit tests of the recommendations: the counts, their file, SteamVR's settings, the advice and its words |
| `tests/frame_pace_test.cpp` | the unit tests of the Frame Rate Limit's deadlines |
| `tests/performance_test.cpp` | the unit tests of the performance view's numbers, and of the parts of the graphics card's work |
| `tests/display_period_test.cpp` | the unit tests of how often the headset wants a frame, with SteamVR's own numbers |
| `tests/seat_test.cpp` | the unit tests of the view fixed to the driver's seat |
| `tests/walk_test.cpp` | the unit tests of first person on foot |
| `tests/steady_feet_test.cpp` | the unit tests of the view over rough ground: kerbs, stairs, slopes, falls and jumps, at 72 to 144 Hz |
| `tests/soft_turn_test.cpp` | the unit tests of the camera's drag as it turns, and of the dampings in the settings file |
| `tests/soft_ride_test.cpp` | the unit tests of a vehicle's turning, tilt and jolts softened, and of looking around in its cab |
| `tests/ride_test.cpp` | the unit tests of the view from the dirt bike's rider, and of a fallen bike |
| `tests/chase_view_test.cpp` | the unit tests of the camera behind the player, locked to the character |
| `tests/look_around_test.cpp` | the unit tests of looking around, in a cab and outside |
| `tests/mirror_test.cpp` | the unit tests of the machines' mirrors: their cameras, their turns, their curve, which is drawn when, and which mirror is which |
| `tests/aim_test.cpp` | the unit tests of aiming on foot: the ray's maths, the sight of two eyes, finding the game's function |
| `tests/aim_spot_test.cpp` | the unit tests of the spot where the tools on foot aim: the tools, its size, finding the game's function |
| `tests/sound_test.cpp` | the unit tests of the sound heard from the player's head: finding the game's function, how long a pose holds, the head between two eyes |
| `tests/nearby_actions_test.cpp` | the unit tests of what the game offers to do nearby: finding the two functions in code as both builds have it, and which actions are left out |
| `tests/view_controls_test.cpp` | the unit tests of the game's own controls for the view: finding them in code and a table as both builds have them, and what the game is told of a tap and a hold of Look behind |
| `tests/walk_way_test.cpp` | the unit tests of walking where the player looks: the head's turn, the push turned, finding the game's code |
| `tests/ui_test.cpp` | the unit tests of the panels' places and the cursor's picture |
| `tests/graphics_loss_test.cpp` | the unit tests of the log's words for a lost graphics card, and of the settings beside them |
| `tests/live_settings_test.cpp` | the unit tests of which settings the running mod takes at once: every line of the settings file |
| `tests/advanced_settings_test.cpp` | the unit tests of the settings counted and put back in the Camera tab and under Advanced |
| `tests/menu_test.cpp` | the unit tests of the settings menu: what the game still gets while it is open, its pointer and its place |
| `tests/fake_game/fake_game.cpp` | a stand-in for the game, with a renderer and an interface like the game's; ctest runs it flat, in VR, in VR with smoothed edges, in VR with DLAA and a striped wall that stands in the world, in VR with DLSS Quality, the wall, fewer pixels drawn and the sampler's mip bias (both skipped where DLSS cannot run), in VR with the mod's own smoothing over frames and the wall, which then also moves on its own (on every graphics card), flat with that smoothing, in VR with AMD's FSR Native AA and the wall (skipped where FSR cannot run), flat and in VR with the mod's settings menu opened, used and closed by keys sent to its window, and flat and in VR with the performance view, its legend shown and both hidden by its key, in VR counting the frames the fake headset drops, in VR with a session's measurements kept for the recommendations, with a headset that comes while the game runs, with one that drops out, comes back and whose runtime closes, launched flat and switched to VR and back by the key, also with a runtime that never ends the session, with eyes turned outwards, each pixel checked against a ray cast from the eye, with mirrors to look into, drawn in turn, with the Streamer View, smoothed in each way, and with the graphics card taken away while it plays, which the log must tell; `tools/bench.py` runs it at a real headset's size, with more frames and the graphics card's clock held still |
| `tests/fake_game/fake_scene.hlsl`, `tests/fake_game/fake_scene_shaders.h` | the shaders the fake game draws its scene with, depth tested, with a thin line and two edges for the smoothing, the wall of the DLAA and DLSS runs, drawn through the game's view, and the check that the shadow maps are read where they were drawn; and their compiled code |
| `tests/fake_headset/fake_headset.h`, `tests/fake_headset/fake_headset.cpp` | an OpenXR runtime for tests: a headset nobody wears, of 90 Hz, whose lenses hide a corner of each picture, and which gives a test the pictures it was shown, the eyes' and the panels'; its eyes can have a real headset's size, by hand, it can skip display periods, as if frames were dropped, not be there at first, drop out or end its session as a test asks, end it as the game asks or never answer that, take as long as SteamVR to be handed a frame, or never come back from it, hold the session's queue as SteamVR does, turn its eyes outwards and be a plain runtime (another name, no hidden area, no pictures with blue first); it counts the instances and sessions created, the calls made beside each other, and the frames handed over on another thread |
| `tools/smoke_test.py` | calls the built mod's entry point as the game does, without the game; run by CI |
| `tools/run_game.py` | starts Dirt Town with the mod from a build folder, for testing in the game |
| `tools/game_memory.py` | finds what the mod reads in the game's exe: texts, the code using them, patterns (`docs/game-memory.md`) |
| `tools/memory_watch.py` | watches the running game's memory while the player presses a key, to find what it changes (`docs/game-memory.md`) |
| `tools/write_watch.py` | catches the game's code that writes a place in its memory, as a debugger (`docs/game-memory.md`) |
| `tools/profile_session.py` | a spoken session that measures each frame while the player sits, turns, digs and walks, and sums each step up, part by part; or sums the frames up by the smoothing that ran |
| `tools/bench.py` | a bench of the mod's cost, part by part, that repeats: the fake game at a real headset's size, once for each choice of the smoothing, with the graphics card's clock held still (`docs/performance.md`) |
| `tools/pointer_path.py` | a spoken session that finds the pointers from the player's machine or the world to the seat and the walker |
| `tools/outline_check.py` | draws the mod's outline shader beside the game's and compares every pixel, where the game is installed; checks that it would catch a fault, and what each of the player's choices does to each type of outline; `--time` measures the pass with each choice; `--write` compiles `outline.hlsl` into `src/stereo/outline_shaders.cpp` |
| `tools/seat_layout.py` | a spoken session that checks the seat's frame each machine's own function gives, and the walker's place, against the driver the mod reads |
| `tools/make_icon.py` | draws the launcher's icon, `src/launcher/launcher.ico`, with plain Python |
| `tools/readme_images.py` | lays the clean pictures of the launcher and the menu's tabs, which the tests draw, out with a title and short lines over a game picture into the README's, `docs/images/ui_*.png`, with Microsoft Edge headless and plain Python |
| `installer/setup.iss` | the Windows installer's script, for Inno Setup 6: the release layout, where it is installed, its shortcuts, what uninstalling keeps |
| `tools/build_installer.py` | builds the Windows installer with Inno Setup 6 from a fresh release layout, with the product's name and version from the build |
| `tools/installer_test.py` | updates an older version it builds, uninstalls and installs the installer again, silently in a scratch folder, and checks what is where each time; run by CI |
| `tools/release_plan.py` | whether a merge into `main` is released, its version and notes (`tools/test_release_plan.py`) |
| `tools/virus_scan.py` | has VirusTotal scan a release's files, and writes what its scanners say for the release notes and the README's badge (`tools/test_virus_scan.py`) |
| `tools/hooks/` | the git pre-commit hook: the lint without clang-tidy |
| `.github/workflows/build.yml` | CI: Windows build and tests, the installer built and tested, Linux tests, lint; also run by the release |
| `.github/workflows/release.yml` | continuous delivery: every merged pull request is tagged and released, with the installer, the zip and their virus scan, and uploaded to Nexus Mods |
