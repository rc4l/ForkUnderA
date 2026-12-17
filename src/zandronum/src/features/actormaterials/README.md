# features/actormaterials

Per-actor GLDEFS materials: a shader an actor's sprite or model draws with over its texture's own, with
uniforms each actor holds for itself. DECORATE gives a class its material, and ACS changes one actor's
material or uniforms while playing. Modder reference:
[`docs/modding/gldefs/Actor_materials.html`](../../../../../docs/modding/gldefs/Actor_materials.html).

```
fua_Material "<name>"
{
	Shader "<lump>"
	Texture <name> "<texture>"
	Define <NAME> [= "<value>"]
	fua_ProcessLighting <zandronum | uzdoom>
	fua_Uniform <type> <name> [= <values>]
}
```

```
fua_SetActorMaterial(int tid, str material)                  24006
fua_SetActorUniform1f..4f(int tid, str uniform, fixed x...)   24007-24010
fua_SetActorUniform1i(int tid, str uniform, int x)            24011
```

- tid 0 is the activator. Each returns how many actors it changed or set. A material GLDEFS does not
  declare, a uniform the actor's material lacks, and too few arguments are refused.
- `""` or `"none"` takes an actor's material away. A new material lets the actor's own values go.

## State

- `AActor::fua_MaterialName` is DECORATE's (`fua_Material`, `thingdef_properties.cpp`), resolved at
  spawn into `fua_material` (`InitActor`), since GLDEFS is read after DECORATE. Both indices are kept one
  up, so a zeroed actor has none.
- An actor whose uniforms a script set holds a slot of `level.fua_actorMaterials` (`InstanceTable`,
  `ComputeAcquireInstance`), given back when it is destroyed (`ReleaseActor`) or takes another material.
  An actor with none reads its material's defaults.
- Savegames keep each actor's material by name and the uniforms it set (`SerializeActor`, SAVEVER 4527).
- Online, the server sends only changes (`SVC2_FUASETACTORMATERIAL`, `SVC2_FUASETACTORUNIFORM`), and a
  joining player each actor's material when it is not its class's and its own values
  (`SendActorMaterialTo`). A dedicated server reads the `fua_Material` blocks alone
  (`ReadDeclarations`, `ComputePostProcessDeclarations`), so it refuses the names a client would;
  `fua_actormaterials_reread` does that on any build.
- `fua_actormaterials` (dev mode) lists every actor with a tid and a material for netgame tests:
  the thinkers, then what a higher feature holds outside the thinker statnums through
  `SetExtraActorWalk`, which features/net-snapshot installs for its standing mirrors.
- A map reset puts every thinker back on its DECORATE material and lets each instance go
  (`ResetRound`), then calls what a higher feature installed through `SetExtraActorReset` for the
  actors it holds outside the thinker statnums: features/net-snapshot's mirrors, which would
  otherwise keep slots naming whichever actor takes them next.

## Drawing

- The render copy takes `fua_material` and `fua_materialSlot` per actor and the slot table by generation
  (`features/gamecopy`, `LevelActorMaterials`).
- On a snapshot client a remote player is drawn as its mirror, which takes no tid, so a CLIENTSIDE
  script's material and values land on the hidden pawn the tid reaches. The copy takes the pawn's where
  it is off its class's material, else the mirror's from the server (`ComputeMirrorMaterial`, gamecopy's
  `TakeActor`); the server's sets reach the pawn too, a player's commands never being held back.
- `spritebuild.cpp`'s `ActorMaterialOf` puts the material's shader (`hwshaders::ActorMaterialShader`) and
  the actor's row (`ComputeActorUniformRow`) on its pieces. `FillPieceDataWith` draws with that shader and
  writes the row into `ScenePieceData::actorRow`, which the vertex stage hands on as `vActorRow`.
- `UploadActorUniforms` fills the rows (`ComputeActorUniformRows`) whenever the copy or the declarations
  changed, into the sky-hole buffer after its holes (`FUA_ACTOR_ROWS_STR`). A buffer of their own, read only
  by a material's program, came out as zeros there: a pipeline drawing with the plain one's bindings must
  read nothing the plain one does not.
- A program reads each uniform as `fuaActorUniform(i)` (`ComputeUniformLines`, `ShaderUniform::perActor`).
- A material's `Texture` lines are its own layers 8..15, never the drawn texture's, and the drawn
  texture's GLDEFS layers never reach it. With the bindless array, each such material has a layer row
  after the slots' rows (`ComputeActorLayerRow`, filled by `FillActorLayerRow` for each piece drawing it),
  and its program's vertex stage reads layers 8..15 from there (`ComputeActorLayerRowDefine`,
  `FUA_ACTOR_LAYER_ROW`). On a renderer binding layers per material, `GetMaterialSRB` keys the binding by
  the actor material as well, and `GldefsLayers` lays its textures over 8..15
  (`ComputeOverlayActorLayers`). A dedicated server skips the lines (`ComputePostProcessDeclarations`).
- The sprite atlas refuses every piece drawn with a material (`kAtlasMissActorMaterial`): a page moves
  the sprite's coordinates, which the material's shader reads, and binds no Texture lines.
- `fua_OverTextureShader` (experimental) runs a material over the drawn texture's own shader. On the main
  thread, `PieceActorShader` (`dgupload.cpp`, from `PieceSlots` and `DynamicPieceSlots`) picks the pair
  with `hwshaders::CompoundShader`, which makes a user shader keyed by both (`UserShaderKey::baseShader`)
  the first time a pair is seen, or keeps the material alone when `ComputeCompoundRefusal` says no. A new
  pair is built behind the frames: `StepPairBuilds` starts them within a frame budget (`kPairStepBudgetMs`), each
  `StartPairBuild` handing its programs to `StartLateShader` (Direct3D's compile, GL's translation and
  Vulkan's kept SPIR-V on low-priority workers, `ComputePairWorkers`), takes them in within the same
  budget, and queues and lands its sprite and model twins. Every program is adapted with
  the same `kProgramNameIndex`, so a pair's text, and its disk cache key, do not hang on the order pairs
  were first seen in. Until they are in, `HeldUserShader` keeps the actor's last look over
  that texture (`ComputeHeldActorShader`; one with none draws the texture's own shader), so no
  frame waits; `fua_dg_pair_hold` keeps every pair held for the scenario. Pairs are also asked for before
  any draw (`TakePairAsks`, within the same budget, `ComputePairAsks`). `SetMaterial`, `InitActor` and
  `SerializeActor` tell the renderer, through `RunOrQueue` from a tic, the first time a class takes a
  material (`ComputeFirstTaken`, `SetMaterialTaken`). Its sprites' shaders (`ClassSpriteShaders`) are then
  paired with it. As a map loads, `PrewarmUserPipelines` asks for each `fua_Prewarm` material over every
  sprite shader (`SpriteUserShaders`, `AskPrewarmedPairs`). `fua_dg_pairs <material>` counts its pairs
  asked and landed. `FillPieceDataWith` on the worker
  lanes only reads the slot's pick. `ComputeUserProgramBlock` splices the
  base under `fuaB_` names (`ComputeTopLevelNames`, `ComputePrefixNames`) with `fuaBaseProcess`
  (`ComputeBaseProcessFunction`) before the material. The base's `Texture` lines take layers 8.. first and
  the material's follow (`ActorLayerOffset`, `FUA_ACTOR_LAYER_SHIFT`, `ComputeOverlayActorLayers`'s offset,
  the binding key's `ActorLayerIdentity`). A pair that does not compile draws the material alone
  (`DrawnUserShader`).

Scenarios `hwactormaterials`, `hwactormattextures` (`hwactormattexturesopt` with SPIR-V optimised),
`hwactormatover` (`hwactormatoveropt`), `hwactormatask` (pairs built before a draw),
`netactormattextures` and `netplayermaterial`.

## Files

- `computation/actormaterial_compute`: the ACS numbers and arguments, the slot table, the GPU rows, and which
  material a remote player's mirror draws.
- `actormaterials.{h,cpp}`: the declarations, an actor's material and values, the ACS calls, what a
  client is sent and applies, and savegames.

## In-engine hooks

- `actor.h`: `fua_MaterialName`, `fua_material`, `fua_materialSlot`. `p_mobj.cpp`: `InitActor` in
  `StaticSpawn`, `ReleaseActor` in `Destroy`, `SerializeActor` in `Serialize`.
- `thingdef/thingdef_properties.cpp`: the `fua_Material` property.
- `g_level.h`/`g_level.cpp`: `FLevelLocals::fua_actorMaterials`, cleared by `G_InitLevelLocals`.
- `g_game.cpp` `GAME_ResetMap`: `ResetRound`, every actor back on its DECORATE material.
- `p_acs.cpp`: `ACSF_fua_SetActorMaterial` to `ACSF_fua_SetActorUniform1i`.
- `protocolspec/spec.misc.txt`, `network_enums.h`, `sv_commands.{h,cpp}`, `cl_main.cpp`: the two
  commands. `sv_main.cpp`: `SendActorMaterialTo` for each actor a joiner is sent.
- `version.h`: SAVEVER 4527.
- `features/gldefs/gldefs.cpp`: the `fua_material` tag calls `hwshaders::ParseActorMaterial`, and a
  restart calls `ClearDeclarations`. `r_nullrenderer.h`: `ReadDeclarations`.
- `features/postprocess`: `ForEachDefsPart`, the GLDEFS lumps a server reads, shared with its own.
- `features/gamecopy/gamecopy.cpp` `TakeActor`: a remote player's mirror takes its pawn's material (`ComputeMirrorMaterial`).
- `features/hwshaders`: `ParseActorMaterial`, `ActorMaterialShader`, `UserShaderKey::actorMaterial`,
  `ActorMaterialTexture`, `ActorLayerMaterial`, `ActorMaterialPrewarmed`, `SpriteUserShaders`,
  `ClassSpriteShaders`. `features/materials`: `ActorMaterialLayer`.
- `features/gamecopy`: the two actor fields and `LevelActorMaterials`.
- `features/levelmesh/staticmesh.h`: `MeshPiece::actorShader` and `actorRow`.
- `features/sprites/spritebuild.cpp`: `ActorMaterialOf` on sprites and models.
- `features/hwrender`: `ScenePieceData::actorRow` (`spritepack_compute`, refused by the packed form),
  `dgupload.cpp`'s `FillPieceDataWith`, `dgviews.cpp`'s `UploadActorUniforms`, `dgpipelines.cpp`'s sky-hole
  buffer sized for the rows, `dgshared.h`'s `PieceData::user` and `FUA_ACTOR_ROWS_STR`, and `dgscene_glsl.h`'s
  `fuaActorUniform` and `vActorRow`. For `Texture` lines: `dgpipelines.cpp`'s `FillActorLayerRow`,
  `GldefsLayers` and `GetMaterialSRB`, `dgupload.cpp`'s `PieceActorLayers`, `dgscene.cpp`'s
  `FUA_ACTOR_LAYER_ROW` define, `dgdynamic.cpp`'s `DynSRB` and atlas check, and `materialslots_compute`.
- `src/CMakeLists.txt`: `actormaterials.cpp` in the engine's sources.
