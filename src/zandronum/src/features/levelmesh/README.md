# features/levelmesh

A persistent, indexed world mesh that is **patched where the sim changed it** instead of rebuilt from
scratch every frame. The full design, phasing and rationale live in `docs/levelmesh-PLAN.md`; this
README covers what is actually in the tree and which engine hooks it touches.

## Why

Measured on Sunder MAP10 (640x400, spawn): the frame is 5.83 ms p50, of which **0.28 ms is
sim and 5.74 ms is render — but only 1.74 ms of that is GPU.** The remaining ~4 ms is CPU, spent
building **8251 `GLWall` objects per frame** for a scene totalling 16,888 vertices. The engine is
CPU-bound in the renderer by roughly 2.3x while the GPU idles.

## Status: P0 — measurement only

**Nothing renders from this.** P0 exists to answer one question with data rather than arithmetic:
if every sidedef gets a fixed vertex range, what does a real map cost?

| file | role |
|---|---|
| `computation/surfacebudget_compute.{h,cpp,_test.cpp}` | Pure worst-case vertex budgeting. Per piece, per side, per level, plus buffer sizing. 19 tests. |
| `computation/lightband_compute.{h,cpp,_test.cpp}` | **P2a**: which 3D-floor light band a fragment falls in, so banding can move from geometry into the shader. Planes packed like the existing glow planes. 14 tests. |
| `levelmesh.{h,cpp}` | Engine glue: walks `sides[]`/`subsectors[]` collecting the static budget inputs, and the `fua_levelmesh_stats` console command that reports them. |

### Measured budgets (Sunder, 2026-08-15)

| map | sides | wall verts | wall MB | + flats | mean/side | worst |
|---|---|---|---|---|---|---|
| MAP10 | 26,691 | 1,168,072 | 22.28 | 24.37 MB | 43.8 | 144 |
| MAP14 | 96,826 | 3,658,070 | 69.77 | 78.64 MB | 37.8 | 126 |
| MAP20 | 114,407 | 4,535,032 | 86.50 | 96.35 MB | 39.6 | 306 |

Fixed ranges are affordable: `FFlatVertexBuffer` already allocates 40 MB of per-frame scratch, so
MAP10's whole wall mesh costs less than a buffer the engine has today. The two-tier fixed/pooled
fallback is dropped.

### Using it

Load a map and run `fua_levelmesh_stats`. It prints side/sector/subsector counts, worst-case wall
vertices and their buffer size, the flat vertices `FFlatVertexBuffer` already reserves for
comparison, and the mean/worst per side — the tail is what decides fixed ranges versus pooling.

`NoteSlotMarked` sets a walk slot's bits from a walk's list of what it reached, and keeps the ids for the slot's
next start; `CapturePolyColor` is `gl_SetColor`'s colour for a polygon.

`LightListBottom` (`levelmesh.h`) is a 3D floor light list entry's lower edge at a point, for the sprites,
the weapon and the screen tint alike.

## The frame's pieces

The level is baked from the map (`wallcache.cpp`, `flatmesh.cpp`), whole at load and again where a walk
reaches something that moved, relit or scrolled.

The bake may fill the arena (`staticmesh.cpp`) up to 50 million vertices, 1 GB. Once it is done
(`MeshLevelBaked`) the arena may only grow by as much again, or to 2 million, so a leak is still stopped
(`computation/meshceiling_compute`). An arena that is full says so once on the console and keeps rewriting what it
holds. It ended at 2 million for every level, which left out ceilings and walls of Ar Luminae's 3.5 million
(scenario `bigmesh`).

A wall or flat whose light is its own sector's is lit from the GPU's sector light table rather than its
baked shading. The bake names where it believes the light comes from (`WallLightGuess`: the front sector and
sidedef when no height transfer, 3D floor band or fullbright texture lights it; a flat's own plane in
`BakeSectorPlane`) and `CaptureLevelShadingFrom` keeps the guess only when `ComputeSectorLitInput` gives back
exactly the light and colormap it was shaded with, so a wrong guess shades as baked. A flicker then changes
one table entry, and the surface's record, re-baked identical, is not sent again. A change of light settings
(`r_lightmode`, `r_fogmode` and the rest, `ComputeSameLevelShading`) bakes the level again and bumps
`LevelShadeGeneration`, which a flat's stamp carries, so what stays baked follows too. Scenarios `lighttable`
(GL against Vulkan in rooms each lit a changing way, under four settings) and `lighttablesends`.

A moved floor or wall keeps its baked vertices and is lifted by the level's vertex shader from the lift table
(`LevelLifts`, `computation/lift_compute`): each entry is the span the piece was baked over, its span now and how
its texture's v follows, named by the record's `user.y`. A non-reflective flat lifts by its plane
(`StoreFlat`), sloped or translucent too, while its slope holds (`ComputeFlatLifts`, `ComputeFlatShift`); a
translucent piece sorts and layers where it is drawn (`ComputeLiftedSortSpan`). A wall a moved sector baked lifts while its four plane heights keep their order
(`ComputeWallLiftOrder`), on level planes, with no height transfer, 3D floor, fog boundary, flood, band or
two-sided middle (`SegMayLift`, `LiftSeg`); anything else bakes again. Seam splits between a wall's ends move in
proportion, so a wall that stops is baked once more a quarter second later (`SettleLiftedWalls`). A lift whose
wall's edges stay hidden moves only its texture. A glow or colour gradient is measured from the wall's planes,
so a piece with one waits on them (`ComputeBoundPlanes`).
`fua_mesh_liftflats 0`, `fua_mesh_liftwalls 0` and `fua_mesh_settle 0` give the old costs and the lift itself for
an A/B. Scenarios `manymovers`, `manymovers3d`, `manymoversslopes`, `shaftlifts` and `unseenlifts`. A wall between two moved sectors lifts once a pass
(`ComputeLiftedInPass`).
The walls and flats of the sectors that only moved are lifted together on the job lanes before the pass
(`LiftMovedAhead`): each lane sets entries of its own (`ComputePutLift`) and the main thread lists them after
(`ComputeNoteLifts`), and what cannot lift is baked by the pass as before. `fua_mesh_liftlanes 0` lifts them one by one.

GL's missing-texture fills (`fakeplanes.cpp`) hang on the walls that leave a gap. Those are kept in scan order
(`ComputeNoteFiling`) and only the walls beside a moved sector are read again; while each files what it did
(`ComputeSameFiling`) and the floods come out the same (`ComputeSameFloods`), the fills stand. Scenario `movingfills`.

The dynamic stream is refilled each frame for each view: sprites, models and particles from
`features/sprites`, the floor and ceiling marks `features/decals` makes, projected from the render copy's records
(`projdecals.cpp`, each mark's box worked out again only when its picture, size or place changes), and the decals
glued to walls (`walldecals.cpp`). Those are built for the sidedefs each view's walk saw, on each plain wall piece
GL would draw them on, a light band at a time: `computation/walldecal_compute` is `GLWall::DrawDecal`'s
height, quad and clipping, and `DerivedPartBands` the bake's own band split and light. A stacked view's or
mirror's pieces are kept for that view's pass (`StackCaptureSlot`, `MirrorCaptureView`). Its pieces only grow,
assigned over last frame's, and a run of pieces can be reserved at its end (`DynReserve`,
`computation/dynquads_compute`) and written in place from the job pool (`DynPlace`) in the order appending
them would have given. A model's surfaces resolved elsewhere (`computation/modelsurface_compute`) are handed over
by `EmitModelSurface`, or placed by their caller with `ModelSurfacePiece` and counted by `ModelPlaced`. One the
backend draws from resident geometry (`GpuModelWanted`, `computation/modelgpu_compute`) carries its span instead
of corners (`MeshPiece::gpuGeometry`) and none of the stream's vertices (`EmitGpuModelSurface`, `DynAppendGpuModel`,
`DynPlaceGpuModel`); its vertices are six words, the last the packed normal the vertex shader blends and turns with
the pose (`ComputeModelCornerNormal`). Decals on a 3D
floor's face, on a mirror's sheen and on a mid texture GL draws through a sky (`GLWF_SKYHACK`) are not built
yet. Scenario `walldecal`.

The stream holds as many vertices a frame as the device's storage buffers bind (`SetDynVertexCeiling`, from
`maxStorageBufferRange` through `ComputeDynVertexCeiling` in `features/hwrender/computation/dynlayout_compute`,
30.2 M on a 4 GB range), where a fixed 300k dropped every model over 100k triangles that GL drew; what passes it
is counted in `levelmesh/dyn_dropped`, and `dumprenderer` prints it as `dyn_vertex_ceiling`. Scenario `modelhighpoly`.

## In-engine hooks

- `features/hwrender/diligent/dgframe.cpp` `AutoSetupForLevel`: `Enable`, so the mesh is kept from the
  backend's first level on. Nothing turns it off, since the `gl_wallmesh` setting it replaced dropped every
  floor when typed off and on; `fua_mesh_rebuild` bakes it again (scenario `meshfloors`).
- `features/frame/levelrenderer.cpp` `FLevelRenderer::PreprocessLevel` and `CleanLevelData`: `AllocForLevel`,
  `MeshInitForLevel`, `FreeLevel` and `MeshFreeLevel`, the mesh and bake state for each level.
- `features/levelprep/levelprep.cpp` `PrepareLevel` and `features/frame/levelrenderer.cpp` `EndSerialize`:
  `SizeStackViews`, as many stacked views as the level's portals and mirrors can show at once. The walk slots follow it (the player's walk
  0, the skybox walk 1, the views from 2; `ComputeWalkSlots`), and so do the sky lists and the backend's pool of
  stacked-view targets, all made at level start so no view waits on a slot or a target mid-game.
- `pointlight.h`/`.cpp`: the dynamic light on a point or an actor as GL's `gl_SetDynSpriteLight` sums it
  (`PointLight`, `ActorLight`, `PointDynamicLight`), from the render copy's lights, for sprites, particles, the
  weapon and decals; and a model lit per pixel (`ModelPixelLight`), as `spritebuild.cpp` and `pspritebuild.cpp` mark one.
- `computation/modellight_compute`: per-pixel model lights as UZDoom's `PutSprite` and `hw_GetDynModelLight` choose
  them (`ComputeModelPerPixelLight`; `fua_mesh_modellights 0` gives every model its actor's single CPU light again):
  a model up to 16 wide takes its subsector's lights through that light link (`ComputeModelLightLink`), a wider one a
  list of the lights linked in the subsectors its circle walks whose sphere touches it (`ComputeWideModelLights`,
  `ComputeWalkCircle`, `ComputeBBoxCircle`, made once a tic by the backend), and each light by `ShouldLightActor`
  (`ComputeModelTakesLight`), attenuated by the angle it arrives at. UZDoom gathers by section, ours by subsector, so a
  light linked only to a part of the model's section its circle misses is left out here. Only a surface drawn from resident geometry has normals, so a CPU-path surface keeps the CPU
  light (`ComputeActorLightWords`). Scenario `modellights`, against UZDoom (`--uzdoom`).
- `features/rendersettings/rendersettings.cpp` `RenderShadingEnv`: the light settings (light mode, ambient, fog
  rules, fixed colormap, skybox) for `ComputeShading`, the light model `ShadePiece` lights every piece with;
  `captureshading.cpp` turns a colormap into its input, and `CaptureLevelShading` bakes a level surface
  without the fixed colormap, which the backend's shader applies.
- `r_defs.h` `sector_t`: the plane texture placement setters (`SetXOffset`, `AddXOffset`, the Y pair, scales,
  angle, `SetBase`) bump `fua_placement`, so `InvalidateMovedSectors` re-bakes a scrolled floor's flats.
- `r_defs.h` `side_t::SetLight`: bumps the side's `fua_dirty`, so a wall `Transfer_WallLight` re-lights when its
  source sector's light changes re-bakes.
- `p_sectors.cpp` `sector_t::SetColor` and `SetFade`: bump `fua_dirty`, so a sector recoloured after the bake,
  and every sector it is a 3D floor in, re-bakes with its new colormap.
- `textures/textures.h` `FTextureManager::GetAnimations`: the ANIMDEFS list, read-only, so the backend gives every
  frame of an animated texture a material slot and remaps baked pieces to the frame showing.
- `features/frame/standaloneframe.cpp` `StandaloneScene`: `DynClear`, `ClearSprites`, `UpdateProjectedDecals`,
  `InvalidateMovedSectors` with what the walks reached, and `BuildWallDecals` as the walks' decal hook.
- `hwrender/diligent/dgskyportal.cpp` and `dgskylooks.cpp`: the sky list of the view being drawn.
- `hwrender/diligent/dgviewtargets.cpp`: `RenderStackPortals`/`DrawStackSurfaces` render each stacked view and
  paint its planes from it.

The rest of this section predates the bake: **P0 had none.** P0 is a console command and a pure computation unit; it reads existing map structures
and writes nothing. The dirty-tracking hooks the later phases need are enumerated in
`docs/levelmesh-PLAN.md` under "Invalidation taxonomy" and are not wired up.

## Things that will bite

- **A moved sector is re-baked only when its look differs from the look it was baked with** (`InvalidateSector`,
  `g_lastLook` in `wallcache.cpp`). That baseline is taken by `BakeLevelFromMap` from the render copy it bakes from,
  and dropped by `AllocForLevel`. Kept across a load of the same map it read a sector moved before as unchanged, so
  a reconnecting or late-joining client, and a single player whose restarted map moved a sector out of view, drew the
  map's start while collision used the moved plane. Any change to the bake, the invalidation or the sector fill runs
  scenarios `netonetime` (a one-time switch and lines, a reconnect, a late joiner, coop and survival, judged by
  state and by pictures) and `singlereload` (a save loaded over a restart, and a restart moved out of view); both
  fail on a build that keeps the last load's looks.
- **`side_t::numsegs` and `vertex_t::numsectors` come from `zx::levelprep::PrepareLevel`** (`PrepareSegs` and
  `InitVertexData` in `features/levelprep/levelprep.cpp`). A dedicated server skips that, so both read zero and
  the budget understates. `CollectSideBudgets` detects this and `fua_levelmesh_stats` says so rather
  than printing a confident wrong number.
- **The budget assumes the equal-height dedupe in `gl_RecalcVertexHeights` is dropped** (plan P2b).
  With the dedupe in place the per-edge vertex count varies as sectors move, which is exactly what a
  fixed range forbids.
- **`side_t::V1()`/`V2()` are `inline` inside `po_man.cpp`** and cannot be reused. `SideVertices` in
  `levelmesh.cpp` re-derives the same thing, mirroring `GetSideVertices` in `features/levelprep/levelprep.cpp`.
