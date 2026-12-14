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

## Tests

- `computation/*_test.cpp`: the declaration reader, the argument counts and words, the search's front and arc, and
  the queries' arithmetic (pitch, binary angles, morph tics, heights, damage factors, skill numbers).
- `tools/fuactl/scenarios/decoratemethods.mjs`: every check in ours offline and online (legacy, snapshot, level 3)
  and in UZDoom (`--uzdoom`), on one renderer, since no renderer reads what it changes. A check marked `fua` is
  ours alone, and one marked `online: false` is judged offline only.

## In-engine hooks

- `features/decorate-uzdoom/decorateexpr.cpp`: `CreateGlobalCall` and `IsActorMethodName` ask this feature.
- `thingdef/thingdef_exp.cpp`: `ParseCallArgument` reads each argument per its parameter; a bare name a class
  constant holds stays that constant (`IsClassValueName`).
- `thingdef/thingdef_states.cpp`: a method named as a frame's action, after the action functions.
- `features/decorate-blocks/blocks.cpp`: `ParseCallState`.
- `features/decorate-uzdoom/computation/decorateexpr_compute.cpp`: `kEqState` and `kEqClass`, states and classes
  compared by `==`; `thingdef/thingdef_expression.cpp` looks a class's text up (`kEqCompareClassText`).
- `thingdef/thingdef_exp.h`: a class or state is true when it is one.
- `dthinker.cpp`: `DThinker::GetStatNum`, the list found at its ring's sentinel.
- `g_skill.cpp`: `G_SkillName` on a dedicated server, whose console player has no pawn.
- `wadsrc/static/actors/constants.txt`: UZDoom's `SKILLP_` numbers.
- `p_maputl.cpp`: `P_RoughMonsterSearch`'s `frontonly` and `fov`.
