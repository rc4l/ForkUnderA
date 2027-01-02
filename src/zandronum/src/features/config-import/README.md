# config-import

Takes a player's settings and keys from another port's ini: Zandronum, or the GZDoom family (UZDoom, GZDoom,
VKDoom, LZDoom). The old ini is only read.

- **First launch** (no ini of ours): the startup dialog has an import section, and shows even with one IWAD when it
  finds an old ini. The import lands before the game's own setup, so nothing needs a restart.
- **Options → Import settings**, or `fua_import_settings <ini or folder> [untouched]`: a review first, then a copy of the
  current ini beside it (`*-before-import.ini`), then the change. Refused while connected to a server or in a demo. The
  commands are `UNSAFE_CCMD`, so no mod can run them.
- **In a browser**, the page keeps an uploaded ini as it is (`web/ini.js`) and starts the engine on it with
  `-fua_importconfig`. A config another port wrote is then imported into a new one instead of loaded, and our own from
  Windows has its mouse turned to this system's. The dialog and the menu are hidden there.

## What comes over

- Any setting whose name (or alias, such as `gl_*` for `r_*`) is one of our saved settings: screen, renderer, mouse,
  sound, HUD, automap, player, and the like.
- Keys, double keys, automap keys and console aliases. A mod's key sections are copied under their own names, loaded or
  not.
- From Zandronum, weapon slots and the weapon order.
- IWAD and WAD folders that still exist.
- A value the player never changed there is left out when our default differs, and listed; `untouched` takes those too.
  `kOldDefaults` holds the old ports' defaults that differ from ours, from Zandronum 3.3 and UZDoom `a8e7a7c9c9`.

With `-fua_importconfig` the ini comes from another computer, so its screen, renderer, sound device and connection
settings stay behind, and everything else comes over, never changed or not.

Keys: the old port's replace ours. A key it left free stays free, unless one of our own new commands (`fua_`) is on it.

Never taken: server settings, passwords, version markers, autoloaded files, settings of retired renderers
(`kDropped`), and sound font or MIDI files named without a full path (`kFileSettings`).

## What is translated

- Mouse: the GZDoom family's two sensitivities become `mouse_sensitivity` and `m_pitch`, and so does a speed Windows
  saved, which scales motion differently from the other systems.
- Its master volume is multiplied into the sound and music volumes.
- `vid_fullscreen` with the window size, `vid_preferbackend`, `gl_texture_hqresize*`, `gl_lightmode` and
  `gl_texture_filter`, whose numbers mean something else here.

## Files

- `zx_configimport.{h,cpp}`: finding, reading and writing the inis, the menu and the console commands.
- `computation/configimport_compute.{h,cpp}`: which port an ini is, what an import changes, the summary and the review.
- `computation/configlocate_compute.{h,cpp}`: where old inis are looked for, their labels, the backup's name.
- `tools/fuactl/scenarios/configimport.mjs`: both kinds of ini through a running engine and a second launch, and as the
  config of an engine started as the browser page starts it.

## In-place engine edits

- `configfile.{h,cpp}`: `ToConfigText` is public; `SetSectionText`, `ExistedOnDisk`.
- `gameconfigfile.cpp`: `DoKeySetup` merges a startup import's keys with our defaults; the constructor leaves a config
  `-fua_importconfig` imports unloaded.
- `m_misc.cpp`: `M_LoadDefaults` imports that config.
- `d_iwad.cpp`: an old ini found makes the dialog show; a dialog that imported asks for a rescan.
- `win32/zdoom.rc`, `win32/resource.h`, `win32/i_system.cpp`; `posix/sdl/i_system.cpp`;
  `posix/osx/iwadpicker_cocoa.mm`: each dialog's import section.
- `menu/optionmenu.cpp`, `menu/menu.h`: `M_ReplaceOptionMenuItems`, shared with `features/wad-folders`.
- `features/wad-folders/zx_wadfolders.{h,cpp}`: `ListFolder` is public.
- `wadsrc/static/menudef.txt`: `FUAImportSettings`, `FUAImportReview` and the Options entry.
- `CMakeLists.txt`: the source.
