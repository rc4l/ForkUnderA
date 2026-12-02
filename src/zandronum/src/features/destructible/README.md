# Destructible geometry

UZDoom's destructible geometry (ZZYZX's, the ACS parity plan's §4.3): lines and sector parts (floor, ceiling, a controlled 3D floor)
take health, alone or shared through health groups; hitscans, rails, missiles and explosions damage them, and each hit runs the line's
damage special or the sector's damage action, reaching 0 its death one. The special does what a player sees; there is no rubble of its own.

- UDMF: `health`, `healthgroup`, `damagespecial`, `deathspecial` on lines; `healthfloor`, `healthceiling`, `health3d` and their
  `...group` keys on sectors.
- Sector actions 9600-9605: `SecActDamageFloor`, `SecActDamageCeiling`, `SecActDeathFloor`, `SecActDeathCeiling`, `SecActDamage3D`,
  `SecActDeath3D`; any source runs their special, as UZDoom's.
- ACS `GetSectorHealth(tag, part)` (212) and `GetLineHealth(lineid)` (213); specials 150 `Line_SetHealth` and 151 `Sector_SetHealth`.
- A horizon line, a missing side and a sky plane take no damage; damage is raw, with no damage factors.

Left out, as UZDoom has them in ZScript: the `FDestructible`/`HealthGroup` API and the `WorldLineDamaged`/`WorldSectorDamaged` events.

Differences from UZDoom, its bugs not copied:

- 3D floors' health groups share health; UZDoom's init leaves them out.
- A missile landing on a destructible 3D floor damages it whatever its sector actions; UZDoom finds the 3D floor only where it has one.
- A bouncing missile that damages a line dies with one hit on it, where UZDoom's explosion hits it again.
- An explosion's full-damage distance at its radius gives full damage, where UZDoom divides by zero.
- An explosion's targets take damage in the order found, where UZDoom's map gives its hash order.

## Explosions' cost

`P_RadiusAttack` calls the geometry pass on every explosion, which costs nothing on most levels:

- **The level gate.** A level where nothing ever had health returns at one test, and never enters the `sim/destructible_radius` zone.
- **The cell gate.** A flag a blockmap cell where a line could take damage (only ever added to); a blast whose box holds none skips the
  line walk.
- **Before the traces.** A point at or past the blast's reach is dropped before its sight trace, since it takes no damage.
- **No allocations.** The buffers last the level.

The results are UZDoom's to the bit, its maths in doubles. `node scenarios/destructiblecost.mjs` measures 350 `A_Explode`s a second among
2,304 pillar lines, the cost per blast at 35 frames a second (one tic a frame):

| Map | Geometry pass a blast |
|---|---|
| no destructible part | 0, never entered |
| one damageable line far from the blasts | 0.19 µs (a blast's own work is about 9 µs) |
| every pillar line damageable | 12 µs, a sight trace and the damage for each line in reach |

## Netcode

The server damages geometry and runs the specials and actions, which replicate what they change. Health replicates as two
features/net-replication families (`kSectorHealth`, `kLineHealth`; `SVC2_SETSECTORHEALTH`, `SVC2_SETLINEHEALTH`), so a client's scripts
and a late joiner read the server's; a client's health groups follow their members. Saved since SAVEVER 4554; a game mode's round reset
puts every health back to the map's.

- `computation/destructible_compute.*`: groups' starting health, damage, activations, vulnerability, the radius attack's distances, falloff,
  impact height and nearest-point table, and the cell gate.
- `destructible.h`/`.cpp`: the groups, damage, the hitscan, explosion and missile hooks, the setters, the saves and the sector actions.
- `destructible_wire_nettest.cpp`: the two commands' bytes.

## Hooks

- `r_defs.h` (the health fields, `SECSPAC_` bits), `doomdata.h` (`SPAC_Damage`, `SPAC_Death`), `p_udmf.cpp`/`namedef.h` (the keys).
- `p_setup.cpp` (`InitHealthGroups`, before the replication baseline), `p_saveg.cpp`/`version.h` (SAVEVER 4554), `g_game.cpp`
  (`ResetHealth` in `GAME_ResetMap`).
- `p_map.cpp`: `P_LineAttack` and `P_RailAttack` (`GeometryLineAttack`), `P_RadiusAttack` (`GeometryRadiusAttack`), the wall bounce.
- `p_mobj.cpp`: `P_ExplodeMissile` (its new `damageGeometry`), a missile stopped on a floor or ceiling, the plane bounce; `p_local.h`.
- `p_local.h`, `p_maputl.cpp`, `p_3dfloors.cpp`: `FLineOpening`'s `topffloor`/`bottomffloor`, the 3D floor bounding an opening.
- `p_acs.cpp`, `features/acs-argcount` (212, 213), `p_lnspec.cpp`/`actionspecials.h` (150, 151).
- `wadsrc/static/actors/shared/sectoraction.txt`, `wadsrc/static/mapinfo/common.txt` (9600-9605).
- `features/net-replication`, `sv_commands.*`, `cl_main.cpp`, `network_enums.h`, `protocolspec/spec.misc.txt`; `mcp_rpc.cpp`
  (`world.sectorstate`'s and `world.linestate`'s `health`); `features/telemetry/README.md` (the zone).

## Tests

- `fuactl scenarios destructible`: 17 cases (a hitscan on a wall, a group, death and damage specials, a ledge's lower tier, a floor, a sky
  ceiling and a horizon line staying whole, a sector action, a rail, missiles into a wall and a floor, explosions beside a wall, behind a
  pillar and over a floor, the setters and a 3D floor) against UZDoom's numbers (`--uzdoom`); the build before fails every one.
- `fuactl scenarios netdestructible`: clients and a late joiner hold a grouped line shot to death, its death special's floor and a damaged
  floor's health; `--cvar fua_debug_netdrop=232/101` or `232/102` leaves a family unsent and fails.
- `node scenarios/destructiblecost.mjs`: the cost above; it fails if the map with no destructible part enters the pass.
