# config-import

Takes a player's settings and keys from another port's ini: Zandronum, or the GZDoom family (UZDoom, GZDoom,
VKDoom, LZDoom). The old ini is only read.

- **First launch** (no ini of ours): the startup dialog has an import section, and shows even with one IWAD when it
  finds an old ini. The import lands before the game's own setup, so nothing needs a restart.
- **Options → Import settings**, or `fua_import_settings <ini or folder> [untouched]`: a review first, then a copy of the
  current ini beside it (`*-before-import.ini`), then the change. Refused while connected to a server or in a demo. The
  commands are `UNSAFE_CCMD`, so no mod can run them.
- Hidden in a browser, which has no other port's files.

## What comes over

- Any setting whose name (or alias, such as `gl_*` for `r_*`) is one of our saved settings: screen, renderer, mouse,
  sound, HUD, automap, player, and the like.
- Keys, double keys, automap keys and console aliases. A mod's key sections are copied under their own names, loaded or
  not. Keys of ours the old ini says nothing about stay.
- IWAD and WAD folders that still exist.
- A value the player never changed there is left out when our default differs, and listed; `untouched` takes those too.
  `kOldDefaults` holds the old ports' defaults that differ from ours, from Zandronum 3.3 and UZDoom `a8e7a7c9c9`.

Never taken: server settings, passwords, version markers, autoloaded files, settings of retired renderers
(`kDropped`), and sound font or MIDI files named without a full path (`kFileSettings`).

## What is translated

- Mouse: the GZDoom family's two sensitivities become `mouse_sensitivity` and `m_pitch`.
- Its master volume is multiplied into the sound and music volumes.
- `vid_fullscreen` with the window size, `vid_preferbackend`, `gl_texture_hqresize*`, `gl_lightmode` and
  `gl_texture_filter`, whose numbers mean something else here.

## Files

- `zx_configimport.{h,cpp}`: finding, reading and writing the inis, the menu and the console commands.
- `computation/configimport_compute.{h,cpp}`: which port an ini is, what an import changes, the summary and the review.
- `computation/configlocate_compute.{h,cpp}`: where old inis are looked for, their labels, the backup's name.
- `tools/fuactl/scenarios/configimport.mjs`: both kinds of ini through a running engine and a second launch.

## In-place engine edits

- `configfile.{h,cpp}`: `ToConfigText` is public; `SetSectionText`, `ExistedOnDisk`.
- `gameconfigfile.cpp`: `DoKeySetup` keeps our default keys under those a startup import brought.
- `d_iwad.cpp`: an old ini found makes the dialog show; a dialog that imported asks for a rescan.
- `win32/zdoom.rc`, `win32/resource.h`, `win32/i_system.cpp`; `posix/sdl/i_system.cpp`;
  `posix/osx/iwadpicker_cocoa.mm`: each dialog's import section.
- `menu/optionmenu.cpp`, `menu/menu.h`: `M_ReplaceOptionMenuItems`, shared with `features/wad-folders`.
- `features/wad-folders/zx_wadfolders.{h,cpp}`: `ListFolder` is public.
- `wadsrc/static/menudef.txt`: `FUAImportSettings`, `FUAImportReview` and the Options entry.
- `CMakeLists.txt`: the source.
