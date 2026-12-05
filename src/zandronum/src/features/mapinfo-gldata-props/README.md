# mapinfo-gldata-props

**Keyword(s):** brightfog, skyrotate, skyrotate2, lightmode, notexturefill, pixelratio, lightadditivesurfaces  
**Provenance:** uzdoom@65e7b6dfa  **Class:** PORTED, except lightadditivesurfaces (PARSE-ONLY)

A map's renderer choices, parsed in `features/rendersettings/mapoptions.cpp` and read into `glset` at
level start:

- `brightfog`: fog does not darken bright sprites and the weapon. Unset, it is -1 and the player's
  `r_brightfog` decides, as UZDoom's `level_info_t` does; a map takes `defaultmap`'s value.
- `lightmode`, `notexturefill`: the map's choice over the player's setting
  (`computation/mapoptions_compute`).
- `skyrotate`, `skyrotate2`: the axes the skies turn about.
- `pixelratio`: the pixel stretch the view is drawn at.
- `lightadditivesurfaces` is logged once as parsed but not wired (`ZXUnhandledMapKeys[]` in
  `g_mapinfo.cpp`).

## Hooks

- `features/rendersettings/mapoptions.cpp`: `FGLROptions`, whose `Clone()` copies every option, so a map
  keeps what `defaultmap` set.
- `mcp_rpc.cpp` `sim.tic` reports `mapbrightfog` and `brightfog` for the `mapinfothings` scenario.
