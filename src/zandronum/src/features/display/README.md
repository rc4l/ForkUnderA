# features/display

The screen's palette brightness and hardware gamma ramp, for the backend's frame buffer
(`features/hwrender/backendvideo.cpp`).

`computation/display_compute` holds both, tested:

- `ComputePaletteBrightness`: the base palette's mean brightness, which the screen's tint darkens a
  colormap by;
- `ComputeGammaRamp`: the 768-entry ramp from `Gamma`, `vid_contrast` and `vid_brightness`.

`display.h` holds what a frame buffer keeps of them: `ScreenColors` (the palette as it was taken, its
brightness and the flash, loaded on a new frame buffer and a game restart) and `CurrentGammaRamp`.

## In-engine hooks

- `features/hwrender/backendvideo.cpp` `DiligentFrameBuffer`: a `ScreenColors` member behind `UpdatePalette`,
  `GetPalette`, `GetFlashedPalette`, `SetFlash`, `GetFlash` and `GameRestart`, and `CurrentGammaRamp` in `DoSetGamma`.
