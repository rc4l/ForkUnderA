# Plane impacts

A tic moves an actor across first (`P_XYMovement`), then up or down (`P_ZMovement`). When the vertical move carries
a missile through a floor or ceiling, Doom puts it on the plane but leaves it wherever the whole horizontal move
took it, up to one tic's travel past the point where its flight line met the plane. Its explosion, death-state
spawns, decal, stick and burrow all started from that point, so a missile fired at a floor seemed to land past
where it hit. Walls never did this, as the horizontal move stops at the face. UZDoom and vanilla Doom do the same.

Every missile whose flight ends on the plane now ends where its box first touched it:

- **Where** (`ComputeContactBack`): the step's horizontal move is taken back by the share of the step that went past
  the plane, measured by the box's gap to the plane before and after the step (`ComputePlaneGap`), so a ramp is
  read along the step too. The step is the missile's velocity for `P_ZMovement` and the sub-step for a
  `FastProjectile`, whose error was an eighth of a tic or less.
- **Only onto the same plane** (`ComputeRestsOnStruckPlane`): the spot must rest on the plane it struck and fit
  under the other, read as the movers read a box's floor and ceiling. A step that crossed onto a raised block, whose
  first touch would be in the air before the block's side, keeps the spot its step left it on.
- **Which flights end there** (`ComputeEndsOnPlane`): an explosion, a burrow, a stick (in `P_ExplodeMissile`) and a
  bouncer whose bounces run out on the plane. A missile that bounces off the plane, hugs it or slides along it
  (`+NOEXPLODEFLOOR`) goes on from where its step left it, as before.
- **A burrow** tries from the contact; when the burrow is refused, a missile that bounces, hugs or slides goes back
  to the spot its step left it.
- **Online**, the server places the missile and sends the explosion with its place, as before; a client that
  handles its own missiles places them the same way, and the snapshot netcode's extrapolated
  mirror stops where its box first touches the plane by the same rule (`ghost_PlaneStop`,
  docs/net-snapshot/design.md).

`tools/fuactl/scenarios/planeimpact.mjs` is the regression test: missiles at several angles and speeds into floors,
ceilings and a ramp, offline and hosted.

## In-engine hooks

- `p_mobj.cpp`: `P_ZMovement`'s floor and ceiling clips for missiles (`StrikeScope`, `TryBurrow` in place of
  `zx::burrow::TryBegin`, `Place` before the explosion) and `P_EndOnPlane`, which `AActor::FloorBounceMissile`'s
  deaths on the plane go through.
- `g_shared/a_fastprojectile.cpp`: `AFastProjectile::Tick`'s floor and ceiling hits (`StrikeScope`, `Place`).
