# ended: an actor's end, told by a last record, and the way a Death went

Covers: src/zandronum/src/features/net-snapshot/computation/ended_compute.h, src/zandronum/src/features/net-snapshot/computation/ended_compute.cpp, src/zandronum/src/features/net-snapshot/computation/ended_compute_test.cpp

A server destroys an actor whose Death is all zero-tic states and then `Stop` in the tic it dies, so
no capture ever holds it dying. At level 3 its mirror then left with its Death unrun, and the
client-side effects of it, which a server leaves to each client, were lost.

An **end** is a last record that tells of such an actor. It is any other record, marked by misc
bit 12 with neither missile bit (`RecordEnds`, `EndMisc` in [format.md](format.md)): a missile in
flight, the only actor that burrows, always has one of those. Its state is where the Death began, or
unknown (`SNAP_STATE_UNKNOWN`) for an actor with no Death to run.

## On the server

`AActor::Destroy`, and `HideOrDestroyIfSafe` where the map resets, ask `KeepEnded`
([capture.md](capture.md)), which keeps a last record only where a client would miss something
(`ComputeEndKept`):
- a flight through its shooter's lag ([missilerun.md](missilerun.md)) that no capture carried; or
- a Death begun in the same tic and over (`NoteDeath`), with an action that makes something on a
  client alone: a mark, a client script, or a spawn that is client-side (`snap_ClientMakes`); or
- last frames a client can't work out, or would take to have run (below).

Anything else leaves as before. The record is taken as the actor goes, with no pointer to it kept,
and is at rest where it ended, a flight's spawn age held to one a client draws
(`ComputeEndSpawnAge`). An actor a script removed, or that met a sky or a horizon line, tells
its flight and no Death, as does one with no Death state.

`NoteDeath` first notes an actor that has none yet: one a server's first map placed, at rest since
before the first capture, as states are noted only as they are entered from then on.

`snap_CaptureEnds` puts the kept ones after each sweep's actors. One goes to every client in the map
at its first capture, however far, as an enter, a missile and a terminal record always do. For one
that joins later (`ForgetEnds`) it is out of the world, so `BuildDelta` sends them neither it nor an
event. It goes out on its first, fourth and seventh captures without a loss waited for, as a death
event does (`ComputeEndCopies`), its ages told anew, and again at once as any of those is proven
lost, whatever of it is still in flight (`endAgain` in [clienttrack.md](clienttrack.md)): copies on
their way would otherwise hide the loss from the diff, till each of them was lost too. A
client that has acknowledged it (`RecordTold`) is sent no more of it, and it is kept till they all
have and 4 captures more (`SNAP_END_LINGER`), or after 105 in all (`SNAP_END_HOLD`,
`ComputeEndDrops`), three seconds, as a link cut for one or so still has to hear of it. Then its id
leaves like any other, and stays taken until it has (`ReleaseNetID`). A map change or reset drops
them all.

The report's `ended actors` line counts those kept, those dropped with a client untold, and the most
at once. The lanes that lose datagrams print it: a Death missing on a client with none dropped
untold is one the client was told of.

**Limits.** After a cut of over about three seconds such a Death never plays
([design.md](design.md), Appendix B12). A property a script changed that hadn't reached a client yet
is at its class's default on the mirror. A lasting Death's way past `SNAP_DEATH_WALK` (256) states, past 16
bits of turns or by a jump its state doesn't name isn't told, nor one before a jump in a later tic
of it, and the mirror works out what it can of those. Where a mirror's own range or sight check goes
another way than the server's, it draws the rest of that branch for itself.

## The way a Death went

A Death may jump, and what it left before the jump is as much its own. So the record names the state
its Death began in, and tells which way each jump on the way went. `NoteStateEntry` keeps the states
a Death goes through in the tic it began (at most `SNAP_DEATH_WALK`), and `KeepEnded` turns them
into a number (`ComputeEndTurns`, from `ComputeTurnsStart`): each state that names others
(`StateJumpTargets`) is a digit, 0 for going on to the next state, else which of those it went to, in a
base of one more than it names.
The first is the lowest, so the ones after the last jump taken cost nothing (`ComputeTurnsAdd`).
Whether a client makes anything of the Death is asked of every state on the way, not of the last
branch.

Every jump is told, `A_Jump`'s too, though its draw is synced: a mirror's calls are numbered from
the Death on, and the server's from the tic's start, so an actor that drew earlier in the tic, or a
frame a mirror can't run, would put the two out of step.

A range or sight check is told too, though each mirror makes its own (`MirrorsOwnJump`), as who is
near or in sight is a matter of its own view. If it goes the way the server's did
(`ComputeTurnTo`), the turns carry on. If not, the mirror is on a branch the server never ran, so
it drops the turns left and draws for itself from there. So both ends count the same jumps in
every frame, and no turn is read on another branch.

The number goes where a dying actor's record tells its chain head, which an end has no use for
(`headQState`, sent for a `headAge` past 0), so the wire is as it was. Where the way can't be told,
as it is longer, needs more than the 16 bits, or a jump went to a state it doesn't name, a computed
one, the record starts at the Death's last branch and tells no turns.

`ghost_RunEnd` takes them off in turn (`GhostEndTurns`, `ComputeTurnsTake`): after each state's
action `AActor::SetState` asks `MirrorTakesTurn`, which enters the state the turn names, and a jump
the mirror's own action would make there is refused (`MirrorTakesJump`).

### A Death that lasts

Its records name the last branch it took, from which a mirror runs. What stood ahead of that
branch's jump, as where a mod's Deaths share one explosion routine that jumps back, would be lost,
so its records tell the way there too, where it had a client effect on it.

- **On the server.** `NoteStateEntry` keeps the states as above, those of the first tic counted
  apart. Before a capture's sweep, or as a later tic's first Death takes their place,
  `snap_SettleDeathPaths` asks `ComputeWayTold`: whether a jump was taken, each can be told
  (`ComputePathTurns`, an end's rule too), and a state ahead of the last one taken makes something
  on a client alone (`snap_ClientMakes`). Then the actor's head (`headQState`) is where its Death
  began, a decoration's too, `SNAP_HEAD_WAY` is set in its age and the turns follow (`wayTurns`), in
  its records and its branch event (`SNAPEV_BRANCHWAY`), 2 bytes over a head. Any other Death's
  bytes are as they were. A branch in a later tic is told in its place, as before.
- **No detour with it.** A Death from outside its actor's tick is a detour too
  ([capture.md](capture.md)), which walks its chain by the mirror's own jumps, so one whose way is
  told sends none.
- **On a mirror.** `ComputeWayWalk` takes the turns off from the head, to the states on the way and
  the first of the last branch, which stands for the head from there on (`ms_WireHead`), and
  no entry's default chain does. The record's set first runs each state on the way, its action alone on
  the tic the Death began (`ms_RunWay`), taking the turns among them from the angle that leads to the
  wire's (`ms_RunPath`), then the last branch as before, with no jump of the
  mirror's own until it rests, as the server took none.
- **Once.** A way runs once for the tic its Death began (`ComputeWayRuns`), so an actor raised and
  killed again runs its new one, and never with a seed: one who joins later sees no old corpse's or
  crater's effects. A state entered twice in the tic runs once, as on any step.

A range or sight check on the way goes as the server's did, since the state the Death rests in does.

## The last frames of one that lasted

A Death or a Spawn may last, and end in zero-tic states and then `Stop`. The server runs those and
destroys the actor in one tic, so again no capture holds it in them, and each client's mirror stops
in the last timed state, as its own `Stop` would destroy it (`ComputeDeadEnds`: frames that a speed or
their fractions fit in what is left of the tic are instant here too, and however many they are).

**With no jump in them** the client needs no telling. `ms_RunLast` in [ghostactor.md](ghostactor.md)
runs what the mirror's walk had left, as its plain leave comes. Each state runs once, on the tic it
was due and where the actor was on it, so a leave that was late or held changes neither. The tic
comes from the last record where that told of the state the mirror is in, as a stay `A_SetTics` set
may have come once the walk was past it, and else from the walk; both leave out the tics a freezer
held. The walk's is held against what came of the frames since (`ComputeLastOver`, `GhostLastOver`).
The server tells of a stay a script stretched only as a client's walk would be past it, so the frame
after the walk's end would have told either that or the leave, and neither came. If every frame
since came whole, the actor stayed on until the leave that came. If one is in doubt it may have had
either, and the server sends either again only once an ack shows the loss (`ComputeAckSettled`): a
leave that comes sooner than that is the first, so the stay was stretched, and one that comes later
was sent again, as a stay would have been, so the actor left on the tic in doubt. A death's copies
hold its leave, so one within their deadline says nothing. A stay a constant `A_SetTics` on the
frame sets is known without a record, so the walk takes it from the frame itself (`StateSetsStay`).
A mirror an end was told of has run it (`ComputeEndRuns`) and runs nothing more.

A record read before the same frame as its leave is taken first, with the way it tells
(`ms_TakeLeftRecord`), or the walk would stop at the first jump on it. It ages only to the last tic
its actor was there on (`ReadLeftFor`, `ComputeLeftAge`), and a mirror whose last record tells no
other state walks on to that tic, by the draws of each (`ComputeWayOn` for the way to a record), but
is set as a visit would set it where an event tells its own state entered again. Else one slow client
would miss a loop's last effects and the next make more of them than the server (netlastdraws). A
jump in the last frames that a timed frame follows is told by that frame's record, which finds the
way from where the mirror stopped (`ms_RunJumpPath`), on the tic it stopped.

A jump not taken sends no record, as a mirror draws it itself. So the walk goes on through an
`A_Jump` by its synced draw for the tic (`LastWay`, `JumpDrawTells`), and only a jump with no such
draw stops it. A frame whose jump is taken is left on the tic it was entered, whatever its stay, as in
`SetState`. The server walks the same way to tell of one removed near its `Stop`, below.

**With a jump in them**, or where a script's branch led into them, the server tells the way they
went by a last record, as of a Death over in its tic: `NoteStateEntry` keeps the states an actor
enters from the first of the tic, where `ComputeLastFound` says that they can reach a `Stop`, that
a client makes something of them, and that there is such a jump (`ComputeLastNoted`), a timed
frame's own among them, as it is taken on entry. What it finds is kept by class and state, so an
actor in any other state costs a lookup at most, a timed state being asked only where it names
another. A mirror that stood in the state before runs them as old as they are, where a Death it only
now sees begin is as new as the run.

**With a timed frame after the jump** and then the `Stop`, the actor lasts past the tic, and the way
is told by its records, but only where the jump was taken: one not taken sends none, as a mirror
goes on past it by itself. A client that got to no frame between the jump and the leave has no way
to know, unless it can draw the jump (above). So where one it can't draw, an `A_JumpIf`'s or a `{ }`
block's, may lead to a `Stop` within 35 tics (`ComputeWayEnds`), `NoteStateEntry` begins a way there
(`ComputeWayNoted`, `SnapWay`) that takes each state the actor enters from then on
(`ComputeWayEnter`). An actor that runs out tells the whole way in a last record:
- **From how far back** (`ComputeWayKept`): from any tic in the last 35 (`SNAP_WAY_MOST`) that some
  client may not have heard of, its datagram in flight or lost (`TicsInDoubt`, asked once a tic),
  and from any in the last 4 (`SNAP_WAY_LEAST`) whatever was acknowledged, as an ack says a datagram
  came and not that the mirror was visited on its tic. A client that stalls stops at its last ack,
  sent as its tic starts and before its mirrors run, so what its newest acks brought counts as in
  doubt too, with the 4 tics up to it, however long ago they came (`ComputeAckUnwalked`). From the
  first such tic whose way can be told (`ComputeWayFrom`): with turns, each stay as long as the
  state's own tics, so a mirror dates it alike, no check a mirror makes for itself, and no state
  further back than the 16 a mirror remembers, unless it came again (`ComputeWayDated`).
- **On a mirror** `ghost_RunEnd` goes the way, each frame dated by the stays before it, and asks of
  each whether it ran it on that tic (`ms_RunsOnce`). So one that was there runs only what it lacks,
  and one that went on past a jump that was taken still makes the right branch's effects, beside the
  wrong one's. One that drew the jump itself, as in a block, keeps the frames it ran past it too
  (`ms_PushChain`).
- **How far on it ended** it tells too where the way began in an earlier tic (`ComputeEndSpan`, 2
  bytes in `wayTurns` under `SNAP_HEAD_WAY`, `GhostEndSpan`, `ComputeSpanTics`), as its place is that
  tic's: dated where the way began, each effect of one that moved would stand where it ended. One
  whose last tic is told frame by frame stood where its last record had it until then, as after a
  teleport. A missile's own flight leads it there (`ComputeLead` in [entities.md](entities.md)),
  unless the span says it ended dead (`SNAP_END_DIED`).
- **Its state always goes** in its first record (`EndOwes` in [format.md](format.md)), as the way goes
  with it and may begin in one a client was told already, a timed frame that goes round.
- **A branch event** of the jump may come after the last record, sent again or late, and changes
  nothing of it, or the mirror would go on from the branch.
- **It costs** a last record for each actor that ends so soon after such a jump, and nothing else.

**A removed actor** leaves the same way as one that ran out. A client tells the two apart by the tic
its frames were due (`ComputeLastRuns`): not yet due, it was removed. But a leave can come late,
after a lost datagram or behind a death's copies, and a stay a script cut short may have been told
in the datagram lost. So a client also takes one that was due up to 12 tics later
(`SNAP_LAST_EARLY`) for one that ran out, dated by the leave (`ComputeLastTic`), and the server
tells of each one removed with 35 tics or fewer to go (`SNAP_LAST_WITHIN`, `ComputeLastLeft`, each
stay by `FrameWalk::Rests` as `SetState` would time it: a fast or slow monster's, a fraction of a tic
and a sped frame's, features/subtic), by a last record with nothing to run. It does so
only where a client would make something, by the draws of this tic or the last, as it may have had its
turn or not, for one that passed a jump on this tic, past which a client may go either way, and for
any that is held still, which a client can't tell from one let go on its last tic
(`snap_CutNearStop`). So one removed earlier, one that would rest or loop, and
one with no such effect cost nothing. An item is as likely picked up, which is a plain leave too, so
it is taken only once due.

**What neither shows as it was** the server tells effect by effect (`TellEnded` in
[capture.md](capture.md)), each at its own place and angle: what an actor made in the tic
something destroyed it, and the last frames of one that turned or was put elsewhere in them, as a
mirror has only its last record's angle and place (`ComputeLastMoved`: further off than that record's
velocity leads, as past a wall it turned back from), that left its chain by a way
`NoteStateEntry` didn't keep, as a jump to a computed state, or whose chain a client may not pass, as
one of more instant frames than it walks, or with a jump and no way kept (`SnapRanOps`,
`ComputeLastTold`). Such a one's last record has nothing
to run, so its mirror makes none of them itself; past a jump no client can draw it tells the way as
above up to its actor's last tic, whose frames alone go one by one (`SNAP_END_APART`). What a last record or a plain leave has the mirrors
make is left out of that list, each state as often as they run it (`ComputeEndStates`,
`ComputeEndTakes`, `snap_LeaveRuns`), as are the states of a flight's tics before its last
(`snap_LeaveFlight`), so nothing is made twice, but for an actor that its own last
frame removed, whose leave the mirrors run nothing of. A mirror's walk leaves what was told alone
(`ComputeMsPushTold`, or `ComputeMsMarkTold` for a state it had walked into already), its end does
not, and one state told twice, in one message or in the tic's next, is two laps of a loop.

**Limits.** An item picked up within a lost datagram of its `Stop` makes its last effects.
Past a jump no client can draw, a client that got to no frame before the leave makes none of the
last effects of an actor that a script removed, that rested a random time or one a script or
`A_SetTics` changed, or that made a range or sight check on the way.

## A Death that lasts, whose way isn't told

Where no way is told, its records tell the state it stands in and the head of its last branch, not
what it ran before the jump, and a mirror starts at that branch. So the mirror works the way out:
every way from the Death's start through instant frames and the states they name (`ComputeMsWays` in
[ghostactor.md](ghostactor.md)), less those that branched last to another head than the one told,
and less those an `A_Jump`'s synced draw rules out. The frames all that are left share are run on
the tic the server ran them, each alone (`ms_RunPath`), their jumps not followed, and the mirror is
then set where the record has it. One way gives all its effects. Two that nothing tells apart, as by
an `A_JumpIf` whose branches jump on to one label, give what both make.

It is asked in two places:
- **A detour** (`ms_DetourFrom`), which tells where a Death from outside the actor's tick began: a
  monster's or a barrel's. The way goes to the state a record or branch event told of the same tic
  (`GhostStateEntry`), or to the head, so an `A_JumpIf` the server took isn't walked past, and a
  chain that would end but for a jump isn't refused. With neither told, its `SetState` finds its own
  way.
- **A record's jump** into a Death (`ms_RunDeathPath`): a missile's, which dies on its own tic, one
  the client first sees dying, and a monster's or a barrel's whose detour was lost with its
  datagram. It begins at the Death the explosion told, else any of the class's (`ms_DeathEntries`),
  by a jump only for one told dead (`GhostDied`), which a barrel, never a corpse, isn't. A standing
  one's record reads as seeded, and is its Death told up to 35 tics after it began, or 4 for one the
  client only now sees that may have run before (`ComputeMsSeedDies`): it began before this client's
  first snapshot (`FirstGameTic`), an earlier mirror or another id was the same actor's, a player's own pawn or a
  watched one stood in its place, or its detour ran it
  (`ComputeMsBeganHere`).

**Limits.** Where the first record of the Death to come is of a state past the first timed one, the
branch runs from its head down its own chain, so frames an `A_JumpIf` passed along it still run.

## On a mirror

Its place is dated by when its state began, on which the actor came to stand there, and not by its
record's own tic (`ComputeEndTic`): a second copy then moves no date on, which would keep the mirror
in sight for it, and one that comes late has it there from its hit.

A mirror takes an end apart from every other record (`ghost_RunEnd` in
[ghostactor.md](ghostactor.md)):
- **First its way there.** One drawn on its way from its muzzle goes on to the hit, and one it
  already draws runs its own states up to the tic before the end.
- **Then its Death, once,** however late the record: `ComputeEndRuns` asks by the id's generation,
  so a mirror made again doesn't run it again. It runs from its head to its `Stop`, where the actor
  ended, timed states one after another, as the server has been through them all. What it spawns is
  as new as the run. `MirrorOutlivesEnd` keeps the mirror through the `Stop` that destroys an actor.
- **Then it is hidden** (`ComputeEndHides`), once the frame is drawn where the actor ended, till its
  leave.

From its end on it is neither solid nor shootable, corpse or not: a decoration's death sets no
corpse bit, and its mirror would otherwise stop a player there unseen while the record is held.

A mirror waits at its hit for the record (`ComputeThingHold`), counted from the first tic heard
after the lost one, so a cut's length is no part of the wait. For cuts up to 1.3 seconds at pings up
to 250 ms every Death comes and no missile flies on; past that a cut and the wait together outlast
the 64 tics a client keeps account of (`kSnapHeardTics`).

## Tests

- `computation/ended_compute_test.cpp`: which last frames are noted, which ways past a jump no
  client can draw, for how long, and from where one is told; how far off a `Stop` is and
  which leaves run them; a Death run once an occupant and not in flight, and when its
  mirror is hidden; what is kept, for how long, on which captures it goes out again, what its place
  is dated, and a flight's spawn age; a cut link's record come in time, by the ack and heard-tic
  units' own rules; a path's turns, there and back, and the paths that tell none; which lasting
  Deaths tell their way, the walk of it, and that it runs once.
- `format_test.cpp`: which records are an end, and a head that tells a way.
- `tools/fuactl/scenarios/unlaggedmissile.mjs`: missiles destroyed as they hit, near and far, also
  with datagrams lost, and with only the hit's own lost from a frame cut in several.
- `tools/fuactl/scenarios/netseeddeath.mjs`: a monster and a decoration, killed on their spawn tic
  and after, and past `fua_snap_cull_dist` from every viewer.
- `tools/fuactl/scenarios/netgoneturns.mjs`: Deaths that jump in their first tic, by a chance, a
  condition, to a quiet branch and to one of two, each client's markers against the server's way,
  and by a range check a client's own eye makes go another way, with a jump on each branch after it.
- `tools/fuactl/scenarios/netdeathway.mjs`: Deaths that last after a jump in their first tic, a
  missile's, a decoration's and a monster's: each client's markers against the server's way, once and
  in order, and none for one that joins later; also with each Death's first copy lost, whose later
  ones tell no angle.
- `tools/fuactl/scenarios/netgonewalk.mjs`: a player walks through where a barrel stood while its
  record is still held for a slow client.
- `tools/fuactl/scenarios/netlastframes.mjs`: the instant frames that end a Death or a Spawn that
  lasted, on five kinds of actor, with and without a jump, and none for one a script removed.
- `tools/fuactl/scenarios/netrestframes.mjs`: those before and round a frame of one tic, whose
  record often comes with the leave, by a jump a client can draw and by one it can't, in a block
  and on a timed frame too.
- `tools/fuactl/scenarios/netlastways.mjs`: last instant frames that move their actor, that are more
  than a client walks, that a script led to, and that go round more often than a record tells, a timed
  frame that goes round before them, and a missile's in flight.
- `tools/fuactl/scenarios/netfadeshot.mjs`: a player's missile that ends in the air by itself, with
  and without a ping the server flew it ahead for.
- `tools/fuactl/scenarios/netremakeframes.mjs`: those before a rest and a `Stop`, on clients whose
  mirrors are dropped and made again meanwhile or that freeze for 700 ms, none made twice, nor
  missed after a freeze by a client that made the actor's earlier one.
- `tools/fuactl/scenarios/netfirstrecordframes.mjs`: trails whose mirrors are made again long after
  their only record, each by the server's branch and on its tic.
- `tools/fuactl/scenarios/netlastcull.mjs`: three hundred removed at once near their `Stop`, whose
  effects no client makes, and the snapshot bytes that telling of them takes.
- `tools/fuactl/scenarios/netfirstframes.mjs`: the effects before a jump in the first tic of a Death
  that lasts, by a jump taken or not, to one of two, and by ways only its turns tell apart.
