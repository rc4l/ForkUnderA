# userdir

Where the per-user folder lives. It holds the identity keys, the Continue records, and the IWAD and PWAD stores.

By default it sits beside the node cache (`%LOCALAPPDATA%/ForkUnderA` on Windows). The launch switch `-fua_userdir <path>` puts it somewhere else. fuactl gives every driven launch a folder of its own this way. Without it, every test engine shared the player's folder: tests wrote Continue records into the player's slots, copied test wads into their PWAD store, and a test client that disconnected was sent back to whatever an earlier test had left in its slot.

## Files

- `computation/userdir_compute.{h,cpp}`: `ComputeFuaUserPath`, the folder from the switch or the cache path; `ComputeGivenFolder`, the form both switches' folders take.

The launch switch `-fua_cachedir <path>` moves the node and shader caches the same way. The per-user folder stays where it was. fuactl's cold-run benches use it so each run starts with no cache, without emptying the shared one.

## In-engine hooks

- `m_specialpaths.cpp` `M_GetFuaUserPath`: reads `-fua_userdir` and calls `ComputeFuaUserPath` on the platform's cache path.
- `m_specialpaths.cpp` `M_GetCachePath`: reads `-fua_cachedir`, else the platform's path (`PlatformCachePath`).
- `features/replay/zx_replay.cpp` `ClipsDir`: with `-fua_userdir`, instant-replay clips go to its `clips` folder instead of the player's videos (`ComputeClipsFolder`).
