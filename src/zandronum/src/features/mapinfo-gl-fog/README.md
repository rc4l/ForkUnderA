# mapinfo-gl-fog

**Keyword(s):** fogdensity, outsidefogdensity, skyfog  
**Provenance:** uzdoom@44a087554  **Class:** PORTED

A map's fog densities and the sky's fog strength. Both renderers read them: `features/rendersettings`
parses them (`mapoptions.cpp`) and `gl_SetFogParams` sets them at level start. The `fogdensity`
member of the `gl_renderer` options also starts the options for a map that sets nothing else, which
leaves `brightfog` to the player's `r_brightfog` (see `features/mapinfo-gldata-props`).
