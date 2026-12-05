# mapinfo-emulatemikoportals

**Keyword(s):** compat_emulatemikoportals  
**Provenance:** uzdoom@70ec7b64a  **Class:** GATED

An actor below -32768 lands at its sector's ceiling, as the portal trick in some vanilla maps
expects. The flag is `COMPATF2_EMULATEMIKOPORTALS`, set by MAPINFO, the `compat_emulatemikoportals`
cvar, the compatmode presets, COMPLVL and the per-map compatibility table.

## Code hooks

- `src/zandronum/src/g_mapinfo.cpp` `MapFlagHandlers`: the MAPINFO flag.
- `src/zandronum/src/d_main.cpp`: the cvar and the compatmode presets.
- `src/zandronum/src/compatibility.cpp`: the per-map table's `emulatemikoportals`.
- `features/autocompat/autocompat.cpp`: `P_ZMovement` asks it through `ComputeMikoportalWraps`.
