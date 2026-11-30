# Action specials past 255

UZDoom numbers its action specials up to 301; ours stopped at 255, with byte-sized tables and fields. This feature holds the count
(`kLineSpecialCount`, 302) and the range checks every table lookup and console command goes through, and lands UZDoom's specials past
255 tier by tier (the plan's §3.4).

| Tier | Specials | State |
|---|---|---|
| 1 | 256-270: floor and ceiling variants, `Stairs_BuildDownDoom` | here |
| 2 | 271-273 stairs sync/crush, 275/276 `Floor_Stop`/`Ceiling_Stop`, 279/280 `MoveToValueAndCrush`, 284 `Generic_CrusherDist` (UZDoom's slowdown crush mode) | next |
| 3 | 105/106 door waits, 274, 281/282 automap, 283 `Polyobj_StopSound` (the snapshot's polyobject sound gate) | after |

Specials 256-270 are UZDoom's (uzdoom@62afe5f0a9), but 262, 265, 266 and 268 pass their `change` argument as the change it names,
where UZDoom passes it as the mover's silent flag. A floor raised or lowered to the ceiling and a ceiling lowered or raised to the floor
now stop UZDoom's gap short (`height`), which `Generic_Floor`/`Generic_Ceiling` target 5 also pass, as in UZDoom.

- `computation/linespecials_compute.*`: `kLineSpecialCount`, `ComputeSpecialKnown`, `ComputeSpecialFitsByte`.

## Hooks

- `p_lnspec.h`/`.cpp`: `LineSpecials` and `LineSpecialsInfo` sized by the count, `FLineSpecial::number` an int, `P_LineSpecialInfo`,
  `P_ExecuteSpecial`'s range, and the specials 256-270; `actionspecials.h` declares them.
- `p_floor.cpp`, `p_ceiling.cpp`: the gap.
- `p_spec.cpp` (map-load argument check, `P_ActivateLine`), `p_switch.cpp`, `p_mobj.cpp` (`info`), `p_map.cpp` (bumped and used things),
  `g_level.h` (MAPINFO `specialaction`), `xlat/xlat.h` (Boom translations), `p_usdf.cpp` (conversation replies),
  `features/actor-layout/mapresetstate.h` (the map reset's copy): ints and range checks where bytes wrapped a special past 255.
- `c_cmds.cpp` (`special`), `info.cpp` (`summon`'s special): a special past 255 is refused, as they send it as a byte.

## Tests

- `fuactl scenarios linespecials`: each special, run as a barrel's death special, leaves its sector where UZDoom's does, and
  `Generic_Floor` stops its gap short (`--uzdoom` gives UZDoom's heights). The build before ran none of them and ignored the gap.
