# Action specials past 255

UZDoom numbers its action specials up to 301; ours stopped at 255, with byte-sized tables and fields. This feature holds the count
(`kLineSpecialCount`, 302) and the range checks every table lookup and console command goes through, and lands UZDoom's specials past
255 tier by tier (the plan's §3.4).

| Tier | Specials | State |
|---|---|---|
| 1 | 256-270: floor and ceiling variants, `Stairs_BuildDownDoom` | merged (#515) |
| 2 | 271-273 stairs sync/crush, 275/276 `Floor_Stop`/`Ceiling_Stop`, 279/280 `MoveToValueAndCrush`, 284 `Generic_CrusherDist` | here |
| 3 | 105/106 door waits, 274, 281/282 automap, 283 `Polyobj_StopSound` (the snapshot's polyobject sound gate) | next |

Specials 256-270 are UZDoom's (uzdoom@62afe5f0a9), but 262, 265, 266 and 268 pass their `change` argument as the change it names,
where UZDoom passes it as the mover's silent flag. A floor raised or lowered to the ceiling and a ceiling lowered or raised to the floor
now stop UZDoom's gap short (`height`), which `Generic_Floor`/`Generic_Ceiling` target 5 also pass, as in UZDoom.

Tier 2 is UZDoom's too, with these choices:

- Stairs take UZDoom's flags (`kStairUseSpecials`, `kStairSync`, `kStairCrush`). A crush flag's first step crushes Hexen's way, as UZDoom;
  Doom's turbo stairs (speed 4, no specials) keep crushing every step as Zandronum, where UZDoom moved them to `Stairs_BuildUpDoomCrush`.
- `Floor_Stop`, `Ceiling_Stop` and `Floor_CrushStop` share `P_StopSectorMover`, which tells clients to drop the mover by its class's
  command (an animated door, run on the server alone, needs none).
- Every floor type takes its crush, as uzdoom@6f7b83faa1, so the callers that crush nothing pass -1; a crushing `Generic_Floor` crushes
  Hexen's way, as uzdoom@30e71c7c16.
- Ceilings take a crush mode, `false`/`true` still Doom's and Hexen's, slowdown UZDoom's third. A crusher slows when crushing in slowdown
  mode or, as before, at one unit a tic both ways; the choice is saved (SAVEVER 4548) and stays on the server, which sends the speed.
- `Floor_MoveToValueAndCrush` passes the crush its argument names, where UZDoom passes one less.
- Not ported: uzdoom@4f02fc2837's mover rework, where a Doom-crushing floor's last step keeps its move instead of stopping one step short.

- `computation/linespecials_compute.*`: `kLineSpecialCount`, `ComputeSpecialKnown`, `ComputeSpecialFitsByte`.
- `computation/movers_compute.*`: `ComputeCrushMode`, `ComputeCrushSlowdown`, `ComputeCrusherSpeedsSlow`, `ComputeStairCrush`.

## Hooks

- `p_lnspec.h`/`.cpp`: `LineSpecials` and `LineSpecialsInfo` sized by the count, `FLineSpecial::number` an int, `P_LineSpecialInfo`,
  `P_ExecuteSpecial`'s range, the specials 256-284, the stair flags and the -1 crushes; `actionspecials.h` declares them.
- `p_floor.cpp`: the gap, every type's crush, `EV_BuildStairs`' flags, `P_StopSectorMover`, `EV_StopFloor`, `EV_StopCeiling`; `p_enemy.cpp`: a -1 crush.
- `p_ceiling.cpp`, `p_spec.h`: the gap, the crush mode and `m_CrushSlowdown`.
- `p_spec.cpp` (map-load argument check, `P_ActivateLine`), `p_switch.cpp`, `p_mobj.cpp` (`info`), `p_map.cpp` (bumped and used things),
  `g_level.h` (MAPINFO `specialaction`), `xlat/xlat.h` (Boom translations), `p_usdf.cpp` (conversation replies),
  `features/actor-layout/mapresetstate.h` (the map reset's copy): ints and range checks where bytes wrapped a special past 255.
- `c_cmds.cpp` (`special`), `info.cpp` (`summon`'s special): a special past 255 is refused, as they send it as a byte.

## Tests

- `fuactl scenarios linespecials`: each special, run as a barrel's death special (a stop's mover started 35 tics before), leaves its
  sectors where UZDoom's do, sync stairs read mid-climb, a slowdown crusher crawling on a shootable pillar, and the pillar `Generic_Floor`
  crushes losing UZDoom's health (`--uzdoom` gives UZDoom's numbers). The build before ran none of tier 2 and crushed nothing with `Generic_Floor`.
- `fuactl scenarios netlinespecials`: the server's logged heights are UZDoom's, and once its crushers stop each client and a late joiner
  holds the server's sectors. With the snapshot off the slow crusher's client lands on a whole unit, the legacy plane command's precision.
