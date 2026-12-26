# ended: an actor's end, told by a last record

Covers: src/zandronum/src/features/net-snapshot/computation/ended_compute.h, src/zandronum/src/features/net-snapshot/computation/ended_compute.cpp, src/zandronum/src/features/net-snapshot/computation/ended_compute_test.cpp

A server destroys an actor whose Death is all zero-tic states and then `Stop` in the tic it dies, so
no capture ever holds it dying. At level 3 its mirror then left with its Death unrun, and the
client-side effects of it, which a server leaves to each client, were lost.

An **end** is a last record that tells of such an actor. It is any other record, marked by misc
bit 12 with neither missile bit (`RecordEnds`, `EndMisc` in [format.md](format.md)): a missile in
flight, the only actor that burrows, always has one of those. Its state is where the Death began, or
unknown (`SNAP_STATE_UNKNOWN`) for an actor with no Death to run.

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

## Tests

- `computation/ended_compute_test.cpp`: a Death run once an occupant and not in flight, and when its
  mirror is hidden.
- `format_test.cpp`: which records are an end.
