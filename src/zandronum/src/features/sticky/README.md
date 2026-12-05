# Sticky missiles

A missile with `+STICKY` (or one of its four surface flags) that would explode on a wall, floor, ceiling or actor
sticks to it instead: it keeps its offset and rides what it struck, a walking monster, a lift, a door's face, a 3D
floor or a polyobject. DECORATE and ACS can also stick any actor but a player's body to another, and let it go.

- **The impact.** `P_ExplodeMissile` is where every impact meets, so `TryBegin` is asked there once, before the
  velocity is thrown away. An explosion counts as an impact only while the missile's own movement runs
  (`ImpactScope`: the movers in `AActor::Tick` and `AFastProjectile::Tick`, a burrow's tic among them) or at its
  spawn (`P_CheckMissileSpawn`, `P_SpawnPlayerMissile`); an `A_Die`, a timer or a kill explodes as before.
  `ComputeImpactStuckTo` names what it struck: the actor, the line, the floor or ceiling it moved into, or a
  wall with no line (a 3D floor's side, a step), which holds still.
- **Who it sticks to** (`ComputeStickAllowed`): a surface its flags allow, not one dying inside a burrow, and an
  actor that is neither `+STICKPROOF` nor, under `+STICKENEMIESONLY`, the shooter's ally (`ComputeIsAlly`: the
  engine's `IsTeammate` and `IsFriend`, monsters with monsters, a friendly monster with a player in co-op or its
  own). `+HITTRACER`, `+HITMASTER` and `+HITTARGET` take what it stuck to, through `Struck`, the test
  `P_ExplodeMissile` shares.
- **What carries it** (`ComputeWallPart`, `RestingPlane`): an actor, a polyobject (its start spot and angle), a
  sector's floor or ceiling (a riser rides the far sector's floor, a lintel or door face its ceiling, a 3D floor's
  side or top its control sector's plane), or nothing.
- **Where it is.** A stick keeps an offset (`ComputeStickOffset`, world-aligned or in the host's frame under
  `+STICKFOLLOWANGLE`) and is placed by `ComputeStickPlace` at its own tic, in place of the movers, and again by
  `EndOfTic` for every stuck actor once all have moved: in `RunThinkers` before the scripts' list, so a script
  reads it on its host whatever order the two thought in, and after `RunThinkers` for anything a script moved. A
  host that is itself stuck is placed first; a stick that would close a loop is refused. An actor host's move a
  tic ago becomes its own (`ComputeStickPrev`), so the two are drawn together between tics.
- **Its host lost** (`ComputeHostLost`: gone, a spectator, or dead without `+STICKPASTDEATH`): into `Stick.Lost`
  when it has one, else a missile explodes and anything else stays where it is.
- **States.** `Stick.Actor`, `Stick.Wall`, `Stick.Floor`, `Stick.Ceiling`, falling back to `Stick`, are entered on
  sticking; with none the missile stays in its state. A script's stick enters none unless asked to.
- **The registry** of stuck actors is the end-of-tic pass's list; `AActor::Destroy` takes an actor off it and its
  host's `StuckCount` down, and a savegame puts it back (`Loaded`).

## Files

- `computation/sticky_compute.{h,cpp}`: the pure rules, 100% covered by `sticky_compute_test.cpp`.
- `sticky.{h,cpp}`: the stick at an impact or a call, its place each tic, its end, its savegame, and what ACS asks.

## In-engine hooks

- `actor.h`: the `FUAF_STICK*` bits and the stick's fields in `ZxActorExt`.
- `thingdef/thingdef_data.cpp`, `thingdef_expression.cpp`, `thingdef_codeptr.cpp`, `wadsrc/static/actors/actor.txt`,
  `constants.txt`: the flags, `StuckTo`, `StuckTics`, `StuckCount` and `StuckOffsetX/Y/Z`, `A_fua_Stick` and
  `A_fua_Unstick`, and `FUA_STICK_` and `FUA_STUCK_`.
- `namedef.h`: `Stick` and `Lost`, appended.
- `p_mobj.cpp`: `P_ExplodeMissile` (`TryBegin`, and `Struck` for the `+HIT*` pointers), `AActor::Tick` (the stick's
  tic in both branches, no movers, and the impact scope), `P_CheckMissileSpawn` and `P_SpawnPlayerMissile` (the
  spawn's scope), `AActor::Destroy`, `AActor::Serialize`, `MarkPooled` and `PointerSubstitution`.
- `g_shared/a_fastprojectile.cpp`: the stick's tic in place of the sub-steps, and the impact scope.
- `dthinker.cpp`: the pass before the scripts' list; `p_tick.cpp`: the pass after `RunThinkers`.
- `p_acs.cpp`: `fua_Stick`, `fua_Unstick`, `fua_StickHost`, `fua_StickInfo` (24100-24103), with a `static_assert`
  on their numbers; `features/acs-argcount`: their least arguments; `docs/modding/acs/fua.acs`: ACC's declarations.
- `features/acs-queries`: `FQ_FUA_STUCKTO` (64), actors stuck to a handle's actor.
- `version.h`: SAVEVER 4570; `tools/data/flag-bits-snapshot.txt`: the new bits.

## Known limits

- Nothing clips a stuck actor: one on a player walking under a low ceiling pokes into it.
- One stuck at its own spawn never runs its Spawn state, as one exploding there never did.
- A polyobject slides it a hair short, as the fine cosine of 0 is just under one.

## Tests

- `computation/sticky_compute_test.cpp`.
- `fuactl scenarios sticky`: drills on walkers that think before and after them, each read every tic at its kept
  offset; one turning with its host and one not; hosts killed and removed (`Stick.Lost`, exploding, kept past
  death, lost past death); refused by `+STICKPROOF`, a walls-only flag and `+STICKENEMIESONLY` (sticking to a
  friendly monster instead); no stick for an explosion with no impact; walls, floor, ceiling, `+STICKFACESURFACE`
  and a fast projectile; riding a lift, a door, a 3D floor's top and side, and a polyobject; a bouncer's last
  bounce, a burrower's far wall and a point-blank spawn; ACS's stick, reads, refusals, query and release, a
  no-interaction follower from `A_fua_Stick`, a drill let go by `A_fua_Unstick` and stuck again; and a savegame
  loaded halfway through a hold. It fails with `EndOfTic` taken out.
