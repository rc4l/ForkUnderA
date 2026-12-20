# defcvars

DEFCVARS lumps, as UZDoom reads them (`d_defcvars.cpp`, first uzdoom@2b05bfed68): an IWAD or engine file sets its own defaults for archived cvars. A default changes the value too while the user has not set the cvar.

```
version 234
set vid_gamma 1.2
r_spriteadjust 0
```

- Only the engine's files and the IWAD may hold one; the first in a PWAD stops the reading with a red message.
- `version` comes first, 219 to 234 (UZDoom's ENGINELASTRUNVERSION at the port). Before 220, names are lower-cased.
- UZDoom renamed `gamma`/`fullscreen` to `vid_gamma`/`vid_fullscreen` at 220. FUA kept the old names, so the new ones map back to them in any version.
- Removed cvars (`cd_drive` before 220, `mouse_sensitivity` and `m_noprescale` before 221) are skipped. UZDoom stops the whole lump at one, which drops every later entry.
- UZDoom's blocklist of machine-bound cvars is refused, case ignored. FUA has no `CVAR_SYSTEM_ONLY`, so `CVAR_NOSET`, `CVAR_PASSWORD`, `CVAR_DEBUGONLY`, `CVAR_FUA_DEV_MODE` and `CVAR_FUA_DIAG_ONLY` cvars are refused in its place. A cvar the config does not keep is skipped.

## Files

- `computation/defcvars_compute.*`: versions, which files may hold a lump, old names, the blocklist and each entry's verdict.
- `defcvars.cpp`: `D_GrabCVarDefaults`, reading the lumps with FScanner.

## In-engine hooks

- `d_main.cpp` `D_DoomMain`: calls `D_GrabCVarDefaults()` right after `Wads.InitMultipleFiles` and `SetMapxxFlag`, as UZDoom does.
