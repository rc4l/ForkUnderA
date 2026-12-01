# Sector fog density

UZDoom's per-sector fog density (the plan's §4.2): a sector may fog at a density of its own, which beats the level's and the outside
fog's densities and the light-level rule, black fog included, everywhere but in DoomLegacy light mode (4). The sector keeps it halved,
as UZDoom does; 0 leaves the level's rules.

- ACS `SetFogDensity(tag, density)` (ACSF 401): `density / 2`, held to 0..255.
- UDMF `fogdensity`: held to 0..512, then halved, so a map may reach 256.

It is a sector field (`sector_t::FogDensity`, the render copy's too), not part of the interned colormap, carried into each surface's
`FColormap::fogDensity` by `FColormap::FromSector`. A 3D floor band and a height transfer keep the density of the sector the wall or
plane is in, as UZDoom's do. A fuzzy (shadow) sprite in coloured fog is thinned by this density through `ComputeFogDensity`, as
UZDoom's `GetFogDensity`, where GL kept a made-up fade alpha. The legacy `src/gl` renderer does not read it.

Netcode: a features/net-replication family (`kSectorFogDensity`, `SVC2_SETSECTORFOGDENSITY`), so clients and late joiners hold each
sector's density; a clientside script's stays on its client. Saved since SAVEVER 4552.

- `computation/fogdensity_compute.*`: `ComputeAcsFogDensity`, `ComputeUdmfFogDensity`.
- `fogdensity.h`/`.cpp`: `SetFogDensity`, the setter ACS uses.
- `fogdensity_wire_nettest.cpp`: `SVC2_SETSECTORFOGDENSITY`'s bytes.

## Hooks

- `r_defs.h` (`sector_t::FogDensity`, `SectorState::FogDensity`), `features/gamecopy/fields.h` (a Look field of the render copy),
  `features/rendersettings/colormap.h` (`FColormap::fogDensity`, `FromSector`).
- `p_saveg.cpp`/`version.h` (SAVEVER 4552), `p_udmf.cpp`/`namedef.h` (the key), `p_3dfloors.cpp` (a Vavoom water colour clears it, as
  UZDoom's), `p_acs.cpp` (ACSF 401), `features/acs-argcount` (its two arguments).
- The light model: `features/levelmesh/computation/shading_compute.*` (`ComputeFogDensity`'s sector case, `ShadingInput::fogDensity`),
  `sectorlight_compute.*` (the sector light table's word 7), `features/hwrender/diligent/dgshared.h` (`fuaShadeFogDensity`),
  `features/hwrender/computation/sectorlitrecord_compute.cpp`, `features/levelmesh/captureshading.cpp`.
- Change checks: `flatmesh_compute` (`FlatStamp::fogDensity`), `wallcache_compute` (`SectorLook::fogDensity`).
- Fills: `features/surfaces/surfacebuild.cpp` (`BuildDerivedWallLight`'s colormap), `features/levelmesh/flatmesh.cpp`,
  `wallcache.cpp`, `walldecals.cpp`, `features/horizon/horizon.cpp`, `features/sprites/spritebuild.cpp` (and `SpriteDrawLookAt`'s
  shadow alpha), `pspritebuild.cpp`, `features/visibility/viswalk.cpp` (a mirror's sheen, `SameVisplane`).
- `features/net-replication`, `sv_commands.*`, `cl_main.cpp`, `network_enums.h`, `protocolspec/spec.misc.txt`; `mcp_rpc.cpp`
  (`world.sectorstate`'s `fogDensity`).

## Tests

- `node uzdoom/fogdensityparity.mjs`: nine cases' wall, floor, sprite and sky colours against UZDoom's in every shared light and fog
  mode, on Vulkan and OpenGL.
- `fuactl scenarios netsectorfogdensity`: clients and a late joiner hold the densities a server script set;
  `--side lan --cvar fua_debug_netdrop=232/100` leaves the family unsent and fails.
