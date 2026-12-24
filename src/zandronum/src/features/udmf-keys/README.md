# features/udmf-keys

UDMF keys UZDoom reads that the loader dropped or misread, each brought to what UZDoom does with it:

- thing `health` is a factor, so `0.5` halves the class's health; it was read as an int, and `0.5` became 0 and spawned a corpse.
- thing `gravity = 0` floats the thing (NOGRAVITY, gravity 0); it used to clear NOGRAVITY and drop it.
- thing `user_*` keys set float user variables too, with the value as written; only int ones were set before.
- thing `nocount` takes the thing out of the kill and item counts.
- thing `friendlyseeblocks` sets how far a friendly monster looks, as `APROP_FriendlySeeBlocks` does.
- linedef `walking` counts a cross only by something on its ground (the ceiling for a `+REVERSEGRAVITY` actor) or standing on another thing.
- sector `heightfloor` / `heightceiling` keep their fraction, and refuse a height 16.16 cannot hold, as `CheckCoordinate` does vertices.
- sector `floor_reflect` / `ceiling_reflect` set the plane reflection `Sector_SetPlaneReflection` sets.
- sector `frictionfactor` turns the sector's friction on, as `Sector_SetFriction` does, and `movefactor` overrides its pace.
- the `dsda` and `eternity` namespaces read as `zdoom`.
- sector `noattack` stops monsters in it starting a melee or missile attack, with UZDoom's bit (2048), which `Sector_ChangeFlags` sets too.
- a thing placed dead (`health = 0`) dies a tic after the level is set up through the `DieFromSpawn` state, as UZDoom's does, not
  during the spawn, where its death special would run on a level not yet up.
- sector `color_floor`, `color_ceiling`, `color_walltop`/`color_wallbottom` (a gradient down the walls when they differ),
  `color_sprites` and `coloradd_floor`, `coloradd_ceiling`, `coloradd_walls`, `coloradd_sprites` colour each surface's texel
  as UZDoom's `getTexel` does: the added colour first, then the material colour. Walls take the front sector's, flats their
  plane's (a 3D floor face its model's, a height transfer its control sector's material colours), sprites, models, particles
  and the weapon their sector's unless fullbright, and decals the wall's sprite colour. A surface with none keeps an empty
  tint slot, so it draws as before at no cost; a sprite in a coloured sector leaves the tic stream and the packed sprite path.
- sidedef `uppercolor_<part>`, `lowercolor_<part>`, `useowncolors_<part>`, `coloradd_<part>`, `useowncoloradd_<part>`,
  `nogradient_<part>`, `flipgradient_<part>` and `clampgradient_<part>` (top, mid, bottom) give a wall part colours of its own
  over its sector's, as UZDoom's `GetSpecialColor` and `GetAdditiveColor` do: a part colour turns its own colours on, an unset
  lower one turns the gradient off, and a clamped gradient on a two-sided line spans only its part (a 3D floor's face reads
  the middle's). Sector and sidedef colours live in a table each, `udmfcolors.h`, holding only the sectors and sidedefs that
  set them, so the rest carry nothing; a gradient's planes ride in its wall piece's flood terms, which a wall never uses, and
  the vertex shader works out the gradient only for a piece whose tint marks one.
  One difference is kept on purpose: a part using its own colours with `uppercolor_` unset is black, as in UZDoom on a solid
  wall, where UZDoom, multiplying by the unset colour's zero alpha too, also leaves a masked or translucent part invisible.
- sidedef `light_top`, `light_mid` and `light_bottom` light one part each, added to the side's `light`, unless
  `lightabsolute_<part>` makes that part's light stand alone; a 3D floor's face takes the upper's, as in UZDoom.
- linedef and sector `noskywalls` leave out the sky walls raised above or below a line into that sector, and linedef
  `drawfullheight` keeps the other side's planes from cutting its upper and lower, so with both a structure stands
  through a lower sky at its full height, as in UZDoom.

Every value is parsed by the server and each client from the same map, and map things reach clients as before, so no
netcode changed. A map reset restores float user variables, `friendlyseeblocks` and a floated thing's NOGRAVITY, puts a
respawned thing's health back once its spawn flags ran (a `doublehealth` thing came back at 8 times its class's health), keeps
the start health a `health` factor gave it, and kills a thing placed dead again; its death reaches clients through `Die`.

## In-engine hooks

- `p_udmf.cpp` `UDMFParser`: `ReadUserKey` (shared with `AddUserKey`), the thing, linedef and sector keys above, the
  friction applied after the sector block, and the namespaces.
- `p_mobj.cpp` `P_SpawnMapThing`: gravity through `ComputeMapThingGravityMode`, health through `ComputeMapThingHealth`,
  `friendlyseeblocks` into `fua_seeBlocks` and its saved copy, a thing placed dead to `P_DieFromSpawn`;
  `AActor::HandleSpawnFlags`: `MTF_NOCOUNT`.
- `wadsrc/static/actors/actor.txt`: the `DieFromSpawn` state; `thingdef_codeptr.cpp`: its `A_fua_DieFromSpawn`.
- `p_enemy.cpp` `AActor::CheckMeleeRange`, `P_CheckMeleeRange2`, `P_CheckMissileRange`: `SECF_NOATTACK`.
- `p_setup.cpp` `SetMapThingUserData`: float user variables.
- `p_spec.cpp` `P_TestActivateLine`: `SPAC_Walking` through `ComputeWalkingCrossRefused`.
- `g_game.cpp` `GAME_ResetActorUDMFValues`, `GAME_FinishResetSpawn`, `dobject.cpp` `DObject::ResetUserVars`,
  `features/actor-layout/mapresetstate.h`: the reset record's float user variables, `SavedSeeBlocks`, `SavedDiesAtSpawn`
  and the start health.
- `udmfcolors.h` the sector and sidedef colour tables, filled by `p_udmf.cpp` and cleared by `p_setup.cpp` `P_FreeLevelData`;
  `r_defs.h` `SECF_TRANSFERCOLORS`; `features/fakeflat` `CopyColors`; `features/levelmesh` `BakeWallColors`
  (`wallcache.cpp`), `BakeOnePlane` (`flatmesh.cpp`), the wall decal colour (`walldecals.cpp`) and `CaptureSurfaceColors`/
  `CaptureSpriteColors` (`captureshading.cpp`); `features/sprites` `spritebuild.cpp` (sprites, models, particles, the tic stream's
  `SpriteSectorColored`) and `pspritebuild.cpp` (weapon layers and HUD models); the scene vertex shader's per-corner
  gradient fraction (`vGlowDist.z`, as UZDoom's `gradientdist.z`, from the flood terms), its `fuaTexMode` and the 2D shader through
  `fuaSurfaceColor` (`dgshared.h`).
- `r_defs.h` `side_t`: `TierLights`, `TierAbsolute`, `GetRcPartLight` and the part `GetLightLevel` and `GetRcLightLevel`
  take, applied in `p_sectors.cpp` through `ComputeSidePartLight`.
- `features/surfaces/surfacebuild.cpp` `BuildDerivedWallLights`, one light per part, which the wall cache's bake and
  reshade (`ComputeWallPartSide`, `ComputeSlotSide`), its sector light table entry (`WallLightGuess`), the wall decals
  and `features/visibility/viswalk.cpp`'s mirror sheen read.
- `features/surfaces/surfacebuild.cpp` `HeightsAt` (`WallHeights::drawFullHeight`, read by `ComputeUpperSpan` and
  `ComputeLowerSpan`) and `features/visibility/viswalk.cpp` `DeriveSkyWalls` (`ComputeBackDrawsNoSky`).
- `doomdata.h`: `SPAC_Walking`, `MTF_NOCOUNT`, `ML2_NOSKYWALLS`, `ML2_DRAWFULLHEIGHT` (map-only, so neither the network nor a
  savegame carries them), `FMapThing::health` as a double and `friendlyseeblocks`; `r_defs.h`: `SECF_NOATTACK`,
  `SECF_NOSKYWALLS`; `namedef.h`: the key, namespace and state names.
