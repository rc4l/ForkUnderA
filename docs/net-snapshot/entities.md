# entities: the ghost table, sampler and clock model

Covers: src/zandronum/src/features/net-snapshot/entities.h, src/zandronum/src/features/net-snapshot/entities.cpp, src/zandronum/src/features/net-snapshot/computation/clock_compute.h, src/zandronum/src/features/net-snapshot/computation/clock_compute.cpp, src/zandronum/src/features/net-snapshot/computation/clock_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/sample_compute.h, src/zandronum/src/features/net-snapshot/computation/sample_compute.cpp, src/zandronum/src/features/net-snapshot/computation/sample_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/turn_compute.h, src/zandronum/src/features/net-snapshot/computation/turn_compute.cpp, src/zandronum/src/features/net-snapshot/computation/turn_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/join_compute.h, src/zandronum/src/features/net-snapshot/computation/join_compute.cpp, src/zandronum/src/features/net-snapshot/computation/join_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/ownfire_compute.h, src/zandronum/src/features/net-snapshot/computation/ownfire_compute.cpp, src/zandronum/src/features/net-snapshot/computation/ownfire_compute_test.cpp, src/zandronum/src/features/net-snapshot/computation/generation_compute.h, src/zandronum/src/features/net-snapshot/computation/generation_compute.cpp, src/zandronum/src/features/net-snapshot/computation/generation_compute_test.cpp

## Responsibility

The client's half of the entity stream that needs no engine type: the decoder that applies a
snapshot payload to the ghost table, the sampler that turns a ghost into a pose for a render time,
and the model of the server's clock that dates records. Everything the engine must do with a record
(a mirror, a psprite, a property set, the prediction ring, a mover thinker) is behind an installed
hook, so the same code runs against live datagrams, a `.zsnap` recording (`fua_snap_verify`,
`fua_csnap_analyze`) and the fuzzer. The mirrors are `ghostactor.cpp`
([ghostactor.md](ghostactor.md)); the datagram around the payload is `apply.cpp`
([apply.md](apply.md)); the local player's block and its census are `localpred.cpp`
([localpred.md](localpred.md)), which this port keeps in the module rather than in stock
`cl_pred.cpp`.

The design: [Client: the ghost table and sampler](design.md#6-client-the-ghost-table-and-sampler),
[Extrapolation](design.md#extrapolation), [Time base and tick
synchronization](design.md#8-time-base-and-tick-synchronization) and [The local
player](design.md#42-the-local-player).

## The model and the drawn sample

Each ghost keeps two views. The **model** (`nextState`) is the in-order fold of every record, the
state the server's checksums describe. The **drawn sample** is the newest entry of a ring of
`CLENT_GHOST_HISTORY` samples; it starts as the model and may carry a branch event's state and
position on top. Later records merge onto the model, never onto the overlay.

Every group has a frame stamp (`groupFrame`). A record older than a group's stamp leaves that group
alone, so arrival order cannot undo the fold: a late record goes into the model only for the groups
no newer frame wrote, into the drawn sample only where the game clock allows, and pushes no history.
Its place goes there unless an event placed the actor since (`ComputeLateShown`), as a part of a place
no newer record tells stands still: a step sideways a rise overtook would otherwise stay undrawn
until the next one (the netreorder scenario's steps).
A leave stamps all fifteen groups, so a re-sent enter or update that the leave overtook is refused,
including a leave for an id the client does not hold: an enter it overtook is refused when it lands
and counted apart (`LateEntersUnheld`). An enter sent again for a ghost already here stamps all
fifteen too: it leaves out a group at rest, whose value is the class's, and an older enter's own
value of that group would otherwise go in after it (the netreorder scenario's changed size). Each late record also counts in `SnapApplyStats.late`, which
`VerifyFixture` fails on, since a recording's tics only go forward.

## Applying a payload

`ApplyDelta`, one call per datagram, with the frame number, the game tic and the arrival time:
1. Notes the payload's frame and game tic (`ApplyingServerTic`), counts an older or repeated frame
   number, advances the newest frame and game tic only forward, and feeds the clock model.
2. Restarts the id cursor (`IdCursorReset`): one payload is one datagram, decodable alone.
3. For each record, reads the id and the mask (its second byte from v36, through `ReadRecordMask`
   at the stream's version; a short one or a bit it does not know abandons the payload), then:
   - **an event** (the event bit is tested first): its length comes from `EventRecordBytes`. A
     self-describing type this build does not know is skipped; an unknown fixed type or a truncated
     one abandons the rest of the payload. The rest go to the event applier below.
   - **a leave** (mask 0): marks the ghost absent and forgets its acceleration and last event,
     unless a group is stamped after it; one for an absent ghost is counted as redundant and still
     stamps it, unless a newer stamp is held.
   - **a record for an absent ghost** that is not an enter, or that the leave overtook: read past by
     its length and not applied. One at or after the leave is an error, since the server believes in
     an id this client does not hold.
   - **an enter** onto an absent ghost: seeds the ring with the state, notes the id for
     `EnteredIds`, and records the shooter NetID. A different shooter on a present id is a new
     missile in a reused slot. An enter with velocity remainders keeps the exact velocity they give
     with its steps, for the mirror to take once (`TakeGhostExactVelocity`); remainders on any
     other record are an error.
   - **an enter of another generation** on a present ghost, not late: a new occupant's (v46),
     so the old one leaves as above and this enters as on an absent ghost, a remake. An enter
     that starts an occupancy takes its generation and its shooter's, dates the occupancy a tic
     before its datagram's game tic, as that datagram's events are dated, and moves
     `GhostOccupancy`; a re-sent enter moves neither.
   - **an update**: pushes a new sample built from the model, keeping position and appearance from
     the previous sample where the record did not carry them, and measures Z acceleration when
     velocity arrives (adopted only when two readings agree).
4. Verifies the checksum of a record carrying VELMISC against the merged model, counting it as
   unsettled when `SetDatagramGapBehind` said a datagram missing before it may not yet be repaired
   in the server's model.

A malformed id, a truncated record or an unknown fixed event type ends the payload with an error
count; the caller still acks the datagram.

## Events and sinks

An event dated before its ghost's occupancy began (`ComputeEventBeforeOccupant`) is an earlier
occupant's arriving late, refused and counted (`OccupantStats`): a branch and a teleport by their
tics, a detour by the tic it ran and a property set by its datagram's tic less one. The local
block, psprites and movers name no occupant.

The event applier handles the five types:
- **Mover**: decodes the envelope, checks the body's length with `MoverRecordBodyBytes`, and hands
  it to the mover sink. A mover names no entity, so this runs ahead of the id and presence tests.
- **Local block**: to the local sink, with the frame's game tic, ahead of the presence test, since
  the local player has no mirror. The tic is the frame being applied, not the newest seen: an
  out-of-order payload's records are still applied, and a stale block stamped with the newer clock
  would defeat the sink's ordering guard. Branch events take the newest tic instead, as the epoch of
  their 16-bit field.
- **Psprite**: to the psprite sink, for a present ghost, with the record's age: how far the newest
  frame is past the one being applied, as the record is its frame's own capture. `HeardGameTic` is
  whether all of a tic's frame came, so a tic with no record can be told from one lost, and
  `EndedGameTic` the newest tic with no more of its frame on the way. `SettledGameTic` is the
  newest a loss on which is settled, nothing sent again to come of it (`ComputeHeardSettled`).
- **Properties**: to the property sink, for a present ghost; a body that does not hold what its
  flags claimed is refused and counted (`PropsEventStats`). The payload is whole rather than a diff,
  so a client that missed one never holds half a set ([format.md](format.md)). One from an older game
  tic than the ghost's newest is passed over and counted (`PropsLate`), as a set overtaken on the way
  would put the older look back for good (netreorder); a new occupant's first is taken whatever its tic.
- **Teleport**: for a present ghost, its tic on the game clock, a later one standing, which the
  sampler and the smoothing read; reset by the ghost's enter and leave.
- **Branch**: dropped when the mirror does not animate (the animates hook) or when it repeats the
  last event applied. Otherwise its state and position are written into the drawn sample, each only
  where it is newer on the game clock than what the sample holds, and `eventSeq` is bumped so the
  mirror resyncs. A record telling the state last told, entered anew, bumps it too
  (`clent_NoteToldAgain`), as a mirror goes by the state's index: a client that lost a whole hold is
  told the state after it, which may be the one it had.

Each sink and lookup is an installer hook that returns the one it replaces:
- `SetMoverSink`: installed by `movers.cpp` (`MoverInstallSinks`).
- `SetLocalSink`: installed by `localpred.cpp`.
- `SetPSpriteSink`, `SetPropsSink`, `SetDetourSink`, `SetAnimatesLookup`, `SetLawGravity` (the
  server's gravity law, `LawAt`), `SetRiddenLookup` (whether something rides a net id's actor),
  `SetHomingLookup` (whether a class is a missile no gravity pulls),
  `SetFreezeExemptLookup` (whether that actor moves through a time freeze), `SetStandLookup` (the
  height a player's record is drawn at, and how tall they hang) and `SetLeadLookup` (where it has
  them a tic and two on, [lead.md](lead.md)), both for `ClientPlayerPast`:
  installed by `ghostactor.cpp`. A `SNAPEV_DETOUR` reaches its sink only for a mirror running the
  state machine, as a branch does, dated a tic before its stamp (`ComputeDetourTic`) as a props set is.
- `csnap_replay.cpp` clears the sinks for a replay, installs its own animates lookup, and installs
  the law only on a map whose checksum matches the loaded level's; `fuzz.cpp` clears them all,
  keeping the mover sink in its "sinks" mode. Both put back what they replaced.

A record that reaches a missing sink is counted (`noSink`), which separates "feature off" from
"installer never ran".

## Sampling

`SampleGhost` draws the newest state, extrapolated where the motion is predictable, with no render
delay. Ages are measured from each record's date on the clock model when `fua_csnap_age_servertime`
is on and `ComputeAgeSource` trusts the model, otherwise from arrival. A ghost is not drawn before
its enter arrived. The exits, in order:
1. **ahead**: a ballistic missile whose position is dated after now is drawn between its two
   positions bracketing now (`ComputeAheadFraction`, `ComputeHermite`), unless `ComputeFlightJoins`
   says the two were not one flight.
2. **extrap**: a ballistic missile is carried along its velocity for at most `MissileCapMS`, by the
   gravity law when the hook answers and by the measured acceleration otherwise (`ExtrapLaw`,
   `ExtrapBallistic`, the same code the server's suppression predicts with).
3. **extrapvel**: a non-player ghost with a missile bit and a wire velocity (a missile not yet
   proven or one that turns, or a monster's charge) is carried for at most `CLENT_VELEXTRAP_MS`, but
   a missile no gravity pulls (`SetHomingLookup`), as a homing one, as long as a ballistic one
   (`ComputeVelocityCapMS`), along its turn: the rate its heading turned over the last
   `SNAP_TURN_TICS` tics (`ComputeTurnRate`), 0 for fewer than two turns one way in them. When the
   newest record lacks x and y, they run on from the record that carried them, clamped to its
   rounding cell. A body (no missile bit) falls through.
4. **carried**: a non-player ghost with a wire velocity whose last three positions lie within a
   quantum of one line at one speed (`ComputeSteadyRate`), such as a thing a conveyor pushes, runs
   on at that rate for at most `CLENT_VELEXTRAP_MS`, so it does not stall and jump with each record.
   Not one something rides (`SetRiddenLookup`, a host features/sticky counts, or the server's
   `SNAPMISC_RIDDEN`, for a stick that came before its mirror): its rider, stuck and so
   without a wire velocity, is held at its newest record, and would trail the host.
5. **heldnew**, **heldmove**, **held**: everything else is drawn at its newest record. A ghost with
   one sample cannot have a velocity; one whose last two positions differ froze mid-stride, which
   the census counts apart.

**A death's event ends a missile's flight.** An event sets a state, a place and a tic, and leaves
the missile bits and the velocity to records, so a ghost whose hit's record was lost flew on from
the hit until the group was sent again, after most Deaths are over. `SNAPEV_BRANCHDIED`, or
`SNAPEV_BRANCHWAY` where its head tells a way ([ended.md](ended.md)), is marked on the ghost beside
its state, which stays the server's for the checksum, and `clent_FlightOver` asks
`ComputeFlightOver`: until a velocity newer than the death, or an enter, the sampler and
`GhostPathAt` have it at the event's place, no missile, still and with no smoke of its own
(`ComputeFlightEnds`). A charging monster that slams ends the same way.

**A time freezer's tics are no part of an age.** `SNAPEV_FREEZE` tells which tics one held
(`ClientFreeze`), and a position's and a record's dates move on by those since (`clent_ThawedFrom`,
`ComputeFreezeAgeMS`), the one in progress by its share, so a missile hangs where the server's does
and its cap doesn't run out meanwhile; the gravity law's velocity and the measured acceleration
count the tics that ran, and so does `GhostPathAt` past the newest position. The server's
suppression leaves the same tics out ([clienttrack.md](clienttrack.md)). What the lookup calls
exempt moves on through it.

The pose carries what the mirror needs beyond position: the path an extrapolation took (for the wall
sweep), the age in tics since the newest record (`ageTics`) and since appearance was last carried
(`appearAgeTics`), since the capture that carried it (`appearToldTics`), and the tic gap between the
last two positions.

The sampler is `sample_compute`, a pure unit. `clent_SampleInner` gathers the ghost's ring and
fields, its dated ages and the frame's shared inputs (`SnapSampleGhost`, `SnapSampleContext`), calls
`ComputeSample`, and counts what it returns (`SnapSampleOut`): the exit, how a dated-ahead attempt
ended, whether the missile cap held it, whether the gravity law ran, and the extrapvel exit's cap
and cell. The exit's name, the missile, gravity and held censuses and `SampleExit` stay here.

A homing missile's turn is `turn_compute`, a pure unit. Every velocity told goes into the ghost's
log (`SnapTurnLog`, `ComputeTurnTake`), where one over 45 degrees off the last, a bounce, starts it
over, and `clent_Turn` takes the rate at the newest record, without the tics a freezer held it. The
8 tics are two of a Revenant's tracer's turns, which come one tic in four. The path is short
straight legs ending at tics 1, 2, 4, 8, 12 and on by fours (`ComputeTurnLeg`), each on its tics'
mean heading, at the told speed and with z straight on (`ComputeTurnedBy`); the pose tells the turn
and the tics gone (`exTurn`, `exTics`), and its angle turns too (`ComputeTurnedAngle`). The mirrors'
stops walk the same legs ([ghostactor.md](ghostactor.md)):
- `ComputeLegsOf` (`SnapLegWalk`), `ComputeNextLeg` (`SnapPathLeg`): a path's legs, each a path of
  its own; a path that doesn't turn is its only one.
- `ComputeLegBack`: a leg begun as far back as the whole path, so an actor's walk counts places
  along the whole. `ComputeStartsInside`: an actor the path starts in, which it passes.
- `ComputeTurnedAlong`: how far along the curve the place nearest a point lies.
  `ComputeTurnedClamp`: a place past its stop held there on the curve.

## The clock model

A windowed least-squares fit of game tic to arrival time over `CLENT_CLOCK_WINDOW` samples, fed once
per frame from its first datagram. It is ready after `CLENT_CLOCK_MIN_READY` samples and dates ages
only after `CLENT_CLOCK_TRUST_SAMPLES`, by when a map load's burst of frames (which reads 22-28 ms a
tic) has left the window. Outliers are rejected against a multiple of the window's own residual with
a floor (`CLENT_CLOCK_OUTLIER_FLOOR_MS`), permissively: a saturated server's pump swings by hundreds
of milliseconds, and slow pumps make large positive residuals that fast ones cannot match, so tight
rejection biases the estimate fast. A run of `CLENT_CLOCK_MAX_SKIP_RUN` rejections re-seeds it; a
tic or arrival time going back, or a gap past `CLENT_CLOCK_STEP_MS`, resets it. The date of a tic
is `ComputeClockDate`.

The model is `clock_compute`, a pure unit: `SnapClockModel` holds the samples and the fit, and
`entities.cpp` owns one (`g_clock`), which `ClockSample` and the other clock functions use.
`ComputeClockSample` returns what a sample did (`SnapClockSampled`: accepted, rejected, re-seeded
after a run of rejections, or reset by a discontinuity, with the residual of an accepted sample),
and the caller counts it.

The report's window counters (the interval's range, residuals, rejections, resets and the ages
counted by source) are separate from the model and outlive `ClockReset`: only `ClockStats` with
`reset` clears them. The client's report line and each replay segment read them that way; the replay
drains them when it starts and the self-tests when they end, so one run's counts never land in
another's report.

## The map stamp, frame and sound table

`SetMapFrame`, from `SnapJoin` and before the anchor so the recorder's map record carries it,
installs the map's position frame, which every codec call on the client reads through
`ClientMapFrame`. `UseMapFrame` installs a frame from a file instead, for the replay and
`fua_snap_verify`. A width with no encoding refuses the map, since no reader could size it:
`AcceptMapStamp` and `MapStampCurrent` turn its payloads and cosmetic events away, and
`SoundIdUsable` its snapshot sounds, until the next SnapJoin, so a mismatched build shows an empty
world and a console warning rather than misplacing everything. `ClientFrameWire` hands a reader the
bytes each axis travels in, left at what the server announced for a frame this build cannot read, so
a body still reads in step. `ResetMapStamp` returns the frame to the narrow one at origin 0.

`AnchorMapStamp`, from `SnapJoin`, joins one map; `AcceptMapStamp` then accepts only that map's
stamp and counts the rest as stale, ahead or before the join, by the stamp's distance from the
joined one (`ComputeMapStampAhead`, in `join_compute`). `ConnectionJoined` says whether this
connection has had a SnapJoin at all, which a map change does not clear, so a previous connection's
datagram is told apart from this one's. `SetSoundTable` records the server's sound-table answer for
the joined map, which `SoundIdsAnswer` returns in the ack and `SoundIdUsable` applies to each sound
id; `CountSoundOtherMap` and `SoundOtherMap` count the sounds dropped for naming another map's
table. `ResetMapStamp` clears the stamp and the table at a connect or a demo start, and arms the
configuration line (`ReportCvars`) for the next payload.

## Data structures

- `SnapGhost`: one per id, for the whole id space: presence, the sample ring, the model, the group
  stamps, the acceleration measurement, the last event, the shooter NetID and the last rendered
  pose.
- `SnapGhostSample`: one sample with its arrival time, frame and game tic, and separate clocks for
  when position (`posTic`, `posMS`, by any part of it, a height alone too: `CarriesPlace`, as the
  server dates it) and appearance (`appearTic`) were last carried, the
  appearance's back-dated by its record's age (v42) or a late branch event's (v43), whose
  position stays at its tic, and `appearToldTic` the capture's own; `SnapGhost`'s `spawnTic` is
  its enter's game tic less the spawn age. An enter without one is of an actor spawned on its tic
  or over 35 tics before, and where its state was entered before that tic it is the latter
  (`ComputeEnterSpawnTic`), or a record read a tic late would run a tic of an old actor's spawn.
- `SnapGhostPose`: the sampler's output, including whether its ages were dated by the clock model,
  which the smoothing census reads, and the last teleport told: whether the newest position
  reached it, and whether the step into that position crossed it.
- `SnapApplyStats`, `SnapGhostDebug`: one payload's record counts, and a ghost's raw state for
  diagnostics. `SnapGhostDebug` is also what the decode check hashes.
- The census structures: `SnapBlindPredict`, `SnapMissileCensus`, `SnapSampleCensus`,
  `SnapHeldMoveClass`, `SnapJumpInfo`, `SnapClockStats`.

## Public functions

The table and the stream:
- `ClientReset`: clears the table, the stream version and the clock model. `ForgetWorld`: the same
  at level teardown, and drops the join, without allocating a table that does not exist.
- `ApplyDelta`, `SetStreamVersion`, `SetDatagramGapBehind`: above. `SetDatagramMark`: the next
  payload's datagram number and its place in its frame, none for a recording's.
- `ApplyingServerTic`, `StreamEpoch`: the payload being applied, and the counter bumped wherever
  frame numbering restarts, for a sink ordering its own records.
- `ClientFreeze`: the tics a time freezer held, as the records told them, emptied with the table.
- `ClientPlayerPast`: where each snapshot applied has a player a tic on, under the tic after its
  own, and two tics on, noted for every present player after each payload of the newest tic, so a
  record withheld for want of room reads as standing.
- `NewestGameTic`, `HaveGameTic`, `ExportBaseline`: the newest game tic, whether this stream has told
  one yet, and every present ghost as an enter block for a recording's baseline. `acsshaders.cpp`
  reads the first two to keep a client's post-process shaders on the server's clock
  (`features/acs-shaders`).
- `PresentIds`: the present ids and the newest frame applied, for the presence log
  ([apply.md](apply.md)).
- `TouchedIds`: the ids the latest `ApplyDelta` applied a record or a branch event to, each once,
  which the mirrors' fold walks once per packet; an event's move left out of it was drawn at the old
  place on every frame until a record came (B.51).
- `TakePassTouched`, `SnapPassTouched`, `PassTouchedIds`, `NotePassCommand`: the ids touched since
  the last take, each once however many payloads touched it, counted by kind: a record on a present
  ghost, an event of any kind, an enter, a leave (a remake is both a leave and an enter) and a
  legacy command that reached a mirror. `GhostFrame` takes it each run, and a packet pass visits it
  ([ghostactor.md](ghostactor.md), The packet pass).
- `PassTouchedRecord`, `PassTouchedAny`: whether a record, an enter or an event, or anything,
  touched an id since the last take,
  which a mirror's animation needs to advance within a tic ([ghostactor.md](ghostactor.md),
  Appearance and local animation).
- `GhostFlagWords`: an id's flag words as the newest FLAGS taken left them, one entry an id beside
  the state, which a mirror applies at level 3; an enter not carrying FLAGS zeroes it.
- `GhostSyncValues`, `TakeGhostSyncChange`: an id's synced keys as the newest SYNCKEYS taken left them, a
  late record's group counted, and the next id whose keys changed since its mirror took them. They are
  kept apart from the mirror and its handle slot, so a mirror made again takes them; an enter not
  carrying SYNCKEYS empties them, and the id's leave forgets them. The table is made at the first one.
- `BumpGhostInput`, `GhostInputStamp`: the ghost-input stamp, which each writer of what
  `GhostFrame` reads off a tic bumps, the key of its skip beside the gametic
  ([ghostactor.md](ghostactor.md), The nothing-new skip).
- `BumpGhostFull`, `GhostFullStamp`: the stamp of the writers after which its next run is full: the
  local resets, a join, a map's frame and a table started over (`ClientReset`).

The map stamp, frame and sound table:
- `AcceptMapStamp`, `MapStampCurrent` (the same test, uncounted), `ResetMapStamp`, `AnchorMapStamp`,
  `ConnectionJoined`, `JoinCount` (the joins so far, where `apply.cpp` starts its ack state again).
- `SetMapFrame`, `UseMapFrame`, `ClientMapFrame`, `ClientFrameWire`: the map's frame, above.
- `JoinedStamp`, `SetJoinedStamp`: read and put back the join, for the fuzzer's offline join.
- `SetSoundTable`, `SoundIdsAnswer`, `SoundIdUsable`, `CountSoundId`, `CountSoundOtherMap`,
  `SoundOtherMap`.

Ghost lookups:
- `PresentCount`, `PresentIds`, `GhostPresent`, `EnteredIds`.
- `HideGhostByScript`, `GhostHiddenByScript`: a client script's removal of a present ghost's mirror,
  and whether its id stays hidden. The mark is per id, cleared by its leave, by an enter for the
  id once absent and by `ForgetWorld` (`ComputeMirrorHidden`).
- `GhostCorpse`: whether a present ghost's newest record carries the corpse bit, which
  `MirrorIsDead` reads for the searches.
- `LeftWithin`: whether an id left recently by arrival time, for a sound addressed to it.
- `GhostLeftTic`: the game tic of the snapshot an id last left by, which dates the last frames its
  mirror runs ([ended.md](ended.md)).
- `FirstGameTic`: the game tic of this client's first snapshot, before which nothing began that it
  can have seen begin.
- `GhostLastOver`: the tic its walk was over on where no record told the stay, by the frames that
  still had it (`ComputeLastOver`).
- `GhostUnheardBefore`: how far before a tic the last frame heard whole is (`ComputeHeardSettled`), in
  which a held actor that left could have been let go.
- `ReadLeftGhost`: has the lookups a record's set asks (`GhostStateHistory`, `GhostPathAt`,
  `GhostAngleAt`, `GhostHeadEntry`, `GhostStateEntry`, `GhostDied`, `GhostEndTurns`) read those of a
  ghost that left, while its mirror takes a record that came with its leave. `ReadLeftFor` is the
  tics since its last record, which that record's set doesn't age by.
- `GhostPosition`, `GhostClassId`, `GhostDebug`, `GhostsWithEffects`. `GhostPosition` gives the
  newest record's position, the model later records merge onto, without a branch event's; where the
  sampler holds a ghost, event included, is `SnapGhostDebug`'s `posX`, `posY`, `posZ`.
- `GhostStateHistory`: a present ghost's last records' states, newest first, each with the game
  tic it was captured on, which a death chain's set floors its head by
  ([ghostactor.md](ghostactor.md)).
- `GhostLooksHistory`: a present ghost's last records' poses and render words, newest first, with
  their game tics,
  which a blend-flagged mirror's told looks take ([ghostactor.md](ghostactor.md)).
- `GhostHeadEntry`: the chain head a present ghost's newest APPEAR or branch event told, and the
  server tic it was entered on, as an entry's is the tic before its appearTic (v45), a v47 age
  byte read less one (`HeadAgeTics`); none for an actor's end, whose turns are there instead
  (`GhostEndTurns`, [ended.md](ended.md)). `GhostEndSpan` is how far on from an end's first state
  its actor ended.
- `GhostStateEntry`: the state its newest record or branch event told, and the server tic it was
  entered on, dated as the head is; none for an actor's end.
- `GhostAngleAt`: the angle and pitch its actor had after a server tic, from the newest record that
  tells them by then (`ComputeAngleRecord`), and the game tic they were told on, which tells whether
  a run that turned began or ended at them; an event has neither. Asked so, of an actor that left too,
  for the frames it went through last.
- `GhostDied`: whether it is told dead, as a corpse or by a death event of a tic or the second
  after, which a record's jump into a Death asks ([ended.md](ended.md)).
- `GhostWayTurns`: the turns a lasting Death took from that head to its last branch, false where none
  are told ([ended.md](ended.md)).
- `GhostHeld`: whether a mirror whose flag words say held (`features/actor-hold`) stands still: not
  once a death was told on a tic after those words' (`ComputeMirrorHeld`), as a death's event may
  come ahead of the record that ends the hold.
- `GhostFlightOver`: whether a death's event ended a present ghost's flight before a record did,
  which the mirror's trail asks, as its flag words are still a missile's.
- `GhostPathTic`: the record tic that ghost's extrapolated path is counted from.
- `GhostPathAt`: a present ghost's place on its recorded path on a record tic, where a mirror's
  step runs its actions ([ghostactor.md](ghostactor.md), c44d16), or one's that left, for its last
  frames. A missile's is its death's place from the tic its Death began on (`ComputeDeadPlaceTic`).
- `GhostTarget`, `GhostTargetResolved`: a monster's target as its TARGET group last carried it,
  else the shooter NetID the enter carried, kept after the leave, or the one a property set told
  since, which stands until a set leaves it out or another occupant enters (`ComputeGhostShooter`).
  `GhostShooterSent`: the same NetID, read without taking `GhostTarget`'s change.
  Each reference holds the generation it was sent with, which `ComputeGenerationOf` sets against
  the ghost its id holds: `GhostTarget` gives 0 while that occupant's enter is pending or once it
  has gone, and `GhostShooterSent` 0 once it has gone, a shooter known to be none.
- `GhostOccupancy`: how many occupancies an id has had on this client, which a mirror records at
  its making and is remade on a change of ([ghostactor.md](ghostactor.md)).
- `GhostGenerationOf`, `GhostGeneration`: how a net ref's generation stands to the ghost its id
  holds, and the generation a stamped ghost holds, for `features/actor-refs/netrefs.cpp`, which also
  calls `ComputeGenerationOf` for a player id's body count.
- `GhostFade`: a present ghost's pulse or stealth fade anchor as its FADE group last carried it,
  false for none, which the mirror steps its alpha from ([ghostactor.md](ghostactor.md)).
- `TakeGhostExactVelocity`: the exact velocity the enter's remainders gave, once. A client
  recording's baseline writes the remainders again on each axis whose step still holds it.
- `TakeGhostFlight`: once, a missile's flight as its enter told it, from its muzzle to where the
  enter had it, with the tic it was fired on, which a new mirror is drawn along
  ([ghostactor.md](ghostactor.md)); false for a missile that wasn't run through any lag.
- `GhostSpawnCut`: what a random start took off its first stay, which any missile's enter may tell.

Sampling and the clock:
- `SampleGhost`, `MissileCapMS` (`fua_csnap_missile_extrap`, by `ComputeMissileCapMS`), and
  `SampleExit`, the exit the last sample took, for the replay's reports.
- `SampleGhostQuiet`: the same sample without the census, for a pose other than the one a mirror is
  set to.
- `SampleGhostLeft`: the quiet sample of a ghost that left, at its newest record where the exit
  would run past it (`ComputeSampleRunsPast`), which a held leave's mirror is posed by.
- `SampleGhostPosed` (`SnapPosedIn`): the quiet sample a frame's pose takes beside a tic, with the
  gravity law `GhostPosedIn` took at the fill in place of the sector lookup, no rider asked, no age
  counted, and a left ghost's at its newest record as `SampleGhostLeft`'s.
- `GhostNewestPos`: a ghost's newest record's x and position tic, which `fua_csnap_leavelog` prints.
- `GhostEnterMS`: when a ghost's first sample arrived, before which no sample draws it; with the
  exit `SampleGhost` can return, a mirror's frame decides whether its held pose serves that moment
  too (`ComputeHeldSampleKeeps`).
- `SetViewPoint`, `SetLocalPlayerId`: the camera for the missile census, and the local pawn's NetID,
  which splits the populations.
- `ClockReset`, `ClockSample`, `ClockReady`, `ClockMsPerTic`, `ClockTicAt`, and `ClockFitTicAt`,
  the trusted model's tic with its arrivals' spread for the looks tic.

Installer hooks: `SetMoverSink`, `SetLocalSink`, `SetPSpriteSink`, `SetPropsSink`, `SetDetourSink`,
`SetAnimatesLookup`, `SetLawGravity`, `SetRiddenLookup`, `SetHomingLookup`,
`SetFreezeExemptLookup`, `SetStandLookup`, `SetLeadLookup`, above.

Report readings (each feeds a `[snap]` line or the replay's):
- `ClientEventStats`, `EventAgeStats`, `EventCarryStats`, `ClientEventStatsReset`: events applied,
  refused and late, by age and state duration, and records that kept an event's overlay.
- `OccupantStats`: ghosts a new occupant's enter remade, and events refused as an earlier
  occupant's, on `[snap] new occupants`.
- `MissileStats`, `MissileStatsReset`, `MissileCensus`, `BlindPredict`, `GravStats`,
  `ClientLawStats`: how missiles were drawn, how far blind flight would have strayed, and the
  gravity class. The blind-flight census is taken at each position record on a missile flagged
  ballistic across the whole gap, by the tics it would have flown blind, and sizes the extrapolation
  cap and so the record rate missile prediction can drop to; `turned` counts the missiles whose bit
  cleared in the gap, which prediction gets wrong outright.
- `SampleCensus`, `HeldMoveCensus`, `TakeJumpLog`, `JumpGapStats`, `IntervalStats`: the sampler's
  exits, frozen ghosts by class, the largest jumps, and position gaps per population.
- `ChecksumStats`, `StampStats`, `LateEntersUnheld`, `FrameOrderStats`: divergence, late records
  (enters refused by a leave for an id not held counted apart) and frame order.
- `MapStampStale`, `MapStampAhead`, `BeforeJoin`, `SoundIdStats`.
- `ClientMoverStats`, `ClientLocalStats`, `ClientPSpriteStats`, `PropsEventStats`: records routed to
  each sink, and those with none installed.
- `SubTicWireStats`: records applied with a phase and carry and property sets with timing values,
  their bytes, for the client's `[snap] sub-tic wire` line, printed at zero too.
- `NoteLocalFire`, `NoteLocalTic`, `LocalFireStats`: the player's own shot, from the tic that
  served its missile to its first sight, for the `[snap] own fire` line. A shot is stamped at
  the tic the live pass predicts its fire, and a missile entering near the player carries the
  client tic its payload's local block says the server had processed; `ownfire_compute` pairs
  each shot with a missile that served its tic, whichever the client meets first. The wait runs
  from the local time the live pass predicted that served tic (`NoteLocalTic`, from
  `LocalPredSample`), so a weapon's wind-up, such as the rocket launcher's 8 tics from
  `P_FireWeapon` to `A_FireMissile`, is left out of it and reported beside it as fire to served
  tics. A missile met before the client predicted its served tic waits 0. The served tic is the
  newest the server had processed, so when the server handles several of a client's commands
  in one tic the origin can be a tic late. A pair whose served tic's time has left the ring
  (`SNAP_OWNFIRE_TICS`, 128 tics) is `untimed`. A second arm at a held tic is the same shot
  (`double arms`), and a shot is unmatched only once it outlives `CLENT_FIRE_MATCH_MS`. A
  hitscan shot arms too and, with no missile to pair, always counts as unmatched, so the line
  is read on a missile weapon. `ForgetWorld`, at a map load and on a reconnect, empties what
  is held.

The own-fire pairing (`computation/ownfire_compute.h`):
- `ComputeOwnFireReset`, `ComputeOwnFireServes`, `ComputeOwnFireArm`, `ComputeOwnFireMissile`:
  forget what is held, the rule (served tic, radius, window either way), and the two arrivals,
  a missile taking the newest shot it serves and a shot the oldest missile serving it.
- `ComputeOwnFireTic`: holds a predicted tic's local time, where a pair's wait starts.
- `ClockStats`, `ClockDescribe`.

The clock model (`computation/clock_compute.h`):
- `ComputeClockReset`, `ComputeClockRefit`, `ComputeClockSample`: forget the fit, refit the window,
  take one sample.
- `ComputeClockReady`, `ComputeClockMsPerTic`, `ComputeClockFeeds`, `ComputeClockTrusted`,
  `ComputeClockTicAt`, `ComputeClockFitTicAt`: readings of the model.
- `ComputeClockDate`, `ComputeAgeSource`: a tic's date on the fit, and what dates a sample's ages
  (`SNAP_AGE_UNTRUSTED`, `SNAP_AGE_JITTERY`, `SNAP_AGE_MODEL`).
- `ComputeHeardStart`, `ComputeHeardTake`, `ComputeHeardWhole`, `ComputeHeardSettled`,
  `ComputeHeardEnd` (`SnapHeard`,
  `SnapDatagramMark`): which of the last 64 tics came whole. A datagram number skipped leaves the
  tics it may be of in doubt: from the frame the one before it left unfinished, or else the tic
  after, to the one the next began in the middle of, or else the tic before (`SnapHeardGap`). A
  late datagram splits its gap and so settles its own tic. The newest tic is in doubt until its
  frame's last datagram comes, and a tic between two numbers in a row had no frame, so it is told.
- `ComputeEventAge`, `ComputeEventAgeBucket`: a branch event's age, the newest frame's game tic
  less the event's, and its bucket in `[snap] event age`.
- `ComputeEventBeforeOccupant`: whether an event's date falls before its ghost's occupancy, by a
  signed difference so it holds across the wrap.

The generations (`computation/generation_compute.h`):
- `ComputeGenerationOf`: how a reference's generation stands to the one its id's ghost holds, by a
  signed 8-bit difference: `SNAPGEN_SAME` where they match, the ghost was never seen or the
  reference carries 0, `SNAPGEN_PENDING` ahead, whose enter has not landed, and `SNAPGEN_GONE`
  behind, an occupant that left before the ghost's took the id.
- `ComputeOccupantChanged`: whether an id present at the last capture holds a new occupant now,
  its generation moved, which the capture reads (`ESnapGeneration` is the client's).

The sampler (`computation/sample_compute.h`):
- `ComputeSample`: a ghost's pose at a render time and the exit that drew it (`SNAP_SAMPLE_ABSENT`
  to `SNAP_SAMPLE_HELD`). `ComputePoseFromState`: the newest state's pose, unextrapolated.
- `ComputeFlightOver`: whether a death told ended the flight a ghost's velocity has it on.
  `ComputeFlightEnds`: a state as that death left it, which `ComputeSample` draws from.
- `ComputeAheadPose`: the dated-ahead exit's pose between two records, or why it held
  (`SNAP_AHEAD_INTERP`, `SNAP_AHEAD_JUMP`, `SNAP_AHEAD_FIRST`); a pair across a teleport told holds.
- `ComputeAheadFraction`, `ComputeHermite`, `ComputeFlightJoins`: how far between two records now
  falls, the curve through them, and whether flight can join them. `ComputeHermite` also draws the
  replay's ballistic reference ([csnap_replay.md](csnap_replay.md)).
- `ComputeTicBucket`: the tic-gap buckets the interval and jump censuses share.
- `ComputeGhostPathAt`: a ghost's place on a record tic, between the two positions about it (on its
  own side of a teleport told of between them; one at rest at the older up to the last tic heard
  whole, as a frame with no new place says it hadn't moved, where a mover's may have waited), past
  the newest along its velocity, or there once its flight is over, and before the oldest back along
  that one's. A record with no place in it says its actor was still at the older one, to the whole
  unit, so a velocity it brings runs from its own tic; a missile's runs from its place's, as its
  place is left out where its client works it out (`fua_snap_missile_predict`).
- `ComputeLead`: where a record's velocity, or the gravity law, leads its actor tics past the tic its place
  is of (`ComputePlacedTic`). `clent_LeadToEnd` has the path of a missile that ended in flight go by it up to
  its end ([ended.md](ended.md)), as a line to that end cuts a falling one's short.
- `ComputeDeadPlaceTic`: the tic that path is read on for a missile that stopped. The record with a
  Death's place can be captured tics after the Death began, and the line to it would have the first
  effects short of it, so from the Death's own tic it is read on the place's.
- `ComputeHeldVelocity`: the velocity a mirror or its hidden legacy copy keeps for one axis. It
  keeps its exact one, from the legacy spawn command or at level 3 the enter's remainders, while
  that rounds to the record's quarter-unit step, and otherwise takes the step's.
- `ComputePawnVelocity`: the same for a remote player's own actor, but none at once where the record
  has none, as a watched one ticks and would creep on by the eighth of a unit it kept.

Which map a stream belongs to (`computation/join_compute.h`):
- `ComputeMapStampAhead`: how many map loads a stamp is past the joined map's, -128 to 127 through
  the wrap at 256.
- `ComputeExtentTake`: widens one axis of the server's map extent to take a position's whole units,
  floored and ceiled ([capture.md](capture.md)'s `ServerMapFrame`).

## Settings

Client only, all archived: `fua_csnap_missile_extrap` (1858 ms; 0 off; a lower value is raised to
the 65 tics of `SNAP_BALLISTIC_CARRY_TICS`, so an archived 1429 is too), `fua_csnap_age_servertime`
(on), `fua_csnap_age_maxjitter` (50 ms; 0 never falls back to arrival).

## Rules that must hold

- **No engine types.** What needs one is a hook; that is what lets recordings, the replay and the
  fuzzer drive this code.
- **The model is the fold; the drawn sample is the model plus at most one event.** A record merges
  onto `nextState`, never onto the drawn sample, or an event becomes the base the server's checksum
  is compared against.
- **Late is per group.** A record older than a group's stamp leaves that group alone; refusing the
  whole record would lose the groups it alone carries.
- **Elapsed time is game tics; delivery is frame numbers.** They differ under catch-up, so the clock
  model, ages and acceleration take game tics, and ordering takes frames.
- **The table spans the id space**, asserted at compile time, so a wire id indexes it directly.
- **A length unknown is a stop.** A fixed event type this build does not know cannot be skipped;
  only a self-describing one can.
- **The extrapolators are shared** with the server's suppression (`format.h`), so what the server
  withholds is what the sampler draws.

## Engine hooks

The stock call sites, each a `[Kaori-Chani]` line:
- `cl_main.cpp`: `ResetMapStamp` in `client_ResetValuesOnConnection`; `SetMapFrame` and
  `AnchorMapStamp` in `SnapJoin`.
- `cl_demo.cpp`: `ResetMapStamp` when playback starts.
- `p_pspr.cpp`: `NoteLocalFire` in `P_FireWeapon`, with the tic the live pass predicts.
- `features/actor-refs/netrefs.cpp`: `GhostGenerationOf` and `GhostGeneration` for net refs, with
  `[Doruk-Aksoy]` lines.

The rest of what the reference tree hooked into stock files is inside the module here: the snapshot
sound's reads (`SoundIdUsable`, `CountSoundId`) are `apply.cpp`'s handler, the
lost-sound lookups (`LeftWithin`, `GhostPosition`) are the mirrors', and the local
block's sink and census are `localpred.cpp`'s, which stock `cl_pred.cpp` installs and calls, and
which calls stock `CLIENT_ApplyLocalBlock` ([localpred.md](localpred.md)).

## Tests

`RunSelfTests`, run by `fua_snap_selftest`, names each block as it runs. It covers the position
codec, the sampler on a synthetic ghost through the decoder (its velocity exit on an unproven
missile, and a body with a wire velocity held), the leave's stamp on an id not held (after a leave
for an id never held, and for one whose earlier occupant had left, an older enter is refused and
counted apart and a newer one applies, and a table cleared after a high frame takes an enter at a
low one), the property event, an older set after a newer one, an enter sent again over an older one's
value, the occupant generations (a remake and a leave, each followed by an
earlier occupant's late datagram, refused whole, the new occupant's events taken, a re-sent enter
keeping the date, the remake's own datagram's event taken, and references by generation), an
event's move (a branch event moving a present ghost, its id among those the fold takes, and listed
once beside a record of it, and one after an actor's last record, which it leaves as it was), and
**the decode check**: a payload fixed in the source, wide on every
axis at a nonzero origin, through `ApplyDelta`, hashed over the poses it leaves and held to
`SNAP_DECODE_HASH`, the figure every platform reads, the browser build included. The ghost-table
blocks refuse a live table and say so, so the selftest is run before connecting. The whole run
holds the game's hooks and view point at their startup values and restores them after:
`GhostFrame` installs the animates lookup on its first fill, which with no mirror table answers
false for every id, so a selftest run mid-game dropped the decode check's branch event and hashed
`49b8000fd911d147`.

The computation units are GoogleTest files under the 100% line gate:
- `computation/generation_compute_test.cpp`: each standing, across the wrap, and the occupant
  change on a present and an absent id.
- `computation/clock_compute_test.cpp`: the clock date, the model's convergence through noise,
  recovery from a step, the ready and trusted counts, and every reset, rejection and re-seed.
- `computation/sample_compute_test.cpp`: dated ahead (the fraction, the curve, the jump test and the
  tic buckets), held (ages, tics, the gap and the dating stamped on every sample, the held exits,
  and only a held one serving another moment from its enter), extrapvel (an unproven missile's cap
  and rounding cell, a homing one's cap and turn, and a body held), ballistic (the missile cap and
  the gravity law) and ahead (between two records, a jump, nothing dated before now).
- `computation/turn_compute_test.cpp`: the turn's rate (a tracer's, a seeker's either way, and none
  for one turn, a bounce, a wobble or a stand), the legs against a server's own moves and against
  the drawn curve, a wall met on the curve and one ahead missed, an actor passed, and the clamp.
- `computation/join_compute_test.cpp`: the map stamp (the joined map, behind and ahead, the wrap and
  the halves' edges) and the map extent (whole units, fractions either side of 0, the `fixed_t`
  limits, and only widening).
- `computation/ownfire_compute_test.cpp`: the LAN order the old stamp lost, each shot with its
  own missile; a missile serving only a shot its server had processed; the double arm; the wait
  from the served tic's predicted time, the wind-up beside it and untimed pairs; and unmatched
  shots, dropped strays and full rings.

`fua_snap_verify` plays a recording through the decoder ([selftest.md](selftest.md)), and the fuzzer
drives it with mutated payloads ([fuzz.md](fuzz.md)). Live: `[snap] checksum` reads 0 DIVERGED and
`[snap] movers` no records without a sink.
