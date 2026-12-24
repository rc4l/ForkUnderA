# features/decorate-methods

UZDoom's Actor methods called from DECORATE, as UZDoom (`uzdoom@a8e7a7c9c9`) lets a DECORATE lump call any Actor
function whose parameters it can read. Each method is one table row: its declaration as UZDoom's `.zs` file writes it,
and its body. `ComputeMethodSignature` reads the declaration, so how many arguments a call takes, how each is read
and what each left-out one defaults to come from the same text UZDoom's parser reads.

```
TNT1 A 0 A_JumpIf(FindInventory("RedCard") && target == GetPointer(AAPTR_MASTER), "Unlock")
TNT1 A 0 { if (RoughMonsterSearch(4, false, false, 90)) { return state("Hunt"); } }
TNT1 A 0 FindState("Missile")   // a frame's action; the state it gives is jumped to, as in UZDoom
```

## How a call is read

- In an expression, in a `{ }` block and as a frame's action. A method named as a frame's action runs as a one-line
  block that returns what it gives (`ParseCallState`), so a state is jumped to and a bool or number is a
  CustomInventory chain's result; a void method gives nothing, which a chain takes as success.
- Each argument is read the way UZDoom's `ParseParameter` reads its parameter's type (`ComputeArgumentIsWord`): a
  name, string, sound, colour or class is a word, quoted or not, so `FindInventory(RedCard)` is
  `FindInventory("RedCard")`; a state label is quoted, or a frame offset in a frame's action; a number is an
  expression.
- A parameter DECORATE cannot give (an actor, a vector, an `out` one) ends what a call may pass, as UZDoom's parser
  stops there (`ComputeMethodMaxArgs`); its default is all the body sees. A method that needs one is not in a table
  (`ComputeCallableFromDecorate`).
- Named without parentheses, a method is a call with no arguments (`FirstInv`), unless a constant or variable of the
  class has that name, which UZDoom's lookup finds first.
- A constant default (`ATTN_NORM`) is Actor's, so a mod's own class constant of that name changes no default.
- A class an argument names before DECORATE defines it is looked up when the call first runs, as UZDoom resolves
  arguments once every class is declared; then `CheckLateClasses` warns of a name that is no class and fails the load
  on one of the wrong kind.

## Values

- An actor, an item, a line, a sector or a player is an object value: tested for truth, compared with `==` and
  `!=`. States and classes compare the same way, and a class compared with text is the class the text names.
  UZDoom looks that text up before the pk3's own classes exist, so it compares a mod's class with nothing; ours
  finds it.
- The pointer fields read as object values (`fieldreads.cpp`): `Target`, `Master`, `Tracer`, `LastHeard`,
  `LastEnemy`, `LastLookActor`, `goal`, `Poisoner`, `BlockingMobj`, `BlockingLine`, `Inv`, `Player`, `CurSector`,
  `floorsector`, `ceilingsector`, `snext`. `DamageSource`, `Alternative`, `MovementBlockingLine`, `Blocking3DFloor`,
  `BlockingCeiling` and `BlockingFloor`, which ours does not keep, read as nothing.

## The methods

| Table | Methods |
|---|---|
| `values.cpp` | `GetPointer`, `FindInventory`, `FirstInv`, `AimTarget`, `RoughMonsterSearch`, `FindState`, `FindStateByString` |
| `queries.cpp` | `GetMaxHealth`, `SpawnHealth`, `GetBobOffset`, `GetCameraHeight`, `GetDeathHeight`, `GetRenderStyle`, `GetCharacterName`, `GetDecalName`, `GetReplacee`, `GetReplacement`, `GetSpawnableType`, `GetSpriteIndex`, `GetStatNum`, `GetAmmoCapacity`, `GetBasicArmorClass`, `GetHexenArmorClass`, `GetMorphStyle`, `GetMorphTics`, `GetMorphExitFlash`, `GetBloodType`, `ApplyDamageFactor`, `ApplyDamageFactors`, `GetModifiedDamage`, `HasConversation`, `CanTalk`, `CanRaise`, `IsZeroDamage`, `IsActorPlayingSound`, `IsClientSide`, `PitchFromVel`, `Tics2Seconds`, `BAM`, `G_SkillName`, `G_SkillPropertyInt`, `G_SkillPropertyFloat`, `S_GetLength`, `CheckMeleeRange2`, `CheckNoDelay`, `TestMobjLocation`, `TestMobjZ`, `HitFriend`, `GameType` |
| `inventory.cpp` | `GiveInventory`, `TakeInventory`, `SetInventory`, `GiveAmmo`, `SetAmmoCapacity`, `ClearInventory`, `TossItem`, `GiveBody`, `GiveInventoryType` |
| `actorchanges.cpp` | `AddZ`, `SetZ`, `Thrust`, `VelFromAngle`, `Vel3DFromAngle`, `ChangeTid`, `SetTag`, `SetShade`, `SetDamage`, `RestoreDamage`, `RestoreRenderStyle`, `ClearBounce`, `ClearCounters`, `SetStateLabel`, `SetIdle`, `Revive`, `RaiseMobj`, `SinkMobj`, `TriggerPainChance`, `SetMorphTics`, `SetMorphExitFlash`, `UndoMonsterMorph`, `CheckUnmorph`, `UpdateWaterLevel`, `AdjustFloorClip`, `FindFloorCeiling`, `CheckFakeFloorTriggers`, `CheckFor3DFloorHit`, `CheckFor3DCeilingHit`, `CheckBossDeath`, `Destroy` |
| `spawns.cpp` | `Spawn`, `SpawnClientSide`, `SpawnMissileAngle`, `SpawnMissileAngleZ`, `SpawnMissileAngleZSpeed`, `CheckMissileSpawn`, `SpawnDirt`, `DrawSplash`, `HitFloor`, `CheckSplash`, `TraceBleedAngle`, `GiveSecret`, `ACS_ScriptCall` |
| `actordata.cpp` | `fua_GetActorData`, `fua_HasActorData`, `fua_SetActorData`, `fua_ClearActorData` (FUA's own) |

### FUA's own: actor data

`actordata.cpp` is the one table UZDoom has no `.zs` file for. Its four methods read and write
`features/acs-handles`' per-actor store, the one ACS's `fua_` functions of the same names use, so
`fua_SetActorData(DnD_Idle, 1)` in DECORATE is `fua_GetActorData(h, "dnd_idle")` in ACS:

```
int  fua_GetActorData(name key, int fallback = 0, int ptr = AAPTR_DEFAULT)
bool fua_HasActorData(name key, int ptr = AAPTR_DEFAULT)
void fua_SetActorData(name key, int value, int ptr = AAPTR_DEFAULT)
void fua_ClearActorData(name key = 'None', int ptr = AAPTR_DEFAULT)   // 'None' clears every key
```

- The key is a name resolved when DECORATE loads, so a call costs no string lookup. `ptr` picks the actor as
  `COPY_AAPTR` does; with none there a read gives `fallback` or false and a write does nothing.
- Reads run on every side and read that machine's store. Writes run where the inventory methods run
  (`ACTION_ChangeSide`) and send nothing: a monster's state online writes on the server alone, so a client
  reads the fallback, as it never holds an item the server gave.
- `fua_actordata_bench [calls]` (diagnostics builds, single player) times each body on a monster holding 20
  items and 8 keys, beside the find `A_JumpIfInventory` makes for the last item held, and the first write
  on 20,000 fresh actors.

### Calls that do nothing

`computation/methodnoops_compute.cpp` lists 67 more of UZDoom's declarations with no body: each loads, reads its
arguments and gives 0, null or false, so a mod naming one runs on. 23 wait for their group's PR (sound and music,
monster movement), which moves each to a table with a body; a name in both places
stops the engine at the first DECORATE lump. The other 44 stay as they are: vector values DECORATE has no use for
(`Vec2Angle`, `Vec3Offset`, `GetFriction`, ...), engine hooks (`Tick`, `PostBeginPlay`, `OnDestroy`, ...), `MSTime` and
`MSTimeF` (wall-clock time would split a netgame) and the rumble hooks. None marks a state as reading what a mirror
lacks. `Spawn`'s `replace` default needed UZDoom's `NO_REPLACE` and `ALLOW_REPLACE` in `constants.txt`.

`RoughMonsterSearch`'s `frontonly` and `fov` are UZDoom's (`ComputeRoughFrontKeeps`, `ComputeInFov`), the front line's
direction included: UZDoom builds it as (-sin, -cos), which keeps what is behind an east- or west-facing searcher, and
ours keeps the same.

The queries read what ours keeps, where it differs from UZDoom's:

- `GetStatNum` gives the list the thinker is in. UZDoom records it only when `ChangeStatNum` moves a thinker, so a
  spawned actor reads -1 there.
- `GetMaxHealth(true)` adds stamina alone, since ours has no `BonusHealth`.
- `GetBasicArmorClass` and `GetHexenArmorClass` give `BasicArmor` and `HexenArmor`, since ours reads GameInfo's
  armor classes without honouring them.
- `G_SkillPropertyInt` and `G_SkillPropertyFloat` take UZDoom's `SKILLP_` numbers (`constants.txt`) and give 0 for
  `SKILLP_PlayerRespawn`, which ours lacks.
- A dedicated server loads and plays no sound, so there `S_GetLength` reads 0 and `IsActorPlayingSound` false.
- `CheckNoDelay` runs a NoDelay spawn state's action as UZDoom's does, so this query can change the actor.

The inventory methods change the world, so online the server runs them and sends what changed, as `A_GiveInventory` and
`A_TakeInventory` do; in a player's own weapon states the player's client runs them too and the server sends nothing
(`ComputeChangeSide`). `TakeInventory` and `SetInventory` take as ACS's `TakeInventory` does (`P_TakeItemBy`), and
`SetInventory` shares `A_SetInventory`'s code (`P_SetInventory`). A snapshot mirror runs none of
them, though it reads as client-handled (`ACTION_ChangeSide`, `netmirrormethods`).

The methods that change the actor (`actorchanges.cpp`) run and send the same way, each through a command ACS or an `A_`
action already sends for that change, so level 3 drops it where the snapshot carries the field:

- A move or velocity goes as `A_Warp`'s does (`SendMovedThing`); a TID as `SetThingTID`; a tag and stencil as ACS's
  `SetActorProperty` sends them; flag words that changed through `SendThingFlags`; floorclip through `SendFloorClip`.
- `SetStateLabel` and `SetIdle` set the state at once, as UZDoom's `SetState` does, and send it as a jump is
  (`SetThingFrame`, the state's function run on the client only when the server ran it). A label self lacks ends the
  actor, as UZDoom's `SetState(null)` does, and goes as `DestroyThing`.
- `Revive` raises nothing in UZDoom: its flags, health and the map's kills go out, not a raise.
- `RaiseMobj` and `SinkMobj` move the actor out of or into the floor by its floorclip, as Hexen's wraiths rise.
- `TriggerPainChance` is UZDoom's, giving whether the actor flinched (`P_TriggerPainChance`); a pain state goes as
  `P_DamageMobj`'s does.
- The morph methods work on a morphed monster or a player; `UndoMonsterMorph` and `CheckUnmorph` send the swap through
  `P_UndoMonsterMorph`. Morph timing and damage are the server's alone, so `SetMorphTics`, `SetMorphExitFlash`,
  `SetDamage` and `RestoreDamage` send nothing.
- Water level, floor and ceiling and the 3D floor hits are what every machine works out each tic, so they send nothing.
  `FindFloorCeiling` takes the flags ours shares with UZDoom (1 to 8), its portal and later ones meaning nothing here.
- `Destroy` removes self as UZDoom's does, the map's counts untouched, but never a live player's pawn, a snapshot mirror or
  an item someone holds.
- UZDoom refuses empty parentheses on a method whose parameters all have defaults (`Thrust()`, `UpdateWaterLevel()`);
  ours takes them as the call with no arguments, as it takes the bare name.

The spawns, effects and secrets (`spawns.cpp`) need no command of their own either:

- `Spawn` and `SpawnClientSide` spawn at the map origin, since DECORATE cannot give their position, each side spawning
  what `A_SpawnItemEx` would (`NETWORK_ShouldActorNotBeSpawned`); a server sends what it spawned with its angle and
  velocity (`SendSpawnedMovingThing`). `SpawnClientSide` of a class not `+CLIENTSIDE` gives nothing and says so, where
  UZDoom aborts.
- The missiles go as `A_SpawnProjectile`'s do (`P_SpawnMissileAngleZSpeed` sends `SpawnMissile`), and a missile's
  explosion in `CheckMissileSpawn` as a spawned one's.
- `SpawnDirt`'s dirt is sent (`P_SpawnDirt`'s `sends`), where a client makes its own for the actions that spawn dirt.
- A splash goes as `P_HitWater` sends it, and a secret and the map's count as `P_GiveSecret` sends them.
- `DrawSplash` and `TraceBleedAngle` draw sparks and blood decals, which a server never draws, so each client draws its
  own. A snapshot mirror runs no method, so these draw only for an actor the client runs itself, such as a
  `+CLIENTSIDE` one; a server actor's sparks reach no client.
- `ACS_ScriptCall` runs a named script for its result as `ACS_NamedExecuteWithResult` does.

## Tests

- `computation/*_test.cpp`: every do-nothing declaration readable and callable from DECORATE, each name once; the declaration reader, the argument counts and words, the search's front and arc, and
  the queries' arithmetic (pitch, binary angles, morph tics, heights, damage factors, skill numbers), where an
  inventory change runs, the give cheat's amount and what a take spares and gives back, and the actor changes' sums
  (velocity from angles, floorclip steps, a literal damage, the unmorph's timing, what Destroy spares), and the
  bench's arithmetic.
- `tools/fuactl/scenarios/decoratemethods.mjs`: every check in ours offline and online (snapshot levels 2 and 3)
  and in UZDoom (`--uzdoom`), on one renderer, since no renderer reads what it changes. A check marked `fua` is
  ours alone, and one marked `online: false` is judged offline only. Online, the player's own client must also list what
  the `kit` check's methods gave it (`printinv`). A check of an actor change also reads its `world.actors` row: the
  value it must hold, the same fields on every client as on the server, and a removed actor gone from every world.
  A spawn check counts the classes each side's world holds, a client-side one on clients alone; the effects check wants
  sparks near it where a client-side thing draws them, and the secret check `sim.tic`'s `foundsecrets`.
- `tools/fuactl/scenarios/acsactordata.mjs` and `netacsactordata.mjs`: the actor data methods against ACS, through a
  savegame, and online where each side writes (`features/acs-handles`).

## In-engine hooks

- `features/decorate-uzdoom/decorateexpr.cpp`: `CreateGlobalCall` and `IsActorMethodName` ask this feature.
- `thingdef/thingdef_exp.cpp`: `ParseCallArgument` reads each argument per its parameter; a bare name a class
  constant holds stays that constant (`IsClassValueName`).
- `thingdef/thingdef_states.cpp`: a method named as a frame's action, after the action functions.
- `features/decorate-blocks/blocks.cpp`: `ParseCallState`.
- `thingdef/thingdef_codeptr.cpp`: `ACTION_ChangeSide` reads the running action's weapon layer, and `P_SetInventory` is
  `A_SetInventory`'s code.
- `p_enemy.cpp`: `P_TossItem` adds its spread to the velocity, as UZDoom's `TossItem` does.
- `thingdef/thingdef.cpp`: `FinishThingdef` calls `CheckLateClasses`.
- `g_shared/a_pickups.cpp`: `AInventory::CreateCopy` caps an item's amount at its maximum (uzdoom@355f70986a), so
  `SetInventory` and `A_SetInventory` past the maximum of an item not held give the maximum, as UZDoom's do.
- `features/decorate-uzdoom/computation/decorateexpr_compute.cpp`: `kEqState` and `kEqClass`, states and classes
  compared by `==`; `thingdef/thingdef_expression.cpp` looks a class's text up (`kEqCompareClassText`).
- `thingdef/thingdef_exp.h`: a class or state is true when it is one.
- `dthinker.cpp`: `DThinker::GetStatNum`, the list found at its ring's sentinel.
- `g_skill.cpp`: `G_SkillName` on a dedicated server, whose console player has no pawn.
- `wadsrc/static/actors/constants.txt`: UZDoom's `SKILLP_` numbers, `NO_REPLACE` and `ALLOW_REPLACE`.
- `p_maputl.cpp`: `P_RoughMonsterSearch`'s `frontonly` and `fov`.
- `p_interaction.cpp`: `P_TriggerPainChance`, UZDoom's `TriggerPainChance` beside our own pain code.
- `p_3dfloors.cpp`: `P_CheckFor3DFloorHit` and `P_CheckFor3DCeilingHit` take UZDoom's height and trigger, the old calls
  passing the floor or ceiling and true.
- `mcp_rpc.cpp`: `world.actors` lists each actor's TID, and `sim.tic` the secrets found.
- `g_shared/a_debris.cpp`: `P_SpawnDirt` gives its dirt and sends it when asked.
- `features/acs-handles/acshandles.cpp`: the store's by-name entries `actordata.cpp` calls.
