# features/gc-pace

The garbage collector's pace. It ran a step after every thinker once the heap had grown by half, so a tic with
thousands of thinkers did most of a collection at once: the picture went on and the game stood still. Every
allocation counts as heap, a level's geometry with it, so on Ar Luminae (1 GB) half was 480 MB of dead blood, puffs
and missiles between collections.

- A collection starts once the heap has grown by half or by 64 MB, whichever is less (`ComputeThreshold`).
- Each tic does one step of it after the thinkers, a seventieth of the last collection's work (`ComputeTicWork`),
  more once it runs late.

UZDoom took its collector out of the thinker loop for the same stutter
([gzdoom@31549997b4](https://github.com/ZDoom/gzdoom/commit/31549997b4d7898c1c24257bef2c781024eb46f2)) and sizes its
steps by the allocation rate.

The counters `gc/tic_work` and `gc/tic` are the work a tic did and its time. Scenario `gcpace`.

## In-engine hooks

- `dobjgc.cpp`: `SetThreshold`, and `StepTic`, which keeps what a collection cost for the next. `DSectorMarker` counts
  the pointers it reads as its work, so the tics are as long as each other, and starts over with each collection.
- `dthinker.cpp` `DThinker::RunThinkers`: `GC::StepTic` once the thinkers have ticked, in place of a `CheckGC` after each.
