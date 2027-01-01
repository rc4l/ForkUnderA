# net-replication

What a server sends its clients about the world: the map state only a server writes, sent from one place
when it changes, and the `SERVERCOMMANDS_*` calls game code still makes for everything else.

## The change set

The families are the ones clients never compute for themselves: a sector's flats, colour, fade, gravity,
friction, reflection, scale, rotation, special, each plane's own terrain (ACS `SetSectorTerrain`) and its own damage (features/sector-damage); a line's alpha, the flags clients move and draw by
(`features/net-protocol/lineflags.h`), its six textures, its automap style (`Line_SetAutomapStyle`, features/line-specials) and where its portal leads (`Line_SetPortalTarget`, features/portals); a side's flags. Movers, lights, scrollers and
polyobjects run on clients too and keep their own sends.

- Game code marks the row it changed (`TouchSector`, `TouchLine`, `TouchSide`) where it used to send a
  command, and `SendChanges` at the end of the server's tic sends each touched row's changed families once
  (`ComputeSectorChanges`, `ComputeLineChanges`), whatever touched it and however often.
- A slice of every row is compared each tic too, every row once a second, so a change nobody touched still
  reaches clients and is counted as missed (`net/replication_missed`, `fua_net_replication`, and
  `fua_net_replication_misses 1` prints each). Every netgame scenario fails on a miss, which is how a path that
  forgot to touch is found.
- Where game code sends one command for a whole tag or line id (`Sector_SetColor`, `Sector_SetFade`,
  `Sector_SetRotation`, ACS `SetLineTexture`), it keeps that compact form and notes the family as sent
  (`NoteSentSector`, `NoteSentLine`, `ComputeTakeFamilies`), leaving the row's other families to the change set.
- A joiner gets every family that differs from the level's start (`SendToJoiner`), taken where the old
  `Saved*` baselines are, before any open script runs, and again once the polyobjects marked their sides (`WALLF_POLYOBJ`, after
  `PO_Init`), which every client's own load does too and the change set had counted as a miss. That replaced the join path's own comparisons, which
  sent a sector's gravity, reflection and plane angle to every client on each join, and never sent a sector's
  special or a line's monster, projectile or hitscan blocking at all.

## Actors

A monster or other non-player that takes damage and lives sends its health to every client at the tic's end, once
however many hits it took (`NoteDamaged`, `SendWoundedHealth` from `SendChanges`, `ComputeSendsWoundedHealth`,
`ComputeAddPendingHealth`). Stock Zandronum sends only the death, to save the bytes, so anything a client reads of a
wounded monster's health (a health bar, a client script, `netdiff`) read its spawn health (`farhitscan`).

The map's monster and item totals go to every client at the end of each tic they moved (`SendChangedTotals` from
`SendChanges`, `ComputeTotalsSend`), and to a joiner in its full update (`sv_main.cpp`), since a snapshot client's
mirrors count nothing: a level-3 client that counted them held its totals plus every monster a Survival reset
respawned, whose mirrors came after the reset's totals (`netresettotals`).

A puff goes to the clients through `SendPuff` (`ComputePuffSend`, `ComputeSkipsPuffFor`): `P_SpawnPuff` sends its own,
and a rail sends its endpoint puff only once the puff survived the sky, since a client kept one the server sent and then
took away (`netrailpuff`).

A non-player's death sends its health on its own when the snapshot suppresses the `KillThing` that carried it
(`SendDeathHealth`, `ComputeSendsDeathHealth`, legacy suppression 2), so a client's copy reads the server's dead
health, not the last wounded one (`farhitscan`, `netsync` in snapshot mode).
A counted death sends the map's kill count with it (`ComputeSendsDeathKillCount`), since no client runs the `Die`
that counts it; before, a client's automap and status bar kills stayed at 0 while the server's rose (`netsync`).

A non-player's death goes out with its place whole (`SERVERCOMMANDS_MoveThingExactWhole` from `AActor::Die`): the
exact move used to leave out, or have the client reuse, any coordinate the server had last sent, but a client walks a
monster itself between updates and keeps a walking update's whole-unit coordinates as its last, so corpses lay a unit
off on a flat floor and a step off on narrow stairs (`netmonsterstairs`). A walker killed after stepping onto a higher
floor, before the next tic's `P_ZMovement` raised it there, is first stood on that floor (`ComputeSettledDeathZ`, on a
server only): the raise came after the send, and every client kept the corpse a step low.

At snapshot level 3 no whole exact move goes out for an actor the snapshot carries, as the
client holds only its mirror (`netsuppress`).

A moving non-player that `P_XYMovement` stops dead against a block sends its place and velocity whole
(`SendBlockedStop`, `ComputeSendsBlockedStop`). A joiner whose start is blocked spawns on another and telefrags what
stands there, and the kickback throws the corpse up to 32 units a tic in a random direction. The server's corpse is
still solid inside the joiner, so it stops where it stood. A client whose copy the joiner did not block yet moved it a
tic on the velocity it was sent, then kept that step for good (`netjoinstomp`).

A corpse the server pushes off a ledge (`features/corpse-slide`, `sv_fua_corpseslide`) sends its place and velocity whole
with each push and once it comes to rest (`SendCorpseSlide`): clients never push a corpse themselves, so each copy only
follows what the server sends.

Below snapshot level 3 a client's copy of a non-player, hidden behind the mirror it draws, is what its own movement meets,
and from level 2 that copy runs no states, so a flag or a size an actor's own state changed never reached it: a gate
`A_UnsetSolid` had opened held every player's view back five tics in six, and one `A_SetSolid` had closed let it 60 units in
(`netsolidity`). `StateChangeScope` around each action compares the 14 flag words and the two sizes before and after it, and
`SendStateChanges` tells what changed at the tic's end, a player's own body's to the others alone, as their client runs its
states itself, but for the engine's and a chasing monster's own marks, what the
action told itself, and what a corpse lets go of, which the copy drops as it dies (`ComputeStateChangeTold`).
Around `SetActorProperty` and `fua_SetPointer` it does the same for a script's change, such as a monster's side.

The same copy stands for every other player, so nobody heard another's pain or death cry (`netplayercries`): each client had
played them from its own run of the player's states. `StateSoundScope` around a player's own action tells the other clients
what it played and did not send itself (`ComputeStateSoundOwed`), by the name before the skin, and a client leaves another
player's to that word, so a cry in the first state it is put into isn't played twice. `PlayPlayerCry` does the same for the
cries of `APlayerPawn`'s own movement, diving, surfacing and gasping, which a client's replayed tics leave to its live one.
The cry of `A_PlayerScream` goes by its name too, and each client plays it at the `$volume` of the sound the name stands for
there (`CHAN_SKINVOLUME`), as the player's own always has been, while every other player sound takes the name's own.

## Players

A server script's `SetUserCVar` that changes a player's mod user cvar sends it to every client at once
(`SendUserCVar`), not at the tic's end, so a client script the server starts later in the tic reads the new value.

ACS's `SetSelectedInventory` selects the item on a server as on any machine (`PLAYER_SetSelectedInventory`) and sends it
through `SendSelectedInventory`, which sends only on a server, as `SVC2_PLAYERSETSELECTEDINVENTORY` (`netinvselect`).

## Map rotation

ACS's `SetMapUsedStatus` changes an entry's used status on a server and sends it through `SendMapUsedStatus`
(`rotation.h`), which sends only on a server, so the script asks the network nothing itself; clients read it as
`UPDATE_MAPROTATION_SETUSEDSTATUS` (`netmaprotation`).

## Script translations and effects

A server script's ACS translation range goes to every client and is kept for a joiner (`SendTranslationRange`,
`translations.h`), one record for every range kind (`features/trnslate`); a translation started again with no range
goes out as the identity (`SendTranslationEnd`), and a range the table refused goes nowhere.

A server script's particle (ACS `SpawnParticle`, `features/acs-parity`) is a one-shot effect each client makes
itself: `SendParticle` (`effects.h`) sends it unreliably to each client whose view is within `kParticleSendRange` of it,
at most `kParticlesPerTic` a tic each, counting the rest in `net/particles_unsent`; a joiner gets none.

## Owns

`sv_commands.cpp`, `sv_commands.h`, `network/packetarchive.cpp` and `network/packetarchive.h`.

## Public header

`mapstate.h` for the map state above, `actorstate.h` and `playerstate.h` for actors and players, `translations.h` and
`effects.h` for scripts' translations and particles, and `sv_commands.h` for the rest. Calls to `sv_commands.h` from game
code are counted by `net-sends-through-replication` (`tools/boundary-rules.json`), which may only shrink.

## Files

- `computation/mapstate_compute.{h,cpp}` (the families, what changed, what a compact send covered) with its
  `_test.cpp`.
- `mapstate.{h,cpp}` (the snapshots, the touched rows, the audit, the joiner, `fua_net_replication`).
- `computation/actorstate_compute.{h,cpp}` with its `_test.cpp`, and `actorstate.{h,cpp}` (`NoteDamaged`, `SendWoundedHealth`, `SendChangedTotals`, `SendFloorClip`, `SendThingAngle`, `SendThingProperty`, `SendThingGravity`, `SendFadedAlpha`, `SendThingTranslation`, `SendThingFrame`, `SendDestroyedThing`, `SendThingTid`, `SendThingStringProperty`, `SendSpawnedThing`, `SendSpawnedMovingThing`, `SendSpawnedMissile`, `SendPuff`, `SendModelData`).
- `computation/statechange_compute.{h,cpp}` with its `_test.cpp`, and `statechange.{h,cpp}` (`StateChangeScope`, `SendStateChanges`).
- `computation/statesounds_compute.{h,cpp}` with its `_test.cpp`, and `statesounds.{h,cpp}` (`StateSoundScope`, `PlayPlayerCry`).
- `stateprints.{h,cpp}` (`TellStateBold`, `TellStatePrint`): what an actor's own state prints for everybody, told where snapshots have no client run that state.
- `mapstate.{h,cpp}`'s `SendDarkenedFloor`, for Strife's crystal, whose death sets its sector's light and floor at once (`netstrifeacts`).
- `actorstate.{h,cpp}`'s `SendHiddenFrom` (`FuaSetThingMaster`), for whose view a `+MASTERNOSEE` thing is left out of, and `effects.{h,cpp}`'s `SendTakenLook`, for the picture, alpha, style and roll `A_SpawnItemEx` had a thing take over: both for the old netcode, the snapshots carrying them otherwise (`netspawnlooks`).
- `playerstate.{h,cpp}` (`SendUserCVar`, `SendSelectedInventory`, `SendPlayerSoundClass`, `SendWeaponAmmo`, `SendPlayerArmor`, `SendInventoryAmount`, `SendTakenInventory`, `SendGivenInventory`).
- `rotation.{h,cpp}` (`SendMapUsedStatus`).
- `translations.{h,cpp}` (`SendTranslationRange`, `SendTranslationEnd`) and `effects.{h,cpp}` (`SendParticle`, `PlayLocalSound`, `SendSoundVolume`, `SendSoundPitch`, `SendSoundAt`, `SendCopiedLook`, `SendSpriteOffset`, `SendViewAngles`).

## In-engine hooks

- `p_spec.cpp` `P_SpawnSpecials`: `BeginLevel` beside the `Saved*` baselines.
- `p_interaction.cpp` `P_DamageMobj`: `NoteDamaged` once the target has survived the damage.
- `p_acs.cpp` `DoSetActorProperty` and `features/actor-refs` `SetPointer`: `StateChangeScope` around a script's change.
- `p_mobj.cpp` `AActor::SetState` and `AActor::Tick`'s NoDelay call: `StateChangeScope` around the actor's own action; `sv_commands.cpp`
  `SERVERCOMMANDS_SetThingFlags` and `SetThingSize` report what they told every client to it.
- The same two places: `StateSoundScope`; `s_sound.cpp` `S_Sound` asks it whether a client stays silent and hands it what a server played unsent;
  `sv_commands.cpp` `SERVERCOMMANDS_SoundActor`, `FuaSoundActorAt` and `WeaponSound` report their sends to it.
- `p_user.cpp` `A_PlayerScream`: `CHAN_SKINVOLUME`, which `s_sound.cpp` `S_StartSound` reads where a player sound's name
  becomes the sound itself.
- `p_user.cpp` `UpdateWaterLevel` and `ResetAirSupply`: `PlayPlayerCry`.
- `thingdef/thingdef_codeptr.cpp` `A_PrintBold`: `TellStateBold` (`netclientown`).
- `p_interaction.cpp` `AActor::Die`: `SendDeathHealth` beside the `KillThing` the snapshot may suppress.
- `p_acs.cpp` `SetUserCVar`: `SendUserCVar` when a server script changed the cvar's value.
- `p_acs.cpp` `SetMapUsedStatus`: `SendMapUsedStatus` when a script changed an entry's used status.
- `p_acs.cpp` `SetSelectedInventory`: `SendSelectedInventory` once a script selected a held inventory-bar item.
- `p_acs.cpp` `TRANSLATIONRANGE1` to `5` and `ENDTRANSLATION`: `SendTranslationRange` and `SendTranslationEnd`.
- `features/acs-parity` `SpawnParticle`: `SendParticle` in place of spawning on a server.
- `p_mobj.cpp` `P_HitWater`: `SendFloorClip` when a small splash's SmallClip changed the splash's clip.
- `p_mobj.cpp` `P_XYMovement`: `SendBlockedStop` where a blocked mover that cannot slide stops dead.
- `p_enemy.cpp` `P_SmartMove`: `SendWalkerTurned` when MBF's AI drops a walker's direction (`features/mbf21`).
- `features/corpse-slide` `Tick`: `SendCorpseSlide` with each push off a ledge and when the slide ends.
- `p_acs.cpp` `SetActorProperty`: `SendThingProperty` when a script changed a pawn's `APROP_RejumpDelay`.
- `features/move-record` `Interrupt`: `SendThingFlags`, `SendThingProperty`, `SendThingGravity` and `SendFloorClip` for what an interrupted move put back.
- `thingdef/thingdef_codeptr.cpp` `A_FadeIn`, `A_FadeOut` and `A_FadeTo`: `SendFadedAlpha`, the alpha sent and the snapshot's exact-alpha mark forgotten (`features/net-snapshot`).
- `thingdef/thingdef_codeptr.cpp` `A_SetTranslation`: `SendThingTranslation` once a state changed the actor's translation (`features/trnslate`).
- `p_mobj.cpp` `AActor::Slam`: `SendThingFrame` when a charger enters its class's own `Slam` state (`features/decorate-uzdoom`).
- `features/decorate-methods` `actorchanges.cpp`: `SendThingFrame`, `SendDestroyedThing`, `SendThingTid`, `SendThingStringProperty`, `SendThingFlags`, `SendThingProperty`, `SendFloorClip`, `SendMovedThing`, `SendHealedHealth` and `SendMapTotals` for what the actor-changing methods changed on a server.
- `p_mobj.cpp` `P_SpawnPuff`: `SendPuff` when its caller lets the clients hear of the puff.
- `p_map.cpp` `P_RailAttack`: `SendPuff` for the endpoint puff once it survived the sky.
- `thingdef/thingdef_codeptr.cpp` `A_SetInventory`: `SendInventoryAmount` for a raise and `SendGivenInventory` for a gift; `g_shared/a_pickups.cpp` `P_TakeItemBy` (which ACS `TakeInventory` shares): `SendTakenInventory` (`features/decorate-uzdoom`).
- `g_doom/a_doomweaps.cpp` `A_RadiusDamageSelf`: `SendSpawnedThing` for the flash on the shooter (`features/decorate-uzdoom`).
- `thingdef/thingdef_codeptr.cpp` `A_FireBullets` and `A_CustomBulletAttack`: `SendSpawnedMissile` for a bullet's missile once it is aimed at the puff (`features/decorate-uzdoom`).
- `sv_main.cpp` `SERVER_Tick`: `SendChanges` after `G_Ticker`; the two full updates call `SendToJoiner` between
  `SERVER_UpdateLines` and `SERVER_UpdateSectors`, which keep only the families not here.
- Touches in `p_acs.cpp`, `p_ceiling.cpp`, `p_doors.cpp`, `p_floor.cpp`, `p_lnspec.cpp`, `p_plats.cpp`,
  `p_sectors.cpp`, `p_spec.cpp`, `p_switch.cpp` and `g_game.cpp`'s map reset, where those sends were.
- `sv_commands.cpp`: `SERVERCOMMANDS_SetLineTextureParts` sends the textures a mask names, and
  `SetSomeLineFlags` sends `kClientLineFlags`, which `cl_main.cpp`'s handler replaces whole.
