# Attached lights (A_AttachLightDef, A_AttachLight, A_RemoveLight)

UZDoom's user-definable dynamic lights (uzdoom@1dcbe43d95, uzdoom@8b4d85f0d7, uzdoom@e24c9c28ea), with the
parameters UZDoom's DECORATE can pass:

```
action native A_AttachLightDef(name lightid, name lightdef);
action native A_AttachLight(name lightid, int type, color lightcolor, int radius1, int radius2, int flags = 0);
action native A_RemoveLight(name lightid);
```

- **A list per actor, by id** (`ZxActorExt::UserLights`). A new id is appended, an id already there is replaced in
  place, `A_RemoveLight` deletes it. `A_AttachLightDef` keeps the GLDEFS light's name, `A_AttachLight` its type,
  colour, sizes and flags (`ComputeDirectLightProps`: UZDoom's defaults, a spot of 10/25 degrees at pitch 0).
- **What the actor shows.** `gl_SetActorLights` attaches the user lights first, then the class's associations,
  and the state's light only when neither gave one, as UZDoom's `SetDynamicLights`. A GLDEFS name no longer
  defined is skipped.
- **Results.** Each returns false for a destroyed actor, a GLDEFS name not defined, or an id not attached, and
  true otherwise. A dedicated server reads only the light names of GLDEFS (the declaration splitter of
  `features/postprocess`), so `A_AttachLightDef` returns there what it does on a client.
- **Online.** The server decides: a client runs the actions of an actor the server handles without changing it.
  The server sends `SVC2_FUATHINGUSERLIGHT` and `SVC2_FUAREMOVETHINGUSERLIGHT` (suppressed from netcode level 3,
  where the snapshot carries existence), and a joiner gets every attached light with the actor
  (`server_SendSetLookTo`). A client-side actor keeps its lights to itself. A snapshot mirror shows the lights of
  the copy behind it, and from level 3, with no copy, its own, which its property set carries
  (`SNAP_PROPS3_LIGHTS`: four, with names of 31 characters, at most) and `MirrorLights` sets, a
  joiner's with its enter.
- **Saves** keep the lists (SAVEVER 4574), which UZDoom's do not.

## In-engine hooks

- `features/gldefs/gldefs.cpp`, `gldefs.h`: `FLightDefaults` from a description, the by-name lookup
  (`gl_HasLightDefaults`), `gl_AttachUserLights` in `gl_SetActorLights`, which reads a snapshot mirror's from the copy behind it.
- `features/dynlights/dynlight.h`, `features/gamecopy/lights.cpp`: a spot's explicit pitch.
- `features/postprocess/computation/postprocess_compute.*`, `postprocess.cpp`: the light names and `clearlights`.
- `actor.h` (`ZxActorExt::UserLights`), `p_mobj.cpp` (`Serialize`), `version.h` (SAVEVER 4574).
- `protocolspec/spec.misc.txt`, `network_enums.h` (the two `SVC2_` ids, last), `sv_commands.*`, `features/net-replication/actorstate.*` (`SendUserLight`, `SendUserLightRemoved`),
  `sv_main.cpp` (`server_SendSetLookTo`), `cl_main.cpp`.
- `r_nullrenderer.h`: the dedicated server reads the light names.
- `thingdef/thingdef_codeptr.cpp`, `wadsrc/static/actors/actor.txt`: the three actions.
- `mcp_rpc.cpp`, `features/mcp-bridge/computation/netrpc_compute.*`: `world.actors` lists a light's colour, sizes
  and spot pitch.
- `CMakeLists.txt`: `attachlight.cpp` in `add_executable( zdoom … )`.
- `features/net-snapshot/format.h`, `capture.cpp`, `ghostactor.*`: the lights in `SnapProps`, read
  from `UserLights`, and the listener this feature installs (`SetMirrorLights`).
