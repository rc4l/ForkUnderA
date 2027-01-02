# features/jobs

The engine's one pool of worker threads, for work a frame splits across cores.

- `computation/jobpool_compute`: `JobPool`, a fork-join pool. `ParallelFor(count, fn)` runs `fn(index, lane)`
  once for each index. The main thread is lane 0 and each worker its own lane, so per-lane scratch needs no
  lock, and the call returns once every index has run. An idle worker polls for the next job for a short
  spin and then sleeps, so a job a frame later wakes a spinning worker at once. A worker that wakes after a
  job has closed leaves without touching it, so the caller never waits on a sleeper. `Wake()` wakes the
  sleepers with no job open, so they spin into the job the caller opens next; `features/frame` calls it before
  the frame's walk, since workers that slept since the last frame took ~13 µs to reach its clip.
  `ParallelChunks(count, chunk, fn)` runs `fn(lo, hi, lane)` over `[0, count)` in chunks of at most `chunk`
  items, its bounds from `ComputeChunkCount` and `ComputeChunkBounds`, so a scan splits without working them
  out itself. `ComputeAutoWorkers` is the default count: half the logical processors less the caller, at most 7.
  A `JobObserver` (`SetJobObserver`) hears each worker start, each lane's run and the caller's wait, for
  `features/telemetry`. The wait comes as a `JobWait`, which also says how many workers were asleep as the job
  opened, how many ran an item, and when the last of those began (`ComputeLaneStarts`).
- `computation/sharedarray_compute`: `SharedArray`, an array of relaxed atomics that a job's lanes mark at
  once (stamps, flags, the smallest key of a race with `LowerWithin`).
- `computation/laneonce_compute`: `LaneOnce`, something several lanes may each ask for, made by the first to ask
  while the others wait, and kept until asked for under another stamp.
- `computation/runstart_compute`: `ComputeRunStart`, which moves a chunk's ends so no two chunks of a sorted list
  hold the same key, for a job that writes what its items' keys name.
- `computation/publishedtable_compute`: `PublishedTable`, values one thread publishes by slot for lanes that
  read them while it runs beside them; published values never move, slots grow only while no lane reads, and
  `Forget` and `Clear` look only at the slots ever published.
- `jobs.cpp`: `Pool()`, sized by `fua_jobs_threads` (-1 picks by the machine, 0 runs every job on the
  main thread). It is resized on the next call after the cvar changes, except in a browser, where the main thread may not wait for workers that may still need it to start (`ComputePoolWorkers`), and is never destroyed, so no worker
  is joined while the process exits. In a diagnostics build its observer times `jobs/run` and `jobs/wait` into `features/telemetry`
  and names each worker "job N" in its traces. It also files counters under the zone that called the job:
  - `jobwait/<zone>`: the wait;
  - `jobstart/<zone>`: from the job's opening to its last worker's first item;
  - `jobasleep/<zone>`: workers asleep as it opened;
  - `joblanes/<zone>`: workers that ran an item;
  - `jobcalls/<zone>`: the jobs.
  `TicPool()` is the game thread's own, sized by `fua_jobs_tic_threads` (-1 picks by the machine, at most 3; 0
  runs its jobs on the game thread alone), so a tic's end can split its reads without taking the frames' pool.
  A pool can report to an observer of its own (`SetObserver`): this one times `jobs/tic_run` and `jobs/tic_wait` (a public build sets none),
  files the same counters by zone with a `tic` prefix (`ticjobwait/`, `ticjobstart/`, and so on), and names its
  workers "tic job N".
  `BesidePool()` is a second pool for the main thread, as large as `Pool()`, for a job it opens with `Begin` and
  joins with `Finish` (`ParallelFor`'s two halves) while its own jobs run on `Pool()` meanwhile; it times
  `jobs/beside_run` and `jobs/beside_wait` and names its workers "beside job N". With no workers, `Finish`
  runs the whole job on the caller. A job of one index goes to a worker too (a `ParallelFor` of one is the caller's),
  and a worker is told the generation it starts at, so one starting late still joins a job opened before it ran.
- Spin and priority (2026-12-01): `fua_jobs_spin_us` is 0 by default, so an idle worker sleeps at once, and
  `fua_jobs_raise_priority` (on) runs every worker, the frame's thread and the game thread above normal priority
  (`threadpriority.h`: Windows only; Linux and macOS allow no unprivileged raise). Each worker raises itself
  through the pool's thread-start callback, and a thread asking for a pool raises itself once, after start-up's
  clock calibration has set it back to normal. Measured on Eviternity II MAP02's stairs at 144 fps with 12
  other threads busy: frames over 8.5 ms in 20 s went from 262 (normal priority, 200 µs spin) to 1, and a
  quiet run used 0.9-1.1 cores instead of 1.2-1.6 at the same frame times. The spin held cores for a next job
  that never came sooner, and a worker preempted mid-slice held up the whole frame.
- Work behind the frames lowers itself instead (`LowerThisThread`, Windows only): Direct3D's GLDEFS shader
  workers (`features/hwrender`) give way to the frame, game and pool threads.
- CPU masks (2026-12-23, dev and diagnostics only): `fua_jobs_cpus` keeps every pool worker, and
  `fua_gamethread_cpus` the game thread, to the logical CPUs in a hex mask (`ComputeCpuMask`, empty or
  malformed for the system's choice), read as each thread starts (`PinThisThread`, Windows only), so set them
  at launch. They split what a threaded tic shares with the frames beside it. On Chillax MAP13 with Complex
  Doom (Ryzen 9 3950X, uncapped), the game thread's playsim ran 1.17x the inline one's unpinned, 1.12x with the
  workers on other CCXs than its core, and 1.17x with them sharing its L3 but not its core; with
  `fua_jobs_threads 1` it ran 1.04x, and at 35 fps not slower at all.

## In-engine hooks

None: features call `zx::jobs::Pool()` from the main thread. `features/visibility` splits the player's
walk across it, and scans its marks into lists and walk bits on it; `features/sprites` derives the swept
actors' sprites on it, and a new tic's stream on `BesidePool()` while the player's view is walked. There too
`features/gamecopy` gathers what a fill's frames blend, and `features/hwrender` works out the player's view's runs of
the scene buffer (`g_reachAhead`) while the rest of the frame is prepared.
`features/gamecopy`'s scan at a tic's end calls `TicPool()` from the game thread.
`computation/joinparts_compute` joins the parts a job's chunks gathered into the list one thread makes, each part
padded to two cache lines so lanes growing neighbouring parts never share one; `ComputeChunkFor` takes a job whole on
a pool of no workers, so such a gather makes a single part.
