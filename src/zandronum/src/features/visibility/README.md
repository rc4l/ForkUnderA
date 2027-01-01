# features/visibility

The visible set: GL's BSP walk and angle clipper (from `gl_bsp.cpp`, `gl_clipper.cpp`), marking
every subsector, sidedef and sector a view reaches. The backend's player pass then draws
only what the player's walk reached, as GL draws only what its walk reached: a wall the clipper
rejects is not painted over the sky. (The sprite sweep keeps every actor in the frustum, since
the one sprite set also serves mirrors and the skybox, which see past the player's walk.)
Walks also mark lines `ML_MAPPED` for the automap, as GL's walks do.

Each frame the player's walk also makes:

- the sky surfaces: the walls `GLWall::SkyNormal`, `SkyTop`, `SkyBottom` and `DoHorizon` raise to a
  sky from every linedef the walk reaches, the untextured one-sided walls the sky shows through, and
  the skybox they name;
- the stacked views: each stacked plane's walls (`RENDERWALL_SECTORSTACK`), the subsectors that open
  into it (GL's flats pass), then a walk from the eye moved by the portal's
  displacement over the map sections those subsectors cover, its clipper seeded from the walls as seen
  from the player (`GLPortal::ClearClipper`), closed whole until a covered subsector opens it when the moved eye
  lands outside what the view covers (`ClipRanges::Block`), giving the view's walk bits, sky surfaces and sprites;
- the skybox walks: from each skybox viewpoint the player's, the stacked views' and the mirrors' sky
  walls name, turned as GL turns it, into the skybox walk slot, giving that skybox's sprites once a frame
  (`zx::levelmesh::SkyboxCapture`), which only its picture draws, then once a frame the stacked views standing in it,
  as all its walks for the player's picture together saw them (`WalkSkyboxStacks`);
- the line mirrors: each `Line_Mirror` wall reached, its sheen's light (the light band `SplitWall`
  gives its first piece), and a walk from the reflected eye that leaves out what lies behind the
  mirror, giving the reflection's sprites and the reflective planes it reached (`AddViewReflector`); then each mirror that reflection shows, from its own reflected
  eye, to `r_mirror_recursions` as GL's portals recurse, every reflection its own view
  (`zx::levelmesh::MirrorWalk`, named by its mirrors from the player outward) with its own sprites;
- the line portals: the same from the eye moved through each window (`WalkLinePortal`), to `r_portal_recursions`
  (`features/portals`);
- the particles in each subsector reached, handed to `features/sprites` as GL's walk hands them over;
- the sidedefs carrying decals each view saw (the player's, a stacked view's, a mirror's), handed over
  from inside that view so `features/levelmesh` glues their decals into its pass;
- the sky's fog: `GLSkyPortal::DrawContents` lays the fade of the sky it draws over the dome, and the
  sky portal GL makes first is drawn last, so the fade is that of the first sky wall the player's walk
  meets (`features/hwrender/computation/skyfog_compute`; scenario `skyfog`);
- what every walk reached, as lists (`SectorsWalkedThisFrame`, `SidesWalkedThisFrame`): a sector or
  side that moved, relit or scrolled is re-baked once a walk reaches it rather than every frame it
  changes (scenario `movedbehind`).

- `computation/clipranges_compute`: the clipper as a value (`ClipRanges`), the pseudo-angle and the
  precise angle, the frustum and portal seeds, and the BSP box test.
- `computation/closedline_compute`: `gl_CheckClip`, whether a two-sided line shuts the view.
- `computation/coverage_compute`: `SetCoverage`, the BSP nodes over a stacked view's covered subsectors.
- `computation/mirrorview_compute`: a mirror's reflected eye, and `SplitWall`'s first piece for its sheen.
- `features/surfaces/computation/skywall_compute`: the sky walls' heights.
- `viswalk.cpp`: the walks.

`fua_particles` counts the particles handed over.

`fua_vis_walk` (on) runs the walks. The actors a stacked view's, mirror's or skybox's walk reaches go to `features/sprites`, models included.

`fua_vis_report` times the player's walks and counts what they reach, since a frame capped by vsync
hides the walk from frame-time A/Bs. On Sunder MAP10 at the start a walk reaches 7,411 subsectors and
22,621 segs, 10,198 of them visible, in about 1.3 ms (2.5 ms when the capped frame lets the CPU clock
down). Sky walls are raised only from a sky or stacked plane, the back sector's heights are read once a
seg, and a seg facing away never loads its sidedef; the rest is cache misses on the level's own structs.
A flat plane's height (`ComputeFlatPlaneHeight`) and a mirror sheen band's light (`ComputeSheenBandLight`)
are tested rules.

## The sliced walk

Every view's walk runs on `features/jobs`' pool in one slice a lane (`fua_vis_slices`, -1), a view other than the
player's only once its last walk tried 1,500 segs (`ComputeSliceCount`, `fua_vis_viewslices`): each slice's
clipper is GL's seeded with the frustum and blocked outside its own share of the view for good (`ClipRanges::KeepOut`,
since a covered subsector opens a stacked view's clipper again), so the union of what the slices see is what one walk
sees (`computation/walkslices_compute`, tested against one walk on random walls). Each subsector is numbered by its place in the front-to-back order from the eye (`ComputeLeafCounts`),
and a slice marks what it reaches in shared stamp arrays, listing what it stamped first. What only
walk order decides is applied afterwards on the main thread, rank by rank: the order sectors were first reached
in, the particles, each line's first seen seg's sky and stacked walls (worked out on the lanes as events and
only appended here), and the flats pass that feeds the stacked views. The edges move walk to walk so the slices
carry about equal work (`ComputeBalancedSlices`, `fua_vis_balance`).

A rank is stamped when a slice finds a sky or stacked wall candidate in it, so the replay skips the ranks
with none without asking every slice: on Sunder MAP10 the walk went from 0.42 to 0.39 ms.

The first line from the open into a height transfer in force switches the view area (`gl_CheckViewArea`), which
changes the fake flats behind it. Slices take last walk's switch line as a guess, and clip again from what they
saw until the guess holds, at most three times (`fua_vis_report` counts these).

A node's box keeps whole units, so a vertex between them can lie just outside it (WDIEX02 has one half a unit
past). One walk enters such a box through any gap in it and then sees the seg that sticks out; a slice whose
share holds only the part that sticks out would pass the box over. So the walk tests boxes of its own, made at
load from every vertex under each node and rounded outward (`ComputeWalkBoxes`), and its nodes and seg ends are
packed tables beside them (`WalkNode`, `WalkSeg`): on Ar Luminae's busiest place the player's walk went from 2.7 ms to 1.0 ms.

On Sunder MAP10 at the start the walk went from about 1.15 ms to 0.42 ms, and the frame from 1.58 to 0.81 ms.
It matched one walk across the saved spots and turning on the spot, stacked views, mirrors and height transfers
included, and GL's walk on all of them.

## In-engine hooks

- `features/frame/standaloneframe.cpp` `StandaloneScene`: `PO_LinkToSubsectors`, `WalkView` (publishing to
  the player's walk slot) and `WalkPortalViews`, with `WalkHooks` for the
  particles, actors and decals they reach and `walked`, called when the player's walk is done and before its
  decals are handed; for a camera texture's view, `WalkCameraView`, its sky surfaces, particles and decals
  over its own map section, as GL's walk of `RenderViewpoint` captures them. A mirror's walk fills the
  mirrors' sky list (`kSkyCaptureMirror`), which every mirror pass paints other skies from. A skybox's fills
  `kSkyCaptureSkybox`; each view then hides what stands behind the walls it added itself (`NameViewSky`).
- `features/frame/levelrenderer.cpp` `FLevelRenderer::CleanLevelData`: `ForgetWalk`.
- `skyfog.cpp` `SetSkyFog`: the sky's fog the walk finds, which the backend's sky pass (`GetSkyFog`) lays over
  its dome.
- `features/levelmesh/wallcache.cpp` `InvalidateMovedSectors`: with the walks' lists, only what they reached, a camera
  texture's walk included, whose reach joins the lists (`camerareach`); a level-wide scan there cost ZDCMP2 30 ms a frame.
- `features/levelmesh/flatmesh.cpp`: `BeginSlotVisibility`/`NoteSlotMarked`, the walk slots;
  `BeginViewSky`/`AddViewSkyQuad`/`AddViewSkyHole`, a view's sky surfaces; `BeginPortalViews`,
  `AddStackWall`, `AddWalkedMirror` and `AddMirrorSheen`, the portal views; `fua_particles`.
- `features/hwrender/diligent/dgviews.cpp`: `WriteSceneConstants`, the player's pass takes the main walk
  slot; the mirror pass, a mirror the walks saw (`PortalViewsDerived`) rather than any on screen.

GL state it still reads, until the renderer interface supplies the view (P5): `gl_FakeFlat`,
`gl_CheckViewArea` and `in_area`,
`currentmapsection`, `FPortal` and `gl_BuildPortalCoverage`, and `gl_ClampLight`.
