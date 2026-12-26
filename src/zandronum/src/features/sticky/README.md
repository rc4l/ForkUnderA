# Sticky missiles

A missile with `+STICKY` (or one of its four surface flags) that would explode on a wall, floor, ceiling or actor
sticks to it instead: it keeps its offset and rides what it struck, a walking monster, a lift, a door's face, a 3D
floor or a polyobject. DECORATE and ACS can also stick any actor but a player's body to another, and let it go.

- **The impact.** `P_ExplodeMissile` is where every impact meets, so `TryBegin` is asked there once, before the
  velocity is thrown away. An explosion counts as an impact only while the missile's own movement runs
  (`ImpactScope`: the movers in `AActor::Tick` and `AFastProjectile::Tick`, a burrow's tic among them) or at its
  spawn (`P_CheckMissileSpawn`, `P_SpawnPlayerMissile`); an `A_Die`, a timer or a kill explodes as before.
  `ComputeImpactStuckTo` names what it struck: the actor, the line, the floor or ceiling it moved into, or a
  wall with no line (a 3D floor's side, a step), which holds still. A spawn's scope carries the line the spawn
  ran into (`ImpactScope`'s `spawnLine`), which those calls do not pass to `P_ExplodeMissile`, so one fired
  point-blank into a door or lift rides it; the explosion is still told of no line, as UZDoom's. A spawn that left
  the box past its own floor or ceiling takes no line (`ComputeTakesSpawnLine`), as that plane stopped it and the
  line the check names then is only the last one it met.
- **A burrow it struck from** ends with `zx::burrow::EndForStick`, as coming out does: back to `Spawn` if a
  `Burrow` state took it, before any `Stick` state.
- **Who it sticks to** (`ComputeStickAllowed`): a surface its flags allow, not one dying inside a burrow nor one
  its spawn destroyed (on a horizon line, where `P_SpawnPlayerMissile` still explodes it), and an actor that is
  neither `+STICKPROOF` nor, under `+STICKENEMIESONLY`, the shooter's ally (`ComputeIsAlly`: the engine's
  `IsTeammate` and `IsFriend`, monsters with monsters, a friendly monster with a player in co-op or its own).
  `+HITTRACER`, `+HITMASTER` and `+HITTARGET` take what it stuck to, through `Struck`, the test `P_ExplodeMissile`
  shares.
- **What carries it** (`ComputeWallPart`, `RestingPlane`): an actor, a polyobject (its start spot and angle), a
  sector's floor or ceiling (a riser rides the far sector's floor, a lintel or door face its ceiling, a 3D floor's
  side or top its control sector's plane), or nothing.
- **Where it is.** A stick keeps an offset (`ComputeStickOffset`, world-aligned or in the host's frame under
  `+STICKFOLLOWANGLE`) and is placed by `ComputeStickPlace` at its own tic, in place of the movers, and again by
  `EndOfTic` for every stuck actor once all have moved: in `RunThinkers` before the scripts' list, so a script
  reads it on its host whatever order the two thought in, and after `RunThinkers` for anything a script moved. A
  host that is itself stuck is placed first; a stick that would close a loop is refused. An actor host's move a
  tic ago becomes its own (`ComputeStickPrev`), so the two are drawn together between tics.
- **A host hung by reversed gravity** (`features/reverse-gravity`) has its z move under fixed feet as it crouches,
  morphs or dies, so its sticks keep their place over its feet, its top (`HostZ`): each remembers the host's height its
  offset goes with (`StickHostHeight`), `KeepOffset` moves the offset, which scripts read from the host's z, with that
  height, and it is unsaved, `AllLoaded` taking the height each host was saved at once all have loaded.
- **Its host lost** (`ComputeHostLost`: gone, a spectator, or dead without `+STICKPASTDEATH`): into `Stick.Lost`
  when it has one, else a missile explodes and anything else stays where it is.
- **Its host's new body.** A morph or an unmorph moves every pointer to the old body onto the new one
  (`DObject::StaticPointerSubstitution`), and `AActor::PointerSubstitution` hands a stick's to `Rehost`: the stick
  follows into the new body with its host count, and a server sends it again at the tic's end, quietly, by the net
  id the body keeps then (`STICK_Rehosted`, `ComputePendingWireFlags`), as the clients' copy of the old body is gone;
  a stick whose own first send still waits goes out loud (`ComputeRehostFlags`).
  A death's unmorph (`MRF_UNDOBYDEATH`) carries it the same way. A respawn makes the same substitution from the
  corpse inside a `RespawnScope`, which `ComputeStickFollowsSubstitute` refuses, so a `+STICKPASTDEATH` actor stays
  on the corpse.
- **States.** `Stick.Actor`, `Stick.Wall`, `Stick.Floor`, `Stick.Ceiling`, falling back to `Stick`, are entered on
  sticking; with none the missile stays in its state. A script's stick enters none unless asked to.
- **The registry** of stuck actors is the end-of-tic pass's list; `AActor::Destroy` takes an actor off it and its
  host's `StuckCount` down, and a savegame puts it back (`Loaded`).
- **StickHostAlpha** multiplies the alpha a stuck actor is drawn at for the view from its host's own body
  (`ViewerAlpha`, in the game copy's `TakeActor`), so a bomb on a player does not hide their view.
- **One body.** An actor and what rides it, through any chain of sticks (`ComputeStickRoot`, `ComputeOneBody`,
  `OneBody`), pass each other: `PIT_CheckThing` lets them move through each other, `P_TestMobjZ` stands neither on the
  other, a floor or ceiling moving one pushes it against no other of them (`P_FindAboveIntersectors`,
  `P_FindBelowIntersectors`), so a solid rider does not hold its host's lift, a missile passes its shooter's body as
  it does its shooter (unless `+HITOWNER`), and a trace and an aim pass the body of the actor they leave out, so a
  shootable bomb on a player never catches that player's own fire. `OneBody` answers at once for an actor that neither
  rides nor carries another.

## Netplay

- **The server decides.** A stick goes to every client once, in `SVC2_FUATHINGSTICK` (`WireStick`: the anchor, what
  it struck, the host's net id or the sector, line or polyobject, the offset as raw 16.16, the kept angle and its
  tics), and each client places its copy from its own copy of the host every tic: no traffic while it rides. A
  release goes the same way with no anchor, then the place it was let go at exactly (`SendUnstuck`); a lost host's
  release carries `STICK_Lost`, and its copy enters `Stick.Lost` too. An explosion goes as any missile's.
- **On a host that hangs** the offset goes from its top, marked `STICK_Ceiling`, which otherwise marks a ceiling's
  plane, since a client may hold the host at another height; the client makes it one from the host's z as it takes the
  host (`TakeHost`).
- **A stick made at a spawn** waits for the tic's end (`STICK_SendPending`), since the spawn's caller sends the
  spawn after it, a player's missile a second time (`P_SpawnPlayerMissile` sends one it is about to explode). The
  actions that turn a missile once it has spawned (`A_FireCustomMissile`, `A_WeaponProjectile`, a bullet's missile)
  leave a stuck one as the stick placed it.
- **A client's copy** of a server's missile that strikes something it would stick to stays there (`STICK_Held`) for
  the server's stick or explosion; it never sticks by itself, nor decides a lost host.
- **A host the client has not got yet** is kept by net id (`STICK_HostPending`) and taken once it arrives.
- **A joiner** hears every stuck actor's stick after all actors, entering no state (`STICK_Quiet`), with the frame
  it is in; `StickHostAlpha` goes on `SetThingProperty` when a script changed it.
- **Under the snapshot netcode** the stick reaches the hidden legacy copy, and the mirror drawn in its place follows
  the server's positions as the host's mirror does; one stuck to this client's own body is drawn on the body it
  predicts (`MirrorPose`), not a ping behind it. Its view alpha is read from that copy's stick
  (`ViewerAlpha` through `ActorBehindMirror`).
  A host's mirror is held at its newest record as its rider's is, never carried on at its rate
  (net-snapshot's `SetRiddenLookup` reads the host's `StuckCount`, and the server's ridden
  bit, `SNAPMISC_RIDDEN`, covers a stick this client never got), or the rider would trail it.
- **At `fua_snap_nolegacy 3`** there is no legacy copy, so the stick and `StickHostAlpha` reach the
  mirror itself, which keeps the stick's fields alone: the snapshot places it and sets its states,
  and `GhostFrame` asks `MirrorPose` about the mirror.
- **A client's own stuck actor on a mirrored host** (one drawn as itself, neither a mirror nor hidden behind one)
  rides its host as drawn (`ComputeDrawnHost`): each tic `HostPose` takes the mirror a hidden host is drawn as,
  and once a fill's mirrors are posed `FollowDrawnHosts` (through `SetMirrorsPosed`) puts it on its host's pose
  as that fill draws it, its last place too, a riding host first, so the two are drawn together and not a tic
  apart. Its kept offset is still measured from the hidden copy, where a script's given offset put it, so the
  tic or so between that copy and its mirror never joins the offset. Nothing goes on the wire for it.

## Files

- `computation/sticky_compute.{h,cpp}`: the pure rules and the stick's wire form, 100% covered by
  `sticky_compute_test.cpp`.
- `sticky.{h,cpp}`: the stick at an impact or a call, its place each tic, its end, its savegame, what ACS asks, a
  client's copy and a snapshot mirror on this client's own body.
- `sticky_wire_nettest.cpp`: `SVC2_FUATHINGSTICK`'s id, golden bytes, round trip, every truncation, and a damaged
  command refused.

## In-engine hooks

- `actor.h`: the `FUAF_STICK*` bits and the stick's fields in `ZxActorExt`.
- `thingdef/thingdef_data.cpp`, `thingdef_expression.cpp`, `thingdef_codeptr.cpp`, `wadsrc/static/actors/actor.txt`,
  `constants.txt`: the flags, `StuckTo`, `StuckTics`, `StuckCount` and `StuckOffsetX/Y/Z`, `A_fua_Stick` and
  `A_fua_Unstick`, and `FUA_STICK_` and `FUA_STUCK_`.
- `namedef.h`: `Stick` and `Lost`, appended.
- `p_mobj.cpp`: `P_ExplodeMissile` (`TryBegin`, and `Struck` for the `+HIT*` pointers), `AActor::Tick` (the stick's
  tic in both branches, no movers, and the impact scope), `P_CheckMissileSpawn` and `P_SpawnPlayerMissile` (the
  spawn's scope and the line it ran into), `AActor::Destroy`, `AActor::Serialize`, `MarkPooled` and
  `PointerSubstitution` (`Rehost` for the host), and `P_SpawnPlayer`'s respawn substitution (`RespawnScope`).
- `p_map.cpp`: `PIT_CheckThing`, `P_TestMobjZ`, `P_FindAboveIntersectors`, `P_FindBelowIntersectors` and
  `P_AimLineAttack`'s walk (one body); `p_trace.cpp`: the actor a trace leaves out and its body.
- `g_shared/a_fastprojectile.cpp`: the stick's tic in place of the sub-steps, and the impact scope.
- `dthinker.cpp`: the pass before the scripts' list; `p_tick.cpp`: the pass after `RunThinkers`.
- `p_acs.cpp`: `fua_Stick`, `fua_Unstick`, `fua_StickHost`, `fua_StickInfo` (24100-24103), with a `static_assert`
  on their numbers; `features/acs-argcount`: their least arguments; `docs/modding/acs/fua.acs`: ACC's declarations.
- `features/acs-queries`: `FQ_FUA_STUCKTO` (64), actors stuck to a handle's actor.
- `thingdef/thingdef_properties.cpp`: `StickHostAlpha`; `p_acs.{h,cpp}`: `APROP_FUA_StickHostAlpha` (61);
  `features/gamecopy/gamecopy.cpp`: `ViewerAlpha` in `TakeActor`.
- `protocolspec/spec.misc.txt`, `network_enums.h`, `sv_commands.{h,cpp}`, `cl_main.cpp`: `FuaThingStick`, appended
  last, and `StickHostAlpha` on `SetThingProperty`; `tools/data/protocol-snapshot.txt` holds it. `cl_main.cpp`'s
  respawn substitution too (`RespawnScope`).
- `features/net-replication/actorstate.{h,cpp}`: `SendThingStick` and `SendUnstuck`.
- `sv_main.cpp`: a joiner's full update sends every stick after every actor, and a changed `StickHostAlpha`.
- `features/net-snapshot/ghostactor.{h,cpp}`: `GhostFrame` asks the pose hook `sticky.cpp` installs (`SetMirrorPose`)
  where it places a mirror, and calls the one it installs with `SetMirrorsPosed` once every mirror is posed, so
  net-snapshot does not include sticky.
- `p_saveg.cpp`: `P_SerializeThinkers` calls `AllLoaded`.
- `version.h`: SAVEVER 4570; `tools/data/flag-bits-snapshot.txt`: the new bits.

## Known limits

- Nothing clips a stuck actor: one on a player walking under a low ceiling pokes into it.
- One stuck at its own spawn never runs its Spawn state, as one exploding there never did.
- A polyobject slides it a hair short, as the fine cosine of 0 is just under one.
- A client's copy held at an impact the server's missile flew past stays held until the missile dies.
- `StickHostAlpha` shows only under a render style that draws alpha (`Translucent`, `Add`).
- At `fua_snap_nolegacy 3` a stick or `StickHostAlpha` that arrives before its mirror (a joiner's,
  with its full update) is dropped, and a recreated mirror holds none, as does one whose host had
  not arrived: such a mirror is drawn where the server's is and at its own alpha (step 5's join).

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
- `sticky_wire_nettest.cpp` (`zandrox_tests_net`).
- `fuactl scenarios hitcombo`, with burrowing missiles and polygon hit shapes: darts on polygon dummies (a flat
  side, past a trimmed corner, down a diagonal), on the player's polygon body, sticky drills stuck in the open
  beside the way out and leaving their `Burrow` state, point-blank into a door that then opens, a dummy and a wall,
  the player's own point-blank darts into a shut door (rides it open) and a horizon (never sticks), one fired under
  its floor beside a doorway (sticks to the floor, not the doorway's line), shootable mines missed past their
  octagon's corner and riding a burrowing carrier on its back and its nose, a shootable mine on the player's front
  that the player's own bullet and rocket pass and their autoaim looks past, a solid rider that never holds the
  player up off a ledge, all of it saved and loaded mid-way, a dart on a monster morphed and unmorphed (counted on
  each body), a mine on a morphed player, morphs undone by death (a dart rides the saved original, a
  `+STICKPASTDEATH` dart stays on the corpse, a mine on the saved player), and `+STICKFOLLOWANGLE` on octagons and a
  16-gon turned 45, 90 and 180 degrees.
- `fuactl scenarios nethitcombo`: the same combinations on a server with a player and an observer on the legacy and
  snapshot netcodes and at 100 ms, a monster the server morphs and unmorphs (by script and by its death) and a
  `+STICKPASTDEATH` dart through the player's respawn among them: every copy at the server's offset from its own
  host, where the server's rests. It runs at snapshot level 3 too, reading each client as it draws, and its MAP11
  reads a sticky drill mid-tunnel after it passed a corner the server trimmed by script, which clients are not told.
- `fuactl scenarios ripcombo`: sticky rippers, one kept to a bite a victim (`RipperCount 1`) stuck to a walker whose
  `RipLevelMin` it is below, one spent on its first bite stuck to the walker it bit, both carried off, the player's
  own ripper passing the mine stuck on them, and a shootable sticky drill crossing a ripper drill in a wall,
  offline (through a save too) and hosted.
- `fuactl scenarios netsticky`: on a walker, on the player's own body as they walk (read mid-walk as their client
  draws it), joined while stuck, a host the server kills, let go, on a lift the server raises, and each client's
  own client-side rider stuck by script over a fast walker (MAP07, judged against the walker as that client draws
  it), each with a
  player and an observer on the legacy and snapshot netcodes and at 100 ms: every copy at the server's offset from
  its own host, where the server's rests, in its frame. It fails with `fua_debug_netdrop=232/113`, and its
  mid-walk read fails on the snapshot netcode without `MirrorPose`. Under the snapshot each
  client is read through its mirrors, at levels 2 and 3, and at level 3 the mid-walk read fails
  unless the stick reaches the mirror. Under the snapshot the server's script sets the player's
  drill's `StickHostAlpha` to 0.25, which the player's own view draws and the observer's does not,
  read as `world.actors`' `valpha`, the alpha `ViewerAlpha` gives for the client's camera; at
  level 2 it fails unless `ViewerAlpha` reads the copy behind the mirror.
- `fuactl scenarios netpointblank` (MAP01): a dart fired point-blank into a shut door that then opens, by
  `A_FireCustomMissile`, `A_FireBullets`, `A_WeaponProjectile` and, as a control, `A_CustomMissile`: every client's copy
  rides the door as the server's does, on the legacy and snapshot netcodes. A lift under a player with a solid rider is
  in `reversegravitypushes`.
- `fuactl scenarios stickyalpha`: a drill on the player's own body fades at `StickHostAlpha` 0.25, and one on
  another actor does not.
