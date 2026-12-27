# features/horizon

`Line_Horizon` (special 9) for the Diligent/Vulkan backend.

GL never draws a horizon line as a wall. `GLWall::Process` hands it to `DoHorizon` and returns: above
eye level the line shows the sky (or the sector's ceiling carried out to infinity), below eye level
the sector's floor carried out to infinity, and nothing behind the line is ever visible. The
map-derived bake did not know the special existed. On wdiex02 it built 102 horizon lines as ordinary
one-sided walls, so a dark `SRISE_BK` slab stood across the skyline, and the strip under the skyline
showed the clear colour where GL runs the water out to the horizon.

## How it works

Each side of a horizon line becomes a **window**: a quad that writes depth like a wall, so nothing
the map-derived mesh holds beyond the line can show through. It is painted two ways:

- **The plane halves** are drawn by `DrawHorizonPlanes` (`hwrender/diligent/dghorizon.cpp`). Each
  fragment casts a ray from the pass's eye through the window and lights the point where it meets
  the floor or ceiling plane. The light is the world's own shading (`dglight_glsl.h`), and the UVs
  are the flat's own mapping (`ComputePlaneUVAffine`). Past GL's ±32768 square the ray stops at the
  square's edge, as `GLHorizonPortal` does.
- **The sky half** is fed into the existing sky-surface pass, so it samples the same sky image as
  every other sky surface.

Each pass culls on the CPU from its own eye: windows facing away, halves the eye leaves empty, and
quads off screen. Shared helpers carry the parts other code needed too: `ComputeBeyondSkyPortalReach`
(`hwrender/computation/skyportal_compute`), `ComputeUnpackRGB` (`levelmesh/computation/packedcolor_compute`),
`ComputeFanTriangleVertex` via `MakeWallQuad`, and `hwrender::ComputeBatchRuns` for one draw per material.

Windows are rebuilt from the map every frame (a level has a handful), so light changes, animated or
scrolling flats and moving floors need no invalidation.

## EE plane and horizon portals

A plane with an Eternity plane or horizon portal (`features/portals`) is drawn the way UZDoom's
`HWEEHorizonPortal` draws it: the origin sector's sky when it has one, then its ceiling and floor carried out to
the horizon. A horizon portal's planes stand where the origin's do. A plane portal's stand that far above and
below the eye (`ComputeHorizonPlaneZ`), so they never come nearer as the player climbs. They are lit by the
origin sector alone, without its 3D floors' light lists.

The windows are the walls the walk raises where such a plane goes out, as it raises sky walls. The walk hands
each to `AddPortalWall`. That puts a sky half into the view's sky quads and keeps the wall in the view's sky list
(`levelmesh::AddViewSkyHorizon`). `PortalWindows` builds each list's walls into windows when a pass draws, its
origins' planes built once a call. A window's halves are cut to its own sloped ends (`ComputeHorizonHalfEnds`)
and split at the eye, so a ray above it meets the ceiling plane and one below it the floor plane.

## Files

| file | role |
|---|---|
| `computation/horizon_compute.{h,cpp,_test.cpp}` | Which lines are horizons, the window's span, the eye's split, the slice each half paints, the plane's light inputs, the ray/plane hit the shader mirrors, the eye from a view-projection, and the quad clip test. |
| `horizon.{h,cpp}` | Engine glue: finds the horizon sidedefs per level and builds this frame's windows with `CaptureShading`; an EE portal wall's sky half and the windows of a sky list's EE portal walls. |
| `../hwrender/diligent/dghorizon.cpp` | The plane pass: per-pass culling, the ray-casting shader and the draw. |

## In-engine hooks

- `features/frame/standaloneframe.cpp`: `UpdateHorizons()` once per frame.
- `features/visibility/viswalk.cpp`: `OwnsSky`, so a horizon line's
  sky is left to this feature rather than added to a view's sky list. `ApplySkyEvent`: `AddPortalWall`
  for each wall onto an EE plane or horizon portal.
- `features/levelmesh/flatmesh.cpp`: each sky list keeps its EE portal walls (`AddViewSkyHorizon`, `SkyHorizonWalls`).
- `features/levelmesh/wallcache.cpp`: `BakeSegFromMap` builds no parts on a horizon line.
- `features/surfaces/surfacebuild.cpp`: `BuildDerivedWallSpan` declines a horizon line.
- `features/hwrender/diligent/dgscene.cpp`: `DrawWorld` calls `DrawHorizonPlanes` with the pass's sky list;
  `DrawSkySurfaces` appends `HorizonSkyVertices`; `SkyPortalReach` exposes the portal pass's reach.

## Known gaps

- A sky FLOOR on a horizon line is not drawn. The sky-surface pass cuts every sky fragment at the
  horizon, the same as every other sky floor.
- On a map whose sky is a texture (the dome), the sky half shows the dome behind it but does not
  occlude what lies beyond the line. That is the dome path's general limit, not this feature's.
- An EE portal whose origin has a sky floor shows its lower half as any sky floor shows, cut at the horizon.
- A horizon portal's plane on the far side of the eye (a ceiling below it) is drawn out at the square's edge, where
  UZDoom's plane would be seen from its other side.

## Regression test

`tools/fuactl/scenarios/horizon.mjs` builds a two-map template wad (`tools/fuactl/src/udmf.mjs`) and
compares GL against Vulkan at fixed vantages through `src/template.mjs` -- see the `template-maps` skill. MAP01 is a plain sky; MAP02 has a skybox and a tall
room behind the horizon line. The old build crashes on MAP01 and fails MAP02's horizon boxes
(24 and 17); this build passes every box at about 2.

`tools/fuactl/scenarios/eeplanes.mjs` puts an EE plane portal (MAP01) and a horizon portal with a sky origin
ceiling (MAP02) on a yard's floor and ceiling and copies each to its north wall, judged against UZDoom.
