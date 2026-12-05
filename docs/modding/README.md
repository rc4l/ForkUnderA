# ZandroX modding reference

Reference documentation for everything ZandroX adds to, or changes in, the modding surface it
inherits from Zandronum — DECORATE, ACS, GLDEFS and MAPINFO.

This is the **modder-facing** half of the documentation. It is deliberately separate from the
engineering notes in [`src/zandronum/src/features/`](../../src/zandronum/src/features/), which
explain how a feature is implemented and what it cost; those are linked from each page under
*Implementation notes* when you need to go deeper.

## How to read a page

Pages follow the [ZDoom wiki](https://zdoom.org/wiki/)'s layout, because that is the reference
Doom modders already know:

| Element | Meaning |
|---|---|
| **Bold class name** at the top | The class the function is a member of. It can only be called from that class's states (or a subclass's). |
| Signature line | Return type first, then the name, then parameters as `type name = default`. |
| **Availability** block | Whether the entry exists in stock Zandronum, and any restriction on where it works. **Read this first** — several ZandroX additions are single-player only. |
| *Usage* | What it does, what existed before it, and what it costs. |
| *Parameters* | One entry per parameter. Flag constants are listed under the parameter that takes them. |
| *Examples* | A complete, loadable DECORATE actor, with prose explaining why it is built that way. |
| *Best practices*, *Online* | How to use it well, and what runs where in a netgame. |

Anything marked **ZandroX only** does not exist in Zandronum 3.2 or in any other port unless the
page says otherwise. A mod that uses it will not load elsewhere.

An ACS page's ```` ```bcs ```` examples are whole libraries. The hidden `<!-- example -->` comment after
each names the console steps that run it and what each prints; `fuactl scenarios acsdocs` compiles every
one with zt-bcc and checks them in the engine, so they stay right as the engine changes.

## Categories

### DECORATE — psprite layers

The `A_Overlay` family, restored from GZDoom in
[#44](https://github.com/rc4l/ZandroX/pull/44). Lets a weapon draw more than the two stock
player-sprite layers.

- [Psprite layers](decorate/Psprite_layers.md) — the layer model these functions operate on. **Start here.**
- [A_Overlay](decorate/A_Overlay.md) — create, replace, or remove a layer
- [A_ClearOverlays](decorate/A_ClearOverlays.md) — remove a range of layers
- [A_OverlayFlags](decorate/A_OverlayFlags.md) — set or clear a layer's `PSPF_` flags
- [A_OverlayOffset](decorate/A_OverlayOffset.md) — move a layer
- [A_OverlayScale](decorate/A_OverlayScale.md) — resize a layer
- [A_OverlayAlpha](decorate/A_OverlayAlpha.md) — set a layer's translucency
- [A_OverlayRenderStyle](decorate/A_OverlayRenderStyle.md) — set a layer's render style
- [OverlayID](decorate/OverlayID.md) — expression function; the calling layer's id

Deliberately **not** ported from GZDoom: `A_OverlayPivot`, `A_OverlayRotate` and
`A_OverlayVertexOffset` (with their `PSPF_PIVOTPERCENT` flag). This renderer draws psprites in an
anisotropic pixel space, so faithful rotation needs its own work. A GZDoom mod that calls them
will fail to load.

### DECORATE — ripping

Authorable ripper behaviour ([#144](https://github.com/rc4l/ZandroX/pull/144)): budgets, damage
falloff, a tier system, and a state that fires on each rip. Previously ripping was binary —
`+RIPPER` or nothing — with no properties attached to it at all.

- [Ripping](decorate/Ripping.md) — the rip system: budgets, tiers, detonation rules, netplay.
  **Start here.**

*Properties* — [RipperMaxDamage](decorate/RipperMaxDamage.md) ·
[RipperCount](decorate/RipperCount.md) · [RipperMaxCount](decorate/RipperMaxCount.md) ·
[RipperDamageFactor](decorate/RipperDamageFactor.md) · [RipperLevel](decorate/RipperLevel.md) ·
[RipLevelMin](decorate/RipLevelMin.md) · [RipLevelMax](decorate/RipLevelMax.md) ·
[RipSound](decorate/RipSound.md)

*Flags* — [+NORIPSOUND](decorate/NORIPSOUND.md) ·
[+RIPEXPLODEONLIMIT](decorate/RIPEXPLODEONLIMIT.md) ·
[+RIPPERNOPAIN](decorate/RIPPERNOPAIN.md) ·
[+RIPSOUNDNORESTART](decorate/RIPSOUNDNORESTART.md) ·
[+USERIPSTATE](decorate/USERIPSTATE.md)

*States* — [Rip](decorate/Rip.md)

*Functions* — [A_SetRipperLevel](decorate/A_SetRipperLevel.md) ·
[A_SetRipMin](decorate/A_SetRipMin.md) · [A_SetRipMax](decorate/A_SetRipMax.md) ·
[A_ResetRipCounters](decorate/A_ResetRipCounters.md)

### DECORATE — burrowing

Projectiles that go into a wall, floor, ceiling or 3D floor and come out the far side, with flags for
which surfaces, times for going in and coming out, a distance limit, and states for their debris.

- [Burrowing](decorate/Burrowing.md) — how a burrow moves, what is never burrowed, netplay. **Start here.**

*Properties* — [BurrowDistance](decorate/BurrowDistance.md) · [BurrowEnterTime](decorate/BurrowEnterTime.md) ·
[BurrowExitTime](decorate/BurrowExitTime.md) · [BurrowCount](decorate/BurrowCount.md)

*Flags* — [+CANBURROW and its four surfaces](decorate/CANBURROW.md) ·
[+BURROWDEADENDS](decorate/BURROWDEADENDS.md) · [+BURROWGRAVITY](decorate/BURROWGRAVITY.md) ·
[+BOUNCEBEFOREBURROW](decorate/BOUNCEBEFOREBURROW.md)

*States* — [Burrow, Burrow.Exit, Burrow.DeadEnd](decorate/Burrow.md)

### DECORATE — actor properties

Attack hitboxes independent of the collision box
([#62](https://github.com/rc4l/ZandroX/pull/62)), so an actor can be shot at a different extent
than it moves at.

- [Attack hitbox](decorate/Attack_hitbox.md) — which attack paths honour it, and the widening
  and narrowing rules. **Start here.**
- [HitRadius](decorate/HitRadius.md) — horizontal attack extent
- [HitHeight](decorate/HitHeight.md) — vertical attack extent (alias: `ProjectilePassHeight`)

### DECORATE — runtime size

Changing an actor's size after spawn ([#104](https://github.com/rc4l/ZandroX/pull/104)), rather
than only at class-definition time.

- [A_SetSize](decorate/A_SetSize.md) — change the physical collision box, optionally reverting
  if the actor no longer fits
- [A_SetHitSize](decorate/A_SetHitSize.md) — change the attack hitbox only

### ACS

- [Actor size properties](acs/Actor_size_properties.md) — `APROP_Radius`, `APROP_Height`,
  `APROP_HitRadius`, `APROP_HitHeight`
  ([#104](https://github.com/rc4l/ZandroX/pull/104))
- [Post-process shaders](acs/Post-process_shaders.md) — `fua_SetShaderEnabled` and
  `fua_SetShaderUniform*`, for everyone or only the activator, optionally timed; the uniform calls set a
  texture shader's `fua_Uniform` lines too.
- [Actor materials](gldefs/Actor_materials.md) — `fua_SetActorMaterial` and `fua_SetActorUniform*`, one
  actor's material and its own uniforms.
- [Vector math](acs/Vectors.md) — `fua_Vec`, the exact length, unit, dot and cross zt-bcc's `vec2`
  and `vec3` call with `-target fua` or `any`.
- [Function references](acs/Function_references.md) — BCS function references compare equal between
  modules and last across map changes.
- [UZDoom's ACS functions](acs/UZDoom_functions.md) — `CheckProximity`, `DamageActor`, `GetLineX`,
  net ids, `Floor`/`Round`/`Ceil` and more, and `APROP_MaxStepHeight`, at UZDoom's numbers.
- [Actor handles](acs/Actor_handles.md) — `fua_GetActorHandle` and its siblings: an actor named by a handle
  instead of a TID, kept across savegames and hub maps, and how to use them in clientside scripts.
- [Actor fields](acs/Actor_fields.md) — `fua_GetField` and `fua_SetField`: any DECORATE field read by name,
  `user_` variables written.
- [Player fields and handle checks](acs/Player_fields.md) — a player pawn's properties read and written by
  name, as ZScript allows, and `fua_HandlePlayer` and `fua_HandleMatches`: is a handle a player, a monster,
  a weapon or any class.
- [Actor data](acs/Actor_data.md) — `fua_SetActorData` and its siblings: up to 64 named values kept on any
  actor, gone with it, kept in savegames and hub maps.
- [Actor queries](acs/Actor_queries.md) — `fua_FindActors` and `fua_FindActorsOfClass`: actors found by range
  or class, filtered and sorted, kept as handles a script reads at its own pace.
- [Line traces](acs/Line_traces.md) — `fua_LineTrace` and `fua_Trace`: ZScript's `LineTrace` and `LineTracer`
  in ACS, rules deciding each hit, every hit property read back from a tracer, and lines and sectors read
  by index with `fua_LineInfo` and `fua_SectorInfo`.
- [Named random streams](acs/Random_streams.md) — `fua_Random`, `fua_FRandom` and `fua_SetRandomSeed`:
  sequences of their own that never move `Random()`'s, kept in savegames and demos.
- [HudMessage layers](acs/HudMessage_layers.md) — `HUDMSG_LAYER_FUA_TOP`: HudMessages drawn over the co-op info,
  so a menu built from them covers it.
- [Hiding HUD parts](acs/Hiding_HUD_parts.md) — `fua_SetHudHidden`: the co-op info and the target's name hidden
  on the player's own screen while a script's menu is open.
- [Burrowing](acs/Burrowing.md) — `fua_BurrowProbe`, `fua_BurrowTexture` and `fua_BurrowAbort`: whether there is a
  way through a wall, the textures a burrow goes in and out by, ending one; and the four burrow properties.

### GLDEFS

- [Texture shaders](gldefs/Texture_shaders.md) — `HardwareShader` and `Material` on a texture, flat or
  sprite: UZDoom's entries (`SetupMaterial`, `ProcessMaterial`, `GetTexCoord`, `ProcessTexel`,
  `ProcessLight`), `Texture` and `Define` lines, normal, specular and PBR maps with their light models,
  `fua_ProcessLighting` to light a `Process` shader as Zandronum 3.3 does or as UZDoom does, and
  `fua_Uniform` lines scripts set.
- [Actor materials](gldefs/Actor_materials.md) — `fua_Material`: a shader an actor draws with, with
  uniforms of its own, given by DECORATE and changed by ACS.
- [Post-process shaders](gldefs/Post-process_shaders.md) — UZDoom's `HardwareShader PostProcess` blocks:
  full-screen shaders over the 3D view or the whole screen, on Vulkan and WebGPU. What a shader reads,
  the stages, precision, cost and the console commands.

### DECORATE — state jumps

- [A_JumpIfInput](decorate/A_JumpIfInput.md) — jump when a player is holding given buttons
  ([#56](https://github.com/rc4l/ZandroX/pull/56)). Puts input tests in the state sequence
  instead of a client-side ACS script. Unlike the overlay family, this one works in netgames.

### DECORATE — UZDoom's features

- [UZDoom's DECORATE features](decorate/UZDoom_features.md) — UZDoom's math and actor queries, float user
  variables, new functions, parameters and properties, and gameplay flags such as `+HITOWNER`,
  `+STOPRAILS` and `+NOINFIGHTSPECIES`, under UZDoom's names.
- [ThruBits](decorate/ThruBits.md) — pass-through groups: actors sharing one pass through each other, and
  `+ALLOWTHRUFLAGS` puffs pass actors by their own flags; ACS reaches them as `APROP_FUA_ThruBits`.
- [Render flags](decorate/Render_flags.md) — flipped, rolled, square-pixel, camera-facing and mirror-only
  sprites, flat and wall sprites, lights an actor ignores or fades, and Classic Transparency's `+ZDOOMTRANS`.
- [MBF21 in DECORATE](decorate/MBF21_in_DECORATE.md) — the MBF21 codepointers under UZDoom's `MBF21_`
  names, `A_WeaponAlert`, and MBF's `+AVOIDHAZARDS`, `+STAYONLIFT` and `+BLOCKASPLAYER`.
- [RejumpDelay](decorate/RejumpDelay.md) — Zandronum's `Player.RejumpDelay`: how long a landed player waits to
  jump again.

Every DECORATE sample on these pages is loaded and spawned, offline and online, by `fuactl scenarios decoratedocs`.

### Lumps

- [TRNSLATE](lumps/TRNSLATE.md) — named translations, used by DECORATE's `Translation "Name"` and
  `A_SetTranslation`.
- [UZDoom's lump keywords](lumps/UZDoom_lump_keywords.md) — CVARINFO's `nosave`, `cheat` and `latch`, skill health
  and armour factors, MENUDEF `Size`, SBARINFO's `IfCVarInt`, `IfWaterLevel` and `IfInvulnerable`, and MODELDEF's
  `UseActorPitch`.

### Mapsets

- [Boom and MBF mapsets](boom-mapsets.md) — `UMAPINFO`, `COMPLVL`, the compatmode presets, and
  `sv_autocompat`, which Boom-compatible mapsets should be hosted with.
- [MBF21](MBF21.md) — the DeHackEd fields, flags and codepointers, DEHEXTRA and DSDHacked, and their DECORATE
  names: the boss flags, `+FULLVOLSEE`, and the codepointers callable from DECORATE.

### Not yet written

Merged features whose reference pages are still to be written, roughly in the order they are
planned:

| Area | Feature | PR |
|---|---|---|
| DECORATE | `A_NoiseAlert`, `A_StartSound`, `A_FireProjectile` | [#102](https://github.com/rc4l/ZandroX/pull/102) |
| DECORATE | `A_SpawnProjectile` | [#98](https://github.com/rc4l/ZandroX/pull/98) |
| DECORATE | `A_CheckRange` gains `two_dimension` | [#103](https://github.com/rc4l/ZandroX/pull/103) |
| DECORATE | PSX / Doom 64 render-style flags | [#116](https://github.com/rc4l/ZandroX/pull/116) |
| MAPINFO | Full MAPINFO / ZMAPINFO / GAMEINFO parity | [#105](https://github.com/rc4l/ZandroX/pull/105) |
