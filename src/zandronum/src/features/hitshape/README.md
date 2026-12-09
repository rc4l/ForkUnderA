# hitshape

Polygon attack hitboxes. An actor's attack hitbox (`HitRadius` / `HitHeight`, see
[`actorresize`](../actorresize/README.md)) is a square fixed to the map axes, so an attack along a map
diagonal meets a corner at 1.41 times the radius. `fua_HitSides` gives it a regular polygon of 4 to 32
sides instead, with a flat side on each axis at the attack radius. The polygon always lies inside the
square, so only the corners change.

| Sides | Farthest reach (a corner) |
|---|---|
| 4 (default) | 1.414 × radius |
| 8 | 1.082 × |
| 12 | 1.035 × |
| 16 | 1.020 × |
| 32 | 1.005 × |

It changes **being hit only**. Movement, walls, actor-against-actor blocking, Use and the blockmap
link keep the square.

## Where it applies

| Path | What changes for a polygon |
|---|---|
| Projectiles (`PIT_CheckThing`) | after the square test, the missile's centre must also be inside the polygon grown by the missile's radius, so a wide missile's corners do not catch early either |
| Hitscan, rails, autoaim (`AddThingIntercepts`) | the trace meets the polygon's faces; Doom's corner-to-corner test (`PT_COMPATIBLE`, autoaim) meets its silhouette, counted level with the centre |
| Shots through the top or bottom (`p_trace.cpp`) | the entry point must be inside the polygon |
| Splash (`P_RadiusAttack`, both formulas) | the distance is measured to the polygon's sides, so a blast as far off on a diagonal as on an axis does the same damage |
| Hitbox overlay, crosshair sweep | draw and test the polygon |

Unchanged on purpose: `swept-missiles` and `blockmap-filter` pre-filter with the square, which holds the
polygon, so whatever they let through still reaches `PIT_CheckThing`. Each hook branches on
`sides > 4`, so a box runs the code it ran before.

## Netplay

The side count follows the extent: a class default is the same on both machines, and a runtime change
(`A_SetHitSize`'s third argument, `APROP_FUA_HitSides`) is server-authoritative. Like the extent, it
reaches clients only while `sv_debugexplosions` and `sv_cheats` are on, for the overlay
(`ACTORSIZE_HITSIDES`, one byte on `SVC2_SETTHINGSIZE`). At snapshot level 3 `SetThingSize` is not sent
at all, so the overlay there draws class defaults (see `net-snapshot`).

## Layout

`computation/hitshape_compute` is engine-free and unit-tested:

- `ComputeHitSides` — the side count a request gives (below 8 the box, multiples of 4, at most 32).
- `ComputeHitNormal`, `ComputeHitCorner` — faces as 16.16 constants from 0 to 45 degrees, mirrored for
  the rest, so every platform computes the same shape; corners where two faces meet.
- `ComputeHitGauge` — how far out the flat sides of the smallest such polygon through a point are, in
  integers, folded into the first 45 degrees; `max(|dx|, |dy|)` for the box.
- `ComputeHitRaySpan`, `ComputeHitTraceMeet` — where a line is inside the polygon, and where a trace
  first meets it.

`hitshape_wire_nettest.cpp` pins the byte on the wire.

## In-engine hooks (edits to existing files, not part of this folder)

- `actor.h` — `ZxActorExt::HitSides` (a rare field, off the actor), `GetAttackSides()`, `SetHitSides()`.
- `p_map.cpp` — `PIT_CheckThing`, `BlastSpread` for both `P_RadiusAttack` formulas, `AActor::SetHitSides`.
- `p_maputl.cpp` — `FPathTraverse::AddThingIntercepts`.
- `p_trace.cpp` — the top and bottom entry checks.
- `thingdef/thingdef_properties.cpp` — `fua_HitSides`; `thingdef/thingdef_codeptr.cpp` and
  `wadsrc/static/actors/actor.txt` — `A_SetHitSize`'s `hitsides`.
- `p_acs.h`, `p_acs.cpp` — `APROP_FUA_HitSides` (62) get, set and check.
- `p_mobj.cpp`, `version.h` — saved from SAVEVER 4571.
- `network.h`, `protocolspec/spec.things.txt`, `sv_commands.cpp`, `cl_main.cpp` — the debug-only byte.
- `features/net-replication/actorstate.{h,cpp}` — `SendAttackBox`, the debug-only send `SetHitSize` and `SetHitSides` share.
- `features/gamecopy` (`attackSides`), `features/hitboxviz` (`BuildPrismEdges`), `features/crosshair`
  (`SweepBox::sides`).

## Tests

- `computation/hitshape_compute_test.cpp`, and the prism, attack-prism and sweep tests in `hitboxviz`
  and `crosshair`.
- `tools/fuactl/scenarios/hitsides.mjs`: radius-64 targets, box and polygon, probed by hitscans along a
  diagonal and an axis, shots through the top, narrow and wide projectiles and blasts by both formulas,
  plus ACS and DECORATE setting the count and a savegame keeping it. With every `fua_HitSides` set to 4
  the eight polygon-only checks fail.
- `tools/fuactl/scenarios/nethitsides.mjs`: a server script sets a pawn's count and attack radius with debug
  explosions on; the server, its player's client and a late joiner all hold both.
- `tools/fuactl/scenarios/hitcombo.mjs`: polygons met by sticky and burrowing missiles: darts stuck on an
  octagon's flat side and diagonal face and past its corner, drills coming out past an octagon's corner beside
  the way out, the player's 24-radius 16-sided body, a stuck mine's octagon missed by a hitscan, and
  `+STICKFOLLOWANGLE` riders on octagons and a 16-gon turned round. `nethitcombo.mjs` meets its octagons only
  along an axis, where an octagon and a box are one, so it checks the sticks on them online, not their shape,
  but for its MAP11, a sticky drill past a corner the server's script trimmed, which clients are not told.
- `tools/fuactl/scenarios/ripcombo.mjs`: rippers on one 45-degree line past an octagon's corner (untouched) and a
  box's (ripped), offline, through a save and hosted, every machine's health and frames the server's.
