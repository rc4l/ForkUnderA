# ghostactor: the mirrors

Covers: src/zandronum/src/features/net-snapshot/ghostactor.h, src/zandronum/src/features/net-snapshot/ghostactor.cpp, src/zandronum/src/features/net-snapshot/computation/segtime_compute.h, src/zandronum/src/features/net-snapshot/computation/segtime_compute.cpp, src/zandronum/src/features/net-snapshot/computation/segtime_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/rest_compute.h, src/zandronum/src/features/net-snapshot/computation/rest_compute.cpp, src/zandronum/src/features/net-snapshot/computation/rest_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/smooth_compute.h, src/zandronum/src/features/net-snapshot/computation/smooth_compute.cpp, src/zandronum/src/features/net-snapshot/computation/smooth_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/wall_compute.h, src/zandronum/src/features/net-snapshot/computation/wall_compute.cpp, src/zandronum/src/features/net-snapshot/computation/wall_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/boxplane_compute.h, src/zandronum/src/features/net-snapshot/computation/boxplane_compute.cpp, src/zandronum/src/features/net-snapshot/computation/boxplane_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/teleport_compute.h, src/zandronum/src/features/net-snapshot/computation/teleport_compute.cpp, src/zandronum/src/features/net-snapshot/computation/teleport_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/anim_compute.h, src/zandronum/src/features/net-snapshot/computation/anim_compute.cpp, src/zandronum/src/features/net-snapshot/computation/anim_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/earlycall_compute.h, src/zandronum/src/features/net-snapshot/computation/earlycall_compute.cpp, src/zandronum/src/features/net-snapshot/computation/earlycall_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/shot_compute.h, src/zandronum/src/features/net-snapshot/computation/shot_compute.cpp, src/zandronum/src/features/net-snapshot/computation/shot_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/missileprobe_compute.h, src/zandronum/src/features/net-snapshot/computation/missileprobe_compute.cpp, src/zandronum/src/features/net-snapshot/computation/missileprobe_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/toldrender_compute.h, src/zandronum/src/features/net-snapshot/computation/toldrender_compute.cpp, src/zandronum/src/features/net-snapshot/computation/toldrender_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/uvreapply_compute.h, src/zandronum/src/features/net-snapshot/computation/uvreapply_compute.cpp, src/zandronum/src/features/net-snapshot/computation/uvreapply_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/mirrorcheck_compute.h, src/zandronum/src/features/net-snapshot/computation/mirrorcheck_compute.cpp, src/zandronum/src/features/net-snapshot/computation/mirrorcheck_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/freeze_compute.h, src/zandronum/src/features/net-snapshot/computation/freeze_compute.cpp, src/zandronum/src/features/net-snapshot/computation/freeze_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/drawntic_compute.h, src/zandronum/src/features/net-snapshot/computation/drawntic_compute.cpp, src/zandronum/src/features/net-snapshot/computation/drawntic_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/stand_compute.h, src/zandronum/src/features/net-snapshot/computation/stand_compute.cpp, src/zandronum/src/features/net-snapshot/computation/stand_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/watchplay_compute.h, src/zandronum/src/features/net-snapshot/computation/watchplay_compute.cpp, src/zandronum/src/features/net-snapshot/computation/watchplay_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/shownlog_compute.h, src/zandronum/src/features/net-snapshot/computation/shownlog_compute.cpp, src/zandronum/src/features/net-snapshot/computation/shownlog_compute_test.cpp, src/zandronum/src/features/net-snapshot/drawntic_wire_nettest.cpp, src/zandronum/src/features/net-snapshot/weaponjump_wire_nettest.cpp

## Responsibility

The engine side of the ghost table. Each present ghost gets a mirror: a client-side `AActor` of its
class that the renderer, sound and the local player's collision see. Once a render-copy fill
(gamecopy's `FillNow`), this file samples every ghost (`SampleGhost`), writes the pose into its
mirror, runs the mirror's state machine between records, and destroys the mirrors whose ghosts left.
It also hides the client's own copy of each mirrored actor, makes the client's copies of cosmetic
spawns (`SVC2_SNAPCOSMETIC`), moves a snapshot point sound onto a mirror that appears late, applies
psprite records and property sets to remote entities, and prints the client's `[snap]` report. The
ghost table and sampler are `entities.cpp` ([entities.md](entities.md)).

The design: [Mirrors and the renderer](design.md#mirrors-and-the-renderer), [Mirror
collision](design.md#mirror-collision), [Error smoothing](design.md#error-smoothing), [Client-side
animation](design.md#55-client-side-animation) and [Cosmetic actors](design.md#63-cosmetic-actors).

## The mirror

`ghost_CreateMirror` spawns the class at the ghost's position, parks it in `STAT_INFO` so the
thinker loop never ticks it, unlinks it from the blockmap, and sets `MF_NOBLOCKMAP`, `MF_NOGRAVITY`,
`MF_NOCLIP` and `MF5_NOINTERACTION`. It carries `NETFL_MIRROR`, NetID 0 and `OF_Fixed`, which pins
it against the garbage collector, since the mirror table is not a root; the pin is cleared before a
deliberate `Destroy`. The engine's guards on `NETFL_MIRROR` keep gameplay off it: no damage, no
`P_RemoveThing` but a client script's, no crushing or pushing by a sector, and its collision only
as a blocker. Those guards are flag tests in the stock files, not calls into this module, but for
`P_RemoveThing`'s, which is `MirrorRemovedByScript`.

A client script's removal of a standing mirror (`Thing_Remove` run on a client) destroys it and
marks its id hidden (`HideGhostByScript`), as a stock client's script removes its own copy. The
frame loop makes no mirror for a hidden id, whatever records arrive, and a script call for one is
dropped at once rather than held for a mirror; every other route (TID, handles, net ids, searches,
traces, drawing) finds no mirror there. The mark clears when the entity leaves, when an enter
arrives for the id once absent, and in `ForgetWorld`; a re-sent enter keeps it
(`ComputeMirrorHidden`). Anything else that removes a mirror, such as a child's `A_RemoveMaster`, is
still refused. Below level 3 the script removes the hidden legacy copy, and the mirror behind it
is dropped and its id marked the same way, or it would stand in for the copy.

Two players never get a mirror (`ghost_ExcludedPlayer`): the local player, whose prediction ticks
the real pawn, and whoever is being viewed through, whose real actor the camera already hides and
which stands visible or not by their record (`ghost_ShowWatched`), whatever hid it while the server kept them from this client. A
player who becomes excluded loses his mirror, and his own actor is shown again, in the mirror's
state (`ghost_CopyGoesOn`): its own stood still where it was hidden, and once ran on from there, so
whoever turned to a player long dead saw and heard the death over again (netskullwatch). Every remote
player's own actor is still moved to its ghost's pose once a gametic (`CLIENT_MoveThing`), since
`players[].mo` is what everything else reads. It takes the ghost's velocity there too
(`ComputePawnVelocity`), none once the server's player stands still or the ghost is gone, and the
player the wire's crouch with the view height that goes with it (`ghost_TakeCrouch`), as legacy's
`MovePlayer` set them. A watched pawn ticks, so it moves by that velocity within its tic and is put
where its record has it a tic on before the frame draws ([below](#the-players-played-tic)).

## The players' played tic

A record drawn as it comes shows a link's jitter: 20 to 25 of a watched player's 39 steps uneven
where legacy had 0 to 9. So players' records wait and are played one a tic
(`computation/watchplay_compute.h`), by the rule legacy plays its move commands by
(`ComputeConsistentArrivals`, `ComputeRunsSecondMoveCmd`): at most one is left over while records
come unevenly, a second is played in a tic once they have come steadily for a second or where more
wait. A clean link waits for nothing. `cl_buffercommands` off plays each as it comes, as on legacy.
From level 2 every remote player is shown so ([design.md](design.md), A18), and below it the one a
client watches, who has no mirror.
- **One tic for all.** Every record of a snapshot comes with it, so the tic played (`SnapPlay`) is
  the client's, not a player's, and each player's records are held whether or not they are shown by
  it. `ComputePlayNext` alone chooses it, and how far ahead of it to draw. Each snapshot notes where
  it has everyone (`ghost_NotePlayers`), `PlayTic` plays a tic on before the players think, and the
  next run puts the pawn there (`ghost_PutPlayed`): place, velocity, angle and crouch. Their
  weapon's records settle up to the same tic (`ghost_WeaponTic`), so its actions and sounds wait
  with the body.
- **A tic on.** A record played shows its player where they are guessed to be a tic later, by its
  velocity, stopped at walls and floors ([lead.md](lead.md)), as legacy's pawn moves on within the
  tic its command is played. A record keeps both places: `told` and `at`, where it is drawn. A guess
  the next record proves wrong is put right as that tic's slide, over all of it. The angle, crouch,
  weapon and watched view are the record's own, as on legacy.
- **A gap is run on over.** With no record waiting, everyone is drawn a tic further on, two from the
  last record (`SnapPlay::lead`), and no further however long the gap. That place then stays the
  tic's: its own record, when it comes, isn't drawn over it. If that late record comes alone, the
  tic is given back, by drawing the next over two, half each, so nobody stands; if more came with it
  the play goes on from where they were drawn. A link on which every tic brings a record never
  draws one ahead, and nor does the first. The weapon, its sounds, the angle and the crouch stay the
  last record's. Nobody dead, still, at rest or just landed goes on
  ([lead.md](lead.md), "The second tic"), and one who has left slides back to where they were told.
- **A mirror is placed by it too** (`ghost_PlayPose`, with the pitch and floorclip), in place of the
  smoothing's fold, and slides from the last tic's place to this one's over the tic
  (`ghost_PlaySlide`), so a frame's pose leaves it alone. However far the step, it slides, as on
  legacy: only a move told lands ([design.md](design.md), "A teleport is an event"), and a shot's
  rewind goes by the same rule (`ComputePastAt`). A far one is visited every tic. Its state,
  looks and solidity stay the newest record's, as legacy sets a player's state at once, and
  `ShotWeaponClass` reads the newest too, as a rail's command waits for nothing. A player hanging
  from a ceiling slides from where its feet were at its last height, so a crouch leaves them there,
  and its own actor is put by them too (`ghost_PutPlayed`).
- **A leave** holds the mirror till it has been drawn where its last record told
  (`ghost_HoldPlayedLeave`), neither solid nor shootable: the last tic slides there, not on, or one
  more slides back if that was drawn before the leave came.
- **A client's scripts** read a player's own actor. Legacy's pawns move on in the players' think,
  ahead of the scripts, so its scripts read the place a tic on from the one told. A hidden pawn
  doesn't think, so `PlacePlayed` puts it there as the tic starts, where the fill alone left a
  script the last tic's place. The watched pawn thinks, and moves on from there by itself. Below
  level 3 `PlaceCopies` does it for the hidden copies as a tic starts: a thing's is put on its
  newest record, one that coasts where that has it by the tic's end, and a player's on theirs and
  the share of the guessed next step (`ComputeLeadShare`) that their mirror will be drawn on by
  then, so what a script or a warp hangs on any stays on it (nethungon), a step behind a walker or a
  missile where the client's tics run on the game thread, ahead of the frame's newest records, as at
  level 3. A player's icon takes its
  mirror's own start and end each fill (`ghost_PutIcons`).
- **Never too far back.** A server rewinds a shot to a place at most `SNAP_DRAWN_BACK` (8) tics
  old, so where a stall leaves more than `SNAP_PLAY_BACK` (5) waiting the tic goes on to that at
  once, and nobody is slid over what it skipped. A command sent just after a long stall's records
  come, before any frame has drawn them, still tells a place too old to find.
- **The height** is the one the record was given as it came
  ([below](#a-standing-players-height)): one who stood on this client's floor is carried by it while
  the record waits, unless it drops away under them (`ComputeWatchHeight`).
- **The view comes apart.** Eye height, exact pitch, bob, roll and water level are
  `UpdatePlayerExtraData`'s, which names no tic, but the server sends it just before the tic's
  snapshot. `TakeWatchedView` keeps it for the next one noted, and `CLIENT_ApplyWatchedView` sets
  it with that record. Where it was lost, the eyes keep their height over the feet.
- **A lost tic** is drawn between the tics either side when a later one is held. With nothing later
  it is a gap, run on over as above.
- **Nobody goes back.** Who a teleport brings somewhere is there as its record comes, and stays till
  the played tic passes it (`SnapWatch::from`); the view is not swept there. Legacy's body and fogs
  go at once too, but moves still waiting could pull the body back. `TeleportThing` and
  `SpawnPlayer` come ahead of the record: the player stays where they put them until a newer one
  (`PlayerMoved`). One away for a snapshot starts again at their next.
- **A death and a time freeze** run at once and leave the place to play out, as legacy's waiting
  moves do, since playing all at once would jump everyone. The weapon they stop goes to the newest.
- **The drawn tic** a move command tells is theirs too, found from the place they were put at, and
  they take a byte of their own where it isn't the others'. Both sides hold a record's place under
  the tic after its own, so it may be up to a tic past the newest snapshot, and two over a gap. A
  command says which of its tics were drawn so, as a server has two places for one, up to 14 units
  apart for a player who turns.

A new stream or a second with no snapshot starts everyone again from the newest. At level 3 starting
or stopping to watch someone changes nothing about where they are; below it, starting does the same
for them alone.

A weapon they switch to drops the records still waiting from before the switch (`NoteWeaponRaise`,
`ComputePsprStale`), which would bring the last one back up: those of the weapon put away, and any
captured by the tic the switch was told (`NoteWeaponSwitch`). One of a further switch stays, since
the server tells it once and its own raise waits for it.

## Hiding the legacy copy

Where the client also holds the server's legacy actor for a mirrored id, that actor is hidden rather
than destroyed, since the server can still address it by NetID: `STFL_SNAPGHOSTHIDDEN` (its `Tick`
returns at once, and the GL sprite path, the render copy's `visible` and the crosshair skip it), and
`MF_NOSECTOR` and `MF_NOBLOCKMAP` where it
did not already have them, recorded so the reveal clears only those. `HideEnteredLegacy`, called on
the packet path right after `ApplyDelta`, sets the flags for the ids that just entered; the unlink
and relink wait for the frame loop. One relink brackets both bits, since `LinkToWorld` reads the
flags, and `P_DelSector_List` frees the `touching_sectorlist` the unlink saved: a relink that
`MF_NOSECTOR` makes skip the sector lists would otherwise leave the actor in every sector's touching
list, where a later sweep still finds it.

The hide and the reveal each call `Renderer->StateChanged` on the copy, as `SetState` does, so
`gl_SetActorLights` puts its lights to sleep while it is hidden and wakes them with it: the mirror
attaches its own, and a level-2 client drew both. A departed item's copy, which goes back to
ticking but invisible, is left dark until its next state change.

Its render flags stay the server's: an `RF_INVISIBLE` set to hide it read as the actor's own to every
client `CheckFlag` and `A_CheckFlag` (decorateflags' snapshot config).

## The legacy copy follows its mirror

Below level 3 the hidden legacy copy is what a client's scripts and DECORATE reach, by TID, net id or
pointer, and level 1 suppresses the commands that moved it, level 2 those that animated and killed
it. So once a gametic `ghost_FollowLegacy` gives each one its mirror's sampled position (through
`CLIENT_MoveThing`, as a legacy MoveThing did, which holds the server's box floor), angle, pitch and velocity, the mirror's state assigned
without running its action, and the wire's corpse bit as a death or a raise (`ComputeLegacyLife`,
`ComputeLegacyDeathFlags`, `ComputeLegacyRaisedFlags`, `ComputeLegacyDeathHealth`). Without it a
client read a placed barrel's angle as 0, a walker's position as where it spawned, and a killed
monster as alive. The mirror of one that died has a dead one's health too (`ghost_TakeHealth`), which an
action it runs may ask, as `A_Feathers` does for how many to make. A remote player's own actor takes its angle the same tic even when it has not moved.
A mirror with a hidden legacy copy never turns solid either (`ComputeMirrorMayCollide`): the copy,
following it, already blocks the player, and both in the blockmap made a client's searches find the actor
twice (netacsqueries). What no legacy command tells of a thing, whose it is, its species, its ThruBits
and what a line special made its arguments, it learns from the property sets as its mirror does
(`ghost_TellCopy`), or the shots shoot-through-allies lets through a player's monster were drawn
stopping at it (netallies). At level 3 the mirror is all there is: it is in the blockmap as its class
is, where a client's traces and area searches find it, and blocks only inside the collide band,
`MF_NOCLIP` keeping a far one from blocking or being stood on (`ComputeMirrorLinked`). The wire's
corpse bit clears its `MF_SHOOTABLE` and `MF_SOLID`, as a server's death does, so a hitscan passes
a corpse (`ComputeMirrorLifeFlags`), and so does a record of its actor's end ([ended.md](ended.md)).
When a ghost leaves, the server having removed its actor, the legacy copy goes with it
(`ComputeLeaveDestroysLegacy`): kept hidden, an exploded rocket outlived the server's for good, since a
client never explodes a server's missile itself. Inventory is the exception, since a pickup also leaves
the wire: it ticks again, undrawn, for the legacy pickup commands to take. A copy whose spawn command
was lost and comes only after the leave ends the same way (`TakeLateCopy`, netlatecopy).
A question about what an actor carries is answered from that copy for its mirror, which holds nothing
(`FindInventory` through `ActorBehindMirror`). What the server told of each id's looks is forgotten at
once for all of them with the map (`ghost_ForgetAllTold`), since the next gives the ids out again.
While a server's command has a copy act by itself (an activation, a stick, a burrow), `CopyActsScope`
keeps it silent, since the sounds of that come as events (netsoundonce).

When a ghost leaves, its legacy copy stays hidden, since the entity is gone on the server and
showing it would bring it back; clearing every mirror reveals every hidden actor, whose own state is
authoritative again.

## A frame

`GhostFrame`, from `FillNow` in `features/gamecopy/gamecopy.cpp` -- the fill that takes the copy of
the world the renderer draws -- ahead of its walk, so the copy carries the mirrors this frame makes
rather than the previous frame's:
1. Installs the hooks once (`SetLawGravity`, `SetAnimatesLookup`, `SetPSpriteSink`, `SetPropsSink`,
   `SetDetourSink`)
   and the local player's reserved id every frame.
2. With snapshot traffic off (`GhostsOn`), clears every mirror and returns.
3. Resets every ghost's smoothing when the stream epoch moves or a map reset window opens or closes,
   and, once the mirrors' clock has moved, runs the detours told since the last frame
   (`SNAPEV_DETOUR`), each owed the tics that clock stands past it.
4. For each present ghost: creates its mirror if it has none and a client script has not hidden its
   id (`GhostHiddenByScript`), and resolves the shooter, or a monster's target, as the mirror's
   `target` until one succeeds: its mirror first, but a monster's player as the pawn, which a
   script reads as the player.
5. Decides solidity against the local player's pawn, before the cull: a mirror whose class is solid
   becomes a blocker inside `fua_csnap_collide_dist`, stops being one past a quarter further out,
   and never while the wire says corpse or that its actor ended. A frame that makes up a stall runs
   up to 34 tics, in which a body can go past all of that, so once it went half the band since
   (`ComputeSolidStale`), `SolidAhead` turns solid those it came up to, before the next tic's
   thinkers, and the next run drops those it left. Solid is `MF_NOCLIP` clear.
   The blockmap link is apart
   from it: a standing mirror is linked as its class is, any other only while solid, and a link
   change unlinks before `MF_NOBLOCKMAP` changes and relinks after, since the flag gates the
   unlink. Health is set too, but for a player's: `HealthBase` plus the
   wire's HEALTH, which is 0 wherever the server still sends `SERVERCOMMANDS_SetThingHealth`, so
   there a mirror keeps its class base. `GhostFoldApplied` sets it as each payload lands as well,
   so a script in that tic reads it however seldom the client draws. The TID is taken the same
   way (`ghost_TakeTID`), through the TID hash as `SetThingTID`'s `Execute` does, but only when
   the wire's changes or the mirror is new, so a client script's own change holds until the
   server's next one. `MF_FRIENDLY` follows the wire's `misc` bit 7 at level 3 and keeps the
   class's own below it (`ComputeMirrorCarriedFlag`). At level 3 the flag words are taken the
   same way (`ghost_TakeFlags`), from the newest FLAGS the decode took, only when they change or
   the mirror is new: each carried bit is the class's with the wire's difference applied, and
   the bits the module sets itself and `MF_FRIENDLY` stay as the mirror holds them
   (`ComputeFlagApply`), unlinking and relinking round a `MF_NOSECTOR` change as legacy's
   `SetThingFlags` does. They are taken from the newest record rather than the drawn pose, as
   RENDER is. At every level the mirror's size is taken through `SetSize` (`ghost_TakeSize`), the
   class's plus SIZE's difference, only when the wire's changes or the mirror is new; a player
   mirror takes its legacy pawn's radius instead, which `SetThingSize` keeps, as a player's record
   carries no SIZE. At every level, too, the mirror's floorclip is set to FLOORCLIP's on every take
   (`ghost_TakeFloorClip`), over whatever its sector's `AdjustFloorClip` gave it, players included.
   A non-player's death entry is taken from misc bits 13-14 (`ghost_TakeDeathEntry`), and a
   player's reversed gravity from its legacy pawn (`ghost_TakeReversedGravity`), as no player
   record carries it. `ghost_TakeCarried` takes all eight.
6. Picks the work tier by distance from the camera, or the nearest place it is seen from through a
   portal, in a mirror, a skybox or a stack ([viewpoints.md](viewpoints.md)),
   with a 256-unit hysteresis band: near and mid
   every frame, far on alternate tics, when the id's low bit matches the tic's. A far mirror off its
   phase keeps its last pose and frame.
7. Places the mirror. A mirror whose legacy copy is stuck takes its pose from its host's drawn actor
   instead, through the hook features/sticky installs (`SetMirrorPose`), so one on the local
   player's predicted body does not trail it by the ping. At level 3, with no legacy copy, the hook
   is asked about the mirror, which holds the stick itself.
   The pose of an extrapolated ghost stops at
   the first line that blocks it along its path, a body of the mirror's own radius and height with
   its own flags (`ghost_StopWords`; `ghost_WallStop`, its swept box walked once per record, or
   again when its flag words change, a polyobject moved, or a sector's floor or ceiling moved within
   the box its sweep read planes in (`ComputeTraceBox`), which `ghost_PlanesMoved` matches once a
   tic against the moved sectors' boxes, with those of the sectors their 3D floors, 3D midtextures
   and height transfers stand in, kept for the last 8 plane-move tics (`ComputeMovesMeet`;
   `fua_csnap_planelocal`, dev mode, off walks every trace on any move); `ghost_LineBlocks` reads
   the opening with the mirror at the contact's height and the server missile's flags), except a
   class that
   burrows walls (`FUAF_CANBURROWWALLS`), as the server's missile goes through, unless
   features/burrow, asked once a record through the hook `burrow.cpp` installs with
   `SetMirrorStopsAhead`, says the flight meets a face the server's stops at (refused, too thick, its
   burrows spent, the count read from the hidden copy through `ActorBehindMirror`;
   `ComputeMirrorBurrows`). A projectile's stops too where its path first stands in an actor the
   server's missile would stop at (`ghost_ThingStop`), each tic's stretch of the path met with
   where the records have the actor on that tic, and where its box first touches the floor or ceiling its box finds
   at a tic's end, as `P_FindFloorCeiling` finds them, step-ups and 3D floors included
   (`ghost_PlaneStop`, once a record), as #628 ends the server's. Lines and planes are looked for
   over the first 18 tics of the carry (`SNAP_SWEEP_FIRST_TICS`), as the next record is due by
   then, and over the rest once, for a mirror about to pass their end with none
   (`ghost_SweepRest`); the lines no further than the nearest that blocks. A homing missile that
   turns is met along its curve: the lines, the planes and the actors are looked for leg by leg
   (`turn_compute`, [entities.md](entities.md)), up to the first leg it stops on, and its stops are
   never reused, as each record turns it again. Whether a burrowing one's flight meets a face ahead
   is still asked of its straight path.
   A record that only carries on
   along the path, its velocity, straight arc, flags, wire missile bits and size unchanged and its
   origin whole tics along within `fua_csnap_wallreuse` units on each axis, reuses the stops moved
   back by the path gone, up to 4 tics, after a sweep that looked a tic past that lead and
   found its path widened by the tolerance near no line but the solid one it stops at, so a graze,
   a clipped corner or a step edge always sweeps in full and in open flight the error stays within
   the wire's own rounding; a class that burrows always sweeps. One that can't stop at an actor
   skips the tic's scan for one. Every pose then passes through
   the smoothing, which offsets extrapolated ghosts and the stepped ones `fua_csnap_smooth_entities`
   names (remote players by default, which leaves those of level 1, the others being shown on [the played tic](#the-players-played-tic));
   and an extrapolated one's descent is clamped to the floor and
   its rise to the ceiling, a projectile's to its box's at its step along the path
   (`ghost_ClampPlane`), unless its class burrows that plane (`FUAF_CANBURROWFLOORS`,
   `FUAF_CANBURROWCEILINGS`) and that answer found no face ahead to stop at. A ghost the smoothing leaves alone (held, outside the smoothed
   population) moves only on its first frame of each tic and the engine's tic interpolation slides
   it over the tic from where it stood, as stock slides an actor its tic moved; on every other ghost
   that interpolation is neutralised. The relink is skipped when nothing moved, and a relink, like
   a creation, settles the floor (`ghost_SettleFloor`): `floorz`, `ceilingz`, `dropoffz`, the
   pics and the sectors from the sector under the centre, then for a walker standing above that
   floor (`ComputeMirrorFloorScan`) `P_FindFloorCeiling`, the highest floor under its box, as the
   server's `P_CheckPosition` holds it; nothing else ever set a mirror's floor after its spawn.
   Since a mirror never ticks, the ghost frame ends every mirror's slide at each tic's start, as
   the engine's tic does for an actor that ticks.

   The wall clamp's arithmetic and the smoothing are pure units. `wall_compute` gives the path
   (`ComputeWallPath`), the box it sweeps (`ComputeSweptBox`), where it first touches each line in
   that box (`ComputeWallContact`, on `ComputeSweepLine`, or `ComputeCentreCrossing` for a zero
   radius), and whether that line's flags or opening stop a body with the mirror's flags and the
   mirror's size (`ComputeLineFlagsBlock`, `ComputeOpeningBlocks`); `ghost_WallStop` walks the lines
   once a record and `ghost_LineBlocks` reads their flags, the opening and the railing hack. For a
   projectile `ghost_ThingScan` walks the box's actors over the tic steps of the path no earlier walk
   settled (`ComputeThingWalks`, `ComputeThingSteps`), each step against the actor's place on its
   tic (`GhostPathTic`, `GhostPathAt`), but for a tic whose whole frame came with no hit
   (`HeardGameTic`). The box's blocks are read from the arrays the blockmap keeps
   (`ghost_ThingBlocks`, `zx::cells::Things`), which hold each actor's place and radii, so one too
   far off (`ComputeThingNear`) is passed without reading it. This client's own player is passed by
   the box around its records' places (`ghost_OwnNear`, `ComputeBoxNear`), and a block the step
   before looked in isn't looked in again. `ghost_ThingStop` reads the hit shapes of the rest, their
   heights only once met across the map (`ghost_ThingClip`), into
   `ComputeThingContact` and, only for one the path meets nearer than the best so far,
   `ghost_ThingStops` their flags and its own into `ComputeThingStops`, with its shooter's allies
   (`ghost_Allies`, `ComputeAlliesPass`), sticky's one body (`SetOneBody`) and an override
   (`ComputeOverridesMissileHit`); `ghost_PlaneStop` steps the arc a tic at a time,
   the box's planes at each step's end, or at its start in the step a line stops it in
   (`ComputeLineStopsStep`), read by `FindBoxPlanes`, into `ComputePlaneStop`;
   `ComputeNearerStop` takes the nearer stop. `boxplane_compute` counts the steps
   (`ComputePlaneSteps`), the plane a clamp holds a pose to (`ComputeClampPlane`) and the reads'
   cost a frame (`ComputePlaneReadFrame`).
   `smooth_compute` is the smoothing (`ComputeSmooth`); `ghost_SmoothCfg` fills its settings.
8. Writes velocity (for particle trails and scripts), first taking a missile enter's exact
   velocity (`TakeGhostExactVelocity`), which `ComputeHeldVelocity` then keeps; the appearance
   (below), the translation, alpha and render style where the server's moved ([Told
   looks](#told-looks)), effects, the misc bits, a player mirror's crouch (its legacy pawn's
   standing height, `FullHeight`, by the wire's factor; a corpse's is that pawn's) and gravity,
   the property set the wire last named, and the client's own rocket-trail choice.
9. Sweeps the mirrors whose ghost has left, keeping the legacy copy hidden, calls the hook
   features/sticky installs (`SetMirrorsPosed`), which puts each client's own stuck actor on its
   host's pose as this fill draws it, and moves pending point sounds onto mirrors that now exist.
10. Every `fua_snap_stats` seconds, prints the `[snap]` report and clears its counts; with it at 0
    (the default) the report still runs every 5 s to clear them, printing nothing, so one turned on
    later covers its own window.

A threaded client's take-back fills before `FinishTic` saves the tic its frames draw at
(`features/gameloop`'s order, which stays as it is), so the saved start is still the finished tic's:
the fill's fraction read a tic or more and clamped to 1, every anchor gave up, and the tic's end it
sampled and folded to was already past. While the handoff marks a take-back's fill (`TakeBackFill`)
the fill reads the fraction from the saved end and folds to a tic past it (`ComputeTakeBackTic`), as
its frames draw; any other read of `I_GetTimeFrac` inside that fill still sees the stale start.

`GhostFoldApplied` is the fold on the packet clock, called once for each payload applied: the state
it leaves is what the frame's own folds are taken from. A held exit's pose is the same at any moment
once its ghost has entered (`ComputeHeldSampleKeeps`), so its fold at the frame's moment reuses the
tic's end sample instead of sampling again, and the clock line's age counts no longer include those
second samples. The frame's own sample is held at the stop the tic's trace found, as the tic's end
is (`ghost_SampleFrame`, `ghost_HoldAtStop`), and where the end was held to a floor or a ceiling,
to that plane where the frame draws it (`ghost_PlaneAt`); else a mirror waiting at its stop would
start each tic as far past it as it would have flown and slide back.
`fua_csnap_heldcheck` (dev mode, off) samples again anyway and counts the mirrors
whose two folds, at the frame's moment or on to the tic's end, would draw them elsewhere, in the
`[snap] held frames` line; it should read 0.

## Appearance and local animation

On a tier below `fua_csnap_localanim`, the mirror runs its own state machine on the tic clock,
advancing by the mirror clock's tics since its last visit, up to 64 (`ComputeAnimCatchUp`), so a
mirror at a low frame rate and a FAR mirror the rotor skips still owe every tic (A13), with action
functions skipped. More than that, a long stall's or a client's load as it joins, it walks whole in
the same visit with no effects (`ComputePastTics`, `ghost_WalkPast`): left owing, a mirror no later
record set stayed that far behind, and skipped the tics of a freeze that had ended. The frames it
passed that its actor can't come back to run once there (`ms_RunLeft`), up to the state a new record
names, else to the one it walked to. A ring's advance
holds before a frame whose action a mirror runs (`ms_RunsAhead`, a setter of told user variables
among them) on a tic past the newest snapshot's, or past a new
record's entry, and owes the tics it held (A14). A record set in the same visit ages the state to
its told tic and moves the walk's clock there, so the mirror then owes only the clock's tics past
it, no more than it owed (`ComputeSetOwed`), its fade's tic moving with it. A mirror a record sets
ahead of the clock, with a ring or none, keeps the tic it was set at and waits for the clock to
reach it (`ComputeWalkSince`), or it would end as far past the server as the clock had left to go.
Within a tic a visited mirror advances only for a record, an enter or an event since the last run,
as a new mirror, or for tics its last advance held (A14), which the next frame pays as it did when
every frame's pass was full (`ComputeAnimDue`, `PassTouchedRecord`); the rest keep their clock,
which the tic's run catches up, so a packet's pass steps only the mirrors it brought something new.
`fua_csnap_packetanim` (dev mode, off) advances every visit, as before. Each id's ring sits in a
dense slot (`ms_RingOf`), kept at its address, and a ring an id lets go is reused.

A mirror whose actor is held still (`features/actor-hold`) runs none of this: `ghost_HoldStep` stands it in
the record's state on the tics told, a late joiner's from its first frame, until its flag words or a
death told after them (`GhostHeld`) say otherwise. A held record tells no age, so a new mirror goes by
what its lead-in ran and by its actor's age whether that state's effects are still owed
(`ComputeHeldStateRan`), and one held before its first tic makes that tic's effects as the hold begins,
not as it ends. One that leaves while it is held (`ghost_LeftHeld`) runs its last frames, on the last tic it was there,
only where they are as near as a server tells a removal, as its hold may have ended on its last tic,
and an item, which may have been picked up, only where no more tics went unheard
(`ComputeHeldRunsLast`, `GhostUnheardBefore`), and without a look that came in the hold
(`ghost_LeftWorn`), as a pose is off before the server's actor runs on. Held or let go, it takes the
phase and carry told in the record's state too (`ghost_TakeToldSubTic`). Once released it walks on
from there to the mirror clock, not to the record's tic, running the tics between when its own walk
would leave the record's state and when the server does (`ComputeReleasedRun`). One told late, as the
release's first record was lost, may find the server further round the same loop: back in the mirror's
own state it stays there as long as the server does (`ComputeLappedStay`), and in another it enters
that state and runs on from its entry. The clock may lead
the newest record by a few tics, and a mirror set to the record would trail those never held.
The rotor skips a FAR mirror off its phase while it is under 2 tics or 2 frames since its last
advance (`ComputeFarSkips`): the whole off tic at high rates, and every other frame where frames
of two tics each hold the tic's parity, which would otherwise lock one phase out.
One owed more than 8 tics is never skipped, or it would stand that far behind for a frame more.
A standing FAR mirror it would skip is skipped at the loop's top, before its sample, while the
camera is still past the far band's inner edge from where the mirror was last drawn
(`ComputeFarSkipsEarly`), all of it read from the mirror's hot record (`GhostHot`), never from the
mirror's actor, whose scattered reads were most of the check's cost. A player's, a solid one, one
within `fua_csnap_collide_dist`'s band of the body, and every one while `fua_csnap_missileprobe` is
on go on to the sample and the later test. What the earlier skip leaves to the mirror's next
refresh, at most its off tic: a class change's remake; a move or a change of solidity a script or
a command made since the last pass that took its tier, which the record holds from then; its
target's resolution; its carried values (health, TID, friendliness, burrowing, death entry, flags,
size, floor clip); a corpse's life flags and its link; a promotion out of FAR by its own move; and
the sampler's census and jump log, which see it once a refresh. A new occupant's mirror is remade
before the loop.
The mirror clock runs on the client's tics, held from the newest server tic told (A14) to 4 past
it (`ComputeMirrorClock`), so a mirror keeps the rate of a server whose game time dilates. Behind
that, it catches up at once: a threaded client reads all a stall held in one go, but
may run the tics over several fills, and what it has acknowledged its mirrors must have walked, as a
server tells the way of an actor that ran out only from what no client may have heard
([ended.md](ended.md)). A new
mirror in the state the wire names takes the wire's remaining tics (`ComputeNewMirrorTics`), as a
`+RANDOMIZE` missile's first state is cut short on the server. A record
resyncs it only when the wire's state index changed or a branch event arrived (`eventSeq`), and then
only if the mirror's frame disagrees or the two states are on chains that do not meet; an event that
agrees on the frame still sets the phase, as does a record where the mirror's own walk leaves its
state over a tic from the told tics (`ComputeMirrorLeaves`, `ComputeAgreedRecordSets`), since the
server withholds what follows from those, and one where a new mirror, in a spawn state that draws
the same, wouldn't come to the state in time (`ComputeNewMirrorSets`), or a joining client's monster
stood that frame out and looped as late from then on. An actor's first mirror, set by its first
record past frames of its spawn chain, first runs those the actor left for good, each once and in
order (`ms_RunLeft`), as a joining legacy client does: a variable one sets is there for the script a
later one runs. A loop's frames wait for its next lap, and a moving actor's spawners are left out.
The state the wire names is preferred over one a frame
search finds, its remaining tics come from the wire, and the record's age in tics is run forward.
Two exceptions hold the mirror: a state whose chain dead-ends in destruction is shown frame-only and
held (`ghost_SetStateSafe`), and a mirror resting in a final state the wire's state leads to is not
pulled back while the wire runs forward toward that rest (`ghost_HoldsTerminal`). A wire that went
back up the chain, as a player's `PlayRunning` entering See again from a one-shot run, is taken.
When the wire has been quiet past 1 s and the mirror disagrees, the wire's frame is
taken once per wire frame, unless the wire's state ended by the mirror's clock and the mirror is
past it on its chain (`ComputeRecordLeaves`, `ComputeWireEnded`, `ComputeMsWalkedOn`), the walk the
server derived when it went quiet. A mirror may run up to `SNAP_MS_SLACK` (4) tics ahead, so one
that left that state as little before its end is past it too: set back, it made the effect it had
just made again.

At or above `fua_csnap_localanim`, the mirror takes the wire's sprite and frame verbatim, and its
state is resynced when it is promoted to an animating tier.

A record that says its actor ended ([ended.md](ended.md)) sets no state: at any tier `ghost_RunEnd`
runs the actor's last chain once, the way its server's went (`MirrorTakesTurn`), through the `Stop`
that would destroy the mirror (`MirrorOutlivesEnd`), both asked by `AActor::SetState`, and holds it
still, hidden once it is drawn there.

A walk stops in the last timed state of a chain that ends in `Stop`, the tic it was due kept on the
ring. `ms_RunLast` runs the frames after it as the actor's plain leave comes, after a record that
came with it (`ms_TakeLeftRecord`), at the angle its records tell for each tic (`ms_AngleAfter`) and
not the one it was drawn at last, before a leave is held or its id is another actor's, and none in a
map reset or below level 3, where the hidden legacy copy runs its own ([ended.md](ended.md)).
`fua_snap_debug_jumplog` logs each leave it looks at.

## A time freeze

The server tells which tics a time freezer held its actors on (`SNAPEV_FREEZE`), and everything a
client derives leaves those tics out, by server tic and not by when the record arrived:
- **The clock runs, the state doesn't.** A mirror's walk passes a frozen tic with its ring's clock
  and leaves its state and tics as they were (`ghost_AdvanceAnim`), so nothing is owed after the
  thaw (A14) and a later step still runs on its own tic. An exempt actor's walks on: one with
  `NOTIMEFREEZE`, or a player whose own or teammate's freezer it is (`ghost_ClassFreezeExempt`).
- **A wrong guess is put right at once.** The mirrors' clock may stand past the newest tic told,
  where a tic is guessed as the last one told. Once the server tells of it otherwise
  (`ghost_MendFreeze`), each mirror's frame gets back the frozen tics it ran, or loses those it
  skipped, by the tics it walked itself. Paid back by every mirror's later tics instead, one waiting
  on its last tic had acted before the payment, and acted again on its record after the thaw, and
  one a record had set since paid for a guess that wasn't its own.
- **The level pays later.** What ran on a wrong tic can't be taken back, so the level's own freeze
  skips or runs one tic more for each (`ComputeFreezeWalk`). A tic run into a freeze is owed until
  the thaw, however long that takes, as no tic of the freeze can pay for it; a skip too many is
  forgotten once 64 tics went by with it unpaid, as no tic pays for it before the next freeze.
- **A record's stay already counts them.** The tics a late record gives its state are those it had
  left plus its age, the frozen ones included, so a set counts frozen tics only past the capture
  that told it (`appearToldTics`), and the tic a told state ends moves back by those
  (`ghost_FrozenLeaves`).
- **The level's flag follows.** From level 2 `LEVEL2_FROZEN` is set each tic from the same answer, and
  `APowerTimeFreezer` leaves it alone (`ServerTellsFreeze`): its `InitEffect` sets it only on an
  even level tic, and its blink is `DoEffect`'s, which a remote player's hidden pawn never runs. Its
  masks, by which a player moves, and the music's pause stay its own, being sent reliably.
  Below level 2 the flag stays the powerups'. At level 2 it once did too, and every other player ran on
  their own screen through each blink, or through the whole freeze where it began on an odd level tic of theirs.
The netfreeze scenario judges the flag's runs, a ball in flight and the walk after the thaw.

## Mirror spawns

A client-side spawn (SXF_CLIENTSIDE, a +CLIENTSIDEONLY class) is never made by the server, so a
mirror runs the spawner actions of the states it enters, on the per-frame advance and on a record's
set. `AActor::SetState` asks `MirrorSpawnAction`, which allows a spawner state whose owner runs no
special expression, and the range checks a 3.3 client ran on its own copy, `A_CheckSightOrRange` and
`A_CheckRange` (`IsMirrorCheckState`), so an effect gated by one stops on a client no player is near
(the netrangegate scenario); each player is measured from `DrawnPlayerActor`, which from level 2 is a
remote player's mirror, the actor drawn, which its legacy pawn follows only once a tic. A check's
frame is an action frame, held until a snapshot confirms its tic and run once a server tic like a
spawner's, as its jump runs the target's spawners. `DoJump` asks `MirrorTakesJump` whether to follow
a mirror's jump: not to a chain that ends, where `SetState` would destroy it, the mirror holding its
frame there (tics -1) until the leave, as the advance holds a chain's end. For a spawner class each mirror keeps a ring of the states it entered
(`ComputeMsPush`, in `anim_compute`), which classifies a record's state change as a seed, a resync,
behind, undecidable or a jump. A resync's entry (`ComputeMsResyncAt`, read by its place with
`ComputeMsEntryAt`) must be made within the state's longest stay and 4 tics of the record's
server tic, and under a lap of the state's own loop (`ComputeMsSameRun`), by its default chain
(`ms_Lap`) or any jump its frames name (`ms_LapsWithin`), as a loop's earlier entry of it is another
visit. The tics a freezer held between the two are left out (`ComputeMsHeldBetween`), as a mirror
may walk into a state on a freeze's first tic that the server enters after it. How soon a state may
run again also counts a synced jump's targets (`ComputeMsFirstStay`).
Every verdict but a seed runs the new state's spawners on arrival,
and those of the states the record's age walks it into, with the mirror placed where it was then.
What any step spawns is owed the tics the mirrors' clock stands past the step's, up to 8
(`ComputeStepOwed`), and not the newest snapshot's, whose tic halts and leaps where datagrams are
lost or late, so an actor's effects would come out some tics older or younger than each other
(netlastframes at 5% loss); a mirror behind first enters the states it had yet to reach, by the
draws of each tic from its own state on where they come to the record's on its tic (`ms_DrawnWay`,
`ComputeWayOn`), as a loop's jump back to its first frame has a chain there too, which its server
didn't take (netlastdraws). Else it goes by the default chain or, where that never comes to the
record's, by the way the server's synced draws
lead there (`ms_RunBetween`, `ComputeMsPath`), each on its tics back from the record's
(`ms_ChainBack`, `ComputeEntryTicsBack`): a state its draw left at once takes none and goes on within its own set, so
what its draw led to isn't set a second time. A state that turns the actor after it spawned something
runs from the angle that leads to the one told for the end of its own tic (`ms_TurnToStart`,
`ms_AngleAfter`, `ComputeRunStart`), or from the last told while the wire told none since, as a
branch's event has no angle (`GhostAngleAt`, `ComputeRunFrom`), but not where the server's turns
can't be told: past a frame that names a jump,
which may have led the server's run another way, by a turn with a `random()` in it, or by one after
a user variable is set in the same run. Its spawns then all go by the wire's angle, right for those
after the last turn (netturnruns). A mirror runs a state's actions once for the server tic it
entered it on (`ComputeMsRunOnce`): a resync replays the ring from its entry
(`ComputeMsReplayFrom`), refusing the runs its entries made, and otherwise a run the ring made of
the state within `ComputeMsRunSlack` tics, under the state's own stay, is refused, counted as
`runs made already`. Either way a state is not run again at or before the newest server tic it
ran on while the ring holds it (`ComputeMsRanClock`), a sub-tic entry's place in that tic telling
two entries of one tic apart (`ComputeMsRanAtOrAfter`), so a stale record setting a loop's mirror
back a lap leaves the laps it ran. The state a record rests in is entered with no such place
(`ComputeMsEntryPlace`), as the record tells the entry's tic alone, so its set never runs again a lap
the mirror made part way into that tic. A ring starts over when its mirror goes unanimated for over
16 tics, and goes with its mirror; what it ran is kept (`ComputeMsKeepRuns`) and refused as the
ring's own is. But a client that itself stood still for them, no frame drawn between, keeps its
rings (`ComputeMsRingRestarts`), as its mirrors walk the whole gap in that frame: started over, one
took the frame's record as its first, and never made the effects it named a state past. That is for
up to 64 tics (`SNAP_STALL_MOST`), all a mirror ever walks in a frame, told by how far
the server got past the mirrors' clock, as the net layer runs at most 34 of the client's tics after
a freeze of any length. So long a walk goes round more states than a ring holds, and a run the server
told of by itself (ended.md) is kept before it is pushed out (`ComputeMsSpareTold`, `ComputeMsKeepRun`), or the walk
would make it again as it came to its tic.

A ring that started over takes its next record as a seed, which runs nothing it passed, as its
mirror may have missed anything before it. One that rests on the state its record still names missed
nothing (`ComputeMsRestartSeeds`): no record would come to end that till it died, and a barrel that
died in a freeze long after the join's own made none of its Death's later effects. Nor is a record a
seed that names a state entered since the ring started over (`ComputeMsRecordSeeded`), as the mirror
has walked with the server from there: one that came a tic before it got to an effect lost that.

A Death a detour runs leaves the walk's clock on its tic, or the same frame would walk it on by all
the tics since and make its last effects early, then again.

A loop may also close by a jump only the server judges, as an `A_JumpIfInventory` back to its own
label does. A mirror never takes that jump, so each pass reaches it as a record, a branch event
where the state is the same one, and these rules make each pass's effects:
- **Its lap counts.** A resync's entry must be under a lap of a loop closed by a jump too
  (`ms_LapsWithin`, asked only of an entry on another tic than the record's). An entry a record told
  (`toldEntry`) is exact, so its state's shortest stay counts, and one the mirror walked to takes
  the longest, as a random stay may put it off: the second pass of a loop with one may so be lost,
  where the mirror walked into the first. Its walk and the jump path's below time each state at the
  mirror's speeds, a fraction of a tic counting as timed (features/subtic). `ms_Lap` walks the default chain alone, and without this
  each pass within the state's stay and 4 tics of the last read as the last one again and ran
  nothing. Once a record is called an entry of its own, no resync, `ms_RunSlack` keeps the run-once slack under the
  lap too, for runs made before that pass or on its entry's tic alone (`passTic`): on one pass the
  full slack is what stops a second run where the mirror walked in early.
- **A capped age is the same pass.** A record's age stops at 127 tics, or lower to keep its tics
  under the sentinel (`AppearAgeSent`), so a short state a freezer or `A_SetTics` holds longer names
  a later entry in each record. Such a record is a resync of the pass the ring holds, or runs nothing
  where the ring has lost it (`ComputeAppearAgeHeld`). A state whose own stay reaches the cap is left
  out, as its next pass looks the same.
- **The frames no record shows run.** The server enters the frame naming the jump and leaves it on
  one tic, with the zero-tic frames before it and those leading the label. Before a jump's set,
  `ms_RunJumpPath` runs those (`ComputeMsWays`) on the record's entry tic, once as any other action
  (`ComputeMsRunOnce`), their frames' states never set, with the turns among them taken from the
  angle that leads to the wire's where there is one way only (`ms_RunPath`). The way starts at the state the ring left
  on that entry's tic (`ComputeMsRingPath`), not where the mirror stands: past a zero-tic jump it is
  in the next long frame already when the event comes. Where it left none then, as a client's clock
  can be a tic off, the one it left within 4 tics does, and where several did, as with two jumps to
  one label a tic apart (nettwojumpframes), only the frames all of them have are run. A frame the
  mirror ran since on its own walk is left out (`ComputeMsRanSince`), as it may reach a 1-tic jump
  frame a tic early, which no slack stops. A jump from elsewhere, such as a pain's, finds no way
  and runs none. Every frame on the way runs, a synced `A_Jump` drawing its call, but no jump one
  takes is followed (`MirrorRunsAlone`), the record's set being where the mirror goes. Where more
  than one way leads there, the head the record tells picks those that branched to it, then each
  `A_Jump`'s synced draw, told ahead (`JumpDrawTells`), and only the frames all that are left share
  are run. A jump naming no label, as `A_Chase` into Melee, has no path, so zero-tic frames leading
  that sequence still run on no mirror.
- **Frozen tics don't count.** A record's laps and that way are measured in the tics the actor ran
  (`ms_TicsApart`), or a pass a time freezer stops would read as another, and the way back be lost.
  A mirror still wakes a tic early or late, as its client guesses the freeze until told; late, the
  next record may set it past a 1-tic frame that never runs.
- **A rest lets go.** A mirror past the jump may rest in a final frame, where `ComputeTerminalHold`
  holds it against the same wire state. An event dated at or after the rest, or a lap past the
  mirror's own entry of that state, is a later pass and takes it back (`ComputeTerminalReentry`).
  The lap is asked as a 1-tic jump frame puts the rest a tic after the pass began, by the same test
  the record's verdict takes (`ms_AnotherPass`).

- **A pass's first frames may come unseen.** Where the server left them before the client's next
  fill, as with two tics read before one, the record names a later frame of the pass and no event
  tells the first (`GhostHeadEntry` tells a live actor's none). `ms_RunLoopPath` takes the labels
  the jump frames on the ring's way name (`ComputeMsLoopHeads`), and one whose default chain leads to
  the record's frame in 1 to `SNAP_MS_CATCHUP` tics (`ComputeMsLoopBegan`), entered as the ring left
  that jump frame (`ms_RunJumpPath`), began the pass: its frames up to the record's each run on
  their own tic, dated back by the durations between them (`ms_ChainBack`). A random stay between
  them dates nothing, so those stay lost.

- **Laps that come together all run.** Only a frame's newest event is applied, so a record can name
  a frame laps after the mirror's own. `ms_RunLaps` looks from the newest state the ring left, as
  the mirror may have walked on past the loop, for the timed states that lead to the record's on its
  tic, by the chain and the jumps their frames name (`ComputeMsLaps`, up to `SNAP_MS_CATCHUP` tics),
  and runs each lap's frames on their own tics. Where more than one way fits those tics, or a stay
  is random, it runs none, and all but the last lap are lost. All a record's walks share
  `SNAP_MS_WAY_STEPS`, as every jump looks for laps and a mod's frames can branch much. A mirror in
  the frame a Death's record names isn't set back to that Death's head (`ComputeMsChainTics`), which
  made the effects before the loop again each lap. A record of a lap the ring holds, by its tic
  (`ComputeMsEntryOn`), runs nothing.

netmirrorloops judges these, a lane for each place in the loop a spawner may stand, by the marks a
client makes for the server's passes, and counts the passes lost at 100 ms and at 5% loss. In its
snap3slow an inline client's frame outlasts a tic, so two server tics are read before one fill, and
snap3slowthreaded slows a threaded one the same way. Its
MAP02 stops every loop for 160 tics with a time freezer, past the age a record can tell.

netmirroronce judges a record landing on a spawning state, one landing past
a zero-tic one and a resync before one, each a lane whose tics the server sets with `A_SetTics`,
each round's marker spawning a step further out so a client's line names the rounds it missed or
doubled. Its loop lane, a 4-tic spawner looping onto itself, is judged by count, and alone
under holdback in snap3hold, where the server's entry for a loop back into it decides
whether a record setting its mirror runs the spawner again. There each client's rounds are read
from its draw log: none may run twice, and they must number the server's once the rounds B.45
excuses are set aside, those from a lap-late exit record's dated entry to its newest, which the
result line names.
A record reads a ring as seeded only
where a gap re-seeded it since the state's entry or on the tic it was seeded
(`ComputeMsRecordSeeded`), so a fresh ring
whose mirror has animated since an earlier tic judges its first record: a missile flying one
looping state, as stock's Rocket does, takes its Death as a jump. A projectile class's jump to a
state that a death entry's zero-tic chain lands on runs from that entry (`ComputeMsEntryStep`,
`ComputeMsDeathEntry`): the entry the server took where the wire's misc bits 13-14 name one
(`ghost_TakeDeathEntry`, `ComputeDeathEntry` on the server) and its chain lands there, else Death,
then Death.Extreme and Crash, which an actor hit may take, so the
spawners of the zero-tic states before the named state run as the server's did. A record
naming a state the mirror's run can't reach, as a missile's Death after a hit, holds back the
spawners of the advance before it
(`ComputeMsAdvanceSpawns`, each reach widened by the advance's tics in `ComputeMsEarlyBudget`),
counted as `after a jump` beside the early test's runs and time. The early test reads a ring as
seeded only when a gap re-seeded it (`ComputeMsEarlySeeded`): a new ring's seed is its start. It is
still empty on a new mirror's first frames, made on a frame that owes no tics, so a missile that
hits before the mirror's next frame is tested from its spawn state alone. A missile flying one
looping state never leaves it, as no record changes its state before Death. A missile action that
would spawn on the server but lacks what it aims at on the mirror is counted on the
`[snap] missile target` line (`MissileNeedsAim`): no target, or `never held` for a master, tracer
or friend player, which the snapshot doesn't carry for a missile nothing can stop at. A moving
missile with no target aims back along its velocity instead: `ZX_SpawnProjectile` in
`thingdef_codeptr.cpp` asks `MirrorTrailAim` for a hidden point there (`ComputeTrailFallback`),
counted as `fell back`. It asks through `MirrorAimRef`, which also turns a mirror's aim at a player
to where this client draws the player (`DrawnPlayerActor`), as a monster's target is the pawn.

A mirror whose class has a synced draw (`ClassMirrorRuns`) runs a frame of `A_Jump`, or a block
of it and calls a mirror runs, on its per-frame advance and draws as the server did
(`JumpDrawScope`, in [capture.md](capture.md)): `MirrorDrawTic` names the step's server tic
from the mirror's own animation, the tic the server entered the state a record last set (its
appearance's frame less one, as a frame is stamped past the tic it ran) plus the tics the mirror has
walked since, so a step its animation reaches a tic early or late locally still draws the server's
tic. A new ring starts from the newest frame's tic; a re-seed after a gap keeps counting, as its
animation paused with it. A jump there runs only what `MirrorSpawnAction` allows, and the
state it lands on joins the ring, so the record naming it resyncs rather than jumping again; the
early test reaches what such a frame may jump to, reading each frame's targets once a test. A
record's set runs its state's action on the
tic the server entered it (`ms_SetAtEntry`), so an `A_Tracer` or a synced `A_Jump` there takes the
server's tic as a step's does.
A named record the mirror isn't in first walks it to the tic before the record's entry, up to
16 tics its clamp left it short (`ComputeMsCatchUpTics`), each step on its own tic, and a mirror
then held before a step on the entry tic, whose chain (`ms_LandsOn`) or synced draw
(`ms_DrawLands`) lands on the record's, takes that step there whatever its frame's tics left
(`ComputeMsDrawsHeld`): the server's hash picks the branch, its zero-tic frames run, and
where it lands on the record's state the set is left out, logged `walked`. A record on a
death's chain the mirror isn't on walks it held past the chain's head, as the frame's advance
is (`ComputeMsWalkConfirmed`), so no flight step runs past the head the jump then sets (c44d13).
A record's entry
is the server's own, its APPEAR carrying how late it is (v42, [format.md](format.md)), and
the early test's hold takes only steps past the tic that entry confirms
(`ComputeMsStepHeld`), as the server ran every step to it, so a first draw on that tic
runs. A jump to a later state of a death's chain is set at the chain's head, the told
entry, Death, Death.Extreme or Crash (`ms_ChainHead`), on the tic the server entered it
(`ComputeMsChainTics`, `ComputeMsDepartureTic`), and walked through the chain so each
state's actions run at its tic. That tic is no earlier than the newest record that showed the
actor off the chain (`GhostStateHistory`, `ComputeMsElsewhereTic`), each sample's own record's
state, as a branch event writes the newest sample's in place (c44d13b), the head's stay cut to fit
as `P_ExplodeMissile` cuts the server's (`ComputeMsDepartureCut`), or
where the wire told the head and its tic (`GhostHeadEntry`), the head first among the candidates
and its tic the floor (`ComputeMsToldFloor`, c44d15), and
the early test's hold stops there too. With no head found, `ms_RunBetween` enters the default
chain's states as before. A new mirror's first record runs its state where the server entered it
within 4 tics, not where the spawn's zero-tic chain lands (`ComputeMsSeedRuns`), as a tracer
seen first in its second frame takes that frame's gate. A record read as seeded that names its
death chain, which the mirror isn't in yet, entered within those 4 tics, or 35 for a mirror not new
or a Death that can't have run here yet (`ComputeMsBeganHere`), is a jump
(`ComputeMsSeedDies`, `ms_DeathChainEntry`): a rocket that dies on its first tic, or reaches a ring
re-seeded by a gap, runs its Death from the entry through the ring, as a hit seen later does
(netdeathspawn's spawnhit lane). A monster's seed into its death enters at the head the wire told
for its corpse, from v47 on the death's own tic too (`HeadAgeTics`), so one killed before the
client acknowledged its enter, which no detour event reaches, runs its Death's zero-tic states as
one the client holds does by its detour (netseeddeath's seed lane, B.50, its seen lane the
guard). A new mirror first replays the tics
its actor lived before its frame's, from the enter's spawn age (v42) and up to 16, or 35 for a
missile run through lag,
(`ComputeMsSpawnReplay`), from its spawn state on the mirror clock, logged `spawn replay`, its
first step on the spawn's tic, as the server's fresh thinker ticks on it, which leaves a zero-tic
spawn state too (`ComputeMsReplayTics`), and its spawn state's
stay less +RANDOMIZE's cut of up to 3, as its enter told it (`GhostSpawnCut`), and where that told none
the longest whose walk enters the seed record's state on its entry (`ms_SpawnStay`,
`ComputeMsSpawnStay`, c44d14).
Every step a mirror runs, a spawn replay's, a walk's or a catch-up's, out of its own frame or in
it, runs its actions where its recorded path had it on that tic (`GhostPathAt`, c44d16): between
the records about the tic, past the newest along its velocity, and before the oldest, a new
mirror's seed, back along that one's; a missile's from its Death on where that has it.
Placed there, it isn't also moved back by its owed tics; both moves put a spawn replay's early smoke
behind its spawn spot (c44h). A record's set and `ms_RunBetween` place it there too (`MsSetPlace`),
all but a missile in flight (`ComputeMsSetOnPath`), which they still move back along its speed: a
missile after a burst can be drawn tics short of its hit when the record of its Death is set, and
a climbing actor moved back by its owed tics had its first effect a tic too low. A mirror whose
places aren't known, not a missile or one standing still, replays nothing (`ComputeMsReplayPlaced`),
as every step would spawn at one spot (c44d12). One whose first record is still its spawn state's
walks from when that was told instead, up to 16 tics (`ComputeMsFirstLate`, logged `first late`),
each step on its tic and in its place: nothing else sets it, and the server tells none of the states
that follow, so it would draw its jumps late to its end.

A fast projectile's trail comes from its native `Tick`, not a state, so a mirror, which never
ticks, runs its class's own `Effect` instead, along each tic's drawn advance (`ghost_DeriveTrail`,
where `GhostFrame` ends the slide at a new tic). The spawns go stock's eighth of the xy velocity
apart, a carry holding the distance past the last from one advance to the next (`ComputeTrailStep`,
`ComputeTrailPoints`), with the mirror stood at each point and put back after. Only a mirror still
a missile makes them, alone at its id or beside a hidden copy, which doesn't tick: one that still
did, moving on a tic from where its mirror stood, left the trail up to a tic past the wall the
missile hit (netfasttrail). The first advance starts where a copy shown until then had come to, or
where the missile was spawned, the copy's place or, at level 3, back along its recorded path by its
spawn age (`ghost_SeedTrail`), as the mirror is first drawn some tics on, but one of a told flight
at its muzzle (below). An advance longer than the
elapsed tics' travel and one tic more is a correction, which makes none, but for one straight on
along the velocity (`ComputeTrailStraightOn`), up to 16 tics': a far mirror's, moved one frame in
eight, or one after a late frame. An id's trail goes with its mirror
(`ms_Forget`), so a mirror later made at the id starts its own.

A player's speed trail comes from `APowerSpeed::DoEffect`, which a hidden pawn's `Tick` never
reaches, so the pawn's mirror leaves it (`ghost_DeriveSpeedTrail`): each even level tic it moved in,
where the pawn holds a speed powerup that draws one and goes fast enough by its ghost's velocity,
through the same `APowerSpeed::SpawnTrail`, with the mirror's place and look (netspeedtrail), but
not behind one drawn faint or not at all, whom it would give away. A watched player's pawn has no
mirror and leaves its own.

A rocket's or grenade's smoke comes from `AActor::Tick`, and a server makes none
(`MakesSmokeTrails`), so each client makes its own:
- **What smokes:** a mirror whose effects, the record's byte, carry `FX_ROCKET` or `FX_GRENADE`,
  spawning `RocketSmokeTrail` or `GrenadeSmokeTrail` through the class's replacement at stock's
  cadence, every 4 tics or 8, over the same drawn advance (`ghost_DeriveSmoke`,
  `ComputeSmokePeriod`, `ComputeSmokeTics`). A fast projectile makes none, as its `Tick` never
  reaches `AActor::Tick`'s.
- **Where:** where stock puts it from the tic's start and velocity, each that tic's share of the
  advance (`ComputeRocketSmokeAt`, `ComputeGrenadeSmokeAt`). Stock's own draws, a puff's lifetime
  and a grenade puff's offset, come from a hash of the id and tic (`ComputeSmokeJitter`), so every
  client makes the same puffs; the spawn still takes `Spawn`'s float-bob draw. It's hidden unless
  this client's `cl_rockettrails` has bit 2, as stock's is.
- **When:** wherever stock's `Tick` reaches its smoke (`ComputeSmokes`), standing or flying: not for
  a `NOINTERACTION` actor or an unmorphed body, nor while this client's level is frozen, unless
  `NOTIMEFREEZE`; at level 3 that is by the server's tics (A time freeze, below). The flags are
  the server's as the client knows them (`ghost_SmokeFlags`): the hidden copy's below level 3, else
  the class's with the wire's changes (`ComputeFlagServerWord`), `NOINTERACTION`'s too, though every
  mirror has it forced.
- **Alone:** only a mirror with no legacy copy, or a hidden one, which doesn't tick, so below
  level 3 too. A copy that ticks makes its own.
- **Corrections:** an advance the fast trail's bound calls a correction (`ComputeTrailCorrection`)
  runs the count but places no puff, as does a tic spent waiting at the path's stop
  (`ComputeTicsFlown`), where the server's missile is gone. The count starts at the mirror's first
  drawn tic, and is kept in the trail's entry, going with it.
- **Particle trails,** bit 1, need nothing here: `RegisterMirrorEffects` puts each mirror carrying
  effects into `P_RunEffects`.

## Missiles run through lag

A missile its server ran through its shooter's lag ([missilerun.md](missilerun.md)) has flown some
way by its enter, which tells its flight from the muzzle (`TakeGhostFlight`). Its new mirror is
drawn from there (`ghost_FlightStart`):
- **The slide.** The first frame draws it at the muzzle, and what is left of the distance to its own
  path halves each tic, none left under half a unit (`ComputeFlightSlide`, `ghost_FlightSlide`).
- **The hit.** One that died before its enter is drawn in flight from the muzzle to the hit over a
  tic, its record's death held till then, so its explosion comes a tic after its first frame.
- **Its spawn states' marks** run each where the way from the muzzle had it on that tic
  (`ComputeFlightAt`, `ghost_FlightReplay`), as new as the mirror; a hit's up to the tic before it, with a
  `NoDelay` first frame's own, which the lead-in finds no way to its record from. The server tells
  only those of its last tic (`snap_LeaveFlight`). A ring dates that frame's run by its spawn, less what
  a random start cut (`ComputeMsFirstEntry`), so its first lap isn't taken for it.
- **Its trail and smoke** start at the muzzle: a sliding advance counts as the tics its length takes
  (`ComputeFlightSmokeTics`, up to `SNAP_FLIGHT_TICS`), so it is no correction, and a fast
  projectile's trail has no gap from the muzzle on.

Any fast projectile's trail also covers the tic it hit in, up to the hit.

## Cosmetic events

`CosmeticEvents` reads one `SVC2_SNAPCOSMETIC` whole and, on the joined map, makes each event, but
for blood and puffs this client's options draw as particles (`CLIENT_DrawnAsParticles`): a
copy of a routed spawn with its position, velocity and extras, flagged `NETFL_CLIENTSIDEONLY` unless
plain, and set to its state with or without the action; or blood and splatter through `P_SpawnBlood`
and the splatter functions, from the originator's real actor or mirror. Each copy is owed its age:
`CosmeticFirstTick`, before its first `Tick`, runs it forward that many tics with `g_bSnapCatchUp`
set, and what it spawns meanwhile is owed the rest (`CosmeticSpawn`). In a catch-up an actor starts
each `CHAN_AUTO` sound once (`CatchUpHoldsSound`, declared in `capture.h`). `CosmeticForget` drops a
destroyed actor's debt.

## Property sets

The property sink takes a `SNAPEV_PROPS` payload and keeps it by NetID, so a set survives the frames
between its arrival and the mirror's creation; the frame then writes scale, roll, the material,
its uniforms, its args, its stencil colour and its gravity onto the mirror, so a client script reads
the server's args, the sprite offset, view angles and sprite angles, and a non-player's designated
team and friend player, which the projectile stop's ally test reads; a missile nothing can stop at
isn't sent them, as every player's missile has a friend player. A told species replaces the
mirror's, and a set without one gives it back to its class, which `GetSpecies` reads.
Told attached lights replace the mirror's list through the listener features/attach-light
installs (`SetMirrorLights`), which attaches them again only where the list moved, and a set
without them leaves it none. Told ThruBits groups and a told name tag replace the mirror's, a
tag of no text clearing it, and a set without them gives the class's back; the tag is set only
where its text moved, as each `SetTag` allocates. Told members (`SNAP_PROPS4_MEMBERS`: speed,
friction, the step and drop-off heights, special and reaction time) replace the mirror's, and a
member never told keeps the mirror's own, as a legacy client's copy did. Told user-variable words
(`SNAP_PROPS4_USERWORDS`) are kept by NetID with the tic before their snapshot's, the last whose
actions they hold ([entities.md](entities.md) passes over a set older than that), and written by index where
`UserVarWords` places the mirror's class's, each word a set leaves out back at the class's. Such a
mirror runs its own setters (`MirrorRunsSetter`), so a reader the props haven't reached reads its
write, and the told set then checks them by the rule in `uvreapply_compute`: the runs logged by
game tic (`ComputeUvLogAdd`, emptied by `ComputeUvLogClear` for a new mirror), the set held until
the mirror's actions have run through its tic (`ComputeUvHolds`) and put on before an action past
that tic runs or as an advance starts at or past it, its replay of the runs later than its tic
(`ComputeUvReplay`), and a setter skipped at or before it (`ComputeUvRuns`). Told timing values
(features/subtic) are kept by NetID as their bytes and put on the mirror as its own speeds and
minimums, which no client refusal holds back, a set without them clearing them; a player's go on
its pawn too, which has no mirror on its own client, and each held weapon a set names takes its
own, one a list without MORE leaves out losing them. Per phase (`SetServerTiming`,
`ComputeTakeTold`): a phase a script set is always taken, one a frame set is taken unless the
client's own frame set it last, and a phase the set no longer names goes back to neutral only if
it was told; the player's kept values go on again whenever its pawn or held weapons change
(`ghost_RetakePlayerTiming`). Whether a chain dead-ends is asked
by the exact times one `SetState` passes, from the mirror's carry, or from none for a state its
record rests in (`ghost_StateChainDeadEnds`, `ComputeDeadEnds` in [ended.md](ended.md)), and a mirror's walks time its states at its speeds (`ActorStateRaw`
in `MsReachOps`, `ms_Lap`, `ms_RunBetween`). A record's told phase and carry
(`SNAPGRP_SUBTIC`) go on the mirror where a set enters the record's state, before the aging walks on
from them, and on a mirror that agreed with the record on its state only where its own carry rounds
off the told one and it is in the record's own pass of a loop (`ms_OnOtherPass`), as tics that come
together leave it a lap behind for a moment, with the carry of that lap; a record telling none leaves
no carry. A told marine sprite
(`SNAP_PROPS4_MARINE`) is kept by NetID and drawn over the spawn sprite each frame, as
`AScriptedMarine::Tick` does. A told exact alpha is kept by
NetID too, and drawn while the render word's 63rd is the one it rounds to, the 63rd itself
otherwise ([Told looks](#told-looks)); a told copied sprite is kept likewise, drawn over the state's
while the pose is in the qstate it names, and before the recorder reads what the mirror draws. A
player's kept look (`SNAP_STATE_KEPT`) is drawn while the wire's state and the mirror's own both keep
the picture they find (`StateKeeps`, by `ComputeLookKeeps`, and `ComputeShownLook`); a wire state that keeps its picture is
otherwise taken to show what the mirror shows, not the frame its state is written with. Another actor's
is put on in the wire's state, unless told `SNAP_STATE_KEPT_BARE` in one of its class's spawn sprite too
(`SkinKept`, by `ComputeSkinKept`),
or as it is first told, by the states between (`ghost_StepLook`), and the mirror's walk goes on in it as
the server's does, past no state with another sprite. One told no more is off before the walk goes on, and
where word of that came late, off the states walked through since (`ghost_NoteWorn`, `ghost_TakeOff`).
One never copied onto is told so once it has rested
a second in a look a new mirror wouldn't have (`ComputeKeptRest`). A copy or
a held actor's pose in another frame than the state's is told exactly instead (`ComputeLookKept`), and the
kept look is worn again after it.

A set writes onto a standing mirror only the fields it moved from the set kept before it
(`PropsMoved`), the user-variable words aside, so a client script's own scale, stencil or
gravity holds until the server's value moves, as on a legacy client's copy, which the server
tells only on change. A new or remade mirror takes every field, and a round reset's redress
(`ghost_RedressMirrors`) only the material and uniforms it let go.
`PropsKept` is how many sets this client holds and `PropsStats` where they went -- onto a
mirror, or held for one that does not exist yet. `LevelUnloaded` and `GhostClearAll` clear them
with the mirrors, since the next map reissues the ids.

## Told looks

A mirror's translation, alpha and render style are the pose's render word and the told exact
alpha, and each is written only where the value moved from what that mirror last took
(`ghost_TakeLooks`, `ComputeToldRender` in `toldrender_compute`), or onto a new or remade
mirror. A client script's own write, such as a `CLIENTSIDE` script's `APROP_Alpha` on an
`Alpha 0` actor, holds until the server's value moves, as legacy's `SetThingProperty` paths
send these only on change. The pose takes its word from the newest record, so an animation
resync or lap-back moves none of them. An alpha told under `+INTERPOLATEALPHA` is owed until
the tic that holds it (`ComputeToldAlphaPaid`), so the blend runs only on a told change. A mirror
already shown shows its looks a tic behind ([Blended looks](#blended-looks)), so its told alpha is
paid at the tic its looks reach a moved one, a tic later than before, and a held fade's frames are
paid as before.

**A client script's write to another player** goes on their pawn, which a TID finds and nobody
draws. Where ACS writes an alpha, render style, scale, stencil colour or translation there
(`NoteScriptLook`), it is kept by player and put on their mirror after the told looks, on one made
again too: each until what the server tells of it moves (`ComputeOwnLooksLeft`), as on legacy, and
all until the pawn is replaced (`ForgetScriptLooks`), when the mirror takes the told looks again
(netplayerlooks). A powerup writes the pawn's look too, so the values are never compared.

**A client script's write to anything else** goes to its mirror at level 3 and to the hidden copy
below it, and `NoteScriptLook` puts it on the mirror drawn alike. Its move or turn
(ACS's SetActorPosition, SetActorAngle, SetActorPitch) is kept by `NoteOwnPose` beside the server's
word at that moment, as sampled and before any smoothing, and holds on the mirror and the copy
behind it, each axis and each angle until the server's own of it moves (`ComputeOwnPoseLeft`). So
does the turn `A_FaceConsolePlayer` makes: a mirror runs it, each client toward its own player, and
the server's turn toward the first one is told to nobody (`NoteUntoldTurn`), as stock never sent it
(netclientown).

**The body a player leaves** goes by a new id from their respawn on, so by a new mirror, and no
`player_t` says how it looks. It keeps the skin its own copy died in (`NoteBodyLeft`), drawn while
its states show the class's spawn sprite, as `SetState` leaves a playerless body's; the colours of
its copy's slot, since each machine counts the slots (`TRANSLATION_PlayerCorpses`) for itself
(`ghost_OwnTranslation`), and one put away already takes its new id all the same (`TakeBackBody`); and, where its last state keeps the picture it finds, the picture the
server has of it ([capture.md](capture.md), `StateKeeps`). netbodyleft and netplayerseen judge it.

A pulse's or stealth fade's anchor comes in the FADE group (`GhostFade`), not a property set. While
one is held, each frame draws `ComputeFadeAt` from it in place of the render word's alpha, at the
tic the mirror's animation is at (`ComputeFadeElapsed`, the mirror clock less the tics its animation
is held behind), so alpha and frame agree. The fade's floor is the mirror's class's `StealthAlpha`.
A record dropping the anchor gives the render word back. While an anchor is held the fade is the
server's own motion, so `ghost_TakeLooks` writes it every frame, over a client script's alpha, as a
legacy client's own `Tick` stepped it; the frame its anchor drops writes the told alpha back.

## Blended looks

A mirror never ticks, so nothing keeps the tic's starts the renderer blends a flagged sprite from
(`+INTERPOLATEANGLES`, `+INTERPOLATESCALE`, `+INTERPOLATEALPHA`). `GhostFrame` keeps them instead:
- **At each frame's end,** after placement and alpha, `ghost_KeepShown` records what each flagged
  mirror was shown with: its angle, pitch, roll, scale and alpha (`GhostShown`, by id).
- **At a new tic,** `ghost_StartShownTic` makes those the tic's starts: `PrevAngle`, `PrevRoll`,
  and the ext block's pitch, scale and alpha. The block is stamped with the tic just ended, since
  `GhostFrame` runs after the ticker has moved `level.maptime` on. The placement then leaves
  `PrevAngle` alone for the tic (`ghost_YawStartHeld`).
- **The props' roll and scale are held.** A props set lands on any frame's packet read, not once a
  tic, while the pose is sampled at the tic's end. So a flagged mirror already shown keeps the told
  roll (under `+INTERPOLATEANGLES`) and scale (under `+INTERPOLATESCALE`) in its told looks, dated
  by the newest snapshot's tic, and they become current at the new tic whose looks reach that tic,
  after the starts are taken. A new, remade or unflagged mirror
  takes them at once, and sets `PrevRoll` with its roll, as stock's `SetThingSpriteOrientation`
  does. A held value whose flag a set turns off is taken at once.
- **So are the records' angle, pitch and alpha.** A record lands on any frame's packet read too,
  and arrival jitter brings none in one tic and two the next. So at each new tic a flagged mirror
  already shown takes the records its history holds into its told looks (`ghost_SyncLooks`,
  `GhostLooksHistory`): each one's angle and pitch, and its alpha where that moved. Its tic's first
  frame takes angle and pitch under `+INTERPOLATEANGLES`, and alpha under `+INTERPOLATEALPHA`, as
  told by the tic its looks show (`ghost_PickLooks`, `ghost_TicLooks`), and holds them for the
  tic; a held fade's alpha stays on the mirror clock. Unflagged mirrors, and every position, take
  each record as it comes.
- **The tic its looks show** steps on from the last by the client tics since its last start, more
  than one where a frame ran several, while that stays within a band about the clock model's tic
  at the tic's end, less one and three of the model's mean residuals (`ComputeLooksTic`,
  `ClockFitTicAt`). So a record late by about its arrivals' spread is in by then, and the fit's own
  wobble neither holds nor doubles one. The band reaches half a tic ahead of that target and 3
  behind it (`SNAP_LOOKS_AHEAD`, `SNAP_LOOKS_BEHIND`): past it the tic holds or catches up, and a
  catch-up skips tics a client never shows, so it waits longer. The model counts once it is
  trusted: a ready one may still hold a map load's burst, whose tic and spread swing by tens of
  tics. Until then the band is about the newest record's tic less 1.5, near a LAN's trusted
  target, so the tic trust arrives steps on. It never goes back, and stays within the 8 tics a
  mirror's told looks keep (`ComputeLooksTell`, `ComputeLooksPick` in `toldrender_compute`). Under
  `fua_snap_debug_jumplog` a tic that doesn't step on by the client tics since logs, and so does
  the model's trust as it changes (the module README's Dev tools lists the lines).
- **An entry goes with its mirror** (`ms_Forget`), and every entry at `LevelUnloaded` and
  `GhostClearAll`.

Each tic then starts where the last one ended and shows the next told tic, however its records
arrived. A record later than its band allows still holds the looks a tic and then covers two
steps, as
[error smoothing](design.md#error-smoothing) does for position. The bridge's
`world.actors` reads the starts as `from` (`ShownStartsOf`, in features/decorate-uzdoom).

## Point sounds

A snapshot point sound for an id with no mirror yet is kept by NetID and point (`PointSoundPending`)
when it started, at most 1024. After each frame's mirrors exist, `S_AttachPointSound` moves it onto
the mirror; it is dropped when it ends, left at its point when the mirror's channel is busy, and
cleared at a level change. Whether `S_Sound` started the sound is read from `S_SoundStarts`' count
across the call, since a refusal can leave an older copy at the same point and a replacement can
reuse a stopped copy's channel, so neither a search nor a pointer can tell.

## Psprites

A remote player's weapon goes here by its psprite records, one for every state the server's
entered, and runs each state's actions once, as the server did ([design.md](design.md)).
`P_MovePsprites` makes both calls, around the layers' own step:
- `TakeToldButtons` sets the player's two attack buttons to the newest record's, every tic, since a
  frozen player's think clears its command; a played one's, to the newest played's. A weapon or
  flash layer is held for the step unless it loops on its own state (`ComputePsprLoops`) or is on a
  raise no record has met yet (`ComputePsprWaits`). Tics the player didn't think in move its dates
  on (`ComputePsprStood`).
- `SettlePsprites` takes the records that arrived since the last think, in order
  (`ghost_TakePSprite`, at most 40). One captured before the newest already told, its frame come
  late, is dropped: its button may be let go. One that includes a jump still on its way waits for
  it, with those after it, for at most 35 thinks. A played player's go no further than the tic
  they are played at.
`RecordsFire` keeps `P_MovePsprites` from firing such a weapon out of Ready on the button alone,
and `RaiseWaits` holds its `A_Raise` at the top until a settled record has the weapon up
(`ComputeRaiseWaits`), the state it raises by given a tic where it has none.
A rail's command names no weapon, so `ShotWeaponClass` gives its sound and decal the newest
record's, whose layer may not be up here yet, or, where that one is idle and was in hand before a
switch told since, the switch's (`ComputeShotIsTold`), as a rail comes before its own tic's record
(netrailswitch).
`ForgetPlayerWeapon` drops a leaving player's records and buttons, or the slot's next player would
fire on them until told otherwise.

None touches the local player's layers, which are predicted. A record resolves its states against
its weapon's class, blanks both layers for weapon class 0, and leaves a layer alone when its state
cannot be resolved.

`OnWeaponJump` keeps a told jump (at most 64) until a record includes its number, and drops one a
settled record included already. Where no records of that player's come, the player this client
predicts among them, it takes the jump at once, as the legacy command did.

`ghost_SettleLayers` carries the weapon's layer to its record:
- First through the tics before it whose frames, or part of them, are missing (`ghost_PsprAdvance`,
  `HeardGameTic`), but for the newest while more of it may come (`EndedGameTic`): a state that ran
  out in one is stepped on with the last told buttons, as the server's was. The records settled, the
  same goes up to the newest frame. Where the server stood still that step is a tic early, and a
  record on the state it left is let go.
- Then through the jumps the record includes (`ghost_PsprJumps`), each by going on to the state that
  jumped as to a record's: `P_SetPsprite` asks `TakeToldJump` after each action, and the jump is
  taken there. A state a missing frame's step ran already, or one in a loop the layer runs by
  itself, isn't run again, nor one the layer can't be brought to: the jump is taken straight away.
- **The same state**: told by both records' counts, a step for each entry missed
  (`ComputeEntriesMissed`); with a count missing, once round where the state now runs out half a
  stay or more later than known (`ComputePsprReentered`); else a button changed. A step that comes
  to Ready with a button held fires, as the server's tic did (`ghost_PsprRound`). None where a jump
  brought the layer here, which ran it.
- **Another**: `ghost_PsprFollow` steps there through `P_SetPsprite` along the default chain, no
  button held (`ghost_PsprCatchUp`), where `ComputePsprReach` finds it within `SNAP_PSPR_MAXAGE`
  tics and one; else one step with the record's buttons, which takes a refire or an action's own
  jump; else, a raise still going on here, from Ready (below); else from a weapon label
  (`ghost_PsprEntry`: Fire, AltFire, Hold, AltHold, Flash,
  AltFlash, Reload, Zoom, User1-4, Select, Deselect, Ready) whose zero-tic chain lands there. One
  of the first four is a shot, which `ghost_PsprFire` runs as `P_FireWeapon` would; for any other,
  `ghost_PsprWalk` runs the entry's spawners alone. No label landing there and a button held in
  Ready, Fire itself is run, whose first frames may jump.
- **A state no step led to** is still the layer's, with the picture and place it gives
  (`P_SetPspriteLook`), at rest where it runs `A_WeaponReady`: past a jump by an item this client
  isn't told of, as a joiner isn't of a plain token, the layer kept the picture it had
  (netweaponlook).

A joiner, told only that a player's weapon came up, raises it from Select itself, as on legacy, so
the first records find it mid-raise. `P_BringUpWeapon` notes the raise (`NoteWeaponRaise`) and
`P_SetPsprite` its end, the first time the weapon enters Ready (`NoteWeaponState`). A record past
the raise before that end (`ComputePsprRaised`) puts the layer at the top and runs Ready as
`A_Raise` would, every action once and its own jumps with them, to its first timed state. The layer
then takes the record's state, with nothing run between, but for a shot, which runs after
the entry. Past the raise is a state on Ready's
default chain, or one off it, as a jump in Ready's head leaves, that is no shot's, not on Select's
chain, and whose own chain comes to no `A_Raise`, `A_Lower` (`IsWeaponMoveState`) or Ready: a Select
that jumps leaves a state like that too, and its raise is still to run Ready. A record of a weapon
this client doesn't hold up yet runs none of Ready's entry (`ComputePsprEntryRuns`): the raise that
follows runs it. Where that weapon is the one a switch told of (`ghost_PsprPends`), with the last
still lowering here, the record brings it up first (`ComputePsprBringsUp`), as the server's lowering
is over: set on the layer alone, its state replaced the lowering, and the next `A_Raise` put the last
weapon away and raised the new one all over again (netweaponswitch). Only one of the newest records in
a row with that weapon does (`toldClass`, `classTic`): on a switch away and straight back, an older one
is from before it was put away, and would raise it early.

The flash layer follows its records and takes its jumps the same way, after the weapon's, whose own
actions set it. One a record says is over runs on to its end first, where its tics had run out.
`ghost_PsprSpawn` runs a state's action only where `IsSpawnerState` holds and no special
expression is owned, the pawn acting and the layer's owner owning it, as `P_SetPsprite` would.

A remote player's weapon sounds don't double: the server sends none of `A_PlayWeaponSound`'s, which
each client's own run of the weapon plays, and the actions whose sounds it does send
(`A_PlaySound`, `A_FireBullets`) play none on a client for another player.

## Reading the report

Each `[snap]` line names its interval: a population (the tiers, solid mirrors) is a per-frame mean,
an event a window total.
- The animation census prints each tier's percentage beside its count, since raising
  `fua_csnap_localanim` grows the sample set; a count of 0 means the tier is not animating. Its
  by-state twin compares state identity rather than the drawn frame, which monsters share across
  states, so the gap between the two is the measure.
- The control split puts the ids the server never suppresses (`format.h`) in a column of their own.
  With suppression off both columns are one population and must read equal, which checks the
  instrument; with it on, a gap means suppression's drops are selection, a match that they are
  damage.
- `bystate by gap` buckets the mirror against the wire's state by the server tics since the entity's
  previous appearance record. Read it with suppression off: the long buckets are the entities the
  scheduler starved, which suppression would make typical.
- The loop census (`fua_csnap_loopcensus`) runs in server tics, so delivery delay does not enter it.
  Read it by gap bucket: the aggregate, printed last, is dominated by well-served entities a loop
  hint would leave alone.
- The jump log tells starvation from delivery: a jump after a 60 ms gap is not starvation, one after
  2 s is nothing else, and `recs` above 1 with a large jump is a burst drawn at once. `pos` counts
  the records carrying position, so a stationary entity has `recs` and no `pos`.
- If the frame rate slides while the near and mid counts climb, the render set is the cost; if they
  are flat, it is elsewhere, and the frame phases (sim, render, the ghost frame) say where.
- `[snap] netid` counts the net ids a standing mirror may answer: the activator of a CLIENTSIDE
  script the server runs, `SetActivatorByNetID`, a monster's `WeaponRailgun`, a player's
  `SetPlayerCamera`, a player's attacker in `DamagePlayer`, `DamagePlayerWithType` and
  `KillPlayer`, the centre `client_EarthQuake` finds and the camera `client_SetCameraToTexture`
  finds, to a mirror, legacy, and lost by the sound line's three causes.
  Below level 3 every resolved one reads legacy.
- `[snap] early calls` counts the calls that waited for their actor's mirror, a script's activator,
  a camera, a quake's centre or a camera texture's camera: queued, still waiting, found (the
  longest wait in tics and stream frames), left, expired, refused at the cap, dropped at a map
  change, hidden by a script (dropped at once, as no mirror will come) and superseded by a later
  call of their key, and the remade mirrors whose old actor held an ACS handle.
- `[snap] shots` follows this client's own hitscans: its traces, those that hit an actor and a
  mirror, the puffs it predicted on an actor (`cl_clientsidepuffs`) and on a mirror, the server's
  puffs: a puff, cosmetic copy or new mirror of a kept predicted puff's class within its window
  (`ComputeShotPuffCandidate`), and the doubles: a server puff landing within 8 units across and
  16 up or down of a predicted one, at most 70 tics later, each predicted puff paired once, oldest
  first (`ComputeShotPuffPair`). A plain puff never doubles, since the server skips its shooter;
  one with a hit or attack sound does, since the server gives it a net id for every client: below
  level 3 as `SpawnPuff`, and at level 3, where that command is suppressed, as the snapshot's
  mirror of the puff (`ghost_CreateMirror`).
- The ghostframe line's `relink` adds the relinks' time a fill, taken in a diagnostics build only
  (`untimed` otherwise), `linked`, the mirrors in the blockmap, and `box floors`, the box scans a
  fill, inside that time; the collide line names the link rule (`class` or `band`) and counts link
  changes, the read-back an A/B of the two wants.
- `fua_csnap_ghostinfo`'s `age` is milliseconds since the newest state arrived: small means any
  staleness is this client's, thousands that the entity is not reaching it, and small while a
  monster looks idle that it is not awake on the server. Its wire and shown frames differ when local
  animation ran ahead or a resync picked the wrong sequence.

## Timing the ghost frame

In a diagnostics build with `fua_telemetry` on, each of `GhostFrame`'s passes is timed under
`ghost/`, inside the fill's `copy/ghost_frame`: `ghost/slide` and `ghost/planes` (once a tic),
`ghost/held_leaves`, `ghost/remake`, `ghost/mirrors` (the loop over present ghosts),
`ghost/players` (the remote players' and hidden legacy copies' follow, once a tic),
`ghost/forget_loops`, `ghost/destroy`, `ghost/keep_shown`, `ghost/had_mirror`, `ghost/posed`,
`ghost/sounds` and `ghost/report`. A zone per mirror would cost as much as the loop's lighter
parts, so the loop times one mirror in 16, rotating with the run and once more each 16 runs, as the
far skip's every other tic would else keep in step with it (`ComputeSegSampled`), through its parts,
and adds each part's time 16 times over:
- `ghost/seg_farcheck`: the earlier far skip's check;
- `ghost/seg_sample`: the sample and the excluded-player test;
- `ghost/seg_create`: a class change and a new mirror;
- `ghost/seg_preskip`: the target, solidity and carried flags, up to the tier and the far skip,
  where a far mirror off its phase stops being timed;
- `ghost/seg_place`: the sum of its six parts, each a counter of its own: `ghost/seg_place_tier`
  (the tier and the far skip), `ghost/seg_place_wall` (the wall clamp, itself the sum of
  `ghost/seg_place_wall_keep`, the flag words, their summary and the record's comparison,
  `ghost/seg_place_wall_sweep`, a sweep, its rest or a reuse, `ghost/seg_place_wall_things`, the
  actors' walk, and `ghost/seg_place_wall_clamp`, the stop's arithmetic,
  all an unextrapolated mirror pays), `ghost/seg_place_smooth` (smoothing),
  `ghost/seg_place_planes` (the plane clamps), `ghost/seg_place_slide` (the slide, the anchored
  start and a higher feature's pose) and `ghost/seg_place_relink`;
- `ghost/seg_looks`: the tic's looks, angles and velocity;
- `ghost/seg_anim`: the frame, the catch-up and local animation, the sum of two counters:
  `ghost/seg_anim_run`, the steps and the records' sets that run what their states do
  (`ms_SpawnAt` and `ms_SetStateSpawning`, where the chain holds an action a mirror runs), a step
  placed on the path and back with it, with an end's last frames and a new
  mirror's scripts, and `ghost/seg_anim_walk`, all the rest, a step that runs nothing with it;
- `ghost/seg_show`: the told sprite and looks, the legacy hide, effects, misc bits and crouch.

Each part first loses its marks' own cost, which would weigh most on the small parts: a run times
64 empty marks back to back between two clock reads and divides the span among them, as a clock
whose tick outlasts one mark reads most single marks as nothing (`ComputeMarkCostNs`); each part
loses that once a mark (`ComputeSegNs`), and `ghost/seg_bias` is what came off, scaled 16 times
over with them: the corrected parts come to about `ghost/mirrors`, and adding it overshoots.

The same marks are summed again by what the whole visit was (`ComputeVisitTime`), corrected and
scaled the same way; the five come to a little under the parts, the least of which are held at 0:
- `ghost/visit_sleep`: the pass over a mirror asleep ([Resting](#resting)), `ghost/rest_skips` of
  them;
- `ghost/visit_rest`: a tic fill's to a resting mirror, `ghost/tic_idle` of them;
- `ghost/visit_move`: a tic fill's to any other, `ghost/tic_visits` less `ghost/tic_idle`;
- `ghost/visit_packet`: a run's within a tic already filled;
- `ghost/visit_skip`: one over before its animation, a far skip's mostly.

Counts sit beside them: `ghost/far_skips` (`ghost/early_far_skips` of them before the sample),
`ghost/ring_mirrors` (mirrors with an animation ring), `ghost/relinks` (mirrors moved and linked
again), `ghost/wall_traced` (mirrors the wall clamp traced), `ghost/wall_sweeps` and
`ghost/wall_reuses` (records whose stops were swept or reused), `ghost/wall_rests` (the sweeps that
went on for a late record),
`ghost/wall_things_seen` and `ghost/wall_things_met` (the blockmap entries a projectile's scans
looked at, one for each block an actor stands in, and the actors its path meets, which alone have
their flags read),
`ghost/touched_ids` (the distinct ids touched since the last run, `TakePassTouched`),
`ghost/touched_records`, `ghost/touched_events`, `ghost/touched_enters`, `ghost/touched_leaves`
and `ghost/touched_commands` (those of them each kind touched), `ghost/partial_visits` (a packet
pass's visits), `ghost/anim_held` (the visits whose animation waited for the tic),
`ghost/tic_visits` (a tic fill's visits past the far skips), `ghost/anim_runs` (the steps
`ghost/seg_anim_run` timed, 16 times over),
`ghost/rest_skips`, `ghost/rest_wakes` and `ghost/rest_models` (mirrors asleep the loop passed over,
those woken before their time and those a model's blend kept awake),
`ghost/tic_idle` (those of `ghost/tic_visits` to a resting mirror, `ComputeTicIdle`: no
record, event or enter since the last run, not drifting, standing where it stood and no frame
change due; it only counts, sizing what a tic fill skipping them would save, and the `[snap] packet
passes` line gives it against those visits), `ghost/touched_far_skips` (the ids touched since the
last run that a far skip passed over, before its sample or after it, which wait for a later pass),
`ghost/held_unpaid` (on a run within the tic, the tics a mirror's advance held (A14) on an earlier
run that this one didn't pay, which are owed to the next frame, leaving out a mirror a far skip or a
missing sample passed over whole, and one whose ghost left, which runs nothing while its leave holds
(B.21) and whose tics go with it; counted on each such run, so a tic left unpaid over five reads 5,
and the `[snap] packet passes` line names the window's first such mirror, its class and tics, and
whether the run visited it),
and, since the last run, `ghost/shown_lookups` (`g_shown`'s) and `ghost/walk_steps` (the states
animation advances entered). `fua_capture` writes each counter a frame.

## The nothing-new skip

`GhostFrame` runs on every fill, and a client fills on each tic and on each packet that reaches it.
A run at the gametic of the last full one, with no new input since, would pose every mirror as that
run did, so it runs only the tail (`ghost_FrameTail`): what rides a mirror onto its pose, the point
sounds and the report. Its mirrors are then as a frame with no fill leaves them. A recording
(`fua_csnap_record`) turns the skip off, so it keeps every frame, and so does `fua_csnap_noskip`, to
measure the skip against. The `[snap] ghostframe` line counts the passes with nothing new and those
of them skipped, its per-fill figures being the full runs'.

The key is the gametic and `GhostInputStamp`, which `BumpGhostInput` raises, both unchanged since
the last full run (`ComputeGhostNothingNew`). What a tic writes (the
playsim, client scripts, `RunEarlyCalls`, `RegisterMirrorEffects`, the local body's moves) is
covered by the gametic, so only writers outside a tic need a decision, and outside one the network
reaches the module through `cl_main.cpp`, `cl_demo.cpp` and `cl_pred.cpp`. Each net-snapshot
function they call is in one of the two lists below: `tools/snapshot/ghostinput_check.py` fails one
in neither, and a writer in the first whose body never calls `BumpGhostInput`.

The writers that bump the stamp:
- `OnSnapshot`: the payload, its sinks, the stream resets and the mover datagram, a snapshot
  refused at its size or stamp too.
- `ResolveThroughMirror`: every legacy command naming an actor but the sound ones
  (`ghost_SoundCommand`). It is where a legacy command reaches a mirror: a stick and
  `SetThingProperty`, which the stick's pose hook reads each fill, a model text, and the stand-ins,
  among them a camera, whose actor the tiers and the cull read.
- `CosmeticEvents`: its spawns are client actors `GhostFrame` doesn't read, but its datagram is
  rare, so the bump costs nothing.
- `LevelUnloaded`, `ResetMapStamp`, `AnchorMapStamp`, `SetMapFrame`: the local resets.
- `GhostClearAll`: the mirrors cleared, which the next full run makes again.

The inputs whose effect waits at most for the next run, about a frame in a split tic:
- `OnSnapSound`, `PlayLaunchSound`: a sound played at its mirror at once, or a point sound kept for
  `ghost_AttachPointSounds`, which a skipped run runs too.
- `OnDoorSound`, `OnFloorSound`, `OnMoverSound`, `OnSoundTable`: sector sounds and the sound
  table, none of which `GhostFrame` reads.
- `KeepSoundStart`, `KeepSoundStop`, `KeepSoundVolume`, `KeepSoundPitch`, `KeepModelText`,
  `TakeSectorSkybox`, `TakeDefaultSkybox`: kept loops, models and skybox planes, read only as a
  mirror is made, which takes a payload; a standing mirror takes the command's change itself.
- `DeferUntilMirror`, `DeferUntilMirrorFor`, `DeferUntilReady`: the queue `RunEarlyCalls` runs on the tic.
- `ShotWeaponClass`: a rail's weapon, read from the records and changing nothing.
- `ForgetScriptLooks`, `NoteBodyLeft`, `NoteBodyMoved`, `TakeBackBody`: a player's new pawn, and the skin and the id of the
  body it leaves, which their mirrors' next visits find.
- `TakeHead`, `PlayerSeenFrom`: what a dead player looks from, and whom a camera stands for, which `PlayTic`
  reads on the tic and a change of view as it is made.
- `TakeEnded`: what an actor gone since made, client actors `GhostFrame` doesn't read, the mirror it runs on
  put back as it was.
- `CopyActsScope`: whose own sounds a command's work leaves to the server.
- `TellView`: what this client tells the server of its view, changing nothing here.
- `ForgetPlayerWeapon`, `NoteWeaponSwitch`, `OnWeaponJump`: a player's weapon records, switches and
  jumps, read only by their think.
- `PlayTic`, `PlacePlayed`, `PlaceCopies`, `TakeWatchedView`, `SnapWatchView`, `PlayerMoved`: the players'
  records, played on the tic and put on their pawns, as the other records on their hidden copies, once a
  gametic.
- `MoverEvictForWaggle`, `MoverForgetResetCount`, `MoverForgetServerGate`, `MoverInReset`,
  `MoverInstallSinks`, `MoverLegacyStandsAside`, `MoverMadeByLegacy`, `MoverResetEnd`,
  `MoverSetResetCount`, `MoverSetServerGate`, `MoverSkipsMidtexY`, `MoverSkipsPlaneWrite`,
  `DestroySectorMovers`, `SpecialApplyJoinState`, `SpecialClearForFullUpdate`,
  `SpecialCountPointPusher`, `SpecialCountScroller`, `OwnsPoly`, `PolyCountSuppressed`,
  `TracePlaneWrite`: planes, polyobjects and their specials, which `GhostFrame` reads once a tic
  (`ghost_PlanesMoved`), and the map reset the smoothing restarts at.
- `ActorForNetID`, `CensusScope`, `LocalPredArrival`, `LocalPredError`, `LocalPredInstall`,
  `LocalPredLegacyWrote`, `LocalPredReset`, `LocalPredSample`, `LocalPredStamp`, `LocalPredVisit`,
  `NoteServerPuff`, `RespawnBehindMirror`, `StopMirrorSounds`: a lookup,
  timing, prediction, puffs, sounds and fog, none of whose state `GhostFrame` reads.
- `TakeLateCopy`: ends a legacy copy whose mirror has left, which no later run looks for.
- `GhostsFromNetwork`: the mirrors turned on wait as a setting does; turned off, they are cleared
  through `GhostClearAll`.
- Legacy actor spawns and removals at parse: read for a target, a rider and a hidden copy.
- The local player's legacy corrections at parse: the tiers, the cull and the solidity test use
  the body's last place.
- The wall clock and the frame's place in its tic: held leaves' ends, quiet samples, fades and the
  start that draws a fold at the frame's moment, which a frame with no fill leaves as they were.
- Settings: they take effect at the next run.

## The packet pass

A run at the last run's gametic, one a packet made due, visits only what changed since
(`ComputeGhostPartial`): the ids `TakePassTouched` holds (a record on a present ghost, an event of
any kind, an enter, a leave, and a legacy command that reached a mirror, `NotePassCommand`), then
the mirrors whose drawn place moved within the tic at their last visit, which a frame's fold or an
extrapolation moves while a slid or settled one stands (`ghost_NoteDrift`), the ids whose mirror the
held leaves' end or a remake took before the loop, for the new one, and the mirrors an advance left
holding tics (the held list), whose tics the next frame pays. Every other mirror is as a frame with
no fill leaves it. Its animation and fades, on the mirror clock, catch up at its next visit as a far
mirror's do, so a packet no longer steps every animating mirror. The passes before and after the
loop run as before: held leaves, remakes, the destroy pass and what was shown.

A run is full on a new tic or a new tic's end (the clock's tic, which moves on while the game
waits), after a reset, a join, a map's frame, an unload or a cleared table (`BumpGhostFull`,
`GhostFullStamp`), when the smoothing starts over, while recording, and when the camera is a mirror
or another actor than the last run's, as the tiers and the cull read it. The bumps of that stamp,
and a mirror's leave, also start the drifting and held lists over (`ghost_ClearPassLists`,
`ms_Forget`). `fua_csnap_fullpass` (dev mode, off) runs every pass in full. `fua_csnap_passcheck`
(dev mode, off) runs each packet pass and then the full one over the same mirrors, and counts in the
`[snap] packet passes` line the mirrors the two drew otherwise, by pose, anchored start and looks
(state, sprite, frame, alpha), apart from looks that only wait on an unvisited mirror whose clock
the full round moved, which only `fua_csnap_packetanim` allows; nor held tics the packet pass left
(A14), which the full round's second visit pays a frame early, counted apart when only the state
differs and the tics the full round paid and those it still holds make them up, any it still holds
no more than the clock's tics past the confirmed tic and with no record set, as its walk holds again
at the first action state past that tic (`ComputeCheckHeldPaid`); the first counts should read 0. A
mirror only one of the two rounds has counts in all three. The line tells the window's first such
mirror after its id (`ComputePassCheckText`): its class, the parts that differed or that one round
alone had it, whether the packet pass visited it and why (touched, drifting, remade, held), its tier
as the pass left it, whether the full round set it a record, and its held tics: those the packet
pass left it holding, those the full round paid and still holds, and the mirror clock's tics past
the confirmed tic (the newest told's less one), which a second advance in the same frame can't pay
past, and where the walk's own clock (its ring's) stood as the full round began, past the confirmed
tic and past the mirror's tic.

## Resting

Most of a tic fill's visits find nothing to do: a monster asleep, a decoration, a body, a frame
with tics to go. Such a visit only counts the tics down, so the mirror falls asleep at its end
(`ghost_TakeRest`, `ComputeMayRest`) and the next fills pass over it, reading its `GhostHot` alone,
24 bytes that hold where it stands, its tier and how long it rests, as do the start of each tic
(`ghost/slide`) and `ghost_KeepShown`. It sleeps to the tic its frame
ends, or to a cap for a frame that never does, 33 to 64 tics by its id (`ComputeRestCap`,
`ComputeRestTics`), as mirrors that all fell asleep on one tic, after a freeze or a reset, would
else all wake on one. It doesn't fall asleep while time alone could change it (an extrapolated or
unsettled sample, a fade, looks its flags blend, a model that blends into the next frame by the
frame's tics, `SetMirrorModelBlends`, asked of features/change-model's `changemodel.cpp`), while
the next tic's start has work for it (a turn to end, looks a flag just dropped, a trail or a
rocket's smoke, which it makes lying still too, `ghost_Trails`), while
its walk crosses tics a freeze held (`ghost_FreezeOver`), while something is still owed it (a
target to resolve, user words its clock hasn't reached, held tics, a wire frame waiting for the
hard resync) or while something else drives it (a player's, a flight, an actor hold, a stick, a
legacy copy).

It wakes (`ghost_WakeRest`) when its time is up (`ComputeRestStep`), when the camera or the body
comes or goes far enough to change its tier or its solidity (`ComputeViewTier`,
`ComputeMirrorSolid`, the visit's own rules), when a packet or a command names its id, its props
with them, and when its ghost leaves. Every mirror wakes on a frozen tic, a reset, a change of the
settings a visit reads, and while recording or under a probe, none falling asleep then
(`ghost_RestReady`). It is paid as it wakes, not at its next visit: its frame's tics and its walk's
clock take the tics up to the last fill that passed over it (`ComputeRestPaid`), which by the above
end no frame, so all that follows finds it as if visited each tic.

Anything that may change a mirror or read its tics must find it awake too, so a mirror at rest
carries `NETFL_RESTING` and `AActor::WakeResting` tests it: in an actor's `SetState` and `Destroy`,
for a running script's activator, and where a script's TID, handle or net id, an actor pointer
(`COPY_AAPTR`), a DECORATE assignment, a method's argument or an action special's actor is
resolved. `ActorOfRef`, which only compares and reads an index, doesn't wake one.

`fua_csnap_rest` (dev mode, on) off visits every mirror as before, for an A/B.
`fua_csnap_restcheck` at N (dev mode, 0) wakes one rest in N on a tic picked anywhere in it
(`ComputeRestCheckAt`), visits the mirror and compares it with what sleeping on would have left
(`ComputeRestDiffers`): its place, start, velocity, angles, looks, flags, state, tics and clock.
The `[snap] rests` line counts the visits passed over, the mirrors resting, those woken early,
those a model kept awake, the checks and those that differed, which should read 0, with the first
one's class and what differed (`ComputeRestPartsText`).

## The frame's pose

`GhostFillTaken`, from gamecopy's `FillNow` after its actor walk while no tic runs, lists the
mirrors a frame's pose places or measures: with `fua_snap_stats` on, the drifting list as the fill
leaves it, less one that slides, one a higher feature placed (`SetMirrorPose`), one a script hid,
and a host something rides, whose riders sticky holds to the fill's place; and every held leave.
Each takes its record's index and id (`rcRecord`, `rcSerial`), its kind (`ComputePoseKind`: walker,
missile, charge, leave or other), the gravity law at its newest record (`GhostPosedIn`) and the
floor and ceiling the fill took for it, which it takes for every extrapolated pose either way it
moves, its own clamp unchanged; a leave keeps those of its last visit.

`GhostPoseFrame`, which gamecopy installs as its frame pose source (`SetFramePoseSource`), samples
each at the frame's time beside a tic (`SampleGhostPosed`, which reads no live actor or sector and
counts nothing), holds an extrapolated one at its trace's wall stop or, nearer, the trace's reach,
its cap, which the trace's actors' scan went as far as (`ComputeStopClamp`), or at its newest record
where no fill traced that record, folds it on a copy of its smoothing, and holds an extrapolated one
to the fill's floor or ceiling. It writes a held leave's record there (`PoseRecord`, its angle the
fill's), which the fill's hold otherwise draws a tic at a time, but not one that slides home on the
copy; the drifting mirrors are only measured, the fill's anchor drawing them. With `fua_snap_stats`
on it measures where the frame's blend draws the record (`ComputePoseMeasure`), counting by kind the
frames a mirror's pose moved and those it was drawn where the last frame drew it, and the drawn
place's distance from its pose, beside the fill's own counts by kind: its visits, those whose quiet
sample failed, and those anchored, of which the blend gave up in a tic's last sixteenth
(`ComputeAnchorStart`), and the frames it held at a trace's reach or at an untraced record, and the
records the last fill didn't hold for the measure or the write. The `[snap] frame pose` lines give
them (`ComputePoseCellText`), after the frames, the mirrors a frame and the time a frame, and a
`[snap] late snapshots` line the fills a newer snapshot came after before the next;
`ghost/frame_pose` times it and `ghost/frame_posed` counts the leaves it posed.

## A standing player's height

A record's height is a whole unit, so a player on a half-unit floor or a slope was drawn up to half
a unit off it. A player's record with no vertical speed, within that rounding of this client's own
floor, is drawn on the floor instead (`ghost_StandHeight`); in the air it keeps the record's height.
- **The floor is the box's**, as `P_FindFloorCeiling` finds it, 3D floors included, at the record's
  place, and with the box a unit narrower where that fits better, as a rounded place can graze a
  ledge the server's box only touches. On a slope the rounding of x and y counts too.
- **It replaces the height before the fold**, not the drawn one, so the smoothing runs between two
  heights on the floor, and a stair, a landing and a jump are smoothed as before.
- **A lift carries its rider.** The client's movers run a tic or more ahead of the newest record, so
  a lift at 4 units a tic is far past the rounding: a player level for two records stands on it
  wherever it was in the last tics. At each new tic the floor is read again under the last record,
  and its rise goes into the height and the carried fold alike, as legacy's own floor carries a
  player; a frame partway through the tic draws them short by the part the plane is drawn short.
- **A thing's top is not the floor.** No record tells what a player stands on and
  `P_FindFloorCeiling` doesn't see a bridge or an actor, so a solid thing under the box whose top is
  nearer the record keeps the record's height.
- **One who stops standing keeps the height** until their record's own changes: the first record off
  a ledge is still at the ledge's, and went up by what the floor had taken off. Not on a thing's
  top, as a bridge that rounds to the height of the floor beside it was drawn at the floor's
  (netplayerheight's low bridge), nor level and further from the record than its rounding.
- **Shots match.** Both sides' histories for the rewind hold a stander at their floor's height
  (`ComputeStandPast`, `SetStandLookup`). On a moving lift the client's floor is ahead of the
  server's rewound one by the tics above, as it is for a legacy client.
- **One hung by reversed gravity** (`features/reverse-gravity`) is drawn on this client's ceiling
  the same way, by the same code: their heights are turned over (`ComputeStandTurn`), so the ceiling
  is a floor at minus its height and their top is their feet, and back once a height is chosen. All
  the module keeps of them by a tic is turned over so: the ground, the guess, the records and both
  histories. Their top is their record's height and its crouch's together, and a crouch is told in
  fifteenths, so partway through one their record may be off the ceiling by up to a unit more than
  its rounding (`ComputeLeadLoose`). One crouched past half, as a class's `CrouchScale` may have
  them, isn't told so far, and both sides leave them where the record says. One who turns over has
  landed there (`ComputePastNote`), so none is drawn or shot between the two.

Only heights: x and y stay in whole units, so on a slope the steps up and down are as uneven as the
steps along it ([design.md](design.md), Appendix B11).

## The missile probe

`fua_csnap_missileprobe` (dev mode, off) follows each missile mirror, one with `MF_MISSILE` or of a
class with it, from its first frame until it goes, for 3b2's question of how a missile mirror takes
its death. It prints its lines each report window (`fua_snap_stats` seconds, else 5) whatever
`fua_snap_stats` says. Only at level 3 does it see an `MF_MISSILE` clear, since below it the flags
group isn't taken.
- **A stop** is a mirror's first fresh record with no velocity after a moving one, a fresh record
  being one with a new server tic (`GhostDebug`), read before the animation runs its spawners.
  **Death** is the first record naming a state in the class's `Death` or `Death.*` sequence, or in
  `Burrow.DeadEnd`. The probe also notes how `ms_RecordSet` first set a Death state on the mirror
  (by an event, a record or a hard resync) and the verdict it gave, the `MF_MISSILE` clear as
  `ghost_TakeFlags` takes it, and the trail: the spawns the mirror's own actions make from the stop
  until its state is in Death.
- **A stop is judged** when its mirror goes (`ms_Forget`), or 70 client tics after the stop
  (`SNAP_PROBE_SETTLE_TICS`). `[snap] missile stops` counts Death with the stop (at or before its
  tic), after it or never; the routes and verdicts (`unset` where none was set on the mirror); the
  `MF_MISSILE` clear against the stop; and the trail, with the classes most often late, missing or
  trailing. Up to 8 stops a window with a late or missing Death or a trail get a
  `[snap] missile stop` line of their own, each server tic beside the client tic it arrived on.
- **The early test's case** is taken at the first frame the mirror's record names Death, and the
  stops line splits its stops, trailing mirrors and their spawns by it, as does each stop's line,
  with the mirror's age at the stop in client tics since the probe began it. The case is `held`,
  or, when the advance spawned, `explained` (the state was reachable, a resync, a rest ahead, or
  not on the wire), else `empty ring`, a fresh ring, which the rule no longer reads as seeded,
  or `re-seeded`, a gap's re-seed. It is `untested` when the
  test didn't run that frame, with no state change or no tics owed, and `unseen` when no Death
  record reached an animating frame.
- **`[snap] missile gravity`** counts the mirrors, those whose props gravity is off their class's,
  and those whose records' law bits disagree with the class's `MF_NOGRAVITY`: gravity bits on a
  class without gravity, or straight bits on one with it. At each flight record it reads the place
  the mirror was drawn for the record's tic against the record's. It keeps the last 16 places drawn
  at least half a tic apart (`ComputeProbeDrawnKeep`), about 8 tics, since an extrapolated mirror
  is drawn a ping ahead of its newest record. Each place carries the server tic it stood for (the
  pose's tic plus its age), and the read interpolates between two within two tics around the
  record's tic, else takes the nearer within a tic. The read is split by props gravity, and by the
  law bits of the record before it, which the client drew the flight by, with the classes whose
  bits disagree as `law top`.
- **`[snap] missile seekers`** counts turns: records whose velocity differs from the last one's,
  carried on by the law, by more than a quantum. The drawn place is read after a turn (the turn's
  own record aside) and in straight flight.

`ComputeProbeRecord` takes a record into the track, with `ComputeProbeTurned` for a turn.
`ComputeProbeEarlyCase` reads the early test's case and `ComputeProbeEarly` notes it.
`ComputeProbeDeathSet`, `ComputeProbeMissileClear` and `ComputeProbeTrailSpawn` mark it, and
`ComputeProbeSettled` and `ComputeProbeFinish` judge it. `ComputeProbeDrawnOff` reads the drawn
place, and `ComputeProbeStopsText`, `ComputeProbeStopText`, `ComputeProbeGravityText` and
`ComputeProbeSeekersText` write the lines.

## Data structures

Per id, for the whole id space and allocated on first use: the mirror pointer (`g_mirror`) with the
compact list of ids that have one (`g_mirrorIds`) and each mirror's id read back from its pointer
(`g_mirrorIdOf`), the hot record (`GhostHot`: the tier, the animation's tic and frame, and where
the mirror stood and whether solid, written with its tier and again at a full visit's end, which
the far skip reads in place of the actor), the last synced state, the hard-resync frame, the event
sequence seen, the smoothing state
(`SnapSmooth`), the cached
wall trace (`GhostWallTrace`), the hidden legacy copy and the flags added to it, the property set
held for the id (`g_ghostProps`), and the loop census's shadow (`GhostShadow`). Beside them: the
mirror-spawn rings (`MsRing`, by id, for spawner classes only), the blend-flagged mirrors' kept
looks (`GhostShown`, by id), the pending point sounds
(`GhostPointSound`), the actors owed a catch-up, and the script calls waiting for their
activator's mirror (`g_earlyCalls`, at most `kSnapEarlyCallMax`).

## Public functions

The frame and the lifecycle:
- `GhostFrame`: a fill, above. `GhostFoldApplied`: the fold on the packet clock.
- `GhostFillTaken`, `GhostPoseFrame` (`GhostPoseDrawnFn`, `GhostPoseWriteFn`): the frame's pose,
  above.
- `ServerTellsFreeze`: whether this client's level takes its freeze from the server's records, at
  level 3 with the mirrors on, which `APowerTimeFreezer` asks before it sets the flag.
- `RegisterMirrorEffects`: every mirror carrying effects into the tic's effects registry, since
  a mirror never ticks and so never registers itself.
- `GhostsFromNetwork`: turns mirroring on when snapshot traffic arrives, and off with every mirror
  cleared when it stops; `GhostsOn` reads it, an engine flag nothing else sets.
- `GhostClearAll`: destroys every mirror, reveals every hidden actor and drops the property sets.
  Needs a live level.
- `fua_csnap_remake` (dev mode, refused from a script): destroys every mirror once and keeps the
  property sets, user words and alpha and sprite this client was told, so the next frame makes each
  again from them, as a new copy. A mirror whose ghost already left (a held leave) is not made again,
  so its told state is forgotten (`ghost_ForgetTold`), as when it leaves. A copy remembers what the
  last one ran, for 5 seconds and the same actor (`ms_LeaveRuns`), and whether it ran its end.
- `LevelUnloaded`: forgets every mirror reference without touching an actor, resets the recording,
  every per-id table and the ghost table (`ForgetWorld`). Every level teardown must call it, or a
  mirror pointer outlives its actor.
- `HideEnteredLegacy`: above.

Lookups:
- `MirrorForNetID`: the mirror for an id, as a sound source or a blood originator; `bCount` false
  keeps a per-tic retry out of the lookup line.
- `ResolveThroughMirror`: the client's actor lookup for a command that may address a mirrored
  entity, counted by command name, so a command arriving for a hidden actor is answered with its
  mirror rather than dropped: the ten sound, blood and conversation commands
  `ghost_CommandAcceptsGhost` admits, and the seven stand-ins (`ghost_StandInCommand`). A stick
  and a property set (`ghost_MirrorHoldsCommand`) take a standing mirror, uncounted, when no
  legacy actor holds the id.
- `ShownFlagWord`: one flag word (`SNAPFW_FLAGS` and the like) of what an actor shows: its own, but for a
  mirror, which is parked with bits of its own, its hidden copy's, or without one its class's with the
  wire's changes.
- `MirrorPlayerNum`: the player a mirror stands in for, or -1, since a mirror's NetID is 0. The
  game copy's sprite path reads it for a player mirror's skin, a mirror carrying no `player_t`.
- `MirrorCount`, `MirrorAt`: the mirrors this client holds and the k-th with its snapshot id, for the
  bridge's `world.actors`, which lists them under that id: a mirror sits in `STAT_INFO`, below where a
  default `TThinkerIterator` starts. `features/gldefs`' walks that drop and remake every actor's
  lights (`r_lights`, a save) take them too, standing or not, and so does `features/acs-handles`'
  `ForgetSlots` when the handle table starts over.
- `GiveMirrorsSyncKeys`: every mirror given its id's synced keys (`features/actor-sync`) again, for a
  handle table that started over. A mirror takes them as it is made, before its `ClientSetup`, and each
  change before the pass that folds the payload's poses (`ghost_GiveSyncKeys`), never a mirror still
  standing for the id's last occupant.
- `StandingMirrorAt`: the k-th mirror if it stands in for its actor, else NULL, the walk each client
  search adds after its thinker walk: ACS `ThingCount` with tid 0 and the automap's easy keys
  (`CountStandingMirrors`, which takes only living ones), `CheckProximity`, the class query,
  `fua_actormaterials`' listing (installed through `actormaterials::SetExtraActorWalk`,
  actormaterials sitting below this module), and the bridge's `state.actors` and
  `perf.counters`. Mirrors stay in `STAT_INFO`, so no other walk and no thinker run visits them.
  A map reset's `ResetRound` calls `ghost_RedressMirrors`, installed the same way through
  `SetExtraActorReset`, which puts every mirror back on its class's material and reapplies the
  props held for its id (`g_ghostProps`), since unchanged props are not sent again.
- `FirstStandingMirrorIn`: the first standing mirror of a class or a subclass in a sector, which
  `SelectTeleDest` adds after its walk of a tagged sector. A client teleports only its own
  spectator, and at level 3 holds the destination only as a mirror; a teleport to a tid already
  finds one through the TID hash.
- `MirrorIsDead`: a mirror's actor dead on the server, by the wire's corpse bit (`GhostCorpse`),
  the server's `MF_CORPSE`, whose record also carries the health that agrees with it.
- `ActorBehindMirror`: the client's own actor a mirror draws (its legacy copy, or a player's pawn at the
  reserved id), or NULL when it holds none or the actor is no mirror. ACS handles use it so no handle
  names a mirror that has a legacy copy behind it.
- `MissilePassesOwnCopy`: whether a missile a mirror fired passes the shooter's hidden legacy copy,
  which below level 3 stands where the mirror does and would explode the missile on its spawn
  (`ComputeMissilePassesCopy`; a `+HITOWNER` missile does not pass).
- `MirrorStandsIn`: whether a mirror stands in for its actor, no legacy actor holding its id on
  this client (`ComputeMirrorMayCollide`'s rule), as at level 3. Where it holds, scripts take the
  mirror for the actor: an ACS handle names the mirror itself.
- `NetIDOf`: the net id scripts and tools see, a mirror's snapshot id (the server's NetID), else the
  actor's own; ACS's `GetNetID` answers with it.
- `DeferUntilMirror`: a script command's or `SetPlayerCamera`'s `Execute` hands it a copy of the
  command when the parse found nothing for a named id; the call waits and runs later with the
  actor (README). `SetPlayerCamera` passes `kSnapEarlyKeyCamera`, so each camera command drops a
  camera call still waiting and the last one wins.
- `DeferUntilMirrorFor`: the same for a hand-written command that looks its actor up itself,
  `client_EarthQuake` and `client_SetCameraToTexture`, deciding from the id what the parse decides
  for the others (`ghost_EarlyPendingFor`), and before the first snapshot for any actor not found,
  as the full update names them before any mirror. A camera texture's key is the texture's index
  with `kSnapEarlyKeyCameraTexture`, so the last command for each texture wins.
- `StopMirrorSounds`: stops every sound on an id's mirror, for `SVC2_STOPALLSOUNDSONTHING`, since
  from level 2 an actor's sounds play on its mirror. A sound still waiting at a point for a mirror
  not yet entered isn't reached.
- `TakeDefaultSkybox`: `SVC2_SETDEFAULTSKYBOX`'s body. It keeps the server's default skybox by net
  id until the map goes, and makes the legacy copy or mirror holding it the default, or the mirror
  as it enters (`ghost_CreateMirror`), which otherwise puts the default back around its spawn.
- `TakeSectorSkybox`: `SVC2_FUASECTORSKYBOX`'s body. A no-skybox bit puts that plane on the plain sky's
  portal slot (`features/portals`, slot 1, which a stack keeps out), and it keeps
  each plane's viewpoint by net id until the map goes (`ComputeKeepSkyboxPlane`), pointing the
  plane at the legacy copy or mirror holding it now, or at the mirror as it enters
  (`ComputeSkyboxPlanesOf`); an id of 0 leaves the plane as it is.
- `KeepSoundStart`, `KeepSoundStop`, `KeepSoundVolume`, `KeepSoundPitch`: the `Execute` of
  `SoundActor`, `SoundActorIfNotPlaying` and `FuaSoundActorAt`, `StopSound`, `FuaSoundVolume` and `FuaSoundPitch`
  when the parse found no actor, which the spec lets reach `Execute`. Each keeps the loop's start,
  stop, volume or pitch by the net id the parse noted, under the server registry's rules
  (`ComputeLoopingSoundStarted` and its kin). Stock's warning prints only for a miss nothing is
  kept for: a one-shot that cut no kept loop, an id just gone, or one a client script removed
  (`ComputeKeptMissQuiet`, `ghost_WarnUnkept`).
  `ghost_CreateMirror` starts an id's kept loops on its mirror as it enters; a leave drops them,
  and `LevelUnloaded` clears them. A one-shot is never kept, though it clears its slot as a
  client's own would.
- `KeepModelText`: `FuaThingModelData`'s `Execute`, which the spec lets a parse that found no
  actor reach. It keeps the text by the net id the parse noted (`ComputeKeepModelText`) and
  returns the id's mirror, which `Execute` gives the text beside the legacy copy, since at level
  3 no copy stands behind a mirror to draw the models of. `ghost_CreateMirror` gives a mirror its
  id's kept text as it enters (`ComputeKeptModelText`), through `CLIENT_TakeModelText`, which
  `cl_main.cpp` defines because change-model reaches this module through net-replication. A
  leave drops an id's text and `LevelUnloaded` clears them all; a reset keeps them, so a mirror
  made again takes its text.
- `RunEarlyCalls`: the drain at the start of the client's tic, before the thinkers: a waiting call
  runs on its actor once found, else with none once its id left, snapshot traffic stopped or both
  bounds passed (`ComputeEarlyCallFate`).
- `SolidAhead`: before the client's thinkers, the mirrors its body walked up to since the last run
  turn solid, read from the hot records, as legacy's monsters always are.
- `ActorForNetID`: the actor a script's net id names, the legacy actor holding it, else a mirror
  that stands in, counted on the `[snap] netid` line; ACS's `SetActivatorByNetID`,
  `client_EarthQuake`'s centre and `client_SetCameraToTexture`'s camera resolve through it, and
  a server or single player keeps the legacy lookup.
- `DrawnPlayerActor`: the actor this client draws for a player, from level 2 its mirror where it has
  one (`ComputeReadsPlayerMirror`), else its pawn, as level 1 keeps. The local player and the
  one viewed through never have a mirror, so their own client reads the pawn.
- `TakeHead`, `SeenFrom`, `PlayerSeenFrom`: what a dead player looks from (`SendHead` in
  [capture.md](capture.md)), the actor a client that turns to a player takes as its camera, that
  head's mirror where there is one, and the player a camera stands for (`ComputeHeadOwner`). Whoever
  watched already goes with it (`ghost_GoWithHead`), as the view the server tells is from there.
- `PutAwayBody`: the copy of another player's body that broke, which the server has no more, once
  its mirror left (`ghost_DestroyLeft`) or, for whoever watches that player, as the copy's own
  state breaks it (`A_FreezeDeathChunks`). It stays `players[].mo` until they respawn, for the
  view to stand at until the head's mirror is here, but unseen, out of the world and without its
  net id: left as it was, it floated on where the head did, unseen but there to be shot
  (netskullwatch).
- `TakeShownFrames`: the frames that drew a player since it was last asked of them, and where each
  showed them (`NoteShownPlayer`), with their newest snapshot's place and the tics waiting as its
  tic was played, for the bridge's `player.shown`; frames and bridge calls run on one thread, so
  nothing guards it.
- `SpeedForClass`: a class's default speed in units per tic, for the replay's glide census.

Sounds, spawns and respawns:
- `PointSoundPending`, `CountPointSoundOnMirror`.
- `CosmeticEvents`, `CosmeticCountsReset`, `CosmeticSpawn`, `CosmeticFirstTick`, `CosmeticForget`.
- `ForgetMirrorClassData`: drops what the mirrors keep by class or frame, their reports' counts by
  class among it, for `ForgetClassData`.
- `MirrorSpawnAction`, with `g_bSnapMirrorSpawns` up while a mirror's spawners run.
- `MirrorHiddenFrom`: the actor whose own view leaves a mirror out, as its set names it
  (`SNAP_PROPS4_HIDDENFROM`): the hidden copy a view stands on, or the mirror where there is none.
- `TakeLateCopy`: a legacy copy just spawned at a command, or none where its actor's mirror has left
  within ten seconds, by the id and class its mirrors last had. A command lost and sent again comes
  that late, and its copy flew the shot again from the start, through walls and for good, as the
  commands that end one aren't sent for an actor the snapshots carry. A missile's launch still sounds.
- `CopyLeavesToMirror`: whether a hidden copy leaves a state's action to its mirror, so a client shows it
  once; one the copy runs itself, with no mirror yet, is noted for the mirror to come.
- `TakeEnded`: runs what an actor spawned in the tic it went (`TellEnded` in [capture.md](capture.md)), at the
  place and angles it did, on its hidden copy, else its mirror, else a stand-in gone at once. Its mirror runs
  nothing past that tic (`ComputeMsPastEnd`, `ComputeMsStepRan`), as its last record may come later than this.
- `MirrorDrawTic`: the server id and tic of the advance step or record set running a mirror's
  action, false outside both.
- `MirrorWritesUserVar`, `MarkMirrorUserWrite` and `NoteMirrorUserWrite`: a mirror's write of a
  user variable, from A_SetUserVar's four (`thingdef_codeptr.cpp`) and a `{ }` block's assignment
  (`blocks.cpp`), skipped at or before the told words' tic, else logged at its run's tic with its
  re-run (`UvRerunFn`: the setter, or a block's statement that is one assignment in no loop and
  calling nothing) or, where a draw moved `FRandom::StaticDrawMark` since the mark, its value;
  the client's `[snap] mirror user writes` line counts them and the sets that checked them over
  the map, cleared at `LevelUnloaded` and not by the report.
- `MirrorRunsAlone`: whether a mirror is running one frame's action alone (`ms_RunFrameAlone`), whose
  jump `DoJump` leaves out.
- `MirrorTakesJump`: whether `DoJump` takes an actor's jump, a mirror's not to a chain that ends.
- `RespawnBehindMirror`: an item respawn for a copy behind a mirror. The record draws the item, so
  the copy stays hidden and only its sound and fog are made, at the ghost; true when it answered.

Property sets: `PropsKept`, `PropsStats`, above.

The report:
- `GhostReportNow`: the report at once with its counts cleared, for the fuzzer.
- `CensusScope` (`ESnapCensusPhase`): times one call into the `[snap] ghostframe` and predict
  lines' window totals, a line at each site. The ghostframe line's sim and display are the window's
  growth in telemetry's `phase/sim` and `phase/display` totals, which features/framephase feeds
  with every frame's time, in ms a second: a fill's work in a tic (`FillMap` from `AfterTic`)
  counts once, inside the sim. A public build keeps no totals and says `untimed`, as the first
  window does. The tics run come from the gametic, and `runs` is `GhostFrame`'s full runs a tic,
  beside its passes with nothing new (`nothing new`) and those of them skipped (`skipped`).
- The denominator of every `/f` on those lines, and of `fills/5s`, is a render-copy fill:
  `GhostFrame` runs from gamecopy's `FillNow`, not once a drawn frame as it does on ZanZan from
  `D_Display`, so none of them is a frame rate and a frame rate comes from `vid_fps`.

The smoothing (`computation/smooth_compute.h`, also used by `csnap_replay.cpp`):
- `SnapSmooth`: one ghost's smoothing state: the decaying offset, the part retained inside the
  rounding cell, the model's own motion between records, and the current segment's box.
- `SnapSmoothIn`: what one frame of smoothing reads of the sampler's pose, with its kind
  (`SNAP_SMOOTH_BODY`, `SNAP_SMOOTH_BALLISTIC` or `SNAP_SMOOTH_TURNING`, `SNAP_SMOOTH_KINDS` of
  them) and, for the census only, whether its ages were dated by the clock model. The kind is
  behavioural, not only a census label: a ballistic missile has the ballistic bit (gravity missiles
  included), a turning one the steering bit alone, and a body neither, so any `MF_MISSILE` or
  `MF_SKULLFLY` actor is a missile of one kind or the other, a charging Lost Soul included.
  "Turning" is wider than homing: the server sets the steering bit alone on a missile that turns,
  one whose straight run it has not yet proven (a fresh straight shot spends its first tics there),
  and one whose velocity rounds to zero on the wire. It is the definition every measurement behind
  the missile threshold used; only ballistic missiles take that threshold, since the turning cell's
  mark failed (frames drawn more than 15 degrees off course rose at 0 on the recordings run at 90
  frames a second and up). `ComputeSmoothIn` builds it from a pose, for the mirror and the replay
  alike. A teleport the target reached and the ghost hasn't landed (`SnapSmooth`'s `teleportTic`)
  snaps, with its record's fold or on the frame its event came, and the slide refuses the step that
  crossed it (`ComputeSmoothSlides`).
- `ComputeLeaveHolds`, `ComputeLeaveLanded`: whether a mirror whose ghost left waits (a played
  player's plays out instead, [above](#the-players-played-tic)), posed at the
  render time by `SampleGhostLeft` and folding its carried smoothing in place: until its render time
  reaches its last position (`posAheadMS` 0) and it owes at most `SNAP_LEAVE_LANDED_UNITS` and is
  drawn that near where the hold puts it, at both ends of its blend (`ComputeLeaveDrawnOff`), since
  a burst can leave a mirror drawn short of records it never visited present, then for a frame drawn
  there, at most its render delay at the leave (capped at `SNAP_LEAVE_DELAY_TICS`) and
  `SNAP_LEAVE_HOLD_TICS` (4); one landed on arrival not at all. An enter for its id ends the hold
  before the frame's loop. One that slides goes on sliding home as a present slider does after the
  same burst (`ComputeSlideFrame`: over a tic, snapping past the slide's reach), which the frame's
  pose leaves to the copy; any other lands where its fold is. Held, it is neither solid nor
  shootable (`ComputeMirrorLifeFlags`, cleared as a corpse's), as the server's actor is gone and the
  hold only draws.
  A present mirror made for an earlier occupancy of its id (`GhostOccupancy`) is remade there
  too, as a leave destroys it but with the id's legacy copy left to the new occupant.
- `SnapSmoothCfg`: the thresholds (`fua_csnap_smooth_step`; `fua_csnap_smooth_nonballistic` for an
  extrapolated body or turning missile; `fua_csnap_smooth_ballistic` for an extrapolated ballistic
  missile), whether this ghost is in the smoothed stepped population, a map reset in progress, and
  the tic rate.
- `SnapSmoothStats`: the smoothing census, window totals, stepped and extrapolated apart, with the
  extrapolated census again by kind (ballistic, turning, body) and by what dated the ages (the clock
  model or arrival). Each cell is a `SnapSmoothSplit`, which also counts the snaps that jumped back
  against the wire velocity, the snaps by correction size (under 0.5 u, under 2 u, 2 u and over),
  and moving frames, snapped or not, drawn off course: past 15 and past 45 degrees from the wire
  velocity with over 0.05 u of the step off its line (the sideways part of a step forward, the whole
  of a step back), so a step back is past both. The angles depend on the frame rate, so they compare
  settings within a recording, not recordings with each other. `ComputeSmoothCellText` gives one
  cell as a `[snap] smoothing by kind` line's text, an empty cell none.
- `ComputeSmooth`: one frame for one ghost. It folds a target change into the offset only when a
  record or event arrives, decays the offset at the actor's speed over the newest record's tic
  gap, retains the part inside the rounding cell for extrapolated ghosts, and snaps above the
  threshold, unless a stepped ghost's own speed joins the two (`ComputeFlightJoins`). It is not the
  engine's tic interpolation: a record lands at any point in a tic, since
  packets are read on every pass of the main loop, while `r_TicFrac` assumes the move happened at
  the tic's start. On a stepped ghost the decay is interpolation between its two newest records,
  one record gap behind (a tic when records come every tic, 2 to 4 for a walker), where stock
  slides over one tic. It takes the target after the wall clamp; the floor and ceiling clamps see
  its result. Angle is not smoothed. An extrapolated ghost takes the missile threshold if it is a
  ballistic missile, else the body's. At a threshold of 0 an extrapolated ghost is drawn on its
  target and every correction is still counted, as a snap, so the census compares smoothing off
  with it on. A ghost still owing an offset when its threshold becomes 0, whether by a change of
  setting or of kind (a body still settling that becomes ballistic), is drawn on its target and
  its offset cleared. The clear is counted as a snap in the cell of the kind it now is, sized by
  the offset dropped, with its back and off-course counts, so the jumps that mixing two thresholds
  makes are in the census (a stepped ghost's clear, outside it, is not counted, nor is one inside
  a map reset). A player hung by reversed gravity is smoothed by its feet, its top
  (`SnapSmoothIn::hungHeight`), as a crouch moves its z under them, and starts over when it turns;
  the replay, which holds no gravity flag, smooths its z. A flight's end lands as the flight would
  have, not eased back from past what it hit.
- `ComputeSmoothStepPop`: whether a stepped ghost is smoothed, by `fua_csnap_smooth_entities`.
- `ComputeSmoothLands`: when the fold a ghost owes is walked off, for `ComputeLeadShare`; false for
  one that owes none it can walk.
- `ComputeAnchorStart`: the start a mid-tic refill sets so the frame draws the fold's own output,
  called by the mirrors here and by the replay's `anchor` mode ([csnap_replay.md](csnap_replay.md)).
- `ComputeTakeBackTic`: the fraction and tic end a take-back's frames draw at, a tic on from the
  saved end.
- `ComputePoseKind`, `ComputePoseMeasure` (`SnapPoseMeasure`, `SNAP_POSE_MOVE_UNITS`),
  `ComputePoseCount` and `ComputePoseCellText` (`SnapPoseCounts`): the frame pose's kinds, a frame's
  measure against the last, its counts and its report cell.
- `ComputeSmoothSlides`: whether the renderer slides a ghost this frame, read after `ComputeSmooth`:
  held, outside the stepped smoothing (its population, or a threshold of 0), not smoothed as
  extrapolated, and not a walking step to draw raw. The mirror asks that of a monster
  (`MF3_ISMONSTER`) under `nomonsterinterpolation`, and it applies only with no wire velocity:
  stock's switch is in `P_Move`, so it draws a monster's walking steps raw while a lunge, knockback
  or thrust still slides. A monster knocked back while walking slides here where stock would draw
  that tic raw, an approximation. No other ghost is affected by that setting.
- `ComputeSlideFrame`: one frame of a mirror's position and `PrevX`, `PrevY`, `PrevZ`. A ghost that
  does not slide is put on its pose with the previous position equal; one that slides moves only on
  its first frame of a new tic, with the previous position where it stood, and holds between. A step
  past `SNAP_SLIDE_SNAP_UNITS` (32) units a tic of its record gap (1 to 4), a teleport or respawn,
  is drawn as it lands, but a played player's (`bAnyStep`) slides whatever its length.

The animation decisions (`computation/anim_compute.h`), templates on the state key, the engine's a
state pointer:
- `SnapMsEntry`, `SnapMsRing`: the ring of states a mirror entered, `SNAP_MS_RING` deep.
- `ComputeMsPush`, `ComputeMsResync`, `ComputeMsOldest`: record a state entered, test a record
  against the ring (entered within the state's longest duration and `SNAP_MS_SLACK` tics of the
  record), and read the oldest entry. `ms_Classify` keeps the behind and undecidable walks over the
  real states (`ComputeMsReaches`); its behind walk counts no tics left in a state that names no
  jump (`StateJumpTargets`, `ComputeMsBehindTicsLeft`), which the server may have cut short by a
  call a mirror skips (`A_SetTics`).
- `ComputeMsPushTold`, `ComputeMsMarkTold`, `ComputeMsForgetTold`: record a run the server told of by
  itself, which the mirror's walk leaves alone, mark one it had made already, and let go of them as
  its actor's end comes, whose runs are its own. `ComputeMsRunsOn`: how often it ran a state on one
  tic, as a state told more than once there is one it was in again only for a loop shorter than a tic.
- `ComputeMsLeftForGood`: the frames from one state to another on the default chain that a mirror
  runs and that an actor in the second can't come back to by its chain or any state its frames name,
  in order. None for a frame a jump may have skipped, nor past `SNAP_MS_LEFT_REACH` (256) states.
- `ComputeLeadIn` (`SnapLeadIn`): whether a new mirror runs the states its actor's first tic went through,
  once an actor: on its spawn's tic or the next, unless a loop could be a lap on by then
  (`ComputeMsBackNextTic`, by the actor's speeds and the time its state was entered with) or it names the spawn state, which only a lap enters after the spawn, and for a still one also after a late join, as a joiner's legacy copy does.
- `ComputeMsWays`: every way a server can have gone in one tic from a state to a record's, by the
  chain and the jumps its frames name (`StateJumpTargets`), and the frames all of them ran, in order
  (`SnapMsWays`): the zero-tic ones, a jump's own frame, and those leading its target
  (`SnapMsWayWalk`). A way whose last branch isn't the head told, or that a synced draw rules out,
  is none, but draws that rule out every way are put aside. One of over `SNAP_MS_WAY` (64) frames,
  or more ways than `SNAP_MS_WAY_STEPS` finds, gives all of them up. `ComputeMsRingPath`: the same
  for a jump, from the timed state the ring left on the record's entry, else what those it left
  within `SNAP_MS_SLACK` of it share.
- `ComputeMsLaps`: the timed states a loop went through between a mirror's own and a record's, and
  their tics (`SnapMsStop`, `SnapMsLapWalk`). `ComputeMsEntryOn`: the ring's entry of a state on a
  tic. `ComputeMsSetOnPath`: whether a record's frames run on the recorded path.
- `ComputeMsLappedSlack`: the run-once slack, under the tics since a loop's last pass.
  `ComputeTerminalReentry`: whether an event lets a mirror go from its rest.
- `ComputeMsReachesBranching`, `ComputeMsBranchWalk`: the reach that also enters each target of a
  synced `A_Jump` on the way, on the draw's tic, `SNAP_MS_BRANCH_DEPTH` draws deep. A stale wire's
  hard resync keeps a mirror that walked on past the wire's ended state through such a draw
  (`ms_WalkedOn`): a jumper past a long lead-in is on the branch round 0 drew, which the default
  chain never names, and setting it back froze it until a later record skipped the rounds between
  (netjumpdraw's snap3lag).
- `ComputeMsDiesBefore`: whether a mirror's advance would walk past an `A_Die`
  (`IsServerDeathState`), its state's own or a zero-tic one in the next state's chain. Only the
  server dies of it, so the mirror holds that frame for the death's record: a lost datagram's
  death arrives after the newest tic has moved past it, and the walk on drew the next round's
  branch the dead server never took (netjumpdraw's kill lanes under loss).
- `ComputeMsCouldDie`: whether that `A_Die` can kill the actor, so the hold applies: shootable or
  vulnerable, health above 0 and not spectral. `P_DamageMobj` returns before `DMG_FORCED` for any
  other, so the server's actor walks on, and a held mirror would get no record for up to
  `SNAP_APPEAR_MAX_TICS` (netjumpdraw's undying lane).
- `ComputeShadowVerdict`: the loop census's verdict on a shadow against the wire's state, exact,
  behind, ahead or off-chain, each chain walked `SNAP_SHADOW_WALK` steps by the caller's successor
  function. `ComputeShadowBucket`: the census's gap bucket. `ghost_ShadowScore` advances the shadow
  and counts.
- `ComputeTerminalHold`: whether a mirror resting in a final state the wire's leads to holds there:
  only while the wire moved forward from the last record's state toward the rest, walked
  `SNAP_TERMINAL_WALK` steps. A last record's state that was the rest itself counts as on its chain,
  so a rest ending in `Stop` lets go when the server enters See again.
- `ComputeMirrorAgrees`: whether a mirror on a record's frame already tracks it, either state
  reaching the other within `SNAP_AGREE_WALK` (8) steps. A mirror resting at zero tics never agrees:
  `Spawn()` leaves a zero-tic first frame that only a Tick leaves, which a mirror never runs, so the
  record puts it on the wire's state (the netzerotic scenario).

A mirror's range checks (`computation/mirrorcheck_compute.h`):
- `ComputeMirrorRunsAction`: whether a mirror runs a frame's action, a spawner's or a range
  check's, whose parameters run no special.
- `ComputeMirrorTakesJump`: whether a jump is taken, always for an actor, and for a mirror only
  along a chain that lands.
- `ComputePsprReach`: the tics a psprite layer takes to enter a state along its default chain, or
  -1 where the chain ends, holds or runs past the budget, `SNAP_PSPR_MAXAGE` (8) being the most
  tics a layer is carried at once. `ComputePsprLanding`: the timed state a chain comes to rest in.
  `ComputePsprStood`: the tics a player missed since its last think. `ComputePsprStay`: the tics a
  state takes under `sv_fastweapons`, and `ComputePsprLeft` the thinks those last at double firing
  speed. `ComputeEntriesMissed`: the entries a record's six bits count past the layer's own.
  `ComputeJumpWithin`: whether a jump's number is one a record includes, round the wrap.
  `ComputePsprLoops`: whether a layer stays on its state by itself. `ComputePsprReentered`: whether
  a record on a layer's state says it was entered again. `ComputePsprEntryWalk`: the zero-tic
  states an entry label's chain passes to land on the record's state, or -1. `ComputePsprRaised`:
  whether a record ends a raise still going on here, by `ComputePsprOnChain`. `ComputePsprUp`:
  whether a record has the weapon up, on a shot or past its raise, and `ComputeRaiseWaits` whether
  a raise at its top waits for one that does. `ComputePsprStale`: whether a waiting record is from
  before a switch. `ComputePsprWaits`: whether a layer waits for its
  record. `ComputePsprEntryRuns`: whether an entry's spawners run
  before the weapon is held. `ComputePsprBringsUp`: whether a record brings up the weapon a switch
  told of, one from before it was put away left out.
- `ComputeWalkChain`: `WalkChain`'s walk ([capture.md](capture.md)) over any state key, exactly the
  elapsed tics on, with the skill's Fast and Slow scaling, its flags and `SNAP_WALK_MAX_STEPS`;
  `ComputeWalkTics` gives a state's tics as `AActor::GetTics` scales them, and `ComputeWalkFast`
  whether an actor's Fast states scale, its own `MF5_ALWAYSFAST` and `MF5_NEVERFAST` before the
  skill's.

The wall clamp (`computation/wall_compute.h`):
- `ComputeSweepLine`: `PIT_CheckLine`'s contact test swept along a path: the box overlaps the
  segment's bounding box and straddles its line. The second test alone is the infinite line.
  `ComputeSweepSlab`: the slab narrowing it is built from.
- `ComputeWallPath` (`SnapWallPath`): a pose's path, reach and trace length.
  `ComputeWallProjectile`: whether the lines treat the body as a projectile.
- `ComputeWallContact` (`SnapWallContact`): where the path first touches one line, the engine's
  opening point there and the body's height, or nothing nearer than the line already found.
  `ComputeCentreCrossing`: where the centre crosses a line, for a zero radius, and for a line the
  box already overlaps at the origin, which counts only there.
- `ComputeSweptBox`: the box the path's box sweeps over a stretch of it, whose lines and actors are
  walked a block's length at a time, as the server's missile finds them by its box.
  `ComputeSweepFirstMS`: how much of its cap a record's first sweep looks to; `ComputeSweepShort`:
  whether a mirror now needs the rest. `ComputeStopSearched`: where a sweep that found a stop ends.
  `ComputeTraceBox`: the box a sweep read planes in, its widened path's out to the trace or to the
  last tic step's end, a unit wider, which a later plane move is matched against.
  `ComputeNearerStop`: the nearer of two stops, the lines', the actors' or the planes'.
  `ComputeStopClamp`: a place past its stop held there on its path, z on the arc at the stop's
  time, for a visit and the frame's pose alike.
  `ComputePlaneStop`: where a tic's step first carries the box onto a plane, by plane-impact's
  `ComputeContactBack` on its gap to the plane at the step's ends. `ComputeThingWalks`
  (`SnapThingWalk`): whether a frame walks the actors, on a new record or tic, or as more tics are
  told for a stop on one that wasn't; one on a tic whose frame was lost holds for
  `ComputeThingHold` past the first tic heard after it: the reorder window, the round trip and
  `SNAP_THINGSTOP_SLACK`.
  `ComputeStepOf`: the tic step a place along a path is in. `ComputeThingSteps`: the steps a walk
  looks at, from the first not settled to one past the tic's end. `ComputeThingWalked`: what a walk
  settles, the steps on told tics short of its stop. `ComputeThingNear`: whether an actor, from where
  it is drawn, may meet those steps on any of their tics. `ComputeBoxNear`: the same of one whose
  places on them all lie in a box.
- `ComputePathAlong`: how far along a path a place lies.
- `ComputeSweepCapMS`: the cap a sweep looks to, the reuse's lead past the pose's.
  `ComputeCorridorTouches`: whether a path's box, widened, touches a line along it.
  `ComputeCorridorClean`: whether that left nothing near but the solid stop, so the stops may be
  reused. `ComputeWallContinues`: the whole tics a record's origin lies along the swept path within
  the tolerance. `ComputeStopShift`: a stop moved back by the path gone, or passed.
- `ComputeLineFlagsBlock` (`SnapLineFlags`, `SnapBodyFlags`): whether a two-sided line's flags stop
  the body, and whether it is a railing. `ComputeOpeningBlocks`: whether the opening does.
- `ComputeThingStops` (`SnapThingHit`): whether a projectile stops at an actor in its path, by
  `PIT_CheckThing`'s missile branch, passing a burrowing pair (`ComputeMayBurrow`: a mirror by its
  id's wire bit, `ghost_TakeBurrowing`, as no run reaches it), one body, the shooter's body or,
  with no shooter known, any actor in a chain, a species flag's species (`+MTHRUSPECIES` anything
  for a shooter unknown), the mirror's own ThruBits groups, allies, and a class overriding
  `SpecialMissileHit`.
- `ComputeOverridesMissileHit`: whether a class of that name overrides `SpecialMissileHit`, which
  only Hexen's `Lightning`, `LightningZap` and `MageStaffFX2` do. `ComputeAlliesPass` (`SnapAllies`,
  `kSnapAllyUnknown`, `kSnapAllyNone`): whether shoot-through-allies passes the actor, as
  `IsTeammate` and `IsFriend` have it from each side's player, team, designated team and friend
  player, and while the shooter is unresolved, wherever some shooter could be its ally.
- `ComputeThingContact`: where the path first stands in the actor's box, or its polygon hit shape,
  at a height within the actor's reach (`ComputeBandEntry`: the first time the arc's height lies in
  a band), or nothing nearer than what is already found. A path that starts inside passes, as the
  server's projectile would have stopped there already, and so does one that has left it by `since`;
  one inside it there stops there, and one that meets it only past `until` passes.

The box planes (`computation/boxplane_compute.h`):

- `ComputePlaneSteps`: the tic steps of a path, each starting short of its reach, whose box planes
  the plane stop reads (`SnapStepPlanes`: a step's floor and ceiling at its start and its end).
- `ComputeLineStopsStep`: whether a line's stop lies in a tic step or before it, or within a unit
  past its end, so the step's planes are read at its start and the walk of the steps ends there.
- `ComputeClampPlane`: the floor or ceiling a plane clamp holds a projectile's pose to, the box's at
  the step the pose is in, between that step's ends, or the centre's where higher (lower).
- `ComputePlaneReadFrame` (`SnapPlaneReadCost`): ends a frame's count of reads, into the window's
  total and its worst frame, which the `[snap] extrap clamps` line reports.
- `ComputeKeptMoved`: whether a plane's height or a polyobject's place moved from the value kept,
  which the tic's scan for moved planes keeps.
- `ComputeMovedBoxAdd` (`SnapMovedBoxes`): adds a moved sector's box to a plane-move tic's, merged
  into the kept box it grows least once `SNAP_MOVED_BOXES` (8) are kept.
- `ComputeMovesMeet`: whether a plane-move tic since a trace was walked touched the box its sweep
  read planes in, moved the whole map (a polyobject's move), or is older than the
  `SNAP_MOVED_GENS` (8) kept, which walks it again.

A time freeze (`computation/freeze_compute.h`), over a `SnapFreezeHist`, `SNAP_FREEZE_TICS` (1024)
tics' running counts of the frozen ones:
- `ComputeFreezeReset`, `ComputeFreezeNote`: an empty history, and a tic noted as it runs, any
  skipped since the last as that was.
- `ComputeFreezeFrozen`, `ComputeFreezeCount`: whether a tic was frozen, and how many of a span
  were; one past the newest is as that was, and one before the oldest not.
- `ComputeFreezeMask`, `ComputeFreezeTake`: a record's 32 bits, and a client's history taking them
  over what it held or guessed, in whatever order records come.
- `ComputeFreezeSends`: whether a client's guess since the record it holds is wrong.
- `ComputeFreezeWalk`: whether the level skips a tic its clock comes to, a wrong guess paid back
  (`SnapFreezeDebt`) unless it is a skip too many that `SNAP_FREEZE_OWED` (64) tics went by with.
- `ComputeFreezeDiffers`, `ComputeFreezeOwed`, `ComputeFreezeMended`, `ComputeFreezeRetake`: where
  the mirrors' walk first took a tic otherwise than told since, what a mirror is owed from there to
  its own clock, its frame's tics with that, and the walk as told.
- `ComputeFreezeStep`: whether a mirror's step skips a tic.
- `ComputeFreezeLeaves`: a state's end put back by the tics it was held.
- `ComputeFreezeAgeMS`, `ComputeFreezeThawed`: the frozen part of an age in ms, and a span of tics
  less its frozen ones, for the server's predictions.
- `ComputeFreezeExempt`: whether an actor moves through a freeze, as `AActor::Tick` decides it.

A standing player's height (`computation/stand_compute.h`), over a `SnapStand` a player, read as
[A standing player's height](#a-standing-players-height) says:
- `ComputeStandReset`, `ComputeStandLevel`, `ComputeStandKnown`: an empty ground, a record counted
  as level or not, and whether a record is the one the ground was read for.
- `ComputeStandTurn`: a height turned over for one who hangs, and back.
- `ComputeStandCarry`: the floor read again at a later tic, what its stander is carried by, and none
  at a drop of 9 units a tic or more, where the server's player is left in the air too.
- `ComputeStandsOn`, `ComputeStandsOnTop`: whether a record stands on a floor, by its rounding, the
  floor's tilt and, once level for two records, where a moving floor was `SNAP_STAND_BACK` (4) tics
  back and will be `SNAP_STAND_AHEAD` (2) on; or on a thing's top above it.
- `ComputeStandTake`: takes the record, and gives the height to draw it at.
- `ComputeStandLag`: how far below its place at the tic's end a stander is partway through it.
- `ComputeStandPast`: the height a server rewinds a player to, a stander's own or the wire's.

The players' records (`computation/watchplay_compute.h`), up to `SNAP_WATCH_TICS` (16) each in a
`SnapWatch`, and the one tic they are played at (`SnapPlay`), read as
[The players' played tic](#the-players-played-tic) says:
- `ComputePlayNote`, `ComputePlayTic`: a snapshot's tic, the first played at once, and a client
  tic's play, which skips ahead of what waits past `SNAP_PLAY_BACK`.
- `ComputePlayNext`: the rule for the tic played next, one tic on or two, and the halves of a tic
  drawn ahead of it, `SNAP_PLAY_AHEAD` (2) at most.
- `ComputePlayShown`, `ComputePlayShownNote`, `ComputePlayShownAt`: the tic a play shows everyone on,
  those of the last `SNAP_PLAYS_KEPT` (8) plays, and the one a frame between two of them did, which
  a command tells when nobody moves to tell it by (`ghost_StillTic`).
- `ComputeWatchReset`, `ComputeWatchNote`: a player with none, and a tic's record taken, one after a
  snapshot without them starting again and a tic's second keeping the landing and the view the first
  told.
- `ComputeWatchStep`: the tic a player is shown at after a play, never one before they landed.
- `ComputeWatchMoved`: the player left where a command put them till a newer record comes.
- `ComputeWatchShown`: the player as shown now, a lost tic between its neighbours, and ahead of
  their record as far as the play is.
- `ComputeWatchNewest`: the newest record held, shown yet or not.
- `ComputeWatchHeight`: the height a shown record is drawn at.

The frames that drew a player (`computation/shownlog_compute.h`), up to `SNAP_SHOWN_FRAMES` (4096)
in a `SnapShownLog`:
- `ComputeShownTold`, `ComputeShownFill`: a player's newest place and waiting tics as a tic was
  played, kept for `SNAP_SHOWN_TOLDS` (4) tics, and the frames of that tic given them, as the game
  thread may have played the next before a frame draws.
- `ComputeShownNote`: a frame kept, if it drew the player last asked for and there is room.
- `ComputeShownTake`: what was kept handed over once, a player not kept till now starting with none.

The tic drawn (`computation/drawntic_compute.h`), to which a server rewinds a level-3 client's
shots. A `SnapPast` holds where a player is drawn at each of the last `SNAP_PAST_TICS` (64) tics,
each a tic on from a snapshot's record by the same guess ([lead.md](lead.md)) on the server
(`PlayerPastAt`) and on a client (`ClientPlayerPast`), a standing player at their floor's height on
both. It holds each record's second place too, two tics on, which is where a client drew the tic
after next if the next record was late. So a tic has two places, and each side takes the one the
client says it drew (`SnapAhead`):
- `ComputeAheadNote`, `ComputeAheadIs`: the tics a client drew by the second place, 32 back from the
  last, and whether a tic is one.
- `ComputeAheadWord`, `ComputeAheadOf`: the same as a command tells them, a bit each for
  `SNAP_AHEAD_TICS` (16) tics from two past the one it answers.
- `ComputePastReset`, `ComputePastNote`: an empty history, and a tic's place, over an earlier note
  of the same tic, whose landing stands.
- `ComputePastLanded`: whether a teleport, or turning over, brought the player to a tic's place.
- `ComputePastHang`, `ComputePastHangAt`: the height the place of one who hangs is turned over and
  back by, and the same for a place looked for. A living player's is their body's, so their top
  stays as they crouch. A corpse's is the record's quarter, since ice (`A_FreezeDeath`) stands the
  body up to its full height again, shootable, and a class may name a death height of its own.
- `ComputePastAt`: the place at a tic in sixteenths (`SNAP_DRAWN_STEPS`), between two snapshots' as
  their slide draws it, however far; a step a teleport made is the later's at once.
- `ComputeDrawnPlace`: the tic a shown place falls on along that path, within `SNAP_DRAWN_BACK`
  (8) of the newest, and how far the player moved a tic, 0 for one who stood. One who landed on a
  tic the others were drawn ahead at is off that path, and is read along their own records alone.
- `ComputeDrawnFit`: the one tic a frame's moving players are taken as drawn on, that which puts
  them the fewest units off in all, how far apart theirs were and the most units it puts any off.
- `ComputeDrawnByte`, `ComputeDrawnBehind`: the byte a move command tells it in, one more than the
  sixteenths back from two tics after the one the command answers (`SNAP_DRAWN_AHEAD`), 0 to
  `SNAP_DRAWN_MOST` (254), so from two tics past the answered one to 13.9 behind it. 0 tells nothing.
  It is told from the echo alone, not from the tic's first fill: under jitter a later fill of the
  tic draws players on snapshots one or two tics newer than the first's.
- `ComputeDrawnTell`: what a command tells (`SnapDrawnTold`), the fit's byte for all, and by number
  a byte of their own for each player whose history puts them off where they were drawn on that tic
  by more than the byte rounds. One who stands is told apart only where they stopped, landed or came
  into view after it.
- `ComputeDrawnToldOf`, `ComputeDrawnAheadOf`, `ComputeDrawnOwn`: the byte that tells of a player,
  the tics drawn ahead that go with it, none for one told by their own records alone, and how many
  have a byte of their own.
- `WriteDrawnTold`, `ReadDrawnTold`, `ComputeDrawnKeep`: the same on the wire, the frame's byte, a
  count and two bytes a player after the first byte. The top bit of the frame's says the two bytes
  of the tics drawn ahead follow it, sent only while there are any, and that of a player's number
  that they are told by their own records alone. A server reads every entry the count announces
  and leaves out a number past the players, one it already has, the shooter's own and a byte that
  tells nothing.
- `ComputeOwnReset`, `ComputeOwnNote`, `ComputeOwnReach`: the shooter's own places before each of
  their last `SNAP_OWN_PLACES` (3) commands (`SnapOwnPast`), which client and server note alike, by
  command and not by tic, as commands may land two to a tic; and how far back they reach, 0 after a
  teleport or a spawn, two tics (`SNAP_OWN_MOST`) at most.
- `ComputeOwnByte`, `ComputeOwnTaken`: the byte a command tells of how long before it its last frame
  was drawn, in sixteenths of a tic, and as a server takes it.
- `ComputeOwnShift`: from the shooter's newest place to the one that frame showed them at.
- `ComputeFrameBack`: the tics from a frame drawn partway through its tic to a command's start.
- `ComputeDrawnTakes`: whether what a command tells is the server's to take, all of it over the last
  one's, one with the last command's tic included.
- `ComputeDrawnCount`, `ComputeDrawnCountTold`, `ComputeDrawnText`: what `fua_csnap_drawn` prints,
  each command's fit and then what it tells, read back as the server reads it.

The teleport (`computation/teleport_compute.h`):

- `ComputeTeleportSends`: whether a move goes out as `SNAPEV_TELEPORT`, `P_Teleport`'s always and a
  script's unless the same actor moved by one within `SNAP_TELEPORT_SERIES_TICS` (4) before it.
- `ComputeTeleportGoesTo`: whether one goes to a client: inside the cull, and a player's from any
  distance, as nothing else lands them.
- `ComputeTeleportReached`: whether a position on a tic stands at or past the teleport told.
- `ComputeTeleportSplits`: whether two positions straddle it, which the dated-ahead pair and the
  slide's step are never drawn across.

## Settings

All client only. Archived: `fua_csnap_collide` (on), `fua_csnap_collide_dist` (512 units),
`fua_csnap_rendercull` (on), `fua_csnap_cull_near` (3000 units), `fua_csnap_cull_far` (6000 units),
`fua_csnap_views` (16: the most places those are measured from, 1 the camera alone).
Unarchived: `fua_csnap_localanim` (3: the tiers below it animate, 0 none), `fua_csnap_smooth_step` (32 units a
tic; 0 off), `fua_csnap_smooth_nonballistic` (1 unit, for turning or unproven missiles, bodies being
held; 0 off), `fua_csnap_smooth_ballistic` (0, for ballistic missiles; the census still counts at
0), `fua_csnap_smooth_entities` (1: remote players; 0 none, 2 all; a held ghost outside it slides
over its tic, as stock), `fua_csnap_recmirror` (record one drawn-state change in N to a client
recording; 0 none), `fua_csnap_loopcensus` (off; the loop-hint census's shadow state machines),
`fua_csnap_missileprobe` (off; the missile probe), `fua_csnap_leavelog` (off; a log line for each
mirror whose ghost leaves, held or not, and each one dropped, with its newest record and how a hold
ended), `fua_csnap_pauselog` (off; a log line for each mirror drawn still on a frame its pose moved,
once a fill, and for each missile held at its carry's end, with what each was placed by),
`fua_csnap_noskip` (off; every pass with nothing new run in full), `fua_csnap_wallreuse`
(1 unit, up to 8, that a record may stray from the path last swept and reuse its stops; 0 sweeps
every record in full), `fua_csnap_heldcheck` (off; held frames checked against a second sample),
`fua_csnap_fullpass` (off; every packet pass run in full), `fua_csnap_passcheck` (off; each packet
pass checked against a full one), `fua_csnap_packetanim` (off; animation advanced on every pass),
`fua_csnap_planelocal` (on; a plane move walks again only the traces whose sweep read planes where
it moved; off, every trace on any move), `fua_csnap_rest` (on; a tic fill passes over the mirrors at
rest), `fua_csnap_restcheck` (0; one rest in so many checked against a visit).
Of these only `fua_csnap_recmirror`, `fua_csnap_loopcensus`, `fua_csnap_missileprobe`,
`fua_csnap_leavelog`, `fua_csnap_pauselog`, `fua_csnap_noskip`, `fua_csnap_wallreuse`,
`fua_csnap_heldcheck`,
`fua_csnap_fullpass`, `fua_csnap_passcheck`, `fua_csnap_packetanim`, `fua_csnap_planelocal`,
`fua_csnap_rest` and `fua_csnap_restcheck` are dev-mode tools; the rest set how the game looks,
which is a player's choice on any server. Stock's `nomonsterinterpolation` draws a walking
monster's steps as they land, and `cl_capfps` draws every actor at its tic's end; the recorder logs
both.

`fua_csnap_ghostinfo [n | class]` prints what the client holds for the nearest ghosts, or for every
ghost of one class.

`fua_csnap_drawn [reset]` prints how far behind the newest snapshot the last frame before each move
command drew the players, and, where two or more moved, how far apart theirs were and the most units
one value put any of them off: one who starts from rest is drawn from up to four tics back, where a
steady runner is not. Then the move commands that told of one: how many players they told apart, on
average and at the most, those with a tic past the byte's reach, those on a tic drawn ahead of its
record, and the most units any player stood off as told, as the server reads it.

## Rules that must hold

- **A mirror never plays.** No action function runs on it except the spawners, synced `A_Jump`
  frames and range checks `MirrorSpawnAction` allows; it takes no damage, is never removed by
  gameplay, and blocks only.
- **The ghost frame runs before the copy is taken.** `FillNow` calls it ahead of its walk, so the
  copy the renderer draws holds this frame's mirrors; called after, every mirror would be a frame
  stale.
- **Mirror pointers are not dereferenced after teardown.** `LevelUnloaded` drops them blind, which
  is why the id list is kept rather than derived.
- **Pinned until destroyed on purpose.** A mirror holds `OF_Fixed` from creation, cleared only right
  before its `Destroy`.
- **Unlink before changing the blockmap flags.** `UnlinkFromWorld` is gated on `MF_NOBLOCKMAP`, so
  setting the flag first strands the actor in the blockmap.
- **A relink that skips the sector lists still has to free them.** `MF_NOSECTOR` makes `LinkToWorld`
  skip `touching_sectorlist`, so the list the unlink saved is freed explicitly or the actor stays in
  every sector's touching list.
- **Clear only the flags this file added** to a hidden actor; clearing one the class owns relinks it
  into a list nobody removes it from.
- **List surgery happens in the frame loop**, never on the packet path.
- **Animation runs on tics, per mirror.** A frame delta would animate a far mirror at half its
  speed.
- **Keyed by id, lives one map.** Every per-id table is cleared at a level change, since the next
  map reissues the ids -- the property sets with them.

## Engine hooks

The stock call sites, each a `[Kaori-Chani]` line but the bridge's, ACS handles' and sticky's.
Thirty-one files call this header:
- `features/gamecopy/gamecopy.cpp`: `GhostFrame` in `FillNow`, and `GhostFillTaken` after its actor
  walk, `GhostPoseFrame` as its frame pose source, and `MirrorPlayerNum` in the sprite path for a
  player mirror's skin.
- `p_pspr.cpp`: `TakeToldButtons` and `SettlePsprites` in `P_MovePsprites`, either side of the
  layers' step, `RecordsFire` before its shots from Ready, `TakeToldJump` in `P_SetPsprite`
  after a state's action and `NoteWeaponState` before it, `NoteWeaponRaise` in `P_BringUpWeapon`,
  and `RaiseWaits` in `P_RaiseWeaponStep`.
- `mcp_rpc.cpp`: `MirrorCount`, `MirrorAt` and `MirrorPlayerNum` in `world.actors`, a
  `[Doruk-Aksoy]` line; `NetIDOf` in `world.quakes`, so a quake on a mirror lists its snapshot id;
  `StandingMirrorAt` in `state.actors` and `perf.counters`.
- `features/crosshair/crosshair.cpp`: `ShownFlagWord` and `MirrorPlayerNum` in the view sweep, which measures and
  names what is drawn; `features/dynlights/a_dynlight.cpp`: `ShownFlagWord` for whether a light's owner has
  `MF5_NOINTERACTION`, by which the light stands lower or higher on it.
- `features/acs-handles/acshandles.cpp`: `ActorBehindMirror` in `HandleFor`, which gives a mirror's actor
  the handle instead (a `[Doruk-Aksoy]` line), unless `MirrorStandsIn` names the mirror itself;
  `MirrorCount` and `MirrorAt` in `ForgetSlots`, which clears every mirror's slot, and
  `GiveMirrorsSyncKeys` in `ResetTable` after it (a `[Doruk-Aksoy]` line).
- `features/acs-parity/acsparity.cpp`: `ActorForNetID` for `SetActivatorByNetID` and `NetIDOf` for
  `GetNetID`, which `p_acs.cpp` asks through `acsparity::ScriptNetID`; `StandingMirrorAt` and
  `MirrorIsDead` in `Proximity`, after its thinker walk; `NoteScriptLook` in `SetTranslation`.
- `features/acs-queries/acsqueries.cpp`: `MirrorStandsIn` in a query's match, and `MirrorCount` with
  `StandingMirrorAt` in `FindActorsOfClass`.
- `p_acs.cpp`: `CountStandingMirrors` in `ThingCount`'s walk with tid 0, and `NoteScriptLook` at
  the end of `DoSetActorProperty`; `p_lnspec.cpp`: `NoteScriptLook` in `Thing_SetTranslation`.
- `features/actor-refs/netrefs.cpp`: `MirrorForNetID` and `MirrorStandsIn` for the actor a net ref names,
  `MirrorMayEnter` for whether it waits, and `NetIDOf` for `RefNetID`; `features/actor-refs/actorindex.cpp`
  installs `SetMirrorIndex`, which `ghost_TakeCarried` calls with each id's carried actor index, so a
  new or remade mirror holds it before its first client script. A player's goes to its pawn, never to the
  mirror over it, as a script's reference names the pawn.
- `features/actor-refs/tidreport.cpp`: `MirrorCount` with `StandingMirrorAt` in `fua_tids`, which lists the TIDs
  this machine's actors hold (diagnostics builds).
- `am_map.cpp`: `CountStandingMirrors` in `AM_drawKeys` and `fua_dev_automapkeys`, after their
  thinker walks.
- `p_teleport.cpp`: `FirstStandingMirrorIn` in `SelectTeleDest`, after its walk of each tagged
  sector.
- `thingdef/thingdef_codeptr.cpp`: `MirrorAimRef` in `ZX_SpawnProjectile`, for a moving missile
  mirror with no target and a mirror aiming at a player.
- `features/gldefs/gldefs.cpp`: `MirrorCount` and `MirrorAt` in `gl_DeleteAllAttachedLights` and
  `gl_RecreateAllAttachedLights`, after their thinker walks; `ActorBehindMirror` in `gl_AttachUserLights`,
  so a mirror shows the lights DECORATE attached to its legacy copy (a `[Doruk-Aksoy]` line).
- `features/attach-light/attachlight.cpp`: `MirrorForNetID` in `Relight`, which attaches a mirror's lights again
  with its legacy copy's (a `[Doruk-Aksoy]` line), and installs `SetMirrorLights`, which sets a
  mirror's list from its property set (`MirrorLights`).
- `features/acs-traces/acstraces.cpp`: `MirrorStandsIn` in `fua_LineTrace`'s decision and a rule
  tracer's, which pass only a mirror with a legacy copy.
- `mcp_rpc.cpp`: `TakeShownFrames` in `player.shown`.
- `features/gamecopy/gamecopy.cpp`: `NoteShownFrame` and `NoteShownPlayer` in `NoteShownPlayers`,
  which each frame's start hands the places it shows every player at, the local one too.
- `cl_commands.cpp`: `DrawnTics` in each move command, the tics the last frame before it showed the
  players on (`ghost_ListShown`; from the mirrors where no frame was drawn in `SNAP_DRAWN_BACK`
  tics), back from the server tic the command answers, and how long before it that frame was, kept
  with the command for its backups and written by `WriteDrawnTold`.
- `sv_main.cpp`: `ReadDrawnTold` in `ClientMoveCommand`, and `ComputeDrawnTakes` in its `process`,
  which keeps them beside the tic. `unlagged.cpp`: `ComputeDrawnToldOf` and `ComputeDrawnBehind` in
  `UNLAGGED_DrawnTic`, which reads each player's tic from them; `ComputeOwnNote` and
  `ComputeOwnShift`, by which a shot starts where the shooter's screen showed them; and
  `RewindShownPlayers`, `RestoreShownPlayers`, `RewoundOffset` and `ToldOwnBack` around a client's
  own trace, which so meets what the server's will.
- `p_map.cpp`: `ClientShotHit` in `P_LineAttack`, which counts a client's own trace and hands
  `fua_unlagged_report` the hit's snapshot id, `DrawnPlayerActor`, by which the report places
  the other players, and `ShownAtCommand`, where the last frame before the shot's command did;
  `MissilePassesOwnCopy` in `PIT_CheckThing`'s shooter test, only for a hidden copy.
- `g_game.cpp`: `SeenFrom` in `G_FinishChangeSpy` and `PlayerSeenFrom` in `ChangeSpy`, asked by
  `st_hud.cpp`'s `HUD_GetViewPlayer` too.
- `cl_main.cpp`: `ShotWeaponClass` in `WeaponRailgun`'s `Execute`; `ForgetScriptLooks`,
  `NoteBodyLeft`, `PlayerSeenFrom` and `TakeHead` in `SpawnPlayer`'s, `TakeHead` in `FuaPlayerHead`'s; `PlayTic` and `PlacePlayed` in `CLIENT_TickCommandBuffers`, and
  `PlaceCopies` after it in `CLIENT_Tick`; `TakeWatchedView` in
  `UpdatePlayerExtraData`'s `Execute`, whose body is `CLIENT_ApplyWatchedView`; and `PlayerMoved` in
  `TeleportThing`'s and `SpawnPlayer`'s;
  `LevelUnloaded` at the connection's map load (`SVCC_MAPLOAD`), on quitting a
  network game and at a map change; `GhostsFromNetwork` when snapshot traffic starts and stops;
  `CosmeticEvents` for `SVC2_SNAPCOSMETIC`; `ResolveThroughMirror` in the client's actor lookup;
  `ActorForNetID` and `DeferUntilMirrorFor` for `client_EarthQuake`'s centre and
  `client_SetCameraToTexture`'s camera; `StopMirrorSounds` for `SVC2_STOPALLSOUNDSONTHING`;
  `TakeDefaultSkybox` for `SVC2_SETDEFAULTSKYBOX`; `TakeSectorSkybox` for
  `SVC2_FUASECTORSKYBOX`; `KeepSoundStart`, `KeepSoundStop`, `KeepSoundVolume` and
  `KeepSoundPitch` in the `Execute` of those five sound commands, for an actor not found;
  `KeepModelText` in `FuaThingModelData`'s `Execute`, with `CLIENT_TakeModelText` beside it;
  `ForgetPlayerWeapon` in `DisconnectPlayer`'s, `NoteWeaponSwitch` in `SetPlayerPendingWeapon`'s
  and `WeaponChange`'s, and `OnWeaponJump` in `FuaPlayerWeaponJump`'s;
  `DeferUntilMirror` in the `Execute` of
  `ACSScriptExecute`, `ACSSendString` and `SetPlayerCamera`, and `DeferUntilReady` in
  `FuaACSScriptExecuteRefs`'s (features/actor-refs); `RespawnBehindMirror` for an item
  respawn behind a mirror; and `NoteServerPuff` in the `Execute` of `SpawnPuff` and
  `SpawnPuffNoNetID`.
- `features/sticky/sticky.cpp`: `ActorForNetID` for a stuck actor's host, so a client keeps it on the
  host's legacy actor or, without one, its mirror, and `SetMirrorPose` to pose a stuck mirror (each a
  `[MGOOOOOO]` line); `MirrorForNetID` for the mirror a hidden host is drawn as, and `SetMirrorsPosed`
  to follow it (`[Doruk-Aksoy]` lines).
- `p_setup.cpp`: `LevelUnloaded` in `P_FreeLevelData`.
- `features/decorate-uzdoom/footsteps.cpp`: `DrawnPlayerActor` in `MakeFootsteps`, for a player's
  speed and floor contact, which at level 3 only the mirror holds.
- `thingdef/thingdef_codeptr.cpp`: `MirrorRunsAlone` and `MirrorTakesJump` in `DoJump`, `DrawnPlayerActor` in the range
  checks' `NoPlayerNear`, which measure a remote player from its mirror from level 2,
  `ScriptActivator` in `A_ClientsideACSExecute`, whose script finds the mirror's user variables on
  the copy behind it, and `NoteOwnPose` in `A_FaceConsolePlayer`.
- `p_acs.cpp` and `p_things.cpp`: `NoteOwnPose` where a script moved or turned an actor.
- `p_mobj.cpp`: `MirrorSpawnAction` in `AActor::SetState`, for each state a mirror enters while
  its spawners run, a jump's included, `MirrorTakesTurn` and `MirrorOutlivesEnd` for one at its
  actor's end ([ended.md](ended.md)), beside the hidden actor's early return in
  `AActor::Tick`, and `NotePredictedPuff` at a client's return from `P_SpawnPuff`.
- `cl_pred.cpp`: `CensusScope` around the prediction replay's `P_PlayerThink` and the pawn's `Tick`
  in `client_predict_DoPrediction`.
- `p_tick.cpp`: `CensusScope` around `DThinker::RunThinkers` and `P_RunEffects`, and
  `RunEarlyCalls` and `SolidAhead` before the thinkers run.
- `g_shared/a_artifacts.cpp`: `ServerTellsFreeze` before each change `APowerTimeFreezer` makes to
  the level's flag.
- `features/gameloop/loop.cpp`: `CensusScope` around `G_TickerPlaysim` and the per-tic `NetUpdate`.

The mirror guards elsewhere -- no damage in `p_interaction.cpp`, no crushing in `p_map.cpp`, the
collision in `PIT_CheckThing`, and in `p_map.cpp` no teleport block or telefrag (`P_TeleportMove`,
`P_PlayerStartStomp`), no use (`P_UseTraverse`), no push by a mover (`P_FindAboveIntersectors`,
`P_FindBelowIntersectors`) and no standing on a thing (`P_TestMobjZ`) -- are tests of
`NETFL_MIRROR` and `STFL_SNAPGHOSTHIDDEN`, not calls here. The removal guard in `p_things.cpp` is a
call, `MirrorRemovedByScript`, through `capture.h` ([capture.md](capture.md)).

Inside the module: `apply.cpp` calls `HideEnteredLegacy` and the fold; `capture.cpp` forwards the
cosmetic spawn, first tick and destroy, and declares `CatchUpHoldsSound`, which is defined here;
`movers.cpp` resolves a point pusher's source with `MirrorForNetID`.

## Tests

No self-test block for the mirrors: they need a level. The nothing-new skip has three checks:
`fua_snap_selftest`'s ghost-input stamp block calls each writer that bumps the stamp, with inputs
that change nothing else, and fails one the stamp didn't move for, or a sound command that would
move it; `tools/snapshot/ghostinput_check.py` (with its own tests) holds the client's calls to the
two lists; and the lane `tools/fuactl/scenarios/netsplitskip.mjs` splits each tic at the server
(`fua_snap_debug_chunkdelay`) and alternates the client between `fua_csnap_noskip` on and off,
reading the passes with nothing new run with it on and skipped with it off, `ghostMS` a tic lower.
The lane `tools/fuactl/scenarios/netplanewalk.mjs` fires slow missiles down six lanes, one over a
lift, with a lift and a crusher moving in a room apart, and alternates `fua_csnap_planelocal`: the
walks for a moved plane a tic with it on must stay under a quarter of those with it off.
The lane `tools/fuactl/scenarios/netposeframe.mjs` runs a wandering walker, actors a script steps 20
units every 4 tics, removes mid-glide and spawns again, straight missiles and a charging Lost Soul
before threaded clients that smooth every entity's steps, at LAN and 40 ms: no missile's, charge's
or leave's mirror may be drawn still on a frame its pose moved. Its burst config holds a client's
packets past a leaver's cycle and releases them at once, and every leave after it must go at its
record; its shot configs, inline and on the game thread, have the player fire a lane gun a shot a
tic, in windows the shot log holds, through a target a script steps once and removes a tic later,
the smoothing still owing, and no shot inside the target's hold may hit it.
The lane `tools/fuactl/scenarios/netstallwalk.mjs` has a fast player run at a solid monster through
a stall of 1.2 s, begun outside the band: none of the tics made up after it may have them inside.
The lane `tools/fuactl/scenarios/netleftonce.mjs` has things set a variable, run a client script
that reads it and make an effect, then rest, while one client stands still for 3.2 s and before
another joins: each runs them once, the script reading the value set.

The lane `tools/fuactl/scenarios/netstallmarks.mjs` holds a client still for 1.2 s, four times, by
monsters that make effects in turn: it must make each the other client does, once.
The lane `tools/fuactl/scenarios/netstallclock.mjs` holds one still for eight seconds from early in
a time freeze: it must then make the monsters' effects when the other client does.
The lane `tools/fuactl/scenarios/netfreezeacts.mjs` has a monster act on each tic of a loop
through two freezes and their blinks, its clients' packets up to 200 ms late: each once a loop.
The lane `tools/fuactl/scenarios/netclimbframes.mjs` has actors make effects as they go straight
up, each at the height the server's was at on its tic, one as soon as its climb begins.
The lane `tools/fuactl/scenarios/netlapframes.mjs` has trails, barrels and monsters go round a loop
an `A_Jump(256)` closes, laps of 1 and 3 tics: each lap's two effects once and within a tic of the
server's. `tools/fuactl/scenarios/nettwojumpframes.mjs` has two jumps to one label a tic apart.
The lane `tools/fuactl/scenarios/netplayerheight.mjs` has a player stand between two whole units, on
a bridge half a unit high and on a slope, climb and go down one, ride a slow, a fast and a sinking
lift and step off a ledge: an observer must draw them on the floor it has, its steps on a floor and
a lift even and none going back. A slope's uneven steps, a hover, stairs and a jump it only reports.
Hung from a ceiling half a unit off a whole one, still and running, they must be on it as closely.
`tools/fuactl/scenarios/netreversegravity.mjs` hangs one from a waggling ceiling.
The lane `tools/fuactl/scenarios/netweaponframes.mjs` has the observer watch a player hold fire
through states of 1, 2, 4 and 7 tics, on a clean and a jittered link: its holds must be off their
states' lengths by less than half a tic each on average, one at most by 2 or more. It gives how many
of each length were held exactly, never shown or off by two tics or more. Legacy runs the weapon by
its own clock, so is exact.
The lane `tools/fuactl/scenarios/netpawnfollow.mjs` has a player run, stop and crouch before an
observer who first doesn't watch them, then does: the player's own actor on the observer's client
must have the server's speed, none at all once they stop, the server's height, and the view height a
client's script reads (`GetActorViewHeight`), and no more than a quarter of their steps may be
uneven, the pawn's or the screen's, on a clean and a jittered link. The screen's run is as the
frames showed it (`player.shown`), reported too: the place at each quarter tic, between the frames
either side, how many steps from one to the next are uneven or hardly move, the frames that went
back, and how many tics the place is behind the server's player at that moment, by the clock both
machines are read with. That figure moves by up to a tic between sessions with when in the client's
tic the packets come in, so from level 2 what is judged is how far the place is behind the newest
snapshot as its tic was played, by the middle of a tic no more than the tics waiting then: drawn on
the record played it would be half a tic more, a tic on from it half a tic less. A client's script
logs where it reads the player each tic too, and must read them where that tic leaves their actor.
From level 2 and at 60 ms of jitter no more than 2% of the screen's steps may hardly move, over both
runs, where legacy, whose pawn is put back after a gap, is only reported.
The lane `tools/fuactl/scenarios/netfastplayer.mjs` has a script run a player at 40 units a tic,
then drop them from 7,000 units up, as an observer's screen draws them at 144 frames a second: they
may stand still for no more than a quarter of its quarter tics, where one drawn at each step's end
at once stands for about half. Then the script runs them at the far wall and back eight times, and
no frame may have them more than 1.5 units into it.
The thirteen units are GoogleTest files under the 100% line gate:
- `computation/missileprobe_compute_test.cpp`: the turn test on each axis and over the law's tics;
  a stop as the first still record after a moving one, with nothing after it; Death taken once;
  gravity counted once a mirror, the law bits either way; flight records read straight, off-class
  and after a turn, the turn's own aside; the marks taken once; a trail only from the stop to
  Death; settling; finishing with Death with the stop, after it or never, each clear and a trail;
  the drawn places kept half a tic apart, the oldest out; the drawn place interpolated, exact, the
  nearer within a tic, or none; and the four lines.
- `computation/shot_compute_test.cpp`: a server spawn counted only when its class was predicted in
  the window (`ComputeShotPuffCandidate`), a server puff doubling the predicted one it lands on,
  class, place and time each refusing a pair at its edge, and each predicted puff pairing once,
  oldest first (`ComputeShotPuffPair`).
- `computation/follow_compute_test.cpp`, the parts this page owns: a standing mirror linked as its
  class is and one beside a legacy copy only while solid (`ComputeMirrorLinked`), a corpse's life
  bits cleared and a raised one's put back (`ComputeMirrorLifeFlags`), `MF_FRIENDLY` taken only
  where the server carries it (`ComputeMirrorCarriedFlag`), the box scan only for a walker above its
  centre's floor (`ComputeMirrorFloorScan`), and a script's removal hiding a present ghost's mirror
  until it leaves or a new occupant enters, a re-sent enter keeping it (`ComputeMirrorHidden`).
- `computation/earlycall_compute_test.cpp`: a resolved call running now, an unresolved one waiting
  up to the cap (`ComputeEarlyCallQueue`), and a waiting call's fate: an actor found winning, a
  departed id or stopped traffic running with none, and neither bound alone expiring it
  (`ComputeEarlyCallFate`), and a keyed call dropping only waiting calls of its own key
  (`ComputeEarlyCallSuperseded`).
- `computation/wall_compute_test.cpp`: the wall sweep (a long wall, a jamb passed, a segment's edge
  and miss, a reversed, slanted or zero-length segment), the path and contact, and the line and
  opening tests. One branch is never taken: a projectile reaches the line's projectile test only
  when that flag is set. The reuse: the sweep's lead, the widened corridor beside, across, past
  and behind the path, a clean sweep's cases, a record whole tics along or off the path, past the
  lead, slower than the tolerance or behind, a stop moved back or passed, and the box a sweep read
  planes in, out to its trace or its last tic step; and the stop clamp, short of a stop, at it,
  past it and with none.
- `computation/boxplane_compute_test.cpp`: a path's steps, the floor and ceiling a clamp holds a
  pose to (no steps, a step-up, past the last step, a slope, the centre's held past the box's),
  a window's reads and worst frame, a kept value that moves, a moved box kept then merged where it
  grows least, and a plane move meeting a trace's box only where it touches.
- `computation/freeze_compute_test.cpp`: a history's gaps, its wrap and its start again a whole
  length off; records rebuilding the server's in any order, over losses and copies; the sends at a
  freeze's and a thaw's first tic; a walk two tics ahead ending where the server's does, and one
  told of a freeze after it ended; a state's end, an age and a span over frozen tics; and the
  exempt.
- `computation/drawntic_compute_test.cpp`: a place at a tic, between two, over a missed snapshot,
  past either end and through the wrap; a teleport landing and a far step not, and one who turns
  over; one at 40 units a tic
  rewound to where each part of their slide drew them; the tic a drawn place
  falls on, for a runner, one standing, one starting and one just landed; a fill's one tic; the byte
  at each end; a client's drawing told and rewound to within half a step; and who is told apart, a
  starter beside a runner, and one who stopped, landed or came into view; and the shooter's own
  place at each step back, one teleported, and the frame's byte at each end; and which tics a
  teleport brought a player to (`ComputePastLanded`); and the tics drawn ahead kept and told, a shot
  on one rewound to the guess that drew it, and one who landed on one told by their own records;
  and a hung corpse where its record has it, whatever its body's height, with no landing as it dies.
- `computation/stand_compute_test.cpp`: a rounded record on a floor and a slope and in the air; a
  ledge stepped off; a floor carrying its stander over one tic and several, and letting go at a fast
  drop; a moving floor met ahead of the record and behind it, a jump's top not; a thing's top; the
  server's height; a ceiling carrying who hangs from it, and both sides at one height there at any
  crouch; and, through the fold, a rider on a floor at every tic, records late or not.
- `computation/watchplay_compute_test.cpp`: records played one a tic, at most one left over while
  they come unevenly and none once steady, the same tics as legacy's own buffer; a lost tic between
  its neighbours; a gap run on over, its tic given back by halves or not where two come, a burst and
  a landing after one, and a minute of jitter with nobody still; a landing, for that player alone;
  a command's move; one away for a snapshot; a
  stander's height; a stall skipped over; and, over jittered and stalled links, no frame drawing a
  player further back than `ComputeDrawnPlace` finds.
- `computation/shownlog_compute_test.cpp`: a player's frames kept once asked for, each given once,
  nobody else's, another player starting it again, those past its room counted, and a frame given
  the newest place of the tic it drew and no other's.
- `drawntic_wire_nettest.cpp`: what a move command tells on the wire, with and without tics drawn
  ahead, a bad entry of each kind left
  out with the rest in place, the most a count can say, and a packet cut off at each byte.
- `weaponjump_wire_nettest.cpp`: a told jump's command, its bytes, every state a word can name and a
  command cut short.
- `computation/teleport_compute_test.cpp`: a teleport sending always, a script's move sending
  unless it continues a series, a player's going out from past the cull, a position reaching the
  teleport on its tic, and a pair splitting
  only across it.
- `computation/smooth_compute_test.cpp`: the population, a stepped step, a lost record, a teleport,
  an extrapolated cap and correction; the paths (tracking unsmoothed, a reset, the census's buckets,
  past and reversed counts, each axis of the retained part); smoothing at 0 (drawn on the target,
  each correction a snap in its cell, the same inputs folding at 1, an owed offset cleared as one
  counted snap, nothing counted for an unsmoothed stepped ghost or a reset); the input fields read
  from a pose with each kind and a cell's text; by kind (a body and a turning missile at 1 and a
  ballistic missile at 0 given one correction, a kind change clearing an owed fold as a snap in the
  new kind's cell, the size buckets, and the off-course counts either side of 15 and 45 degrees);
  and the slide (who slides at each population, a frame held between tics and moved at a new one,
  the snap distance at and past its edge, and a walker at four frames a tic updating every tic and
  every two); and the frame pose's kinds, a frame's measure against the last, its counts and cell.
- `computation/anim_compute_test.cpp`, keyed by int: the mirror spawn ring (an empty ring, re-entry,
  the wrap, the window and an endless state), a fresh ring not seeded to the early test, empty or
  not, where a gap's re-seed is, a seed into its death chain read as a hit, and the shadow verdict
  (each bucket's edges, and each verdict over a loop, a chain that ends, a state with no successor
  and the walk's last step). The psprite walks run over a weapon's layer graph: the reach through
  zero-tic and held states, the entry walk's landing, where a chain comes to rest, which states
  loop on themselves, a stay entered again at each edge, a stay under `sv_fastweapons` and at double
  speed, the entry count and a jump's number round their wraps, which records end a raise, which
  layers wait for one, and which entries run on a weapon not held. The appearance walk
  lands round a loop, ends, holds, hits its bound and flags a random state; a Fast or Slow state
  walks its own tics where the skill leaves it, and its scaled tics where not. The rotor's skips,
  before the sample and after it, the nothing-new test, the packet pass's and the animation's each
  take every input's edge.
- `computation/segtime_compute_test.cpp`: an empty mark's cost as its run's span over its marks,
  across a tick coarser than one, nothing for no marks or a span below 0; a part losing its marks'
  cost, never below 0.
- `computation/rest_compute_test.cpp`: what keeps a mirror awake, one thing at a time; the caps of
  mirrors asleep together spread over 32 tics, for ids near and far apart; a rest's end at its
  frame's or its cap, across a clock that jumps; the tics paid; a check on any tic of a rest, one
  rest in its share; the tiers' and the solid band's hysteresis; each field the check compares.

`fua_csnap_analyze` reproduces the sampler and smoothing against a recording, without mirrors
([csnap_replay.md](csnap_replay.md)); live, the `[snap] ghostframe`, `[snap] localanim`, `[snap]
mirror spawns`, `[snap] cosmetic events`, `[snap] point sounds`, `[snap] extrap clamps`, `[snap]
held frames`, `[snap] packet passes`, `[snap] rests`, `[snap] properties`, `[snap] smoothing`,
`[snap] smoothing by kind`, `[snap] frame pose` and `[snap] shots` lines report what the mirrors
did, and `fua_csnap_ghostinfo` separates a ghost the server is not updating from one this client is
not drawing.
