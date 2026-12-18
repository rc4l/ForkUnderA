# features/view-fog (experimental)

A per-player fog that thickens with distance from a centre, drawn as the last step of every world
fragment. Unlike sector fog, it follows the player, not the map. Modder reference:
[`docs/modding/acs/View_fog.html`](../../../../../docs/modding/acs/View_fog.html).

```
fua_SetViewFog(int rgb, fixed start, fixed end [, int fadeTics [, bool activatorOnly [, int fadeStyle]]]) 24150
fua_SetViewFogChurn(fixed amplitude, fixed scale, fixed speed [, bool activatorOnly])                   24151
fua_SetViewFogMode(fixed vscale, int centre, int centreTid, int curve [, bool activatorOnly])           24152
fua_ClearViewFog([int fadeTics [, bool activatorOnly [, int fadeStyle]]])                                24153
FUA_FOG_VIEW 0, FUA_FOG_PLAYER 1, FUA_FOG_ACTOR 2        FUA_FOG_SMOOTH 0, FUA_FOG_LINEAR 1, FUA_FOG_EXP 2
FUA_FOG_FADE_ROLL 0, FUA_FOG_FADE_THIN 1
```

- The numbers sit in the fua_ block (`kSetViewFog`...), and mods compile them in, so they never move.
- Each returns 1 when the fog stands as asked and 0 when refused (`ComputeFogCall`): too few arguments,
  end below start, a negative vscale, amplitude or fade, a scale not above 0, a centre, curve or fade
  style out of range, or an activator-only call whose activator is not a player.
- Fades are timed by each machine (`ComputeFogLookAt`), at `maptime - 1 + frac`, in step with actor
  interpolation (`ComputeFogTime`).
  - A fade from no fog starts at `kFarDistance` (65536).
  - `FUA_FOG_FADE_ROLL` (default): start and end ease in log space (`DistanceLerp`), so a fog from far is
    seen approaching from the first tic rather than popping in at the last; linear when either end is
    negative.
  - `FUA_FOG_FADE_THIN`: start and end ease linearly, and a fade from no fog or a clear moves the look's
    `density` (0..1) instead, which scales the fog drawn (`uFuaFogChurn.w`, -1 marking a skybox's pass).
  - A clear eases out to far, then turns the fog off with its mode and churn (`ComputeSettleFog`).
- Mode and churn apply at once. A new vertical scale waits for the next `fua_SetViewFog`.
- A fog lasts until it is cleared, the level ends (`G_InitLevelLocals`), or a round resets
  (`GAME_ResetMap`). Savegames keep it (SAVEVER 4580). Death does not clear it.

## Who a change reaches

Routing follows `fua_SetShaderEnabled` (`zx::acsshaders::ComputeShaderRoute`):
- Without activatorOnly, it is everyone's fog.
- With activatorOnly, it is the activator's own fog, which wins over everyone's while it is drawn
  (`ComputeDrawnSlot`).
- On a server, a change is recorded in `FLevelLocals::fua_viewFog` and sent: to every client, or with
  `SVCF_ONLYTHISCLIENT` to the activator's client only.

## Online

- `SVC2_FUASETVIEWFOG` carries one whole fog (`FogWire`):
  - whether it is the receiver's own fog;
  - off, on or clearing;
  - colour, start and end;
  - the vertical scale it fades to;
  - the tics its fade has left, and its style;
  - its shape.

  Each client fades from what it draws to what was sent, over the tics left (`ComputeApplyFogWire`).
- Only a real change is sent. A script setting the same fog every tic sends nothing after the first.
- A joiner gets everyone's fog and their own, never another player's (`ComputeJoinSlots`, at the end of
  `SERVER_SendFullUpdate`). A leaver's own fog is dropped (`ComputeDropFogPlayer`).

## Drawing

- The fog takes 16 floats at the end of the scene constants (68..83: `uFuaFog`, `uFuaFogShape`,
  `uFuaFogCentre`, `uFuaFogChurn`), filled per pass by `WriteSceneConstants` from `ComputeFogConstants`.
  - With no fog, `uFuaFog.w` is 0, and every shader returns its colour untouched.
  - The camera-texture pass gets no fog.
- Curves (`ComputeFogAmount`, mirrored by `fuaViewFogCurve` in `dglight_glsl.h`):
  - smoothstep;
  - linear;
  - `(1 - exp2(-k (d - start))) / 0.99`, with k so the bracket reaches 0.99 at end (`ComputeExpK`), so it lands
    on 1 there without a step.
- The vertical scale multiplies the height difference. Churn adds value noise to the distance.
- The fog mixes in linear light (`fuaFogMix`): the scene is stored gamma-encoded, so colours are decoded
  with 2.2, mixed, and encoded again; an additive piece's fade is applied in linear light too.
- Each blend style must leave the scene behind it as it was once the fog is full
  (`ComputeFogBlendStyle`, texFlags FogFade/FogHigh):
  - normal pieces mix toward the fog;
  - additive, subtractive and colour blends fade out;
  - multiply fades to white;
  - fuzz (DST_COLOR) fades to its own alpha.
- Deferred decals pack their style beside red-as-alpha (`ComputeDecalFogParam`).
- The sky, skyboxes and the sky fade take the fog colour by the sky share (`ComputeSkyFogShare`).
  - It is 1, except during a fade from far or to far, where it eases with the end.
  - A skybox's own pass sets `allFar`, so everything in it is as far as the sky.
- Centre (`ComputeFogCentre`, `DrawnFrameFog`):
  - **VIEW**, or a player seen through their own eyes: each pass measures from its own eye, so mirrors
    and portals agree.
  - **PLAYER** otherwise (chase cam, camera actor): the body at eye height, interpolated.
  - **ACTOR**: half the tid's first actor's height, interpolated. With no such actor it falls back to
    PLAYER and prints one note (`ViewFogCentreActor`).
  - A fixed centre is moved with the eye through line mirrors (`ComputeMirrorPoint`), plane mirrors
    and stacked sectors.
- Broken input draws no fog rather than breaking the shader: a received slot out of range is refused
  (`ComputeFogWireValid`), a loaded one is reset (`ComputeFogSlotValid`), and constants that are not all
  finite are sent as no fog (`ComputeFogConstants`).
- Not fogged: HUD, weapon, 2D, the inside of camera textures, a mirror's glass sheen
  (`r_mirror_envmap`), and post-process.
- This engine has no line portals (`Line_SetPortal`), so only stacked sectors and mirrors move the centre.

## Console (diagnostics builds)

- `fua_viewfog` prints everyone's fog, the local player's own, and which one is drawn, from the render
  copy (`ComputeFogStateLine`).
- `fua_viewfog_set <rgb> <start> <end> [fadeTics]` and `fua_viewfog_clear [fadeTics]` change
  everyone's fog, as a script without an activator would (`ComputeConsoleSetArgs`).

## Tests

- `computation/viewfog_compute_test.cpp`: every `Compute*` here.
- `viewfog_wire_nettest.cpp`: golden bytes, round trip and truncation of `SVC2_FUASETVIEWFOG`.
- `texflags_compute_test.cpp` and `sceneconstants_compute_test.cpp`: the fog's flags and its constants.
- `tools/fuactl/scenarios/viewfog.mjs` (every renderer; Vulkan in both SPIR-V modes, flipped mid-session):
  pictures of every acceptance item but the online ones.
- `tools/fuactl/scenarios/netviewfog.mjs` (snapshot netcode): routing, sends, fades and late joiners,
  read with `fua_viewfog` on each client and counted with a netcap.

## Files

| file | what it holds |
|---|---|
| `computation/viewfog_compute.*` | every decision above, engine-free |
| `viewfog.*` | ACS calls, routing and sends, joins and leaves, savegames, the centre actor, console commands |
| `viewfog_frame.*` | the fog a frame draws, read from the render copy |

## In-engine hooks

- `p_acs.cpp`: `ACSF_fua_SetViewFog`..`ACSF_fua_ClearViewFog` dispatch to `CallViewFogFunction`.
- `g_level.h`: `FLevelLocals::fua_viewFog`. `g_level.cpp`: reset in `G_InitLevelLocals`, and
  `SerializeLevelViewFog`.
- `version.h`: SAVEVER 4580.
- `g_game.cpp`: `ResetLevelViewFog` in `GAME_ResetMap`.
- `sv_main.cpp`: `SendViewFogTo` on a full update, `DropPlayerViewFog` on a leave.
- `cl_main.cpp`: `ServerCommands::FuaSetViewFog::Execute` calls `ApplyViewFogWire`.
- `sv_commands.*`: `SERVERCOMMANDS_FuaSetViewFog`.
- `network_enums.h`: `SVC2_FUASETVIEWFOG` (119, last).
- `protocolspec/spec.misc.txt`: `Command FuaSetViewFog`.
- `tools/data/protocol-snapshot.txt`: the snapshot regenerated for the new command.
- `features/gamecopy`:
  - `LevelViewFog` copies the table when its generation moves;
  - `ViewFogCentreRecord` holds the centre actor's record, found through the `ViewFogCentreActor` that
    `viewfog.cpp` installs with `SetViewFogCentreSource`, so gamecopy never includes view-fog.
- `features/hwrender`:
  - `dglight_glsl.h`: `FUA_VIEW_FOG_GLSL`;
  - `dgshared.h` and `sceneconstants_compute.*`: the constants;
  - `dgscene_glsl.h`: `fuaSceneFog` on every world output;
  - `dgscene.cpp`: `g_viewFog` per frame;
  - `dgscene_internal.h`: `PassContext::fogCentre`, `FogCentreKeep`;
  - `dgviews.cpp`: constants, line mirrors, the traced and planar mirror shaders;
  - `dgviewtargets.cpp`: plane mirrors and stacks;
  - `dgsky.cpp`, `dghorizon.cpp`, `dgdecals.cpp`;
  - `dgupload.cpp` and `texflags_compute.*`: the blend style.
- `tests/CMakeLists.txt`: `viewfog_compute.cpp` in `zandrox_tests_net`.
- `tools/boundary-rules.json`, `tools/boundary-allow.json`: `level.fua_viewFog` is live level state;
  the two sends.
