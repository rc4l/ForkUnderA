# ID24 SKYDEFS

ID24's (Legacy of Rust's) `SKYDEFS` lump, after the ID24 specification with Woof!'s `r_skydefs.c` and `r_sky.c` as the reference
implementation. UZDoom has none of it.

- **Reading** (`ComputeSkyDefsRead`): the last `SKYDEFS` lump, JSON of type `skydefs` and version 1. Anything the spec calls an error
  condition (an unknown type, a missing layer number, fire on a sky that is no fire sky, an empty array) refuses the whole lump with
  a red console line.
- **Skies**: a texture's entry applies wherever that texture is a sky: the level's (MAPINFO, UMAPINFO), an MBF transfer line's, or a
  mapped flat's. `mid` raises the layer by its distance from the default 100 texels, `scalex` and `scaley` stretch it (v about the
  dome's horizon, `ComputeSkyHorizonV`), and `scrollx` and `scrolly` scroll it in texels a second by the frame's clock, as MAPINFO's
  sky speeds do (`ComputeSkyLayerDraw`, `ComputeSkyDefLook`). A sky scrolling up or down wraps.
- **Fire skies**: the target texture is replaced by `FFireSkyTexture`, primed with the spec's 64 steps and stepped every `updatetime`
  seconds of the level's clock (`ComputeFireStep`, Woof's PSX spread), so every surface naming the texture burns. The renderer
  writes each changed fire into its texture in place before a frame draws it.
- **Foreground skies**: the foreground texture is drawn over the sky as a double sky's second layer, its colour 0 clear
  (`SetFrontSkyLayer`, as Hexen's MAPINFO double skies).
- **Flat mapping**: as a level loads, on a server and its clients alike, each sector plane showing a mapped flat becomes `F_SKY1`
  and the sector shows the mapping's sky (`kSkyDefFlag` in `sector_t::sky`, its own sky quad key above every line's). A sector has
  one sky, so a floor and ceiling mapped to different skies show the later mapping's.

`fua_skylook [sector]` prints the sky a sector shows, layer by layer, and `fua_skyfires` each fire's steps and pixels; both are
dev-mode tools. The `id24skydefs` scenario judges all of it, ours only.

## In-engine hooks

- `textures/texturemanager.cpp`: `Load` at the end of `FTextureManager::Init`, before the animations.
- `p_setup.cpp`: `ApplyFlatMaps` before `P_SpawnSpecials`.
- `features/hwrender/diligent/dgsky.cpp`: `LookOfSky` applies the texture's entry and a mapped flat's sky; the dome shader takes a
  layer's scales, horizon and wrap; `fua_skylook`.
- `features/hwrender/diligent/dgscene.cpp`: `StepFires` in `PrepareFrame`; `dgtexture.cpp`: `RefreshTexturePixels`.
- `features/hwrender/computation/skylook_compute`: the mapped flat's sky, the layers' fields, `ComputeSkyDefLook`,
  `ComputeSkyHorizonV`.
- `features/viewsetup/viewsetup.h`: the frame's clock in `ViewSetup`.
- `CMakeLists.txt`: `skydefs.cpp` in the engine's list.
