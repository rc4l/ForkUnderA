# features/models

Models as game data, which both renderers read and each draws its own way. This was all in `gl/models/`,
so the backend's model path read GL's vertex buffer class to find a model's vertices.

- `modelgeometry.h`: `FModelVertex`, and `FModelGeometry`, a model's every keyframe of vertices back to back
  and, for an indexed format, the indices its surfaces are drawn by. It lives on the CPU. A vertex keeps its normal
  packed 10:10:10 as UZDoom's `SetNormal` packs it (`computation/modelnormal_compute`, `ComputePackNormal`; 0 for
  none, a voxel's), which per-pixel model lights read (features/levelmesh `modellight_compute`).
- `models.h`, `md2model.cpp`, `md3model.cpp`, `voxelmodel.cpp`: the MD2/DMD, MD3 and voxel formats, moved
  from `gl/models/`. Each loads its file, fills its geometry once (`BuildGeometry`), and says which surfaces
  a pair of frames draws (`FrameSurfaces`), whether its frames blend (`Interpolates`, not a voxel's) and
  whether its skin is sampled unfiltered (`NoFilter`, a voxel's palette). None of it calls GL.
- `modeldef.cpp`: MODELDEF and the voxels VOXELDEF names (`gl_InitModels`), the sprite frame to model lookup
  (`gl_FindModelFrame`, `gl_IsHUDModelForPlayerAvailable`), the skins (`LoadSkin`), every model loaded
  (`ModelCount`, `ModelAt`), and the cvars both renderers read (`r_use_models`,
  `r_interpolate_model_frames`). The names are GL's, kept so GL's callers read them unchanged. Its flags are
  Zandronum's, plus UZDoom's `DONTCULLBACKFACES` and `FORCECULLBACKFACES` (`MDL_DONTCULLBACKFACES` 1024 and
  `MDL_FORCECULLBACKFACES` 2048, renumbered past ours), which both renderers' culling reads through `ActorModelCull`,
  and `NOPERPIXELLIGHTING` (`MDL_NOPERPIXELLIGHTING` 8192), which keeps a model on its actor's single CPU light.
- Plain MD2 normals (`tab_anorms.h`) are put on their positions' axes (`ComputeMd2Normal`), so MD2 lights as MD3
  does; UZDoom copies them raw, swapping y and z against the positions. This is the one deliberate divergence.
- `computation/modelskin_compute`: the skin a surface draws with, MODELDEF's `Skin`, then `SurfaceSkin`, then the
  file's own; a MODELDEF voxel with no `Skin` takes its palette, as a VOXELDEF one does, where GL crashed on it.
- `objmodel.cpp`, `computation/objmodel_compute`: Wavefront OBJ, ported from UZDoom's `FOBJModel` (MODELDEF names a
  `.obj`, known by its extension). One frame, a surface per `usemtl`, each the texture or graphic its material names
  (`LoadSkin` now looks a name up as a texture when no graphic file has it, as UZDoom's does). Laid out as UZDoom does
  (z negated, v flipped, each triangle wound back to front, a quad split 0-1-3 and 1-2-3); where UZDoom read a bad
  corner past its arrays, took only four corners of a larger face and counted faces before the first `usemtl` into the
  first named surface (each later face then draws with the material before its own, and the last ones not at all), the
  parse drops the bad face, fans the larger one and gives the early faces a surface of their own, and the load names
  what it left out. `uzdoom/objparity.mjs` judges a prism without those two (`prismObj`'s `uzdoomSafe`). Normals are
  UZDoom's: a corner's `vn` (z negated), else its triangle's unnormalized cross product, or in a smoothing group (`s`)
  the plain average of those of every triangle sharing its position there. At most `MD3_MAX_SURFACES` (32) surfaces are drawn,
  as UZDoom allows `SurfaceSkin` for; past that the load says so. Scenario `objmodel`.
- `SpriteModelReach`: how far each sprite's models reach, built at the end of `gl_InitModels` for features/modelreach.
- `computation/fuamodel_compute`: FUAMODEL, our own lump read after every MODELDEF, which other engines never open, so
  a mod marks its models without breaking elsewhere (an unknown MODELDEF keyword is fatal there). `FlatSurface Class
  [Class ...]` sets `MDL_FUA_FLATSURFACE` (4096) on each class's model frames, which `spritebuild.cpp` carries to the
  piece as `flatSurface`; the backend then orders that model as a floor or ceiling (features/hwrender). `//` comments;
  an unknown keyword, an unknown class or a class with no model is warned about, never fatal.

GL's `gl/models/gl_models.cpp` keeps a vertex buffer per model, made from its geometry on first draw, and
draws a frame's surfaces in one function for all three formats. The backend keeps the same geometry resident
and blends it in its vertex shader (`features/hwrender`'s GPU model surfaces); `FModelGeometry::gpuState` says
whether it holds a model, and `ModelsGeneration` when every model was deleted. It still lerps on the CPU
(`features/levelmesh/modelmesh.cpp`, through `features/sprites/modelbuild.cpp`) for what `fua_sprite_check`
compares, every vertex of every surface the two make: 2,136 surfaces on scenario `modelstandalone`, 0 differed.

## In-engine hooks

- `r_data/sprites.cpp`: `gl_InitModels` at sprite init, now from here in every build (`posix/sdl/glstubs.cpp`
  no longer stubs it).
- `gl/models/gl_models.h`: includes `models.h`; `gl_RenderModel` and `gl_RenderHUDModel` stay GL's.
- `gl/data/gl_vertexbuffer.h` `FModelVertexBuffer`: built from a model's `FModelGeometry`.
- `gl/scene/gl_observer.h` `ModelSurface`: hands the check the model's geometry rather than GL's buffer.
- `gl/scene/gl_sprite.cpp`, `gl/scene/gl_scene.cpp`: `gl_FindModelFrame` and `gl_IsHUDModelForPlayerAvailable`.
