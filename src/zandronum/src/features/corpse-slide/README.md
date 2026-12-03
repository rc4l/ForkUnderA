# corpse-slide

Corpses slide off ledges and steps instead of resting across them, when the server asks.

## Why they rest across steps

A thing stands on the highest floor under its box (`P_CheckPosition`'s `floorz`), so a wide corpse lying across
narrow steps rests on the top one and seems to hover over the rest. Doom does this and so does UZDoom: it declares
MBF's `P_ApplyTorque` but never defines or calls it. `P_XYMovement` keeps a corpse sliding while it hangs off a step
with some velocity, but one killed with none (`kill monsters`, a slow death) never moves.

## What changes

With `sv_fua_corpseslide` on (off by default), each tic a corpse that falls and hangs above the lowest floor under
its box (`dropoffz`) is pushed by MBF's pseudotorque (MBF 2.03 `p_map.c` `P_ApplyTorque`, killough 9/12/98): for
each two-sided line its box straddles whose far side, the side its centre is on, is lower, it is pushed away from the
line in proportion to how far its centre is past it. `MF6_FALLING` marks it while it is pushed, and its gear
(`ZxActorExt::TorqueGear`) halves the push each time it would pass 2 units a tic and climbs while it falls, so it
settles rather than rocking. Only corpses are pushed; MBF's rule for items and barrels is left out by choice.

The gear is not saved: a game loaded mid-slide restarts the slide at full strength.

## Netcode

Only the server pushes: a client never guesses a slide. Each push and the slide's end send the corpse's place and
velocity whole (`features/net-replication` `SendCorpseSlide`), so every client's copy follows the server's, and a
joiner gets the corpse where it came to rest. The cvar is the server's alone.

## Files

- `computation/corpseslide_compute.{h,cpp}` (`ComputeTorqueApplies`, `ComputeTorqueLever`, `ComputeTorqueFalls`,
  `ComputeTorquePush`, `ComputeTorqueGear`) with its `_test.cpp`.
- `corpseslide.{h,cpp}`: the cvar and `Tick`, which walks the lines under the corpse's box.

## In-engine hooks

- `p_mobj.cpp` `AActor::Tick`: `zx::corpseslide::Tick` after the actor's Z movement, where MBF's `P_MobjThinker`
  applied torque.
- `actor.h`: `ZxActorExt::TorqueGear`.
- `features/net-replication/actorstate.{h,cpp}`: `SendCorpseSlide`.

## Tests

`tools/fuactl/scenarios/corpseslide.mjs`: a monster killed across narrow steps comes to rest on the lower floor with
the setting on and stays on the top step with it off, and in a netgame each client's corpse is where the server's is.
