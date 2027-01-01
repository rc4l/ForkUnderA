# capture: the server's snapshot tick

Covers: src/zandronum/src/features/net-snapshot/computation/filename_compute.h, src/zandronum/src/features/net-snapshot/computation/filename_compute.cpp, src/zandronum/src/features/net-snapshot/computation/filename_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/jumpdraw_compute.h, src/zandronum/src/features/net-snapshot/computation/jumpdraw_compute.cpp, src/zandronum/src/features/net-snapshot/computation/jumpdraw_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/unwalk_compute.h, src/zandronum/src/features/net-snapshot/computation/unwalk_compute.cpp, src/zandronum/src/features/net-snapshot/computation/unwalk_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/dirtycls_compute.h, src/zandronum/src/features/net-snapshot/computation/dirtycls_compute.cpp, src/zandronum/src/features/net-snapshot/computation/dirtycls_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/proptell_compute.h, src/zandronum/src/features/net-snapshot/computation/proptell_compute.cpp, src/zandronum/src/features/net-snapshot/computation/proptell_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/propcensus_compute.h, src/zandronum/src/features/net-snapshot/computation/propcensus_compute.cpp, src/zandronum/src/features/net-snapshot/computation/propcensus_compute_test.cpp, src/zandronum/src/features/net-snapshot/capture.h, src/zandronum/src/features/net-snapshot/capture.cpp, src/zandronum/src/features/net-snapshot/report.h, src/zandronum/src/features/net-snapshot/report.cpp, src/zandronum/src/features/net-snapshot/computation/budget_compute.h, src/zandronum/src/features/net-snapshot/computation/budget_compute.cpp, src/zandronum/src/features/net-snapshot/computation/budget_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/law_compute.h, src/zandronum/src/features/net-snapshot/computation/law_compute.cpp, src/zandronum/src/features/net-snapshot/computation/law_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/catchup_compute.h, src/zandronum/src/features/net-snapshot/computation/catchup_compute.cpp, src/zandronum/src/features/net-snapshot/computation/catchup_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/cosmetic_compute.h, src/zandronum/src/features/net-snapshot/computation/cosmetic_compute.cpp, src/zandronum/src/features/net-snapshot/computation/cosmetic_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/flags_compute.h, src/zandronum/src/features/net-snapshot/computation/flags_compute.cpp, src/zandronum/src/features/net-snapshot/computation/flags_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/skybox_compute.h, src/zandronum/src/features/net-snapshot/computation/skybox_compute.cpp, src/zandronum/src/features/net-snapshot/computation/skybox_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/modeltext_compute.h, src/zandronum/src/features/net-snapshot/computation/modeltext_compute.cpp, src/zandronum/src/features/net-snapshot/computation/modeltext_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/trail_compute.h, src/zandronum/src/features/net-snapshot/computation/trail_compute.cpp, src/zandronum/src/features/net-snapshot/computation/trail_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/legacy_compute.h, src/zandronum/src/features/net-snapshot/computation/legacy_compute.cpp, src/zandronum/src/features/net-snapshot/computation/legacy_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/fade_compute.h, src/zandronum/src/features/net-snapshot/computation/fade_compute.cpp, src/zandronum/src/features/net-snapshot/computation/fade_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/entryage_compute.h, src/zandronum/src/features/net-snapshot/computation/entryage_compute.cpp, src/zandronum/src/features/net-snapshot/computation/entryage_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/detour_compute.h, src/zandronum/src/features/net-snapshot/computation/detour_compute.cpp, src/zandronum/src/features/net-snapshot/computation/detour_compute_test.cpp

## Responsibility

Everything the server does once per pump that is the same for every client: the world capture, the
decisions about what the legacy protocol stops sending, mover capture and mover sounds, cosmetic
events, snapshot sounds, the property slots, the `.zsnap` recorder and the `[snap]` report. What
each client is sent, and when, is the per-client pass in `clienttrack.cpp`
([clienttrack.md](clienttrack.md)), which this file calls once per client per pump. The design
behind it: the design doc's [Snapshot protocol](design.md#4-snapshot-protocol), [Interest management
and bandwidth](design.md#5-interest-management-and-bandwidth) and [Cvar and dead-code
triage](design.md#101-cvar-and-dead-code-triage).

## The pump

`ServerTick` runs at the end of every `SERVER_Tick`, after the game tics that pump simulated.
In order:

1. A delayed reset end (`fua_snap_debug_resetsplit`) and the mover gate's latch, both ahead of the
   `fua_snap` test so that turning snapshots off still clears them.
2. The psprite capture: every player slot's two weapon layers and the attack buttons it holds, once
   for all clients.
3. Initialization on first use, the delayed acks of `fua_snap_debug_ackdelay`, and `MoverTick`,
   which sweeps gone mover slots before any thinker can capture into one.
4. The capture pass: every actor with a NetID, apart from spectators' pawns and owned inventory, is
   quantized into a `SnapEntityState` and diffed against the previous capture; enters, dirty records
   and leaves are written to the world diff with `WriteRecord`. Health is captured as its
   difference from `HealthBase` only where `SuppressesLegacy` stops the legacy
   `SERVERCOMMANDS_SetThingHealth`, never for a player, and an enter carries it only when nonzero;
   the TID likewise where `SuppressesLegacy` stops `SERVERCOMMANDS_SetThingTID` (`QuantTid`),
   `MF_FRIENDLY` as `misc` bit 7 (`SNAPMISC_FRIENDLY`), a missile's burrow run as bit 12
   (`SNAPMISC_BURROWING`, a player's crouch bit), and where it stops
   `SERVERCOMMANDS_SetThingFlags` the 14 flag words' difference from the class's under the carried
   mask (`ComputeFlagCapture`), kept per id beside the state, which holds their mask and digest.
   A non-player's radius and height are captured at every level, as their difference from the
   class's (`QuantSize`), since a mirror never reads its hidden legacy copy's size. Every actor's
   floorclip is too (`QuantFloorClip`), since no mirror runs `P_HitWater` or the sinking actions.
   A monster's target is too, as a NetID kept through its death (`snap_MonsterTarget`).
   An id whose generation in the id list moved while it stayed present holds a new occupant
   (`ComputeOccupantChanged`): it is entered again, with what the capture kept for the old one
   forgotten as a leave forgets it, and listed for each client's tracker (`ReusedIds`).
   Branch detection, the straightness
   tracker that sets the missile bits, the priority hints and the property capture run here, and the
   property sweep closes behind the pass.
5. The recorder, if `fua_snap_record` is running, and then the transmission: for each client in the
   map, `BuildDelta` builds that client's frame, the payload is cut into chunks, and each chunk goes
   out as its own unreliable `SVC2_SNAPSHOT` datagram, with the cosmetic events command appended to
   the last one when it fits. Unreliable, since the ack history and repair recover a loss and a
   retransmit would only delay superseded data. Each chunk is flushed, since
   `SERVER_CheckClientBuffer` launches only when the next command does not fit and would otherwise
   pack it with the traffic after it. `fua_snap_debug_loss` rolls once per datagram, and a dropped
   one is counted as sent, since to the server a drop must look like a datagram that left and never
   arrived. `fua_snap_debug_deathloss` drops in the same way every datagram of a client frame whose
   chunk carries a death's first copy (`SnapChunk::firstDeath`), the whole frame so the death's
   record is lost with it wherever the cut put it; at 2 only the datagrams that first tell of an end
   (`SnapChunk::tellsEnd`), so the rest of a frame cut in more than one still comes. The header
   carries the frame, which counts pumps, and the absolute game tic, so a lost frame cannot desync
   the client's clock. It marks a frame's first and last datagram in the size's top bits
   (`SNAP_SIZE_FIRST`, `SNAP_SIZE_LAST`), so a client knows which tics a missing one may be of.
6. The report: `snap_MaybeReport` builds the window's `[snap]` lines into a queue, and
   `snap_DrainOneLine` prints one of them a pump. Both are `report.cpp`, which this file's counters
   feed through `report.h`, so an edit to a report line cannot move the capture loop's own code.
   Every figure it prints passes through `snap_RawToMS`, and it reads this file through
   `snap_CatchUpStats`, `snap_CosEnsure`, `snap_CosRow`, `snap_CosIsCosmetic`,
   `snap_CosCountersReset`, `snap_CosCountAlive`, `snap_ClientInMap`, `snap_PacketRoom`,
   `snap_EffectiveBudget` and `snap_ChunkLimit`.

The byte budgets are `budget_compute`, a pure unit: the snapshot command one datagram may carry, the
frame's budget and each chunk's limit, which this file reads from the client's packet size
(`sv_maxpacketsize`, or 1200 for a browser player over WebRTC, `SERVER_GetClientMaxPacketSize`) and
`fua_snap_maxbytes`; the chunk cut, which the per-client pass calls
([clienttrack.md](clienttrack.md)); and the cosmetic event bank, whose refill, order, fit, overflow
and append decide each client's events in `snap_CosClientPump`, which keeps the cull, the counters
and the copying.

The catch-up clamp is `catchup_compute`, also pure: `CatchUpTics` hands `ComputeCatchUp` the tics
the clock passed and takes back the tics to run, so a pump past `fua_snap_maxcatchuptics` drops the
rest and game time dilates rather than the world running behind its own clock ([Scale limits and
overload behaviour](design.md#54-scale-limits-and-overload-behaviour)). Gate off it caps nothing, so
a server without snapshots catches up as stock does. A run of dropping pumps that lasts a second
warns once every five, through the report's drain, skipping a level load's first seconds, and the
window's drops reach the `[snap] catch-up` line, which prints only when something was dropped.

The motion laws are `law_compute`: the gravity law's acceleration, which `LawGravity` takes from the
level, the sector and the class, and each tic's step of an id's straight and gravity runs, which set
the ballistic bits; `snap_NoteStraightness` keeps the runs per id, scores the bit and counts the run
lengths.

## Data structures

- `g_capture`: this pump's captured entities, in sweep order, each carrying its id;
  `g_capturePriority` holds the server-only priority hints beside it. The per-client pass reads both
  and never touches an engine type.
- `g_prevPresent`, `g_curPresent`: presence by id for the world diff, swapped at the end of the
  pump. `g_deltaBuf` holds the world diff, which feeds the recorder and the census, not the wire.
- `g_snapFrame`: the frame number, one per pump. It orders delivery and deadlines; elapsed time is
  measured in game tics, which ride beside it on the wire.
- `SnapMoverSlot`, `g_moverSlots`: the mover capture table, `SNAPMV_MAXSLOTS` slots keyed on the
  thinker (or the `FPolyObj`), each with its class, body, generation and a `seq` that only grows. A
  mover the table has no room for goes by the old plane commands (`snap_MoverTellPlanes`).
- `SnapPropSlot`, `g_propSlots`: the property table, `SNAPPROP_MAXSLOTS` slots keyed on NetID, each
  with the set a script left on that actor and the generation it last changed at. Marked by the
  capture pass and swept at its end, so a slot is freed the pump its actor leaves the world. A change
  that finds no slot free is told as a first set is, to every client that holds the actor
  (`PropsTellAgain`), so past 256 changed actors none keeps an old look (the netmanylooks scenario).
- `SnapCosMark`, `g_cosMarks`: per cosmetic copy, its row, its flags (flushed, held, a server
  script's activator) and when its hold began. `SnapCosEvent` is one event, made this pump
  (`g_ceEvents`) or carried one pump for a client (`g_ceCarry`).
- `g_branchedTic`, `g_runTrack`: per id, whether it branched this tic, and its straight and gravity
  runs (`SnapRunTrack`).
- `SnapStats` and the window counters behind the report; `g_reportQueue`, the report waiting to
  print.
- `SnapCosPick`: one client's candidate event in a pump, its distance, length and whether it was
  carried; a capped pump's picks past the fit each get `SNAP_COSO_CARRY`, `SNAP_COSO_CARRIED_AGAIN`
  or `SNAP_COSO_NO_ROOM`.
- `SnapRunTrack`: one id's runs as the previous tic left them, the heading, the velocity and velz's change;
  `SnapRunStep`: what a tic's step found, whether it moved, compared, held, and the run a turn
  ended.
- `SnapDelayedAck`, `SnapOwnMissile`: the ack delay injector, and the ring of player-fired missiles
  the own-missile census reads.

## Public functions

The pump and the client lifecycle:
- `ServerTick`: the pump, above.
- `ServerBetweenTics`: from `SERVER_Tick`'s wait for the next tic, about once a millisecond, sends
  the chunk datagrams `fua_snap_debug_chunkdelay` held once their time comes.
- `ClientConnected`, `ClientDisconnected`: per-slot state; both must be wired, since a slot whose
  state outlives its occupant is delta'd against the previous player's world. The first is called
  once the server accepts the attempt, and the second gives the slot's memory back
  ([clienttrack.md](clienttrack.md#a-slots-memory)).
- `ClientAcknowledged`: an ack of a datagram sequence, folded by the per-client pass.
- `MapChanged`: before a level loads, forgets presence on both sides, since `IDList::clear` hands
  the old map's ids to the new map's actors.
- `SendDefaultSkybox`: `SERVERCOMMANDS_SetDefaultSkybox` to every client, for a map reset that
  moved the default skybox to a new actor, since a level-3 client's mirror never takes it.
- `ResetEnd`, `MapStamp`, `MapResetCountSent`: the map reset's count and stamp, sent with
  `DestroyAllSectorMovers` and `SnapJoin`. `ResetEnd` also sets the sector skybox table due two
  tics on, once the reset's new pickers (`ASkyPicker`) have run, and `ServerTick` sends it to
  every client.
- `SendSectorSkyboxes`: the sector skybox table to a joining client, from `sv_main.cpp`'s full
  update after `SERVERCOMMANDS_SetDefaultSkybox`: one `SERVERCOMMANDS_FuaSectorSkybox` for each
  sector whose ceiling or floor names a sky viewpoint, or shows the plain sky (its no-skybox bit), each
  read from the plane's `features/portals` slot (`P_SkyboxPlaneOf`), with each viewpoint as its net id and
  a stack as 0, since a client sets up its own. It is sent
  only under the gate with the legacy existence commands off, the level-3 client that holds no
  legacy `ASkyPicker`.
- `ComputeSkyboxWireID`, `ComputeSectorSkyboxSends` (`computation/skybox_compute.h`): a plane's
  viewpoint as the table names it, and whether a sector goes in the table; and for the client,
  `ComputeKeepSkyboxPlane` and `ComputeSkyboxPlanesOf`: the kept planes, one viewpoint each, and
  those one net id holds.
- `ComputeModelTextSends` (`computation/modeltext_compute.h`): whether
  `SERVERCOMMANDS_FuaThingModelData` sends an actor's changed models: at every level, since a
  level-3 mirror has no legacy copy behind it to draw them from, but not for a routed cosmetic,
  whose client copy changes its own; and for the client, `ComputeKeepModelText` and
  `ComputeKeptModelText`: the latest text kept by net id, an empty one forgetting it, and the
  text one id holds.
- `ReadFlagWords`, `CapturedFlagWords`: an actor's 14 flag words in `flags_compute.h`'s order,
  which the capture and a mirror both read, and the words the last capture took for an id, which
  the emitter's FLAGS writes. Outside the module, features/move-record's `moverecord.cpp` reads
  them to see what a monster's own frames changed during a move.
- `CapturedSyncValues`: an id's synced values (`features/actor-sync`), read from its actor's handle slot
  as the emitter's SYNCKEYS writes them. The capture takes only the two masks and a generation, from a
  counter of the id's own that a change moves (`ComputeSyncGeneration`), and only of an actor with a
  handle slot. The values are read as a record is written, so one sent again carries the newest. A class
  with synced keys is never cosmetic (`snap_ClassifyCosmetic`), nor is a spawn of it left to clients.
- `ComputeFlagForced`, `ComputeFlagInternal`, `ComputeFlagCarried` (`computation/flags_compute.h`):
  a word's bits the module sets on a mirror itself, its engine-internal list, and the carried mask,
  which leaves out both, but for `MF5_NOINTERACTION`, and, in the first word, `MF_FRIENDLY`.
- `ComputeFlagCapture`, `ComputeFlagApply` (`computation/flags_compute.h`): an actor's words as
  their carried difference from the class's, and a mirror's word with that difference applied, its
  forced bits kept.
- `ComputeFlagFollowed` (`computation/flags_compute.h`): the bits of a word a mirror takes from its hidden
  copy below level 3, where the flag commands and a client's scripts reach that copy (netdrawnlooks).
- `ComputeFlagServerWord`, `ComputeStopWord` (`computation/flags_compute.h`): the server's word as a
  client knows it, the class's with the carried difference, and the word a mirror's wall, actor and
  plane stops read, its own carried bits and the server's word for the forced and internal ones.
- `ServerMapFrame`: the loaded map's position frame, which `SnapJoin` carries and every position
  written for the map is relative to. It is computed on first use in a level after `MapChanged`,
  from the map's vertices, the sector heights at each line's ends, the polyobjects' start spots and
  every actor (`ComputeExtentTake`, [entities.md](entities.md)), since the teardown hook runs before
  the next map exists. Clamps into it are counted, and the `[snap] frame` line reports the frame and
  the window's clamps when the origin is off 0, an axis is wide or something clamped. The frame
  also carries the mover record's sector index width, `SNAPMV_INDEX_NARROW` up to 65,535
  sectors and `SNAPMV_INDEX_WIDE` above, taken from `numsectors` with the extent and carried the
  same three ways: `SnapJoin`, the `.zsnap` header and the `.csnap` map record.
- `GateOn`: whether the capture is running, which the legacy commands test before anything else.
- `ReportCvars`: every snapshot cvar not at its default, printed at the server's first snapshot tick
  and by the client when snapshot traffic starts.

A client's own missing-packet request for a sequence this connection never sent is skipped in
`sv_main.cpp`'s `server_MissingPacket`, against the archive's `NextSequence`, rather than here:
an archive numbering from the connect would otherwise read an old connection's request as a gap it
must kick for.

Legacy suppression (see [Gating legacy](design.md#gating-legacy)):
- `SuppressesLegacy`: whether the snapshot channel has taken over this update class
  (`SNAPLEGACY_MOTION` 1, `SNAPLEGACY_ANIM` 2, `SNAPLEGACY_EXISTENCE` 3) for an actor. False unless
  deltas are going out; then true for a routed cosmetic at any level, and otherwise only when
  `fua_snap_nolegacy` is at least the class, and never for a player or an actor without a NetID.
- `KeepEnded`, `NoteDeath`, `EndCount`, `EndGoesTo`, `ForgetEnds`: the last record of an actor
  destroyed before a capture showed its flight, its Death or the way its last frames jumped, soon
  after a jump no client can draw, or removed near its `Stop`, the Death an actor enters, and which
  clients are sent which
  ([ended.md](ended.md)).
- `ReleaseNetID`: `AActor::Destroy`'s free of a net id, which on the server keeps a dynamic id
  taken, its occupant gone, while a client is owed copies of its death (`DeathCopiesOwed`) or a last
  record is kept for it, and frees it after the pump in which no client still holds it unleft (`HeldUnleft`), or at the map's
  end; the kept ids count on the `event deaths` line (B.23).
- `SuppressesLegacyAnim`, `ForgetCarried`: the animation class's answer for an actor's own frame,
  state, death, corpse, respawn and explosion, except for an actor no capture has carried yet below
  level 3, whose client holds the copy its legacy spawn made and no mirror
  (`ComputeAnimGoesBeforeCarry`): a drop that jumps to `Stop` in the tic it spawns is told so, as
  stock tells it. The sweep marks each id's carried actor, and `AActor::Destroy` clears it.
- `SuppressesLegacyArgs`: `SERVERCOMMANDS_SetThingArguments`' test, the existence class's answer;
  a send to everyone also marks the id's args to re-send with its props, a joiner's own send not.
- `SuppressesLegacyAlpha`, `ForgetAlphaMark`: `SERVERCOMMANDS_SetThingProperty`'s test for
  `APROP_Alpha`, the same answer; a suppressed send to everyone marks the id, and the next capture
  keeps its `ExactAlphaOf` for the props until the live alpha's 63rd moves. A fade sends every tic
  through `SendFadedAlpha`, which forgets the mark, so a fading alpha is the render word's alone.
- `SuppressesLegacyProperty`: `SERVERCOMMANDS_SetThingProperty`'s one test: `APROP_Alpha` as
  `SuppressesLegacyAlpha`, features/sticky's `StickHostAlpha` never, since no props carry it and a
  level-3 mirror holds it from this command, and any other property as the existence class, the
  ThruBits groups included, which the props carry (`SNAP_PROPS3_THRUBITS`). A member's
  (`APROP_Speed`, `APROP_Friction`, `APROP_MaxStepHeight`, `APROP_MaxDropOffHeight`, and #669's
  `APROP_FUA_BounceFactor` and `APROP_FUA_WallBounceFactor`) is `SuppressesLegacyMember`'s.
- `SuppressesLegacyMember`: `SERVERCOMMANDS_SetThingSpecial`'s and `SetThingReactionTime`'s test,
  the existence class's answer; a send to everyone marks a non-player's member (`SNAP_PROPSM_`) at
  any level, since a level-2 mirror reads its members too. The next capture takes each marked member
  as it is and holds it in the props (`SNAP_PROPS4_MEMBERS`) until another mark or the id's leave,
  as a legacy client held what its command last said: `A_Chase`'s count-down of a reaction time
  sends nothing, as it sent no command. At level 3 a special's send to one client marks it too: that
  is how a joiner is told a sector action's, which clients predict, and nothing else tells it there.
- `NoteMemberCleared`: `P_ActivateThingSpecial`'s clear of a special, on a death or under
  `THINGSPEC_ClearSpecial`, which no legacy command sends: marked as a send to everyone is where
  the props already hold the special, so a mirror's follows to 0, and left alone where they don't,
  as a mirror holds the class's.
- `NoteMarineSprite`: `AScriptedMarine::SetSprite`'s new override, which no legacy command sends,
  held by id for the props (`SNAP_PROPS4_MARINE`) until the id leaves.
- `NoteStateEntry`: on a snapshot server, the state an actor entered and the gametic, from
  `AActor::SetState` after its tics are set and from `StaticSpawn` once the NetID is taken (the
  spawn, whose first state is set without SetState). Off a snapshot server one bool turns it
  away; a note is compared by actor and state, never dereferenced. The branch detector reads it
  too: a note since its last capture, on the state held then and now, is a re-entry
  (`ComputeNotedSince`).
  A state its last note's chain doesn't reach through zero-tic states is a branch's, noted as
  the actor's chain head and its tic until its next spawn (c44d15). It keeps the states of a Death
  begun in the same tic too (`NoteDeath`), or of zero-tic states that may jump on their way to a
  `Stop`, for its turns ([ended.md](ended.md)), a range or sight check each mirror makes itself
  among them (`MirrorsOwnJump`).
- `MoveEntryNote`: an actor's note goes with it to its new id, from `P_TakeReservedNetID`, so a
  body that gives its id to its player's next one isn't told as in a Death it just entered.
  `NoteBodyMoved`: a client told of that move marks the new id, so the mirror it makes there takes a
  Death over 4 tics old for one it has seen (`ms_BeganHere`), however soon the player respawns.
- `NoteRunStarted`, `NoteRunEnded`: a missile run through its shooter's lag
  ([missilerun.md](missilerun.md)) dated as if fired that many tics ago, its muzzle kept for its
  enter's flight (`snap_CaptureFlight`), and the extra tic it died in, its death's entry put on to
  the present. `ActorTic` dates what it enters within those tics.
- `NoteMissileCut`: what a `+RANDOMIZE` start took off a missile's first stay, for its enter to tell a
  mirror that runs its spawners.
- `NoteDeathEntry`: on the server, the death entry `P_ExplodeMissile` takes for a missile
  (`ComputeDeathEntry`: Death, Death.Extreme, Crash or the burrow's dead end), kept by id with the
  actor, so a later occupant reads none; the capture puts it in a non-player's misc bits 13-14.
- `snap_StampAges`: each capture stamps an id's state's entry tic, kept while its actor and
  state stay, and its actor's spawn tic, as the record's APPEAR age and an enter's spawn age
  (`AppearAgeSent`, `SpawnAgeSent`), 0 for a change sent on its tic; it forgets an id on its
  leave and on a map reset. A state's entry (`SnapEntryTrack`, `ComputeEntryStep`) is a new
  state, or tics rising in the same one, which only an entry does as a stay counts down: a
  loop back into it, which qstate never shows, or an A_SetTics. Its age is held to the stay
  it was given less its tics left (`ComputeEntryAge`), which a 1-tic loop's tics can't show.
  The capture runs once per `SERVER_Tick`, after its tics, so under a catch-up it sees one tic in
  several: where `NoteStateEntry` noted the actor in the state it holds, the age is the note's
  (`ComputeStampedAge`, `ComputeNotedAge`), and the spawn tic its spawn's note's
  (`ComputeNotedSpawnTic`).
  A dying actor's head, a missile's death or a corpse's, it stamps once the actor has left it,
  on the head's own tic too, as the head's qstate and age plus one, within a second
  (`ComputeHeadAge`, v45, v47); one whose first tic took a jump past a client effect tells where its
  Death began and the turns from there instead (v53, [ended.md](ended.md)). A state an actor was
  given on the tic it spawned tells its head too (`ComputeTellsHead`), as a script does to what it
  spawns, or a mirror would miss that state's zero-tic spawners.
  The client reads a state told again with a later entry as a new one (`ComputeStateToldAgain`), but
  not at rest, held or with its age at the cap, where the date moves by itself.
  The capture sets a non-player's `SNAPMISC_RIDDEN` from its `StuckCount`.
  A reader dates the spawn back from an enter's age, or its state's (`ComputeEnterSpawnTic`).
- `NoteHeldTic`, `HoldEdgeOf`: an actor `fua_HoldActor` holds still (`features/actor-hold`). Each tic its
  hold skips its state clock is noted beside its entry's note, and left out of the state's age, which
  is 0 while it is held (`ComputeUnheldAge`). `snap_StampAges` counts the holds begun and ended
  (`ComputeHoldEdge`), and each client is owed the state again as the count moves
  ([clienttrack.md](clienttrack.md)). A told picture that changes moves it too, as a client that is not
  told a state its own walk reaches would wear the picture by an older one.
- `SuppressesLegacySprite`: `SERVERCOMMANDS_SetThingSpriteFrame`'s test, the same answer; a send
  to everyone marks a non-player's id at any level, since a level-2 mirror draws from its state too.
  The next capture keeps the sprite and frame with the qstate while they differ from that state's,
  and lets them go once the entity leaves the state or its sprite or frame moves.
- `SuppressesLegacyPlayer`, `LegacyPlayerSkips`: the per-client gate on `MovePlayer` for other
  players, at level 3, and how many client-frames it skipped.
- `SuppressesLegacyLocal`: the gate on a client's own `MoveLocalPlayer` and
  `SetLocalPlayerJumpTics`, at level 3; never for a spectator, who gets no local block.
- `ClientEffect`: an effect actor the server spawns for its clients to draw -- a teleport fog, a
  morph flash, a respawn puff. It frees the NetID the spawn took, so the capture pass cannot mirror
  a three-tic actor, and routes the spawn through `SERVERCOMMANDS_SpawnThing` instead. Nine stock
  files call it, and `TeleportFogs` asks the same of a teleport's pair of fogs from the motion
  class.

Wire accounting:
- `NoteSnapshotQueued`, `ConsumeSnapshotQueued`, `NoteUnreliablePacket`: which datagrams carried a
  snapshot, their payload against their size on the wire, and how long each launch took with the
  transport's compression in it, which the `[snap] wire` line gives per tic and per datagram beside
  `net_zstd_level`. Most of it also falls inside the pump line's `perclient`: a full buffer is
  launched where it fills (`SERVER_CheckClientBuffer`), inside the per-client pass, so only each
  client's last datagram of a frame is launched after it.
- `CountLegacy*` (4): legacy traffic by command, reliable flushes and resends, and the reliable send
  time, for Phase 6's reclassify order.

Capture helpers the per-client pass and the client use:
- `StateFromQState`, `QStateForState`: the qstate encoding against a class (depth and offset). The
  client's mirrors and the replay resolve through the same function.
- `CodeForState`, `StateFromCode`: the same for any layout, a cosmetic event's too, over
  `ComputeStateCodeForChain` and `ComputeStateCodeOwner`: past the deepest depth a code names, its
  offsets run on into the parents' frames.
- `StateKeeps`: which of an actor's sprite and frame a state leaves as they were (`ComputeLookKeeps`),
  which the capture notes a player's kept look by and the mirror draws it by. Another actor's marked look
  is noted so too where it is what its state goes on showing (`ComputeLookKept`), and exactly in another
  frame than the state's, a copy's or a held actor's pose, which follows what the actor shows in that state. An
  exact look whose actor goes on into a state that keeps its sprite or its frame becomes a kept one. It is told on past states with their own picture, as
  `SNAP_STATE_KEPT_BARE` once it is no more worn over the class's spawn sprite. One that has rested a second in a picture an earlier state left it, or that was copied onto it
  before the level was last loaded, is told of too (`ComputeKeptRest`), as a client that joins has no way to
  find it, until a state shows its own picture; so is one of a kept frame alone. A body a player left
  is noted under its new id, since what was kept went with the old one.
- `SkinKept`: whether an actor keeps the sprite it was given in a state of its class's spawn sprite
  (`ComputeSkinKept`), as `AActor::SetState` leaves a skin on. A copied sprite is kept there as in a state
  that names none, until a state shows another.
- `WalkChain`: walks a state chain forward by exactly n tics and returns where it lands, with
  `SNAP_WALK_RNG`, `SNAP_WALK_HELD` and `SNAP_WALK_CAPPED` saying what it crossed. The one walker
  for everything that reproduces the server's animation advance; its walk is `ComputeWalkChain`
  (`anim_compute`), where a Fast or Slow state walks its tics as `AActor::GetTics` scales them for
  the actor at this skill, its own `MF5_ALWAYSFAST` and `MF5_NEVERFAST` the class's flags5 with
  FLAGS's carried difference, so a script's flip of either on one actor walks as its mirror does
  (`ComputeWalkFast`, `ComputeWalkTics`).
- `AppearDerivable`: whether the client gets from what it was told to what the server holds by
  itself (`SNAP_APPEAR_DERIVABLE`, `SNAP_APPEAR_DIVERGED`, `SNAP_APPEAR_UNWALKABLE`), within
  `SNAP_APPEAR_MAX_TICS`. Takes wire values only, and names an underivable answer's reason
  for the unwalkable census below.
- `BranchedThisTic`, `BranchCensus`, `BranchReset`: the branch detector's answer per id, its census,
  and its reset. The detector also counts each branch by the tics from its `SetState`, as its id's
  note dates it, to the capture that found it, on the report's `branch lag` line (B.24).
- `SpriteFrameEmpty`: whether a captured sprite and frame are TNT1's, which the census of deaths
  cut at their entity's leave splits by (B.23).
- `NoteDetour`, `DetouredThisTic`: a zero-tic detour no record shows. From level 2 no legacy command
  runs a `SetState` on what a client draws, so while `g_bSnapDetourWatch` is up `AActor::SetState` notes one
  from outside the actor's own tick (`g_pSnapTickSelf`) into a zero-tic chain that runs a mirror's
  actions before it rests, the first since the last capture standing: `Thing_Activate` through a
  switchable's Active back to its loop, or ACS SetActorState into a state that does the same. The
  capture takes it by id, and the per-client pass sends it as a `SNAPEV_DETOUR` event, beside a
  branch event too, which names only the timed state the chain landed in (the netdetour scenario).
- `NoteSpawnerRun`, `TellEnded`: what an actor spawned in the tic it went, which no record shows. While
  the detour watch is up `AActor::SetState` notes each state whose action clients show something of, and
  past the tic's thinkers the noted states of the actors gone since go to every client
  (`SVC2_FUATHINGENDED`, `TakeEnded` in [ghostactor.md](ghostactor.md); netclientspawns). An actor a client
  has goes the same way when its last frames turn it or a script sent it there ([ended.md](ended.md)).
- `NoteTeleport`, `NoteWarp`, `TeleportedThisTic`: a move the server made in a tic, a teleport's or
  a spawn's always and a script's (`P_MoveThing`, `fua_SetActorOrigin` asked not to slide, or a warp
  that clears the interpolation) unless it continues a series (`ComputeTeleportSends`), and the
  capture's answer per id, which the per-client pass sends as `SNAPEV_TELEPORT` to a client holding
  the entity inside the cull, or a player at any distance (`ComputeTeleportGoesTo`). Nothing else
  lands a player's step, so a new way to move one at once must call it. `BranchReset` clears
  them too.
- `NoteFreezeTic`, `ServerFreeze`: the tics a time freezer held, noted once a tic as
  `DThinker::RunThinkers` comes to the monsters' and missiles' list, by when the players' `DoEffect`
  and an ending powerup have set `LEVEL2_FROZEN` for them; a script's gift comes after, and counts
  from the next tic. Per tic, not per pump, as a pump that catches up runs several.
- `FreezeExempted`: whether an id's actor moves through a freeze, by `NOTIMEFREEZE` or a player's
  own or teammate's freezer (`ComputeFreezeExempt`), as its last capture saw it.
- `PlayerPastAt`, `ForgetPlayerPast`: where a client draws a player at a tic, whole or part way, by
  the tics it says it drew ahead of their records: a
  tic on from each capture, guessed as the client guesses it ([lead.md](lead.md)), so a rewind meets
  what its screen had whatever ran since, a standing player at their own height, as a client draws
  them on its floor or, hung, its ceiling (`ComputeStandPast`); dropped where the player spawns
  (`UNLAGGED_ResetPlayer`).

The detour's decisions (`computation/detour_compute.h`):
- `ComputeDetourRuns`: whether a chain entered at a state passes one whose action a mirror runs
  before its first timed state, walked `SNAP_DETOUR_WALK` (64) steps.
- `ComputeDetourNoted`: whether a server notes a `SetState` from outside the actor's own tick (the
  caller's early return) as a detour: the legacy command is suppressed, no detour is noted since the
  last capture, and it enters a zero-tic state.
- `ComputeDetourSends`: whether a client is sent a noted detour: the entity held and within the
  cull, branched or not.
- `ComputeDetourApplies`: whether a mirror runs a detour event, not a copy of the last it ran.
- `ComputeDetourTic`: the server tic a detour ran on, a tic before its 16-bit stamp widened against
  the newest tic, as a snapshot stamped G holds the server's actions through G-1.
- `ComputeStepOwed`: the tics the mirrors' clock stands past a detour's or any step's, which what it
  spawns is owed, capped at `MS_MAXOWED`.
- `StraightReset`: clears the straightness tracker.
- `PSpriteCapture`, `PlayerReservedId`, `LocalCapture`: the psprite capture, a player's reserved id,
  and one client's local block (`SNAPLOCAL_CAP_OK` or the refusal: `SNAPLOCAL_CAP_NOPAWN`,
  `SNAPLOCAL_CAP_SPECTATOR`, `SNAPLOCAL_CAP_NOCLIENT`).
- `PSpriteEntered`: counts a weapon's state entries as `P_SetPsprite` (`p_pspr.cpp`) comes to rest,
  leaving out a state that loops on itself, on a client as on the server, so the two can be
  compared. `PSpriteEntries` is a player's count, which a client sets to its record's.
  `PSpriteStay`: the tics a layer stays on a state, `sv_fastweapons` counted (`ComputePsprStay`).
- `WeaponJumpTold`: the number of a jump `SERVERCOMMANDS_SetPlayerPSprite` is about to tell, one up
  each time and wrapping, and both its states as a record names them, false with snapshots off or a
  state no record can name, which goes by the legacy command.
- `OwnMissile*` (2): the first enter of a player-fired missile to its shooter, and the ring's
  counters.
- `LawGravity`, `LawAt`: the gravity class's acceleration from the class defaults and the sector at
  a record's position, with the compat order. Both ends call `LawAt`. The props' gravity is not
  read here: a script's gravity on a ballistic thing reaches the mirror, not its law.

The property slots:
- `PropSlotId`, `PropSlotRead`, `PropSlots`: how the per-client pass reads the table -- a
  slot's NetID and generation, which is the whole dirty test, and then its `SnapProps`,
  read past the guards because the set is a struct the size of a wire record.
- `PropForget`: the table at a level change.
- `NowMS`: the module's milliseconds, one clock for every figure it prints, stamps or
  records: the engine's `I_MSTime`, which `GhostFrame`'s tic end from `I_GetTimeFrac` is on,
  so it pauses while the engine freezes time (a wipe, a save).
- `PropStats`: live slots, changes seen, sets told again for want of a slot, material names cut
  to `SNAP_PROPS_MATNAME_MAX`, and the pass's own size and sweep time, for the report.
  The truncated count also takes a species left out for its length, and an attached light left
  out past `SNAP_PROPS_LIGHTS_MAX`, for a name past `SNAP_PROPS_LIGHTNAME_MAX`, or for a type or
  flags past their bytes, and a name tag past `SNAP_PROPS_TAG_MAX`.
- `PropsToTell`, `PropsMarkedIds`: a set is told once to each client that holds the entity,
  rather than taking a slot, so the table carries what changes during a life and nothing else.
  The capture keeps one mark an id of what was told -- `ComputePropMark` over the bytes that
  travel, never 0 -- and `ComputePropTellOrSlot` says whether a pump marks a set to tell, takes
  a slot or does nothing: a slot once what the entity would send stops matching the mark, since
  the clients told already have no second telling coming. A return to the class defaults reads
  as a change too, a body naming nothing having a mark of its own. The mark is cleared with the
  id's leave and at `PropForget`, so the next entity on that id is told its own set. The
  per-client walk reads `PropsMarkedIds` -- every live marked entity, told or not, walked in
  full by every client every frame at about 4.5 ns an id, so a few thousand marked ids cost a
  client some 0.3 ms a second; an id cleared by a leave and re-marked before the sweep sits
  in the list twice, which costs one skipped iteration more -- and
  `PropsToTell` reads the live actor at send time, which is what a re-entry and a joiner need.
  Args leave both marks and the slot's generation alone (`ComputePropSlotMoves`): told at their
  live values with each set, they re-send only for an id `SuppressesLegacyArgs` marked.
  It waits on no record of the entity's own, so a settled entity is told as well, and it sends
  only to a client whose `present` is set: that is acked belief, and an event for an id a
  client does not hold is dropped as an orphan. `SNAPPROP_NOSLOT` marks the row, which holds
  no generation, so the repair clears `propsTold` and the walk tells it again.
- `fua_snap_propclasses`: which classes hold the slots, run while the table is full. It reads
  the table as it stands and tallies it with `ComputePropClassCensus` -- most slots first, the
  lower class id breaking a tie -- naming each class, how many slots it holds and which fields of
  the three flags bytes those slots carry. On demand, not kept per window, so a pump pays nothing
  for it; during a fight the table is at its peak anyway. A slot whose entity has gone since the
  capture is counted as `(gone)` rather than skipped, and `PropStats` is read without its reset
  so the report's window is left alone.
  - It then prints the sends from the table since it last ran, by class, counted only under
    `sv_cheats` (`ComputePropSendNote` at each send, `ComputePropSendCensus` to order them,
    each body written a second time to measure it): the slots taken,
    the sets re-sent, the body bytes they came to, and which fields each re-send moved
    (`PropsMoved`, which also decides whether a slot's generation moves). A re-sent set goes whole
    to each client holding the entity, where legacy sent the one property that moved, so a class
    that changes its sprite offset or view angles every tic shows here. The capture notes a send
    only when a slot is taken or moves, and the command opens a new window, so run it once to
    start one and again to read it.

Mirror spawns (the client reads these too):
- `IsSpawnerState`, `ClassSpawns`, `StateRunsSpecial`: the nine spawner actions (`A_SpawnItem`,
  `A_SpawnItemEx`, `A_CustomMissile`, `A_SpawnDebris`, `A_SpawnProjectile`, `A_SpawnObject`, and
  three that spawn a fixed class a client makes for itself: `A_Tracer`'s smoke and
  `A_BrainScream`'s and `A_BrainExplode`'s rockets) and the client marks a mirror runs as it runs
  them (a decal, particles, sprite and view offsets, a turn to the console player, a log line, a script's
  stop, the debris and smoke of Hexen's and Heretic's actors), a class with a spawner state it owns, inherits
  or can reach (`AnyReachableState`, cached by class index), and a frame whose own parameters, or
  anything in its `{ }` block, run a special or a script, which a mirror refuses while it runs the
  class's other frames (cached by state).
- `IsTurnState`, `RunTurnsAfterSpawn`, `TurnAsRun`: a frame that is one `A_SetAngle` or `A_SetPitch` of the
  actor itself whose angle runs no special or script, whether the frames one `SetState` runs turn their
  actor after one of their spawners and name no jump, and those turns alone, false where one draws,
  follows a user variable's setter or goes by what a client isn't told: a method, a clock, another actor's
  value or a user variable no effect of the class reads. A
  zero-tic chain so sends each spawn its own way while the wire has only the angle it ended at, so a mirror
  runs it from the angle that leads there (netclientspawns).
- `IsWeaponReadyState`: a frame that runs `A_WeaponReady`, which puts the weapon back at its resting
  place, so a layer put straight into it stands there.
- `IsWeaponMoveState`: a frame that runs `A_Raise` or `A_Lower`, by which a psprite record is told
  from one past the raise ([ghostactor.md](ghostactor.md)).
- `IsClientScriptState`: a frame whose action is `A_ClientsideACSExecute`, which a mirror runs even
  where its own parameters run a special, working its name and arguments out as a
  legacy client's copy did.
- `MirrorRunsCall`: one call of a `{ }` block a mirror runs, made there only when a mirror runs it
  in a frame of its own (a spawner, a client mark, `A_ClientsideACSExecute`, `A_Jump` or a range
  check);
  `blocks.cpp` skips any other, its result left true as a legacy copy's gated action leaves it.
- `StateSetsStay`: the stay a frame's constant `A_SetTics` sets, for a mirror's last frames.
- `IsJumpDrawState`, `JumpDrawStates`, `JumpDrawScope`, `ClassMirrorRuns`: `A_Jump`'s synced
  draw (`ComputeJumpDraw`, `ComputeJumpPick`, `ComputeJumpCall` and `ComputeJumpRoll`, in
  `computation/jumpdraw_compute.h`). On a snapshot server, not under compat_oldrandom and in no
  demo, its roll is a hash of the actor's net id, the server tic and the call's number within
  that tic. The scope opens before `A_Jump`'s parameters, so a `random()`, `frandom()`,
  `randompick()` or `random2()` in them draws through the same hash, a roll number each
  (`JumpDrawRoll`, `JumpDrawByte` and `JumpDrawRandom2`, which `thingdef_expression.cpp`
  calls), and closes before the jump, so the state jumped to rolls as stock. A block a mirror runs
  whole, one it may draw in or a spawner's, opens a scope over its whole run in `blocks.cpp`, with a
  call number of its own and the `A_Jump` inside nesting its own, so a roll in its conditions or
  calls draws through the hash in run order on both ends. A mirror of any class runs a frame of
  `A_Jump` alone, or a `{ }` block whose calls are `A_Jump` and calls a mirror runs, its jump
  returned, unless `BlockMirrorRefuses` (a gated line special, or a returned state no call gave)
  or its expressions call an Actor method or a query its class alone can't answer (`CountInv`), or read
  a pointer field, `gametic` or `consoleplayer`
  (`JD_METHOD`, from
  `StateParams.CallsMethod`, which thingdef sets as it sets `callsSpecial`; A10); its step's tic
  comes from `MirrorDrawTic`, and it draws the same branch. A spawning block of that kind still
  runs on a mirror, its `A_Jump` numbered but never jumping (A12). `ClassMirrorRuns` gives such a
  class's mirror a ring. The `A_JumpIf` actions and an inventory or weapon state's `A_Jump`
  (its owner not the actor) still roll. A frame's tests, and whether its parameters run a special,
  are found once a state.
- `JumpDrawTells`: where a mirror's `A_Jump` will go on a tic, by the server's draw, before it runs:
  told only of a plain one with a constant chance, and of none after a `{ }` block that may draw, as
  its calls can't be counted. The ways through a Death's first tic ask it, and those of an actor's
  last frames, by `LastWay` ([ended.md](ended.md)).
- `SkipJumpDraws`: a frame a mirror refuses takes the call numbers the server gave it
  (`ComputeFrameJumpCalls`, `ComputeSkipJumpCalls`), so the next `A_Jump` of the tic draws by the
  server's number: a plain `A_Jump`'s, a jumping or spawning block's, and each `A_Jump` a block always
  makes (`FrameCallReader::always`). One under a condition can't be told on a mirror, and isn't
  counted. `MirrorSpawnAction` asks it, but not for a frame refused as run already.
- `TracerTic`: `A_Tracer`'s clock, whose one tic in four smokes and, on the server, steers. On a
  snapshot server in no demo it is the game tic the frames carry in place of `level.time`, which
  moves only which tics home, and a mirror's is the tic of the step or record set running it, from
  `MirrorDrawTic`, so both ends smoke the same tics of each tracer (nettracersmoke); a legacy
  client keeps its own.
- `IsMirrorCheckState`: a frame whose action is `A_CheckSightOrRange` or `A_CheckRange`, which a
  3.3 client ran on its own copy with no server send, and a mirror runs to gate its own effects. It
  reads a frame's own action only, so a block of checks alone is no action frame; a check in a
  block a mirror runs for its spawners or synced `A_Jump` runs there (`MirrorRunsCall`).
- `IsServerDeathState`: a frame whose action is `A_Die`, which returns at once on a client, so a
  mirror's walk holds there for the death's record (`ComputeMsDiesBefore`). It reads a frame's own
  action only, as `IsMirrorCheckState` does.
- `SetFrameCallReader`: how a frame that runs several calls (a DECORATE `{ }` block) is read, which
  `features/decorate-blocks` installs: the spawner tests above look at each of the block's calls,
  and a cosmetic's spawner is judged by the call running rather than the frame's own action;
  `BlockMirrorRefuses` names a block a mirror may not draw in, and `BlockAssignsUserVar` one that
  assigns a user variable.
- `StateJumpTargets`: the states a frame's action names in its state-label arguments (a `{ }` block's
  calls' together), a label looked up on the class it runs for, so the entry walk can follow a jump
  in a first-tic chain; the argument layout is `ComputeStateArgSlots`'s.
- `AnyReachableState`: whether a test passes any frame a class owns or can reach by its labels, next
  frames and `StateJumpTargets`, since a DeHackEd patch's frames are in no class's own list.
- `ForgetClassData`: drops what is cached by class, frame, parameter owner and action declaration,
  which a `wad_reload` frees, as joining a server with other files does, and the mirrors' own
  (`ForgetMirrorClassData`). One kept answered for whatever class came to lie at its address
  (nethopwads).
- `HealthBase`: the health HEALTH is a difference from, `SpawnHealth`'s unfriendly branch from the
  class and the skill alone, so the client's mirror, whose flags and start health may differ from
  the server's actor, computes the same one.
- `EnterTargetGen`: the generation the shooter's id held when the capture took it, which an enter
  carries after the shooter (v46).
- `ReusedIds`: the ids the last capture found a new occupant on.
- `MissileNeedsAim`, `EnterTarget`: what a state's `A_CustomMissile` or `A_SpawnProjectile` needs a
  mirror to hold to spawn, by its aim mode and pointer (`ComputeAimNeed`: nothing, its target, a
  pointer the snapshot never carries, or unknown), and the shooter NetID the capture holds for a
  missile's enter, the one found at the capture its id entered at, kept while the missile holds a
  target (`ComputeEnterShooter`), as the explosion clears the missile bit it is found by. A
  shooter other than that one, as a reflection leaves, goes in the property set
  (`SNAP_PROPS3_SHOOTER`), as does a species off the class's (`SNAP_PROPS3_SPECIES`).
- `EnterVelFrac`: a missile's velocity remainders (`QuantVelFrac`) the capture holds for its
  enter, where `SuppressesLegacy` stops its spawn at existence, which sent the exact velocity, and
  only when one is nonzero, or it has a flight to tell; NULL otherwise. The per-client emitter
  attaches them to every enter it writes for the id, a late joiner's and a re-sent one's too, from
  the newest capture.

The module's own files:
- `SnapFilePath`, `SnapFileFind`, `SnapFileNameBad`: a name resolved inside
  `M_GetFuaUserPath()/net-snapshot`, a name found there for a reader, and the check that refuses a
  path separator or a Windows device's name (`ComputeSnapFileNameBad`,
  `computation/filename_compute.h`) before anything is resolved ([tools.md](tools.md)).

The byte budgets (`computation/budget_compute.h`):
- `ComputePacketRoom`: the largest snapshot command one datagram may carry at a packet size, its
  overhead `SNAP_PACKET_OVERHEAD` taken off, never under 64.
- `ComputeEffectiveBudget`: the frame's budget across datagrams, `fua_snap_maxbytes` with a floor of
  64.
- `ComputeChunkLimit`: one datagram's share of the budget, the packet room. Only the budget may span
  datagrams: the assembler measures the uncompressed command, so a chunk past the packet size trips
  its guard.
- `ComputeChunkCuts`: the record that opens each chunk, cut at `chunkBytes - 1` over estimated
  lengths.
- `ComputeCosBankRefill`: the bank after a pump, refilled per tic simulated and capped at `max(4,
  tics)` tics' worth.
- `ComputeCosPickCmp`, `ComputeCosFit`: nearest first, a carried event winning ties (it ages out
  sooner), and the prefix of those that fit, so a nearer event is never passed over for a farther,
  smaller one.
- `ComputeCosOverflow`: past the fit, each pick carried one pump while one datagram's room lasts,
  and dropped if already carried or if it does not fit; the walk goes on past a drop, so a smaller
  pick behind it may still be carried.
- `ComputeCosAppends`: whether a cosmetic events command fits in the datagram carrying the last
  chunk.

The motion laws (`computation/law_compute.h`):
- `ComputeGravityAccel`: `AActor::GetGravity`'s arithmetic over the level's, sector's and class's
  gravity, truncated as `GetGravity` returns it.
- `ComputeRunStep`: one tic of an id's runs: the straight run grows while the heading holds within
  `SNAP_STRAIGHT_TOL`, the plan velocity within `SNAP_STRAIGHT_VTOL` and velz within
  `SNAP_STRAIGHT_ZTOL`, the gravity run while velz's second
  difference stays within `SNAP_GRAV_ZTOL`; a run of `SNAP_STRAIGHT_MIN` is trusted. The first
  moving tic starts the straight run and leaves the gravity run and the velz change as they were.
- `ComputeStepOffCourse`: whether the body's own step this tic (its place less `PrevX`, `PrevY`,
  `PrevZ`) left the way its velocity goes by more than `SNAP_STRAIGHT_STEP`, which ends both runs:
  `A_Weave` moves a missile beside its velocity, which never changes, so its place was withheld
  until it lay 16 units off (netweave).

Which classes' user variables travel, which a mirror holds at 0 unless the props carry them:
- `snap_ClassUserVarReads`: where a class's state parameters read a user variable
  (`SNAPUV_READS_` in `computation/uvreapply_compute.h`), from `StateParams.ReadsUserVar`, which
  thingdef sets as it sets `callsSpecial`, for a parameter whose resolve made a user variable's
  `FxClassMember`. It answers a spawner's or client mark's state (the action's parameters, or
  those of a { } block's calls a mirror runs), elsewhere only, or nowhere; a class declaring user
  variables answers a spawner's for any frame that runs `A_ClientsideACSExecute`, as the script's
  `GetUserVariable` shows in no parameter.
- `UserVarWords`: where a class's user variables lie, as four-byte words from its nearest native
  class's size to its own, which only their declarations extend, for a class whose spawner or
  synced `A_Jump` parameters read one (`SNAPUV_READS_SPAWNER`), found once a class on the server
  and the client
  alike. The capture keeps the count of the words off the class's and their hash
  (`SNAP_PROPS4_USERWORDS`), so a value moving moves the slot, and `PropUserWords` packs the words
  from the actor again where the set is written; a set past `SNAP_PROPS_USERWORDS_MAX` is counted
  as truncated, and `UserWordCaptureStats` gives the most words a captured actor held since the
  report, for the `[snap] user words` line.
- `PropTimingBytes`: an actor's features/subtic timing values packed now (`SNAP_PROPS4_SPEEDS`,
  `SNAP_PROPS4_MINTICS`, a pawn's `SNAP_PROPS4_WEAPONS`), after the words the set sends, with the
  flags they need, as the sender writes a set; the capture keeps their hashes in the set, so a
  value moving moves the slot, and an actor with values of its own, or a pawn holding a weapon
  with some, is off its class's. Every own value goes, a frame's as well as a script's, each
  block marking the phases a frame set last (`ActorFrameSet`), and the held weapons go the ready
  and pending ones first (`ComputeHeldWeaponOrder`). A record of an actor keeping sub-tic timing carries its phase
  and carry (`ActorTimingNow`, `ComputeWirePhase`, `ComputeWireCarry`, `SNAPGRP_SUBTIC`).
- `IsSetterState`: a frame that sets a user variable, A_SetUserVar's four or a `{ }` block that
  calls one or assigns one. `MirrorRunsSetter`: such a frame on a mirror of a class whose words
  props carry, which the mirror runs (`MirrorSpawnAction`, a block's `CallRunsOn`) and holds under
  A14 as it holds a spawner, so its readers read its write before the told set comes.

The dirty census by class, whose dirty records the capture writes and which groups their bytes
go to, tallied only under `fua_snap_classcensus` (dev mode, off by default), which netfadepulse
sets, its window allocated as it first tallies:
- `snap_TallyGroups` takes each dirty record's groups, and their bytes, by the class the capture
  took, beside the census by group (not an enter's, which carries all of them).
- `ComputeDirtyClassNote`, `ComputeDirtyGroupName`, `ComputeDirtyClassTop`
  (`computation/dirtycls_compute.h`): a record counts once for its class and once in each of its
  groups with that group's bytes. `fua_snap_dirtyclasses` lists every class's groups, or those
  whose name holds its argument, and `snap_DirtyClassWindowEnd` clears the tallies with the
  report's own.

A pulse's or stealth fade's anchor, so an alpha `AActor::Tick` moves each tic sends no record:
- `snap_FadeWordAlpha`: each captured actor's track this tic, and the alpha its render word
  carries, the anchor's while one is held; the captured state's FADE group carries the anchor,
  holding no property slot, and an id's leave or `PropForget` clears it.
- `ComputeFadeKind`, `ComputeFadeDir` (`computation/fade_compute.h`): the kind an actor's flags
  run, the pulse before the stealth fade as Tick tests them, and its visdir as that kind reads it.
- `ComputeFadeAt`: the alpha and direction a number of tics after an anchor, the pulse to its
  first bounce and then by its 48-tic period, the stealth fade to its clamp, as Tick steps them.
- `ComputeFadeTrack`: one capture of the server's track, the anchor kept while the alpha is where
  it leads, a new one where the alpha moved since the capture before, however many tics a
  catch-up put between them up to `kSnapFadeMoveGap` (35), and none where it held still.
- `ComputeFadeWordAlpha`: the anchor's alpha while one is held, else the live one.
- `ComputeFadeElapsed`: a mirror's tics since an anchor at the tic its animation is at, the
  mirror clock less the tics it is held behind, across the low word's wrap (ghostactor.md).

The unwalkable census, why appearance suppression sent a record the client could not derive,
tallied only under `fua_snap_classcensus` as the dirty census is, which netfastflip sets:
- `NoteAppearDecision`: each of the client pass's appearance decisions, by class, with the
  reason `AppearDerivable` gave.
- `ComputeUnwalkWalkReason`, `ComputeUnwalkReasonName`, `ComputeUnwalkNote`,
  `ComputeUnwalkCount`, `ComputeUnwalkTop`
  (`computation/unwalk_compute.h`): an unknown state or class, phase 255, no earlier appearance,
  past `SNAP_APPEAR_MAX_TICS`, a chain that ends, then the walk's flags: held, the step cap, a
  random duration; or a clean walk that landed elsewhere. Its Fast/Slow reasons are never named
  since Fast and Slow states walk scaled. `fua_snap_unwalkable` lists every class, or those
  whose name holds its argument, and `snap_UnwalkWindowEnd` clears the tallies as the report
  window resets. `ComputeUnwalkSubTicReason` names a walk that crossed a sub-tic frame for that
  instead, a stopped walk keeping its own. `TimedActorByNetID` hands `AppearDerivable` the
  server's actor of a net id, and a state it plays sped (`zx::subtic::ActorStateSped`: its phase
  now, or its own label's) stops the walk as a fraction would, the one it starts from included;
  its other states walk as any actor's do, so speeds on a phase it is not in send no APPEAR.

Cosmetic classes and events (see [Cosmetic actors](design.md#63-cosmetic-actors)):
- `NoteSpawnNetID`: a NetID handed out, counted by what spawned it.
- `NoteCosmetic*` (3): a spawn before its NetID (true when it gets none, at mode 2, or at any mode
  when a client makes it alone), the NetID after it, and each entity record the snapshot emitted
  for it.
- `ComputeCosClientMakes` (`computation/cosmetic_compute.h`): a client makes a spawn alone when a
  fixed row's action (`A_Tracer`, `A_BrainScream`, `A_BrainExplode`) spawned it and the actor
  running that action has a NetID, so its client copy or mirror runs the action too. Which action
  is running is the spawner's state's own, as `CallAction` runs it.
- `ComputeCosSafeNames` (`computation/cosmetic_compute.h`): the actions a class may call and stay
  cosmetic, the user-variable setters, scalar and array, among them; an action on none of the
  classifier's lists makes its class networked, "calls" and the action's name.
- `ComputeCosDress`: a copy event's dress, off its class's material (the one `InitActor` starts
  it on) and holding uniforms of its own, which the event does not carry. A copy so dressed at its
  flush or a held copy's release takes a NetID and enters by snapshot instead, where the TID rule
  could take it (`snap_CosDressRoutes`), so the props carry its look (netdressedcopy).
- `ComputeCosTidRule` (`computation/cosmetic_compute.h`): the reason a routed copy takes a NetID
  at its flush, the first that holds of a TID, a special, args, a script's reference
  (`SNAPCOSR_REFERENCED`) and an actor index (`SNAPCOSR_INDEXED`), or none for an exempt copy.
  `ComputeCosTidExempt` is the exemption: a `+CLIENTSIDEONLY` ACS spawn, a child its spawner's
  client copy makes unless that spawner was refused, or a plain `+NONETID` copy.
- `NoteSpawnRef`: a script took a spawn's reference, by ACS's FUA_NEWREF or fua_LastSpawned
  (`features/actor-refs/actorrefs.cpp`), so a routed copy takes a NetID at its flush and a client
  can name it ([Actor handles](../modding/acs/Actor_handles.html)). A FUA_TEMPREF reference, over by
  the flush, calls it only when something makes it last (`KeepRef` in
  `features/acs-handles/acshandles.cpp`) (netcosref).
- `TakeRefNetID`: a ref to a routed copy is sent before its flush, by ACS's fua_NamedExecuteRefs or
  fua_RefNetID (`features/actor-refs/netrefs.cpp`), so the copy takes its NetID then, with the
  flush's exemptions, and the flush finds no mark (netexecrefs). `ComputeCosRefTakesNetID` decides:
  not once flushed, never a blood spawn, nor an exempt copy.
- `FastProjectileEffect`, `ComputeTrailLeftToClients` (`computation/trail_compute.h`): a fast
  projectile's `Effect` runs through the module, and on a server with the snapshot on, a spawn
  inside a networked projectile's `Effect`, its trail, takes neither a NetID nor an event at any
  events setting, as its client copy or mirror makes it. The server still spawns it, as play code
  may find it. The unit's `ComputeTrailStep`, `ComputeTrailCorrection`, `ComputeTrailStraightOn` and
  `ComputeTrailPoints` are the mirror's, which makes the trail itself (ghostactor.md, Mirror spawns).
- `NoteCosmeticSpawn`'s speed-trail rule: on a server with the snapshot on, a `PlayerSpeedTrail`,
  which `APowerSpeed::DoEffect` spawns, takes no NetID, as legacy never sent it. Its mirror drew
  TNT1A, an invisible frame, so a level-3 client saw no other player's trail, and the player's own
  client drew its own trail beside an invisible mirror (netspeedtrail).
- `MakesSmokeTrails`, `ComputeMakesSmokeTrails` (`computation/trail_compute.h`): a server, the
  snapshot on or off, makes no rocket or grenade smoke in `AActor::Tick`, which each client makes
  for itself by its own `cl_rockettrails`. Before, the server's smoke reached a client as mirrors
  carrying the server's `RF_INVISIBLE`. The unit's `ComputeSmokePeriod`, `ComputeSmokes`,
  `ComputeTicsFlown`, `ComputeSmokeTics` (its `SnapSmokeTics`), `ComputeSmokeJitter`,
  `ComputeRocketSmokeAt` and `ComputeGrenadeSmokeAt` are the mirror's (ghostactor.md, Mirror
  spawns).
- `ComputeCosRow` (`computation/cosmetic_compute.h`): a class's row, by its flags and verdict.
  Only `+CLIENTSIDEONLY` or `+NONETID` routes it; an unflagged class keeps its NetID however
  inert the classifier finds it.
- `NoteFirstTick*` (2): the copy's first tick, where its event is flushed or its hold starts, and
  the end of that tick.
- `NoteScript*` (3): a server script started with the copy as activator, stopped, or changing the
  copy's state or properties; the hold follows them.
- `AcsSpawnScope`, `NoteAcsSpawn`, `NoteMapThing`: ACS spawns and map things.
- `NoteBloodSpawn`, `NoteRipperBlood`, `NoteBloodEvent`, `NotePuff`: blood, splatter and puffs;
  `NoteBloodEvent` is true when the event replaces stock's command.
- `NoteCrushBlood`: a crusher's blood, sent as a ripper's is to every client but a crushed player's
  own, whose mover sprays its own. Stock left it to each client's copy of the crushed thing, which a
  mirror is not (netclientown).
- `NoteOwnMade`, `OwnMade`: what a player's own body made, a popped skull or a frozen body's pieces,
  by net id and generation. That player's client is never told of it, its own copy of the body
  having made its own, where both once showed (netclientown). Every other client gets the server's,
  so a watched player's copy, whose states run there too, makes none (`ServerPlaysPlayerStates`).
- `TagOffClass`: whether an actor's name tag is off its class's, one a script took away among them, for
  the props and for what a joiner on the old netcode is told (netthrutag).
- `SendHead`: what a player looks from once their body let go of them, a popped skull or a frozen
  body's head, by its net id (`SVC2_FUAPLAYERHEAD`), to every other client then and to each that
  joins later, so whoever turns to watch that player looks from it (netskullwatch).
- `NoteUntoldTurn`: `A_FaceConsolePlayer`'s turn on the server, which stock sent nobody. The capture
  goes on giving the angle from before it until something else turns the actor.
- `CosmeticRouted`, `CosmeticMutesSound`: at mode 2, no legacy command may describe a routed copy,
  and its own action sounds are its client copy's to play.
- `ForgetCosmetic`: the copy is destroyed.
- `CatchUpHoldsSound`: declared here and defined in `ghostactor.cpp`. While a client copy is ticked
  forward by its age, a repeat of the same `CHAN_AUTO` sound from it does not start again.

Snapshot sounds (see [Sounds and the derivation
contract](design.md#61-sounds-and-the-derivation-contract)):
- `BroadcastActorSound`: asked by `S_Sound` about every actor sound, flagged for the clients or not,
  since a mirror runs no actions; false when the caller should fall back to the legacy broadcast.
  For an entity whose legacy animation is suppressed, level 2 up, it sends per client, culled by
  rolloff. A sound id goes reliable, design.md §6.1's channel decision, and belief, not the
  channel, keeps it behind the entity it names: attached once the client has believed the entity
  for `fua_snap_sound_entergrace` frames (2), and before that
  positional as `SVC2_SNAPSOUND` through the shared codec (`computation/sound_compute.h`),
  carrying the NetID for a client matched on the sound table, which moves it onto the mirror once
  one exists. A loop on an actor with a net id is different: it goes into the server's looping
  registry (`SERVER_UpdateLoopingChannels`), which the full update replays to a joiner; it goes
  to every client however far (`ComputeSoundCulled`); and it goes by id whatever the belief's
  age (`ComputeSoundGoesById`), since the client keeps it until the mirror enters. From
  `S_SoundMinMaxDist`, an AmbientSound's sound with min and max distances goes the same way,
  culled past its max distance rather than by the attenuation's curve. A one-shot that cut a
  loop from the registry this tic (`SERVER_LoopCutThisTic`) goes by id at any belief age too,
  and a client it is culled for gets a `StopSound` for that slot (`ComputeCulledSoundStopsLoop`),
  so no client keeps a loop the server has cut.
- `SoundEventsCarry`: whether `BroadcastActorSound` takes an actor's sounds, a net id's from level
  2 with `fua_snap_soundevents` on, so `PlayBounceSound` doesn't play a bounce's sound twice. Not
  while its animation still goes legacy (`SuppressesLegacyAnim`, `ComputeSoundsGoAsEvents`): the
  client copy told it plays those sounds, as a rocket fired point-blank explodes there.
- `SoundTaken`: whether `BroadcastActorSound` took a sound on that actor and channel this tic, so
  `A_PlaySound`'s, `A_PlaySoundEx`'s and `A_StartSound`'s own loop `SoundActor`, which would
  arrive second and play nothing, is left unsent.
- `SoundUnplayable`: a sound no client can play (no sound, or no volume), counted and skipped.
- `GhostSoundHandled`, `SendActorStopSound`: whether a mirror's own copy has taken a sound, and a
  channel stop for the gated client, a player's or that of an actor whose sounds go as events, to
  each client that holds it or has been sent it and hasn't answered yet;
  `S_StopSound` takes the slot out of the looping registry itself, at every level.
- `MirrorRemovedByScript`: `P_RemoveThing`'s guard, true for any mirror, which it never removes
  itself; a client script's removal of a standing one, or of the legacy copy in front of one,
  drops it and hides its id ([ghostactor.md](ghostactor.md#the-mirror)).
- `ServerPlaysPlayerStates`: whether this client leaves the sounds of another player's own states to the
  server, their hidden copy here running none from level 2 (netplayercries).
- `ServerPlaysActorSound`: whether the server also plays an actor's sounds -- from level 2, in a
  joined stream, for a non-player with a net id -- which a client path that starts one of its own
  then leaves to it: `PlayLaunchSound` ([apply.md](apply.md)) and `A_FireCrackle`. An actor no
  capture has carried yet is asked for with `bCarried` false, through the same
  `ComputeAnimGoesBeforeCarry` the server decides by, so its sounds are the client's below level 3.
- `PlaysPlayers`: whether every other player is shown on the tic a client plays, which its commands tell and
  a shot is rewound to, from level 2 (netshotdrawn).
- `ClientView`: where a client looks from while that isn't its own living body (`CLC_VIEWPOINT`), by which
  its sounds and records go to it as to one standing there (netspectatorhears). The place counts for a
  spectator and a dead player alone (`ComputeEyes`): a living player gets the eyes of the player it
  watches, where the rules let it watch that one (`snap_MayWatch`, as `ChangeSpy`), and else its own
  camera here, whatever its client says.
- `LegacyLevel`, `SendLegacyLevel`: the level, read through one helper -- a server's own, and on a
  client the server's, which a serverinfo cvar without `CVAR_MOD` would never reach on its own --
  and its send to one client at join; the cvar's callback sends a change to all.
- `SoundTableHash`, `TakeSoundTable`, `SendSoundTable`, `ClientSoundIds`: the sound table check: the
  hash of the first N names, taken once per map, sent after `SnapJoin`, and each client's answer
  from its ack.

Mover capture (see [Movers](design.md#71-movers)):
- `MoverCapture*` (8): one per class, called by the thinkers through `movers.cpp` and `polyobj.cpp`
  at both ends of `Tick`, and the capture counters (`MoverCaptureStats`). Each compares before it
  bumps the slot's `seq`, so sampling every tic and capturing at every transition give the same
  wire.
- `MoverTick`, `MoverReset`: once per pump ahead of the capture, and at a level change.
- `MoverSlotCount`, `MoverSlotRead`: how the per-client pass reads the table.
- `NewMoverGen`: a fresh generation, never 0, from the one counter every slot draws on.
- `MoverPolyStats`: polyobject slots reclaimed, entries over the body cap, rotator re-anchors.
- `FoldPlaneWrite`, `MoverFoldStats`: `SERVERCOMMANDS_SetSectorFloorPlane` and
  `SERVERCOMMANDS_SetSectorCeilingPlane` pass it their player and flags, and a write sent to every
  client (`MAXPLAYERS`, no flags) folds its height into a GONE still pending on that plane
  (`ComputeWriteFoldsGone`) and bumps its `seq`, so every client is sent it again and a late GONE
  cannot undo the write, counted on the `[snap] movers` line (B.43,
  [Appendix B9](design.md#b9-a-doors-open-that-a-gone-already-in-flight-closes-for-a-datagram)).
- `MoversOn`, `MoverGate`, `MoverServerStops`, `ServerMoverGateStats`: the capture's gate, the
  legacy mover gate latched once a pump, the call in each stopped legacy mover command, and what it
  stopped. `ServerGatesLegacy` ([movers.md](movers.md)) exposes the same latch to the mover code.
- `MoverSend*` (6), one a class: the sounds a mover's own legacy command used to
  carry, sent by sector so a gated client still hears them (`SVC2_DOORSOUND`, `SVC2_FLOORSOUND`,
  `SVC2_MOVERSOUND`, read in [apply.md](apply.md)); `MoverSoundStats` and `MoverSoundStatsByKind`
  count them against the legacy path, and `SendMoverGateTo` tells one client the latch's state at
  its join.
- `TracePlaneWrite`: a plane write from outside a mover thinker, behind `fua_csnap_planetrace`.

## Settings and commands

Master switches, server only: `fua_snap` (the capture), `fua_snap_send` (send deltas) and
`fua_snap_nolegacy` (suppression level 0-3, and 0-2 are retired in Phase 6). Every server runs `fua_snap 1`,
`fua_snap_send 1` and `fua_snap_nolegacy 3` by default; `fua_snap 0` is the legacy netcode.
The legacy mover gate also needs `fua_snap_movers`. Each level stops what the one below does and
more, by the class each command in `sv_commands.cpp` tests: 1 motion (the MoveThing commands and
SetThingAngle), 2 animation (SetThingFrame, SetThingState, deaths and missile explosions), 3
existence and the other per-actor commands (spawns, DestroyThing, the SetThing property commands,
ThingActivate, ThingDeactivate and the whole exact move), but for a thing whose own start or
switching acts on each client, which no mirror runs: a map marker, a spark, a sound sequence, a sound
environment and a music changer (`AActor::ActsOnClient`, netlevel3things). PlayBounceSound stops wherever the
bounce's own sound goes as a sound event (`SoundEventsCarry`), so from level 2.
At 1 and 2 the client keeps a real actor that has stopped moving, a marker of where the entity was;
at 3 the mirror is the only one, but for those things, which go on as at 2.

Operating parameters (archived): `fua_snap_maxbytes` (per-frame payload, uncompressed, across
datagrams), `fua_snap_cull_dist`, `fua_snap_views` (16: the most places a client is taken to see
from, 1 its eye alone; [viewpoints.md](viewpoints.md)),
`fua_snap_bandreserve` (the share reserved for the bands below
d0), `fua_snap_sound_entergrace` (2: the frames an entity is believed before its one-shots go
attached; belief already includes the round trip), `fua_snap_movers`, `fua_snap_maxcatchuptics`
(8: the tics one pump may run before the rest are dropped; 0 uncapped).

Unarchived, so a restart returns them to their defaults: `fua_snap_cull_fov`,
`fua_snap_missile_dist`, `fua_snap_entergrade`, `fua_snap_soundids`, `fua_snap_soundevents`
(snapshot sound events at all, the A/B switch beside it), `fua_snap_zstd_level` (the
world diff's compression, for the recorder and the wire-cost line only), `fua_snap_cosmetic_events`
(2 act, the default; 1 report only; 0 off, the A/B), `fua_snap_cosmetic_dist`,
`fua_snap_cosmetic_bytes`.

Reports and tools: `fua_snap_stats` (report every N seconds, 0 off: the server's to the log file
alone, the console saying once where it goes, or that no log file is open or `msg` above 0 drops it;
a client's own to its console), `fua_snap_cosmetics` with an optional filter (the classified
cosmetic set), `fua_snap_record` with a file name and `fua_snap_stoprecord` (the `.zsnap` recorder,
server only, both `UNSAFE_CCMD`, so typed or bound but never run by a script), `fua_snap_planedump`
(no argument, all, or a sector index), `fua_snap_sectorcheck` with a tag, `fua_snap_soundcount`, `fua_snap_eyes` (server only; whose eyes each
client is culled by, and where they are), `fua_snap_polycheck`, `fua_csnap_planetrace` (client only; a
sector index, -1 for every write) and `fua_snap_linkcensus` (the link graph at each join).
`fua_snap_planedump` walks `sectors[]` by index, since a linked lift is driven from a control sector
that is not the one on screen; run it on the server and each client at the same moment and diff the
output. `d` is the authoritative plane, so a sector at another `d` on one machine is the divergence;
`texz+d` (0 for an unsloped plane) and `vbo` (VALID when the flat is drawn from the cached buffer)
are local consistency checks; a sector with 3D midtextures adds the first attached line's mid y
offset per plane. `fua_csnap_planetrace` is keyed on the index too, since a control sector's tag
differs from those of the sectors it drives, and prints a signed delta per write with no threshold.

Reproducers: `fua_snap_debug_ackdelay` holds each client's acks N frames, `fua_snap_debug_loss`
drops N% of snapshot datagrams, `fua_snap_debug_deathloss` drops each client frame carrying a
death's first copy (B.23), or at 2 only the datagrams that tell of it, `fua_snap_debug_cut` loses
every snapshot and ack for N tics of the level's from tic `fua_snap_debug_cutfrom` on, and again
each `fua_snap_debug_cutevery` tics after, the cosmetic events still going,
`fua_snap_debug_holdback` holds N% of them back and sends each `fua_snap_debug_holdbackgap`
datagrams later (1 to 64; 12 by default, past the reorder window and
inside the ack history, a datagram arriving after it was declared lost; past 32, beyond the
history), and `fua_snap_debug_resetsplit` delays a reset's `DestroyAllSectorMovers` by N tics.
`fua_snap_debug_chunkdelay` holds each client's chunk datagrams 0 to N ms after its pump, drawn each
pump (N at most 25), so they arrive apart from the tic's reliable packet as the bad roll's do: each
client's are kept as built with its cosmetic events, in order, and sent from `ServerBetweenTics`
once due, nothing sleeping in the pump; any still held go at the next pump, before its capture.
The refresh line counts the holds and those sent at the next pump, which a heavy tic leaves less
of its wait to send in.
`fua_snap_debug_presencelog`, a number of seconds, appends at that interval each client's frame and
the ids it may hold to `snappresence-sv.txt` in the module's folder (`PresenceLog`), for
`tools/snapshot/presence_diff.py`. `fua_snap_debug_refcheck` (in `clienttrack.cpp`) checks every
client's references after every ack and prints `[snap] reference check`. `fua_snap_debug_jumplog`
logs the draws a mirror must make as the server did, on both ends; the module README's Dev tools
lists its lines and the scenarios that read them.

## Rules that must hold

- **The fade steps stay Tick's.** `ComputeFadeAt` copies `AActor::Tick`'s visibility pulse and
  stealth fade, so a change to either changes it, or every mirror draws its own phase.
- **The gravity law stays `GetGravity`'s.** The server checks the law against what its missile
  actually did, so `ComputeGravityAccel` changes only with `AActor::GetGravity`.
- **Due west is not "not moving".** `ComputeRunStep` scales `atan2` with a shortened pi, which puts
  due west at 65534 rather than on the 0xFFFF that means no heading; the run step's test pins it.
- **The packet overhead counts the snapshot command's header.** `SNAP_PACKET_OVERHEAD` (28) is
  `SVC_UNRELIABLEPACKET` (1), the extended command and `SVC2_SNAPSHOT` (2), the header's frame,
  game tic and datagram sequence (longs), map stamp, reset count and ack lag (bytes), newest
  reliable sequence and payload size (shorts), 19 in all, and the 5 bytes of slack
  `SERVER_CheckClientBuffer` keeps, rounded up from 27: a byte over makes a datagram larger than
  the operator asked for. A header change changes it.
- **The chunk cut's bound is the id encoding's.** `ComputeChunkCuts` cuts at `chunkBytes - 1`
  because a record opening a chunk pays a raw id, at most one byte over its estimated gap id
  (`format.h`); a change to the id encoding changes that byte.
- **Every per-client lifecycle call is wired.** `ClientConnected`, `ClientDisconnected` and
  `MapChanged` reset what a slot or a map's ids mean; a missed one is a correctness failure, not a
  leak.
- **Suppress only what a snapshot record replaces.** No NetID, a player, or capture without sending
  means the legacy command still goes out.
- **What a client makes alone travels no way.** A spawn inside a fixed row's action that a networked
  actor runs takes neither a NetID nor an event, whatever its class's flags or the events setting:
  the client copy makes its own, and either would double it.
- **An effect actor the clients draw themselves keeps no NetID.** `ClientEffect` frees it before the
  capture pass can see it, since the pass takes every actor with a NetID and a three-tic fog would
  enter and leave in one breath.
- **A set is told once a client, and only a second change takes a slot.** The telling waits on
  no record of the entity's own and goes only to a client that has acked holding it, so nothing
  is dropped as an orphan and a lost telling is repaired by telling again. An older client
  reads the same event it always did.
- **A property slot is marked by the capture pass and swept at its end**, and its generation comes
  from one counter that never repeats and never reaches 0, so a reused slot cannot read as the
  previous occupant's set.
- **A file name the module writes carries no path separator**, and every path is resolved inside the
  module's own folder, so a command cannot be made to write elsewhere.
- **The report never stalls a tic.** Every line goes through the queue, one line per pump:
  `snap_Say` for a report line, printed at `PRINT_LOW` to the log file alone, and `snap_Warn` for a
  line the operator must see on the console too. A report due while the last is still draining is
  skipped and counted. Anything printing from inside the tic loop goes through that drain.
- **Count per game tic, not per pump.** Rates divide by the window's simulated tics; under catch-up
  one pump spans several.
- **A print and its reset share one condition**, and a counter read by two lines is read once.
- **One walker, one encoding, one resolver.** Appearance suppression and its census walk with
  `WalkChain`, the capture encodes with `QStateForState`, and both ends resolve with
  `StateFromQState`, the client's mirrors included. Two that disagreed would suppress a record
  nothing then corrects.
- **Mover capture compares before it bumps `seq`, and each class leaves out what its `Tick` changes
  every tic**: the planes, the countdowns, a door's floor distances (`botDist`, `oldFloorDist`), a
  polyobject's position and angle and its actions' speeds. On a plat that is `m_Count`; on a floor,
  the reset, pause and step counters. The constants a countdown reloads from (a plat's `m_Wait`, a
  floor's `m_Delay` and `m_PerStepTime`) are compared, and all of it rides the record, so a client
  joining mid-wait gets the live values.
- **A gone mover slot is held until every started client has acked its GONE**, with a backstop in
  frames for clients that never acked.
- **One recording, one map.** A map change forgets presence without writing leaves, and the next map
  may take another frame than the one the header carries, so `MapChanged` stops the recording and
  the stop line says why (`stopped (map changed)`). For the same reason `fua_snap_record` refuses to
  start with no map loaded. The recorder also stops at `fua_snap_stoprecord` and on a failed write,
  but not at quit, so a recording running when the process ends has a cut-off tail
  ([stream.md](stream.md)).
- **Server cvars are not set from a client.** Both ends register every server setting; set on a
  client it echoes a value and does nothing.

## Engine hooks

Each site carries a `[Kaori-Chani]` line. Twenty-nine stock files call this header:
- `unlagged.cpp`: `PlayerPastAt` in `UNLAGGED_Reconcile`, for a shooter whose client told the tic it
  drew the others on, and `ForgetPlayerPast` in `UNLAGGED_ResetPlayer`.
- `sv_main.cpp`: `SERVER_Tick` calls `ServerTick`; the client connect, disconnect and ack paths; the
  sound table after `SnapJoin` and each ack's answer; the sector skybox table after the default
  skybox in the full update (`SendSectorSkyboxes`); the remote `MovePlayer` gate; the unreliable
  send's accounting; the reliable flush and its send time (`CountLegacyFlush`,
  `CountLegacySendRaw`); the mover gate at a join (`SendMoverGateTo`); the catch-up clamp
  (`CatchUpTics`); and the wait between tics (`ServerBetweenTics`).
- `sv_commands.cpp`: `WeaponJumpTold` in `SERVERCOMMANDS_SetPlayerPSprite`, whose jump then goes as
  `FuaPlayerWeaponJump`; the legacy suppression tests in the actor and local-player commands
  (`SuppressesLegacy`, `SuppressesLegacyAnim`,
  `SuppressesLegacyLocal`, and `SoundEventsCarry` on the
  bounce sound), `CosmeticRouted` and `ComputeModelTextSends` in
  `SERVERCOMMANDS_FuaThingModelData`,
  `GateOn`, the mover gate's stops, the reset count, map stamp and frame on
  `DestroyAllSectorMovers` and `SnapJoin`.
- `features/net-replication/actorstate.cpp`: `SendDeathHealth` sends a dead non-player's health when
  `SuppressesLegacy` stops the `KillThing` that carried it.
- `features/net-replication/statechange.cpp`: `ReadFlagWords` before and after an actor's own state action, and
  `SuppressesLegacy` for whether clients still run it; `statesounds.cpp`: `ServerPlaysPlayerStates`;
  `stateprints.cpp`: `SuppressesLegacyAnim` (`[MGOOOOOO]` lines).
- `s_advsound.cpp`: `SuppressesLegacy` in `AAmbientSound::Tick`, so a server plays what no client's copy will;
  `g_shared/a_debris.cpp`: `SuppressesLegacyAnim`, by which the server sends the dirt a client's copy made.
- `features/actor-refs/netrefs.cpp`: `SuppressesLegacy`'s existence class picks the actors whose net
  refs `SendExecuteRefs` sends each client by what it holds.
- `features/decorate-blocks/blocks.cpp`: installs `SetFrameCallReader`, with a `[Doruk-Aksoy]` line,
  and on a mirror calls `MirrorWritesUserVar` before a block's assignment to a user variable and
  `NoteMirrorUserWrite` after it.
- `p_mobj.cpp`: spawns (`NoteCosmeticSpawn`, `NoteSpawnNetID`, `NoteCosmeticNetID`), blood, splatter
  and puffs, routed-cosmetic tests, `ClientEffect`, `MakesSmokeTrails` before `AActor::Tick`'s
  smoke, and `KeepEnded`, `ForgetCosmetic`, `ForgetCarried` and `ReleaseNetID` from
  `AActor::Destroy`;
  `NoteDetour` at the top of
  `AActor::SetState` while `g_bSnapDetourWatch` is up.
- `p_interaction.cpp`: `NoteDeath` before `AActor::Die` enters the Death it chose.
- `features/actor-hold/actorhold.cpp`: `NoteHeldTic` on each state clock step a hold skips, and
  `StateKeeps` for the picture a pose takes from a state and for what the actor shows after it.
- `d_main.cpp`: `ForgetClassData` before a restart frees the class data.
- `features/effects/effects.cpp`: `AnyReachableState` for a `FUA_EFFECT` class's verdict.
- `dthinker.cpp`: the first-tick hooks around a thinker's first `Tick`, and `NoteFreezeTic` before
  `RunThinkers`' `STAT_DEFAULT` list.
- `g_shared/a_fastprojectile.cpp`: `FastProjectileEffect` in place of `AFastProjectile::Tick`'s
  `Effect` call, and `features/swept-missiles/sweptmove.cpp` the same in `EmulateQuietFastStep`,
  which runs the trail of each quiet step the sweep skips.
- `g_doom/a_scriptedmarine.cpp`: `NoteMarineSprite` at the end of `SetSprite`.
- `g_doom/a_revenant.cpp`: `TracerTic` for `A_Tracer`'s `level.time` gate.
- `p_acs.cpp`: script start, stop and change on an activator, the ACS spawn scope, the
  routed-cosmetic test.
- `p_setup.cpp`: `MapChanged`, `TakeSoundTable`, `ServerMapFrame` and map things.
- `s_sound.cpp`: `BroadcastActorSound` (from `S_Sound` and `S_SoundMinMaxDist`),
  `SoundUnplayable`, `GhostSoundHandled`, `SendActorStopSound`, and on the client
  `CatchUpHoldsSound`.
- `g_doom/a_archvile.cpp`: `ServerPlaysActorSound` in `A_FireCrackle`, so a client running the
  fire leaves its crackle to the server from level 2.
- `g_game.cpp`: `ResetEnd` at the end of a map reset, and `SendDefaultSkybox` when the reset
  moved the default skybox.
- `p_plats.cpp`, `p_ceiling.cpp`, `p_floor.cpp`, `p_doors.cpp`, `p_pillar.cpp`: `MoverServerStops`
  in the legacy mover commands and the sound sender each one's own sound moved to;
  `po_man.cpp`: `MoverServerStops` alone.
- `p_linkedsectors.cpp`, `cl_main.cpp`: `TracePlaneWrite` on plane writes.
- `p_teleport.cpp`: `TeleportFogs` for a teleport's pair, and `NoteTeleport` in `P_Teleport` and
  `EV_SilentLineTeleport`; it is called too in `p_things.cpp`'s `P_MoveThing`, `p_mobj.cpp`'s
  `P_SpawnPlayer` and the mikoportal's wrap, `thingdef_codeptr.cpp`'s `A_Teleport`, `p_acs.cpp`'s
  `fua_SetActorOrigin` and `sv_main.cpp`'s warp cheat; `p_acs.cpp`'s `Warp` and
  `thingdef_codeptr.cpp`'s `A_Warp`: `NoteWarp`.
- `a_pickups.cpp`, `p_things.cpp`, `p_map.cpp`, `invasion.cpp`, `a_morph.cpp`, `a_bossbrain.cpp`,
  `a_dsparil.cpp`, `a_rebels.cpp`, `thingdef_codeptr.cpp`: `ClientEffect` for an effect the clients
  draw, and `CosmeticRouted` where a legacy command would describe a routed copy; `p_things.cpp`
  also `MirrorRemovedByScript` as `P_RemoveThing`'s guard, and `thingdef_codeptr.cpp` `SoundTaken`
  before `A_PlaySound`'s, `A_PlaySoundEx`'s and `A_StartSound`'s own loop `SoundActor`, and
  `MirrorWritesUserVar` and `NoteMirrorUserWrite` in A_SetUserVar's four,
  and `JumpDrawScope` in `A_Jump`.
- `p_map.cpp`'s `P_DoCrunch`: `NoteCrushBlood`. `p_user.cpp`'s `A_SkullPop`, `g_shared/a_action.cpp`'s
  `A_FreezeDeathChunks` and `thingdef_codeptr.cpp`'s `A_Burst`: `NoteOwnMade` and
  `ServerPlaysPlayerStates`, the first two and `sv_main.cpp`'s full update `SendHead`, and the
  second `PutAwayBody` (`[MGOOOOOO]` lines). `cl_main.cpp`'s `SetThingNetID` calls `TakeBackBody` for
  such a body the server gives a new id.
- `netcommand.cpp`, `packetarchive.cpp`: legacy command and resend accounting.

## Tests

The eleven units are GoogleTest files under the 100% line gate, and each takes all of its unit's
lines and branches. `computation/law_compute_test.cpp` takes the gravity law at `GetGravity`'s
values, truncation included, and the run step through a stop, a first moving tic, held headings,
turns either way, velz changing, constant acceleration, a step off the course and a change of speed,
each ended run's bucket, the caps, the wrap at west and due west. `computation/budget_compute_test.cpp` takes the packet room, the frame budget
and the chunk limit at their floors, the bank's refill, the pick order and the fit, a capped pump's
overflow, and the chunk cut over fixed and random frames with the events command's append.
`computation/catchup_compute_test.cpp` takes the clamp inside the cap, past it and uncapped, the
run's start, its break on a clean pump and its dilation, and the warning's three conditions -- the
run's length, a level load's grace and the rate limit -- with the millisecond counter wrapping under
it. `computation/cosmetic_compute_test.cpp` takes a fixed action run by a networked actor, which a
client makes alone, and each other case, which stays the server's, and each row by flags and
verdict, an unflagged inert class networked. `computation/flags_compute_test.cpp` takes the carried
mask, which leaves out the module's own bits and `MF_FRIENDLY`, the internal list word by word, a
capture holding only the carried difference, a bright state's bit left to the mirror's own state,
the apply rule keeping the forced bits and `MF_FRIENDLY`, and the summary's zero for no words.
`computation/entryage_compute_test.cpp` takes a 4-tic and a 1-tic self-loop, a random stay, an
A_SetTics raising and lowering tics, and an endless or frozen stay; then a noted 2-tic loop
under a 3-tic catch-up, a death seen four tics late, an A_SetTics after a noted entry, a stale
note, a note since the last capture and a noted spawn; and a state told again after a lost hold.
`computation/skybox_compute_test.cpp` takes the wire id, which only a
present viewpoint with a 16-bit net id that is not a stack point carries, a sector going in the
table for a plane or a bit, a kept plane replaced by its latest viewpoint and an id of 0 kept as
nothing, and the planes of one net id in the order kept. `computation/modeltext_compute_test.cpp`
takes the send, refused only for a routed cosmetic without a net id, an id's latest text kept, an
empty or null one forgetting it, and id 0 keeping nothing.
`computation/trail_compute_test.cpp` takes
the server's rule, which leaves a spawn to clients only inside a networked projectile's `Effect`
with the gate on, the step as an eighth of the xy velocity or else of the speed, and the mirror's
spawns: eight to a tic's advance, as many however frames split it, a short advance only carrying,
none when not flying, none for a jump past the travel, and a carry out of range starting over.
`computation/filename_compute_test.cpp` takes a plain name, an empty one, a path and a device's.
`computation/fade_compute_test.cpp` takes the kind and direction, the pulse against a copy of
Tick's loop from ten starts either way over 400 tics and over an hour by its period, the stealth
fade either way from seven starts and three floors past its clamp, a rise landing on opaque, a
read before the anchor and a bad wire's alpha, and the track's keep, re-anchor, drop on a still
alpha, a missed tic, another kind, an alpha outside 0 to opaque and the anchor's alpha the wrong
way, and the elapsed tics at, behind and before the anchor and across the wrap.

No self-test block covers the rest of this file: the capture needs a running server. What checks it:
- the `[snap]` report, whose lines each count what a mechanism did, so "on" and "ran" read apart;
- `fua_snap_record` with `fua_snap_verify` on the result ([selftest.md](selftest.md)), which decodes
  the world diff through the client's decoder, and `tools/snapshot/zsnap_info.py --decode` as an
  independent reader ([tools.md](tools.md));
- `fua_snap_planedump` diffed across server and clients for movers;
- the client's checksum, which tests each record against the state the server believes the client
  holds, and reports DIVERGED when they disagree.
