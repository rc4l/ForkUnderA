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
- sidedef `light_top`, `light_mid` and `light_bottom` light one part each, added to the side's `light`, unless
  `lightabsolute_<part>` makes that part's light stand alone; a 3D floor's face takes the upper's, as in UZDoom.

Every value is parsed by the server and each client from the same map, and map things reach clients as before, so no
netcode changed. A map reset restores float user variables, `friendlyseeblocks` and a floated thing's NOGRAVITY.

## In-engine hooks

- `p_udmf.cpp` `UDMFParser`: `ReadUserKey` (shared with `AddUserKey`), the thing, linedef and sector keys above, the
  friction applied after the sector block, and the namespaces.
- `p_mobj.cpp` `P_SpawnMapThing`: gravity through `ComputeMapThingGravityMode`, health through `ComputeMapThingHealth`,
  `friendlyseeblocks` into `fua_seeBlocks` and its saved copy; `AActor::HandleSpawnFlags`: `MTF_NOCOUNT`.
- `p_setup.cpp` `SetMapThingUserData`: float user variables.
- `p_spec.cpp` `P_TestActivateLine`: `SPAC_Walking` through `ComputeWalkingCrossRefused`.
- `g_game.cpp` `GAME_ResetActorUDMFValues`, `dobject.cpp` `DObject::ResetUserVars`,
  `features/actor-layout/mapresetstate.h`: the reset record's float user variables and `SavedSeeBlocks`.
- `r_defs.h` `side_t`: `TierLights`, `TierAbsolute`, `GetRcPartLight` and the part `GetLightLevel` and `GetRcLightLevel`
  take, applied in `p_sectors.cpp` through `ComputeSidePartLight`.
- `features/surfaces/surfacebuild.cpp` `BuildDerivedWallLights`, one light per part, which the wall cache's bake and
  reshade (`ComputeWallPartSide`, `ComputeSlotSide`), its sector light table entry (`WallLightGuess`), the wall decals
  and `features/visibility/viswalk.cpp`'s mirror sheen read.
- `doomdata.h`: `SPAC_Walking`, `MTF_NOCOUNT`, `FMapThing::health` as a double and `friendlyseeblocks`; `namedef.h`: the
  key and namespace names.
