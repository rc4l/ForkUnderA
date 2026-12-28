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

UZDoom's checkForSpecialSector (`ComputeSectorDamages`, uzdoom@34dc20451) decides who a sector, a 3D floor's control sector or a
TERRAIN flat hurts: a player's own body always, anything else (monsters, voodoo dolls) only with `hurtmonsters`, `+NOSECTORDAMAGE`
sparing either and `+FORCESECTORDAMAGE` hurting a monster anywhere. A `+NOSECTORDAMAGE` player still finds the sector's secret, where
UZDoom's skips it too. A monster's checks run only when it is shootable, and its 3D floor loop only in a sector that has 3D floors.

A special is an int in UZDoom's numbers (uzdoom@057cc0678): Boom's silent bits at 0x2000 and 0x4000 (kept, unused), MBF21's death at
0x8000 and kill-monsters at 0x10000, so a UDMF map in ZDoom's namespace reads as in UZDoom, where 0x2000 killed. On a UDMF map
the low byte's named damage wins over the bits beside it, as UZDoom's InitSectorSpecial sets it last. On a binary map (Doom, Boom and
Hexen formats) a special with any bit but the secret's is a generalized one and its low byte names no damage, as in Boom and Zandronum,
where UZDoom reads the low byte there too (`ComputeNamedSpecial`). Void Jumps gives every sector 0x84b, friction's bit over
`dDamage_End`, and its players start with 1 health, so the low byte ended its level on the first tic.

UZDoom reads a map's special as a short. In ZDoom's numbers (UDMF's zdoom namespace, Hexen-format maps) we do too, so 0x10000 is
dropped and 0x8000 and up also kill monsters by the sign. Into the Doom translator we read it unsigned, where UZDoom's sign spilled past
the translator into every high bit, kill-monsters included, and left the low byte untranslated. Saves before SAVEVER 4561 convert
(`ComputeSavedSectorSpecial`), and `SVC_SETSECTORSPECIAL` carries a Long.

Netcode: damage stays server-side. Clients take a sector's own damage as a features/net-replication family (`kSectorDamage`,
`SVC2_SETSECTORDAMAGE`) for the damage tint, which read the special's by our table and missed scripted damage before; clients run
`Init_Damage` too, so the family's baseline is the map they load.

Floors that end the level ask `features/level-exit`, which runs a mod's event first and, with `sv_fua_nodeathexits` on, makes them plain
exits that hurt nobody.

- `computation/sectordamage_compute.*`: the specials' table, the old buckets, the damage tic, the suit's leak and the tint's value.
- `sectordamage_wire_nettest.cpp`: `SVC2_SETSECTORDAMAGE`'s bytes.

## Hooks

- `r_defs.h` (`sectordamage_t`, `sector_t::damage` and `SavedDamage`), `d_player.h`/`p_user.cpp` (the hazard's type and interval, its
  tick, the player's call), `p_spec.cpp`/`p_spec.h` (`P_ActorInSpecialSector`, `P_SetSectorDamage`, `P_SameSectorDamage`, `Init_Damage`),
  `p_mobj.cpp` (monsters, their 3D floors and TERRAIN flats), `p_3dfloors.cpp`/`p_3dfloors.h` (`P_ActorOnSpecial3DFloor`),
  `p_spec.cpp`'s `P_ActorOnSpecialFlat` and `P_SectorDamages`, `thingdef_data.cpp` (the two flags), `p_lnspec.h` (the masks),
  `xlat/doom.txt` (the bits' shift), `p_setup.cpp` (the read, `dDamage_End`'s low byte), `g_game.cpp` (likewise),
  `protocolspec/spec.sectors.txt` (`SetSectorSpecial`'s Long), `p_lnspec.cpp` (`Sector_SetDamage`), `actionspecials.h` (its five arguments),
  `features/acs-parity` (`SetSectorDamage`), `p_udmf.cpp`/`namedef.h` (the keys), `p_saveg.cpp`/`version.h` (SAVEVER 4550 and 4561, older saves
  converted), `g_game.cpp` (the map reset), `features/gamecopy/tintsubject.cpp` (the tint), `features/net-replication`, `sv_commands.*`,
  `cl_main.cpp`, `network_enums.h`, `protocolspec/spec.misc.txt`, `mcp_rpc.cpp` (`world.sectorstate`'s damage), and the readers of
  the old field: `botpath.cpp`, `p_interaction.cpp`, `features/acs-traces`.

## Tests

- `fuactl scenarios sectordamage`: the player set down in each damaging sector for 64 tics, and probes in `hurtmonsters` sectors,
  end with the health UZDoom's do (`--uzdoom` gives UZDoom's). The build before had no interval, no keys, no monsters and no Mode Full.
- `fuactl scenarios binarysectors`: Hexen- and Doom-format maps whose floors are generalized specials over a named one's number hurt by
  their bits alone, plain ones by their name, and the player is still in the level at the end.
- `fuactl scenarios netsectordamage`: every client and a late joiner hold the damage the server's script set;
  `--side lan --cvar fua_debug_netdrop=232/98` leaves the family unsent and fails.
