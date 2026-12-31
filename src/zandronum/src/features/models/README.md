# features/models

Models as game data, which the backend draws. This was all in `gl/models/`.

- `modelgeometry.h`: `FModelVertex`, and `FModelGeometry`, a model's every keyframe of vertices back to back
  and, for an indexed format, the indices its surfaces are drawn by. It lives on the CPU. A vertex keeps its normal
  packed 10:10:10 as UZDoom's `SetNormal` packs it (`computation/modelnormal_compute`, `ComputePackNormal`; 0 for
  none, a voxel's), which per-pixel model lights read (features/levelmesh `modellight_compute`).
- `models.h`, `md2model.cpp`, `md3model.cpp`, `voxelmodel.cpp`: the MD2/DMD, MD3 and voxel formats, moved
  from `gl/models/`. Each loads its file, fills its geometry once (`BuildGeometry`), and says which surfaces
  a pair of frames draws (`FrameSurfaces`), whether its frames blend (`Interpolates`, not a voxel's) and
  whether its skin is sampled unfiltered (`NoFilter`, a voxel's palette). None of it calls GL.
- `modeldef.cpp`: MODELDEF and the voxels VOXELDEF names (`gl_InitModels`), the sprite frame to model lookup
  (`gl_FindModelFrame`, a class's frames `gl_ModelFramesOf`), the skins (`LoadSkin`) and models (`FindModel`), every model loaded
  (`ModelCount`, `ModelAt`), and the cvars the renderer reads (`r_use_models`,
  `r_interpolate_model_frames`). The names are GL's, kept from the code they moved out of. Its flags are
  Zandronum's, plus UZDoom's `DONTCULLBACKFACES` and `FORCECULLBACKFACES` (`MDL_DONTCULLBACKFACES` 1024 and
  `MDL_FORCECULLBACKFACES` 2048, renumbered past ours), which the sprites' culling reads through `ActorModelCull`,
  and `NOPERPIXELLIGHTING` (`MDL_NOPERPIXELLIGHTING` 8192), which keeps a model on its actor's single CPU light.
- Plain MD2 normals (`tab_anorms.h`) are put on their positions' axes (`ComputeMd2Normal`), so MD2 lights as MD3
  does; UZDoom copies them raw, swapping y and z against the positions. This is a deliberate divergence.
- `computation/md2glcommands_compute`: the triangles an MD2's or DMD's GL commands draw (`ComputeGlCommandTriangles`),
  strips and fans unrolled as OpenGL winds them. `BuildGeometry` draws from them, as Zandronum did, and from the
  triangle list only when they draw nothing (a file written with an empty list), since a file's texture coordinate table
  can point every corner at one texel where its GL commands are right (CCBM's Sniper Joe crate drew black). UZDoom draws
  the triangle list; this is the other deliberate divergence. Scenario `md2glcommands`.
- `computation/modelskin_compute`: the skin a surface draws with, MODELDEF's `Skin`, then `SurfaceSkin`, then the
  file's own; a MODELDEF voxel with no `Skin` takes its palette, as a VOXELDEF one does, where GL crashed on it.
- `computation/voxelface_compute`'s `ComputeVoxelPaletteColumnMajorIndex`: where a voxel's 16x16 palette skin keeps each
  entry for a translated copy, which reads `GetPixels` by columns (`FTexture::CopyTrueColorTranslated`) where the
  untranslated copy reads rows. Filled in entry order, every translated voxel drew each colour from the entry with its
  two hex digits swapped (MM8BDM's team-coloured concrete blocks: grey 0x58 drew dark green 0x85). Scenario
  `voxeltranslation`.
- `objmodel.cpp`, `computation/objmodel_compute`: Wavefront OBJ, ported from UZDoom's `FOBJModel` (MODELDEF names a
  `.obj`, known by its extension). One frame, a surface per `usemtl`, each the texture or graphic its material names
  (`LoadSkin` now looks a name up as a texture when no graphic file has it, as UZDoom's does). Laid out as UZDoom does
  (z negated, v flipped, each triangle wound back to front, a quad split 0-1-3 and 1-2-3); where UZDoom read a bad
  corner past its arrays, took only four corners of a larger face and counted faces before the first `usemtl` into the
  first named surface (each later face then draws with the material before its own, and the last ones not at all), the
  parse drops the bad face, fans the larger one and gives the early faces a surface of their own, and the load names
  what it left out. `uzdoom/objparity.mjs` judges a prism without those two (`prismObj`'s `uzdoomSafe`). Normals are
  UZDoom's: a corner's `vn` (z negated), else its triangle's unnormalized cross product, or in a smoothing group (`s`)
  the plain average of those of every triangle sharing its position there. Every surface is drawn,
  as in UZDoom; `MD3_MAX_SURFACES` (32) is only how many `SurfaceSkin` can name. Scenarios `objmodel` and `manysurfaces`.
- `SpriteModelReach`: how far each sprite's models reach, built at the end of `gl_InitModels` for features/modelreach.
- `computation/fuamodel_compute`: FUAMODEL, our own lump read after every MODELDEF, which other engines never open, so
  a mod marks its models without breaking elsewhere (an unknown MODELDEF keyword is fatal there). `FlatSurface Class
  [Class ...]` sets `MDL_FUA_FLATSURFACE` (4096) on each class's model frames, which `spritebuild.cpp` carries to the
  piece as `flatSurface`; the backend then orders that model as a floor or ceiling (features/hwrender). `//` comments;
  an unknown keyword, an unknown class or a class with no model is warned about, never fatal.

The backend keeps each model's geometry resident and blends it in its vertex shader (`features/hwrender`'s GPU
model surfaces); `FModelGeometry::gpuState` says whether it holds a model, and `ModelsGeneration` when every
model was deleted. It still lerps on the CPU (`features/levelmesh/modelmesh.cpp`, through
`features/sprites/modelbuild.cpp`) for FUAMODEL's `FlatSurface` models and on a device without GPU model
storage.

## In-engine hooks

- `r_data/sprites.cpp`: `gl_InitModels` at sprite init, in every build.
- `features/sprites/spritebuild.cpp`, `pspritebuild.cpp`, `modelbuild.cpp`: `gl_FindModelFrame`.
