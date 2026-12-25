# mbf21

MBF21 and DSDHacked support: the DeHackEd extensions, the MBF21 codepointers and MBF's monster AI. Most of the port
lives in place in `d_dehacked.cpp` and `thingdef/thingdef_codeptr.cpp`. This folder holds the pure rules those files
call, and the conformance patch.

## Smart monster move

MBF's `P_SmartMove` (killough 9/98), as UZDoom has it (uzdoom@d15f450fe, 196a4c0b3, c2a2e08f0, with 34dc20451's
hurting floors). A walker with `AVOIDHAZARDS`, or on a level with `compat_avoidhazards`, gives up its direction when a
step puts it under a moving crusher or on a floor that hurts it: always for a serious hazard, 200 times in 256 for a
moderate one. A walker with `STAYONLIFT`, or on a level with `compat_stayonlift`, gives up its direction 230 times in 256
when a step takes it off a lift whose first tag its live target's sector shares. A lift is an active plat, or a sector a
repeatable `Plat_DownWaitUpStay`, `Plat_DownWaitUpStayLip`, `Plat_UpWaitDownStay`, `Plat_UpNearestWaitDownStay` or
type 1 `Generic_Lift` line tags. Like UZDoom, it cannot see lifts that scripts run.

The MBF compatibility preset (`compatmode 5`) sets both bits; `compat_avoidhazard` and `compat_stayonlift` set them alone.
Only the server decides: clients keep walking until the server's `MoveThing` gives the new direction.

## DeHackEd flags that follow the actor

uzdoom@9082ef7d. A bounce DeHackEd gives (a patch's `BOUNCES` bit, or MBF21's `A_AddFlags`) is marked `BOUNCE_DEH`. Its
factors are MBF's, read from the actor's flags when it bounces: 100% with NOGRAVITY, 85% with FLOAT and DROPOFF, 70%
with FLOAT, 45% otherwise, and 50% off walls. Adding or removing MISSILE switches it between Doom's classic flat
bounce and the grenade one. A thinking MBF bouncer that floats may rise to ledges, as `CANJUMP` lets an actor, for as
long as it has those flags. `A_AddFlags` with `BOUNCES` also gives what a patch's `BOUNCES` gives (VULNERABLE,
NOBLOCKMONST, FORCERADIUSDMG, DONTHARMCLASS, no rocket trail), and `A_RemoveFlags` takes it away again.
`A_JumpIfFlagsSet` reads `BOUNCES` as a DeHackEd bounce. Boom's two colour bits set, clear and read the standard
translation they name. A server sends the changed translation; the dropped rocket trail is not sent, since no
command carries an actor's effects.

## Our flags in a DeHackEd patch ("FUA Bits")

`FUA Bits = CLIENTSIDEONLY + FUA_EFFECT` on a thing sets DECORATE flags by name, on top of what the thing's other lines
set, so a patch loaded beside a mod can take its debris off the net without a DECORATE class.

- Names are parted as "Bits" parts its own (spaces, `+`, `,`, `|`); a leading `-` clears one, and `Class.FLAG` names a
  flag of that class. They apply left to right.
- `FUA_EFFECT` is the DECORATE combo (`features/effects`), so a falling effect takes `-NOGRAVITY` after it.
- An unknown name prints a warning and the rest of the line still applies. Other ports skip the line.
- `computation/dehthing_compute`'s `ComputeDehFlagNames` parses it; `d_dehacked.cpp` `PatchThing` applies it. Scenario:
  `fuabits`.

## DeHackEd fixes from UZDoom

- **MBF21 bits:**
  - "MBF21 Bits" clears every MBF21 bit before setting the named ones, so BOSS keeps the splash immunity it implies.
  - BOSS brings NORADIUSDMG with it and takes it away again.
  - HIGHERMPROB is `MinMissileChance` 160 (200 cleared), which the chase code now reads from the actor, so a runtime
    change counts.
- **Codepointer parameters:** `A_JumpIfHealthBelow`, `A_JumpIfTargetCloser` and `A_JumpIfTracerCloser` take their
  functions' full parameter counts, the two distance checks measuring across the ground.
- **Own functions:** `A_RadiusDamage` and `A_NailBomb` are functions of their own. Before, every DeHackEd `A_Explode`
  was queued as a nail bomb, which only the zero misc fields kept from firing nails.
- **Ammo:** a patched weapon whose Fire chain reaches `A_ConsumeAmmo` first keeps its class's ammo use, where zeroing it
  made `A_ConsumeAmmo(0)` fire for free.
- **NOAUTOSWITCHTO:** a weapon flag of its own, never switched to on an ammo pickup. The fist and the chainsaw carry it
  as UZDoom's do.
- **Thing fields:**
  - "Dropped item = 0" takes a class's drops away.
  - A DeHackEd thing drops its items once a death, however often its frames call `A_Fall` (Doom drops them at the kill).
    UZDoom drops them at every call, as a DECORATE class still does here. A resurrected thing drops them again.
  - "Blood color" picks one of MBF21's nine colours.
  - A thing's sound fields reach the last sound.
- **Out-of-bounds lookups:** MBF's `A_Spawn`, `A_PlaySound` and `A_Scratch` look their things and sounds up in range.
- **A_CPosAttack:** a patch's `A_CPosAttack` plays vanilla's fixed chaingunner sound.
- **Missiles:** a patched missile gets NOTELEPORT, ACTIVATEIMPACT and ACTIVATEPCROSS, as `A_AddFlags` MISSILE does.
- **Slams:** with a patch loaded every DeHackEd thing, DSDHacked's too, slams back to idle (RETARGETAFTERSLAM). The
  Lost Soul does so always, as vanilla's did.
- **A_GunFlashTo:** the flash ticks on the tic it starts.
- **COUNTITEM:** `A_AddFlags` and `A_RemoveFlags` with COUNTITEM move the map's item total.
- **Values:** a thing's values are read as signed 64-bit, so "-1" is -1 on every platform where Windows' 32-bit
  `strtoul` wrapped it. A value outside every signed and unsigned int is refused.
- **Crispy Doom's keys:** "Melee threshold", "Max target range" and "Missile chance multiplier" are 16.16.
  "Min missile chance" is a whole number, as Crispy reads it. UZDoom divides it by 65536, so 160 becomes 0 and the
  monster always fires; that is a bug, not ported.
- **GZDoom's keys:**
  - "Projectile pass height" and "Physical height", which must come together.
  - "Tag" and the three obituaries.
  - "Min respawn tics" and "Respawn dice".
- **Health bonus:** a `Misc 0` patch leaves the health bonus's cap to pickup time: DeHackEd's max health, doubled
  unless `compat_dehhealth`.
- **Chainsaw idle sound:** a weapon whose bobbing frame becomes the chainsaw's ready frame (67) gets the idle sound,
  and any other loses it.

## UZDoom over DSDA

Where UZDoom and DSDA-Doom differ, ours follows UZDoom (the user's rule) unless UZDoom's behaviour is plainly wrong.

**Codepointers:**
- `A_MonsterProjectile` and `A_WeaponProjectile` turn the aimed velocity by their pitch with its speed kept. Before, a
  missile at a target above or below climbed at sin instead of tan and flew up to 1.2x its Speed.
- `A_WeaponProjectile` spawns at its sideways offset and autoaims along its angle.
- `A_WeaponBulletAttack` reaches `PLAYERMISSILERANGE`, as the pistol does.
- `A_SpawnObject` skips monsters when massacred and spawns from the drawn feet (floorclip and bob). It reads the
  spawner's missile flag from its class, so a missile's death frames still pass on its shooter.
- `A_MonsterMeleeAttack` uses `CheckMeleeRange(range)`.
- `A_JumpIfTargetInSight` is its own function, the target's visibility counting.
- `A_JumpIfCloser` measures the exact distance across the ground, DECORATE's too.
- `A_FindTracer` takes anything `IsOkayToAttack` passes.
- `A_SeekTracer` turns by whole degrees clamped to 0..90.
- `A_WeaponJump` always rolls.
- A negative spread keeps its sign.

**Ammo:** `A_ConsumeAmmo`, `A_CheckAmmo` and `A_RefireTo` go through the weapon's own `DepleteAmmo` and `CheckAmmo`
for its fire mode. A negative or zero count is the ammo use, never a gift.

**Patches:**
- A DeHackEd jump to frame 0 or to no frame removes its actor or clears its layer (Actor's `Null` state, a tic later);
  `A_HealChase` keeps its fallback to Heal.
- `A_GunFlashTo` to frame 0 clears the flash.
- `NoiseAlert` alerts monsters to the caller's target alone, as UZDoom's `A_NoiseAlert` does, so a player calling it
  wakes nobody. It used to run `A_AlertMonsters`, which alerts to a calling player.
- COUNTKILL leaves a dead monster's total alone.
- DSDHacked things keep `AActor`'s defaults.
- A DeHackEd sound number past the table, in a DSDHacked patch, reaches a placeholder sound named `~dsdhacked/#N`, as
  UZDoom's `DehFindSound` does, so a thing or frame may name it before the `[SOUNDS]` block. A `[SOUNDS]` line gives the
  number's sound record its `DS` lump, a vanilla number's too, so every user of that sound plays the new lump. Before, it
  made a new sound that only the patch's numbers reached.
- A DSDHacked frame past our DEHEXTRA pool (DEHSUPP numbers frames to 15999), which no class owns, keeps its DeHackEd
  number once the patches are applied (`DEH_FrameNumber`, UZDoom's `DehIndex`). A save records it as AActor plus that
  number past 1<<20 (SAVEVER 4556); before, nothing was written and the save could not be read. `P_SetSafeFlash` reaches
  a flash `index` frames past such a frame by number, as UZDoom does; before, it fell back to the first flash frame.
- The legacy netcode sends a thing's or a player layer's frame by DeHackEd number (`SetThingFrameDeh`,
  `SetPlayerPSpriteDeh`, extended commands appended last) where a client would refuse it by class and offset: a frame no
  class owns, or one from a class the thing or weapon does not descend from, which a patch may give. Before, the first was
  not sent and the second was refused with a warning (`ComputeFrameWire`). A snapshot record names such a frame by its DeHackEd number too (`features/net-snapshot`'s
  `statecode_compute`).
- `A_BossDeath` follows UZDoom's MBF21 boss flags (`ComputeBossDeathQualifies`). MAP07 and the `e#m8special` keys answer
  the flags alone, with a replacement taking its replacee's, and the older `baronspecial`-style keys the vanilla type. The
  stock bosses carry the flags, and Doom 1's MAPINFO uses the `e#m8special` keys. A level with only those keys now
  reaches the check, where it returned early before. One class replacing both MAP07 bosses runs both floors.
- ID24's `Pickup message` names a LANGUAGE string, kept as the class's pickup message (`$NAME`), and a weapon given another
  weapon class's message takes that class's tag (`ComputeDehPickupTag`). Legacy of Rust re-skins the plasma rifle and BFG
  with the ID24 Incinerator's and Calamity Blade's messages, so switching to them names those; before, the field was
  unknown and the switch showed Plasma Rifle and BFG 9000. UZDoom reads neither field.
- A patched pickup given the message of an engine item of its kind that no thing number reaches is replaced by that item
  (`ComputeDehStandIn`, `FinishDehPatch`), as a DECORATE `replaces` would, unless a mod already replaced either one. Legacy of
  Rust's plasma rifle, BFG, cell and cell pack become the ID24 Incinerator, Calamity Blade, fuel can and fuel tank. Before,
  `give all` gave both weapons of each pair, and the re-skins ran on cells while the ID24 weapons ran on fuel. UZDoom gives
  both.
- A key a patch touched, which becomes a `DehackedPickup`, is still an automap key with its lock's colour (uzdoom@7b30f9350,
  `ComputeAutomapDrawsKey`). Before, the automap skipped it.
- Once DeHackEd patches add sounds (DSDHacked's placeholders), a map's own SNDINFO is refused, as its reparse of the
  sound table would lose them (uzdoom@2fe0a7c60, `S_LockLocalSndinfo`); the initial parse, a restart's too, unlocks it.
- The DeHackEd tables load once for every patch and unload in `FinishDehPatch` (uzdoom@f1017ef36), so a later patch keeps
  an earlier one's `[SPRITES]` names, and DSDHacked mode stays on once a patch turns it on (until a restart). Before,
  each patch reloaded fresh tables.
- Chex Quest has its own DeHackEd tables (`wadsrc/static/filter/game-chex/dehsupp.txt`, uzdoom@1489a8d85): ours with
  UZDoom's Chex changes applied, the classes Chex replaces Doom's with and the state spans its weapons and monsters split.
  Each changed span was checked against our Chex DECORATE; no Chex IWAD was at hand to run it.
- DECORATE's `+HIGHERMPROB`, a deprecated flag in UZDoom, sets `MinMissileChance` to 160 (200 when cleared), and a
  thing reads back as HIGHERMPROB while its chance is 160 or lower, a DeHackEd one too.
- One rule decides whether a line blocks an actor, UZDoom's `P_IsBlockedByLine` (`ComputeLineBlocks`), for moving,
  sliding and a polyobject's push. Sliding used to ignore floater lines, and a polyobject's push MBF21's land-monster
  lines. UZDoom's DECORATE `+BLOCKASPLAYER` is added: player lines stop such an actor, a missile with it at blocking lines
  too, and ACS traces with `TRF_BLOCKSELF` take it the same way.
- A restart (`wad_reload`, a client's restart for a server's wads) forgets DSDHacked's run-time classes and frames
  (`DEH_ClearDsdTables`) before it frees every run-time class, so the next patches make them again. Before, the next
  patch reused the freed classes.

**Groups:** infighting, projectile and splash groups are stored as written, as UZDoom stores them, so group 0 is no
group; DSDA offset them so that DeHackEd's 0 was a group of its own. A projectile group counts only under normal
infighting, after the friend and TIDtoHate tests, where it stands in for the species test. Before, it overrode every
infighting setting. Saves before 4560 are converted when loaded.

**Kept, as UZDoom's are plainly wrong:**
- `A_MonsterProjectile`'s offset is sideways (UZDoom fixed only the weapon one, cf04ebb774).
- The default weapon melee hits at meleerange plus 20, as UZDoom's own `A_Punch` does.
- The in-sight checks read the fov as the whole cone; UZDoom's own `A_FindTracer` comment says so.
- DSDHacked also switches on for `Patch format = 6`, without which Judgment's sprites go missing.

## UZDoom's DECORATE names and lookups

- **MBF21_* names:**
  - DECORATE and ACS-free mods can call every MBF21 codepointer by UZDoom's `MBF21_` name (`MBF21_SpawnObject` to
    `MBF21_GunFlashTo`, mbf21.zs), with UZDoom's parameters and no defaults.
  - Each name is an alias (`DEFINE_ACTION_ALIAS`) of the `A_` function, so no code is copied.
  - `MBF21_JumpIfHealthBelow`, `MBF21_JumpIfTargetCloser` and `MBF21_JumpIfTracerCloser` take UZDoom's (state, value)
    order, where ours put the value first.
- **A_WeaponAlert:**
  - It is UZDoom's own weapon function (`P_NoiseAlert(self, self)`) and DeHackEd's target, where it was `A_AlertMonsters`.
  - On a firing frame it reuses the shot's own flood through `features/alert-reuse`, so a second alert costs a lookup.
- **Misc fields of 0** (uzdoom@3acc5a272):
  - A 0/0 classic codepointer still gets its parameters: `A_Mushroom` is classic (MSF_Classic), `A_PlaySound` is silent.
  - MBF's `A_Spawn` with misc1 0 spawns nothing, as MBF does, where UZDoom stops the load.
  - `A_Spawn` spends no weapon ammo.
- **Must-exist lookups** (uzdoom@24d57b58c, 3d6664c28):
  - `A_Spawn`, an MBF21 thing argument, `A_RandomJump`'s frame and `Codep Frame` find a DSDHacked thing or frame only if
    a patch made it, where a blank one was made. A missing thing argument spawns nothing; a missing jump is none.
  - "Dropped item" and frame fields still make them.
  - A PWAD's DECORATE class already named `Deh_Actor_N` takes thing N+1's patch (uzdoom@387d74dfb), where a second
    class of the name was made.
- **MBF21 sound arguments:** an unset, 0 or bad sound is no sound (UZDoom's `GetSoundArg`), so `A_WeaponSound` with no
  Args1 is silent rather than the pistol.
- **Text "Doom"** (uzdoom@6cb035b7b): replaces `MUSIC_DOOM` only.
- **Sector bits** (uzdoom@057cc0678): MBF21's death and kill-monsters bits are 0x8000 and 0x10000 internally, as in
  UZDoom (features/sector-damage).

## COMPLVL, compatibility modes and the reserved line flag

- A Doom game's `COMPLVL` lump (`vanilla`, `boom`, `mbf` or `mbf21`, in any case, whitespace around it ignored and
  ending at a NUL) adds that level's compat flags to the game defaults after the base MAPINFO and to every map
  defined by then, the base game's included (uzdoom@a241ab97f8). The sets are UZDoom a8e7a7c9c9's, with
  features/autocompat's and features/compat-rules' flags.
- `compatmode` 7 (MBF strict), 8 (MBF21) and 9 (MBF21 strict) are UZDoom's presets.
  Every preset but Default sets `compat_reservedlineflag`.
- A Doom-format line with bit 11 (0x800) set keeps only its vanilla flags under `compat_reservedlineflag`, so a
  map from an editor that sets that bit loses MBF21's block-land-monsters (0x1000) and block-players (0x2000)
  only when asked; without it the extended flags apply. The Doom translator passes bit 11 on as an internal
  `ML_RESERVEDLINEFLAG` (0x800, inside the activation bits) that the rule always drops.
- `compatibility.txt`'s `reservedlineflag` key sets it for one map.
  - UZDoom's maps take it: Astrostein 1-3, ht.wad MAP31, riii.wad MAP11, cchest2 MAP19 and doomu E2M7.
  - `compat_reservedlineflag` is a console cvar as in UZDoom.

## Files

- `computation/smartmove_compute` — the smart move's rules: which sectors endanger a walker, which lines mark lifts, the
  tag match, and when a walker turns, each roll taken only where MBF's short circuit reaches it.
- `computation/dehflags_compute` — MBF's bounce factors and jumping from the current flags, the bounce type MISSILE
  picks, and the colour bits' levels.
- `dehflags.h` — `GetMBFBounceFactor`, `GetWallBounceFactor` and `CanJump` over an actor.
- `computation/dehweapons_compute` — the ammo use a patched weapon's first attack implies.
- `computation/dehthing_compute` — MBF21's "Blood color" table.
- `computation/bossdeath_compute` — which boss deaths run a level's special, and MAP07's two floors.
- `computation/lineblock_compute` — whether a line blocks an actor.
- `computation/dehframes_compute` — how a save records an unowned DeHackEd frame, and `P_SetSafeFlash`'s choice.
- `computation/dehsound_compute` — where a DeHackEd sound number leads (the table, a placeholder, or nowhere) and the
  placeholder's name.
- `computation/mbf21_flags_compute` — the "MBF21 Bits" mnemonics and bits.
- `computation/dehacked_fields_compute` — DeHackEd thing fields to stored values.
- `computation/dehacked_pool_compute` — DEHEXTRA and DSDHacked numbering.
- `computation/damage_groups_compute` — infighting, projectile and splash groups, and an old save's groups converted.
- `computation/codeptr_compute` — UZDoom's codepointer maths: a missile's velocity turned by a pitch with its speed kept.
  The distance checks compare squares, with no square root (`features/decorate-uzdoom`'s `ComputeCloserThan`).
- `computation/hitscan_spread_compute` — the parameterized bullet attacks' spread.
- `computation/complvl_compute` — the COMPLVL lump's level, and the reserved line flag's rule.
- `conformance/` — a patch that exercises the whole MBF21 and DSDHacked parse surface.

## In-engine hooks (COMPLVL and compatibility modes)

- `g_mapinfo.cpp` `G_ApplyComplevel`, called from `G_ParseMapInfo` after the base MAPINFO.
- `d_main.cpp` `compatmode`: presets 7-9 and the reserved flag in presets 1-4 and 6 (5 sets it beside the MBF
  movement rules).
- `p_xlat.cpp` `P_TranslateLineDef`: `ComputeReservedLineFlags` on the translated flags.
- `wadsrc/static/xlat/doom.txt` and `defines.i`: `lineflag 11 = ML_RESERVEDLINEFLAG`.
- `wadsrc/static/menudef.txt`: the three new compatibility modes.
- `compatibility.cpp` (`reservedlineflag`), `wadsrc/static/compatibility.txt` (its maps), `d_main.cpp`
  (`compat_reservedlineflag`).

## In-engine hooks (UZDoom's DECORATE names and lookups)

- `thingdef/thingdef.h`: `DEFINE_ACTION_ALIAS`.
- `thingdef/thingdef_codeptr.cpp`: the `MBF21_` aliases, `MBF21_JumpIfHealthBelow`, `Mbf21JumpIfCloser` and its two
  callers, `A_WeaponAlert`, and `IsCloser` (shared with `DoJumpIfCloser`).
- `wadsrc/static/actors/actor.txt` and `shared/inventory.txt`: their declarations.
- `d_dehacked.cpp`:
  - the table's `A_WeaponAlert`;
  - `SetDehParams` (no early return, `A_Mushroom`, `A_Spawn`, `A_RandomJump`);
  - `FindState` and `LookupThingType` (`mustexist`);
  - `SetMBF21Params` (sounds, things);
  - `PatchCodePtrs`;
  - `PatchText` ("Doom");
  - `FindOrCreateDsdActor`, which patches a PWAD's class of the thing's `Deh_Actor_N` name instead of making a second.

## In-engine hooks (smart move)

- `p_enemy.cpp`: `P_IsOnLift`, `P_IsUnderDamage`, `P_CheckTags`, `P_SmartMove` and `fua_dev_smartmove` (a dev-mode
  count of its turns); `P_TryWalk`, `A_Wander` and `A_DoChase` move through `P_SmartMove` on the server.
- `p_enemy.h`: `P_SmartMove`.
- `p_spec.cpp`: `P_SpawnSpecials` marks lift sectors.
- `r_defs.h`: `SECF_LIFT`.
- `doomdef.h`: the comments of `COMPATF2_AVOIDHAZARDS` and `COMPATF2_STAYONLIFT`.
- `d_main.cpp`: `compat_avoidhazard`, `compat_stayonlift`, and both bits in `compatmode 5`.
- `thingdef/thingdef_data.cpp`: the `AVOIDHAZARDS` and `STAYONLIFT` rows.

## In-engine hooks (DeHackEd flags)

- `d_dehacked.cpp`: `PatchThing`'s `BOUNCES`, `DEH_ChangeVanillaFlags` and `DEH_CheckVanillaFlags`.
- `p_map.cpp`: `FSlide::BounceWall` and `P_BounceActor` take `GetWallBounceFactor`, `P_BounceActor`'s MBF branch
  `GetMBFBounceFactor`.
- `p_mobj.cpp`: `AActor::FloorBounceMissile`'s MBF branch takes `GetMBFBounceFactor`.
- `p_enemy.cpp`: `P_Move`'s four jump checks take `CanJump`.
- `thingdef/thingdef_codeptr.cpp`: `MBF21_ChangeFlags` sends a changed translation.

## In-engine hooks (DeHackEd fixes)

- `d_dehacked.cpp`:
  - `DEH_ChangeMBF21Flags` and `DEH_CheckMBF21Flags` (BOSS, HIGHERMPROB).
  - `PatchThing` ("MBF21 Bits", "FUA Bits", "Dropped item", "Blood color", sound fields, missile flags).
  - The MBF21 codepointer table.
  - `SetDehParams` (`DehSoundNumber`, `A_Spawn`).
  - `PatchCodePtrs` and `LoadDehSupp` (`A_CPosAttackDehacked`, and RETARGETAFTERSLAM as InfoNames is read).
  - `FindOrCreateDsdActor`.
  - `FinishDehPatch` (`A_ConsumeAmmo`).
  - `DEH_ChangeVanillaFlags` (MISSILE).
- `thingdef/thingdef_codeptr.cpp`:
  - `DoExplode` with `A_Explode`, `A_NailBomb` and `A_RadiusDamage`.
  - `A_GunFlashTo`.
  - `MBF21_ChangeFlags` (COUNTITEM).
- `g_doom/a_possessed.cpp`: `A_CPosAttackDehacked`.
- `p_enemy.cpp`: `SuggestMissileAttack` reads the actor's `MinMissileChance`.
- `p_user.cpp`: `CheckWeaponSwitch` skips NOAUTOSWITCHTO.
- `g_shared/a_pickups.h` and `thingdef/thingdef_data.cpp`: `WIF_NOAUTOSWITCHTO`.
- `wadsrc/static/actors/actor.txt`: `A_NailBomb`, `A_RadiusDamage`, `A_CPosAttackDehacked`.
- `wadsrc/static/dehsupp.txt`: the NailBomb alias removed.
- `wadsrc/static/actors/doom/doomweapons.txt`: the fist's and chainsaw's NOAUTOSWITCHTO.
- `wadsrc/static/actors/doom/lostsoul.txt`: RETARGETAFTERSLAM.

## In-engine hooks (UZDoom over DSDA)

- `thingdef/thingdef_codeptr.cpp`:
  - the MBF21 codepointers named above;
  - `Mbf21InSight`, `Mbf21WholeDegrees` and `A_JumpIfTargetInSight`;
  - `DoJumpIfCloser` (exact distance, compared squared).
- `d_dehacked.cpp`: `SetMBF21Params` (frame 0 to `Null`), the table's `A_JumpIfTargetInSight` and `A_NoiseAlert`, and
  `FindOrCreateDsdActor`.
- `features/net-replication/playerstate.cpp`: `SendWeaponAmmo`, which sends `A_ConsumeAmmo`'s spent ammo.
- `actor.h` and `p_enemy.cpp`: `CheckMeleeRange(range)`.
- `g_shared/a_pickups.h` and `g_shared/a_weapons.cpp`: `DepleteAmmo`'s `forceammouse`.
- `wadsrc/static/actors/actor.txt`: `A_JumpIfTargetInSight`.
- Groups:
  - `d_dehacked.cpp` `DehGroup`;
  - `p_map.cpp` `PIT_CheckThing` (the projectile group in the infighting-0 branch);
  - `p_mobj.cpp` `AActor::Serialize` (saves before 4560);
  - `version.h` (SAVEVER 4560);
  - `features/decorate-uzdoom/computation/decorateprops_compute` (DECORATE's groups as written).
- Boss deaths: `p_enemy.cpp` `A_BossDeath`; the stock bosses' flags in `wadsrc/static/actors/doom/` (fatso, arachnotron,
  bruiser, cyberdemon, spidermaster); `wadsrc/static/mapinfo/doom1.txt`.
- Patched keys: `am_map.cpp` `AM_IsDrawnKey`, `AM_drawKeys` and the dev tool `fua_dev_automapkeys`; `g_shared/a_keys.cpp`
  `OneKey::check`.
- Map-local SNDINFO lock: `s_advsound.cpp` `S_LockLocalSndinfo`, `S_ParseSndInfo` and `S_AddLocalSndInfo`; `s_sound.h`;
  `d_main.cpp`, which counts the sound table around the patches.
- Tables per load: `d_dehacked.cpp` `DoDehPatch`, `LoadDehSupp`, `UnloadDehSupp` and `FinishDehPatch`.
- `+HIGHERMPROB`: `thingdef/thingdef.h` `DEPF_HIGHERMPROB`, `thingdef/thingdef_data.cpp` and
  `thingdef/thingdef_properties.cpp`'s deprecated-flag handlers.
- Line blocking: `p_map.cpp` `P_IsBlockedByLine` (declared in `p_local.h`), `PIT_CheckLine` and `P_SlideMove`'s
  traverse; `po_man.cpp`'s push; `thingdef/thingdef_data.cpp` `BLOCKASPLAYER`; `features/acs-traces` (`Shooter`'s
  `blockedAsPlayer`); `tools/data/flag-bits-snapshot.txt`.
- Frames:
  - `d_dehacked.cpp` `DEH_FrameNumber`, `DEH_FrameByNumber`, their maps built in `FinishDehPatch`, and the dev tool
    `fua_dev_dehframes` (the console player's weapon and flash frames by number);
  - `p_states.cpp` (the save);
  - `g_doom/a_doomweaps.cpp` `P_SetSafeFlash`;
  - `sv_commands.cpp` `SERVERCOMMANDS_SetThingFrame` and `SERVERCOMMANDS_SetPlayerPSprite`, `cl_main.cpp`
    `client_EnterThingFrame` and the two commands' handlers, `protocolspec/spec.misc.txt` and
    `tools/data/protocol-snapshot.txt`;
  - `version.h` (SAVEVER 4556);
  - `d_main.cpp`'s restart, which calls `DEH_ClearDsdTables` before `PClass::ClearRuntimeData`.
- Sounds: `d_dehacked.cpp` `DehFindSound`, `ReplaceSoundName` and `PatchSoundNames`, and `s_sound.h`'s
  `S_FindSoundTentative` declaration.

## Tests

- `computation/*_compute_test.cpp`.
- `fuactl scenarios mbfcompat` (`tools/fuactl/scenarios/mbfcompat.mjs`): a reserved-flag line's block-players flag with
  no COMPLVL, with `compatmode 8`, and with COMPLVL `mbf21` on a map the wad's MAPINFO defines; `--uzdoom` runs the
  same cases in UZDoom.
- `fuactl scenarios mbfsmartmove` (`tools/fuactl/scenarios/mbfsmartmove.mjs`): a walker chases the player down a corridor
  of hurting strips or of tagged lifts, flagged, plain, and plain on a level with the compat flag. `fua_dev_smartmove`
  must count turns for the flagged and compat walkers, none for the plain ones, offline and on a server (the legacy
  netcode and snapshots), whose clients must then hold the dead walker where the server does.
- `fuactl scenarios mbfdehflags` (`tools/fuactl/scenarios/mbfdehflags.mjs`): two missiles a script drops, given
  `BOUNCES` by `A_AddFlags`, must rebound to MBF's factor squared of their drop (plain and FLOAT with DROPOFF). The
  colour bits must give the standard translation and read back, and MISSILE added after BOUNCES must make the bounce
  classic. Checked offline and on a server and its clients, the legacy netcode and snapshots, and at
  snapshot level 3 on each client's mirrors, since a level-3 client holds no legacy actor.
- `fuactl scenarios mbfdehpatch` (`tools/fuactl/scenarios/mbfdehpatch.mjs`): a patch and ACS checks, on the game's own
  side, offline and on a server:
  - BOSS's splash immunity, and HIGHERMPROB not setting MISSILEEVENMORE;
  - a DeHackEd thing's RETARGETAFTERSLAM;
  - a patched missile's three flags;
  - no clip from a zombieman with "Dropped item = 0";
  - a nail bomb's nails hitting a target past its explosion;
  - A_AddFlags COUNTITEM's item total;
  - offline, the player's shells spent by a patched shotgun firing `A_ConsumeAmmo`;
  - HIGHERMPROB reading back on the patched thing and on a DECORATE actor with `+HIGHERMPROB`.

  This branch's tree before the fixes fails every check.
- `fuactl scenarios mbfuzalign` (`tools/fuactl/scenarios/mbfuzalign.mjs`), offline and on a server and its clients:
  - a monster's `A_MonsterProjectile` at the player on a ledge must fly at its Speed;
  - `A_JumpIfCloser` must pass at an exact distance its approximation exceeds;
  - a massacred actor's `A_SpawnObject` must spawn no monster;
  - a DeHackEd jump to frame 0 must remove its actor;
  - the pistol's ready frame patched to NoiseAlert must not wake a listener hidden behind a pillar, the player having no
    target;
  - each client's copy of the server's bolt must match the server's within the wire's quarter units.

  Each check fails on the tree before its fix: the bolt, the closer and frame 0 on the stashed tree, and the massacre and
  NoiseAlert each on a build with that one change undone.
- `fuactl scenarios mbfgroups` (`tools/fuactl/scenarios/mbfgroups.mjs`), offline and on a server: DSDHacked things fire a
  patched missile through `SpawnObject` at a victim of another kind.
  - With "Projectile group = 0" on both, the shot must hurt, group 0 being no group.
  - With a shared group 3, the shot must be spared under normal infighting and must hurt on a `totalinfighting` map.

  The two hurting checks fail on the tree before the change, and the spared one passes on both.
- `fuactl scenarios mbfdehsounds` (`tools/fuactl/scenarios/mbfdehsounds.mjs`), offline and on a server and its clients: a
  DSDHacked thing's "Alert sound = 1000" comes before the `[SOUNDS]` block that names 1000 and 1.
  - The thing's sound must be the placeholder `~dsdhacked/#999`.
  - `soundlist` must show the placeholder with its new lump, and `weapons/pistol` with sound 1's, on MAP01 and on MAP02,
    whose MAPINFO names a SNDINFO of its own.

  All three checks fail on the tree before the change.
- `fuactl scenarios mbfdehframes` (`tools/fuactl/scenarios/mbfdehframes.mjs`), offline and on a server: a thing stands on
  frame 20000, and the plasma rifle's flash is patched to frames 20010 and 20011.
  - The thing must still draw that frame after a save and a reload (offline).
  - The flash, read by `fua_dev_dehframes` while the player fires, must reach both frames.
  - On a server, a script's `SetActorState` to the thing's Death frame 20001 must reach every client's copies on the
    legacy netcode (with snapshots, the server only, as above).

  On a build with the save and the flash changes undone, the reload never reaches the level, and no flash reaches 20011.
- `fuactl scenarios mbfdehrestart` (`tools/fuactl/scenarios/mbfdehrestart.mjs`): DeHackEd thing 600, past the things
  pool so its class is made at run time, stands on frame 20000. Offline it must be there and drawn right after each of
  two `wad_reload`s; on a server and its clients it must be there on all of them.
- `fuactl scenarios mbfbossdeath` (`tools/fuactl/scenarios/mbfbossdeath.mjs`), offline and on a server and its clients: on
  maps whose MAPINFO has only `e1m8special`, a DECORATE monster flagged +E1M8BOSS (MAP01) and the stock Baron (MAP02)
  must each lower the tag 666 floor by dying.
- `fuactl scenarios mbflineblock` (`tools/fuactl/scenarios/mbflineblock.mjs`), offline and on a server and its clients:
  two walkers chase the player out of a zone ringed by player-blocking lines; the plain one must leave and the
  `+BLOCKASPLAYER` one must stay in.
- `fuactl scenarios mbfdehkeys` (`tools/fuactl/scenarios/mbfdehkeys.mjs`), offline and on a server and its clients: a
  patched blue keycard beside an unpatched red one; `fua_dev_automapkeys` must list both, the patched one with a colour.
  Its `snap3` config is level 3, where a client holds both cards only as mirrors.
- `fuactl scenarios mbfdehbounce` (`tools/fuactl/scenarios/mbfdehbounce.mjs`), offline, on a server and, with
  `--uzdoom`, in UZDoom: a patch gives `BOUNCES` to a pool thing, a run-time thing, a thing with a see state of its own
  and the Imp, and only the Imp bleeds. The build before crashes as it loads the patch.
- `fuactl scenarios mbfdehpatches` (`tools/fuactl/scenarios/mbfdehpatches.mjs`), offline and on a server and its clients:
  one DEHACKED lump renames sprite 145 and another gives a thing a frame on it, which must draw the renamed sprite.
- `fuactl scenarios mbfdecnames` (`tools/fuactl/scenarios/mbfdecnames.mjs`), offline and on a server: the `MBF21_` names,
  `A_WeaponAlert` waking a listener out of sight, a `RandomJump` to a frame no patch made, and a PWAD class of a DSDHacked
  thing's name taking the patch. The build before knows none of them.
- `fuactl scenarios mbfdehdrop` (`tools/fuactl/scenarios/mbfdehdrop.mjs`), offline and on a server: monsters whose gib
  sequence calls `A_Fall` twice, in two patched frames or in a patched and a stock one, must each drop one item. One
  raised and killed again must drop a second, and a DECORATE monster calling `A_NoBlocking` twice must drop two. The
  build before drops two for each patched death.
