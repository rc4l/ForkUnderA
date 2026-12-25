# features/acs-qzandronum

Q-Zandronum's standalone ACS functions, under their Q-Zandronum names, adapted from
[`q-zandronum@master` `src/p_acs.cpp`](https://github.com/IgeNiaI/Q-Zandronum/blob/master/src/p_acs.cpp). Modder reference:
[`docs/modding/acs/Q-Zandronum_functions.html`](../../../../../docs/modding/acs/Q-Zandronum_functions.html).

Q-Zandronum's own numbers (149, 150, 154, 155, 157, 158, 168) are other Zandronum functions here, so these take
24110-24116, which neither Zandronum nor UZDoom uses. Q-Zandronum's prediction functions need client prediction of
scripts first: `SetActionScript`, `SetPredictableValue` and `GetPredictableValue` keep Zandronum's reserved 141-143
and return 0, and 24117-24119 stay free for `SetEffectActor`, `SetNetworkReplicationFlags` and `SyncPlayerNetwork`.

| Number | Function | Returns |
|---|---|---|
| 24110 | `CheckSolidFooting(tid [, fixed threshold])` | `CSF_SOLIDGROUND` within `threshold` of the floor, else `CSF_SOLIDACTORS` on another actor, else `CSF_INAIR` (also for no actor) |
| 24111 | `GetNetworkState()` | `NETSTATE_SINGLE`, `NETSTATE_SINGLE_MULTIPLAYER`, `NETSTATE_CLIENT` or `NETSTATE_SERVER` |
| 24112 | `UnlaggedReconcile(tid)` | on a server, rewinds the world to what the actor's player saw; the tics it went back, 0 when it did not |
| 24113 | `UnlaggedRestore(tid)` | puts the script's rewind back |
| 24114 | `TagActive(tag)` | 1 when a sector with the tag has a floor or ceiling mover |
| 24115 | `InCampaign()` | 1 in a campaign's map |
| 24116 | `VelIntercept(tid, targettid, fixed speed [, bool useptr])` | 0; turns the actor to meet the target with a shot of that speed, leading a moving one (`useptr`: `targettid` is an `AAPTR_` of the actor) |

Where ours differs from Q-Zandronum's:

- A rewind is held by a reconciliation blocker, as `features/acs-traces` takes for its traces, so a weapon fired
  while a script holds it neither rewinds again (Q-Zandronum ends the game with `UNLAGGED_Reconcile called while
  reconciledGame is true`) nor puts it back. `UnlaggedReconcile` refuses (0) while any rewind is held.
- A rewind never outlives the `RunScript` call that took it (`ScriptRun`), so a script that delays or ends without
  `UnlaggedRestore` cannot leave the world rewound, and none reaches a savegame. `UnlaggedRestore` puts back the
  script's rewind whichever actor it names.
- `VelIntercept` aims straight at a target moving along the line of fire, where Q-Zandronum's rotation axis is
  zero and its angle NaN, and draws its lead jitter (`pr_velIntercept`) on every call. A server sends the new angle
  (`SERVERCOMMANDS_SetThingAngleExact`), as `SetActorAngle` does.

- `computation/acsqzandronum_compute`: footing (`ComputeSolidFooting`), the rewind's tics and when a script may take
  or must put one back (`ComputeUnlaggedRewind`, `ComputeMayReconcile`, `ComputeReleaseOnRunEnd`), and the lead
  (`ComputeVelIntercept`, `ComputeInterceptMultiplier`, `ComputeDirectionAngle`).
- `acsqzandronum.{h,cpp}`: the glue and the held rewind.

## Hooks

- `p_acs.cpp`: the seven `ACSF_` numbers and cases, and `ScriptRun` at the top of `DLevelScript::RunScript`.
- `unlagged.cpp`: `UNLAGGED_Reconcile` records its shooter and where it put each player, which
  `UNLAGGED_Restore` reads, so a held rewind is put back after its shooter left the game.
- `features/acs-argcount`: each function's minimum argument count.

## Tests

- `computation/acsqzandronum_compute_test.cpp`.
- `fuactl scenarios acsqzandronum`: offline, every function's answers.
- `fuactl scenarios netacsqzandronum`: a server script's rewind held across a weapon's shot and put back at the
  end of its run, the network state on each machine, and the lead's angle on the clients.
