# compat-rules

UZDoom's November 2026 compat flags, its wind fix and its COMPLVL fixes. Each flag takes back a ZDoom
change for maps made for vanilla or Boom, and is a `compat_` cvar, a MAPINFO key, a per-map table name and a
menu option, as in UZDoom, with UZDoom's bit in `compatflags2`.

| flag | bit | upstream | what it does |
|---|---|---|---|
| `compat_nosoulceilbounce` | 22 | uzdoom@51d3520eb3 | a charging skull that hits the ceiling stops rising instead of bouncing down |
| `compat_hitscanswitches` | 23 | uzdoom@6a91a4320b | shootable switches answer hitscans alone; no projectile activates them |
| `compat_monsterprojlines` | 24 | uzdoom@39f01620e9 | in Doom, a projectile crossing a door raise, lift or teleport line triggers it as a monster would, but the player weapons' and the first monsters' own; projectiles stop using player teleports |
| `compat_infinitemelee` | 25 | uzdoom@9bd0ab2d8a | melee range has no height |
| `compat_boomuseblocking` | 26 | uzdoom@4776da4b70 | a use stops at any line with a special, one the map load cleared included, unless Boom's PassUse is set |
| `compat_boomscrollstrict` | 27 | uzdoom@7c9ffd69e5 | scrolling floors carry by Boom's rule: any scroll is added to the velocity and clamped, a thing above deep water is carried only in it, and neighbouring scrollers add for players too |
| `compat_nocountlost` | 28 | uzdoom@4b3f20bdab | a `+COMPATSOULCOUNT` monster (the lost soul) is left out of the kill count |
| `compat_fua_voodoocarry` | 30 | ours | MBF21's rule (DSDA-Doom's `comp_voodooscroller` off): a voodoo doll a scroller carries is not stopped at rest while its player moves, so a slow conveyor brings it up to the scroll's speed |

- uzdoom@bc76062a78: under `compat_mbfmonstermove`, wind, currents and point pushers move anything sentient or
  shootable, as MBF did, but a flying player; wind and currents still skip noclip things. The point pusher now
  reads the level's flags, not the cvar.
- uzdoom@a241ab97f8: a COMPLVL lump's name is trimmed of whitespace and ends at a NUL, and its flags reach every
  map, MAPINFO's included.
- uzdoom@39b18a3447: `compat_pointonline` (bit 3, which every COMPLVL and the vanilla to MBF21 compatmodes set) now
  does what it says. `P_PointOnLineSide` (p_local.h) asks `ComputeVanillaPointOnLineSide`, UZDoom's
  `P_VanillaPointOnLineSide` with its math as of uzdoom@ff0b371582, wherever UZDoom's ML_COMPATSIDE lines do:
  moves, slides, bounces, uses, line openings and box tests. Slopes, sight, silent teleports, polyobject blocking,
  3D-floor autoaim and our own decal, sticky, burrow and bot-path checks ask `P_PointOnLineSidePrecise`, as UZDoom's
  have the precise test or none.
- The compatmode presets and COMPLVL sets match UZDoom a8e7a7c9c9's, but for `compat_fua_voodoocarry`, which ours alone has: the MBF21 compatmodes (8, 9) and COMPLVL `mbf21` set it, and so does an ID24 GAMECONF naming an MBF21 executable (`mbf21`, `mbf21ex`, `id24`, Legacy of Rust's), which sets nothing else since UZDoom reads no GAMECONF.

The flags are in `compatflags2`, a server cvar sent to clients, so a client predicts with the server's rules.

## Computation

- `compatrules_compute`: each flag's rule (the skull's ceiling speed, which lines a projectile, a melee or a use
  may reach, PassUse through MBF21's reserved bit, the pusher rule, the floor carry, the kill count, and when a
  thing at rest stops).

## In-engine hooks

- `doomdef.h`: `COMPATF2_NOSOULCEILBOUNCE` to `COMPATF2_NOCOUNTLOST`, and our `COMPATF2_FUA_VOODOOCARRY`; `d_main.cpp`: the cvars and presets;
  `g_mapinfo.cpp`: the MAPINFO keys, COMPLVL's sets and their reach; `compatibility.cpp`: the per-map table;
  `wadsrc/static/menudef.txt`: the menu.
- `p_mobj.cpp`: `P_ZMovement` (`ComputeSkullCeilingVelZ`), `P_XYMovement` (`ComputeScrollCarry`, `ComputeStopsAtRest`), `AActor::Tick`
  (`ComputeScrollSkipsAboveFloor`, `ComputeAveragesScrollers`) and `AActor::CountsAsKill` (`ComputeCountsAsKill`).
- `p_map.cpp`: `CheckForPushSpecial` (`ComputeImpactActivates`), `P_ActivateProjectileCross` for `P_TryMove` and
  `P_OldTryMove` (`ComputeMonsterProjCrosses`), `P_UseTraverse` (`ComputeUseBlocks`).
- `p_spec.cpp`: `P_TestActivateLine` (`ComputeLetsMissileTeleport`, `ComputeRefusesProjectileSwitch`),
  `P_PusherMoves` for `DPusher::Tick` (`ComputePusherMoves`), and `ML2_STATIC_SPECIAL` on the lines whose special
  the load clears; `p_setup.cpp` marks translucent lines too.
- `p_enemy.cpp`: `AActor::CheckMeleeRange` (`ComputeMeleeChecksHeight`).
- `p_xlat.cpp`: `ML2_PASSUSE` (`ComputePassUse`); `doomdata.h` and `r_defs.h`: `line_t::flags2`.
- `actor.h`, `thingdef_data.cpp`: `MF9_COMPATSOULCOUNT`; `wadsrc/static/actors/doom/lostsoul.txt` sets it.
- `features/mbf21/computation/complvl_compute.cpp`: the COMPLVL lump's trimming.

## Tests

- Unit: `computation/compatrules_compute_test.cpp`, and `features/mbf21/computation/complvl_compute_test.cpp`.
- Engine: `tools/fuactl/scenarios/compatrules.mjs` (each flag on and off on a map of its own, with `--uzdoom`)
  and `compatmodes.mjs` (the presets, COMPLVLs and a COMPLVL reaching the IWAD's map).
