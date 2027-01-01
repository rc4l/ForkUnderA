# features/stackportals

The stacked sectors' portals: a floor or ceiling that shows another sector through it, displaced by the
anchor pair's offset (`FPortal`, `portals`), found once a level (`gl_InitPortals`), and the subsectors each
portal's view covers (`gl_BuildPortalCoverage`). Moved unchanged from GL's `gl/data/gl_portaldata.cpp`; the
backend's walks of the stacked views read it. The stacks come from `features/portals`' sector portal table (thing pairs and
Sector_SetPortal anchors), each portal's offset its displacement.

## In-engine hooks

- `features/levelprep/levelprep.cpp` `PrepareLevel` and `features/frame/levelrenderer.cpp` `EndSerialize`:
  `gl_InitPortals` at level setup and on a loaded game, then `StackPortalsInUse` (the portals some sector looks
  through, since `gl_InitPortals` also makes ones none takes) into `zx::levelmesh::SizeStackViews`, which
  gives each a view on every nesting level and in the mirrors (`ComputeStackViewCapacity`).
- `features/visibility/viswalk.cpp`, `features/levelmesh/flatmesh.cpp`: the
  portals and their coverage.
