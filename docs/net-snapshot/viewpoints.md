# viewpoints: where an eye sees from

Covers: src/zandronum/src/features/net-snapshot/viewpoints.h, src/zandronum/src/features/net-snapshot/viewpoints.cpp, src/zandronum/src/features/net-snapshot/computation/viewpoints_compute.h, src/zandronum/src/features/net-snapshot/computation/viewpoints_compute.cpp, src/zandronum/src/features/net-snapshot/computation/viewpoints_compute_test.cpp

## Responsibility

An eye sees more than what is near it and before it: a portal, a mirror, a skybox and a sector stack
each show a place that may be thousands of units off, or behind it. This turns an eye into the list
of places it sees from, its view points, so an actor or an event is judged from the one that suits
it best. The server and the client run the same code, each with its own limits.

## The view points

The eye is always the first. The others are:
- **A line portal's far side**: the eye moved as the portal moves it (`ComputePortalEye`), while the
  portal shows (`P_LinePortalShows`) and the eye is in front of its line. The moved eye stands behind
  the far line by as far as it stood before the near one, so it needs no distance added, and it
  counts only for what is in front of the far line.
- **A wall mirror**: the eye reflected in the line, facing the way `ComputeMirrorEye` gives, while the
  eye is in front of it, and only for what is in front of it. The one-sided `Line_Mirror` lines a map
  loads with are taken, as the renderer takes them.
- **A sector stack**: the eye moved by the stack's offset, and on through others on the same plane.
  A portal's or a mirror's view and a skybox's show stacks too, on both planes, those through a line
  only where the stack stands before it.
- **A skybox**: its viewpoint's place, turned by its own angle with the eye, and again with each
  portal's or mirror's view that shows it, as a reflection sees its other side.
- **A camera a texture shows** (`SetCameraToTexture`): its place and facing, for what is in its field
  of view or `SNAP_VIEW_CAMERAMARGIN` (20) degrees past an edge of it. Whether the eye can see a
  screen of it isn't asked, and nothing is followed from it.

Portals and mirrors are followed together, `SNAP_VIEW_DEPTH` (4) deep: one is followed from
another's view point when that is in front of its line and the line is in front of what it looks
through. Neither is followed in a stack, where neither is drawn. In a skybox only mirrors and stacks
are, the skybox counting as one of the four, and such a mirror shows the other skyboxes but not the
one it is in, as the renderer never enters one again from inside.

A wide portal or mirror is often many lines that all move the eye alike, which add one view point.
Whether a wall hides a portal or a mirror isn't asked, so one round a corner counts as seen.

## The cap

A list holds at most `SnapViewLimits::cap`, the eye among them and never past `SNAP_VIEWS_MAX` (32),
nearest first: by how far each view's own eye is from the line or the sectors that show the next, and
never less than the one it is seen from. What is only shown from farther than `reach` adds none.

A skybox can be seen from any distance, so every one is added while they fit, and past the cap they
are ordered by the nearest sector showing each. A place it shows counts as no nearer than
`SNAP_VIEW_SKYNEAR` (512), so a skybox's room never ranks with what is beside the player.

Cameras come after these, in what the cap leaves. The skyboxes a portal or a mirror shows and the
mirrors and stacks in skyboxes come last of all, so a map with many of both never loses a nearer
view to them.

## What is read, and when

The mirrors are read once a map, and which sectors and walls show each skybox and stack when a
plane's or wall's slot changes (`P_PortalPlanesStamp`). A skybox marked for the sky flat is kept with
nothing showing it, as a script can open a ceiling to the sky and no slot changes. The portals, their
lines' places, the skyboxes' viewpoints and the cameras are read once a tic, as all can move. A map
with none of them gives the eye alone and reads nothing more.

## API

- `GatherViews`: an actor's view points now, by the caller's limits; none for no actor.
- `ViewMapChanged`: the map is going.

The arithmetic (`computation/viewpoints_compute.h`):
- `ComputeEyeView`, `ComputeViews`: the eye, and the list from it.
- `ComputeViewShows`: whether a view point can show a place, by the line it looks through.
- `ComputeNearestView`, `ComputeNearestViewDist`: the nearest view point showing a place, by whole
  units on the floor and in three dimensions.
- `ComputeBestView`: the one that ranks a place highest in `ComputeTier`'s own order: inside the cone,
  inside the cull, then by ring and facing, then by distance; the eye on a tie.
- `ComputeSegmentDist`, `ComputeBoxDist`: a point from a line's nearest part, and from a box.

## Callers

The server's `snap_ClientViews` (`capture.cpp`), once a client a frame: at most `fua_snap_views` (16),
out to the greater of `fua_snap_cull_dist` and `fua_snap_cosmetic_dist`. `BuildDelta` ranks records
and culls events by them, and `snap_CosClientPump` blood, puffs and the other effects.
The client's `ghost_GatherCamViews` (`ghostactor.cpp`), once a frame for its mirrors' tiers: at most
`fua_csnap_views` (16), out to `fua_csnap_cull_far`, with mirrors as deep as `r_mirror_recursions` and
none with `r_mirrors` off. `P_FreeLevelData` (`p_setup.cpp`) lets the map go.

## Tests

- `computation/viewpoints_compute_test.cpp`: each kind's place and facing, a chain with a turn, a
  skybox seen in a mirror, a mirror in a skybox, a stack seen in each, the depth, the back of a
  line, the cap's order, and the nearest and best view points.
- `tools/fuactl/scenarios/netviewpoints.mjs`: monsters past the cull or behind the player, seen
  through one portal, through four, in a mirror, in a skybox's room, there by a mirror's reflection
  of the skybox and by a mirror standing in it, through the nearest of sixteen portals, on a
  camera's screen and through sector stacks, two deep above and one below, and through one in a
  skybox's room and one in a mirror, against where the server had them.
