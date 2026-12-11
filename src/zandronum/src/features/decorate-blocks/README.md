# features/decorate-blocks

UZDoom's anonymous functions in DECORATE frames: a frame's action may be a `{ }` block of statements instead of one
call. Ported from UZDoom `62afe5f0a9` (`uzdoom@62afe5f0a9`), whose `thingdef_states.cpp` parses them onto its ZScript
VM; ours runs them on the pre-VM expression tree, with no VM.

```
TNT1 A 0
{
	user_i = 0;
	while (user_i < 3) { A_SpawnItemEx("Spark", 0, 0, user_i * 8); user_i++; }
	if (health < 50) { return state("Hurt"); }
	return A_Jump(64, "Taunt");
}
```

## What a block allows

- `if`, `else if`, `else`, `while`, `do ... while`, `for`, `break`, `continue`, `return`. Braces around a body are
  required, as in UZDoom. An empty `{}` is no action (uzdoom@8a6230d64a); the `{` may sit on the line after the
  frame (uzdoom@99fc685a01).
- Action calls, with or without parentheses. A call's jump is taken only when the block returns it, as
  `return A_Jump(...)`; a bare call's jump is dropped. `return state("Label")`, `return state(N)` and
  `return true`/`false` work as in UZDoom. In a weapon, a label is the weapon's. An action UZDoom declares void or
  bool although it takes a state sets that state itself, unreturned, as in a frame of its own: `A_Overlay`,
  `A_Chase`, `A_LookEx`, `A_CheckForResurrection` and the MBF21 jumps (`ComputeCallReturnsState`).
- An action's success is its value, so `if (A_GiveInventory("X"))` reads it, and a count UZDoom's action returns is
  the whole count (`ACTION_SET_RESULT_INT`), as `A_ClearOverlays`'. A CustomInventory chain takes a block's
  result as UZDoom's `CallStateChain` does: nothing returned is success, a state is not, a bool is itself
  (`ComputeChainResult`).
- `=`, the compound assignments, and `++`/`--` before or after, on user variables, user array elements and the native
  fields `angle`, `pitch`, `roll`, `alpha`, `scalex` and `scaley`, each written as its setter writes it
  (`ComputeNativeField`, `WriteNativeField`): `A_SetAngle`, `A_SetPitch`, `A_SetRoll`, `A_SetScale`, and `alpha` as
  `A_SetRenderStyle` sends it. Every other member UZDoom lets a block write is written as it is, through its address
  (`fieldwrites.cpp`'s `WriteMember`); `ComputeFieldWrite` says which, and which command a server sends a change by.
  A client leaves an actor it does not make itself alone, and the server sends each member that ends a run changed
  once, as `SetActorProperty` and its family send it (`ComputeNotePendingWrite`, `ComputeChangedSends`,
  `SendActorField`). A member UZDoom keeps read-only is a load error naming the action to use, such as `A_Warp` for
  `x` (`ComputeFieldWriteHint`). `bouncefactor` and `wallbouncefactor` live in the actor's own rare-field block, so a
  write changes that actor alone, and reach clients as `APROP_FUA_BounceFactor` and `APROP_FUA_WallBounceFactor`. A
  `pitch` reads signed, as UZDoom's does (`ComputeSignedDegrees`).
- Line specials called as functions, which a client skips for an actor it does not make itself, as `A_CallSpecial`.
- `bool(x)`, `int(x)` and `float(x)` casts (uzdoom@2ef51d0d50), and a bare word as the class or cvar a query names
  first, `GetCVar(name)` being `GetCVar("name")` as UZDoom's parameter parser reads it, and `CheckClass`'s class
  (`TakesNameFirst`).

## Overlays from a player class

`A_Overlay`, `A_ClearOverlays` and the other overlay functions are Actor's, as in UZDoom's `actor.zs`, so a player
class's own frames and blocks call them. `A_Overlay` gives whether it set the layer and `A_ClearOverlays` how many it
cleared. A layer the player's own states make (UZDoom's `Caller` being the pawn) runs its states with the pawn as
their owner, ticks with no weapon up, and outlives weapon changes, which remove only the weapon's
(`ComputeWeaponChangeRemovesLayer`); saves keep which it is from 4568. Online, a jump on such a layer goes out with the
player class's state, which a client takes on an overlay only (`ComputePSpriteLine`). An overlay jump carries the
frame that jumped, and a client behind the server runs its layer up to that frame first (`ComputeStepsToState`), so
a first gun the server raises ahead of the client keeps the frames before its jumps.

A block that loops more than 1,048,576 times in one run is stopped with one console error naming its frame
(`ComputeLoopBudgetSpend`), where UZDoom's VM would hang.

## Where a block follows UZDoom's compiler

Each of these was checked by loading the same block in UZDoom (`decorateblocks --uzdoom` runs them there too).

- Every return gives the same kind, nothing, a state or a value, a block that does not end in a return counting as a
  bare one at its end, as UZDoom's `ParseActions` adds it; otherwise the load stops with "Return type mismatch"
  (`ComputeReturnsAgree`). Ending in a return means a `return`, or an `if` and `else` that both end in one.
- `break` or `continue` outside a loop stops the load (`ComputeLoopJumpError`).
- An `if` with nothing on either side is dropped, its condition never run, as UZDoom's `FxIfStatement` folds it with
  the warning "empty if statement"; an `else if` counts as something (`ComputeIfDropped`).
- On a line of several frames the block runs on each, and a jump offset or `state(N)` counts from the line's first
  frame, as UZDoom's `StateIndex` does; a frame's plain action still may not take an offset there.

## Netplay

Each call runs as the same action would in a frame of its own, with the same client gating. A jump the block returns
goes out as the action's would: an action's jump with its own flags, a `state(...)` one as a frame change the server
sends (`ComputeBlockTakesJump`). The snapshot netcode's readers of a frame's action see each call in a block
(`IsSpawnerState`, `MissileNeedsAim`, the cosmetic classifier and the client-made spawn test).

## Hooks

| File | Change |
|---|---|
| `thingdef/thingdef_states.cpp` | A frame's action may be a block (`ParseBlockState`); an action's parameter parsing is `ParseActionParameters`, shared with block calls |
| `thingdef/thingdef.h` | Declares `ParseActionParameters`; `ACTION_SET_RESULT` and `ACTION_SET_RESULT_INT` report to `NoteResult` |
| `thingdef/thingdef_exp.h` | `FxExpression::AsClassMember`, `AsArrayElement`; `ParseExpressionUnresolved` |
| `thingdef/thingdef_exp.cpp` | In a block: assignments, prefix and postfix `++`/`--`, action calls (`ParseActionCall`), gated specials (`GateSpecialCall`); casts; a query's bare-word name |
| `thingdef/thingdef_codeptr.cpp` | `DoJump` hands a block call's jump to `CaptureJump`; `ApplyJump` takes a block's returned jump; `WriteNativeField`, with `SetActorScale` and `SetActorRoll` split out of `A_SetScale` and `A_SetRoll` |
| `thingdef/thingdef_expression.cpp` | `FxClassMember` reads `pitch` signed |
| `features/net-snapshot/capture.h/.cpp` | `SetFrameCallReader`, which `blocks.cpp` installs; `IsSpawnerState`, `MissileNeedsAim`, `snap_CosActionOk`, `snap_CosClientMakes` read a block's calls through it |
| `features/net-snapshot/computation/follow_compute` | `ComputeCombinedAimNeed` |
| `features/decorate-uzdoom/decorateexpr` | `ParsingStateIndex`, `TakesNameFirst` |
| `CMakeLists.txt` | `blocks.cpp` and `fieldwrites.cpp` in the engine's sources |
| `features/net-replication/actorstate.h/.cpp` | `SendActorField`, a member's change sent by its command |
| `sv_main.cpp` | `SERVER_UpdateActorProperties` sends a joiner an actor's changed friction, floor clip, special and bounce factors too |
| `actor.h`, `p_mobj.cpp`, `version.h` | `bouncefactor` and `wallbouncefactor` in `ZxActorExt`, saved per actor again from 4578 |
| `p_acs.h/.cpp`, `sv_commands.cpp`, `cl_main.cpp` | `APROP_FUA_BounceFactor` (63) and `APROP_FUA_WallBounceFactor` (64): ACS get, set and check, and `SetThingProperty` sends and applies them |
| `mcp_rpc.cpp`, `features/mcp-bridge/computation/netrpc_compute` | `world.actors`' `members` lists speed, friction, step and drop heights, bounce factors, special, reaction time and args |
| `p_pspr.h/.cpp` | `pspdef_t::pawnOwned`, saved from 4568; `A_Overlay` and `A_ClearOverlays` give results; `P_SetPsprite` runs a player's own layer with the pawn as owner; `P_MovePsprites` ticks those with no weapon (`P_TickPSpriteLayers`); `ClearOverlays` keeps them |
| `computation/psprite_overlay_compute` | `ComputeWeaponChangeRemovesLayer`, `ComputePSpriteLine`, `ComputeStepsToState` |
| `wadsrc/static/actors/actor.txt`, `shared/inventory.txt` | The overlay functions move from Inventory to Actor |
| `sv_commands.cpp`, `sv_main.cpp`, `cl_main.cpp` | A player layer's jump is sent and taken with the player class's state, weapon or not; an overlay jump sends the frame that jumped, which a client behind walks its layer to (`DoJump` passes it) |
| `protocolspec/spec.misc.txt` | `FuaSetPlayerPSpriteLayer` appends `fromOffset` |
| `mcp_rpc.cpp`, `features/mcp-bridge/computation/netrpc_compute` | `player.layers` gives each layer's `pawn` bit |
| `version.h` | SAVEVER 4568 |

## Tests

- `computation/blocks_compute_test.cpp`: loop signals, the loop budget, when a jump is taken, chain results, the field
  write hints, the assignable native fields, which members are written and sent, the pending writes sent once, signed
  degrees, which calls give their state back.
- `computation/psprite_overlay_compute_test.cpp`: which layers a weapon change removes, whose state line a psprite
  command takes, how far a client walks a layer before a jump.
- `features/decorate-uzdoom/pspritelayer_wire_nettest.cpp`: the overlay jump's bytes with the frame that jumped.
- `tools/fuactl/scenarios/decorateoverlays.mjs`: a weaponless player class's own layers, `A_Overlay`'s and
  `A_ClearOverlays`' results, the layers after a gun's raise, offline and in legacy, snapshot and 100 ms netgames.
- `tools/fuactl/scenarios/decorateblocks.mjs`: one check actor per construct, spawns in a loop held once, an actor's
  written alpha, scale and angle and every sent member held by every instance, a weapon's and items' blocks, offline and in legacy and
  snapshot netgames; `--uzdoom` runs the shared checks in UZDoom.
