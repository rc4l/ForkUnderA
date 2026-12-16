# features/interpolation

When an interpolation no thinker holds any more is retired. UZDoom keeps one until a tic has moved nothing
(uzdoom@cf2ee1eb3f31178095e5483ce28a9364cb8c2312), so a door, lift or polyobject's last step is drawn between
tics instead of jumping; we retired it the moment its thinker let go.

- `computation/retire_compute`: `ComputeRetiresAtTic` (at a tic's start: unheld and unmoved) and
  `ComputeRetiresOnRelease` (a server, which draws nothing and runs no sweep, retires on release).

## In-engine hooks

- `r_data/r_interpolate.cpp` `FInterpolator::UpdateInterpolations`: the sweep, before each interpolation takes
  its start, here rather than in `Interpolate` as upstream, since frames draw the render copy's blends.
- `r_data/r_interpolate.cpp` `DInterpolation::DelRef`: retires on release only on a server.
- `r_data/r_interpolate.cpp` each interpolation's `MovedLastTic`.

Scenario `polyobjseam` fails on the tic two door halves meet without it.
