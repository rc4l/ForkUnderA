# ended: an actor's end, told by a last record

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
event. It is resent as any record is, its ages told anew, till every such client has acknowledged it
(`RecordTold`) and 4 captures more (`SNAP_END_LINGER`), or after 35 in all (`SNAP_END_HOLD`,
`ComputeEndDrops`). Then its id leaves like any other, and stays taken until it has
(`ReleaseNetID`). A map change or reset drops them all.

The report's `ended actors` line counts those kept, those dropped with a client untold, and the most
at once.

**Limits.** A property a script changed that hadn't reached a client yet is at its class's default
on the mirror. A Death that jumps in its first tic runs from its last jump on. An effect in the last
zero-tic states of a Death that lasted, past what captures showed, isn't told.

## On a mirror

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

## Tests

- `computation/ended_compute_test.cpp`: a Death run once an occupant and not in flight, and when its
  mirror is hidden; what is kept, for how long, and a flight's spawn age.
- `format_test.cpp`: which records are an end.
- `tools/fuactl/scenarios/unlaggedmissile.mjs`: missiles destroyed as they hit, near and far, also
  with datagrams lost.
- `tools/fuactl/scenarios/netseeddeath.mjs`: a monster and a decoration, killed on their spawn tic
  and after, and past `fua_snap_cull_dist` from every viewer.
- `tools/fuactl/scenarios/netgonewalk.mjs`: a player walks through where a barrel stood while its
  record is still held for a slow client.
