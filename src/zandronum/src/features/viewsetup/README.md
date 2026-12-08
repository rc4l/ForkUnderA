# features/viewsetup

The view a frame is drawn from, set up once, which the backend and the walks read through `CurrentView()`
(GL's `FGLRenderer::RenderViewpoint` worked these out for itself):

- the pitch, stretched by the level's pixel ratio since the playsim treats it as 1:1;
- the roll;
- the lens it is seen through (`fov`, `ratio`, `fovRatio`, as `RenderViewpoint` takes them), which the
  backend's projection reads, so a forced aspect ratio is stretched across the window as GL stretches it
  and the walks' frustum covers the picture;
- the actor the eye is in, which is not drawn (none in the chase camera or a dead player's death camera);
- the walks' frustum half-angle (`FrustumAngle`): GL's estimate, or the widest heading through the lens's
  screen corners once pitched and rolled if that is wider, since the estimate fell short of a 4:3 lens's
  bottom corners pitched past about 30 degrees (queue #58);
- the yaw and the vector the view faces (`SetViewAngle`), which `TurnView` turns for a mirror's walk;
- how far the two sky layers have scrolled at the frame's clock (GL's `mSky1Pos` and `mSky2Pos`);
- whether the level has a dynamic light.

`spriteview.h`/`.cpp` is the view state sprite derivation asks without naming a renderer
(`SpriteViewProvider`, `SpriteView()`), moved from `features/hwrender`; `InstallSpriteView` installs one answered from this view. `ViewCameraFromEngine` fills
the backend's camera from the engine's view, the roll included, which the backend's view turns by as GL's does, `CameraChanged` says the player's camera switched (so the frame
starts uninterpolated) and `ForgetCamera` forgets it on a new frame buffer or a game restart.
`SpritesTakeDynamicLight` says whether sprites, the weapon and decals take dynamic light this frame.

`SetViewArea` places the eye in its render sector, inside its floor and ceiling, and finds its area
against a height transfer (`in_area`), for the player's view and a skybox's walk alike. `FixedColormap` is the
player's fixed colormap as GL's `SetFixedColormap` picks it (`ComputeFixedColormap`), `FixedColormapShadeFor`
what main.fp then does to every texel (`ComputeFixedColormapShade`: a special colormap's ramp, light
amplification's or a torch's tint), and `ComputeFovRatio`
the lens's ratio; `ComputeSeesOwnBody` is the chase and death camera's test, and `ComputeMaxViewPitch`
Zandronum's pitch limits.

`computation/viewsetup_compute` holds the pitch, frustum, sky scroll, view vector, view area, eye
clamp and fixed colormap arithmetic, and the base and offset of a view actor's own view angles
(`ComputeViewAngleBase`, `ComputeViewAngleOffset`, for `A_SetViewAngle` and its siblings), tested.

## In-engine hooks

- `features/hwrender/diligent/dgscene.cpp` `CurrentCamera`: the lens, through `ComputeCameraLens`
  (`features/hwrender/computation/backendview_compute`).
- `features/visibility/viswalk.cpp`: the player's view actor, every walk's frustum, a skybox walk's
  `SetViewArea` and a mirror walk's `TurnView`, and the view vector and angles inside a portal view.
- `features/hwrender/diligent/dgsky.cpp`: the sky's scroll.
- `features/frame/playerview.cpp` `BeginPlayerFrame` and `BeginViewpoint`: `FixedColormap`, `ComputeFovRatio`,
  `SetViewArea` and `SetupView`.
- `features/hwrender/diligent/dgviews.cpp` `WriteSceneConstants` and `dg2d.cpp` `Draw2D`: the same shade for the
  backend's world and weapon, none in a camera texture as GL's `RenderTextureView` draws it.
- `features/frame/levelrenderer.cpp` `GetMaxViewPitch`: `ComputeMaxViewPitch`.
- `r_utility.cpp` `R_SetupFrameFromRecord` and `R_InterpolateView`: the view angles' base and their offset, and
  `viewroll`, which `SetupView` adds to the quake's roll; a `+CAMFOLLOWSPLAYER` camera's view from `ComputeCamFollow`
  and `MainViewKept` (uzdoom@a1a916a823), and a camera's height of half its own when its class sets none, as UZDoom's.
- `features/frame/playerview.cpp` `BeginRecordViewpoint`: `KeepMainView`, the main view a following camera takes the
  next frame.
- `features/frame/levelrenderer.cpp` `RenderBackendCamera`: a camera texture drawn from the view set up for it, not
  from its actor's own place.
- `features/frame/backendrenderer.cpp` `Init` and `features/frame/framedriver.cpp`: `InstallSpriteView`.
- `features/visibility/viswalk.cpp`: installs a portal view's `SpriteViewProvider` for its walk.
- `features/hwrender/diligent/dgscene.cpp` and `features/sprites/pspritebuild.cpp`: `ViewCameraFromEngine`.
- `features/frame/playerview.cpp`: `CameraChanged`.
- `features/hwrender/backendvideo.cpp`: `ForgetCamera` on a new frame
  buffer and a game restart.
- `features/sprites/spritebuild.cpp`, `pspritebuild.cpp` and `features/levelmesh/walldecals.cpp`:
  `SpritesTakeDynamicLight`.

It also reads `glset.pixelstretch` (`features/rendersettings`), `in_area`, and the `ADynamicLight` class.
