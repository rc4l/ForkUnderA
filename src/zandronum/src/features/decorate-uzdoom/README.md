# features/decorate-uzdoom

UZDoom's DECORATE features ours lacked that need no new netcode: the expression math builtins and actor queries,
the fields UZDoom's DECORATE reads, float user variables, the parameters UZDoom added to shared functions, new
jump and setter functions, and class properties. Ported from UZDoom `62afe5f0a9` (`uzdoom@62afe5f0a9`), which
compiles DECORATE onto its ZScript VM; each is rewritten in C++ from its ZScript or native source.

## What it adds

| Area | Added |
|---|---|
| Expression math | `Min`, `Max` (int when every argument is), `Clamp`, `Floor`, `Ceil`, `Round`, `Exp`, `Log`, `Log10`, `Tan`, `ASin`, `ACos`, `ATan`, `ATan2`, `VectorAngle`, `SinH`, `CosH`, `TanH`, `deltaangle`, `absangle`, `Normalize180`, `BobSin`, angles in degrees |
| Actor queries | `CountInv`, `GetCVar`, `GetDistance`, `GetAngle`, `GetZAt`, `GetSpawnHealth`, `GetGibHealth`, `GetMissileDamage`, `GetCrouchFactor`, `CountProximity`, `GetPlayerInput`, `OverlayX`, `OverlayY`, `OverlayAlpha`, `GetCVarString`, `GetSpriteAngle`, `GetSpriteRotation`, `CheckInventory`, `CheckArmorType`, `CheckIfSeen`, `CheckSightOrRange`, `CheckRange`, `CheckLOF`, `CheckIfTargetInLOS`, `CheckIfInTargetLOS`, `CheckProximity`, `CheckBlock`, `CheckMeleeRange`, `CheckMissileRange`, `CheckKeys`, `CheckLocalView`, `GetAge`, `GetLevelSpawnTime`, `GetTag`, `GetSpecies`, `PlayerNumber`, `CountsAsKill`, `isFrozen`, `GetGravity`, `GetDefaultSpeed`, `AccuracyFactor` |
| Strings and states | `==` and `!=` on strings by text and on names regardless of case; a string parameter given by a call; `state("Label")`, `state(N)`, `ResolveState`; a jump target given as an expression |
| Readable fields | `threshold`, `DefThreshold`, `FloatSpeed`, `tics`, `gravity`, `floorclip`, `bouncefactor`, `wallbouncefactor`, `bouncecount`, `DamageFactor`, `DamageMultiply`, `MaxStepHeight`, `MaxDropOffHeight`, `projectilepassheight`, `PainThreshold`, `Friction`, `meleethreshold`, `maxtargetrange`, `DesignatedTeam`, `lastpush`, `lastbump`, `weaponspecial`, `StartHealth`, `PoisonDamage`, `PoisonDuration`, `PoisonPeriod`, `skillrespawncount`, the Actor fields under "Field, flag and global reads", `b<FLAG>`, `gametic`, `multiplayer`, `consoleplayer`, `GameTicRate`, `demoplayback` |
| User variables | `var float`, float arrays, `A_SetUserVarFloat`, `A_SetUserArrayFloat`; ACS reads and writes a float one as 16.16 |
| Parameters | `src`, `inflict` on `A_Damage*` and `A_Kill*`, `DMSS_INFLICTORDMGTYPE`; `damagetype`, `nailrange`, `XF_EXPLICITDAMAGETYPE`, `XF_NOSPLASH` on `A_Explode`; `noz` on `A_JumpIf*Closer`; `usezero` on `A_SetScale`; `SXF_ISTARGET`, `SXF_ISMASTER`, `SXF_ISTRACER`; `local` on `A_Log`, `A_LogInt`; the `CHF_` turn, idle and look flags on `A_Chase` and `A_Wander`; `XF_THRUSTZ`, `XF_THRUSTLESS`, `XF_NOALLIES`, `XF_CIRCULAR`, `XF_CIRCULARTHRUST` on `A_Explode`; `RTF_THRUSTZ`, `RTF_CIRCULARTHRUST` and `species` on `A_RadiusThrust`; `RF_` flags on `A_Raise*` and `Thing_Raise`; `drop` on `A_NoBlocking`; `filter`, `species`, `mindist`, `limit` and `RGF_INCLUSIVE` to `RGF_EITHER` on `A_RadiusGive`; `traceang` on `A_Tracer2`; `BFGF_MISSILEORIGIN`, `BFGF_HURTSOURCE` and the shooter's species on `A_BFGSpray`; `offsetforward` on `A_CheckLOF`; `autoswitch` on `A_ReFire`; `SWF_SELECTPRIORITY` on `A_SelectWeapon`; `lifestealmax`, `armorbonustype`, `CPF_STEALARMOR`, `meleesound`, `misssound` on `A_CustomPunch`; `jumpto` on `A_M_Refire`; `gibtype`, `zofs` on `A_TossGib`; `WRF_ALLOWUSER1` to `WRF_ALLOWUSER4` on `A_WeaponReady`; `spiraloffset`, `limit` on `A_RailAttack` and `A_CustomRailgun`, `veleffect` on `A_CustomRailgun`; `missile`, `spawnheight`, `spawnofs_xy` on `A_FireBullets` and `A_CustomBulletAttack`; `A_Face*`'s pitch sign and short-caller height; `alpha2` on `A_SetBlend`; `amount` on `A_DropInventory`; `startTime` on `A_StartSound` and `A_StartSoundIfNotSame` |
| Functions | `A_CheckSpecies`, `A_CheckProximity`, `A_CheckBlock`, `A_JumpIfHigherOrLower`, `A_SetSpecies`, `A_SetFloatSpeed`, `A_SetPainThreshold`, `A_LogFloat`, `A_RaiseSelf`, `A_SetInventory`, `A_SetChaseThreshold`, `A_Morph`, `A_RadiusDamageSelf`, `A_PainShootSkull`, `A_CheckForResurrection`, `A_SetFriendly`, `A_ChangeCountFlags`, `A_ChangeLinkFlags`, `A_SetRenderStyle`, `A_FaceMovementDirection`, `A_StopSounds`, `A_StopAllSounds`, `A_SoundVolume`, `A_SoundPitch`, `A_StartSoundIfNotSame`, `A_WeaponOffset`, `A_SetMugshotState`, `A_CopySpriteFrame`, `A_SprayDecal`, `A_SpriteOffset`, `A_SetViewAngle`, `A_SetViewPitch`, `A_SetViewRoll`, `A_SetSpriteAngle`, `A_SetSpriteRotation`, `A_SetVisibleRotation`, `A_OverlayRotate`, `A_OverlayPivot`, `A_OverlayPivotAlign`, `A_OverlayVertexOffset`, `A_OverlayTranslation`, `A_fua_ResetTranslation` (ours) |
| Properties | `Threshold`, `DefThreshold`, `InfightingGroup`, `ProjectileGroup`, `SplashGroup`, `MissileChanceMult`, `SelfDamageFactor`, `StealthAlpha`, `FriendlySeeBlocks`, `MinRespawnTics`, `RespawnDice`, `SpriteAngle`, `SpriteRotation` |
| Constants | `GAF_`, `GZF_`, `INPUT_`, `MODINPUT_`, `CPXF_`, `CBF_`, `MISSILERANGE`, `PLAYERMISSILERANGE`, `RDSF_BFGDAMAGE`, `WRF_ALLOWUSER1` to `WRF_ALLOWUSER4`, `RGF_NORANDOMPUFFZ`, `FBF_PUFFTARGET`, `FBF_PUFFMASTER`, `FBF_PUFFTRACER`, `CBAF_PUFFTARGET`, `CBAF_PUFFMASTER`, `CBAF_PUFFTRACER`, `FLAG_NO_CHANGE`, `FMDF_`, `STYLE_AddStencil`, `STYLE_AddShaded`, `CPSF_NOSPRITE`, `CPSF_NOFRAME`, `PSPA_`, `WOF_RELATIVE`, `WOF_ZEROY`, `PSPF_PIVOTPERCENT` and UZDoom's `PSPF_` values |

- A field a mod's global constant shares a name with now resolves to the field, as in UZDoom; none of the user's mods
  define one.
- The class properties are class metadata, read where they apply (`classprops.h`), so the actor grows no field and saves
  keep their format. `DefThreshold` is the exception: `A_SetChaseThreshold` sets it per actor, so it is an actor field
  as in UZDoom, 100 from `Actor`'s defaults, saved from SAVEVER 4562 (an older save takes its class's). The MBF21 groups go into the fields our DEHACKED fills: `0` is no group as in UZDoom, a positive
  group is the one DEHACKED stores for that number, and `ProjectileGroup -1` is groupless.
- A float user variable's doubles sit on an 8-byte boundary; saves write them as doubles, which only a float variable of
  that name reads back. A map's UDMF `user_` keys still set int variables only.
- Jumps that read pointers or other actors run on the server (or for a client's own actors) and send the new state, as
  `A_JumpIfCloser` does.
- `A_SetTranslation("None")` (and `""`, which DECORATE hands over as `None`, as UZDoom's DECORATE does) clears the
  translation; `A_fua_ResetTranslation()` restores the class's, which UZDoom's DECORATE cannot ask for.
- An unknown function in a DECORATE expression is a script error. It crashed while resolving.
- A string literal is a name, as UZDoom's DECORATE makes it, so two compare regardless of case, and a string from
  `GetCVarString` compared with one is made a name as UZDoom does, also regardless of case; two strings compare by
  text, case and all (`ComputeEqualityKind`, `ComputeTextEquals`, `ComputeNameTextEquals`, uzdoom@62afe5f0a9). A
  string parameter takes a call's string, which UZDoom's DECORATE refuses; a bare word stays the text it always was.
- A jump target that is no quoted label (uzdoom@db9f4c1385) is a state as it is, or a frame offset from the jumping
  frame: a constant one placed when the class's states are, any other counted when it runs and held to 0..32767
  (`CreateJumpOffset`, `ComputeStateByOffset`). `state(N)` counts the same way.
- A jump to a label the actor lacks goes nowhere, as in UZDoom, which says nothing; ours prints it once per class and
  label until the classes load again (`ComputeMissingJumpText`).
- `States(Actor, Overlay, Weapon, Item)` names who a block's states run for, else a weapon's run for the weapon and a
  CustomInventory's for the item, as UZDoom's `DefaultStateUsage`. In such a state self is the player, so a variable
  only the weapon or item declares warns as UZDoom's `FxIdentifier` does, and reads checked: the declared slot when self
  is of the class, else self's own variable of that name and shape, else zeros, never the weapon's offset on the player
  (`computation/stateusage_compute`). UZDoom also stops loading when a weapon or pickup chain reaches such a read.
- `self`, `invoker` and `stateinfo` are UZDoom's action pointers: true when set, compared with `==` and `!=`, held by
  `CallAction` for the action it runs (`actioncontext.h`). Ours also reads them in any expression, not only a `{ }`
  block, and through a `.`, so `invoker.user_x` is a weapon's or item's own variable, read and written, and
  `stateinfo.mStateType` and `mPSPIndex` are UZDoom's numbers; UZDoom's DECORATE stops loading at the `.`.

`A_CheckBlock`'s `CBF_DROPOFF` still tests lines and actors, since our `P_CheckMove` takes no `PCM_` flags. `GetZAt`
does not pass through portals.

## Chasing, explosions and raising

- `A_DoChase` and `A_Wander` read their `CHF_` flags through `ComputeChaseRules`; internal callers of `A_Wander` call
  `DoWander` with no flags, since an action called through `CALL_ACTION` has no parameter list. `CHF_STOPIFBLOCKED`
  rolls a new move count after an attack, on the server alone, as the move count is the server's to keep.
- `P_RadiusAttack` reads the `RADF_` flags through `ComputeRadiusRules` once per blast and takes a species. The
  species test reads `GetSpecies`, so an actor with no `Species` matches its class's own, where UZDoom's raw field
  matches only once something has looked it up. A `+DONTTHRUST` actor takes no push, as in UZDoom. Explosions already
  run on the server and send each thing's velocity.
- `P_Thing_Raise` takes UZDoom's `RF_` flags (`ComputeRaiseRules`). The raiser's side passes only with
  `RF_TRANSFERFRIENDLINESS` (uzdoom@a8d4d45e89), and the server sends the raised thing's flags when it does.
  `Thing_Raise`'s second argument is those flags, as in UZDoom, so `Thing_Raise(tid, 1)` still checks for room.
  `Thing_Raise(0)` with no activator now raises nothing where it crashed.
- `A_RadiusGive` picks its receivers through `ComputeRadiusGiveCandidate` and `ComputeRadiusGiveInRange`, as UZDoom
  does, but still measures from the caller's centre, as UZDoom did before its float port, and never gives to a
  spectator. A class that is not an item now gives nothing where it crashed.

## Weapons and missiles

- `A_Tracer2` turns through `ComputeTracerTurn`, and `A_BFGSpray` skips a ray's target through `ComputeBfgSpraySkips`,
  testing the shooter's species (uzdoom@85449a6b8a) and, with `BFGF_MISSILEORIGIN`, aiming and hurting from the ball.
- `A_CustomPunch` and `A_Saw` steal through `P_StealLife`: health as before, or with `CPF_STEALARMOR`/`SF_STEALARMOR` an
  `armorbonustype` scaled to the steal, whose armour the server sends at once (`SendPlayerArmor`).
- `A_Saw`'s `SF_NORANDOMPUFFZ` (uzdoom@ffb4c52c96) keeps its puff at the hit's height (`ComputeSawLineAttackFlags`), the
  spread cheat's two extra cuts too.
- `A_CustomPunch`'s sounds go through `ComputePunchSound`, and `A_SelectWeapon`'s choice through `ComputeSelectWeapon`.
- `A_WeaponReady` allows reload, zoom and the four user states from one table (uzdoom@1d759283c0), whose bits
  `ComputeReadyButtonStates` sets and `P_CheckWeaponButtons` reads in `ComputeNextButtonCheck`'s order: zoom, reload,
  then User1-4, as in UZDoom, where reload used to go first. `WeaponState` is 16 bits for the user bits, saved so
  from SAVEVER 4562. The keys reach the server in the full button word, which a client sends whenever one is held.
- `A_RadiusDamageSelf` (in `a_doomweaps.cpp`) runs on the server, measuring in 3D and stepping its damage through
  `ComputeRadiusDamageSelf`; its flash is spawned and sent.
- Railguns take one `FRailParams` (uzdoom@f76524f459, fixed-point here) with `SpiralOffset` and `limit`. The rail stops
  when `ComputeRailHitStops` says so, and `RAF_NORANDOMPUFFZ` keeps its puffs at each hit's height. `A_CustomRailgun`
  reads `limit` and leaves it unused, as UZDoom does, and its `veleffect` replaces the 3 tics its aim trailed behind.
  The trail's spiral start reaches clients in `WeaponRailgun`'s extended block, which `ComputeRailgunExtended` sends
  when any parameter leaves its default.
- Bullet missiles (uzdoom@3c7e1e0528 and its follow-ups) are spawned on the server alone. Each is spawned unsent,
  turned by `A_Face` to the bottom of its bullet's puff, given the puff as `ComputeBulletMissilePointers` says, and
  only then sent (`SendSpawnedMissile`). Where the bullet left no puff, `P_LineAttack`'s `LAF_NOINTERACT` traces the
  same line without hurting, waking or triggering anything. It returns a stand-in puff at the spot
  `ComputeNoInteractPuff` picks, which the missile aims at and which is then destroyed, never sent.
- `A_Face` takes UZDoom's pitch fixes (uzdoom@d46ceafd35, uzdoom@69cbb7a38): a target above gives a negative pitch,
  and a caller shorter than 32 measures from its middle. Only a `max_pitch` of 180 or less sets pitch at all.
- Weapon layers take UZDoom's transform (uzdoom@8f74cebd44 and its follow-ups): a turn, a pivot measured from a
  `PSPA_` corner, by share under `PSPF_PIVOTPERCENT` or in pixels, a shift per corner and a TRNSLATE translation, each
  a `pspdef_t` field saved from SAVEVER 4567. `ComputePSpriteCorners` places the frame's corners as `GetWeaponRect`
  does, scale and turn about the pivot, and `ComputePSpriteCornerStep` eases them from the last tic's when the layer
  interpolates; a turned or skewed layer is drawn as a free quad (`kQuadFree`). `WOF_RELATIVE` moves along the turn
  (`ComputeOverlayRelative`), `WOF_ZEROY` keeps a 0 height, and `WOF_KEEPX|WOF_KEEPY` does nothing.
- The `PSPF_` values are UZDoom's, `PSPF_PIVOTPERCENT` among them, and a layer starts with its flags; an older save's
  flags move to the new bits (`ComputePSpriteFlagsFromSave`).
- A client runs its own layers. A jump on any layer runs on the server and reaches the client as
  `FuaSetPlayerPSpriteLayer` (SVC2 111), which carries the layer's id, where `SetPlayerPSprite` had a byte for the
  weapon and flash alone.

## Inventory, morphing and monsters

- `A_SetInventory` takes, raises or gives as `ComputeSetInventory` decides. A player's own weapon runs it on both
  sides; anything else runs it on the server, which sends a take through `P_TakeItemBy` (ACS `TakeInventory`'s body,
  now shared) and a raise or a gift as `A_GiveInventory` does.
- `A_Morph` calls `P_MorphPlayer` or `P_MorphMonster` on the server, as ACS `MorphActor` does; both check the class.
- The `MRF_` constants are the engine's `MORPH_` values (uzdoom@24a505ed36): `MRF_UNDOALWAYS` was 4096, the engine's
  `UNDOBYTIMEOUT`, and is now 8192, beside `MRF_UNDOBYTIMEOUT`. `MRF_TRANSFERTRANSLATION` (uzdoom@69a00ddabb) gives the
  morphed actor the original's translation unless it is `DONTTRANSLATE`, sent with its spawn, and is a name the
  `MorphStyle` properties take; `MRF_KEEPARMOR`
  (uzdoom@6c64a4403c) leaves a player their armor; `MRF_IGNOREINVULN` (uzdoom@3033fafaa7) morphs or unmorphs an
  invulnerable player whoever asks (`computation/morphflags_compute`). UZDoom also strips a morphed monster's armor
  without `MRF_KEEPARMOR`; ours leaves it, since no monster wears any.
- `A_SetChaseThreshold` floors a negative value at 0 (`ComputeChaseThreshold`) and sets `threshold` or `DefThreshold`
  on the server, whose AI alone reads them.
- `A_PainShootSkull` takes an absolute angle (`a_painelemental.cpp`), `A_M_Refire` its `jumpto` state, and
  `A_CheckForResurrection` its state and sound, through `P_CheckForResurrection`.
- `ACTION_SET_RESULT` now evaluates its argument even when no state jump reads the result, so an action written
  `ACTION_SET_RESULT(Call())` still makes the call outside `A_Jump*`-style contexts.
- `A_SetFriendly`, `A_ChangeCountFlags` and `A_ChangeLinkFlags` change named flags through `features/actor-flags`, as
  `A_ChangeFlag` does, so the map's totals, relinking and the flag sends come with them. `A_SetRenderStyle` shares
  `A_SetTranslucent`'s body (`SetActorStyleAndAlpha`: server-side, then the style and alpha sent).
  `A_FaceMovementDirection` turns by `ComputeFaceMovementDirection` and runs where `A_SetAngle` runs.
- `A_DropInventory`'s `amount` (uzdoom@e2d5a708f8) reaches every `CreateTossable (int amt)`; `AInventory`'s takes
  `ComputeTossAmount`, and ammo and weapons pass it on. The server sends it as `PlayerDropInventory`'s new `amount`, so a
  client drops the same count. Strife's gold (`g_strife/a_coin.cpp`) picks its piece through `ComputeCoinToss`, which
  never drops a piece worth more than is held and drops nothing for 0, where UZDoom does both.

## Constants and action flags

- `A_Teleport`'s `TF_OVERRIDE` (uzdoom@dc00d61f4d) moves a `NOTELEPORT` actor, and `TF_SENSITIVEZ` (uzdoom@452c82cbe2)
  fails where the actor would not fit at its landing height instead of moving it to fit (`computation/actionflags_compute`);
  each early failure reports false.
- `A_Blast`'s `BF_ONLYVISIBLETHINGS` (uzdoom@65d9d83ddd) pushes only what the blaster can see (`P_IsVisible`, so a
  `+MVISBLOCKED` actor stays).
- `constants.txt` takes UZDoom's `MAXPLAYERS`, `DEFMELEERANGE`, `SAWRANGE` (64 and the least fixed-point step),
  `WEAPONBOTTOM`, `WEAPONTOP`, the `M_` math numbers, the `PSP_TARGET*` layer ids (uzdoom@2f5ae3b51e),
  `TF_KEEPORIENTATION`, `TF_NOFOG` and `SF_STEALARMOR`, which the engine already read.

## Sounds, the view and the status bar

- `A_StopSounds` runs `A_StopSound`'s body (`StopSoundFromState`) on each slot `ComputeStopSoundsRange` gives, 0 to 7.
  A server now sends every stop, not only a `CustomInventory`'s: a snapshot client gets the sounds after it has run the
  state, so its own stop silenced nothing.
- `A_SoundVolume` changes the server's channel and sends it, as ACS `SoundVolume` does (`SendSoundVolume`, which also
  sets the looping record a joiner hears). `A_StartSoundIfNotSame` runs `A_StartSound`'s body (`StartSoundFromState`)
  unless `S_AreSoundsEquivalent`.
- `A_SoundPitch` (uzdoom@15eabfd055) sets one slot's sounds to a rate on our 128-normal scale (`ComputeChannelPitch`,
  which `A_StartSound`'s pitch shares through `ComputeStartSoundPitch`), through `S_ChangeSoundPitch` and the backend's
  `ChannelPitch`; a tic on the game thread defers it with its volumes. The server sends it as `FuaSoundPitch` (SVC2 109,
  `SendSoundPitch`) and keeps it in the looping record a joiner hears. Underwater, OpenAL now scales each sound's own
  pitch (`SetChannelPitches`) instead of setting every sound to one rate.
- `A_PlaySound`'s `local` and `pitch` (uzdoom@578bf9b09c, 15eabfd055): a local sound goes through ACS's path
  (net-replication's `PlayLocalSound`), and the pitch is `A_StartSound`'s. MBF21's `A_WeaponSound`, which aliases it,
  clones its 7 parameters (`d_dehacked.cpp`); `tools/mbf21_params_check.py` (CI) holds every alias's count to its
  function's declaration, since a short one reads past the clone.
- `startTime` (uzdoom@1b80b7bf2f) starts the sound that far in (`ComputeStartTimeOffset`: a loop wraps, a one-shot past
  its end never plays), kept on the channel (`StartOffset`) for a start a tic defers. A server sends a sound with one as
  `FuaSoundActorAt` (SVC2 110, through net-replication's `SendSoundAt`), in snapshot mode too; a joiner's loop starts from its beginning.
  `listsoundchannels` prints each sound's pitch, its device rate (`GetPlaybackRate`) and the sample it is at.
- `NOSAVEGAME` (uzdoom@58ec0e4594, e61ab4cbe2) is `OF_Transient`, bit 12 since our bit 11 is `OF_FuaSoundChannel`: a new
  object takes it from its class's defaults, `DThinker::SaveList` leaves it out, and `FArchive::WriteObject` saves a
  pointer to it as NULL. The object flags are not saved, so no SAVEVER.
- `CLIENTSIDE` (uzdoom@f7e62a8cd6, 69b0932f23, 1c3d7f4e99, 67dde86d40) is `OF_ClientSide`, bit 13 (`clientside.h`). A
  finished class with it is `CLIENTSIDEONLY`, so the server never spawns one and each client spawns its own through
  Zandronum's paths; a new actor takes it from its class with `OF_Transient`, so no save keeps one. Offline the world
  holds none, as a server holds none: no blockmap or sector-node links, a TID hash of its own (`ClientSideTIDHash`,
  `FActorIterator::OnSide`), no noise, sector damage, ACS count or `Thing_Destroy`, and `TSideIterator` gives the
  children, siblings, `A_RadiusGive` missiles, boss-death and monster lookups only the caller's side. Its spawn and
  random tics draw from `SpawnClientsideActor` and `ClientsideStateTics`. A replacement across sides is refused with
  UZDoom's message, a client-side thing hitting water uses its own sector and makes only client-side splashes, and
  `A_ChangeFlag` leaves the flag alone. The sector thing list keeps it, since the renderer draws from it.
- `PLAYERPAWN.MAKEFOOTSTEPS` (uzdoom@12d1afcc4e, 3a88281c10, d07d08ce9f) is `PPF_MAKEFOOTSTEPS`, UZDoom's bit 5.
  `MakeFootsteps` runs in `P_PlayerThink` after the view height, once a real tic (never while predicting). It reads the
  floor's TERRAIN `StepSounds`, `Left`/`RightStepSounds`, `WalkStepTics`/`RunStepTics`, `StepDistance` and
  `StepDistanceMinVel`. The cadence is `ComputeFootstepTic` and the feet `ComputeFootstepSound`.
  A step has no gameplay here: UZDoom's splash raises no alert, and our TERRAIN has no `DamageOnLand` yet. So a server
  does nothing and sends nothing, and every other machine sounds and splashes each pawn's steps itself (user's choice:
  everyone hears, derived, no traffic). The splash is `P_HitWater`'s `THW_SMALL | THW_NOVEL | THW_FUA_LOCAL`, the last
  ours: a client's own, flagged `NETFL_CLIENTSIDEONLY`.
  Our own player steps from its ticcmd, running when a move passes the walk table (`ComputeCommandRunning`, since our
  `BT_SPEED` misses `cl_run`). Another player steps from their speed (`ComputeRemoteStride`): moving while not coasting
  down by friction, running past the midpoint of the class's top walk and run speeds (`ComputeSteadyMoveSpeed`).
  The cadence lives on the pawn and is not saved, and a tic sounds at most 8 steps.
  `snd_footstepvolume` (uzdoom@d0e6bce4e6, f2b52f620b) scales every step, with a slider in the sound options
  (uzdoom@b7c9675c9d).
  TERRAIN's `WalkingStepTime`/`RunningStepTime` still load in seconds beside UZDoom's `WalkStepTics`/`RunStepTics`,
  since an unknown keyword stops a lump loading. Our Quake-movement footsteps (`features/quake-movement`) are separate.
- `A_SetBlend`'s fade clears when it ends (`DFlashFader::Terminate`, `ComputeFlashFaderEndAlpha`), saved from SAVEVER
  4563 and sent as `DoFlashFader`'s last byte; ACS fades keep their last colour. `ComputeBlendKeepsFirstColor` keeps
  Zandronum's colour for a fade with neither `color2` nor `alpha2`.
- `A_WeaponOffset` is `A_OverlayOffset` on the weapon's layer (`OverlayOffset`).
- `mugshot.{h,cpp}`: `A_SetMugshotState` and ACS `SetMugshotState` change only the face of whoever views from the actor
  (`ComputeSetsMugShot`), ACS's only in a netgame as UZDoom's; a server sends each such player alone
  (`SendMugShotState`). `player.camera` reports the face's last state, the weapon layer's offset and the blend's alpha.
- `A_CopySpriteFrame` copies as `ComputeCopySpriteFrame` says, on the server or for a client's own actor, and the
  server sends a networked actor's new look (net-replication's `SendCopiedLook`: `SetThingSpriteFrame`, SVC2 107, after
  `SetThingFrame` when the copy is onto the caller, which a client could otherwise enter a tic later and redraw).
- `A_SprayDecal` (uzdoom@5fe04dfd20, ba43244764, c6eba62f73; DECORATE gets only `decalname` and `dist`, as in UZDoom)
  is `features/decals`' `MarkActorSpray`, which every client runs for itself and a server refuses. A snapshot
  client's mirror runs it as it runs a spawner (`features/net-snapshot/capture.cpp`'s `IsSpawnerState`).
- `A_SpriteOffset` (uzdoom@85759e3bd0, 278ebf3202, 751ee7390b, 1c7f195353) shifts the drawn sprite, +X right and +Y down unless
  `FLIPSPRITEOFFSETX` or `FLIPSPRITEOFFSETY`, along the view's side and up (`ComputeSpriteOffsetShift`); the up follows
  the view's pitch only for the pitched kinds, as in UZDoom. The offsets are rare fields (`ZxActorExt`), saved from
  SAVEVER 4566, sent in `SetThingSpriteOrientation` under `SPRITEORIENT_OFFSET` (`SendSpriteOffset`), and a joiner gets
  them. A shifted sprite leaves the tic stream for the CPU's quad, and legacy GL draws it unshifted.
- `A_SetViewAngle`, `A_SetViewPitch` and `A_SetViewRoll` (uzdoom@eaba63e13b, 9f9c1eb18a, 730ef1a23a) turn the
  view of whoever views from the actor by their offsets, interpolated for a camera with no player or with
  `SPF_INTERPOLATE` (`CF_INTERPVIEWANGLES`); `ABSVIEWANGLES` makes them the view's angles instead
  (`ComputeViewAngleBase`, `ComputeViewAngleOffset`). The pitch is clamped to the player's limits, or to 89 degrees with
  `SPF_FORCECLAMP` (`ComputeSetPitchClamp`, which `A_SetPitch` shares). Saved from SAVEVER 4566, sent as
  `SetThingViewAngles` (SVC2 108) to all, but past the player whose own weapon set them, and a joiner gets them.
- A snapshot client's mirror runs all four itself (`features/net-snapshot/capture.cpp`'s client marks), and the legacy
  sends are left out under snapshot existence.

## Flag words

`flags7`, `flags8` and `flags9` hold UZDoom's bits exactly, so its flags port verbatim. Our own flags (the ripper set)
moved to `fua_flags`, with its own `FLAGSET_FUAFLAGS`. A save before 4538 has its `flags7` and `flags8` moved to the
new bits on load, by `ComputeRehomedSaveFlags`; its old `flags9` slot now loads as `fua_flags`. `MF8_FULLVOLDEATH` is
gone: MBF21's `FULLVOLSOUNDS` sets `MF3_FULLVOLDEATH`, as UZDoom does, and `A_Scream` now reads it, so `+FULLVOLDEATH`
makes a monster's death scream full volume as well as a missile's death.

## Render and bounce flagsets

`FLAGSET_RENDERFLAGS` and `FLAGSET_BOUNCEFLAGS` (appended) carry `A_ChangeFlag` on `renderflags` and `BounceFlags`
to clients; a client never changes them itself, so before this a change stayed on the server. A joiner gets either
word when it differs from the class's, a player body's `renderflags` excepted, and a client keeps its own
`RF_INVISIBLE` on a player body (`ComputeClientAppliedFlags`). `BounceFlags` widened to 32 bits for UZDoom's bounce
flags (`DONTBOUNCEONSHOOTABLES`, `BOUNCEONUNRIPPABLES`, `DONTBOUNCEONSKY`, `KEEPBOUNCEANGLE`, `BOUNCEMODIFIESPITCH`),
read as 16 bits from a save before 4538.

`renderflags` holds UZDoom's `RF_` bits exactly and `renderflags2` (UZDoom's `RF2_` word) is new, with its own
`FLAGSET_RENDERFLAGS2`; no bit of it is a client's own, so a joiner gets a player body's too. `LIGHTMULTALPHA` moved
to `RF2_LIGHTMULTALPHA`, since its old bit is UZDoom's `DONTFLIP`, and a save before 4539 has it moved on load by
`ComputeRehomedSaveRenderFlags`. `XFLIP`, `YFLIP` and `SPRITEFLIP` are drawn as UZDoom draws them, on GL and the
backend alike: one actor frame pick (`gl_GetActorSpriteFrame`) serves GL, the derived sprites and the tic pieces, and
`ComputeSpriteVFlip` swaps the texture's top and bottom. `DONTFLIP` is a name only, as in UZDoom, whose hardware
renderer never reads it. The render copy takes `renderflags2`, which holds `fillcolor`'s old place on the render line (features/actor-layout). A mirror
leaves out `INVISIBLEINMIRRORS` and the view outside one leaves out `ONLYVISIBLEINMIRRORS` (`ComputeMirrorHidesSprite`),
a mirror being GL's portal or the backend's mirror walk; the backend's reflective floors and ceilings redraw the frame's
own sprites, so they hold neither flag yet. `NODYNAMICLIGHTING` leaves an actor's sprite, model and a player's weapon
to the sector's light. A `ROLLSPRITE` roll turns about the actor's origin, as UZDoom's does, the XY billboard's tilt with it, and
`ROLLCENTER` keeps it about the sprite's middle, where every roll turned before. As UZDoom's, a roll and an XY
billboard's tilt turn with the map's pixel stretch undone, and a rolled or `SQUAREPIXELS` sprite is drawn with square
pixels, widened and shortened by the stretch's square root (`ComputeSpriteSquarePixels`), unless `STRETCHPIXELS`. The
tic stream's shader tilts with the stretch from `uFixedRange.w`. Particles keep their own size, which is still
Zandronum's, so UZDoom's square particles wait for a particle pass. `BILLBOARDFACECAMERA` turns a sprite about its
middle to face the camera's position rather than lie square to the view, and `BILLBOARDNOFACECAMERA` keeps it square
when `r_billboard_faces_camera` (UZDoom's `gl_billboard_faces_camera`) turns every sprite and untextured particle;
`r_force_cambbpref` (`hw_force_cambbpref`) ignores both flags (`ComputeSpriteFacesCamera`). The turn takes the XY
billboard's matrix order, the tic stream's shader turns a sprite to `uCameraPos` itself, a sprite facing the camera is
never blended, and legacy GL puts such a sprite, an XY billboard and a rolled, wall or floor sprite wholly on one side
of a wall it would split. `FLATSPRITE` (our `RF_FLOORSPRITE` bit, UZDoom's `RF_FLATSPRITE`) and `WALLSPRITE` are
settable: the backend lays a flat sprite at its origin's height by UZDoom's `CalculateVertices` (`ComputeFlatSpriteCorners`),
turned by the actor's angle, tilted by its pitch and rolled about its origin or, with `ROLLCENTER`, its middle; it shows
its first rotation unless `SPRITEANGLE`, takes a decal's depth bias and the one light band at its height, and takes no
sprite offset. Wall and flat sprites are not sunk by the floor clip, as UZDoom's. Legacy GL draws no flat sprite. The
other `RF_`/`RF2_` names are declared but not yet settable: each comes with its renderer work.

`ZDOOMTRANS` marks an actor translucent only since ZDoom, which the 75 stock actors UZDoom marks carry here too (its four
ID24 actors we lack). `r_vanillatrans` ("Classic Transparency" in the display options) draws them opaque as vanilla Doom
did: 1 for all, -1 for the engine's own, 0 never, 2 when a DEHACKED patch kept the flag on a thing it changed, and 3 unless
a mod's own unreplaced class has the flag (`ComputeVanillaTransparency`). The engine's own classes are those a DECORATE
lump from an engine file (the core pk3 and `skulltag_actors.pk3`, `IsEngineOwnedName`) defines first, since ours also come
from a pk3 loaded after the IWAD; UZDoom takes its first lump's. DEHACKED's translucency clears the flag, and MBF21's
`TRANSLUCENT` and `SHADOW` bits clear it too, `SHADOW` setting the fuzzy style (uzdoom@a9cba906) and `A_JumpIfFlagsSet`
reading `TRANSLUCENT` by the alpha. `A_AddFlags` and `A_RemoveFlags` now send a client the style, alpha, render flags,
flags8 and bounce flags they change, which only their flag words reached before. The Lost Soul is opaque by default, as
UZDoom's since uzdoom@a245e4fa, and its translucency slider has left the display options; `transsouls` still sets the
alpha of whatever keeps `RenderStyle SoulTrans`.

## Gameplay flags

UZDoom's `LAXTELEFRAGDMG`, `FORCEZERORADIUSDMG`, `HITOWNER`, `STOPRAILS`, `NOSHIELDREFLECT`, `ICESHATTER`,
`SMASHABLE`, `NOINFIGHTSPECIES`, `FORCEINFIGHTING`, `FRIGHTENING`, `SEEFRIENDLYMONSTERS`, `DONTFOLLOWPLAYERS`,
`MINVISIBLE`, `MVISBLOCKED`, `DONTFACETALKER`, `RETARGETAFTERSLAM` (with a class's own `Slam` state),
`ONLYSLAMSOLID`, `NOAUTOOFFSKULLFLY` and `GETOWNER`, each read where UZDoom reads it. All of them act on the
server's world: what they change reaches clients as any damage, state or movement does.

`NOSECTORDAMAGE` and `FORCESECTORDAMAGE` live with monster sector damage in `features/sector-damage`, and
`AVOIDHAZARDS`, `STAYONLIFT`, `BLOCKASPLAYER` and Dehacked's `RETARGETAFTERSLAM` in `features/mbf21`.

`NOFRICTION` turns off ground friction, a flyer's and a swimmer's vertical friction, MBF monster-move friction and
the water and crouch speed caps; `NOFRICTIONBOUNCE` stops a hard slide bouncing off a wall on ice; `FALLDAMAGE` gives
a monster falling damage on any map; every puff `P_SpawnPuff` makes carries `ISPUFF`, and a spectral puff is not held
to the spectral inflictor rules (uzdoom@d61ec172). `CROSSLINECHECK` is a name only, as in UZDoom's DECORATE: it turns
on ZScript's `CanCrossLine`, which DECORATE cannot override.

`MASTERNOSEE` hides an actor from its master's own view: the render copy keeps each actor's `viewHider`
(`ComputeViewHider`, the master when flagged, else the actor) and the sprite builder skips one whose hider is the view.
A client is told that master by the snapshot's property set (`MirrorHiddenFrom`, `netspawnlooks`).

## Shadow aim

Every aim a shadowed target spoils asks `PerformShadowChecks` (`shadowaim.{h,cpp}`, UZDoom's `shadowinlines.h`,
uzdoom@5b98eade91): `SHADOWAIM` spoils a `SEEINVISIBLE` shooter's aim too, and a `DOSHADOWBLOCK` shooter's aim through
a `SHADOWBLOCK` actor is spoilt as a shadowed target's is (`ComputeAffectedByShadows`, `ComputeShadowTraces`,
`ComputeShadowSeen`). `ShadowAimFactor` (the shooter's) and `ShadowPenaltyFactor` (the target's or blocker's) scale the
random step (`ComputeShadowSpread`). `SHADOWAIMVERT` spoils the pitch as well: a missile's, `A_Face`'s, a rail's, and a
monster's hitscan aim (`P_AimLineAttack`). The sites are `P_SpawnMissileXYZ`, `P_SpawnMissileZAimed`, `A_Face`,
`A_MonsterRail`, `A_CustomRailgun` and `A_WolfAttack`'s hit chance; the steps stay Zandronum's (`1 << 20` a missile,
`1 << 21` a face or rail). All of it runs on the server, its random numbers from the sync streams.

## Item and weapon flags

- `INVENTORY.NOTELEPORTFREEZE` on a held powerup stops a teleport freezing its holder (`ComputeTeleportFreezeTics`);
  `PowerupGiver` gives it to its powerup, and `PowerSpeed` and `PowerWeaponLevel2` carry it. A slow `PowerSpeed` no
  longer freezes, as uzdoom@b6d0d5008e. `Player.TeleportFreezeTime` sets the freeze, 18 by default.
- `INVENTORY.NOSCREENBLINK` keeps an ending powerup's colour and light from blinking (`ComputePowerupBlinkOff`).
- `INVENTORY.ISHEALTH` and `ISARMOR` are what `sv_nohealth` and `sv_noarmor` remove (`ComputeDmflagsRemovesItem`),
  in place of the class checks; `Health`, `HealthPickup`, `Berserk` and `Megasphere` are health, `Armor` and
  `Megasphere` armor. `ISKEYITEM` marks `Key` and `PuzzleItem`. A save before 4564 takes the five item flags from the
  class.
- `WEAPON.NODEATHDESELECT` keeps a dead holder's weapon up (`ComputeDropLowersWeapon`); `NODEATHINPUT` stops a dead
  holder's raised weapon reading fire and its buttons (`ComputeReadsWeaponInput`).
- `PowerSpeed.NoTrail` turns the speed trail off or on.

## Movement, item and powerup properties

Each is class meta (`AMETA_`), read through `classprops.h`.

- `PushSound` plays on `CHAN_BODY|CHAN_NOSTOP` from the server when a push moves the actor (uzdoom@a21d0c70e4);
  ACS `PlayActorSound` takes it as `SOUND_Push`.
- `MaxSlopeSteepness` replaces `STEEPSLOPE` where an actor slides off a slope, walks up one and steps off a dropoff
  between two (uzdoom@a72fdd7e3e); it is looked up only on a sloped floor.
- `LandingSpeed` replaces the -8 a landing compares with, for the player's squat and jump delay and an `Ice` actor's
  stop (uzdoom@0d9855cfe7).
- `FloatBobStrength` and `FloatBobFactor` scale the bob's reach and speed (`ComputeBobPosition`,
  `ComputeBobStrength`, uzdoom@2c7a0c87c8 and 994078feae); the game copy keeps the position and strength for the
  renderer.
- `Ammo.DropAmmoFactorMultiplier` multiplies the skill's drop factor (`ComputeDropAmmoFactor`, uzdoom@987a07bcdf).
- `PuzzleItem.FailSound` replaces `*puzzfail` (uzdoom@d862bf4347).
- `Player.WaterClimbSpeed` sets a water climb's speed, 0 for none (`ComputeWaterClimbs`, uzdoom@73159dac3e).
- `PowerMorph.MonsterClass` morphs a monster owner on the server and unmorphs it when the powerup ends, the powerup
  leaving the beast first (uzdoom@2c09a443b4's monster branch). The class must come from `MorphedMonster`.
- `PowerReflection.ReflectType` keeps the attack's damage type on the first reflection powerup held
  (uzdoom@cde450dd8a).

## View, weapon and drawing properties

Each draws or turns on the machine that shows it, so nothing new goes on the wire.

- `CameraFOV` is the FOV a camera that is no player's shows (uzdoom@42db31b816), through `R_SetFOV` and
  `FOV_InterpolatedForFrame`.
- `Player.ViewBob` scales the view's bob height and the weapon's bob, held between 0 and 1.5 (`ComputeViewBobHeight`,
  uzdoom@21b690a3c7); `Player.ViewBobSpeed` replaces the 20 tics of a bob (`ComputeViewBobAngle`, uzdoom@d354d7332f);
  `Player.FlyBob` scales a flying player's body bob (uzdoom@0d23816179).
- `Weapon.WeaponScaleX` and `WeaponScaleY` scale the weapon's own layers, not the targeter's, the height growing up from
  the view's bottom (`ComputePSpriteQuad`'s `baseScaleX/Y`, uzdoom@0b93aef776 and e9c86017e4); 16.16's nearest to 1.2
  reads as 1.2 exactly (`ComputeWeaponScaleY`).
- `Weapon.LookScale` scales a mouse or joystick turn and look after `FOVScale`, each only when positive
  (`ComputeLookAdjust`, uzdoom@81059aee1d).
- `Inventory.AltHUDIcon` sets the icon the alternative HUD draws, through `SetHUDIcon`.
- `DistanceCheck` names an int CVar; `ViewRejects` leaves an actor out at that distance from the view or farther, measured
  from where it stands this tic (`ComputeDistanceCheckHides`, uzdoom@3f0ed5d252). It is a field of `FActorInfo`, which
  a derived class copies.
- `RenderRequired` and `RenderHidden` are `FActorInfo` fields too: `NeverDrawn` leaves an actor out when our renderers
  lack a feature it requires or have one it hides from (`ComputeRenderFeatureHidden`, uzdoom@712d21e26a). Our renderers
  have UZDoom's hardware set and truecolor, voxels while `r_drawvoxels` is on (`ComputeRendererCaps`); `r_showcaps`
  lists them and the dev-mode `r_debug_disable_vis_filter` draws what lacks a feature (uzdoom@1bfc2faa49, b6c15b997a).
  UZDoom's DECORATE has no `RFF_` names, so neither has ours.
- `AutomapOffsets` and `Weapon.BobPivot3D` are left out: UZDoom's DECORATE cannot parse their vectors.
- `SpriteAngle`, `SpriteRotation` and `+SPRITEANGLE` (uzdoom@dfed6ac1fb, 36705b0f04) are `ZxActorExt` fields saved from
  SAVEVER 4567, which the render copy carries; `ComputeSpriteViewAngle` picks the rotation drawn, a model turns by the
  rotation and the automap's arrow too. `A_SetSpriteAngle` and `A_SetSpriteRotation` run where the caller does, and the
  server sends each change and a joiner's in `SetThingSpriteOrientation`'s `SPRITEORIENT_SPRITEANGLES` block; a
  snapshot client runs them on its mirror itself.

## Sprite looks

The flags travel in their flag words like the others; the properties are class defaults, which nothing changes at run
time, so they are neither saved nor sent, except `VisibleAngles` and `VisiblePitch`, which `A_SetVisibleRotation` changes.

- `LightLevel` draws a sprite or model at that light in place of its sector's, `-1` for the sector's; `+ADDLIGHTLEVEL`
  adds it to the sector's instead, `-1` included as UZDoom does (`ComputeActorLightLevel`, uzdoom@3d14cec191).
- `+MASKROTATION` draws it only from view angles within `VisibleAngles` and pitches within `VisiblePitch`, both relative
  to its own angle and pitch unless `+ABSMASKANGLE` or `+ABSMASKPITCH` (`ComputeInsideVisibleAngles`, uzdoom@dfa4f38c8f).
  `A_SetVisibleRotation` sets both pairs on the pointed actor, each `VRF_` flag keeping one bound
  (`ComputeSetVisibleRange`); it runs where the caller does, the server sends a change and a joiner's in
  `SetThingSpriteOrientation`'s `SPRITEORIENT_VISIBLEROTATION` block, a snapshot client runs it on its mirror itself, and
  saves keep the range from SAVEVER 4576. `world.actors` lists it as `vang0`, `vang1`, `vpit0` and `vpit1`.
- `+ANGLEDROLL` rolls a `ROLLSPRITE` about the axis of its angle plus `AngledRollOffset` rather than the view's, so a
  roll leans the same way from every side, its rotation turned round when it leans away (`ComputeSpriteCorners`'
  `AngledRoll`, `ComputeAngledRollBackfaced`, `ComputeAngledRollSortShift`, uzdoom@19291c5e5c); `LeanRoll` sets
  `ROLLSPRITE`, `STRETCHPIXELS` and `ANGLEDROLL`.
- `+INTERPOLATEANGLES` blends a sprite's and model's angle, pitch and roll across the tic, and only then; a `ROLLSPRITE`
  roll blended always before (uzdoom@39fcea9176, 6bfbff2a69). `+INTERPOLATESCALE` and `+INTERPOLATEALPHA` blend its
  scale and alpha (uzdoom@7d1f2df404), a player's scale never; `+DONTINTERPOLATE` draws it where it stands at the tic's
  end (uzdoom@7a1f36bfb0). `SaveShownStart` keeps the pitch, scale and alpha at a tic's start for a flagged actor only,
  in its `ZxActorExt` block, and the render copy blends from them only when they are this tic's (`ShownStartFresh`);
  a snapshot client's mirror, which never ticks, has them kept at each new tic by
  features/net-snapshot.
  `ComputeShownStarts` is that choice for each value, and `ShownStartsOf` reads it off an actor,
  for the render copy and for the bridge's `world.actors`, whose `from` gives a flagged actor's
  starts.
- `+ISOMETRICSPRITES` draws a face sprite its radius nearer the view and stretched up by `ComputeIsometricScaleY`
  (`ComputeIsometricPullIn`, uzdoom@95b264bdb6); the orthographic camera and its depth sort are not here.
- `+CAMFOLLOWSPLAYER` makes a camera texture show the player's view (features/viewsetup's `ComputeCamFollow`,
  uzdoom@a1a916a823).
- Each of these but the light level, the absolute masks and the camera follow keeps an actor off the tic stream
  (`ComputeLooksPerFrame`), since they change within a tic or with the view.
- `+INVENTORY.NEVERLOCAL`, `+BASICARMOR.ALTSEMANTICS` and `+PLAYERPAWN.WEAPONLEVEL2ENDED` load as dummy flags.

## Colour render styles

UZDoom's `STYLE_Multiply`, `STYLE_InverseMultiply`, `STYLE_ColorBlend`, `STYLE_Source` and `STYLE_ColorAdd` (14 to 18,
uzdoom@211a7f2569, fbcf2033c6, fac7c7a31c) with their colour blend factors, `RenderStyle Multiply`, `ColorBlend` and
`ColorAdd` in DECORATE and UDMF (uzdoom@59b4e297c0), and the `STYLE_` constants (uzdoom@3e9a43d7f0).

- A style is saved and sent whole, as every style is; the snapshot's 5-bit style index holds 18.
- `ComputeSpriteBlendMode` gives each its blend mode at any alpha, and Source's only below full alpha, where it is no
  longer `STYLE_Normal`'s equal; each has a sprite and a HUD-model pipeline (`ComputeDynamicPipeline`) blending as
  UZDoom's `ApplyBlendMode` does (`ComputeBlendEquation`).
- `FRenderStyle::GetAlpha` reads half for a colour factor, as UZDoom does, so `IsVisible` keeps a ColorAdd actor.
- A weapon sprite or overlay layer is drawn in 2D, which has alpha and additive blends only, so it falls back as the
  subtract styles do.

## Sprite shadows

`+CASTSPRITESHADOW`, `+NOSPRITESHADOW` and the `r_actorspriteshadow` settings (uzdoom@5446a1a355): drawn by
`features/sprites`, whose README has them.

## Light class flags

`+DYNAMICLIGHT.SUBTRACTIVE`, `ADDITIVE`, `DONTLIGHTSELF`, `NOSHADOWMAP`, `DONTLIGHTACTORS`, `DONTLIGHTOTHERS` and
`DONTLIGHTMAP` beside `ATTENUATE` and `SPOT` (uzdoom@31fa78d7c9): the light's own flags, in `features/dynlights`, whose
README has them.

## Field, flag and global reads

- `fieldreads.cpp`'s table reads UZDoom's Actor fields that ours keeps elsewhere: the actor's own (`DamageType`,
  `Species`, `PainChance`, the sounds), its class metadata with UZDoom's sentinel when unset (`CameraHeight`,
  `DeathHeight`, `BurnHeight`, `GibHealth`, `ExplosionDamage`, `ExplosionRadius`, `MissileHeight`, the blood types and
  colour, the obituaries) and `SpawnTime`, an actor field saved from SAVEVER 4573.
- `b<FLAG>` reads any flag by its DECORATE name (`ComputeFlagFieldName`), `gametic`, `multiplayer`, `consoleplayer`,
  `GameTicRate` and `demoplayback` read the globals, and a field resolves before a global constant of its name.
- A sound or colour compares with the text naming it, as ZScript's does, where UZDoom's DECORATE stops the load since
  its parser makes every quoted string a name. Constant text becomes the sound or colour once at load, warning on an
  unknown sound or text no colour reads as (`ComputeColorDigitsReadable`); a colour matches by red, green and blue alone
  (`ComputeColorTextEquals`), since `BloodColor`'s alpha byte holds its blood translation and `fillcolor`'s a palette
  index. An unset colour reads black. A set `BloodColor` reads with alpha 255 (`ComputeBloodColorRead`), UZDoom's value.
- The `Check*` functions run the body their `A_` jump runs (`checks.h`) and answer true or false; `CheckKeys` checks
  quietly, and `GetDefaultSpeed`, `AccuracyFactor`, `GetAge`, `GetLevelSpawnTime`, `isFrozen` and `CheckLocalView` take
  `checks_compute`'s rules.
- Not taken: `WaterDepth`, `floorterrain`, `specialf1`/`specialf2`, `RenderHidden`/`RenderRequired` as fields,
  `PoisonDurationReceived` and `ViewAngle`/`ViewPitch`/`ViewRoll`, which ours keeps in another shape or not at all.

## Client random

`crandom`, `cfrandom`, `crandom2`, `crandompick` and `cfrandompick` (uzdoom@597b06ae52) draw on client streams, a list
apart from the playsim's (`FRandom::CRNGList`): seeded with the rest at a new game, so the same `rngseed` repeats them,
but never saved, summed into the consistency seed, dumped by `sim.rngdump` or found by `StaticHasCRC`. `crandom[X]` and
`random[X]` are two streams. One parse serves the family and its playsim twins (`ComputeRandomFunction`); the client
names are names, not keywords, so a constant called `crandom` still reads. Under `compat_oldrandom` a client stream
never takes Doom's table (`ComputeDrawsOnDoomTable`). `cfrandompick` picks a float, where UZDoom's DECORATE truncates it.

The engine's own effect streams are client streams too (`FCRandom`, uzdoom@3ea5be1ea7): sector light flicker, flash,
strobe and fire, dynamic light flicker, quake shake and damage, the torch, animations, switch timings, decals, rail
trails, sound pitch, random sounds and sequences, Strife's random speech, the status bar's chain wiggle, and the client
actors' spawns and state tics. So a frame drawn, a sound started or a save loaded no longer moves the game's seed sum
or `sim.hash`, and under `compat_oldrandom` the sector lights no longer advance Doom's table. `M_Random` stays as it
was. A server still decides every quake hit.

## Files

- `computation/decoratemath_compute` — the math table and builtins, `GetDistance`, `GetAngle`, `GetZAt`'s point and its
  3D floor search.
- `computation/uservar_compute` — a user variable's layout, lookups, and its int, double and 16.16 conversions.
- `computation/decorateparams_compute` — `A_Explode`'s flags and damage type, `A_JumpIf*Closer`, `A_SetScale`,
  `A_JumpIfHigherOrLower`, `A_CheckBlock`.
- `computation/decorateprops_compute` — the group values, respawn tics, self damage, `DistanceCheck`'s cull and the
  renderer features.
- `computation/chaseflags_compute` — what `A_Chase` and `A_Wander` turn, look and idle by for their `CHF_` flags.
- `computation/radiusattack_compute` — `P_RadiusAttack`'s `RADF_` rules, the ally test, the circular push, and its full
  distance and old-style damage at fractional distances.
- `computation/weaponmove_compute` — where `A_Lower` and `A_Raise` move a weapon at their speed.
- `computation/raiseflags_compute` — `P_Thing_Raise`'s room check and side for its `RF_` flags.
- `computation/radiusgive_compute` — who `A_RadiusGive` gives to, its range and its limit.
- `computation/actionflags_compute` — `A_Saw`'s puff flags, `A_Teleport`'s `TF_OVERRIDE`, `TF_SENSITIVEZ` and jump, and when
  `A_Blast` checks sight.
- `computation/morphflags_compute` — when invulnerability refuses a morph or an unmorph, and the armor and translation a
  morph takes.
- `computation/weaponparams_compute` — `A_Tracer2`'s turn, the BFG ray's skip, `A_SelectWeapon`'s choice,
  `A_CustomPunch`'s sound, where a rail stops and when its trail command is extended, a bullet missile's pointers
  and where a stand-in puff goes.
- `computation/actionparams_compute` — `A_SetInventory`'s step, `A_RadiusDamageSelf`'s falloff,
  `A_SetChaseThreshold`'s floor, `A_FaceMovementDirection`'s turn, `A_StopSounds`' slots, who a mugshot change reaches and
  how an `A_SetBlend` fade starts and ends, how much a toss drops, the piece Strife's gold drops, what
  `A_CopySpriteFrame` copies and the pitch clamp `A_SetPitch` and `A_SetViewPitch` share.
- `computation/weaponbuttons_compute` — which weapon buttons an `A_WeaponReady` allows and which held one wins.
- `computation/flagrehome_compute` — the bit moves an older save's flag words take.
- `computation/itemflags_compute` — a dead holder's weapon and input, the teleport freeze, a powerup's blink and what
  `sv_nohealth` and `sv_noarmor` remove.
- `computation/physicsprops_compute` — the float bob's position and strength, the water climb, the ammo drop
  factor, the view bob's angle and height, `WeaponScaleY`'s reading and `LookScale`'s turn.
- `computation/movementflags_compute` — who `FALLDAMAGE` hurts, the speed caps `NOFRICTION` lifts and the spectral
  rule a puff skips.
- `computation/vanillatrans_compute` — `r_vanillatrans`'s modes, which classes are the engine's own, and DEHACKED's
  `SHADOW` style and `TRANSLUCENT` check.
- `computation/footsteps_compute` — `MAKEFOOTSTEPS`' cadence and feet, a ticcmd's running, and a remote pawn's stride.
- `footsteps.{h,cpp}` — `MakeFootsteps` and `DoFootstep`, and `snd_footstepvolume`.
- `computation/decorateexpr_compute` — which comparison `==` takes, text equality, the frame a jump offset reaches, and a
  runtime fault's text with its class and script line.
- `computation/duplicateclass_compute` — `fua_duplicateclasses`' word, whether a second class of a name is renamed, and
  its `name@file`.
- `computation/exactvalue_compute` — the shortest decimal a fixed-point or BAM value stands for, and when a read gives
  back the double DECORATE wrote.
- `exactvalues.{h,cpp}` — the doubles DECORATE wrote to `angle`, `pitch`, `roll`, `alpha`, `scalex` and `scaley`, read
  and saved.
- `computation/actioncontext_compute` — the names `invoker` and `stateinfo`, stateinfo's fields, how an action was
  reached, and the context an expression for an actor reads.
- `computation/shadowaim_compute` — who shadow aim affects, when it traces for a blocker, what it saw, and the scaled step.
- `shadowaim.{h,cpp}` — `PerformShadowChecks`, the blocker trace and `ShadowSpread`.
- `computation/spritelook_compute` — which flags keep a tic's start or draw per frame, UZDoom's `deltaangle`, the masked
  rotation's angles, the blended angle, scale and alpha, where each starts, and an actor's own
  light.
- `spritelook.{h,cpp}` — `SaveShownStart`, `ShownStartFresh` and `ShownStartsOf`.
- `actioncontext.h` — the running action's context, held by `CallAction` while the action runs.
- `implicitpointers.{h,cpp}` — `self`, `invoker` and `stateinfo` as expressions, and `.` after them.
- `decorateexpr.{h,cpp}` — the expression calls, one class for the math table and one for the query table, `state(N)`,
  `ResolveState` and jump offsets.
- `pspritelayer_wire_nettest.cpp` — `FuaSetPlayerPSpriteLayer`'s bytes.
- `uservars.{h,cpp}` — the user-variable lookup every reader and writer shares.
- `vanillatrans.{h,cpp}` — `r_vanillatrans`, each class's claim and what DECORATE and DEHACKED loaded.
- `classprops.h` — the class properties' values.
- `checks.h` — the `Check*` bodies the `A_` jumps and the expression functions share.
- `computation/checks_compute` — the inventory goal, `AccuracyFactor`, an actor's age, `isFrozen` and `CheckLocalView`.
- `fieldreads.{h,cpp}` and `computation/fieldreads_compute` — the field, `b<FLAG>` and global reads.
- `computation/clientrandom_compute` — which random function a name is, and whether a stream draws on Doom's table.
- `renderfeatures.{h,cpp}` — our renderers' features, a class's `RenderRequired`/`RenderHidden` test, `r_showcaps` and
  `r_debug_disable_vis_filter`.
- `mugshot.{h,cpp}` — the mugshot changes from ACS and DECORATE and the state `player.camera` reports.
- `flashfader_wire_nettest.cpp` — `DoFlashFader`'s bytes with its last one.
- `spriteframe_wire_nettest.cpp` — `SetThingSpriteFrame`'s bytes and `PlayerDropInventory`'s amount.

## Warping, particles, CVARINFO and spawn ids

`A_Warp` runs on `features/warp`'s `ThingWarp`, UZDoom's `P_Thing_Warp`, with its height, radius and pitch offsets,
`WARPF_COPYVELOCITY`, `WARPF_COPYPITCH` and `WARPF_USETID` (uzdoom@efce2a200c, ad14caa800, af9478f818);
`AAPTR_LINETARGET` is the existing `AAPTR_GET_LINETARGET` under UZDoom's name. `A_SpawnParticle` (uzdoom@c099cd4581)
turns its offsets as `A_SpawnItemEx` does (`ComputeActorParticle`) and spawns through ACS's particle path; the server
spawns none, each client its own, and the snapshot mirror runs it as a cosmetic action. `SPF_NOTIMEFREEZE`
(uzdoom@f787056198) keeps a particle moving while the level is frozen (`ComputeParticleHeld`), the freeze now checked
per particle. CVARINFO takes `nosave` (no server or user bit, as `local`), `cheat` (refused without `sv_cheats`) and
`latch` (`ComputeCVarInfoAttribute`, `ComputeCVarInfoKind`). `SpawnID` takes UZDoom's 0 to 65535.

## In-engine hooks

- Item and weapon flags: `g_shared/a_pickups.h` (the `IF_` and `WIF_` bits), `thingdef/thingdef_data.cpp` (their
  names and `MASTERNOSEE`'s), `thingdef/thingdef_properties.cpp` (`Player.TeleportFreezeTime`, `PowerSpeed.NoTrail`),
  `d_player.h` (`TeleportFreezeTime`), `p_pspr.cpp` (`P_DropWeapon`, `P_MovePsprites`), `p_teleport.cpp`
  (`TeleportFreezeTics`), `g_shared/a_artifacts.cpp` (the giver's flag, `BlinkedOff`), `p_setup.cpp` (the dmflags
  removal), `g_shared/a_pickups.cpp` (`AInventory::Serialize`), `version.h` (SAVEVER 4564), `mcp_rpc.cpp`
  (`player.camera`'s `invBlendA`), `wadsrc/static/actors/shared/inventory.txt`, `shared/player.txt` and
  `doom/doomartifacts.txt` (the stock flags and freeze).
- Movement and puff flags: `thingdef/thingdef_data.cpp` (the `NOFRICTION`, `NOFRICTIONBOUNCE`, `FALLDAMAGE`,
  `CROSSLINECHECK` and `ISPUFF` rows), `p_mobj.cpp` (`P_MonsterFallingDamage`, `P_XYMovement`'s caps and friction,
  `P_OldXYMovement`'s friction, `P_ZMovement`'s fly and water friction, `P_SpawnPuff`), `p_map.cpp`
  (`FSlide::HitSlideLine`), `p_enemy.cpp` (`P_Move`'s MBF friction), `p_interaction.cpp` (the spectral inflictor).
- Movement, item and powerup properties: `actor.h` (their `AMETA_` keys, `GetBobOffset`, `BobPosition`,
  `BobStrength`, `BobOffsetAt`), `thingdef/thingdef_properties.cpp`, `p_map.cpp` (the push, `P_CheckSlopeWalk`, the
  dropoff), `p_mobj.cpp` (the water climb, the landing, the slope slide), `p_enemy.cpp` (`ModifyDropAmount`),
  `p_interaction.cpp` (the reflection), `p_acs.cpp` (`SOUND_Push`), `g_shared/a_puzzleitems.cpp`,
  `g_shared/a_artifacts.cpp` (`APowerMorph::InitEffect` and `EndEffect`), and `features/gamecopy/fields.h` and
  `gamecopy.cpp` (`bobPosition`, `bobStrength`). `g_shared/a_morph.cpp`'s `P_MorphedDeath` skips the boss death of a
  `MorphedMonster` spawned as itself, which crashed on its missing unmorphed actor.
- View, weapon and drawing properties: `actor.h` (their `AMETA_` keys), `info.h` (`DistanceCheck`, `RenderRequired`,
  `RenderHidden`), `dobjtype.cpp` (`CreateDerivedClass` copies them), `thingdef/thingdef_properties.cpp` (`LookUpIcon`
  shared by `Icon` and `AltHUDIcon`), `d_main.cpp` (`R_SetFOV`), `features/fov-interp/fovinterp.cpp`, `p_user.cpp`
  (`P_CalcHeight`'s bob), `p_mobj.cpp` (the fly bob), `p_pspr.{h,cpp}` and `features/gamecopy/gamecopy.cpp`
  (`FWeaponBobIn::viewBob`), `features/sprites/pspritebuild.cpp` (`LayerQuad`'s weapon layers) and
  `computation/pspritequad_compute`, `features/sprites/spritebuild.cpp` (`ViewRejects`, `NeverDrawn`), `g_game.cpp`
  (`G_TurnPlayerNow`, `G_AddViewPitch`, `G_AddViewAngle`), `mcp_rpc.cpp` (`player.camera`'s `viewFov`), `CMakeLists.txt`
  (`renderfeatures.cpp`).
- `MASTERNOSEE`: `features/gamecopy/fields.h` and `gamecopy.cpp` (`viewHider`), `features/sprites/spritebuild.cpp`
  (`NeverDrawn`), with `ComputeViewHider` in `features/sprites/computation/spriteframe_compute`.
- Chasing, explosions and raising: `p_enemy.cpp` (`DoWander`, `A_Wander`, `A_DoChase`, `A_Chase`), `p_map.cpp`
  (`P_RadiusAttack`), `p_local.h` (the `RADF_` values, `P_RadiusAttack`'s species, `P_Thing_Raise`'s flags),
  `p_things.cpp` (`P_Thing_Raise`), `p_lnspec.cpp` (`LS_Thing_Raise`), `actionspecials.h` (`Thing_Raise`'s second
  argument), `thingdef/thingdef_codeptr.cpp` (`A_RadiusThrust`, `A_RaiseMaster`, `A_RaiseChildren`, `A_RaiseSiblings`,
  `A_RaiseSelf`, `A_RadiusGive`), `g_shared/a_action.cpp` (`A_NoBlocking`).
- Weapons and missiles: `g_strife/a_spectral.cpp` (`A_Tracer2`), `g_doom/a_doomweaps.cpp` (`A_BFGSpray`, `A_Saw`'s
  steal), `g_shared/a_pickups.cpp` and `p_local.h` (`P_StealLife`), `p_pspr.{h,cpp}` (`A_ReFire`),
  `thingdef/thingdef_codeptr.cpp` (`A_CheckLOF`, `A_SelectWeapon`, `A_CustomPunch`), `features/net-replication/playerstate`
  (`SendPlayerArmor`); `g_strife/a_strifestuff.cpp` and `g_doom/a_doommisc.cpp` include the compute header for the
  files they build.
- Shadow aim: `actor.h` (`AMETA_ShadowAimFactor`, `AMETA_ShadowPenaltyFactor`), `thingdef/thingdef_properties.cpp`,
  `thingdef/thingdef_data.cpp` (the four flags' names), `p_mobj.cpp` (`P_SpawnMissileXYZ`, `P_SpawnMissileZAimed`),
  `p_enemy.cpp` (`A_Face`, `A_MonsterRail`), `p_map.cpp` (`P_AimLineAttack`, `P_RailShootZ` out of `P_RailAttack`),
  `p_local.h` (`P_RailShootZ`), `thingdef/thingdef_codeptr.cpp` (`A_CustomRailgun`, whose `CRF_AIMDIRECT` offset now
  reads the fine tables at the fine angle, and `A_WolfAttack`), `CMakeLists.txt` (`shadowaim.cpp`).
- Railguns: `p_local.h` (`FRailParams`, `RAF_NORANDOMPUFFZ`), `p_map.cpp` (`ProcessRailHit`'s limit, `P_RailAttack`,
  `P_RailAttackWithPossibleSpread`), `p_effect.{h,cpp}` (`P_DrawRailTrail`'s spiral), `p_enemy.cpp` (`A_Railgun`),
  `g_doom/a_doomweaps.cpp` (`A_FireRailgun`), `thingdef/thingdef_codeptr.cpp` (`A_RailAttack`, `A_CustomRailgun`),
  `protocolspec/spec.weapons.txt`, `sv_commands.{h,cpp}` and `cl_main.cpp` (`WeaponRailgun`'s `spiralOffset`).
- Bullet missiles: `p_local.h` (`LAF_NOINTERACT`), `p_map.cpp` (`P_LineAttack`'s stand-in puff),
  `thingdef/thingdef_codeptr.cpp` (`AimBulletMissile`, `FireCustomBulletMissile`, `FireBulletMissile`,
  `A_CustomBulletAttack`, `A_FireBulletsHelper`, `A_CustomFireBullets`, `A_FireBullets`), `g_doom/a_doomweaps.cpp`
  (`A_CustomFireBullets`' declaration), `features/net-replication/actorstate` (`SendSpawnedMissile`), `p_enemy.cpp`
  (`A_Face`'s pitch).
- User states: `p_pspr.cpp` (the `WRF_` enum and button table, `P_SetPsprite`, `A_WeaponReady`, `P_CheckWeaponButtons`
  in place of `P_CheckWeaponReload`/`P_CheckWeaponZoom` and `P_ReloadWeapon`/`P_ZoomWeapon`), `g_shared/a_pickups.h` and
  `a_weapons.cpp` (`GetStateForButtonName` in place of `GetRelState`/`GetZoomState`), `d_player.h` (`WF_USER1OK`-`4`,
  16-bit `WeaponState`), `p_user.cpp` (its save), `namedef.h` (`User1`-`User4`), `wadsrc/static/menudef.txt` (the four
  controls).
- Inventory, morphing and monsters: `thingdef/thingdef_codeptr.cpp` (`A_SetInventory`, `A_SetChaseThreshold`),
  `g_shared/a_pickups.cpp` and `p_local.h` (`P_TakeItemBy`), `p_acs.cpp` (`DoTakeInv` through it), `g_shared/a_morph.cpp`
  (`A_Morph`), `g_doom/a_doomweaps.cpp` (`A_RadiusDamageSelf`), `g_doom/a_painelemental.cpp` (`A_PainShootSkull`),
  `g_doom/a_scriptedmarine.cpp` (`A_M_Refire`), `g_strife/a_strifestuff.cpp` (`A_TossGib`), `p_enemy.cpp`
  (`A_CheckForResurrection`), `thingdef/thingdef.h`
  (`ACTION_SET_RESULT`), `actor.h` and `p_mobj.cpp` (`DefThreshold` and its save), `thingdef/thingdef_properties.cpp`
  (`DefThreshold` onto the defaults), `version.h` (SAVEVER 4562). The drop amount: `actor.h` and `p_mobj.cpp`
  (`DropInventory`), `g_shared/a_pickups.{h,cpp}`, `a_artifacts.{h,cpp}`, `a_armor.cpp`, `a_weapons.cpp`,
  `g_strife/a_strifeglobal.h`, `a_coin.cpp` and `a_strifestuff.cpp` (`CreateTossable`), `sv_commands.{h,cpp}`,
  `cl_main.cpp` and `protocolspec/spec.players.txt` (`PlayerDropInventory`'s amount).
- Sounds, the view and the status bar: `thingdef/thingdef_codeptr.cpp` (`StopSoundFromState`, `A_StopSound`,
  `A_StopSounds`, `A_StopAllSounds`, `A_SoundVolume`, `A_SoundPitch`, `StartSoundFromState`, `A_StartSound`,
  `A_StartSoundIfNotSame`, `A_SetBlend`, `A_SetMugshotState`), `p_pspr.cpp` (`OverlayOffset`, `A_OverlayOffset`, `A_WeaponOffset`),
  `g_shared/a_sharedglobal.h` and `a_flashfader.cpp` (`Terminate`, its save and send), `version.h` (SAVEVER 4563),
  `sv_commands.{h,cpp}` (`DoFlashFader`'s last byte, `SetMugShotState` to one client), `cl_main.cpp` (both received),
  `p_acs.cpp` (`PCD_SETMUGSHOTSTATE`), `features/net-replication/effects` (`SendMugShotState`), `mcp_rpc.cpp`
  (`player.camera`'s `wsx`, `wsy`, `blendA` and `mugshot`), `tools/data/protocol-snapshot.txt`. `A_CopySpriteFrame` and
  `A_SprayDecal` in `thingdef/thingdef_codeptr.cpp`, `SendCopiedLook` in `features/net-replication/effects.{h,cpp}`,
  `SetThingSpriteFrame` in `sv_commands.{h,cpp}`, `cl_main.cpp`,
  `network_enums.h` and `protocolspec/spec.misc.txt`, `features/decals` (`MarkActorSpray`, `kSourceActorSpray`,
  `ComputeSprayDirection`) and `features/net-snapshot/capture.{h,cpp}` (`IsSpawnerState`).
- `A_SoundPitch`, `startTime` and `A_PlaySound`'s `local` and `pitch`: `thingdef/thingdef_codeptr.cpp` (`A_PlaySound`),
  `p_acs.cpp` (local `PlaySound` through `PlayLocalSound`), `d_dehacked.cpp` (`A_WeaponSound`'s count), `s_sound.{h,cpp}` (`S_ChangeSoundPitch`, `DeferredPitches`, `S_Sound`'s and
  `S_StartSound`'s `startTime`, `S_RestartSound`, `listsoundchannels`), `sound/i_sound.{h,cpp}` and
  `sound/i_soundinternal.h` (`ChannelPitch`, `GetPlaybackRate`, the starts' `startTime`, `StartOffset`),
  `features/openal-sound/oalsound.{h,cpp}` (`StartAt`, `ChannelPitch`, `SetChannelPitches`, `GetPlaybackRate`) and
  `computation/oal_playback_compute` (`ComputeStartTimeOffset`), `features/sound-overlap/computation/sound_overlap_compute`
  (the record's pitch, `ComputeLoopingSoundPitch`), `sv_main.{h,cpp}` (`SERVER_UpdateLoopingChannels`'s pitch,
  `SERVER_SetLoopingPitch`, the joiner's loops), `features/net-replication/effects` (`SendSoundPitch`, `PlayLocalSound`),
  `protocolspec/spec.misc.txt`, `network_enums.h` (SVC2 109, 110), `sv_commands.{h,cpp}`, `cl_main.cpp`,
  `features/net-snapshot/ghostactor.cpp` (both resolve through a mirror), `wadsrc/static/actors/actor.txt`,
  `tests/CMakeLists.txt` (the net tests link `actionparams_compute`), `tools/data/protocol-snapshot.txt`.
- `NOSAVEGAME`: `dobject.h` (`OF_Transient`), `dobjtype.cpp` (`CreateNew`), `dthinker.cpp` (`SaveList`), `farchive.cpp`
  (`WriteObject`), `thingdef/thingdef_data.cpp`, `tools/data/flag-bits-snapshot.txt`.
- `CLIENTSIDE`: `dobject.h` (`OF_ClientSide`), `dobjtype.cpp` (`CreateNew`), `thingdef/thingdef_data.cpp`,
  `thingdef/thingdef.cpp` (`FinishActor`), `info.{h,cpp}` (`GetClientSideTics`, `GetReplacement`, `GetReplacee`),
  `actor.h` and `p_mobj.cpp` (the TID hashes, `StaticSpawn`, `GetTics`, `P_HitFloor`, `P_SpawnSplashPiece`), `p_maputl.cpp`
  (`LinkToWorld`), `p_enemy.cpp` (`P_RecursiveSound`, `P_LookForMonsters`, `CheckBossDeath`, `P_Massacre`), `p_spec.cpp`
  (`P_SectorDamage`), `p_acs.cpp` (`ThingCount`), `p_lnspec.cpp` (`Thing_Destroy`), `thingdef/thingdef_codeptr.cpp`
  (children, siblings, `A_RadiusGive`, `A_Warp`), `features/actor-flags/actorflags.cpp`, `tools/data/flag-bits-snapshot.txt`.
- `MAKEFOOTSTEPS`: `d_player.h` (`PPF_MAKEFOOTSTEPS`, the pawn's `TerrainSteps`), `p_user.cpp` (`P_PlayerThink`),
  `p_terrain.{h,cpp}` (the step keywords, `GEN_Tics`, `GEN_Double`), `p_local.h` and `p_mobj.cpp` (`P_HitWater`'s
  `THW_` flags, `P_SpawnSplashPiece`), `thingdef/thingdef_data.cpp`, `wadsrc/static/menudef.txt`, `CMakeLists.txt`,
  `tools/data/flag-bits-snapshot.txt`.
- Sprite offsets and view angles: `thingdef/thingdef_codeptr.cpp` (`A_SpriteOffset`, `SetViewAngleAction`,
  `A_SetViewAngle`, `A_SetViewPitch`, `A_SetViewRoll`, `A_SetPitch`'s clamp), `thingdef/thingdef_data.cpp` (the
  `FLIPSPRITEOFFSETX`, `FLIPSPRITEOFFSETY` and `ABSVIEWANGLES` rows), `actor.h` and `p_mobj.cpp` (the `ZxActorExt` fields,
  `SetViewAngleOf`, their save), `version.h` (SAVEVER 4566), `d_player.h` and `p_user.cpp` (`CF_INTERPVIEWANGLES`),
  `r_utility.{h,cpp}` (`viewroll`, the base angles and the interpolated offset), `features/viewsetup/viewsetup.cpp` (the
  roll), `features/viewsetup/computation/viewsetup_compute`, `features/gamecopy/fields.h` and `gamecopy.cpp`,
  `features/sprites/spritebuild.cpp` and `computation/spritequad_compute` (`ComputeSpriteOffsetShift`),
  `protocolspec/spec.misc.txt`, `network.h` (`SPRITEORIENT_OFFSET`), `network_enums.h` (SVC2 108),
  `sv_commands.{h,cpp}`, `cl_main.cpp`, `sv_main.cpp` (`server_SendSetLookTo`, the joiner's), `features/net-replication/effects`
  (`SendSpriteOffset`, `SendViewAngles`), `features/net-snapshot/capture.cpp`, `mcp_rpc.cpp` and `features/mcp-bridge`'s
  `WorldActorRow` (`sox`, `soy`, `vyaw`, `vpitch`, `vroll`; `view.angle`'s roll), `wadsrc/static/actors/actor.txt`,
  `tools/data/protocol-snapshot.txt`.
- Strings and states: `thingdef/thingdef_type.h` (`VAL_String`), `thingdef/thingdef_exp.{h,cpp}` (`ExpVal`'s string, the
  literal's text, `FxCompareEq`'s kind, `ParseFunctionCall`, `state()`), `thingdef/thingdef_expression.cpp`
  (`EvalExpressionString`, `FxCompareEq`), `thingdef/thingdef.h` (`ACTION_PARAM_STRING`), `thingdef/thingdef_parse.cpp`
  (a string parameter's call, a jump target's expression), `thingdef/thingdef_states.cpp` (`SetParsingStateIndex`).
- Sprite angles: `actor.h` and `p_mobj.cpp` (the `ZxActorExt` fields and their save), `version.h` (SAVEVER 4567),
  `thingdef/thingdef_data.cpp` (`SPRITEANGLE`), `thingdef/thingdef_properties.cpp`, `thingdef/thingdef_codeptr.cpp`
  (`SetSpriteAngleAction`), `features/sprites/computation/spriteframe_compute` (`ComputeSpriteViewAngle`),
  `features/sprites/spritebuild.cpp`, `features/sprites/modelbuild.cpp`, `am_map.cpp`, `features/gamecopy/fields.h` and
  `gamecopy.cpp`, `network.h` (`SPRITEORIENT_SPRITEANGLES`), `protocolspec/spec.misc.txt`, `sv_commands.cpp`,
  `cl_main.cpp`, `sv_main.cpp` (`server_SendSetLookTo`), `features/net-replication/effects` (`SendSpriteAngles`),
  `features/net-snapshot/capture.cpp`, `mcp_rpc.cpp` and `features/mcp-bridge`'s `WorldActorRow` (`sang`, `srot`),
  `wadsrc/static/actors/actor.txt`, `tools/data/flag-bits-snapshot.txt`.
- Sprite looks: `actor.h` (the `ZxActorExt` fields), `p_mobj.cpp` (`AActor::Tick` calls `SaveShownStart`),
  `thingdef/thingdef_data.cpp` (the eight flags' names), `thingdef/thingdef_properties.cpp`, `features/gamecopy/fields.h`
  and `gamecopy.cpp` (`TakeActor`'s blend starts, light and masks), `features/sprites/spritebuild.cpp` (`SubjectOf`'s
  shown turn, scale, alpha and position, `NeverDrawn`, the mask, the light, the angled roll and the tic stream's
  eligibility), `features/sprites/computation/spritequad_compute`, `features/sprites/modelbuild.{h,cpp}` (`ShownTurn`).
  `A_SetVisibleRotation`: `thingdef/thingdef_codeptr.cpp`, `wadsrc/static/actors/actor.txt` and `constants.txt` (`VRF_`),
  `p_mobj.cpp` (the save), `version.h` (SAVEVER 4576), `network.h` (`SPRITEORIENT_VISIBLEROTATION`),
  `protocolspec/spec.misc.txt`, `sv_commands.cpp`, `cl_main.cpp`, `sv_main.cpp` (`server_SendSetLookTo`),
  `features/net-replication/effects` (`SendVisibleRotation`), `features/net-snapshot/capture.cpp` (its client marks),
  `mcp_rpc.cpp` and `features/mcp-bridge`'s `WorldActorRow`.
- Colour render styles: `r_data/renderstyle.{h,cpp}` (the styles, factors, `LegacyRenderStyles` and `GetAlpha`),
  `thingdef/thingdef_properties.cpp`, `p_udmf.cpp` and `namedef.h` (the names), `p_mobj.cpp` (`PrintMiscActorInfo`'s
  name past the list), `wadsrc/static/actors/constants.txt`, `features/sprites/computation/spritestyle_compute` and
  `spritebuild.cpp`, `features/levelmesh/projdecals.cpp` and `walldecals.cpp` (the blend mode's source factor),
  `features/hwrender/computation/worldpipelines_compute`, `features/hwrender/diligent/dgpipelines.cpp`
  (`SetBlendEquation`'s factors).
- Weapon layers: `p_pspr.{h,cpp}` (the `PSPF_` values, the fields and their save, the new actions, `OverlayOffset`'s
  `WOF_RELATIVE`, `A_OverlayScale`'s `WOF_ZEROY`), `computation/psprite_overlay_compute`,
  `features/sprites/computation/pspritequad_compute`, `features/sprites/pspritebuild.cpp` (`LayerQuad`'s corners and
  history, `LayerTranslation`), `features/draw2d/computation/quad2d_compute.h` (`kQuadFree`),
  `features/hwrender/diligent/dg2d.cpp`, `thingdef/thingdef_codeptr.cpp` (`DoJump` sends every layer's jump),
  `protocolspec/spec.misc.txt`, `network_enums.h` (SVC2 111), `sv_commands.cpp` (`SERVERCOMMANDS_SetPlayerPSprite`),
  `cl_main.cpp` (`client_PSpriteState`), `mcp_rpc.cpp` and `features/mcp-bridge`'s `PSpriteLayerRow` (`player.layers`),
  `wadsrc/static/actors/shared/inventory.txt`, `constants.txt`, `tools/data/protocol-snapshot.txt`.

- State use: `thingdef/thingdef_states.cpp` (`ParseStates`'s qualifier and use), `thingdef/thingdef.h` and
  `thingdef/thingdef_expression.cpp` (`FStateExpression::selfAmbiguous`, `ResolveAll`, `FxIdentifier::Resolve`'s
  warning, `FxClassMember`'s `ownerCheck`), `thingdef/thingdef_exp.{h,cpp}` (`FCompileContext::selfAmbiguous`,
  `ParseExpression`, `ParseFunctionCall`).
- `thingdef/thingdef_function.cpp`: `FxGlobalFunctionCall::StaticCreate` asks `CreateGlobalCall` for a name it lacks.
- `thingdef/thingdef_expression.cpp`: the new `DEFINE_MEMBER_VARIABLE`s; `FxFunctionCall::Resolve` no longer resolves a
  null call; `FxArrayElement` reads float arrays, and refuses a constant index past the array at load
  (`ComputeArrayIndexInBounds`); `GetVariableValue` reads fixed-point and BAM values as their shortest decimal and
  `FxClassMember` (`exactField`) the doubles written; division by 0 and an index past an array name their class and
  line (`RuntimeFault`).
- `thingdef/thingdef.cpp` (`DecoDerivedClass`), `thingdef/olddecorations.cpp`, `gi.{h,cpp}` and `g_mapinfo.cpp`
  (`fua_duplicateclasses`): a second class of a name renamed as UZDoom does, unless GAMEINFO keeps the later one;
  `d_dehacked.cpp` (`FinishDehPatch`) skips a `DehackedPickupN` name a mod holds.
- Exact values: `actor.h` (`ZxActorExt::FuaExact`), `p_mobj.cpp` and `version.h` (SAVEVER 4572),
  `thingdef/thingdef_codeptr.cpp` (`WriteNativeField`, `A_SetAngle`, `A_SetPitch`, `A_SetRoll`, `A_SetScale`,
  `A_SetRenderStyle`, `A_SetTranslucent`; `A_SetPitch`'s `SPF_FORCECLAMP` stops at UZDoom's 89 degrees, uzdoom@eaba63e13b),
  `features/decorate-blocks/computation/blocks_compute.h` (`kNativeFields`).
- `thingdef/thingdef_parse.cpp` (`ParseActionDef`): a mod's `action native` line stops the load whatever it names, as
  UZDoom's does.
- `self`, `invoker` and `stateinfo`: `info.h` (`CallAction` holds the action's context), `p_pspr.cpp` (`P_SetPsprite`
  passes its layer), `thingdef/thingdef_exp.cpp` (`ParseExpression0`'s `self` and names, `ParseExpressionA`'s `.`),
  `thingdef/thingdef_exp.h` (`AsImplicitPointer`, a pointer's truth), `thingdef/thingdef_expression.cpp` (`FxCompareEq`
  on pointers), `features/decorate-blocks/blocks.cpp` (`FxBlockAssign` writes the target's own object).
- `thingdef/thingdef_parse.cpp`: `ParseUserVariable` takes `float` and lays it out through `ComputeUserVarLayout`.
- Client random: `m_random.{h,cpp}` (`CRNGList`, `bClient`, `pr_crandom`, the client constructors, `FCRandom`, `StaticFindRNG`'s
  `client`, `StaticClearRandom` seeding both lists, `operator()` and `Random2` through `ComputeDrawsOnDoomTable`),
  the effect streams declared `FCRandom` in `p_lights.cpp`, `a_dynlight.cpp`, `a_quake.cpp`, `r_utility.cpp`,
  `animations.cpp`, `p_switch.cpp`, `decallib.cpp`, `p_effect.cpp`, `s_sound.cpp`, `s_advsound.cpp`, `s_sndseq.cpp`,
  `p_conversation.cpp`, `sbarinfo_commands.cpp`, `info.{h,cpp}` and `p_mobj.cpp`,
  `thingdef/thingdef_exp.cpp` (`ParseRandomCall`, the family's keywords and the client names in `ParseExpression0`).
- `thingdef/thingdef_codeptr.cpp`: the user-variable setters (a miss named with its class and line), `A_Damage*` and `A_Kill*` on one helper each, `A_Explode`,
  `DoJumpIfCloser`, `A_SetScale`, `InitSpawnedItem`'s `SXF_IS*`, `A_Log`, `A_LogInt`, `A_LogFloat`, the new jumps and
  setters, `A_SetTranslation` and `A_fua_ResetTranslation`.
- `thingdef/thingdef_properties.cpp`: the new properties.
- `actor.h`: the `AMETA_` keys of the class properties, and the `DefThreshold` field.
- `p_acs.cpp`, `p_acs.h`: `P_PlayerInputValue` and `P_FindScriptCVar`, shared with ACS's `GetPlayerInput` and
  `GetCVar`; ACS `SetUserVariable` and `GetUserVariable` through `uservars`.
- `dobject.cpp`: `ResetUserVars` and `SerializeUserVars` by element type.
- `p_enemy.cpp` (`SuggestMissileAttack`, `P_LookForEnemies`), `p_interaction.cpp` (self damage, `DefThreshold`),
  `p_mobj.cpp` (stealth fade, nightmare respawn), `g_strife/a_rebels.cpp` (`DefThreshold`).
- `features/acs-parity`: the proximity scan's counting mode and `Proximity`, which `A_CheckProximity` and
  `CountProximity` share with ACS.
- `features/net-snapshot/capture.cpp`: `A_SetUserVarFloat` is cosmetic-safe as `A_SetUserVar` is.
- `wadsrc/static/actors/actor.txt`, `constants.txt`: the declarations, fields and constants.
- Constants and action flags: `g_doom/a_doomweaps.cpp` (`A_Saw`), `thingdef/thingdef_codeptr.cpp` (`A_Teleport`),
  `g_hexen/a_blastradius.cpp` (`A_Blast`) and `a_hexenmisc.cpp`, `p_enemy.h` (`P_IsVisible`), `g_shared/a_morph.{h,cpp}`
  (the new `MORPH_` values, `P_MorphPlayer`, `P_UndoPlayerMorph`, `P_MorphMonster`), `thingdef/thingdef_parse.cpp`
  (`ParseMorphStyle`).
- Flag words: `actor.h` (UZDoom's `MF7_`/`MF8_`/`MF9_`, `FUAF_`, `fua_flags`), `p_mobj.cpp` (`AActor::Serialize`'s remap
  and the asserts tying it to the enums), `version.h` (SAVEVER 4538), `network.h` (`FLAGSET_FUAFLAGS`), `cl_main.cpp`,
  `sv_commands.cpp`, `thingdef/thingdef_codeptr.cpp` (`A_ChangeFlag`), `thingdef/thingdef_data.cpp`,
  `thingdef/thingdef_properties.cpp` (`ClearFlags`), `p_map.cpp` (the ripper), `d_dehacked.cpp` and `p_enemy.cpp`
  (`FULLVOLDEATH`).
- Render and bounce flagsets: `network.h`, `sv_commands.cpp` (`SetThingFlags`, the joiner's flags), `cl_main.cpp`,
  `thingdef/thingdef_codeptr.cpp` (`A_ChangeFlag`), `actor.h` and `p_mobj.cpp` (32-bit `BounceFlags`), `version.h`
  (4538); `features/net-replication`'s `ComputeClientAppliedFlags`.
- Render words: `actor.h` (UZDoom's `RF_`/`RF2_`, `renderflags2`), `p_mobj.cpp` (`AActor::Serialize`'s `renderflags2` and
  its remap), `version.h` (4539), `network.h` (`FLAGSET_RENDERFLAGS2`), `cl_main.cpp`, `sv_commands.cpp`,
  `thingdef/thingdef_codeptr.cpp`, `thingdef/thingdef_data.cpp` (`LIGHTMULTALPHA`), `features/gamecopy/lights.cpp`.
- Flat and wall sprites: `thingdef/thingdef_data.cpp` (`FLATSPRITE`, `WALLSPRITE`), `features/sprites/spritebuild.cpp`
  (`DeriveSprite`), `features/sprites/computation/spritequad_compute` (`ComputeFlatSpriteCorners`) and
  `features/materials/spriteframe` (`gl_GetActorSpriteFrame`'s fixed rotation).
- Warping, particles, CVARINFO and spawn ids: `thingdef/thingdef_codeptr.cpp` (`A_Warp`, `A_SpawnParticle`),
  `wadsrc/static/actors/actor.txt` and `constants.txt`, `features/acs-parity/computation/acsparity_compute`
  (`ComputeActorParticle`, `ComputeParticleHeld`), `p_effect.{h,cpp}` (`notimefreeze`, the per-particle freeze),
  `p_tick.cpp`, `features/net-snapshot/capture.cpp` (the cosmetic list), `features/net-replication/actorstate.cpp`
  (`SendMovedThing` skips a client-handled actor), `d_main.cpp` (`ParseCVarInfo`), `computation/cvarinfo_compute`,
  `c_cvars.{h,cpp}` (`CVAR_CHEAT`), `thingdef/thingdef_properties.cpp` (`SpawnID`).
- Roll pivot: `features/sprites/computation/spritequad_compute` (`ComputeSpriteCorners`' roll origin),
  `features/sprites/spritebuild.cpp`, and the `ROLLCENTER` row in
  `thingdef/thingdef_data.cpp`.
- Square pixels: `features/sprites/computation/spritequad_compute` (`ComputeSpriteSquarePixels`, the stretch in
  `ComputeSpriteCorners`), `features/sprites/spritebuild.cpp`,
  `features/hwrender/computation/spritepack_compute` and `sceneconstants_compute` (`spriteStretch` in `uFixedRange.w`),
  `features/hwrender/diligent/dgscene_glsl.h` (`kDynamicVS`), `dgdynamic.cpp`, `dgviews.cpp`, and the `SQUAREPIXELS` and
  `STRETCHPIXELS` rows in `thingdef/thingdef_data.cpp`.
- Face camera: `features/sprites/computation/spritequad_compute` (`ComputeSpriteFacesCamera`, the turn in
  `ComputeSpriteCorners`) and `spritestyle_compute` (`faceCamera`), `features/sprites/spritebuild.cpp`,
  `features/hwrender/computation/spritepack_compute` (`SpriteFrameView`, the face bit in word 27),
  `features/hwrender/diligent/dgscene_glsl.h` (`kDynamicVS`), `dgdynamic.cpp`, `features/levelmesh/staticmesh.h` (`gpuFace`),
  `features/rendersettings/rendersettings.cpp` and `features/cvar-alias` (the two settings), `wadsrc/static/menudef.z`, and the two rows in
  `thingdef/thingdef_data.cpp`.
- Classic transparency: `thingdef/thingdef.cpp` (`LoadActors`), `d_dehacked.cpp` (`PatchThing`, `DEH_ChangeVanillaFlags`,
  `DEH_CheckVanillaFlags`), `thingdef/thingdef_codeptr.cpp` (`MBF21_ChangeFlags`' sends),
  `features/sprites/computation/spritestyle_compute` (`vanillaSolid`), `features/sprites/spritebuild.cpp`,
  `wadsrc/static/menudef.txt`, the stock actors in `wadsrc/static/actors` (the
  Lost Soul's style among them), the
  `ZDOOMTRANS` row in `thingdef/thingdef_data.cpp`, and `mcp_rpc.cpp` with `features/mcp-bridge`'s `WorldActorRow`
  (alpha, style, flags, flags8, bounce flags).
- Mirror and light flags: `actor.h` (`renderflags2` and `fillcolor` swap places), `features/gamecopy/fields.h` and
  `gamecopy.cpp` (`renderflags2`, and `fillcolor` read only for a stencil style), `features/sprites/spritebuild.cpp` (`ViewRejects`),
  `features/levelmesh/pointlight.cpp` (`ActorLight`), and their rows
  in `thingdef/thingdef_data.cpp`.
- Sprite flips: `features/materials/spriteframe.{h,cpp}` (`gl_GetActorSpriteFrame`),
  `features/sprites/spritebuild.cpp` (`DeriveSprite`, `TicPieceHolds`), `features/sprites/computation/spriteframe_compute`,
  and their rows in `thingdef/thingdef_data.cpp`.
- Gameplay flags: `p_interaction.cpp` (`P_DamageMobj`, `P_PoisonDamage`, `OkayToSwitchTarget`), `p_map.cpp`
  (`PIT_CheckThing`, `P_TestMobjZ`, `P_RadiusAttack`, `ProcessRailHit`), `p_mobj.cpp` (`P_XYMovement`,
  `P_ZMovement`, `AdjustReflectionAngle`, `Slam`, `CanSeek`), `p_enemy.cpp` (`P_NewChaseDir`, `P_IsVisible`,
  `LookForEnemiesInBlock`, `P_LookForPlayers`, `A_Chase`), `p_sight.cpp`, `p_conversation.cpp`,
  `g_shared/a_fastprojectile.cpp`, and their rows in `thingdef/thingdef_data.cpp`.
- Field reads and checks: `thingdef/thingdef_expression.cpp` (`FxIdentifier::Resolve` asks `CreateFieldRead` before the
  globals), `thingdef/thingdef_codeptr.cpp` (each `A_` check jump calls its `checks.h` body), `g_shared/a_keys.{h,cpp}`
  (`P_CheckKeys`' `quiet`), `actor.h` and `p_mobj.cpp` (`SpawnTime`, set in `StaticSpawn`, saved from SAVEVER 4573, and
  `GetDefaultSpeed` no longer static), `version.h` (4573).
- UZDoom's parameters: `p_pspr.{h,cpp}` (`A_Lower` and `A_Raise` take a speed, `P_RaiseWeaponStep`), `g_hexen/a_fighteraxe.cpp`
  (raises through `P_RaiseWeaponStep`), `g_doom/a_doomweaps.cpp` (`A_FireRailgun`'s offset), `p_enemy.{h,cpp}` (`P_DropItem`'s
  `nomodifydrop`), `p_local.h` and `p_map.cpp` (`P_RadiusAttack`'s double distances), `thingdef/thingdef_codeptr.cpp`
  (`A_PlayWeaponSound`, `A_DropItem`, the fractional side offsets, `A_Explode`'s and `A_RadiusThrust`'s distances,
  `A_Teleport` looking up its `Teleport` state after the move through `ComputeTeleportJumps` and `ComputeTeleportSendsMove`), and
  the declarations in `actor.txt`, `shared/inventory.txt` and `strife/strifeweapons.txt`.

## Tests

- The `computation/*_compute_test.cpp`, and `features/acs-parity`'s counting test.
- `fuactl scenarios decorateuzdoom` (`tools/fuactl/scenarios/decorateuzdoom.mjs`): one check actor per feature spawns a
  pass or fail marker, judged offline, then on a server and on a player and an observer; translation and scale are read
  off the actors' rows. A build without this feature crashes loading it.
- `node scenarios/decorateuzdoom.mjs --uzdoom` runs the checks without ours-only ones in a UZDoom build and judges its
  log, so each expectation is UZDoom's own: 172 of 172 pass there.
- `fuactl scenarios decoraterandom` (`tools/fuactl/scenarios/decoraterandom.mjs`): the crandom family, 64 rounds of
  draws each in range and `crandom(3, 5)` reaching both ends, from a world actor and a client-side one; the same
  `rngseed` repeating `crandom[ZxSeq]`; and `sim.rngdump` holding the playsim's `ZxIso` as seeded while
  `crandom[ZxIso]` draws every tic, after a save's load too, and on the server and every client. A build whose named
  crandom took the playsim's stream fails it everywhere; a build without crandom stops loading it. `--uzdoom` runs the
  shared checks in UZDoom.
- `fuactl scenarios decorateweapons` (`tools/fuactl/scenarios/decorateweapons.mjs`): a player punches with
  `CPF_STEALARMOR`, fires an empty `A_ReFire("", false)` gun and uses an `SWF_SELECTPRIORITY` item, each judged by
  the inventory it leaves, offline and on the player's client; `--uzdoom` plays the same in UZDoom. Each step fails
  on a build without them once `CPF_STEALARMOR` is a number and the other two calls lose their new argument, and the
  punch fails on the legacy netcode's client with `SetPlayerArmor` dropped (`fua_debug_netdrop=15`). It goes on to
  items that `A_SetInventory` the player up and down (dropping `TakeInventory`, 176, fails the take), a gun whose
  `WRF_ALLOWUSER2` state marks the player through a script only the server runs (an unallowed `User1` must not), a
  rail whose `limit` of 2 stops it in the second of three things in line (counted by the puffs that mark the player,
  3 with no limit), an `A_FireBullets` whose missile marks the player only when it holds the puff as its tracer and
  turns to it, and an item that `A_Morph`s the player, judged by the morph weapon they then hold.
  The item and weapon flags' steps teleport the player (frozen 18 tics, 7 as a morphed class with its own
  `Player.TeleportFreezeTime`, none with a `NOTELEPORTFREEZE` powerup), sample a running-out powerup's blend
  (`player.camera`'s `invBlendA`) blinking and, with `NOSCREENBLINK`, steady, and kill the player holding a
  `NODEATHDESELECT` weapon, whose Ready state then marks every tic, with and without `NODEATHINPUT`'s User1. A second
  kill online waits out the server's ten-second suicide limit.
- `fuactl scenarios dmflagitems` (`tools/fuactl/scenarios/dmflagitems.mjs`): stock and own items under `sv_nohealth`
  and `sv_noarmor` with `alwaysapplydmflags`, offline, on the legacy netcode and on the snapshot overhaul, and in
  UZDoom (`--uzdoom`). An older build keeps a `HealthPickup` under `sv_nohealth`.
- `node uzdoom/masternoseeparity.mjs`: three sprites, plain, `MASTERNOSEE` with the player as master and `MASTERNOSEE`
  masterless, read by colour against UZDoom's picture on each API.
- `decorateuzdoom`'s `stockitemflags` and `itemweaponflags` read the new flags on stock and own classes.
- `fuactl scenarios decorateflags` (`tools/fuactl/scenarios/decorateflags.mjs`): the moved flags read back at map start,
  from this build's save, from a save an older build wrote (`--old PATH` or `FUACTL_OLD_ENGINE`), and on a server, its
  player, observer and late joiner. It fails with the remap left out, and online with `SetThingFlags` dropped.
- `tools/flag_bits_snapshot.py` (CI): every DECORATE flag's bit, refusing a moved one until SAVEVER is bumped.
- The gameplay flags are decorateuzdoom checks, so `--uzdoom` holds them to UZDoom too (172 of 172 pass there); each
  behaviour check fails with its flag taken out.
- The shadow aim checks (`shadowaim`, `shadowaimfactor`, `shadowblock`, `shadowpenalty`, `shadowaimvert`,
  `shadowmissilevert`, `shadowbulletvert`) each fail with the shadow checks taken out, and `railaimdirect` crashes that
  build at the old table read. The random ones face four times, so a false result is one in 2^32.
- The chase, explosion, raise, give and missile checks are decorateuzdoom checks too. Fifteen of them parse on a build
  without them once the new constants are written as numbers, and each fails there by its behaviour; the rest are new
  syntax. The inventory, morph and monster checks (`setinventory`, `radiusdamageself`, `painshootskull`,
  `checkforresurrection`, `mrefire`, `chasethreshold`, `morphmonster`, `tossgib`) are new syntax there too.
- The railgun checks: `railcustomargs` holds `A_CustomRailgun`'s new arguments to UZDoom's, its limit unused;
  `railpuffz` fails without `RGF_NORANDOMPUFFZ` (its puff lands up to 4 off) and `railveleffect` with a `veleffect` of
  3, in both engines. The trail's spiral start is covered by `ComputeRailgunExtended`'s test and the protocol golden.
- The bullet missile checks: `bulletmissile` fails without its missile, without `CBAF_PUFFTRACER`, with no sideways
  offset and with a spawn height of 0, in both engines. `facepitch` and `faceshort` fail on a build without A_Face's
  fixes. Our DECORATE reads `pitch` from 0 to 360 and UZDoom's from -90 to 90, so `facepitch` accepts either.
- `setfriendly`, `changecount`, `changelink`, `setrenderstyle` and `facemovement` are shared checks. Five live actors
  (`ZxLiveStyle`, `ZxLiveFriend`, `ZxLiveLink`, `ZxLiveCount`, against `ZxLiveAddRef`'s style) are judged on each
  client against the server, on the bits each change sets, since a snapshot client hides its legacy copy with
  `NOSECTOR`. With `SetThingFlags` and `SetThingProperty` dropped (`fua_debug_netdrop=62,65`), all four fail on lan
  clients.
- `soundsblend` (shared) runs every new sound, blend, mugshot and weapon-offset call on a monster in both engines. What
  they do is judged where it shows: the sound-channels skill's `FuaOvStopSounds`, `FuaOvStopAll`, `FuaOvVolume` and
  `FuaOvIfNotSame` emitters, offline, on a player and on a late joiner; dropping `StopSound` (`fua_debug_netdrop=232/44`)
  fails the stops on a snapshot client, and dropping `FuaSoundVolume` (`232/103`) the volume. decorateweapons's
  `weaponoffset`, `blendfadein`, `blendclears` and `mugshot` steps read `player.camera`, and its observer must keep its
  own face; dropping `SetMugShotState` (`232/22`) fails the player. `FlashFaderWire` holds the fade's last byte.
- `constnumbers`, `morphstylename`, `teleportoverride`, `teleportsensitivez` and `blastvisible` are shared checks, and
  the live `ZxLiveBeast` (an Ice monster morphed with `MRF_TRANSFERTRANSLATION`) is held to `ZxLiveIceRef`'s
  translation on the server and every client. decorateweapons's `sawpuffz` marks only a puff at the attack's height of 36, `morphinvuln` refuses an
  invulnerable player's own plain morph, and `morphplayer` and `morphkeeparmor` morph them under
  `MRF_IGNOREINVULN|MRF_KEEPARMOR`, keeping 100 armor. With the new constants but none of the engine changes, all of
  them fail offline and on legacy and snapshot clients, `morphkeeparmor` fails alone with only the armor kept out, and
  `morphstylename`'s property stops the load without its name.
- `dropamount` (shared) drops 3, then one, then 40 of 10 held. The live `ZxLiveCopy` copies a spawned source's sprite
  and is judged on the server and on legacy clients. A snapshot client draws its state's sprite, since only the state
  crosses the snapshot wire, so it is not held to the copy. `SpriteFrameWire` holds `SetThingSpriteFrame`'s bytes and
  `DropAmountWire` `PlayerDropInventory`'s amount.
- `fuactl scenarios decoratespray` (`tools/fuactl/scenarios/decoratespray.mjs`): three sprayers a script spawns mark a
  wall twice offline, and on each client of a legacy and a snapshot netgame while the server holds none.
- `node uzdoom/copyspriteframeparity.mjs` and `node uzdoom/spraydecalparity.mjs` hold the copied sprite and the marks'
  places to UZDoom's pictures.
- A variant of this tree with the amount ignored, the copy and the spray taken out fails `dropamount`, `ZxLiveCopy`,
  every `decoratespray` case and both parity scripts.
- The live `ZxLiveOffset`, `ZxLiveView`, `ZxLiveViewMaster` (a child turning its master's view) and `ZxLiveViewClamp`
  (`SPF_FORCECLAMP` at 89) are read off the actors' rows on the server and every client; dropping
  `SetThingViewAngles` and the offset (`fua_debug_netdrop=232/108,232/72`) fails `ZxLiveViewMaster` on legacy clients.
- `fuactl scenarios decorateview` (`tools/fuactl/scenarios/decorateview.mjs`): a pickup and a weapon's fire turn the
  player's view, judged on its own client and on its body as the server and an observer list it, offline and on legacy
  and snapshot netgames. A thing an open script shifts and rolls before anyone joins must reach every client; the same
  drop fails it on legacy clients.
- `node uzdoom/spriteoffsetparity.mjs` and `node uzdoom/viewanglesparity.mjs` hold the shifted sprites' places and the
  turned views' moves to UZDoom's pictures.
- `ViewAnglesWire` and `SpriteOffsetWire` hold the two commands' bytes.
- `node uzdoom/flipparity.mjs` (from `tools/fuactl`): a four-colour sprite plain, XFLIP, YFLIP and both, and an
  eight-rotation sprite plain, SPRITEFLIP and SPRITEFLIP with XFLIP, each read by its quarters' colours in UZDoom's
  picture and ours on each API.
- `node uzdoom/mirrorlightparity.mjs`: sprites before a line mirror and in direct view, plain, INVISIBLEINMIRRORS and
  ONLYVISIBLEINMIRRORS, read by colour, and two grey sprites beside a red light, plain and NODYNAMICLIGHTING, read as lit
  or not, each against UZDoom's picture.
- `node uzdoom/rollparity.mjs`: a four-colour sprite unrolled and rolled a quarter turn about its origin and with
  ROLLCENTER, read by its quarters and how far its middle drops, against UZDoom's picture.
- `node uzdoom/squareparity.mjs`: a four-colour sprite plain, SQUAREPIXELS, rolled level and a quarter turn, with and
  without STRETCHPIXELS, read by its quarters and its width and height over the plain one's, against UZDoom's picture.
- `node uzdoom/faceparity.mjs`: five sprites in a row, BILLBOARDFACECAMERA, BILLBOARDNOFACECAMERA and plain, read by
  their widths with the setting off, on, and on with the flags ignored, against UZDoom's picture; `fuactl scenarios
  gpusprites --matrix r_billboard_faces_camera=1` holds the tic stream's turn to the CPU's.
- `node uzdoom/transparity.mjs`: a mod's ZDOOMTRANS actor, a PlasmaBall at rest, a plain translucent one and a Lost
  Soul's own style, read by their alpha under each `r_vanillatrans` mode, with a DEHACKED patch for mode 2 and without the mod's flag for mode 3,
  against UZDoom's picture.
- `fuactl scenarios netdehflags`: `A_AddFlags` with SHADOW, TRANSLUCENT, BOUNCES and MAP07BOSS1 on the server, each
  client's and a late joiner's style, alpha, render flags, flags8 and bounce flags against the server's.
- The movement, item and powerup properties: decorateuzdoom's `floatbobstrength` and `floatbobfactor` (a still
  missile's height from a bobbing shooter), `landingspeed` (an `Ice` actor still sliding after landing), `slopesteep`
  and `slopeslides` (a solid actor on a `Plane_Align` slope) and the ours-only `morphpower`, since UZDoom's own monster
  PowerMorph overflows its duration and unmorphs the next tic. decorateweapons's `reflecttype`, `dropammo`,
  `pushsound`, `puzzfail` and `waterclimb` steps play them as the player, with `god` off for the reflection. With
  the new property lines stripped from the scenarios' DECORATE, exactly those ten fail and every other check passes.
  The shared `lonebeastdies` kills a `MorphedMonster` spawned as itself, which crashed an older build.
- `fuactl scenarios decoratedocs` (`tools/fuactl/scenarios/decoratedocs.mjs`): every DECORATE sample in
  `docs/modding/decorate` loads as one lump and each of its classes is summoned, offline and by a server's player, every
  client holding the classes the server still has. A sample the engine refuses stops the load. A block opening with a
  lump's name (`// CVARINFO`) is packed as that lump beside them.
- The view, weapon and drawing properties: decorateweapons's `camerafov`, `camerafovback`, `viewbob`, `viewbobspeed`,
  `flybob` and `lookscale` steps read `player.camera` offline and on the player's client (`lookscale` turns through
  `input.look`), and each fails with its property stripped; its `snap3` config, level 3, holds
  the camera as a mirror (features/net-snapshot). `node uzdoom/althudiconparity.mjs`,
  `camerafovparity.mjs`, `weaponscaleparity.mjs`, `distancecheckparity.mjs` and `renderfeatureparity.mjs` read the
  icons, a block's width, the weapon's size and which blocks draw against UZDoom's picture on each API; the last two
  share `uzdoom/blocks.mjs`. A netgame client draws each alike, a weapon scaled without UZDoom's bottom anchor failed first,
  and `zx_drawfar -1` and `r_debug_disable_vis_filter 1` show the blocks the checks hide.
- The pitch and start-time calls: the sound-channels skill's `FuaOvPitch` (`A_SoundPitch` on one slot's loop),
  `FuaOvPlayPitch` (`A_PlaySound`'s pitch and a `local` loop) and `FuaOvStartAt` (a loop 5 s in, a one-shot 4 s in, one
  past its end) are judged by `listsoundchannels`'s pitch and sample, offline, on a player and on a late joiner in
  legacy and snapshot netgames. A variant with the pitch change, `startTime`, `local` and A_PlaySound's pitch ignored
  fails all three for the player, and one with `SERVER_SetLoopingPitch` emptied fails the joiner's pitch; dropping
  `FuaSoundPitch` (`fua_debug_netdrop=232/109`) or `FuaSoundActorAt` (`232/110`) fails the player in both modes.
  `FuaSoundPitchWire` and `FuaSoundActorAtWire` hold both commands' bytes and their hostile values.
- `nosavegame` (shared) holds a `NOSAVEGAME` actor as its tracer; offline, decorateuzdoom saves and loads, and the
  actor must be gone and the pointer cleared, which fails with the save skips taken out.
- `fuactl scenarios mbfdehsounds` plays a DEH frame's `WeaponSound` and wants the pistol heard offline and on each
  client, and `tools/mbf21_params_check.py` (CI) holds every MBF21 codepointer's parameter count to its function's
  declaration, failing on A_WeaponSound's old 5.
- `fuactl scenarios decorateclientside` (`tools/fuactl/scenarios/decorateclientside.mjs`): ACS counts a client-side mark
  by class and by TID, a client-side replacement of a world class is refused, `A_RemoveChildren` leaves a client-side
  child, `A_CheckFlag` finds the flag, the player walks through a client-side wall holding a client-side item, and a
  save keeps none; `--uzdoom` judges the same log in UZDoom. Online, the server holds no client-side actor, each client
  its own, and the player walks through on every machine, on legacy and snapshot netcode.
- `fuactl scenarios decoratefootsteps` (`tools/fuactl/scenarios/decoratefootsteps.mjs`): a `MAKEFOOTSTEPS` player walks
  35 tics on one TERRAIN a map (step tics; left and right feet under the seconds keywords; step distance), each judged
  by `listsoundchannels` (the sounds at `StepVolume` times `snd_footstepvolume`, none after standing) and by the
  splashes a script counts, held to UZDoom's 4, 4 and 5 (`--uzdoom` walks the same maps there). Online, the server
  makes nothing while the player and the observer, who judges from speed, both step and splash alike, on legacy
  and snapshot netcode. A variant with remote steps off, the local splash refused, the cvar unused and the seconds
  keywords read as tics fails the observer, the clients' splashes, every volume and MAP02 respectively.
- Strings and jump offsets: decorateuzdoom's `cvarstring` names a user variable through a CVARINFO string and compares
  literals as UZDoom does, and `jumpoffset` jumps by a variable and by a sum; a build reading a string parameter as the
  token after it failed dozens of checks. `TextEquals`, `EqualityKind` and `StateByOffset` hold the comparisons and the
  offsets' clamps.
- Sprite angles: decorateuzdoom's `spriteangle` reads and sets both properties and the flag, and the live
  `ZxLiveSpriteAngle` and `ZxLiveSpriteMaster` rows hold `world.actors`' `sang` and `srot` on every client, and `SpriteAnglesWire` holds the command's bytes.
  `node uzdoom/spriteangleparity.mjs` matches UZDoom's frames on each API.
- Weapon layers: `fuactl scenarios decorateoverlays` reads `player.layers` after a layer's whole transform and a
  layer's jump, offline and on the player's client and the server in legacy and snapshot netgames, and dropping
  `FuaSetPlayerPSpriteLayer` (`fua_debug_netdrop=232/111`) fails the jump online. `node uzdoom/overlayparity.mjs`
  matches UZDoom's picture of eleven layer cases on each API, and `PSpriteOverlay`, `PSpriteQuad`, `PSpriteCorners`,
  `Quad2D` and `FuaPSpriteLayerWire` hold the maths, the free quad and the command's bytes.
