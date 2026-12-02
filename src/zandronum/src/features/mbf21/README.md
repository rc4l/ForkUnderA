# mbf21

MBF21 and DSDHacked support, matched to UZDoom and, where UZDoom is silent, to DSDA-Doom.

## Computation

- `damage_groups_compute`: infighting, projectile and splash groups.
- `dehacked_fields_compute`, `dehacked_pool_compute`: DeHackEd field encodings and DSDHacked's unlimited numbering.
- `fov_compute`: the field-of-view cone of the jump and seek codepointers.
- `hitscan_spread_compute`: the bullet attacks' spread.
- `mbf21_flags_compute`: the thing-flag mnemonics.
- `complvl_compute`: the COMPLVL lump's level, and the reserved line flag's rule.

`conformance/` holds a DeHackEd patch using every MBF21 field and codepointer (its README says how to run it).

## COMPLVL, compatibility modes and the reserved line flag

- A Doom game's `COMPLVL` lump (`vanilla`, `boom`, `mbf` or `mbf21`, exactly, in any case) adds that level's
  compat flags to the game defaults after the base MAPINFO. As in UZDoom, only maps a later MAPINFO (or UMAPINFO)
  defines take them; the base game's own maps keep theirs. UZDoom's `TRANSFERSECRET` and `EMULATEMIKOPORTALS`
  bits have no counterpart here and are left out.
- `compatmode` 7 (MBF strict), 8 (MBF21) and 9 (MBF21 strict) are UZDoom's presets, less the same two bits.
  Every preset but Default sets `compat_reservedlineflag`.
- A Doom-format line with bit 11 (0x800) set keeps only its vanilla flags under `compat_reservedlineflag`, so a
  map from an editor that sets that bit loses MBF21's block-land-monsters (0x1000) and block-players (0x2000)
  only when asked; without it the extended flags apply. The Doom translator passes bit 11 on as an internal
  `ML_RESERVEDLINEFLAG` (0x800, inside the activation bits) that the rule always drops.

## In-engine hooks

- `g_mapinfo.cpp` `G_ApplyComplevel`, called from `G_ParseMapInfo` after the base MAPINFO.
- `d_main.cpp` `compatmode`: presets 7-9 and the reserved flag in presets 1-4 and 6 (5 is set beside the MBF
  movement rules in features/decorate-uzdoom's work).
- `p_xlat.cpp` `P_TranslateLineDef`: `ComputeReservedLineFlags` on the translated flags.
- `wadsrc/static/xlat/doom.txt` and `defines.i`: `lineflag 11 = ML_RESERVEDLINEFLAG`.
- `wadsrc/static/menudef.txt`: the three new compatibility modes.

## Tests

- Unit: `complvl_compute_test.cpp`.
- Engine: `tools/fuactl/scenarios/mbfcompat.mjs` reads a reserved-flag line's block-players flag with no
  COMPLVL, with `compatmode 8`, and with COMPLVL `mbf21` on a map the wad's MAPINFO defines; `--uzdoom` runs
  the same cases in UZDoom.
