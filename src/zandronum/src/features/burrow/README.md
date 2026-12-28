# Burrowing missiles

A missile with `+CANBURROW` (or one of its four surface flags) that hits a wall, floor, ceiling or solid 3D floor
can go into it and come out the far side, instead of exploding or bouncing. Modder reference:
[`docs/modding/decorate/Burrowing.html`](../../../../../docs/modding/decorate/Burrowing.html).

- **The path is fixed at the impact.** The missile follows its flight line, or with `+BURROWGRAVITY` the arc it
  would have flown, `ComputeFlightPos` stepping it as `P_ZMovement` does (a tic moves by `velz`, then gravity). The
  exit is known before it goes in, so a burrow costs one trace and, online, one message. A floor or ceiling's
  impact is where the box first touched the plane, on its flight line (`features/plane-impact`), not where the
  tic's whole move across left it.
- **Fired point-blank**, a missile that geometry stops where it spawned is only asked whether it would burrow
  (`WouldBegin`), and goes in on its first tic, when its mover meets the same face: by then the action that fired it
  has turned it and a server has sent it, so its path is the one it was aimed along and clients hear of the missile
  before its run.
- **The trace.** `BuildCells` walks `FPathTraverse` (lines only) along the path seen from above and records one
  cell per sector crossed: its planes, its solid 3D floors, and whether the line was crossed into its back with no
  sector there, which is outside the map. A point behind a wall still maps to a subsector, so outside-ness comes
  from the crossings, never from where a point lies.
- **The decision** (`ComputeBurrowPath`) tests the box's column at its centre, so a step lower than half the box
  still stops it: the entry is the first face its column meets (it must touch within `TOUCH_TICS` of the impact,
  or what stopped it was something else), the exit is the first place past a face where the whole box fits again,
  and too-narrow gaps are passed by. A line blocking projectiles or everything, a horizon, a polyobject's line, a
  sky plane, or a line into the space over a sky ceiling or under a sky floor is burrow-proof.
- **The timeline** (`ComputeBurrowSchedule`): `BurrowEnterTime` tics to sink wholly in, flight speed across,
  `BurrowExitTime` tics to come wholly out; a time of 0 is flight speed. A wall thinner than the box meets halfway.
- **The run** lives in the rare-field block (`ZxActorExt::BurrowRun`), so only a burrowing missile owns one.
  While it runs, `AActor::Tick` and `AFastProjectile::Tick` skip their movers and `zx::burrow::Tick` places the
  missile on its path with `SetOrigin`: no line clipping, specials or gravity of its own.
- **Hits.** Each tic of a run runs `P_CheckPosition`'s things-only walk, which finds nothing while the box is
  wholly in the solid but whatever the part of it in the open touches: sinking in, coming out, or crossing a gap
  narrower than itself. `PIT_CheckThing` damages, rips or blocks as for a flying missile; a block puts the
  missile at the point of its run nearest what it struck whose column has some open height (`ComputeStrikeParam`
  over the cells `BuildCells` finds again, `ComputeEnclosed`), `kFaceNudge` into the open when that point is at a
  face, and explodes it there, where its blast reaches what it struck. A reflective actor explodes it rather than
  turning it. A `+USERIPSTATE` ripper's rip there enters its `Rip` state once the walk is done (`P_EnterRipState`, the
  movers' own), as in flight; its `BurrowPhase` tells a `Rip` state that it is mid-run.
- **Two burrowers** pass each other (`ComputeRunsPass`, in `PIT_CheckThing`), as wherever they meet one of them is
  inside the solid.
- **A stick ends a run** (`EndForStick`, from `features/sticky`) as coming out does: back to `Spawn` if a `Burrow`
  state took the missile and no `Burrow.Exit` did (`ComputeBackToSpawn`, which `EndRun` and `Finish` share).
- **Room on the map itself.** The cells see only what the path crosses, so the search for a way out also asks
  `RoomAt` (`P_CheckPosition` with actors left out, through `Request::roomAt`), which sees a line beside the path
  and every sector the box overlaps: a corridor narrower than the box is passed by like any gap too narrow.
- **The way out is checked again** as it starts out. A door or lift that closed it re-walks the same path from
  where the missile is (`Request::startU`), on to the next way out, or it dies there; a re-walk that finds the
  same way out shut again ends it there too, rather than trying it again every tic.
- **States.** `Burrow` (with `.Wall`, `.Floor`, `.Ceiling` for the face's side) on going in, `Burrow.Exit` (same
  sub-labels, never the bare `Burrow`) on starting out, `Burrow.DeadEnd` (else `Death`) when it dies inside. Without
  a `Burrow.Exit`, a missile a `Burrow` state took returns to `Spawn` when it is out.
- **Bounce or burrow first.** Each impact site asks to burrow before any bounce, so a bouncer burrows where it can.
  With `+BOUNCEBEFOREBURROW`, `BounceFirst` (`ComputeBounceGoesFirst`) skips that ask where the bounce takes the
  impact (a surface its bounce flags cover, and not the last bounce of its `BounceCount`, which would explode it). At
  a wall it asks after `P_BounceWall` instead, which turns away a face the missile does not bounce off. Its last bounce
  is left unspent by a burrow, so it burrows or explodes from then on.
- **Dead inside, it stays there** (`Buried`): the Z movers would lift it onto the floor it is under, drop it
  under gravity, or explode a fast projectile again on that floor.

## Netplay

- **The server decides.** Its run, rounded through the wire's 16.16 (`ComputeRunToWire`, `ComputeRunFromWire`)
  so both ends step the very same path, goes to every client in `SVC2_FUATHINGBURROW` when a burrow starts or
  is re-traced, and to a joiner after its `SpawnMissileExact`. Coming out, the missile's place and velocity go
  exactly (`SendBurrowedOut`); its hits and its death inside go as any missile's, by `MissileExplode`, a death
  inside after its run once more with `RUN_DiesInside`, so the client's copy stays buried too.
- **What a client does.** A client does not clip a server's non-bouncing missile against walls, so its copy
  flies on into the wall until the server's run arrives and puts it on the tunnel. A bouncer it does clip,
  and asks to burrow as the server does: it follows a tunnel it sees and bounces where it sees none, as the
  server sends no word of a wall bounce; the server's run corrects a burrow it did not foresee. Any other
  clipped missile (a fast projectile's floor, a step-climber) that sees no way in is held at the face (`Hold`,
  a refused run) until the server's run or explosion arrives. Only the server strikes anything and only the
  server kills a missile inside the wall. A client walks its copy's touches in a run only for a ripper
  (`ComputeBurrowChecksThings`), whose rips (`Rip` state, blood, the counts its budgets read) are its own, as in flight.
- **Between commands** a burrowing missile's velocity is the step it takes each tic, constant within a phase,
  so a copy with no run (a joiner before the run arrives) moves with it.
- **The four properties** set by `SetActorProperty` go to every client and to joiners on `SetThingProperty`, so
  a client's bouncer decides on the server's values; clients trace the faces' textures from the run themselves.
- Under the snapshot netcode a client draws mirrors that follow the server's positions; the run reaches the
  hidden legacy copy all the same. At snapshot level 3 a client holds no legacy copy, so
  neither the run nor `SendBurrowedOut` is sent, and the mirror takes the tunnel's places and
  states from the snapshot. A mirror's extrapolation doesn't stop at a wall, floor or ceiling its
  class burrows, since the server holds a straight flight's positions back and the mirror must
  follow it through, unless the face ahead is one the server's stops at: net-snapshot asks once a record
  (`SetMirrorStopsAhead`, `MirrorStopsAhead`, `ComputeStoppedAhead`) whether the flight from the open meets, within the
  extrapolation's cap, a face refused, too thick without `+BURROWDEADENDS`, or with its burrows spent (the hidden legacy
  copy's count below level 3; a mirror at level 3 counts none). A mirror placed inside a wall, mid-burrow, isn't in the
  open, so a face past the way out doesn't stop it there.

## Files

- `computation/burrow_compute.{h,cpp}`: the pure rules and the run's wire form, 100% covered by
  `burrow_compute_test.cpp`.
- `burrow.{h,cpp}`: the trace, the run's tics, its end, a client's copy, its savegame, and what ACS asks of it.
- `burrow_wire_nettest.cpp`: `SVC2_FUATHINGBURROW`'s id, golden bytes, round trip and every truncation, and the
  properties on `SetThingProperty`.

## In-engine hooks

- `actor.h`: the `FUAF_CANBURROW*`, `FUAF_BURROWDEADENDS`, `FUAF_BURROWGRAVITY` and `FUAF_BOUNCEBEFOREBURROW` bits,
  and the burrow fields in `ZxActorExt`.
- `thingdef/thingdef_data.cpp`, `thingdef_properties.cpp`, `thingdef_expression.cpp`,
  `wadsrc/static/actors/actor.txt`: the flags, the four properties and the natives.
- `namedef.h`: `Burrow` and `DeadEnd`, appended.
- `p_map.cpp`: `PIT_CheckThing`, where two burrowers pass each other.
- `p_mobj.cpp`: `AActor::Tick` (the run in place of the movers, and no Z movers once buried), `P_XYMovement`'s
  wall branch (before `P_BounceWall`, or after it when the bounce goes first), `P_ZMovement`'s floor and ceiling
  hits (through `zx::planeimpact::TryBurrow`), `P_CheckMissileSpawn` (`WouldBegin`), `P_ExplodeMissile`
  (`EndForExplosion`), and `AActor::Serialize`.
- `g_shared/a_fastprojectile.cpp`: the run in place of the sub-steps, none once buried, and the three explode sites.
- `version.h`: SAVEVER 4569.
- `tools/data/flag-bits-snapshot.txt`: the new bits.
- `protocolspec/spec.misc.txt`, `network_enums.h`, `sv_commands.{h,cpp}`, `cl_main.cpp`: `FuaThingBurrow`,
  appended last; `tools/data/protocol-snapshot.txt` holds it.
- `features/net-replication/actorstate.{h,cpp}`: `SendThingBurrow` and `SendBurrowedOut`.
- `features/net-snapshot/ghostactor.{h,cpp}`: `SetMirrorStopsAhead`, which `burrow.cpp` installs, so net-snapshot
  asks the burrow rules about a mirror's flight without including burrow.
- `p_local.h`, `p_mobj.cpp`: `P_EnterRipState`, the movers' deferred `Rip` state, which a run's walk enters too.
- `sv_main.cpp`: a joiner's full update sends a burrowing missile's run and the properties a script changed.
- `p_acs.{h,cpp}`: `APROP_FUA_Burrow*` (57-60) and `fua_BurrowProbe`, `fua_BurrowTexture`, `fua_BurrowAbort`
  (24090-24092), with `static_assert`s on their numbers; `sv_commands.cpp` and `cl_main.cpp` carry the properties
  on `SetThingProperty`.
- `features/acs-argcount`: the three functions' least arguments. `docs/modding/acs/fua.acs` is generated from zt-bcc's
  `zcommon.bcs`, which does not declare them yet, so `docs/modding/acs/Burrowing.html` gives the declarations to paste.

## Known limits

- With `r_spriteclip 2` or `3` the GL renderer lifts a burrowing missile's sprite out of a floor it sinks into.
  At the default 1 only living things are lifted, so a missile is drawn where it is.
- A bouncer touching an actor while half in a wall explodes; it does not bounce off it.
- A client joining while a missile that died inside plays its death state sees it lifted onto the floor over
  it under the legacy netcode, as a joiner hears only of runs still going.

## Tests

- `computation/burrow_compute_test.cpp`.
- `fuactl scenarios burrow`: a 64-thick one-sided wall passed, a 192-thick one refused at the face, a floor
  refused to a walls-only drill, a raised block entered by its top and left by its side (and refused to a
  floors-only drill), a solid 3D floor passed upward (and refused with `-CANBURROW3DFLOORS`), 20 tics in and 3
  out timed, a dead end dug into, a burrow-proof wall refused and then opened by `Line_SetBlocking`, a monster at
  the far face struck (and ripped by a ripper), two gravity arcs leaving at their own heights, a bouncer that
  burrows once and then bounces, `BurrowCount 1`, a door shut while a drill is inside, and from ACS: four
  probes, the faces' textures, a drill cut short by `APROP_FUA_BurrowDistance`, and two burrows ended early;
  dead ends under the floor (a missile and a fast projectile) and in a wall under gravity left where they died;
  64-long drills through gaps narrower than them, one striking a monster in a gap and exploding there, a ripper
  ripping one in each gap; corridors narrower than a drill past a wall, one shut (refused at the face) and one
  opening into a room (come out in the room); with `+BOUNCEBEFOREBURROW`, a drill that bounces off one wall and
  burrows the next on its last bounce, a floors-only bouncer that burrows a wall, and one that bounces off the top
  of a block it could burrow.
- `burrow_wire_nettest.cpp` (`zandrox_tests_net`).
- `fuactl scenarios hitcombo`, with sticky missiles and polygon hit shapes: drills coming out beside polygon
  dummies (an octagon's trimmed corner passed, a box struck, the blast in the open beside the way out on a 45 and a
  70 degree path), sticky drills stuck in the open and leaving their `Burrow` state, the player's polygon body
  struck through a wall and from under a 3D floor, a dart and shootable mines riding a burrowing carrier, and two
  shootable drills crossing inside a wall, the carrier, a steep drill and the crossing drills saved inside their
  walls (checked as the save is made) and loaded; `fuactl scenarios nethitcombo` the struck drill, the carrier and
  the crossing on the legacy and snapshot netcodes and at 100 ms.
- `fuactl scenarios netburrow`: a drill through a wall, one striking a monster at the far face, one still
  digging when a client joins (read as it flies out), a bouncer whose distance the server's script cuts
  short (read as it flies back), one dead under the floor (in its `Burrow.DeadEnd` frame), and a
  `+BOUNCEBEFOREBURROW` bouncer off a wall it could burrow (read as it flies back), each on a server with a player and an observer on the legacy and snapshot
  netcodes and at 100 ms of ping: every copy where the server's is, the struck monster's health the same
  everywhere. Under the snapshot each client is read through its mirrors, at levels 2 and 3, and at
  level 3 the server sends no `SVC2_FUATHINGBURROW`. Its MAP08-12 are read every tic, also on the snapshot at
  100 ms: a straight flight down through a block's top and out its side, and up through a low ceiling, every copy on
  the server's flight line; a walls-only and a floors-only drill refused by the block's top, and a too-short one by
  a wall, no copy past the face. Without `MirrorStopsAhead` MAP12's snapshot copies went 8 to 13 units into the wall at 100 ms.
- `fuactl scenarios ripcombo`, with rippers: a ripper drill ripping a box in a gap inside a wall (its `Rip` state on
  every machine), one spent coming out at the far face, a ripper drill down through a floor, one a client joins
  while it digs, and a ripper drill crossing a shootable one in a wall, offline (and through a save) and hosted.
  Before `P_EnterRipState` in the run, MAP02's drill never entered its `Rip` state.
- `fuactl scenarios netpointblank` (MAP02): a drill fired point-blank into a wall by `A_FireCustomMissile`, straight and
  turned 20 degrees, drawn in its `Burrow` state where the server's is on the legacy and snapshot netcodes; the turn
  offline is in `reversegravitypushes`.
