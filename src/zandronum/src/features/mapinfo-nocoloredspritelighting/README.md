# mapinfo-nocoloredspritelighting

**Keyword(s):** nocoloredspritelighting  
**Provenance:** uzdoom@3aa7687d9  **Class:** PORTED

Sprites and decals are lit without the sector's light colour. The map's choice overrides the
player's `r_nocoloredspritelighting` (alias `gl_nocoloredspritelighting`); `features/rendersettings`
parses it (`mapoptions.cpp`) and decides between the two (`computation/mapoptions_compute`).

## Hooks

- `features/levelmesh/walldecals.cpp`: decals drop their colour.
- `features/sprites/pspritebuild.cpp`: the weapon keeps the 3D floor's light without its colour.
