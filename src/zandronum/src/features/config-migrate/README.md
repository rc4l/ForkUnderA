# config-migrate

Puts saved settings back to their defaults once, for configs written before this fork changed those defaults, and renames ini sections the fork moved. Archived cvars save their value whatever the default is, so a new default alone never reaches a config that already has the old value saved.

- `[LastRun] Version-fua` is this fork's config version, kept apart from `Version` (GZDoom) and `Version-Zandronum` (Zandronum) so an upstream re-sync never collides with it. A config without it reads as 0.
- `computation/configmigrate_compute.cpp` holds two tables, one row per reset (`{ version, cvar }`) and one per renamed section (`{ version, from, to }`). A new row takes the next version, and the written `Version-fua` is the highest in either table.
- On load, every cvar with a row newer than the config's `Version-fua` goes back to its default, global and per-game cvars alike.

| Version | Cvar | Why |
|---|---|---|
| 1 | `cl_fua_replay` | Instant replay turned default off. |
| 2 | `net_zstd_level` | Packet compression dropped from 12 to 1: with four clients level 12 took ~9% of a server's tic for 7% fewer bytes. |
| 3 | `[doom.doom1.*.Autoload]`, `[doom.doom2.*.Autoload]` renamed to `doom.id.*` | Doom IWADs file under `doom.id` since uzdoom@8b0dd1376, so their autoload sections follow. |
| 4 | `opl_core`, `snd_mididevice` | MIDI plays on FluidSynth with the bundled GeneralUser GS soundfont by default, and the OPL synth uses the Nuked OPL3 core. |
| 5 | `fluid_reverb`, `fluid_chorus` | Music plays through ZMusic, whose FluidSynth effects start off, as in UZDoom. |
| 6 | `r_seamless` | Seamless walls turned default on, as UZDoom's `gl_seamless` is: without its edge splits a T-junction leaves single-pixel cracks. |
| 7 | `sv_autocompat` | Autocompat turned default on, as UZDoom's is: Boom-era Doom maps play as their authors tested them. |
| 8 | `r_lightmode`, `r_fogmode`, `con_scaletext`, `con_virtualwidth`, `con_virtualheight` | UZDoom's defaults: software lighting (8), radial fog, and text scaled by the screen size (features/textscale). Light mode 3 left dark night scenes nearly black, and text stayed 1x at every resolution. |

## In-engine hooks

- `gameconfigfile.cpp` `DoGlobalSetup`: after the global cvars are read, resets the cvars `ComputeConfigResets` lists.
- `gameconfigfile.cpp` `DoGameSetup`: the same resets again once the game's own sections are read, where most archived cvars live, then none for the rest of the run but `ReadNetVars`'.
- `gameconfigfile.cpp` `ReadNetVars`: a server reads its `NetServerInfo` section after `DoGameSetup`, so the server-info resets run once more there, from the saved version.
- `gameconfigfile.cpp` `DoAutoloadSetup`: renames the sections `ComputeConfigRenames` lists, before the autoload sections are generated.
- `gameconfigfile.cpp` `ArchiveGlobalData`: writes `Version-fua`.
- `CMakeLists.txt`: `configmigrate_compute.cpp` in the zdoom source list.

## Tests

- Unit: `computation/configmigrate_compute_test.cpp`.
- Engine: `tools/fuactl/scenarios/configmigrate.mjs` launches with a config saved before and at a reset row, in single player and as a server.
