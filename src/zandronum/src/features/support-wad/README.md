# support-wad

An IWAD's support WAD, loaded after it when found: `id24res.wad` for the id Doom IWADs, which holds the ID24
actors' sprites and sounds (`wadsrc/static/actors/doom/id24`). Ported from uzdoom@a663d9796 and
uzdoom@0432a7b6d.

## Behavior

- `iwadinfo.txt`'s `SupportWAD` names it; the eight id Doom entries name `id24res.wad`, Freedoom none.
- It is looked for beside the IWAD, then in each `IWADSearch.Directories` path, each WAD folder and each Steam
  folder, and the first found loads right after the IWAD.
- `i_loadsupportwad` (on by default) turns it off. A netgame never loads it, since a host names every file: a
  launch with `-host`, `-connect` or `+connect` skips it, and a join that would keep the running engine restarts
  it instead while a support WAD is loaded.

## Code hooks (in-place)

- `d_main.h`: `FIWADInfo::SupportWAD`, `D_SupportWadLoaded`.
- `d_iwad.cpp`: `ParseIWadInfo` reads `SupportWAD`; `IdentifyVersion` adds the WAD; `i_loadsupportwad`.
- `features/wadreload/zx_wadreload.cpp` `RequestReload`: a join restarts while a support WAD is loaded.
- `wadsrc/static/iwadinfo.txt`: the id Doom entries' `SupportWAD`.

## Files

- `computation/supportwad_compute`: whether to load it, where to look, and whether a join may keep the engine.

## Tests

- Unit: `supportwad_compute_test.cpp`.
