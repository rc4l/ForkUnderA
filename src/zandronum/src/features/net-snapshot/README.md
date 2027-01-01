# net-snapshot

The snapshot netcode: a server sends each client the world as a diff of entity state per frame over
its own unreliable datagrams, and a client draws mirrors of what it has not simulated. It is a sixth
netcode module beside `net-transport`, `net-protocol`, `net-replication`, `net-client` and
`net-session`.

Ported from the `snapshot` branch of Kaori-Chani/ZanZan, from its `snap-ref-premerge` tag at
`b8a72a262`, where it was written against a 32-bit 16.16 `fixed_t`. The quantizers here are
rewritten for `zx::Fixed`, and the shape to watch for is an unsigned value widened into a
`fixed_t` without saying which sign it carries.

**Every server runs it by default** (`fua_snap 1`, `fua_snap_send 1`, `fua_snap_nolegacy 3`); `fua_snap 0`
is the legacy netcode.

What is in the engine's build, precisely:

- The `computation/*_compute.cpp` units are compiled into the game and called by the
  layers above them. `src/CMakeLists.txt` globs `*_compute.cpp` recursively so a new computation
  needs no CMake edit, and that glob reaches here too; `tests/CMakeLists.txt` globs the same
  pattern beside `*_test.cpp`, which is where each unit's coverage gate runs.
- The layers are compiled by the `netsnapshot_layers` object library, which `zdoom` links
  (`target_link_libraries`), so every file here is in the game.
- The format layer is also reached by the test target, which is what holds it to the references.

## Owns

No vendored file. The module is its own folder, and each hook in a stock file is one call into it
with any role test or send behind that call, so no stock file's crossings grow and
`tools/boundary-allow.json` needs no raised allowance. The module's README is among the `owners`
of the netcode rules in `tools/boundary-rules.json`, which it joined with the first of those
hooks.

## Public header

`format.h` is the wire: every record and event, the position frame, the quantizers and the
checksum. `stream.h` reads a `.zsnap`, the server's recording, whose records are zstd frames.
`record.h` is the `.csnap`, the client's recording, with its reader and its writer both here.

## Files

- `format.h`: the format itself, header-only. Positions are quantized into a frame per map (an
  origin in whole units and a width per axis), so a map past 65,535 units a side sends two or three
  bytes an axis instead of wrapping. Its own wire stays 32-bit on purpose: a 48.16 `fixed_t` is read
  through `ReadFixed32`, which sign-extends, and mover planes, distances and polyobject speeds stay
  absolute 32-bit 16.16 like ForkUnderA's own sector commands.
- `stream.{h,cpp}`: the `.zsnap` container's reader, which needs the vendored zstd.
- `record.h`, `recordread.cpp`: the `.csnap` container and its engine-free reader, which the fuzzer
  and the replay both read through.
- `record.cpp`: the client's recorder (`fua_csnap_record`, `fua_csnap_stoprecord`), the `.csnap`
  writer.
- `fuzzgen.h`: the generator the fuzzer builds inputs with, shared with the in-engine fuzzer.
- `capture.{h,cpp}`: the server's snapshot tick — the world capture and its censuses, legacy
  suppression, mover capture, cosmetic events and snapshot sounds. Was `sv_snapshot`.
- `report.{h,cpp}`: the `[snap]` stats report and the queue it prints a line a pump from,
  beside the legacy traffic census. The counters it prints stay in `capture.cpp`, declared in
  `report.h`, so an edit to a report line cannot move the capture loop's own code.
- `clienttrack.{h,cpp}`: the per-client delta — what each client has been told, its ack ledger and
  the interest scheduling that decides what its next datagram carries. Was `sv_snapclient`.
- `computation/`: the pure units — the ack ledger, the animation census, the budget and chunk
  cuts, the capture census's leaves, the catch-up clamp, the clock model, the interest tiers, the join's frame and map stamp, the
  gravity law and run steps, the mover write order, the property census and the property telling,
  the replay's histogram, the ghost sampler, the smoothing, the snapshot sound's body, the wall sweep
  and how a hidden legacy copy follows its mirror's life, and its mirror its render words — each
  with its colocated `*_test.cpp`.
  - A record's `qstate` and a cosmetic event's state code name a frame by class-chain depth and
    offset; their top depth names a DeHackEd frame number instead (`statecode_compute`), for a frame
    no class in the actor's chain owns. Before, Legacy of Rust's monsters and projectiles, whose
    DSDHacked frames sit in the `DehExtraStates` pool, reached a client as unknown and held their
    last frame: a dead Ghoul kept flying, a Shocktrooper's head kept spinning. Frames past 8190
    (4094 in a cosmetic event) still go unknown.
  - The deepest named depth (6, or 14 in a cosmetic event) names its class's own frames by the offsets
    below that class's frame count, and its parents' in turn by the offsets after them, so every frame
    of the chain has a code and the ones a depth names keep theirs (`ComputeStateCodeForChain`,
    `ComputeStateCodeOwner`). MM8BDM's classes own their pain 100 parents up, and every other client drew
    them idle through it (`netplayerlook`).
  - A mirror never counts toward the map's monster and item totals: below level 3 the legacy copy counts,
    where a mirror counting too doubled every map's totals (MAP01 51, a client 102), and at every level the
    server sends the totals to a joiner and at the end of each tic they move (`features/net-replication`),
    since a level-3 client whose mirrors counted held its totals plus every monster a Survival reset
    respawned, whose mirrors arrived after the reset's totals (oku2 MAP01 36548 for 23241, `netresettotals`).
  - The capture leaves out a spectator's pawn, carried inventory and an actor hidden instead of
    destroyed where the map resets (`ComputeCensusAbsence`), so each reaches clients as a leave. A
    hidden actor sits in `AInventory`'s `HideIndefinitely`, which no other class's state index can
    name, so without the leave a client's mirror holds its last frame for good (`netresethide`).
    Since Phase 6 step 3c2 it leaves out a level-spawned `ALLOWCLIENTSPAWN` thing too, which every
    client spawns itself and stock's full update skips (`sv_main.cpp`): a stack point, whose mirror
    stood beside the client's own (`netstackpoints`). A sky viewpoint is not one: only `StackPoint`
    carries the flag. A map-placed dynamic light carries it but never had a mirror, as
    `network.cpp` gives no `DynamicLight` class a network index, so the leave only spares its
    capture.
  - A mirror's `BeginPlay` runs at tid 0 and net id 0, where `ASkyViewpoint::BeginPlay` takes an
    empty default skybox, so `ghost_CreateMirror` puts the default back around the spawn. Since
    Phase 6 step 3c2 the client keeps the server's default by net id (`TakeDefaultSkybox`, from
    `SetDefaultSkybox`) and makes the legacy copy or mirror holding it the default, or the mirror as
    it enters, again after a leave, and a map reset that moves the default to a new actor sends the
    command again (`SendDefaultSkybox`). The cull never evicts a mirror: a ghost leaves only when
    its id leaves the capture (`netskybox`, read through `world.skybox`). A level-3 client has no
    legacy `SkyPicker` to run, so the server sends each sector's skyboxes by net id and its
    no-skybox bits (`SVC2_FUASECTORSKYBOX`, from `SendSectorSkyboxes`) at a join and two tics
    after a map reset, stack points left to the client's own, and the client keeps each plane by
    id and points it the same way (`TakeSectorSkybox`).
  - Below level 3 the flag commands still reach the hidden legacy copy, so each frame the mirror a
    client draws takes the copy's flag words (`ghost_FollowFlags`, `ComputeFlagFollowed`), as its
    picture, its lights and the automap's mark go by the corpse, `BRIGHT`, `FLOATBOB` and `FRIENDLY`
    in them (`netdrawnlooks`), all but the bits the module parks a mirror with, `MF_NOSECTOR`,
    `MF_MISSILE` and two render bits. A player's mirror takes their pawn's at every level. The parked
    `MF_NOGRAVITY` and `MF5_NOINTERACTION` are asked of the copy, or of the class with the wire's
    changes (`ShownFlagWord`), by the sprite clip and an attached light. `SNAPMISC_INVISIBLE` sets
    `RF_INVISIBLE` just after, and `RF_FULLBRIGHT` is the mirror's own `SetState`'s, as the copy's
    state is assigned, not entered. `decorateflags`' snapshot config compares each client's mirrors
    with the server's render words and fails without the rule, and its bright-cycling actor holds
    each mirror's bright bit to the frame it draws at levels 2 and 3. At level 3 the record's FLAGS
    group carries the flag words instead (`decorateflags`' level-3 config, `netdehflags`' `level3`).
  - The record carries velocity in quarter units (`QuantVel`). A legacy copy keeps the exact
    velocity its spawn command gave it while that rounds to the record's step, and its mirror
    takes it the same way (`ComputeHeldVelocity`), so a client's scripts and particle trails read
    the server's velocity. `netmissiles` fails on both copies without it. At level 3, with no
    legacy spawn, a missile's enter carries each axis's remainder below its step, from which the
    mirror takes the exact velocity to keep (`netmissiles` and `mbfuzalign` at level 3, which read
    1.5 for 1.375 without it).
  - `ComputeAnchorStart`, in the smoothing unit, is the mirror interpolation rule's start pose, and
    both the live frame and the replay's analysis call it so that `fua_csnap_analyze ... anchor`
    measures what a client actually draws. Two things about it are deliberate and easy to undo by
    accident. It takes the offset from the end and rounds it, rather than dividing the pose as
    `(h - f*x) / (1 - f)`: the truncated form drew a resting monster a unit low under this build's
    floating-point settings, because a fold that did not move has to come back on the end exactly,
    not near it. And `here` arrives in raw units, as the sampler leaves it, with `frac` the same
    `fixed_t` both callers already hold, so neither converts before the division — a comparison
    against the reference tag must not be able to fail on a conversion alone.
- `entities.{h,cpp}`: the client entity layer — the snapshot decoder, the ghost table, the
  sampler and the server clock model, free of engine types. Was `cl_entities`.
- `apply.{h,cpp}`: the client's snapshot commands — the datagram and its ack, the door sound,
  the sound table and a sound by table index, each read from the stream by `cl_main.cpp`'s
  dispatch. Was `cl_snapshot`.
- `ghostactor.{h,cpp}`: the client's mirrors — the ghost table sampled into actors the render
  copy carries, their skins and states, the legacy copies they stand in front of, and the
  mirror interpolation rule's live half. Was `cl_ghostactor`.
  - The far rotor refreshes one slice of distant mirrors at a time, and its phase is keyed
    on the game tic rather than advanced per call, because this fork's render copy refills
    on a tic *or* a packet: advancing per call moved the phase twice in a tic that carried
    two packets, leaving a far mirror's turn to the traffic rather than to the clock. The
    phase count is two, not the reference's eight, because the reference advanced per drawn
    frame at around 140 fps and so refreshed a far mirror about 18 times a second; eight
    phases off a 35 Hz tic clock would give 4.4, where two give 17.5. A FAR mirror 2 tics and
    2 frames past its last refresh is refreshed whatever its phase (`ComputeFarSkips`), as
    frames of two tics each would hold the tic's parity and leave one phase's mirrors
    unrefreshed, while at high rates its whole off tic is still skipped.
  - A mirror resting in a final state that the wire's state leads to stays there only while the
    wire runs forward toward it (`ghost_HoldsTerminal`, `ComputeTerminalHold`). A server that went
    back up that chain entered the sequence again in code, as a walking player's `PlayRunning`
    enters See from Spawn, so the mirror takes the record, even on the rest's own frame. ZDoom
    Wars' players, whose See runs once into `PLAY A -1`, otherwise slid on frame A on every other
    client at levels 2 and 3 (`netrunanim`).
  - A mirror never agrees with a record while it rests at zero tics (`ComputeMirrorAgrees`).
    `Spawn()` leaves an actor on a zero-tic first frame until its first Tick, which a mirror
    never runs, so a decoration whose `XXXX A 0` first frame shows its loop's frame was judged
    to be tracking and never animated, and the client-side spawners in its loop never ran
    (DnD's torches). The record now puts it on the wire's state (`netzerotic`).
- `localpred.{h,cpp}`: the local player's block read against the prediction it replaces —
  the shadow of each block, the comparison at the slot the replay is about to read, the
  reconciliation error and correction arrival censuses, and their report. `cl_pred.cpp` and
  `cl_main.cpp` hold only one-line calls into it.
  - `CLIENT_ApplyLocalBlock` lives in `cl_main.cpp`, beside the command it replaces, because
    two of the side effects it reproduces read file statics there (`g_ulFirstSpawnedTic`,
    `g_ulEndFullUpdateTic`). Its ordering guard is a live case rather than a formality:
    `ApplyDelta` applies a reordered payload's records rather than dropping them, keeping
    only its own clock monotonic, so a block can arrive behind the latest server gametic.
    It has no spectator branch of the kind the command above has, because the server
    excludes spectators from the capture exactly as `sv_main.cpp` excludes them from
    `MoveLocalPlayer`: a block for a spectator is never sent, and the refusal is counted
    rather than ignored because "never sent" is a claim this client can check.
  - The applier reaches `CLIENT_PREDICT_SetPosition`, the same setter the legacy periodic
    correction reaches, so the module ignores its own write while the applier runs. The
    reference distinguished the two with a `bPeriodic` argument on that stock setter; the
    port keeps the stock signature and raises a module flag instead, which also keeps a
    slot from being left marked after an authoritative block.
- `movers.{h,cpp}` also carries `SnapSpecialState`, the join's scroller and pusher state. The
  reference put a control scroller's `lastHeight`, an accelerative one's `vdx`/`vdy` and a point
  pusher's `x`/`y`/`radius` into the legacy `DoScroller` and `DoPusher` commands. This port must
  leave the gate-off fallback byte-identical, so the same state rides a command of its own, sent
  only while the gate is on, at the end of `SERVER_UpdateMovers` after both of its loops.
  - A record names its mover by **ordinal within the join**, with its `type` and `affectee` as an
    echo. That works because the client destroys every scroller and pusher at `BeginSnapshot`
    (`SpecialClearForFullUpdate`) and rebuilds them from the server's stream alone, and because
    thinkers are appended (`FThinkerList::AddTail`) while `FThinkerIterator` walks a stat's list
    and then its fresh list, so iteration order is creation order. A refused `DoScroller` would
    shift every later ordinal, which is what the echo catches: on a mismatch the module takes the
    first unclaimed mover with that echo instead, and counts both. A record that matches nothing
    leaves its mover at zero, as the gate-off fallback does.
  - The arrays are chunked at 48 records so a command fits `sv_maxpacketsize`, and because the
    generated array length is a byte. Each chunk carries the join ordinal it starts at.
  - **A known limit of the gate-off fallback**: with the gate off, a mid-game joiner still builds
    control and accelerative scrollers, and point pushers, from zero, exactly as stock does. The
    fix reaches snapshot clients only, until legacy is removed.
- `movers.{h,cpp}` also carries the reset count, which decides what a mover record arriving
  around a map reset is worth. Two counts, the two sides of one comparison: the datagram's,
  stamped on every snapshot (`MoverBeginDatagram`), says which generation the records describe,
  and the client's own, set by `MoverSetResetCount`, says which reset it has carried out. The
  sink subtracts them as a signed byte (`ResetAhead` in `format.h`, shared with the hold's
  replay): behind is dropped, ahead is held, equal applies. The count is a byte, so that
  difference holds while the two are under 128 apart; 128 or more behind and a client
  reads the sign backwards, dropping newer records and holding older ones. It cannot get
  there -- every reset sends its count on the reliable channel, and a client that misses
  128 of them has timed out and rejoined with a fresh count -- so the width stands and
  the limit is written down instead. The map stamp has the same shape and the same 127:
  a byte in `SnapJoin`, compared as a signed byte in `join_compute.cpp`.
  - The client's side needs a count at the moment its reset window closes, and the legacy
    `DestroyAllSectorMovers` carries no fields. The reference added one to it; this port sends
    `SnapMapReset` instead, gate-on only, from `snap_SendResetEnd()` straight after that command
    on the same reliable channel — after it, because the count releases held records and nothing
    must be left to destroy them.
  - The datagram's count cannot stand in for it. Feeding one count into both sides makes the
    difference always zero and removes the hold, which exists because a datagram can overtake
    the reliable destroy; and with no count at the close the client's side never advances, so
    every later record reads ahead and the hold is cleared only by a stream epoch change — the
    planes freeze until a reconnect. Borrowing the last datagram's count at the close is wrong
    whenever none has arrived yet, which `fua_snap_debug_resetsplit` widens deliberately.
  - `MoverResetBegin` returns at its first test unless this client knows the server's
    generation, which only a gate-on join gives it, so with the gate off the legacy destroy is
    the whole reset exactly as it is today.
- `polyobj.{h,cpp}`: the snapshot path's polyobjects — the server's capture, the client's
  record sink and its counts. Was `snap_polyobj`.
- `selftest.{h,cpp}`: fixture validation (`fua_snap_verify`) and the self-test plumbing the
  engine's `fua_snap_selftest` shares with the format runner. Was `snap_fixture`.
- `formattest.cpp`: the one self-test block only a game binary can answer, the time base's.
  Was `snap_formattest`.
- `csnap_replay.cpp`: the replay harness (`fua_csnap_analyze`) — a `.csnap` through the real
  decoder and sampler, reported per entity, with the glide tripwire and the drawn-state
  comparison. Was `cl_replay`.
- `fuzz.cpp`: `fua_snap_fuzz`, the decoder fuzzer in the engine — mutated payloads through
  the real `ApplyDelta` and cosmetic streams through the real `CosmeticEvents`, against a
  live ghost table. Was `snap_fuzz`.
- `format_test.cpp`: the format layer's own tests, narrow frame and wide.
- `refdump_test.cpp`: the reference decode, below. The dumper it decodes with is shared, in
  `tests/snapdump/`, with the `snap_dump` command line beside it.

## In-engine hooks

Each hook is one call from a stock file into the module, listed here as it lands.

- `sv_main.cpp`, `SERVER_Tick`, before the tics run: `CatchUpTics( deltaTics, nowTime )`, which
  returns the count unchanged while the gate is off.
- `sv_main.cpp`, end of `SERVER_UpdateMovers`: `SpecialSendJoinState( ulClient )`, after the
  scroller and pusher loops, so every mover its records name has already been built on the
  client. The role and gate tests are inside the module.
- `cl_main.cpp`, `ServerCommands::SnapSpecialState::Execute`: `SpecialApplyJoinState( ... )`,
  which hands over the command's four members because they are protected.
- `cl_main.cpp`, `ServerCommands::DoScroller::Execute` and `client_DoPusher`:
  `SpecialCountScroller( ... )` and `SpecialCountPointPusher( ... )`, the census of what the
  legacy commands did build, which the applied-record counts are read against.
- `p_spec.cpp`, `DPusher::Tick`: `SpecialResolveSource( m_SourceNetID, m_bSourceSeen )`, inside
  the point branch only, for a source actor that had not arrived when the join named it. With no
  record applied the id is zero and the module returns at its first test.
- `cl_main.cpp`, the seven legacy mover handlers — `client_DoPlat`, `client_DoFloor`,
  `client_BuildStair`, `client_DoCeiling`, `client_DoDoor`, `client_DoElevator`,
  `client_DoPillar`: `MoverMadeByLegacy( pMover )` on what each builds. A mover gate-on leaves
  them running, and the records adopt or evict each as it lands rather than both owning the
  plane, so a plane whose record is late or lost keeps moving meanwhile; whatever is still
  legacy-made once 70 frames of the stream and 70 of the client's own tics have passed is
  dropped. That is a backstop. The gate-on re-sends every live slot, a gone slot is held with
  its GONE until each started client has acked it, and a lost datagram's mover records go
  again, so a record reaches every legacy mover the server's table speaks for, one the server
  ended before the flip included; the deadline is for one no slot speaks for. With every record
  of `movermap.wad`'s door withheld from a client, it dropped that door alone. The flag lives on
  `DMover` and is read only from a gate-on to that deadline, so with the gate off the mark is
  never consulted.
  - The timed-door spawners are deliberately not marked: records adopt a client's own spawned
    door, and marking it would have the join's gate word drop that door at the deadline if
    no record had taken it. Waggles are not marked either — they are not a record class, so
    `snapmv_DropMovers` skips them and nothing would rebuild one.
- `g_game.cpp`, `G_ResetMap`'s client branch: `MoverResetBegin( )`, ahead of the server's reset
  writes, so planes the module owns take them; the test for whether it owns any is inside.
- `p_plats.cpp`, `p_pillar.cpp`, `p_floor.cpp`, `p_ceiling.cpp` and `p_doors.cpp`, each
  mover's `Tick` and `Destroy`: `SnapCapture( )` at both
  ends of the tic and `SnapCapture( true )` in `Destroy`, which is the only hook that catches a
  mover destroyed outside `Tick` — the map reset's loop does exactly that. Beside them
  `MoverHoldsPlane( )` (and `MoverHoldsFloor`/`MoverHoldsCeiling` for a pillar's two planes),
  `MoverPlaneStalled( )`/`MoverPlanesStalled( )`, `MoverServerStops( )` around each legacy plane
  send, the crush and plat-wait counters, and the client-side predicates:
  `MoverClientSkipsWait( cls, m_SnapSeen )` on a door's and, with its count, a plat's countdown,
  `MoverPlaysWaitSound( )` on the door's and the plat's local wait-end sounds, and
  `MoverClientDerivesReversal( SNAPMV_CEILING, m_SnapSeen )` on a crusher's turn.
  - The two holds test the client role alone, not the gate; the sink tests the gate for them.
    `snapmv_ApplyRecord` turns a record away wherever `MoverSuppressesLegacy` is false, as
    `PolyApplyRecord` always has, and keeps the newest refused record per plane and sector for
    the gate turning on. Below the gate the server sends none -- the per-client pass runs only
    while `MoverGate( )` is on -- so the refusal and the keep are left for what can still
    arrive gated off: a gate-on's re-send that beats `SnapMoverGate( true )`. Above
    the gate the hold is what keeps a record and the legacy tick from fighting over a plane.
  - The keep mirrors `snappo_Keep` because the two channels race: `ForgetMovers` re-sends every
    live mover at a gate change on the unreliable datagram while `SnapMoverGate( true )` goes
    reliably, so a re-send can arrive first, be refused, and never come again. The gate floor
    judges a keep as it would a fresh record, which is what leaves the keep for that race: a
    gate-on carries frame 0, so a keep taken below the gate is above the floor and replays,
    while one from before a gate-off is below it and is dropped. On a connection flipped from
    `nolegacy 2` to 3 with no map change, the flip window read `3 kept records applied`, one
    per mover, and the refusals stopped there: 282 of them before the flip and none after,
    over 33 windows.
  - The reference wrote the role tests into these files —
    `NETWORK_InClientMode( ) && m_SnapBlocked`, and a server test around the stall write. This
    port keeps them inside the module, as `SpecialResolveSource` does, so the stock sites stay
    at one call and the boundary counts do not move. The stall flag is therefore passed and
    returned by value rather than assigned under a role test.
  - An elevator holds as one mover, not per plane: `SnapMoverElevator` carries no blocked
    field, only the capture call's single flag, where `SnapMoverPillar` carries a `BYTE
    blocked`. That follows the movers themselves — an elevator drives both planes with one
    speed and reverses one when the other is crushed, while a pillar drives its two toward
    separate targets and can stall on one, which `MoverCountHeldOnePlane` counts. Its stall is
    written straight after its moves rather than at the tail, which the `pastdest` branch can
    reach with the elevator already destroyed.
  - A door's wait is the one client-side change taken here, and it is gate-off-identical because
    the predicate tests the gate and not only the record: `MoverClientSkipsWait( SNAPMV_DOOR,
    m_SnapSeen )` answers true for every client until records own doors on it and one has
    reached this door, so below the gate the stock break takes them all -- `door waits: 0 ran
    out, 0 ended by record within a tic, 0 early, over 0 tics counted down` in all 99 level 2
    windows. The record alone would not have held it, since records do reach movers below the
    gate and the sink is what refuses them. The test lives in the module, so `p_doors.cpp`
    holds one fewer role crossing.
  - A crusher's reversal is derived on the same terms. The reference derives it on every client,
    which would have a gate-off client turn at its own top or bottom and then be snapped back by
    the server's plane set from that same moment — not legacy behaviour. Here
    `MoverClientDerivesReversal( SNAPMV_CEILING, m_SnapSeen )` restricts it to a ceiling records
    own on this client and that one of them has reached, so below the gate none is derived: 0
    reversals derived in all 99 level 2 windows, with records flowing throughout, and above the
    gate it fires at that client's own rate -- 8 over 33 windows on one connection and 0 over
    34 on the next. It sets `m_Direction` and `m_Speed` only: at nolegacy 3 the server still
    sends every `SVC_PLAYCEILINGSOUND`, and `SN_StartSequence` stops the sector's existing
    ceiling sound first, so a local `PlayCeilingSound()` would restart the sound rather than
    layer it. The call belongs here again if the sound unit later stops the server sending it
    under the gate.
  - No client builds either timed door: `P_SpawnDoorCloseIn30` and `P_SpawnDoorRaiseIn5Mins`
    return in client mode, clearing `special` as the spawn would have. The records bring the
    doors, and off the gate `SVC_DODOOR` does, each with an ID of its own from `DDoor`'s
    constructor, by which the server's later commands find it. `P_SpawnDoorCloseIn30` also sets
    `m_TopWait` to `VDOORWAIT`, which a reversal at the top reads and nothing else set.
    `MoverSuppressesLegacy` keeps its inside role test for its other callers.
  - The stale flag that suppression invites cannot cost a map its timed door, because the
    gate-off always reaches a client before it loads the next map. `MapChanged` latches the
    server's new gate inside `P_SetupLevel`, before `G_DoLoadLevel` calls `SERVER_LoadNewLevel`,
    and `ServerTick` pumps the gate after the tic loop that holds `G_Ticker`, so
    `SnapMoverGate( false )` is queued in the same `SERVER_Tick` as the change. It reaches a
    client mid-change, the automatic `SVCF_SKIP_CLIENTS_WITHOUT_FULLUPDATE` skipping only
    `CLS_SPAWNED_BUT_NEEDS_AUTHENTICATION` where `SERVER_LoadNewLevel` sets
    `CLS_AUTHENTICATED_BUT_OUTDATED_MAP`. And `MapLoad` is sent only by
    `server_AuthenticateLevel`, in answer to a `CLC_AUTHENTICATELEVEL` that cannot arrive before
    `MapAuthenticate` goes out, so it is always later in that client's reliable stream and
    `P_SpawnSpecials` runs with the flag already clear. That the gate-off resend goes to
    `CLS_SPAWNED` clients only does not matter here: this client has no map yet and builds its
    own doors.
  - Measured on `MAP02` of the test wad, after `fua_snap 0` and a map change from a gated
    `MAP01`: the client reported `mover gate: legacy off 0`, tag 10 held a `Door` at
    `direction 0 countdown 1050 wait 150` and tag 14 one at `direction 2 countdown 10500`.
    That `wait 150` is the `m_TopWait` above, so these are the client's own doors and not ones a
    command built. Their countdowns do not run, the stock wait break still taking every client,
    and the tag-10 door went when the server's did, through `client_DestroyDoor`.
  - `DWaggleBase::EndPlane` is the write `DoWaggle` makes when a waggle ends, named so that a
    client ending one by record can make the same write. It takes its plane from the class
    rather than an argument, since a caller outside `DoWaggle` has no such flag, and it is
    otherwise the old write exactly — including the `P_ChangeSector` call on a plane already at
    `m_OriginalDist`, which is not a no-op: that walks the sector's touching things through
    `PIT_FloorRaise`/`PIT_CeilingRaise` and recalculates the 3D floors. A caller that wants to
    skip a waggle already home tests that itself.
  - The test map is driven in **cooperative** for door and ceiling measurements. In survival the
    level does not tick until a round starts, and that round's own reset destroys the map's
    door, so a survival window catches the reset rather than the mover.
  - A plat's wait is the door's case again. The reference drops the stock
    `NETWORK_InClientMode( )` break from the `waiting` case outright, which would change
    gate-off client behaviour, so here `MoverClientSkipsWait( SNAPMV_PLAT, m_SnapSeen, m_Count )`
    takes the break for every client until records own plats on it and one has reached that plat,
    and for a wait longer than a record can say.
    `MoverPlaysWaitSound( )` guards both local sound calls in the countdown block, since the
    server replicates them. The waiting-tic counter sits below the break, as the door's is, so
    it counts only a plat whose record set `m_Count`.
  - `DPlat::DPlat( sector_t * )` initialises `m_Count` and `m_OldStatus`, which nothing else
    sets before they are read. `DPlat::Tick` assigns `m_Count` from `m_Wait` on reaching an end,
    and neither `EV_DoPlat` nor `client_DoPlat` sets it: `client_DoPlat`'s `SetDelay( 0 )` writes
    `m_Wait`. `m_OldStatus` is written only by `DPlat::Stop` and the `platToggle` branch, so on
    most plats nothing ever writes it. The client's wait, `SnapApply`'s wait-ended census and the
    capture's `oldStatus` byte all read memory nobody set. Stock behaviour is unchanged, stock
    code writing both fields before reading them, and the deserialising `DPlat::DPlat( )` taking
    them straight from the archive.
  - While the legacy plat handlers are live the client runs no wait at all: the predicate takes
    the stock break, and the record that would have set `m_Count` is refused at the sink, so
    level 2 read 0 plat waits ended by record, 0 run out and 0 tics counted down over its 99
    windows. Above the gate the countdown is the client's: `m_Count` is left out of the compare
    but rides every record as the floor's countdowns do, and `SVC_CHANGEPLATSTATUS` usually
    ends the wait first, which is why two level 3 connections read 165 plat waits ended by
    record against 13 run out, over 1,228 tics counted down in 67 windows. Which of the two
    fires is that client's rate rather than a property of the path, and a delayed status
    command lets the client end the wait itself, which the plat suppression will rely on.
- `cl_main.cpp`, `client_DoDoor`, `client_DestroyDoor`, `client_ChangeDoorDirection`:
  `MoverLegacyStandsAside( SNAPMV_DOOR )`, which is `MoverSuppressesLegacy` counting the call it
  turns away, each after that handler's last read so the stream is consumed either way. The first
  of the handler classes; the sounds are not among them, `SVC2_DOORSOUND` carrying them to
  `OnDoorSound`, which plays them only while these three are suppressed. Suppression is
  client-side alone, so the server's sends are unchanged. What ends a client's wait moves from
  the command to the record: two level 3 connections on `movermap.wad` counted 2 door waits
  ended by record within a tic and 28 early, worst 63 tics, with none run out, over 67 windows
  and 1,020 tics counted down. The door's dirty compare leaves `topCountdown` out, so no record
  goes out merely because it ticked, but the countdown rides every record that does go out:
  `MoverSlotRead` serialises the slot's body as `MoverCaptureDoor` last refreshed it, which is
  every tic. Which counter takes a wait, `early` or `ran out`, and how early it reads are the
  client's own rate.
  - That sound had no sender here. The enum, `OnDoorSound` and `P_DoorSoundSector` were ported,
    but nothing sent `SVC2_DOORSOUND`, measured as none of them on the wire in six windows.
    Suppressing `client_ChangeDoorDirection` takes away the client's only wait-end sound, and it
    does not reach its own, the record ending the wait first, so this class needs the sender to
    behave at all. `DDoor::DoorSound` ends with `MoverSendDoorSound( )`, which sends only on a
    server with the legacy mover gate on, so a `nolegacy 0` server sends nothing for
    `OnDoorSound` to discard. The module holds the send, leaving `p_doors.cpp` no replication
    crossing to allow, and the sender is written against `OnDoorSound`'s own hand parse, so
    it has no protocolspec entry. It does have a golden line: the snapshot reads the fields
    a hand-framed sender writes as well as the spec's, so this one reads `SVC2_DOORSOUND :
    Short Byte` and a width change in it moves `tools/data/protocol-snapshot.txt`.
- `cl_main.cpp`, `client_DoFloor`, `client_DestroyFloor`, `client_ChangeFloorDirection`,
  `client_ChangeFloorType`, `client_ChangeFloorDestDist`, `client_BuildStair`:
  `MoverLegacyStandsAside( SNAPMV_FLOOR )`, each after that handler's last read. `client_DoFloor`
  and `client_BuildStair` cannot carry `m_OrgDist`, which the record does under `SNAPMVF_STAIR`.
  `client_DestroyFloor` also stops the sector's sound sequence, which the server sends
  `StopSectorSequence` for beside the destroy, so that side is covered either way.
- `sv_commands.cpp`, the same six senders: `MoverServerStops( SNAPMV_FLOOR )` opening each one. The
  reference carries this in all 28 of its mover state senders and this port had none of them, so
  until here a gated server still sent every state command for the client to ignore. The join's
  resend goes through the same senders, so a client connecting mid-cycle gets the floor from records
  alone; the gate-off resend still goes out, because `snap_MoverGatePump` clears `g_moverGate`
  before `SERVER_ResendTrackedMovers` runs and `MoverServerStops` reads that same latched flag.
  - Once a class's senders stop, `legacy calls suppressed` goes quiet for it: the commands never
    arrive, so the client's handlers are never reached and have nothing to turn away. It read 6
    with only the client half in and 4 -- the door's -- with both. The byte table is the evidence
    for a class from here on, not that counter.
- `sv_commands.cpp`, `SERVERCOMMANDS_DoDoor`, `DestroyDoor`, `ChangeDoorDirection`:
  `MoverServerStops( SNAPMV_DOOR )` opening each one, which is what the door class left undone --
  its handlers stood aside while a gated server still sent all three for them to turn away. With
  the floor already quiet, `legacy calls suppressed` now reads 0 across a `nolegacy 3` window,
  which retires it as a class's evidence and leaves it a tripwire: non-zero there means a sender
  has escaped its guard. `SVC2_DOORSOUND` keeps flowing, being an event.
  - A guard inside an existing sender cannot move the recipients, which is the hazard the floor
    sound's helper had: `DDoor::UpdateToClient` still passes its own client and
    `SVCF_ONLYTHISCLIENT` to `SERVERCOMMANDS_DoDoor`, and the guard only decides whether that
    send happens. A moved send is what needs its audience checked, not a gated one.
  - Plane agreement is the checksum's job, not a sampled comparison. `fua_snap_sectorcheck`
    costs a bridge round trip per side, so sampling a moving plane on server and clients reads
    three different instants on three processes, and a progressive gap appears that says nothing
    about the mover. What a join window can show is that the joiner was sent nothing and ran the
    door anyway: at `nolegacy 3`, with no door command in the capture at all, a client connecting
    mid-close saw its ceiling descend across every sample and verified its planes with none
    diverged.
- `p_floor.cpp`, `DFloor::UpdateToClient` and the four `EV_` creation sites:
  `MoverSendFloorSound( sector, floorID, client, flags )`, which sends exactly one command --
  `SVC2_FLOORSOUND` keyed on the sector while the gate is on, and the legacy ID-keyed
  `SVC_STARTFLOORSOUND` otherwise, unchanged. `OnFloorSound` plays it only under
  `MoverSuppressesLegacy( SNAPMV_FLOOR )`, through `P_FloorSoundSector`, which is the old
  file-static `StartFloorSound( sector_t * )` exported; `DFloor` and `DElevator` call it as they
  always did. The five sends leaving drops `p_floor.cpp` to 27 replication crossings.
  - The sound is an event, not one of the 28, so it goes out under the gate while the client's
    floor is still waiting on a record. It cannot be keyed on the floor: the reliable buffer is
    sent before the unreliable one carrying the snapshot (`SERVER_SendOutPackets`), so the sound
    lands first and `P_GetFloorByID` finds nothing. Measured at nolegacy 3 on the commit before
    this one, five floor starts and five `client_StartFloorSound: Couldn't find floor`, against
    none at nolegacy 0; the sector-keyed command needs no mover, and the same window here sends
    four and logs none.
  - What that costs is a silent floor, not just a failed lookup. `fua_snap_sectorcheck` now
    reports `SN_CheckSequence` on both of a sector's channels: `SN_StartSequence` makes its
    `DSeqSectorNode` whatever the sound device is, so the node is there under `-nosound` exactly
    when the sound would be playing. Sampled through one movement at nolegacy 3, the server's
    floor channel plays and the client's reads `none` for the whole travel with the ID-keyed
    send, and plays, a sample behind the server, with the sector-keyed one.
  - `cl_showwarnings` is off by default and `CLIENT_PrintWarning` is a no-op without it, so a
    window that does not set it says nothing about a missing lookup. Three runs of mine said
    nothing before this was noticed, which is what the sequence probe is for: it answers whether
    the sound played, where the warning only answers whether one lookup failed.
  - A joiner has the gate word before any of this: `SERVER_ConnectNewPlayer` calls
    `SendMoverGateTo` before `SERVER_UpdateMovers`, so `OnFloorSound`'s test is already true for
    it.
- `cl_main.cpp`, `client_DoCeiling`, `client_DestroyCeiling`, `client_ChangeCeilingDirection`,
  `client_ChangeCeilingSpeed`, and the same four senders in `sv_commands.cpp`:
  `MoverLegacyStandsAside( SNAPMV_CEILING )` after each handler's last read, and
  `MoverServerStops( SNAPMV_CEILING )` opening each sender. `client_DestroyCeiling` also stops
  the sector's sequence, which the server's `StopSectorSequence` covers beside the destroy.
  - The crush slowdown is why `ChangeCeilingSpeed` mattered: `DCeiling::Tick` drops `m_Speed` to
    `FRACUNIT/8` while crushing, and that command was its only carrier. The record's `speed`
    field carries it instead, measured identically on both trees, and the command's own traffic
    goes from 399 sends in one window to none -- a crushing server re-sends the speed every tic.
  - `Ceiling_CrushAndRaise` cannot exercise that: it passes `SPEED(arg1)` and `SPEED(arg1)/2`,
    while the slowdown tests for both speeds at `FRACUNIT`. `Ceiling_LowerAndCrush` passes the
    same speed twice, so MAP34 carries one at speed 8 on tag 3, the start room, where the player
    can cross its line and step back under the ceiling. A Doom crusher damages and keeps going
    rather than stalling, so the proof of a crush is `FRACUNIT/8` in the record, not a held plane.
- `p_ceiling.cpp`, the four `PlayCeilingSound` sites: `MoverSendCeilingSound( sector, id, silent )`,
  which sends `SVC2_MOVERSOUND` keyed on the sector while the gate is on and the legacy
  `SVC_PLAYCEILINGSOUND` otherwise. All four broadcast and none is in an `UpdateToClient`, so the
  legacy branch takes no client or flags. `OnMoverSound` plays it under
  `MoverSuppressesLegacy( SNAPMV_CEILING )` through `P_CeilingSoundSector( sec, silent )`, which
  is `DCeiling::PlayCeilingSound`'s body with its two reads as arguments.
  - One command for both classes that need one, `SNAPSND_PACK` putting the class's own choice in
    the low two bits and the kind above them, as the door sound packs its own. The plat's kind is
    defined here and wired in that class, so there is one command rather than two.
  - Keyed on the mover, this sound misses: a gated client has no ceiling until a record makes one,
    and the reliable buffer goes out before the unreliable one carrying the snapshot. Measured at
    `nolegacy 3`, two of seventeen sounds found no ceiling before this, and none after, with the
    client's `CHAN_CEILING` sounding in every sample of a later window.
- A window that wants the server's own counters needs `fua_snap_stats 1` on it: the whole
  `[snap]` block, the `legacy movers` gate line among it, is behind that cvar and an interval.
  Without it the line never prints and every counter in it reads 0, which looks like a figure.
- `cl_main.cpp`, `client_DoPlat`, `client_DestroyPlat`, `client_ChangePlatStatus`, and the same
  three senders in `sv_commands.cpp`: `MoverLegacyStandsAside( SNAPMV_PLAT )` after each
  handler's last read, and `MoverServerStops( SNAPMV_PLAT )` opening each sender. A record
  carries the count and the wait that `client_DoPlat`'s `SetDelay( 0 )` sets to zero.
- `p_plats.cpp`, the fifteen `PlayPlatSound` sites: `MoverSendPlatSound( sector, platID, type )`,
  sending `SVC2_MOVERSOUND` with the plat kind under the gate and the legacy
  `SVC_PLAYPLATSOUND` otherwise. Every site broadcasts and `DPlat::UpdateToClient` sends no
  sound, so the legacy branch takes no client or flags. The fifteen leaving drops `p_plats.cpp`
  to 20 replication crossings.
  - `P_PlatSoundSector( sec, type )` is `client_PlayPlatSound`'s switch, copied rather than
    rewritten: 0 stops the sequence, 1 and 3 go through the body where the sector's own
    `seqType` or `SeqName` wins over the name, and 2 starts `Silence` itself. Routing 2 through
    the body would let a sector's sequence override silence, which is the only point the four
    types differ on. The body is `p_plats.cpp`'s own file-static `PlayPlatSound( sector_t *,
    const char * )`, called as `::PlayPlatSound( m_Sector, sound )` from the method, as
    `p_floor.cpp` already calls `::StartFloorSound`.
  - One command for both classes, the kind in the bits above the choice. A window that counts it
    must mask the kind: counting every `SVC2_MOVERSOUND` counts the ceiling's too, which made
    four plat sends read as eighteen.
- `cl_main.cpp`, `CLIENT_ReadActorFromNetID`: an id with no legacy actor falls back to
  `MirrorForNetID`, for the ten commands `ghost_CommandAcceptsGhost` admits -- `SoundActor`,
  `SoundActorIfNotPlaying`, `StopSound`, `FuaSoundVolume`, `FuaSoundPitch`, `FuaSoundActorAt`,
  `SpawnBlood`, `SpawnBloodSplatter`, `SpawnBloodSplatter2` and `StartConversation` -- and, for the
  activator of `ACSScriptExecute`, `ACSSendString` and `FuaACSScriptExecuteRefs`, a monster's `WeaponRailgun`, a player's
  `SetPlayerCamera`, and the attacker `DamagePlayer`, `DamagePlayerWithType` and `KillPlayer` name,
  with `KillPlayer`'s inflictor (`ghost_StandInCommand`), to a mirror that stands in for its actor.
  Only a script's and a camera's wait for a mirror yet to enter (`ghost_StandInWaits`); a rail, a
  hurt and a death run at once with what they find, as legacy's do. Since Phase 6 step 3c2, a
  level-3 client's dying view turns to a monster that killed it (`P_DeathThink` reads
  `player->attacker`), and `ClientObituary` prints that monster's obituary rather than the generic
  death (`netobituary`). `FuaThingStick` and `SetThingProperty` (`ghost_MirrorHoldsCommand`) take
  such a mirror too, uncounted, for features/sticky's stick and `StickHostAlpha`, the one property
  `SuppressesLegacyProperty` lets through at level 3. `client_EarthQuake` and
  `client_SetCameraToTexture` find their actor through `ActorForNetID`, and
  `SVC2_STOPALLSOUNDSONTHING` stops the mirror's sounds too (`StopMirrorSounds`), as from level 2 an
  actor's sounds play there (`netresetsound`). Of the 63 generated commands that resolve an actor by
  NetID (62 with an actor field of their own, and `SoundActorIfNotPlaying`, which inherits
  `SoundActor`'s), 41 have senders that stop at nolegacy 3 for an actor the snapshot carries,
  `SetWeaponAmmoGive` is never sent, and 21 still arrive there, where `SpawnThing` never made the
  actor: the ten above, the seven stand-ins, the two a mirror holds, and two that name a player (the
  misses below). One of the 41, `FuaThingBurrow`, stops in its one caller, `SendThingBurrow`, rather
  than in `SERVERCOMMANDS_FuaThingBurrow`. Sound, blood, conversation and scripts keep separate
  counters, so one window's figures stay comparable across them, and a miss records which of three
  causes it was: `LeftWithin` (the client dropped the entity and the server's ack has not caught
  up), else `GhostPresent` (the ghost is here without a mirror), else never known -- in that order,
  a departed ghost being absent too.
  - **A mirror stands in for its actor** (`MirrorStandsIn`) when no legacy actor holds its id on
    this client, `ComputeMirrorMayCollide`'s rule: at level 3, and never where a hidden legacy
    copy holds the id, which stays the actor below it. Such a mirror is what scripts' net ids
    name: the activator of a CLIENTSIDE script the server runs, ACS's `SetActivatorByNetID`
    (`ActorForNetID`) and `GetNetID` (`NetIDOf`, the snapshot id, since a mirror's own NetID is
    0), and an ACS handle (`features/acs-handles`). Each mirror's id is kept beside `g_mirror`
    the other way (`g_mirrorIdOf`), so `NetIDOf` and `ActorBehindMirror` take one read. A
    mirror never enters `g_ActorNetIDList`, where every hand-written resolver would find it,
    some to destroy or replace what holds the id. The `[snap] netid` line counts the net ids a
    standing mirror may answer, scripts', a monster's rail, a player's attacker and a quake's
    centre: to a mirror, legacy, and lost by the three causes. The bridge's `world.quakes` lists a
    quake on a mirror under its snapshot id (`NetIDOf`).
  - **Searches add the standing mirrors after their thinker walk**, since a mirror stays in
    `STAT_INFO` where no default walk looks (`StandingMirrorAt`): ACS `ThingCount` with tid 0
    (`CountStandingMirrors`, living ones only, a corpse told by the wire's bit, which lands with
    its health: `MirrorIsDead`), `CheckProximity`, the class query, `fua_actormaterials`'
    listing, the automap's easy-key pass and `fua_dev_automapkeys` (`CountStandingMirrors`,
    `mbfdehkeys`' `snap3`), the bridge's `state.actors` and `perf.counters`, and a teleport to a
    tagged sector, which a client runs only for its own spectator and the server never corrects
    (`SelectTeleDest`, `FirstStandingMirrorIn`, `netspecteleport`). The `r_lights` remake walk
    (`features/gldefs`) takes every mirror, standing or not, since a level-2 mirror holds lights
    too; a hidden legacy copy's own go dormant at the hide and wake at the reveal, so one light
    is drawn at every level (`netmirrorlights`). Moving mirrors to a thinking statnum was weighed
    and left: every default walk on a client would then see them, some acting on what they find,
    and the thinker loop would visit each every tic.
  - **A map reset's clears reach every mirror,** which survives it when its actor does, keeping
    its net id. Where the reset starts the ACS handle table over, `features/acs-handles`'
    `ForgetSlots` clears each mirror's slot. Where `ResetRound` lets every material instance go,
    `ghost_RedressMirrors` (installed through `actormaterials::SetExtraActorReset`) puts each
    mirror back on its class's material and applies the props last held for its id again: the
    server sends props only when they change, so an unchanged tint would not come again
    (`netresetslots`).
  - **Traces see a standing mirror, which is in the blockmap as its class is** and blocks only
    in the collide band, `MF_NOCLIP` its switch (`ComputeMirrorLinked`); its corpse, by the wire's
    bit, is neither shootable nor solid (`ComputeMirrorLifeFlags`). A client's hitscan, autoaim,
    rails, `fua_LineTrace` and area queries then find it, and the shot log records its snapshot
    id (`ClientShotHit`). `p_map.cpp` keeps it out of what it mustn't touch: teleports and
    telefrags, use, a mover's intersectors and standing on things. Walking mirrors in each of
    the seven client trace paths was weighed and left for this one link.
    - **Nothing doubles.** On an actor hit a client spawns only its predicted puff, never blood,
      and its trace-bleed decals the server never sends. The server skips the shooter for a plain
      puff, but gives one with a hit or attack sound a net id for every client, so that one
      doubles the prediction: below level 3 as `SpawnPuff`, on a legacy actor, and at level 3,
      where the command is suppressed, as the snapshot's mirror of the puff beside the predicted
      one. The mirrors didn't make it, and the `[snap] shots` line counts both routes; the fix
      changes legacy traffic and the puff's net id, so it waits for step 3's command sweep.
    - **The relink cost:** a linked mirror pays a blockmap unlink and link on each move. The
      ghostframe line times the relinks in a diagnostics build and counts `linked`; against the
      band-only link they took 0.002-0.003 ms a frame more, with no consistent difference in
      frame time (design.md 9.3).
  - **A mirror's floor is settled where it stands** at its creation and each relink
    (`ghost_SettleFloor`), since a relink sets none and a mirror otherwise kept its spawn floor
    for life (`netmonsterstairs`): the centre sector's planes, and for a walker standing above
    that floor the box scan `P_FindFloorCeiling` (`ComputeMirrorFloorScan`), which gives a wide
    walker on narrow stairs the step its box covers, as `sv_fua_monsterstairs` stands it there.
    The scan tests no things and runs inside the timed relink (`box floors` on the ghostframe
    line). A stationary mirror keeps its `ceilingz` under a moving ceiling, which only an
    attached light's clamp reads.
  - **A mirror's health is the server's** where the legacy `SERVERCOMMANDS_SetThingHealth` is
    suppressed (level 3), so ACS, `ClassifyActor`, the queries and the bridge read it as they
    read an actor's: the
    record's HEALTH group carries health less the class base (`HealthBase`), a late joiner gets
    it on each wounded or dead actor's enter, and players are left to their own commands
    (`netmirrorworld` part F).
  - **A mirror's TID is the server's** at level 3, so a client script finds it by TID: the record's
    TID group carries it where the legacy `SetThingTID` is suppressed, the enter when it's set, and
    each change after, `Thing_ChangeTID` and the paths legacy never sends alike (`netmirrorworld`
    part L).
  - **A mirror is friendly as the server's actor is** at level 3: `misc` bit 7 carries
    `MF_FRIENDLY`, so the queries' `FQ_FRIENDLY` and `FQ_HOSTILE` read it (`netacsqueries`).
  - **A mirror's flag words are the server's** at level 3, where the legacy `SetThingFlags` is
    suppressed: the record's FLAGS group carries each word's difference from the class's, but for
    the bits the module sets on a mirror, `MF_FRIENDLY` and the engine-internal list in
    `computation/flags_compute.cpp`, the one place to edit it.
  - **A mirror is as big as the server's actor** at every level: the record's SIZE group carries
    a non-player's radius and height off the class's, which the mirror takes through `SetSize`, so
    its wall clamp and collision read the server's size, not its class's. A player mirror takes
    its legacy pawn's radius, its crouch that pawn's standing height (`netacsposition`, which
    fails at level 2 with `fua_debug_netdrop=232/70` without it), and reversed gravity that pawn's
    flag (`ghost_TakeReversedGravity`, `netplayerlook`).
  - **A mirror sinks as far as the server's actor** at every level: the record's FLOORCLIP group
    carries every actor's floorclip, which the mirror takes on every take, since no mirror runs
    `P_HitWater` or the sinking actions (`netsmallclip`, whose splash mirror sinks 0 units, not
    12, at levels 2 and 3 without it).
  - **A client script's removal hides a standing mirror** as it removes a stock client's copy:
    the mirror is destroyed and its id marked, so none is made for it again, whatever records
    arrive, until the entity leaves or a new one takes the id (`netacsqueries`, `netacstraces`,
    `netmirrorworld` part N). Below level 3, where the script removes the legacy copy, the
    mirror behind it goes the same way rather than standing in.
  - **A mirror runs `A_SpawnProjectile` and `A_SpawnObject`** as it runs the other spawner
    actions, so their client-side spawns appear on clients (`netmirrorworld` part G). A missile
    whose class has one of their states now sends its shooter on its enter, and a class that
    makes only client-side or inert things with them may be routed as a cosmetic. An aim at a
    master, tracer or friend player is never carried, so that spawn is counted as `never held` on
    the `[snap] missile target` line instead of made (`MissileNeedsAim`). Below level 3 a mirror's
    missile passes its shooter's hidden legacy copy, as it passes the shooter
    (`MissilePassesOwnCopy`), or it spawned inside that copy and exploded at once.
  - **A class's DeHackEd frames count as its own** when it is asked whether its mirrors run anything
    (`ClassSpawns`, `ClassMirrorRuns`): `AnyReachableState` follows the class's labels and jumps, since
    no class owns a frame past its own states, and a patched monster's client-side gore was spawned on
    no client (`fuabits`). A `wad_reload` frees every class, so `ForgetClassData` drops these verdicts.
  - **A mirror runs `A_Tracer`, `A_BrainScream` and `A_BrainExplode` too,** whose smoke, puff and
    rockets a client makes for itself, the server's copies taking neither a net id nor an event at
    any events setting (`ComputeCosClientMakes`), as either would double them. Before the mirror
    ran it, a Revenant's tracer smoked on no client at either level (`netmirrorworld` part I), and
    on a client `A_Tracer` returns before it steers, so running it on a mirror moves nothing.
    Its one tic in four reads the server's game tic on both ends (`TracerTic`), so a mirror
    smokes the tracers the server steers, on its tics (`nettracersmoke`).
  - **A mirror runs what Hexen's and Heretic's actors make on each client for themselves** (rocks,
    splotches, fog, pottery shards, leaves, a wraith's and an ice guy's smoke, a chicken's feathers), whose
    server copies are told to nobody: they stand in `g_cosClientMarkNames` with the decals and logs, and of
    an action that chases or looks as well a mirror runs the effect alone (`netravenfx`).
  - **A mirror runs `A_ClientsideACSExecute`,** through the same owed ring, so a frame passed
    between records runs its `CLIENTSIDE` script once; the action itself does nothing for a name
    that is not `CLIENTSIDE`. A computed name, and an argument that calls a special or `CallACS`,
    are worked out on the mirror with its own values, as a legacy client's copy worked them out
    (`IsClientScriptState`, which `MirrorSpawnAction` lets past `StateRunsSpecial`). Any other
    frame whose own arguments run one is refused, while its class's other frames run
    (`netframespecials`). The
    script's activator is the legacy copy behind the mirror where there is one, holding the mirror's
    user variables (`ScriptActivator`), else the mirror, as a stand-in
    `ACSScriptExecute` resolves it. A remote player's psprite frames skip it
    (`IsSpawnerState(p, false)`), as each client's own player code already runs them, as at legacy.
    A new mirror in an animating tier runs the calls of the zero-tic chain its first record's state
    ends, the spawn's (a NoDelay frame's included) or a missile's death entry's, when the server
    entered it within `SNAP_ENTRY_WINDOW` (8) tics (`ms_RunEntryScripts`, `ComputeMirrorEntryRun`);
    `g_msEntryRan` keeps each id's last run, so a mirror made again never runs that entry twice,
    and each run enters the mirror's ring as run, so a resync of that run never repeats it.
  - **A mirror runs `A_CheckSightOrRange` and `A_CheckRange`,** the range checks a 3.3 client ran
    on its own copy with no server send (`IsMirrorCheckState`), so a looping effect they gate stops
    on a client no player is near (`netrangegate`), a remote player measured from its mirror
    (`DrawnPlayerActor`). A check frame is an action frame: the mirror holds at it until a snapshot
    confirms its tic and runs it once a server tic (`ms_RunsAhead`, `ms_RunsOnce`), and its jump runs
    only the spawners on the way, a jump to a chain that ends refused, which `SetState` would destroy
    the mirror at, the mirror holding the check's frame until the leave as the advance holds a chain's
    end (`MirrorTakesJump`, `ComputeMirrorTakesJump`; netrangegate's ending decoration).
    The walk (`ms_EntryScripts`, `ComputeEntryPath`) also takes the jumps a frame's action names in its
    state-label arguments (`StateJumpTargets`, `ComputeStateArgSlots`), as a base class's Spawn jumps to
    a label its subclass defines, keeping the path that reaches the record's state; a mirror follows
    them at every level. A cosmetic copy made in a later state than its spawn
    (`cos_RunEntryScripts`, a held +NONETID puff's) runs the same walk's calls before `SetState`.
    Before this a zero-tic Spawn chain or NoDelay frame never ran on a mirror. The classifier takes
    it as cosmetic for a `CLIENTSIDE` script, as it takes `ACS_NamedExecute` on map 0
    (`ComputeCosScriptCall`). Before this, no client ran it at level 2 or 3 and a cosmetic class
    calling it was networked (`netclientsideacs`).
  - **A fast projectile's trail is each client's own.** `AFastProjectile::Tick` runs `Effect`
    eight times a tic, and the server's trail spawns there now take neither a net id nor an event
    (`ComputeTrailLeftToClients`), where at level 3 each went as a cosmetic event. A mirror
    runs its own `Effect` along its drawn advance at stock's spacing (`ComputeTrailPoints`,
    `netfasttrail`), at level 2 too, as the hidden copy doesn't tick.
  - **Rocket and grenade smoke is each client's own.** A server, snapshot or not, skips
    `AActor::Tick`'s smoke (`MakesSmokeTrails`), which reached a client as mirrors carrying the
    server's `RF_INVISIBLE`. A mirror standing alone spawns its own wherever stock's `Tick` would
    (`ComputeSmokes`), at its cadence along the drawn advance (`ghost_DeriveSmoke`,
    `netsmoketrail`), at level 2 too, as the hidden copy doesn't tick, and hides it by this client's
    `cl_rockettrails`.
  - **A script call can arrive before its activator's mirror.** The call is reliable, and the
    mirror's enter is unreliable and budgeted, so a script started on a fresh spawn, or for a
    late joiner, can find no actor. Where the parse found nothing for a named id that has not
    just left, at level 3 with snapshot traffic flowing (`GhostsOn`), so a mirror may
    still enter for it, `ACSScriptExecute` and `ACSSendString` hand `DeferUntilMirror` a copy of
    themselves and return, and the copy runs later with the actor as activator. Anywhere else
    a call runs at once, as before. `FuaACSScriptExecuteRefs` (features/actor-refs) waits through
    `DeferUntilReady` for its activator and, by the `ready` test it hands over, for each ref argument's
    mirror too; a waiting call with no activator waits on its refs alone. `SetPlayerCamera` waits the same way for its camera, so a
    level-3 client looks through a camera the server just spawned (`decorateweapons`' `snap3`
    `camerafov`), where the miss read as no camera and kept the player's own view. A camera
    that can't come runs with none, that view. The last camera command wins: each, 0 included,
    passes `kSnapEarlyKeyCamera`, and drops any camera call still waiting
    (`ComputeEarlyCallSuperseded`), so a camera set and cleared within the wait stays cleared.
    The hand-written `client_EarthQuake` and `client_SetCameraToTexture` wait the same way
    through `DeferUntilMirrorFor`, which makes the parse's decision itself, so a quake or a camera
    texture on an actor spawned in the command's own tic finds its mirror (`netacsquake`'s
    `snap3`, `netcameratex`). The last command for a texture wins, its key the texture's index
    with `kSnapEarlyKeyCameraTexture`. A quake that waited starts when the mirror enters, a tic
    or two after the server's.
    - **A client that joins** reads the full update, camera textures included, before its first
      snapshot, so `GhostsOn` is still off. `DeferUntilMirrorFor`'s calls wait for that snapshot
      too, with their `joining` mark, and from it on as any other.
    - **Where the waiting calls run:** `RunEarlyCalls`, at the start of the client's tic in
      `P_Ticker`, before `DThinker::RunThinkers`. A mirror made at a fill is there by the next
      tic, and a script started before the thinkers starts in that tic, as one taken in the
      packet read does. Not in `GhostFrame`: it runs inside `FillNow` at the handoff seam, after
      the tic's end scan, so a script that changed a sector or spawned something there would
      land after the scan the copy is taken from.
    - **Bounds** (`earlycall_compute`): 64 calls waiting; a call runs with no activator, as
      before, once its id left (`LeftWithin`), once snapshot traffic stops (`GhostsOn`
      off, when no mirror can enter and no frame counts), or once 35 client tics **and** 35
      applied stream frames have passed, both, so neither a stalled renderer nor a burst of tics
      expires it. One made before the first snapshot waits up to 30 seconds for that
      (`kSnapEarlyJoinTics`).
      Past 64 a call runs at once with none. A map change drops what waits (`LevelUnloaded`).
    - **Order:** a call that waited can run after a later one whose actor was there; holding
      every script behind the oldest wait would delay scripts that name nothing.
    - The `[snap] early calls` line counts calls queued, waiting, found (with the longest wait
      in tics and frames), left, expired, refused and dropped, and the remade mirrors whose old
      actor held an ACS handle (and with it any actor data), which a remake does not carry: a
      class change under an id is another actor, or a player's body behind its pawn.
  - Senders now suppressed at level 3, of those this section once listed: `SetThingFrame` and
    `SetThingFrameNF` (the record's `qstate` and `qtics` decide the frame), and the five
    properties no record field carries yet -- `SetThingSize` (SIZE carries it now),
    `SetThingScale`, `SetThingSpriteOrientation`, `FuaSetActorMaterial` and
    `FuaSetActorUniform` -- which a gated client loses until the props event carries them
    (Phase 6 step 3).
  - Phase 6 step 3c stops three more where a level-3 client holds no copy for them to reach,
    the record carrying what follows: `ThingActivate` and `ThingDeactivate` (the full update's
    too) and `MoveThingExactWhole` (a death's place among its callers) at level 3, and
    `PlayBounceSound` wherever `SoundEventsCarry` says the bounce's own sound goes as a sound
    event, from level 2, where the command played it again on the hidden copy (`netsuppress`).
    - **The ambient stop:** since Phase 6 step 3c2 `S_StopSound` sends `StopSound` for any actor
      whose sounds go as sound events (`SoundEventsCarry`), to each client holding it, as it did for
      a player alone (`SendActorStopSound`). From level 2 an `AmbientSound`'s sounds play on its
      mirror, which runs no `Deactivate`, so a loop switched off on the server played on
      (`netambient`). It carries no `ALLOWCLIENTSPAWN`, so a client's copy is the server's.
    - **Things that act on the client:** a `SoundSequence`, a `Spark`, a `MapMarker`, a
      `SoundEnvironment` and a `MusicChanger` do what they do in each client's own `PostBeginPlay`,
      `Activate` or stat list, none of which a mirror has, and a server ticks no sequence to send.
      Each says so (`AActor::ActsOnClient`), so its copy, spawn and switching go by the old commands
      at every level, and `GhostSoundHandled` leaves its own sounds alone (`netlevel3things`).
    - **Kept loops:** since Phase 6 step 3c2 a client keeps a loop started on a net id with no
      actor here yet by that id (`KeepSoundStart`), with its later stop, volume and pitch, and the
      mirror starts it as it enters. The spec lets the actor of `SoundActor`, `StopSound`,
      `FuaSoundVolume` and `FuaSoundPitch` be null for that. The full update's looping sounds come
      before any mirror enters, so a level-3 joiner lost them (`netsoundvolume`'s `snap3`).
    - **Loops at the join:** since Phase 6 step 3c2 `BroadcastActorSound` registers a loop on an
      actor with a net id in the server's looping registry, which only `A_PlaySound` and ACS fed,
      so the full update replays a continuous `AmbientSound` the map started before anyone joined.
      It sends a loop to every client however far, since a client starts it evicted, as a legacy
      copy does, and by id whatever the belief's age, never as a point, which drops the loop.
      `SendActorStopSound` drops the stopped slot (`netambientjoin`).
  - The other misses, which Phase 6 step 3c's sweep leaves as they are, are the two commands
    that name a player, whose id is never mirrored:
    - `FuaSetPlayerField` names the player's pawn.
    - `SecretFound` resolves a player, but a monster or a script's activator gets only a
      warning, the count coming from `SetMapNumFoundSecrets`.
- `po_man.cpp`, `cl_main.cpp` and `sv_commands.cpp`, the polyobject unit. `DPolyAction::Tick`
  becomes a wrapper -- `SnapCapture`, the class's `TickPoly`, then `SnapCapture` unless
  euthanized -- and each of the four classes' `Tick` is now `TickPoly`, which is the whole of
  the structural change: the members and every `Snap*` body were already ported and compiling.
  The constructor takes `PolyNewGen( )` and `PolyLink`, `Destroy` takes `PolyUnlink` and
  `PolyCapture`, and `GAME_ResetMap` captures every polyobject once it has moved them back, since
  the record of a move the reset cut short says where that move was.
  - Eight senders take `MoverServerStops( SNAPMV_POLY )`: the six `Do`/`Destroy` pairs and both
    `SetPolyDoorSpeed` commands. Six call sites in `po_man.cpp` take the verification form
    `MoverServerStops( SNAPMV_POLY, true )`, on `SetPolyobjPosition`/`Rotation` at a destination
    reached, when blocked, and beside the poly door's destroy. `DMovePolyTo`, which stock never told a
    client of, borrows the sliding door's commands (`PolySendSlide`, `PolySendSlideSpot`,
    `PolySendSlideEnd`). Those name a polyobject but not one of its actions, and a client ends its
    oldest, so `PolyResendSlides` starts the slides that go on again after each end.
  - The eight handlers take `MoverLegacyStandsAside( SNAPMV_POLY )` rather than the reference's
    uncounted test, which puts polyobjects under the same `legacy calls suppressed` tripwire as
    the sector classes, and the three that build an action mark it `m_SnapLegacy`.
    `client_SetPolyobjPosition` and `Rotation` defer through `OwnsPoly` with
    `PolyCountSuppressed`, whose count is expected at 0 and defensive: the absolute writes come
    from the six sends now stopped, the reset pass after the client's own teardown, and the join
    pass before any record.
  - `PolyDestroyAll` returns early unless `MoverSuppressesLegacy( SNAPMV_POLY )`. The
    constructor links every action, legacy-made ones included, so without that test the reset
    teardown would destroy actions stock's own reset leaves alone.
  - The sounds needed a sender after all, which the audit had wrong. They key on the polyobject
    number, not a mover ID, so a gated client can resolve them -- but `EV_RotatePoly` and
    `EV_MovePoly` start the sequence locally and send nothing, leaving a gated client turning in
    silence. `PolySendStartSound` sits beside each, and `PolySendStopSound` beside
    `DPolyAction::Stop`'s own silence, both gated so gate-off bytes stand; the lingering
    sequence a gate-off client gets is stock's.
  - Measured on the committed map's `Polyobj_RotateLeft`: gate off sends ids 206, 207 and 59 of
    216, with the client's action reading `legacy 1, seen 0`; at nolegacy 3 all of 206-213, 215
    and 216 are absent, the action reads `seen 1` with the server's generation, and the one
    sound goes out as id 214. Both ends finish at angle 2147483648 exactly, `DIVERGED` 0 and
    `legacy calls suppressed` 0. The sound's client half is wire-only: this polyobject's
    `seqType` starts no sequence node, so `SN_CheckSequence` reads none at either end.
  - `fua_snap_polycheck <po>` prints the clock, the polyobject's spot and angle, whether its
    sequence plays, and each action on `snapActions` with its generation and `seen`, `legacy`
    and `blocked` flags. A polyobject is not a sector, so the sector check cannot reach it, and
    `SN_CheckSequence( FPolyObj * )` joins the sector overload in `s_sndseq.cpp` for it.
  - Every blocked branch marks `m_SnapBlocked`, which neither tree did for `DRotatePoly` or
    `DMovePoly` and the port also lacked for the poly door: a failed rotation or move is
    reverted whole, so it is always a stall, and the door's two stalls are a crush or a reopen.
    Each client branch acts on the mark through `SnapHolds( )`, which had no caller here, so
    the census's held and done counters read 0 in every run and a gated client turned straight
    past a blocked record -- hardware saw it reach 4135583744 against 2139095040 -- because the
    per-tic position writes that paper over it with the gate off are stopped under it. A
    record-made action now runs the server's arithmetic, holding first, and the GONE ends it.
    The `[snap] checksum:` figure cannot catch a stall: it is the entity state checksum, four
    bits in an actor record's `misc`, and knows nothing of polyobjects. The poly census's
    `axes set ... worst units, worst deg` is what covers them.
  - `DPolyAction::Serialize` links a reloaded action on load and gives it a generation, which
    the constructor cannot do for it: a hub return would otherwise leave the action off the
    polyobject's list, where no record describes it and the teardown never finds it.
  - The map's polyobject has its lines and its anchor in a sealed yard, and its start spot at
    the start room's south-west corner, where it turns: the engine moves a polyobject by
    (spot - anchor), so the two the other way round carry it out of the map, where its turn
    jams short of its target and the blocked branch retries every tic. Its trigger is a
    horizontal line at y = 40, which the forward and backward paths along y = 0 never cross,
    and it turns a finite half circle: byte angle 255 is Hexen's turn-for-ever.
- `p_map.cpp`, `P_ChangeSector`, and `dsectoreffect.cpp`, `DMover::MoveAttached`: a client
  discards the veto either one raises, through `MoverDiscardsSectorVeto( )` and
  `MoverDiscardsAttachedVeto( )`, one call per site holding the role test and the count as the
  wait tests do -- left at the sites, the raw `NETWORK_InClientMode( )` put `p_map.cpp` at 22
  role crossings against 21 and `dsectoreffect.cpp` at 1 against 0. It matters beyond the
  counters: `MovePlane` writes the plane, calls `P_ChangeSector`, and on a true return rolls the
  plane back and reverts `MoveAttached`, so a client's own copy of an obstacle could stall or
  reverse a record-driven mover while the server's carried on. Both answer false with the mover
  gate off, where a client's legacy movers still need stock's veto.
  - `P_ChangeSector`'s two touching-list walks skip `NETFL_MIRROR`, which is not redundant here:
    a mirror that stands in for its actor is in the blockmap, and the collide switch clears its
    `MF_NOCLIP` (`GhostFrame`'s solidity step) with `fua_csnap_collide` on by default, so
    without the skip a plane moving under a mirror can crush or push it.
  - Not measured here. Six windows failed their own preconditions rather than the code: one
    player start had two clients spawning inside each other, a crusher kills the obstacle
    `nofit` needs to survive, a crusher line west of a door's takes `ceilingdata` first, and
    `-forward` needs a bridge round trip to apply, so a lone walker leaves the room before the
    ceiling reaches it. The window wants a client at 35 tics/s and a stationary second client,
    so it is routed to hardware beside the drop test; the path itself is verified by reading.
  - `p_linkedsectors.cpp` carries the trace this time: `P_MoveLinkedSectors` and both helpers
    take a `who` label and the driving sector, which is what `TracePlaneWrite`'s `pFrom` was
    always for and nothing passed. The plane handlers pass `cmd`, `MoveAttached` passes `mover`
    and `revert`, and the default is `link`.
- `cl_main.cpp`, `ServerCommands::SetSectorFloorPlane::Execute` and `SetSectorCeilingPlane`:
  `MoverSkipsPlaneWrite( sector, bCeiling )`, one call folding the reference's two tests and
  their counts -- a plane a record owns, or one linked to it, must not take an absolute write.
  `SetLineTextureOffset` takes `MoverSkipsMidtexY( line )` between the x write and the y, since
  records move a 3D midtexture's y offset on such a plane and x applies either way, and
  `client_DoWaggle` takes `MoverEvictForWaggle` before it builds, for a snapshot-driven
  predecessor whose GONE the command overtook. Both handlers also trace through
  `TracePlaneWrite` and wrap `P_MoveLinkedSectors` in `MoverInReset( )`, the server writing each
  driven sector itself during a reset. `capture.h` joins `cl_main.cpp`'s includes for the trace,
  as it does in the reference.
  - Defensive parity, and the measurement says so rather than otherwise. The reset's pass does
    broadcast absolute writes while a mover is live -- ids 118 and 119, four and six of them in
    one window, two landing on the pillar's own planes and undoing its build -- but the client's
    trace reads `thinker none` on every one: `SVC2_RESETMAP` makes the client run `GAME_ResetMap`
    itself, whose client branch destroys its record-made movers before the pass's commands
    arrive. The join pass cannot reach them either, its reliable writes landing before any
    record, and mover code's own `pastdest` sends are stopped by `MoverServerStops( cls, true )`.
    What is left during play is `DAnimatedDoor`, an uncaptured class whose three sends (in
    `StartClosing`, `Tick` and its constructor) are never gated, so a write can meet a plane a
    record owns where a link drives it from a record-owned control, which is
    `LinkControlOwned`'s case.
  - `DestroyAllSectorMovers::Execute` drops its own sector loop for the module's
    `DestroySectorMovers( )`, which stops both channels before either `Destroy`: a two-plane
    mover's destroy clears `floordata` too, so the stock loop's second test failed and left a
    `CHAN_FLOOR` sequence playing. Its `PolyDestroyAll( )` tail walks `snapActions`, which
    `PolyLink` fills, so it is inert until the polyobject unit hooks that.
  - The three census columns it feeds -- plane verifications suppressed, on linked planes, and
    midtex offsets -- could not move before this: nothing called their counters, so they read 0
    whatever happened. They are still 0 in every window here, now because nothing collided.
- `cl_main.cpp`, `client_DoElevator` and `client_DestroyElevator`, and both senders in
  `sv_commands.cpp`: `MoverLegacyStandsAside( SNAPMV_ELEVATOR )` after each handler's last read,
  and `MoverServerStops( SNAPMV_ELEVATOR )` opening each sender. Both handlers do mover state
  only -- the destroy's own `floordata` and interpolation work is commented out as ZDoom's job,
  and `SERVERCOMMANDS_StopSectorSequence` is already sent beside the destroy, so the sound stop
  is covered either way. The plane sends at `pastdest` were guarded already.
  - `DElevator::StartFloorSound` is `P_FloorSoundSector( m_Sector )`, the floor's own body, so
    the sound rides `SVC2_MOVERSOUND` as a third kind rather than a branch of the floor's
    command: keyed on the floor's class it would have a client test `SNAPMV_FLOOR` for an
    elevator's sound, which is wrong while classes are turned on one at a time. The kind has no
    choice of its own and packs 0. `SNAPSND_COUNT` closes the enum, the stats arrays having been
    sized `[2]` by hand.
  - `DElevator::UpdateToClient` sends `DoElevator` to the joiner alone and no sound at all,
    unlike `DFloor`'s, so `MoverSendElevatorSound( sector, elevatorID )` takes no client or
    flags and its legacy branch broadcasts. Its one site leaving drops `p_floor.cpp` to 26
    replication crossings.
  - Measured on the committed map's `Elevator_LowerToNearest`: gate off sends ids 198, 199 and
    200 once each with no sector-keyed sound and the counter at 0 by sector, 1 legacy; at
    nolegacy 3 all three are absent, one sector-keyed sound goes out, and the counter reads 1 by
    sector, 0 legacy -- equal to the wire exactly. A second client joining mid-elevator receives
    no id 198 at all and still ends on the server's planes, `DIVERGED` 0 in every window.
  - The client's own sound needs a slower elevator than the committed map's 256 tics, which is
    shorter than one bridge read: on a throwaway map falling 192 units at speed 1, the client
    has the floor sequence playing on `CHAN_FLOOR` while the server is still mid-move, with no
    `client_StartElevatorSound: Couldn't find` warning, since the gate sends it nothing to find.
- `cl_main.cpp`, `client_DoPillar` and `client_DestroyPillar`, and both senders in
  `sv_commands.cpp`: `MoverLegacyStandsAside( SNAPMV_PILLAR )` after each handler's last read,
  and `MoverServerStops( SNAPMV_PILLAR )` opening each sender. `client_DoPillar` is the only
  handler in these classes that does more than mover state: it starts the pillar's sound itself
  from the `DoPillar` it receives, stock having no pillar sound command at all. The destroy's
  sequence stop is sent beside it as `StopSectorSequence`, and the plane sends at `pastdest`
  were guarded already.
  - The sound therefore has to go where stock never sent one. `MoverSendPillarSound( sector,
    client, flags )` sends `SVC2_MOVERSOUND`'s fourth kind under the gate and nothing whatever
    with the gate off, since a send there would change gate-off bytes. It sits at both
    `DoPillar` sites with that site's own audience: broadcast from `EV_DoPillar`, the joiner
    alone from `DPillar::UpdateToClient`, because stock's joiner got this sound inside the
    handler and a gated one would otherwise build in silence.
  - `P_PillarSoundSector( sec )` is `client_DoPillar`'s own two-branch `SN_StartSequence`,
    copied. The constructor's third branch on `SeqName` is deliberately not in it: a gated
    client plays what it played before rather than gaining a named sequence.
  - The test map gained a pillar, tag 7 in a sector of its own east of the plat's, nothing else
    owning both planes anywhere: ceiling 384, so each plane travels 192 units, which at speed 1
    is 1536 tics -- the first mover slow enough that a client read reliably lands inside the
    move, the elevator's 256 tics never having been. Its line is two units past the floor's, so
    one forward step starts both, and the two own different sectors.
  - Measured: gate off sends ids 201 and 202 with no sector-keyed sound and the counter still 0;
    at nolegacy 3 both ids are absent, one sound goes out and the counter equals the wire
    exactly. A client joining mid-build receives no id 201 and exactly one sound addressed to
    it, which the other client does not receive; the same join at nolegacy 0 receives id 201 and
    no sound at all. `DIVERGED` 0 and `legacy calls suppressed` 0 in every window.
- `fua_snap_soundcount` prints the mover sound counters and zeroes them, so a window can zero at
  `fua_netcap_start` and have the next read cover exactly the captured interval. Without that
  the counters run from the server's launch while the capture starts whenever the bridge answers,
  and a counter ahead of the wire is indistinguishable from a dropped send. Aligned, the plat's
  by-sector count and its share of the wire agree exactly, with the legacy count at 0 under the
  gate -- which is the pair that would catch a send escaping the module.
- `cl_main.cpp`, `ServerCommands::DestroyAllSectorMovers::Execute`: `MoverResetEnd( )`, then
  `DestroySectorMovers( )` in place of the stock loop. With the gate off it does what that loop
  did, except that a two-plane mover's `CHAN_FLOOR` sequence now stops too (see the plane guards).
- `cl_main.cpp`, `ServerCommands::SnapMapReset::Execute`: `MoverSetResetCount( resetCount )`,
  which releases the records held for that reset.

- `cl_main.cpp`, `ServerCommands::SnapMoverGate::Execute`: `MoverSetServerGate( legacyOff, frame )`,
  taken ahead of every legacy mover command under it. The first hook, and the only kind a
  protocol-spec command brings: a spec command is four parts — the `protocolspec` entry, the
  server's sender, this `Execute`, and `tools/data/protocol-snapshot.txt` written again — and the
  `Execute` is where it reaches the module, so no spec command can land before the module links.
  The golden is the part a compiler cannot catch; `tools/protocol-snapshot.py --check` does.

- `s_sound.cpp`, four hooks on the sound path and one on the stop: `CatchUpHoldsSound( )` in
  `S_StartSound`, which holds an actor's `CHAN_AUTO` sound while records run it forward by its
  age; `GhostSoundHandled( )` at the head of the actor form of `S_Sound`, the double-play guard;
  `SoundUnplayable( )` ahead of each of the three stock sends, screening out a call with no sound
  or no volume; and `BroadcastActorSound( )` on the actor send, which takes that send by table
  index under the gate and answers true when it has. `S_StopSound` calls `SendActorStopSound( )`,
  since no state record carries a stop and a mirror runs no states. Beside them `S_SoundStarts( )`,
  the channels `S_StartSound` has handed out, which a point sound's pending record reads to know
  whether its own sound started.
  - `GhostSoundHandled` is the one that must know the gate's level. It suppresses every
    sound on an actor with a mirror, so it stays at level 3, the latch `SnapMoverGate` sets:
    below it a client-side script's sound on a monster resolves to the hidden copy, which
    has a mirror, and the server never played it.
  - The server routes an actor's sounds from level 2, where `SetThingState` and `KillThing`
    stop and no client copy plays a state sound. What a client still starts itself there,
    and the server now routes too, is suppressed at its own site through
    `ServerPlaysActorSound( )`: a missile's launch sound in `PlayLaunchSound( )`, and the
    arch-vile fire's crackle in `A_FireCrackle` -- the two sites a level-2 run of every
    suppressed sound named. A missile spawns before any capture carries it, and until one does
    the server leaves its sounds to the client copy below level 3 (`ComputeAnimGoesBeforeCarry`),
    so the client asks by that rule and plays the launch itself: at the launch point, for the
    mirror to take, since the explosion that must cut it plays there. Both sides once left it to
    the other, and no missile online was heard to fire (`scenarios/netlaunchsound.mjs`).
    `fua_snap_nolegacy` is serverinfo
    without `CVAR_MOD`, which the engine syncs to no gameplay client, so the server sends it
    itself, at join beside `SnapJoin` and from its callback when it changes; a client reads
    it through `LegacyLevel( )`.
  - From level 2 a hidden legacy copy holds the entity's net id, and the guard would silence
    a sound resolved to it. So the mirror redirect, which otherwise keeps the legacy actor
    whenever one exists, gives `SoundActor`, `SoundActorIfNotPlaying` and `StopSound` the
    mirror there instead, whose net id of 0 the guard passes. That covers all three routes a
    server-sent sound takes -- `OnSnapSound`, the by-name fallback and the stop -- and level 3
    cannot change, having no legacy actor to prefer the mirror over.
  - `BroadcastActorSound`'s by-name fallback forwards `noStop` and `pitch`, which stock's own
    call carries; the index route has no field for either, and the merge plan already holds
    pitch for after the port.
- `cl_main.cpp`, the `SVC2_SNAPSOUND` arm: `OnSnapSound( pByteStream )`, which reads the body and
  plays it as `SoundActor` or `SoundPoint`. Both ends of that command go through
  `computation/sound_compute`, so its test pins what is actually sent and a sender and a handler
  cannot drift apart.
  - The body's first byte is the map stamp, as the sound table's and the cosmetic events' are.
    A sound for another map names an id in that map's table and entities whose mirrors are
    gone, so the handler drops it and the client's sound-ids line counts it.
    - A known limit the cosmetic events share: the body has no length prefix, and a point's
      length depends on the frame widths, so a stale NetID-0 point body from a map whose
      widths differ is misread before its stamp can refuse it, putting the rest of that
      packet out of step. Only an unreliable body can arrive across a map change at all, and
      it is too rare to spend a wire byte on now.

- Twenty-five effect sites, each one call: `ClientEffect( pEffect, bSend )`. A cosmetic
  effect -- a teleport fog, a morph flash, an invasion fog, a pickup flash, the item-respawn
  fog -- must never be a snapshot entity, because the capture sweep takes every actor holding
  a NetID and a client would then mirror a three-tic animation, with records, an entry and a
  leave. So under the gate the effect gives up its id and the server spawns it id-less, which
  is what stock itself does by hand for the player-spawn fog (`p_mobj.cpp`, "Also remove the
  netID"). The module answers whether it took the effect, so each site keeps its own stock
  send for every other case and the gate-off wire is byte for byte what it was.
  - `SuppressesLegacy( pEffect, EXISTENCE )` is asked of the **effect**, before the id goes,
    so the answer lands exactly where stock's `SERVERCOMMANDS_SpawnThing` would have refused
    the fog -- and the send goes back through that same function, so ForkUnderA's exact-spawn
    path (`ComputeSpawnRoundsPosition`) and its id-less form stay its own choice.
  - `p_teleport.cpp` is the one that decides from the **thing**: `TeleportFogs( thing, pFogs )`
    asks it from `MOTION`, since a record-driven copy of the teleporting thing is already too
    stale to place a fog, takes both fogs at that level, and answers whether it did, so
    `TeleportThing`'s two fog flags stand down where it did. An `EXISTENCE` test would leave
    levels 1 and 2 with no fog from either end.
  - `A_RestoreSpecialDoomThing` sends its `ItemFog` because at level 3 `RespawnDoomThing` is
    refused and the client has no item to reach.
  - Four sites sent nothing at all before: `P_Teleport`'s pair, the `ItemFog`, the
    `PickupFlash`, and `A_Warp`'s two `TF_USEACTORFOG` branches, which are ForkUnderA's own
    (uzdoom@30acb7200) and have no counterpart in the reference.
  - `cl_main.cpp`, `CLIENT_RestoreSpecialDoomThing`: one call, `RespawnBehindMirror( )`. A
    copy behind a mirror (`STFL_SNAPGHOSTHIDDEN`) is not made visible or touchable and does
    not run its state -- the record drives what is drawn. Only its sound and fog are made, at
    the ghost's position through `GhostPosition`, since the hidden copy has not moved with it.
  - A routed copy off its class's material or holding uniforms when its event would go takes
    a NetID and enters by snapshot instead, as the TID rule's do, and the props carry its look
    (`snap_CosDressRoutes`, netdressedcopy).
  - Upstream, not this unit: `cl_main.cpp`'s `TeleportThing` handler spawns a hard-coded
    `ATeleportFog`, ignoring the per-actor `TeleFogSourceType`/`TeleFogDestType` the server
    honours, so gate-off a mod's own fog class already shows wrong on every client. Under the
    gate this unit makes it right, because the class travels with the spawn.

- `sv_commands.cpp`, four property senders: `SetThingSize`, `SetThingSpriteOrientation`,
  `FuaSetActorMaterial` and `FuaSetActorUniform` ask `SuppressesLegacy` as the other 23
  per-actor senders do. All four are ForkUnderA's own, which is why the sweep of that file
  never reached them; a gated client cannot resolve the NetID and must not fall back to its
  mirror, so each arrival printed a warning and the property was lost anyway.
  - What a script changes travels in the snapshot instead, as `SNAPEV_PROPS`: scale at 1/256
    in two bytes an axis, roll as the top sixteen bits its own command sends, a material by
    name behind a length byte, and the uniform rows an actor holds -- a set mask and four
    floats a set slot, with no kind, since `ComputeSetInstanceUniform` folds the kind a script
    used into the values and whether a shader reads them as ints is the declaration's own.
  - Args travel there too (`SNAP_PROPS_ARGS`): a set mask and four bytes each arg off its class
    default, told on each enter and to each joiner at their live values, as legacy's joiner rule
    sends a nonzero one, so a client script reads a map thing's args (`netacsfields`). A change
    after that is re-sent only where legacy sent `SetThingArguments` (`SuppressesLegacyArgs`
    marks the id), never for an actor rewriting its own, as Hexen's bats do (`netmirrorworld`
    part M).
  - A stencil colour and a gravity travel there too, each off its class as legacy's joiner sends
    them: three RGB bytes, and a signed 8.8, so a gravity of 0.3 arrives as 0.297. Neither is read
    by the ballistic law, which keeps the class's gravity and `NOGRAVITY` (`LawGravity`).
  - An exact alpha travels behind a second flags byte (`SNAP_PROPS_MORE`, `SNAP_PROPS2_ALPHA`) in
    sixteen bits, only where `SetThingProperty`'s `APROP_Alpha` to everyone is suppressed
    (`SuppressesLegacyAlpha` marks the id), and is drawn while the render word's 63rd is the one it
    rounds to. Below level 3 legacy still sends it to the hidden copy and the mirror draws 63rds.
    A stealth actor's flash is the render word's alone at level 3, where `FlashStealthMonster` is
    suppressed, and is checked end to end by `netstealthflash`: a script hurts one, and each
    client's mirror reads invisible, then flashed, then faded back within two seconds.
    `A_FadeIn`, `A_FadeOut` and `A_FadeTo` send through `zx::netreplication::SendFadedAlpha`,
    which forgets the mark, since a fade's every tic is the render word's.
  - `A_CopySpriteFrame`'s sprite travels in the second byte too, with its frame and the qstate it
    was copied in, so a mirror draws it only in that state: `SetThingSpriteFrame` marks the id at
    any level (`SuppressesLegacySprite`), since a mirror takes its sprite from its state, and is
    suppressed at level 3. The capture lets it go when the entity leaves the state. `GhostFrame`
    draws it before `fua_csnap_recmirror` reads what the mirror draws, so a recording holds it.
  - A player's picture travels the same way, with `SNAP_STATE_KEPT` for its state, where the player's
    state only keeps the picture it finds (`"----"`, `"####"`, a `#` frame; `StateKeeps`): MM8BDM's
    pain sets its picture in a zero-tic state and holds it in shared `"----"` ones, which no record
    could show. It is kept told past those states, so the next hit in the same pose sends nothing. A
    mirror draws it while the record's state and its own both keep theirs (`netplayerlook`).
  - So do `A_SpriteOffset`'s offset as two floats, `A_SetViewAngle`, `Pitch` and `Roll`'s view
    angles, and `A_SetSpriteAngle` and `A_SetSpriteRotation`'s angles, each off its class as
    legacy's joiner sends them. The angles go in signed 1/64ths of a degree, 16 bits each, which
    keep a whole degree exact; the BAM's top 16 bits would draw 30 as 30.001. A child that sets
    them through `AAPTR_MASTER` reaches the mirror this way, a pointer no client holds
    (`decorateuzdoom`'s `ZxLiveViewMaster` and `ZxLiveSpriteMaster`).
  - With these the body came to 252 of the 255 a length byte counts; v39's wide length
    (`SNAP_EVLEN_WIDE`) has since lifted that limit, so a further field needs no widening.
  - Only what the entity holds away from its class travels: a flag left out means the class
    default, which a mirror spawned from that class already has. A class's material is the one
    its DECORATE `fua_Material` names, resolved as `InitActor` resolves it, on both ends: the
    class defaults hold only the name, so comparing their `fua_material`, always 0, told every
    actor of a material class its own material and never told one a script had cleared. The
    server keeps one slot an
    entity in a table of 256, swept against the capture pass, with a generation from a single
    counter -- never from the slot, or a slot freed and taken by another entity could reuse a
    number a client had already been sent. Each client holds two bytes a slot, sent and
    believed, so the channel costs a kilobyte a client; a lost datagram reverts the generation.
  - The client keeps each set by NetID rather than applying and forgetting it, because the
    clients that need it never saw the change: a joiner and a re-enter. A mirror is built with
    what is known, and a set goes when its entity leaves or the map changes, since an id is
    handed out again. A set replaces the mirror's own uniform values whole: they are let go
    before its rows are applied, so a slot the set leaves out is the material's default, as on
    a server that moved the actor off its material and back.
  - Radius and height are deliberately not carried: a mirror is `MF5_NOINTERACTION`, so its
    size changes nothing it draws or collides with, and the server owns every real collision.
  - A material or a uniform only ACS sets, so the codec is covered by `format_test`'s cases and
    by `fua_snap_selftest`'s `entity properties` block, which puts a whole event through
    `ApplyDelta` as a datagram carries it, and the path end to end by `netactorprops`, whose
    scripts fuactl assembles: a uniform set and then dropped, with a roll, a class material
    cleared, and an exact alpha alone, a set with nothing in its first flags byte, which a
    capture reading that byte alone would never tell.
- `info.h`, `FState::CallAction`: `g_pSnapActionSelf` saved, set to `self` and restored around
  the action call, so a cosmetic spawned inside an action knows what spawned it. Two stores and
  no call, this being the hottest path in the engine, and the pointer is read only by the
  cosmetic route, which tests the gate, so a gate-off server writes a pointer nothing reads.
- `dthinker.cpp`, `DThinker::TickThinkers`: `g_pSnapTickSelf` set to each thinker before it
  runs and cleared after it, so a spawn from `PostBeginPlay` or `Tick` has a spawner while ACS
  and level code outside a thinker's turn have none. Read on the same terms as the pointer
  above.
- `a_fastprojectile.cpp`, `AFastProjectile::Tick`: `FastProjectileEffect` in place of the
  `Effect` call, which notes the projectile around it, so the cosmetic route knows a spawn there
  is its trail. `EmulateQuietFastStep` (features/swept-missiles) calls it the same way for the
  quiet steps the sweep skips, which in open space are most of them.
- `p_mobj.cpp`, `AActor::SetState`: `NoteDetour` while `g_bSnapDetourWatch` is up, a level-3
  server's zero-tic detour from outside the actor's tick, such as `Thing_Activate` through a
  switchable's Active back to its loop, which no record shows and no legacy command tells. The
  per-client pass sends it as `SNAPEV_DETOUR`, beside a branch too, and the mirror goes through the
  same `SetState` on the tic its server copy ran it, its spawners alone and each once for that tic
  (`ghost_RunDetour`, `netdetour`).
- `thingdef/thingdef_codeptr.cpp`, `DoJump`: `MirrorTakesJump`, so a mirror's range check never jumps
  to a chain that ends, and holds its frame instead.
- `p_mobj.cpp`, `AActor::Tick`: `MakesSmokeTrails` before the rocket and grenade smoke, which a
  server skips.
- `p_spec.cpp`, `P_SpawnSpecials`: `sector->SavedTimedDoor` beside each of the two timed-door
  spawner calls, and `g_game.cpp`, `GAME_ResetMap`: the loop that spawns them again after the
  plane writes. `SavedSpecial` cannot hold these two, the spawner zeroing `special` as it
  builds the door, so a reset left the sector with no door at all; the loop restores what the
  map's own setup built, gate or no gate, and a gated client builds none of them and takes
  them by record.
- `p_mobj.cpp`, `P_TakeReservedNetID`: a server hands a player's reserved id to the player's
  new body, moving whatever held it to a new id the clients are told of (`SetThingNetID`), and
  what its captures noted of it with it (`MoveEntryNote`), or each client would run a body's
  Death again at its player's respawn (netdeathonce).
  `P_SpawnPlayer` calls it for each spawn. `g_shared/a_morph.cpp` calls it for a morph's body,
  and for the restored body on the way back, before the morph's body is destroyed. Without it,
  a morphed player's id stayed with the hidden body the morph left behind, and every snapshot
  client named that body the player.
- `ghostactor.cpp`, `GhostFrame`: a mirror takes its class from the legacy actor holding its id
  when there is one (`ghost_MirrorClassId`), and is made again when that class changes
  (`ComputeRemakesMirror`). An entity's class rides only on its enter, so a mirror kept the
  class it was made with when a new body took a present id. Its states then decoded against
  the wrong class. Tested by `fuactl scenarios morphskin`, morphing and unmorphing a player.
- `p_things.cpp`, `P_RemoveThing`: `MirrorRemovedByScript( actor )` in place of the flag test
  that refused every mirror. It still refuses every mirror, but a client script's removal of a
  standing one, or of the legacy copy in front of one, drops it and hides its id (ghostactor.md,
  "The mirror").

## The decode check, and its constant

`fua_snap_selftest`'s `decode check` block walks a payload fixed in this source through
`ApplyDelta`, the game's own decode path, and hashes the poses it leaves: every present ghost in
id order, by the fields a record decides. The arrival stamps (wall-clock) and `spriteframe` (never
on the wire) are left out. The frame is wide on every axis at a nonzero origin, with positions
past 32,767 units and velocities at both signs, since a narrow frame at origin 0 never reaches
`PosAbs` or `OriginFixed`.

Correctness is anchored by the reference dumps, which the port reproduces byte for byte against
the committed tag. This check answers whether a given binary decodes as the others do. Its
constant cannot be independent of the engine without duplicating the decode, so it is pinned only
once the platforms agree: the block prints `decode hash <16 hex digits>` on every run, and CI
prints it from each native build (`_build.yml`). All three agreed at `e56e24e793833a3e`, which
`SNAP_DECODE_HASH` now holds: Linux's dedicated server, macOS on arm64 and Windows, one figure
across two architectures, so a build whose hash differs is broken. The browser build reads the
same figure, checked in the page mid-game by `tools/web/check.mjs`, which the Linux web job runs
(`docs/web-port-snapshot.md`, section 5). A change to what a record decodes to changes the hash,
and the constant with it.

## The anchor comparison, and its fixture

The decode check answers for the decode. What a client *draws* from a decoded stream is the
replay harness's question, and step 3's last check is that `fua_csnap_analyze <file> anchor`
reports over a fixed recording what the source tree's own build reports: a difference there is
the interpolation arithmetic differing, and is where a `fixed_t` -> `zx::Fixed` raw-value mistake
would show.

- The recording is `ref.csnap`, from the folder `ZX_SNAP_REFDIR` names (below).
- The fixture is `testdata/ref.csnap.anchor-tag.txt`, the report at the `snap-ref-premerge` tag,
  which the file names inside itself.
- `tools/snapshot/snap_anchor_compare.py <logfile>` compares a fresh report with it: the
  segment block, and the summary's deltas, frames, resets and decode errors.
  `tools/snapshot/snap_anchor_compare_test.py` holds its rules and runs in CI (`_test.yml`).
- Not compared, and printed as skipped: the glide tripwire block with its per-class rows, the
  worst-class line, the worst step's class name, the drawn-state line, the unresolved-class
  warning -- all of them the class table's (below) -- and the header line, which names the file as
  it was passed.
- Both sides run with no level loaded, as the fixture was taken. A report with no segment block or
  no summary line fails: an empty comparison must not read as agreement.
- Measured at 23a903fc, three ways -- without the recording's files and with them loaded in order
  -- every compared figure is identical to the tag's.
- `ref-wide.csnap` has no tag fixture and cannot have one: the tag's positions are 16.16 and wrap
  past 32,767 units, so it reports worst snaps of 34-46k units there where the port reports 4-18M.
  Wide decoding is covered by the dump test instead (`refdump_test.cpp`), and a pin of the port's
  own wide report would be a separate fixture, labelled as the port's.

## Where the module writes

Five files, all in one folder: `M_GetFuaUserPath()/net-snapshot`, made on demand. They are the
server's presence log (`snappresence-sv.txt`), the client's (`snappresence-cl<n>.txt`), a
`.zsnap` fixture from `fua_snap_record`, a `.csnap` recording from `fua_csnap_record`, and the
CSV `fua_csnap_analyze` writes. Before this they went to the working directory, which is
wherever the process was started -- a server's recordings landed beside whatever launched it,
and two runs from different directories left their files apart.

The fork's own per-user folder, not the clips folder `features/replay` uses: that one is the
platform's video folder, which is right for a video clip and wrong for a recording or a log.
Moving these to the clips folder instead is a one-line change of the base in `SnapFilePath`.

A command that writes takes a **name**, never a path: `SnapFileNameBad` refuses an argument
with a separator in it or a Windows device's name, and `SnapFilePath` puts the file in the
folder. The readers --
`fua_snap_verify` and `fua_csnap_analyze` -- resolve a bare name through `SnapFileFind`, which
takes the folder's copy when there is one and the name as given otherwise, so a recording made
before the move still opens; `fua_snap_verify` still refuses a path, as it always has, and
`fua_csnap_analyze` still opens one. The three commands that write print the full path, since a
script reading them afterwards needs it.

## The reference recordings

Three recordings made on the source tree at its `snap-ref-premerge` tag pin what the format layer
decodes to, byte for byte, through the dumper that wrote their shipped dumps. That dumper is
`snap_dump`'s own body, shared from `tests/snapdump/`: `refdump_test.cpp` holds the three
references to their digests through it, and the `snap_dump` target is a command line over the same
call, so a dump taken by hand is the dump the test takes.

`testdata/ref-wide.csnap` is committed, at 67 KB, and so is checked on every build: it is the only
reference carrying wide frames and non-zero origins, where 48.16 is likeliest to go wrong. The two
large recordings, `ref.zsnap` and `ref.csnap`, are 61 MB with their dumps and stay out of the repo;
set `ZX_SNAP_REFDIR` to the folder holding them and their `.dump.txt` files to run those two:

```
ZX_SNAP_REFDIR=/path/to/references ctest --test-dir build-tests -R SnapshotRefDump
```

Unset, those two report that they did not run, and say that a skip is not a pass. Set but wrong,
they fail: each recording's own SHA-256 is checked before it is decoded, so a damaged or mistaken
file fails as the wrong file rather than as a decode difference. A mismatching dump is written into
the build folder and the first differing line is named.

What a recording cannot carry is which actor each class id meant: the ids are the recording
build's, and a replay resolves them against its own table, so this engine's own actors shift the
indices -- `ref.csnap`'s id 2057 is `PyroFireSpawner` on the tag and `WatcherGibbedGenerator`
here, which says nothing about how either drew it. The dumps do not depend on that, and the
anchor comparison leaves out the lines that do (above). Carrying a class-name table in the
`.csnap` and `.zsnap` headers would settle it for any build, and is queued for Phase 7 beside the
map marker, both being format changes.

## The dumper

`snap_dump <recording> [out.txt]` writes any `.zsnap` or `.csnap` as text, telling the container
from the file's own magic. It is the tool that made the shipped reference dumps, and it is how a
new reference dump is made after a deliberate format change, or a recording read when a later
layer goes wrong. Its body is `tests/snapdump/snapdump.cpp`, which the reference test calls too;
the standalone `formattest` tree it came from is not ported, since step 1 replaced all three of
its jobs inside this build. Unlike the fuzzer it needs no sanitizer, so it builds everywhere,
MSVC included.

What it does with a recording it cannot read is pinned by `tests/snapdump/snapdump_test.cpp`: a
file that is no container, one shorter than the magic, one whose cvar block is cut, a recording
that stops mid-record, and a payload whose id gap cannot be read. Each is held to the exact
line the dumper writes, since those refusals are part of what decoding byte for byte means.

Its exit status is its answer rather than a mapping beside it: `0` the recording read whole with no
error, `1` the bytes could not be got at all or the arguments were wrong, `2` the bytes were
read and are wrong — no container this build knows, a header that would not open, or a record
that did not decode, with the dump written so far naming which. `SnapDumpWrite` returns those
three values and `main` returns what it was handed, so the status cannot drift from the
result; one CTest case runs the tool for each of the three.

## The fuzzer

`snap_fuzz` lives at `tests/snapfuzz/fuzz.cpp` rather than here: a non-engine program with its own
`main`, whose sanitizers are build flags that must not reach the rest of the test binary. It is
built behind `ZANDROX_SNAP_FUZZ` on every toolchain, MSVC included, with
`ZANDROX_SNAP_FUZZ_LIBFUZZER` for the libFuzzer mode. CTest runs the wide-reference mode and its
compare everywhere, and the 20,000-input seeded run off MSVC, where a temp file an input through a
virus scanner takes 83 s against 1.4 s sanitized. The long runs on both widths are a gate someone
runs by hand.

`--wide-reference` writes a fresh wide reference and reads it back, and
`snap_fuzz_wide_reference_matches` holds those bytes to the committed `ref-wide.csnap`, so the
generator and the shipped file cannot drift apart. Reshipping it is a deliberate act: the two
digests in `refdump_test.cpp` move with it.

## Dev tools

`fua_snap_debug_jumplog` (dev mode, off by default) prints a `[jumpdraw]` line, with the game tic
it ran on, for each draw a mirror must make as the server did. A scenario sets it with the server's
cheats on, and nettracersmoke, netmirroronce, netmirrorworld (part K) and netmirroruservar save its
lines under `FUA_JUMPLOG=1`, a file a machine, each named on the result line.

- **Synced draws**, on both ends: each `A_Jump` draw (`JumpDrawScope`) with its net id, tic, call
  number and pick. netjumpdraw turns the log on at level 3 and judges each mirror's picks by them,
  in four lanes: a plain `A_Jump`, a `random()` chance, a block's returned jump and a class that
  spawns nothing, each mirror drawing for all.
- **Tracer gates**, `tracer`, on both ends: each `A_Tracer` gate (`TracerTic`: the server's, a
  mirror's or the level clock) with the id, tic and whether it smokes; nettracersmoke sums them by
  tracer.
- **A mirror's steps**, on a client: each record's verdict on its ring (`verdict`: state, age and
  newest server tic), each run-once decision (`once state`: state, draw tic and whether it runs)
  and each spawn replay's tics (`spawn replay`); nettracersmoke orders them with the gates.
- **Looks**, on a client: a looks tic that doesn't step on by the client tics since (`looks tic`:
  the tic it came from, those tics, and the clock model's tic and spread), and the model's trust as
  it changes (`looks model trusted`); netinterplooks' snap3jitter config turns the log on for them.
- **User variables**, on a mirror whose user words props carry: a `user write` line for each write
  (state, tic and where the tic came from, the told tic, clock and newest, and whether it ran), a
  `user set` line as a set is kept, held and applied (its tic, the clock and the words), and a
  `user record` line for each record's set (the setter frames it passes, which only a behind
  verdict runs); the server prints `user set read` as a pump reads a set's words.
  netmirroruservar saves them beside its `[snap] mirror user writes` line.
