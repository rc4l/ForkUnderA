# Sector glow

UZDoom's per-plane glow (the plan's §4.1): a floor or ceiling may glow a colour of its own over a height, which lights the walls near
it and, for a floor, the sprites and the weapon standing in it, as a GLDEFS-glowing flat does. A plane's `GlowColor` of 0 takes its
flat's GLDEFS glow, `0xffffffff` none whatever the flat, anything else that rgb up to `GlowHeight`.

- ACS `SetSectorGlow(tag, plane, r, g, b, height)` (ACSF 400): an `r` of -1 turns the glow off; black is 0 and gives back the flat's
  glow, as in UZDoom.
- Specials 277 `Sector_SetFloorGlow` and 278 `Sector_SetCeilingGlow` (tag, height, r, g, b): a negative height turns it off.
- UDMF `floorglowcolor`, `floorglowheight`, `ceilingglowcolor`, `ceilingglowheight`.

Each plane's glow stands on its own: UZDoom lets a floor override with no height drop the ceiling's glow from the walls too, which we
don't copy. A script changing a glow every tic re-bakes that sector's walls every tic, as an animated flat does.

Netcode: a features/net-replication family (`kSectorGlow`, `SVC2_SETSECTORGLOW`), so clients and late joiners hold each plane's glow;
a clientside script's stays on its client. Saved since SAVEVER 4551.

- `computation/sectorglow_compute.*`: `ComputePlaneGlow` (one plane's glow over its flat's), `ComputeAcsGlowColor`, `ComputeSpecialGlowColor`.
- `sectorglow.h`/`.cpp`: `PlaneGlowOf` (every renderer's reader, on the live sector or its render copy) and `SetSectorGlow`.
  Every sprite lane reads `PublishedPlaneGlow` instead, since a flat's first glow read loads its picture and writes the
  texture (two lanes doing it at once crashed ZDCMP2's camera screens): each flat's glow by texture index as the main
  thread's `PublishPlaneGlow` read it (`ComputeSameFlatGlow` skips one already published), let go when the textures
  are deleted; an actor on a flat not yet published goes to the main thread. The `texture/glow_color` seam (main only)
  marks that first read.
- `sectorglow_wire_nettest.cpp`: `SVC2_SETSECTORGLOW`'s bytes.

## Hooks

- `r_defs.h` (`sector_splane_t::GlowColor`, `GlowHeight`), `p_saveg.cpp`/`version.h` (SAVEVER 4551), `p_udmf.cpp`/`namedef.h` (the keys).
- `p_acs.cpp` (ACSF 400), `features/acs-argcount` (its six arguments), `p_lnspec.cpp`/`actionspecials.h` (277, 278).
- `textures/texturemanager.cpp` (`DeleteAll`: `ForgetPublishedGlows`).
- `features/gamecopy/gamecopy.cpp` (`ChangePlane`: a glow change re-bakes the walls round the plane).
- Readers: `features/levelmesh/wallcache.cpp` (`BakeWallGlow`), `features/sprites/spritebuild.cpp` and `pspritebuild.cpp` (the floor's glow
  on sprites and the weapon) and `features/gldefs/glow.cpp` (`gl_CheckSpriteGlow`).
- `features/net-replication`, `sv_commands.*`, `cl_main.cpp`, `network_enums.h`, `protocolspec/spec.misc.txt`; `mcp_rpc.cpp`
  (`world.sectorstate`'s `glow`).

## Tests

- `node uzdoom/glowparity.mjs`: seven cases' wall and post colours against UZDoom's on Vulkan and OpenGL; the build before fails all but
  the two flat-glow cases.
- `fuactl scenarios glowlanes`: a camera's screen shows candles on eight glowing flats from the first frame, and only the
  main thread reads a flat's glow; the build before has the sprite lanes read all eight.
- `fuactl scenarios netsectorglow`: clients and a late joiner hold the glows a server script set;
  `--side lan --cvar fua_debug_netdrop=232/99` leaves the family unsent and fails.
