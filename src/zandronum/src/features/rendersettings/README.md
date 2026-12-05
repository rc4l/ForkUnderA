# features/rendersettings

The level's render settings that GL and the backend both read. They were GL's globals, so every backend
module that lit a surface or walked a view included GL's headers to reach them. They live here now, and
GL's headers include this module.

- `colormap.h`: `FColormap`, a surface's light and fade colour as the renderer lights it, the special
  colormap numbers, and `gl_fixedcolormap`, the colormap a powerup or a script fixes the view in.
- `rendersettings.h`: `glset` (MAPINFO's light mode, coloured sprite lighting, bright fog, pixel stretch),
  the fog densities, the outside fog's colour, black fog's distance table and the sky's fog strength
  (`gl_SetFogParams`), the view area (`area_t`, `in_area`) and map sections (`currentmapsection`), the
  frame clock and count (`gl_frameMS`, `gl_frameCount`), the weapon flash's extra light (`getExtraLight`, `r_weaponlight`), and the
  light helpers `gl_ClampLight`, `gl_isBlack` and `gl_isWhite`.
- `RenderShadingEnv(inSkybox)`: what the light model (`levelmesh/computation/shading_compute`) reads besides
  the surface, with the server's forced video defaults applied as GL applies them. GL's `gl_ShadingEnv` is
  this with GL's skybox flag; the backend asks it directly.
- The settings' cvars: `r_light_ambient`, `r_distfog` (which rebuilds the distance table), `r_fogmode` and
  `r_weaponlight`.
- `mapoptions.cpp`: MAPINFO's `gl_renderer` options (fog densities, light mode, bright fog, coloured sprite
  lighting, texture fill, sky rotation, pixel ratio), read into `glset` at level start (`InitGLRMapinfoData`,
  from `levelprep`) and again on `gl_resetmap`, with `r_notexturefill` and `r_nocoloredspritelighting`.
  `computation/mapoptions_compute` decides between the map's choice and the player's setting, and what the
  `SetGlobalFogParameter` special sets.

The names are GL's, kept from the code they moved out of.

## In-engine hooks

- `features/frame/levelrenderer.cpp` `SetFogParams` calls `gl_SetFogParams`.
- `CMakeLists.txt`: `mapoptions.cpp` registers its MAPINFO options with `DEFINE_MAP_OPTION`, whose table lives in
  a linker section, so it is listed in `add_executable` before `zzautozend.cpp`.
