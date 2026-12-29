# features/display

The screen's palette brightness and gamma curve, for the backend's frame buffer
(`features/hwrender/backendvideo.cpp`) and its present pass (`features/hwrender/diligent/dgtarget.cpp`).

Gamma, contrast and brightness are applied by the shader that draws the finished frame to the window. The
engine never sets the monitor's own gamma ramp: that ramp covers the whole desktop, a crash left it changed,
and setting it from several engines at once is the likely cause of a Windows desktop compositor crash.
`tools/removed-api-tripwire.sh` fails on a call that would bring it back. Screenshots and recordings read the
frame before the curve.

`computation/display_compute` holds both, tested:

- `ComputePaletteBrightness`: the base palette's mean brightness, which the screen's tint darkens a
  colormap by;
- `ComputeGammaCurve`: what that shader applies to each channel, from `Gamma`, `vid_contrast` and `vid_brightness`.

`display.h` holds what a frame buffer keeps of them: `ScreenColors` (the palette as it was taken, its
brightness and the flash, loaded on a new frame buffer and a game restart) and `CurrentGammaCurve`.

## In-engine hooks

- `features/hwrender/backendvideo.cpp` `DiligentFrameBuffer`: a `ScreenColors` member behind `UpdatePalette`,
  `GetPalette`, `GetFlashedPalette`, `SetFlash`, `GetFlash` and `GameRestart`.
- `features/hwrender/diligent/dgtarget.cpp` `DrawPresentPass`: `CurrentGammaCurve`, for each present.

## Tests

`computation/display_compute_test.cpp` holds the curve to the ramp's old formula, and the `displaygamma` scenario
holds what each renderer presents to it.
