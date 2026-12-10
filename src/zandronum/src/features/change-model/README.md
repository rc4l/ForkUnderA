# Changed models (A_ChangeModel and the model flag actions)

UZDoom's run-time model changes (uzdoom@5abadd3aab, uzdoom@98e6330eaa, uzdoom@69ee1eb0a2, uzdoom@b55ffdbfd3),
with the parameters UZDoom's DECORATE can pass:

```
action native A_ChangeModel(name modeldef, int modelindex = 0, string modelpath = "", name model = "", int skinindex = 0, string skinpath = "", name skin = "", int flags = 0, int generatorindex = -1, int animationindex = 0, string animationpath = "", name animation = "");
action native A_SetModelFlag(int flag);
action native A_ClearModelFlag(int flag);
action native A_ResetModelFlags();
```

- **What an actor keeps** (`ComputeChangeModel`, `ModelSpec`): the class whose MODELDEF frames it uses, a list of
  slots (a model, hidden by `CMDL_HIDEMODEL`, or the frame's own; the slot whose frame number it shows; its
  surfaces' skins under `CMDL_USESURFACESKIN`), a skin per slot, and UZDoom's `MDL_` bits set and cleared. Each
  rule is UZDoom's `ChangeModelNative`, `SetModelFlag`, `ClearModelFlag` and `ResetModelFlags`. A model file
  that is not there keeps the frame's own model, a skin that is not there the frame's own skin.
- **DECORATE.** UZDoom's flag actions are ZScript's alone (`version("4.12")`); ours are DECORATE's too. A DECORATE
  `""` reaches a string parameter as the name `None`, which the two paths read as empty.
- **Who changes.** `A_ChangeModel` changes the item or weapon whose state runs it, its player with
  `CMDL_WEAPONTOPLAYER`, and the player for a `CustomInventory` state, as UZDoom; the flag actions the actor
  whose state runs them.
- **Drawn** (`ComputeOverrideFrame`, UZDoom's `CalcModelOverrides` and `getFlags`): each MODELDEF frame of the
  class is copied once per distinct change, its slots, frame numbers, skins and flags replaced, and the copies
  interned and never freed, so the render copy (`changedModels`, a player's `weaponModels`) points at one from
  any thread. Model and skin files load on the main thread (`AskMainFor`). The `MDL_` constants are UZDoom's
  numbers, turned into ours (`ComputeOurModelFlags`); ALIGNANGLE, ALIGNPITCH, ROLLAGAINSTANGLE and FlatSurface,
  which UZDoom lacks, stay as the frame has them, and UZDoom's bits we lack do nothing.
- **Limits.** Four models a frame and 32 surfaces a model, past which a change is refused with a message.
  The animation arguments are IQM's and ignored, VOXELDEF frames are never changed, and a model loaded at run
  time does not widen the sprite's model reach (`features/modelreach`), its MODELDEF frames' or RenderRadius.
- **Online.** The server decides and sends the actor's text (`SVC2_FUATHINGMODELDATA`, at every
  netcode level) or, for an item a player carries, which a client spawns without a net id, its
  player and class (`SVC2_FUAPLAYERITEMMODELDATA`). A client runs the change itself for its own
  weapon and other actors of its own. A joiner gets every actor's with the actor and its own items'
  with its inventory. A snapshot mirror shows the models of the copy behind it, and at level 3,
  where it has none, the text its client keeps for its net id (`features/net-snapshot`'s
  `KeepModelText`). `world.actors` lists the text as `mdl`.
- **Saves** keep the text (SAVEVER 4577); a model or skin gone from the wads since is the frame's own again.

## In-engine hooks

- `actor.h` (`ZxActorExt::ChangedModels`), `p_mobj.cpp` (`Serialize`), `version.h` (SAVEVER 4577).
- `thingdef/thingdef_codeptr.cpp`, `wadsrc/static/actors/actor.txt`, `constants.txt`: the four actions, `CMDL_` and `MDL_`.
- `features/models/modeldef.cpp`, `models.h`: `FindModel` exported, `gl_ModelFramesOf`, `gl_IsHUDModelFor` folded into the fill.
- `features/gamecopy/fields.h`, `gamecopy.cpp`: `changedModels`, `weaponModels`, the HUD model test.
- `features/sprites/spritebuild.cpp`, `pspritebuild.cpp`, `modelbuild.*`: every frame lookup through `FindFrame`.
- `protocolspec/spec.misc.txt`, `network_enums.h` (the two `SVC2_` ids, last), `sv_commands.*`, `cl_main.cpp`,
  `sv_main.cpp` (`server_SendSetLookTo`, `SERVER_ResetInventory`).
- `features/net-replication/actorstate.*`: `SendModelData`, which picks the command.
- `mcp_rpc.cpp`, `features/mcp-bridge/computation/netrpc_compute.*`: `world.actors`' `mdl`.
- `CMakeLists.txt`: `changemodel.cpp` in `add_executable( zdoom … )`.
