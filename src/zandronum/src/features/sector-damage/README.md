# Sector damage

UZDoom's sector damage model (the plan's §1.3): a sector's damage is an amount, a damage type, an interval and a leak chance, with
flags for what else it does, in place of our short damage and means-of-death number. Existing maps play as before; UZDoom's maps,
scripts and UDMF keys get UZDoom's damage.

Two layers hurt an actor standing in a sector, as `P_PlayerInSpecialSector` always applied them:

- **Its special's**, worked out from `special` each time (`ComputeSpecialDamage`) with our numbers, so nothing a mover copies or a
  script changes in `special` needs a second field. Where UZDoom's converted specials differ we keep ours: Strife's instant death
  is 999 every tic, E1M8's exit is checked every tic by `CheckIfExitIsGood`, lava splashes by `P_HitFloor`, `Sector_Heal` heals to the
  player's own maximum, MBF21's death sectors keep their spectator and exit rules, and no special draws a leak roll it never drew.
- **Its own**, `sector_t::damage` (`sectordamage_t`): UDMF's `damageamount`, `damagetype`, `damageinterval`, `leakiness`,
  `damageterraineffect`, `damagehazard`, `hurtmonsters` and `harminair`; `Sector_SetDamage`'s five arguments (an interval of 0 or less
  takes the old buckets by amount: under 20 stopped by a suit, under 50 leaking 5 in 256, else every tic); ACS `SetSectorDamage`
  (ACSF 94) with any damage type by name; `Init_Damage`. A negative amount heals, to 100 as in UZDoom. A UDMF `damageamount` takes the
  special's place, as UZDoom's map loader has it; damage set at run time adds to the special's.

Also UZDoom's: monsters in a `hurtmonsters` sector take its damage (shootable ones, from `AActor::Tick`), a `harminair` sector hurts
actors off the floor, a hazard sector gives the player its damage type and interval (saved), and `PowerIronFeet`'s `Mode Full` stops
even damage that leaks.

Netcode: damage stays server-side. Clients take a sector's own damage as a features/net-replication family (`kSectorDamage`,
`SVC2_SETSECTORDAMAGE`) for the damage tint, which read the special's by our table and missed scripted damage before; clients run
`Init_Damage` too, so the family's baseline is the map they load.

- `computation/sectordamage_compute.*`: the specials' table, the old buckets, the damage tic, the suit's leak and the tint's value.
- `sectordamage_wire_nettest.cpp`: `SVC2_SETSECTORDAMAGE`'s bytes.

## Hooks

- `r_defs.h` (`sectordamage_t`, `sector_t::damage` and `SavedDamage`), `d_player.h`/`p_user.cpp` (the hazard's type and interval, its
  tick, the player's call), `p_spec.cpp`/`p_spec.h` (`P_ActorInSpecialSector`, `P_SetSectorDamage`, `P_SameSectorDamage`, `Init_Damage`),
  `p_mobj.cpp` (monsters), `p_3dfloors.cpp`, `p_lnspec.cpp` (`Sector_SetDamage`), `actionspecials.h` (its five arguments),
  `features/acs-parity` (`SetSectorDamage`), `p_udmf.cpp`/`namedef.h` (the keys), `p_saveg.cpp`/`version.h` (SAVEVER 4550, older saves
  converted), `g_game.cpp` (the map reset), `features/gamecopy/tintsubject.cpp` (the tint), `features/net-replication`, `sv_commands.*`,
  `cl_main.cpp`, `network_enums.h`, `protocolspec/spec.misc.txt`, `mcp_rpc.cpp` (`world.sectorstate`'s damage), and the readers of
  the old field: `botpath.cpp`, `p_interaction.cpp`, `features/acs-traces`.

## Tests

- `fuactl scenarios sectordamage`: the player set down in each damaging sector for 64 tics, and probes in `hurtmonsters` sectors,
  end with the health UZDoom's do (`--uzdoom` gives UZDoom's). The build before had no interval, no keys, no monsters and no Mode Full.
- `fuactl scenarios netsectordamage`: every client and a late joiner hold the damage the server's script set;
  `--side lan --cvar fua_debug_netdrop=232/98` leaves the family unsent and fails.
