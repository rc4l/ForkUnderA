# features/frame

The frame, driven around the backend's renderer.

`framedriver` is the engine's renderer (`CreateFrameDriver`), wrapping the backend's (`CreateBackendRenderer`)
and forwarding every call to it. Each frame it runs the backend's `BeginFrame`, then `BeginPlayerFrame`, then its
`RenderView`, so the frame's shared state is set up once: `r_viewLens`, the player's field of view and aspect,
and `r_frameSerial`, which `P_BobWeapon` steps `curbob` by, so a frame bobs once. Its `Init`, which every start
runs (a `wad_reload` restart's too), first has the backend forget its textures (`ForgetBackendTextures`), since
the start makes them all again. `computation/overlaypicture_compute` decides whether a frame whose 2D is empty
keeps the offscreen picture already painted.

`StandaloneScene` is the backend's scene for the view set up now:

- the job pool woken (`features/jobs` `Wake`), since its workers sleep between frames and the walk's clip is the
  frame's first job;
- the upkeep: the dynamic stream, last frame's sprites, projected decals, horizons;
- on a new tic, the sweep, and the tic stream's derive opened on the beside pool, joined after the player's own
  walk (`fua_tic_overlap`, `features/sprites` `BeginTicSprites`);
- the visibility walks (`features/visibility`), with the particles, the actors in stacked views and
  mirrors, and the decals each view saw;
- the re-bake of what moved or relit among what the walks reached (`InvalidateMovedSectors`);
- the camera textures a walk saw (`MarkSeenCameraTextures`, with `computation/cameraseen_compute`, its surfaces read across the lanes);
- the sweep of the actors in view (`features/sprites`).

`computation/actorcull_compute` is the sweep's frustum test, padded by the actor's size since a sprite
is wider than the point it stands on. The sweep culls chunks of the actor records on the job lanes and joins their
kept lists in chunk order, so the batch is in record order as one pass made it (`scene/actor_sweep`).
It culls with the matrix of the view being built (`hwrender::ViewMVPNow`), not `SceneMVP`, which still holds the last
frame's view, or a camera texture's, until this frame records; the `sweepcull` scenario (a quarter turn a frame in a
ring of columns) fails on a build that culls with the last frame's.

A camera texture's view is a scene of its own, as GL's `RenderViewpoint` is. Its pass draws straight from the dynamic
stream, so the view clears the stream and fills it alone, with the camera's own walk's particles and decals
(`WalkCameraView`) and the actors its sweep keeps (`levelmesh::CameraCapture`), before the player's view clears it again.
Of those it draws only the ones in or poking into a sector its walk reached (`KeepReached`), since a cone runs on through
every wall: a security screen in ZDCMP2 derived some 2,500 sprites a frame it never showed (`cameracull`).
`BeginRecordViewpoint` marks the viewpoint's own map section for every view, as GL's `ProcessScene` does. The
`cameraactors` scenario (a camera aimed at columns and a particle fountain in a room the player never sees) fails on a
build whose camera picture draws the player's last frame instead.

`playerview` is the player's view:

- `BeginPlayerFrame`: a new camera's interpolation reset, the tic fraction and clock, particles, last
  frame's camera textures, the fixed colormap and the lens;
- `BeginViewpoint`/`EndViewpoint`: which view the walks belong to, the frame set up from the camera,
  the view area and `features/viewsetup`'s view through the viewpoint's lens, then the frame count and
  interpolations;
- `MarkMapSection`.

`RenderPlayerView` is the backend's frame: those, then `StandaloneScene`, then the weapon, the targeter
and the screen tint into the 2D capture.

`levelrenderer` is the half of the renderer interface that is the level, its lights, fog and pitch
limits. The backend's renderer and the frame driver derive from `FLevelRenderer`. Its `PreprocessLevel` and
`CleanLevelData` also set up and free the backend's mesh, bake state and walks. `RenderBackendCamera` hands a
camera texture's view to the backend.

`computation/oracle_compute` is the tally `features/gamecopy`'s copy checks keep: comparisons, differences and
the first few described.

## Diagnostics

For judging what a player sees rather than what the engine counts (queue #43; `fuactl screen` reads the
screen itself):

- `fua_viewtrace [frames] [file.csv] [class ...]` (`viewtrace`, `computation/viewtrace_compute`): the angle each
  frame's main view was drawn with, whether a tic ran, and the gaps and lumps in the turning; the file has
  each frame's phases and when its view was set up and its present began on the steady clock, which
  `fuactl screen` lines up against the compositor's frames. `fua_viewtrace end` writes it early; it holds up
  to 300000 frames, minutes at any frame rate. Each class named adds where its first actor is drawn,
  or where the light it carries is when `.light` follows the name.
- `fua_debug_orbit <degrees>` and `fua_debug_orbit_period` (`debugorbit`, `computation/debugorbit_compute`):
  the aim swept in a circle every frame through the mouse's own path, for repeatable motion.
- `fua_debug_framestall_us` (`framestall`, `computation/framestall_compute`): CPU time burned on every frame,
  to test what a slow frame does to the picture, beside the tic in flight where tics run on the game thread;
  `fua_debug_playsim_us` burns it inside each tic's playsim, on whichever thread runs it, as a heavy fight's tic does.

## In-engine hooks

- `win32/hardware.cpp`, `posix/sdl/hardware.cpp` and `posix/cocoa/i_video.mm` `I_CreateRenderer`:
  `CreateLaunchRenderer` (`backendrenderer.cpp`), the backend's renderer under `CreateFrameDriver`.
- `r_renderer.h` `FRenderer::BeginFrame`: the frame prologue, which the driver runs once a frame.
- `r_utility.h`/`.cpp`: `r_viewLens` and `r_frameSerial`; `p_pspr.cpp` `P_BobWeapon` steps `curbob` once
  per `r_frameSerial`.
- `backendrenderer.cpp` `FBackendRenderer`, moved from `features/hwrender` so the backend does not call the
  frame: an `FLevelRenderer` whose `RenderView` is
  `RenderPlayerView`. Its `RenderTextureView` is a camera's viewpoint, `StandaloneScene` and
  `RenderBackendCamera`.
- `features/gamecopy/gamecopy.cpp`: an `OracleTally` for each copy check.
- `d_main.cpp` `D_RunFrame`: `DebugFrameStall` after the tics run, or in `D_DisplayBesideTic` for a threaded frame, `DebugOrbit` before the frame is drawn.
- `d_main.cpp` `D_Display`: `FrameClock` for the animated textures and sky scroll, so `fua_debug_frameclock` pins
  them with the warps and a capture does not depend on when it was taken.
- `fua_viewtrace`'s mouse columns: `win32/i_mouse.cpp` `FRawMouse::ProcessRawInput` (`NoteRawMouse`), `Grab`
  and `Ungrab` (`NoteMouseGrabbed`); `win32/i_input.cpp` `WM_ACTIVATEAPP` (`NoteAppActive`); `d_main.cpp`
  `D_PostEvent` (`NoteMouseEvent`).
