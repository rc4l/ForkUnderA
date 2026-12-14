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
  `!=`. States compare the same way.
- The pointer fields read as object values (`fieldreads.cpp`): `Target`, `Master`, `Tracer`, `LastHeard`,
  `LastEnemy`, `LastLookActor`, `goal`, `Poisoner`, `BlockingMobj`, `BlockingLine`, `Inv`, `Player`, `CurSector`,
  `floorsector`, `ceilingsector`, `snext`. `DamageSource`, `Alternative`, `MovementBlockingLine`, `Blocking3DFloor`,
  `BlockingCeiling` and `BlockingFloor`, which ours does not keep, read as nothing.

## The methods

| Table | Methods |
|---|---|
| `values.cpp` | `GetPointer`, `FindInventory`, `FirstInv`, `AimTarget`, `RoughMonsterSearch`, `FindState`, `FindStateByString` |

`RoughMonsterSearch`'s `frontonly` and `fov` are UZDoom's (`ComputeRoughFrontKeeps`, `ComputeInFov`), the front line's
direction included: UZDoom builds it as (-sin, -cos), which keeps what is behind an east- or west-facing searcher, and
ours keeps the same.

## Tests

- `computation/*_test.cpp`: the declaration reader, the argument counts and words, and the search's front and arc.
- `tools/fuactl/scenarios/decoratemethods.mjs`: every check in ours offline and online (legacy, snapshot, level 3)
  and in UZDoom (`--uzdoom`), on one renderer, since no renderer reads what it changes.

## In-engine hooks

- `features/decorate-uzdoom/decorateexpr.cpp`: `CreateGlobalCall` and `IsActorMethodName` ask this feature.
- `thingdef/thingdef_exp.cpp`: `ParseCallArgument` reads each argument per its parameter; a bare name a class
  constant holds stays that constant (`IsClassValueName`).
- `thingdef/thingdef_states.cpp`: a method named as a frame's action, after the action functions.
- `features/decorate-blocks/blocks.cpp`: `ParseCallState`.
- `features/decorate-uzdoom/computation/decorateexpr_compute.cpp`: `kEqState`, states compared by `==`.
- `p_maputl.cpp`: `P_RoughMonsterSearch`'s `frontonly` and `fov`.
