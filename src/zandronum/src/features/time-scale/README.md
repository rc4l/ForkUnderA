# features/time-scale

`i_timescale`, the tic clock run faster or slower than real time: 10 runs ten tics in the time of one, 0.5
runs at half speed. A tool for tests that drive the game over the bridge, so it is dev-mode and
diagnostics-only (`CVAR_FUA_DEV_MODE | CVAR_FUA_DIAG_ONLY`).

## Why

A test that freezes the game at chosen tics (`sim.pauseat`) and gives its inputs while frozen is exact
whatever the clock does, but it waits for the clock: a 30-second fight takes 30 seconds, and it spends
its CPU waiting. With the clock scaled the same tics run back to back, with the same results.

## Rules

- **Offline only.** In a netgame (a server or a client) the clock runs at real time, whatever the
  setting says, since the server keeps the game's time for every player. The setting is applied each
  frame (`zx::timescale::Apply`), so connecting or hosting puts the clock back at once.
- **No jump.** A change of scale carries the clock on from where it stood (`ComputeRescale`), so the tic
  count never steps back and the freeze, the wait and interpolation keep their places.
- **Range.** 0.05 to 100; anything else is refused and the setting goes back to 1. 100 keeps a nanosecond
  clock inside 64 bits for five years.
- **What it scales.** Every tic and millisecond the platform timers give (`I_GetTime`, `I_MSTime`,
  `I_GetTimeFrac`, `I_WaitForTic`, `I_FreezeTime`). Not the frame-rate meter (`I_FPSTime`), not the frame
  limiter (`vid_maxfps`, `cl_capfps`), which keep real time, and not profiling, which reads the raw
  counter.

## Upstream

UZDoom `3842071b23` (implement i_timescale), with the refusal below 0.05 of `fabe772833`. Upstream scales
the whole clock in `GetClockTimeNS` and freezes time across a change; here the tic clock is a scale of
the shared raw counter (`i_tictime.cpp`) with its own anchor, so the counter the profilers read stays
real.

## In-engine hooks

- `i_tictime.cpp` / `i_tictime.h`: `TIC_GetClockCounter`, `TIC_SetClockScaleMilli`,
  `TIC_GetClockScaleMilli`, `TIC_SleepUntilClock`.
- `win32/i_system.cpp`, `posix/sdl/i_system.cpp`, `posix/cocoa/i_timer.cpp`: the timers read
  `TIC_GetClockCounter` and wait with `TIC_SleepUntilClock`.
- `d_main.cpp` `D_RunFrame`: `zx::timescale::Apply` once a frame.
