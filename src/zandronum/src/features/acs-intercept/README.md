# features/acs-intercept

Leading a moving target with a projectile, for every mod's ACS: DnD's `ProjInt_Brute` and `AimLead` as engine
functions, solved in closed form. Modder reference:
[`docs/modding/acs/Intercept.html`](../../../../../docs/modding/acs/Intercept.html).

| Number | Function | Returns |
|---|---|---|
| 24013 | `fua_InterceptTime(shooter, target, fixed speed [, flags [, fixed side, fixed forward, fixed up [, fixed zaim]]])` | the time in tics a shot meets the target, 0 when it cannot |
| 24014 | `fua_SpawnIntercept(shooter, target, str type, fixed speed [, flags [, side, forward, up [, angoff [, spawnside, spawnforward, spawnup [, time [, int newtid [, zaim]]]]]]])` | the time aimed for, which a second shot passes back as `time` to arrive with the first |

- Shooter tid 0 is the activator and target tid 0 the shooter's target pointer, as DnD's `APROP_TARGETTID`.
- The solve origin is the shooter moved by `side` (right), `forward` and `up`, along the shooter's angle. The aim
  point is the target's position plus `zaim` (half its height without one), moving at its motion (`features/actor-motion`: the velocity plus a walker's steps), the vertical
  speed only with `NOGRAVITY` or `FI_TARGETZVEL`.
- The time is the smaller positive root of `|d + v t| = speed t`. A target that outruns the shot gets the time whose
  needed speed comes closest (at most 400 tics), as DnD's grid picked; `fua_InterceptTime` returns 0 for it.
- Velocity: by default `(aim point at t - origin) / t`, arriving at exactly `t`; `FI_FIXEDSPEED` flies at exactly
  `speed`, the height over `t` vertically and the rest horizontally. `angoff` then turns it (and the projectile's
  angle) by a fraction of a turn.
- The projectile spawns at the solve origin moved by `spawnside`, `spawnforward` and `spawnup`, keeping the solve's
  velocity. Its target is always the shooter, so it never hits its shooter; `FI_SETTRACER` makes its tracer the
  target, and `FI_SETANGLE` turns the shooter to the lead angle (without `angoff`). An empty `type` spawns nothing,
  which is DnD's `AimLead`.
- `FI_FLATSOLVE` solves as DnD's grid did, leaving the height difference out of the speed.

Where ours differs from DnD's ACS: a negative side or forward offset goes left or back (DnD's went right and
forward either way), `spawnside` is right as `side` is (DnD's `axoff` was left), `angoff` turns once (DnD's twice),
a given `time` keeps the chosen velocity mode (DnD's forced the fixed speed and divided the height by the solved
time), the projectile keeps its class's gravity (DnD's `SpawnProjectile` call took it away), and a walking monster is led
by its steps (DnD's read its velocity, 0 for a walker).

- `computation/acsintercept_compute`: the arguments (`ComputeInterceptArgs`), the offsets
  (`ComputeInterceptOffset`), the solve (`ComputeInterceptSolve`), the whole shot (`ComputeIntercept`) and the
  conversions to fixed, time and angle.
- `acsintercept.{h,cpp}`: reads the actors, turns the shooter (`SendThingAngle`) and spawns the projectile.

## Hooks

- `p_acs.cpp`: the two `ACSF_` numbers and their case.
- `p_things.cpp`: `P_Thing_LaunchProjectile`, P_Thing_Projectile's tail (spawned speed, spawn check and what a
  server sends), shared with the spawn here; declared in `p_local.h`.
- `features/acs-argcount`: each function's minimum argument count.

## Tests

- `computation/acsintercept_compute_test.cpp`.
- `fuactl scenarios acsintercept`: offline, the times and velocities against the closed form, the shooter's turn,
  the projectile's pointers, a led shot hitting a moving target and a turned one missing it, and a walking
  monster's time against the closed form with its motion.
- `fuactl scenarios netacsintercept`: a server script's led shot at the second player, each client holding the
  server's projectile and the turned shooter, and the hit.
