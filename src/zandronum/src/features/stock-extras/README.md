# stock-extras

UZDoom's stock dynamic lights and brightmaps, loaded as UZDoom loads them: `lights.pk3` and `brightmaps.pk3` beside the core pk3, each with one `gldefs` per game under `filter/`. Before this the core pk3 carried Zandronum's DOOMDEFS, HTICDEFS, HEXNDEFS and STRFDEFS, older lights than UZDoom's (LAMP size 56 against 84, no attenuation), and `brightmaps.pk3` was built but never loaded, so a scenario judged against UZDoom differed by its lights alone.

- `wadsrc_lights/static/filter/` is UZDoom's, plus `filter/doom/gldefs.txt` for Skulltag's Doom actors (spheres, grenades, terminator, possession stone), which UZDoom has no lights for.
- `wadsrc_bm/static/filter/` is UZDoom's; the `brightmaps/` images were already the same.
- Doom IWADs file under `doom.id` (uzdoom@8b0dd1376): `iwadinfo.txt` Autonames, the config's autoload sections (features/config-migrate version 3), and a `filter/doom.doom*` fallback for pk3s filed under the old names.
- `autoloadlights` and `autoloadbrightmaps` (default on), `-nolights`, `-nobrightmaps`, `-noextras`, and GAMEINFO `LOADLIGHTS` / `LOADBRIGHTMAPS` decide on a client, as in UZDoom. Shareware IWADs load neither; a dedicated server always loads both, to check clients' copies against its own.
- Both pk3s are engine-owned (features/wad-library) and marked loaded automatically, so a netgame never lists them as PWADs.
- Absent is fine, present must be the stock copy: their protected lumps (GLDEFS) hash apart from the rest, and a server accepts its own checksum with any subset of its extras (`ComputeStockExtraAuthStrings`). A client without them, or with them off, joins; one with an edited copy, such as a light on every player, is refused. Demos record and check the checksum without them. The `netstockextras` scenario checks all of it.

## In-engine hooks

- `d_main.cpp` `AddAutoloadFiles`: `AddStockExtra` loads each pk3 when `ComputeLoadStockExtra` says so.
- `d_main.cpp` `ParseGameInfo`: the `LOADLIGHTS` and `LOADBRIGHTMAPS` keys, kept in `FStartupInfo` (`d_main.h`).
- `features/wadreload/zx_wadreload.cpp` `ResetStartupStateForRestart`: clears both keys for the next GAMEINFO.
- `resourcefiles/resourcefile.cpp` `FilterLumps`: falls back to `ComputeLegacyDoomFilter`'s old name.
- `gameconfigfile.cpp` `DoAutoloadSetup`: the doom.id section renames, via features/config-migrate.
- `network.cpp` `NETWORK_Construct`'s lump authentication: `network_HashStockExtraLump` hashes the extras apart, and `NETWORK_IsAcceptedLumpChecksum` judges a join (`sv_main.cpp`).
- `cl_demo.cpp`: demos write and check `g_lumpsAuthenticationMainChecksum`.
- `CMakeLists.txt`: `add_subdirectory( wadsrc_lights )`; `windows_build_run.ps1` and `mac_build_run.sh` stage `lights.pk3`.
