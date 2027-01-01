# features/interpolation

When an interpolation no thinker holds any more is retired. UZDoom keeps one until a tic has moved nothing
(uzdoom@cf2ee1eb3f31178095e5483ce28a9364cb8c2312), so a door, lift or polyobject's last step is drawn between
tics instead of jumping; we retired it the moment its thinker let go.

- `computation/retire_compute`: `ComputeRetiresAtTic` (at a tic's start: unheld and unmoved) and
  `ComputeRetiresOnRelease` (a server, which draws nothing and runs no sweep, retires on release).

## In-engine hooks

- `r_data/r_interpolate.cpp` `FInterpolator::UpdateInterpolations`: the sweep, before each interpolation takes
  its start, here rather than in `Interpolate` as upstream, since frames draw the render copy's blends.
- `r_data/r_interpolate.cpp` `DInterpolation::DelRef`: retires on release only on a server, or when forced.
- `dsectoreffect.cpp` `DMover::StopInterpolation`: forced by a ceiling or floor that gets to its end in
  one tic (`StopInterpolationIfInstant` in `p_ceiling.cpp` and `p_floor.cpp`, by `ComputeCeilingInstant` and
  `ComputeFloorInstant`), so no frame draws it on the way.
- `cl_main.cpp` `client_DoFloor` and `client_DoCeiling`: ask it of the movers a server's commands make on a client.
- `r_data/r_interpolate.cpp` each interpolation's `MovedLastTic`.
- `p_setup.cpp` `P_FreeLevelData`: clears every interpolation before the level's sides and sectors go
  (uzdoom@d347415aee61d6509240719e540c2423614ffff1), since an unheld one outlives its thinker until a tic sweeps it.

Scenario `polyobjseam` fails on the tic two door halves meet without it, `instantmovers` where a jumping floor or
ceiling is drawn between its ends, and `netinstantmovers` holds a netgame's clients to the same.
