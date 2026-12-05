# video-scale

Makes fullscreen render at the **desktop resolution, filling the whole screen** (native fill),
instead of rendering the picked "mode" into a corner and leaving the rest black. Also lands a
faithful, tested port of upstream's `r_videoscale` scale math as the foundation for genuine
sub-native render scaling later.

The scale here sizes the whole frame, HUD and menus included. `features/dynres` scales only the
3D scene inside that frame, below it, as the GPU's load asks.

## Why this exists

After borderless-video, fullscreen is a borderless desktop window that never switches the display
mode. But our engine still sized the render target to the *requested resolution* (e.g. 1280×800),
so on a larger desktop the frame rendered into the bottom-left corner and the rest was black.
Upstream (GZDoom/UZDoom) fixed the whole class in `b65b83edb` (2018-06-17) by retiring the
fullscreen resolution grid and always sizing the framebuffer to the window's client/drawable size,
with `vid_scalefactor`/`vid_scalemode` providing *optional* sub-native rendering that upscales to
fill.

## >>> SUPERSEDED-BY-UPSTREAM <<<

**This is a faithful stand-in, meant to be replaced by the upstream commit later.** Every touch
point is marked `[rc4l] video-scale` / `SUPERSEDED-BY-UPSTREAM` in the code so it is easy to find
and lift out. When upstream's render-buffers video backend is ported wholesale, prefer replacing
this unit's callers with upstream's `r_videoscale.cpp` verbatim and deleting the bespoke wiring.

The backend draws the frame into an offscreen target at the render/virtual size and draws it up to the
window, linearly filtered, at present (`features/hwrender/diligent/dgtarget.cpp`).

### Per-frame resize reconcile

`DiligentFrameBuffer::FollowClientSize` compares the render size against the client size **every frame**
and resizes when they differ, exactly as upstream's `OpenGLFrameBuffer::Update` does (uzdoom@c3702ae9e).

This used to be gated on a `zx_videoScaleDirty` flag, because the client-size query then went
through `SDL_GL_GetDrawableSize`, an expensive Cocoa/Metal call on macOS. That reasoning died with
the SDL backend -- the Cocoa path reads the view's backing bounds, which is cheap. The gate was also
wrong: any resize that did not raise the flag (a window drag, a fullscreen toggle, an OS-driven
resize) left the render target stale with no way to notice. Comparing the sizes *is* the check, so
the flag was removed rather than left unread.

### The client-vs-render split

The OS window is the **client** size (the desktop for fullscreen borderless; the requested size for
a window). What the engine renders is the **virtual** size from the scale unit (== `SCREENWIDTH`).
`I_SetMode` sets the framebuffer to the virtual size and stashes the client size for window
creation; the backend draws its offscreen target up to the window at present.

## The pure unit

`computation/videoscale_compute.{h,cpp}` (+ `_test.cpp`, 100% coverage) is a header-pure, faithful
port of upstream's `vScaleTable` and `v_MinimumToFill` math (Copyright 2017 Magnus Norddahl, Rachael
Alexanderson; BSD-3-Clause / GPL-3.0-or-later). `ComputeScaledViewport(...)` combines upstream's
`ViewportScaledWidth` / `ViewportScaledHeight` / `ViewportPixelAspect` into one pure function that
takes every engine input (scale mode, factor, custom size, crop-aspect, active ratio, min bounds)
as a parameter. No engine/GL/SDL/CVAR includes.

## Files

- `computation/videoscale_compute.{h,cpp,_test.cpp}` — the pure, tested math (scale table +
  `ComputeScaledViewport` + `ComputeScalePresentPlan`). No engine/GL/SDL includes.
- `videoscale.cpp` — the CVAR glue (`vid_scalemode`, `vid_scalefactor`, `vid_scale_custom*`,
  `vid_cropaspect`) + `vid_showcurrentscaling`. Faithful to upstream's `r_videoscale.cpp` surface.
  Listed in `src/CMakeLists.txt` (engine target only — it isn't a `*_compute.cpp`, so it's not in
  the test build). Also the per-frame reconcile's engine half (`videoscale.h`): `ReconcileRenderSize`
  (the render size the cvars ask for and what reaching it takes) and `ResizeScreenInPlace` (the canvas,
  the mode state, the status bar and the 3D view), shared by both frame buffers.

## In-place engine edits (enumerate every one — features/README.md law)

- `posix/sdl/hardware.cpp` — `I_SetMode`: compute the client size (desktop for fullscreen, requested
  size for a window), run `ComputeScalePresentPlan` to get the virtual render size, pass that on as
  width/height, and stash the client size. `EXTERN_CVAR`s + `#include`s the unit.
- `posix/sdl/sdlvideo.cpp` — create the SDL window at the stashed **client** size (not the render
  size); defines the `zx_pendingClientWidth/Height` stash.
- `src/features/hwrender/backendvideo.cpp` — `DiligentFrameBuffer::FollowClientSize` calls
  `ReconcileRenderSize` and `ResizeScreenInPlace`; the backend draws at the window's size whatever the screen's.
- `wadsrc/static/menudef.txt` — `VideoModeMenu`: "Render scale mode" + "Render scale factor" plus
  the `ScaleModes` OptionValue list.

## Platforms

Both backends: SDL2 (macOS/Linux) and the native Win32 backend do the client/render split (each
platform's `ClientSize` reads the drawable / client rect). See
[[windowed-video]] for the Win32 window details.

## Not in scope (tracked follow-ups)
- Per-monitor `vid_adapter` selection for fullscreen; High-DPI (retina) native-pixel rendering via
  `SDL_WINDOW_ALLOW_HIGHDPI` (today we fill at the desktop point size and let the OS upscale).
