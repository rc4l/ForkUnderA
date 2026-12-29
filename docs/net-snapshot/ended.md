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
  client alone: a mark, a client script, or a spawn that is client-side (`snap_ClientMakes`).

Anything else leaves as before. The record is taken as the actor goes, with no pointer to it kept,
and is at rest where it ended, a flight's spawn age held to one a client draws
(`ComputeEndSpawnAge`). An actor a script removed, or that met a sky or a horizon line, tells
its flight and no Death, as does one with no Death state.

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
is at its class's default on the mirror. An effect in the last zero-tic states of a Death that
lasted, past what captures showed, isn't told, nor one before a jump in a later tic of it. A lasting
Death's way past `SNAP_DEATH_WALK` (256) states, past 16 bits of turns or by a jump its state
doesn't name is told by its last branch alone, as before. Where a mirror's own range or sight check
goes another way than the server's, it draws the rest of that branch for itself.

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
  the tic the Death began (`ms_RunWay`), then the last branch as before, with no jump of the
  mirror's own until it rests, as the server took none.
- **Once.** A way runs once for the tic its Death began (`ComputeWayRuns`), so an actor raised and
  killed again runs its new one, and never with a seed: one who joins later sees no old corpse's or
  crater's effects. A state entered twice in the tic runs once, as on any step.

A range or sight check on the way goes as the server's did, since the state the Death rests in does.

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

- `computation/ended_compute_test.cpp`: a Death run once an occupant and not in flight, and when its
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
  in order, and none for one that joins later.
- `tools/fuactl/scenarios/netgonewalk.mjs`: a player walks through where a barrel stood while its
  record is still held for a slow client.
