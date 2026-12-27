# slope-walk

Walking monsters shoved while climbing a slope keep climbing it.

A walker stands on the highest floor its box touches, which over the line between two sloped sectors is taken uphill of
its middle. A leftover drift too small to see then takes it a hair off that floor every other tic. A walker off its floor
cannot step, and one off its floor has no friction either, so the drift never ends: with chase frames two tics long,
every step falls on an airborne tic and the monster hangs there for good. UZDoom has the same trap.

- `OnSlope`: whether a walker's gap to its floor is no more than a tic of its own drift drops along the slope
  (`ComputeDriftedOff`). Such a walker takes its step, which puts it back on the floor. A walker pushed up, one falling
  off a ledge and one over a level floor wait to land as before.
- After each step a walker below its floor is put on it (uzdoom@c42b51d5eb64f1bab098a8ff4c6760d21cff49f4). It used to
  stay sunk until the next tic, so a shove found it under the slope.

## Hooks

- `p_enemy.cpp`, `P_Move`: the check at the top that keeps a walker off its floor from stepping, and the floor line after
  the step.

## Tests

- `computation/slopewalk_compute_test.cpp`.
- `tools/fuactl/scenarios/slopewalk.mjs`: monsters climb slopes between vertex-height triangles and aligned sectors while
  shoved back down; none may hang or sink.
