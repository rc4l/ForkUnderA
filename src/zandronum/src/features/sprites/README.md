# features/sprites

The Vulkan backend's sprites, derived from the actors instead of taken from GL's `GLSprite`.
`spritebuild.cpp` does what `GLSprite::Process`, `GLSprite::Draw` and `RegisterSprite` do for one
actor: visibility, interpolation, the rotation the viewer sees, the trimmed frame and its scale, the
floor and ceiling clip, light (glow, colormap, 3D-floor light bands, the actor's dynamic light),
render style, and the quad, billboarded or rolled. The decisions are `Compute*` units in
`computation/`; the glue reads the engine and appends to the level mesh's dynamic stream, the pieces the lanes
derived placed there in runs across the pool (`PlaceItems`), each run ending before an actor the main thread derives.
Models are derived on the lanes too (`ResolveModelFrames`, a surface the GPU blends listed with its span alone),
except the first frame a model's geometry or skin is not made yet, and players stay on the main thread.

Particles too (`GLSprite::ProcessParticle`'s light and quad): the player's walk queues the particles in the
subsectors it reaches (`QueueParticle`), and once it is done `BuildQueuedParticles` derives them on
`features/jobs`' pool and appends them in the order they were reached (`scene/particles`). The queue keeps a copy of
what a particle reads of its sector (`ParticleSector`: light, colormap, floor plane, the real sector's light list), taken
as the walk hands it over, since a height transfer's sector is a fake flat that dies with its subsector; keeping the
pointer read a dead stack copy and crashed in `DeriveParticle` (DnD on Eviternity II's Boreas; scenario
`particlefakeflat`). A sprite's `ThingColor` (a particle's colour, a stencil
actor's fill), which GL's shader multiplies it by, is folded into its shading here and in the copy of GL's
sprite the check reads; without it every particle drew in its texture's white (scenario `particlecolor`).
Night vision's inverted monsters and items take GL's `TM_INVERSE` (`ComputeTextureMode`, scenario `lightamp`), and
`r_usecolorblending` blends an opaque fullbright additive sprite by its own colour (`ComputeColorBlending`,
scenario `colorblend`), as `gl_GetRenderStyle` does.

The rest of `GLSprite::Draw`'s translucent setup is `ComputeSpriteDrawLook`, which every sprite, model and
GL's copy for the check shade through (`CaptureSpriteShading`): a fuzzy actor under `r_fuzztype 0` is GL's
shadow, grey 0.2 at alpha 0.44 thinned by coloured fog over its distance, and additive and shadow styles fog
toward black. Its fog takes `Draw`'s `foglevel` (`ComputeSpriteFogLevel`), the sector's own light rather than
the sprite's, as Zandronum 3.3 and UZDoom fog a sprite: a `Bright` sprite, model or particle is lit fully and
still fogged as its room is, and only under black fog does its own light count (scenario `brightfog`). Every op `gl_GetRenderStyle` has no equation for (the shadow, a fuzzy decal's raw fuzz) blends
with its `DST_COLOR` / `ONE_MINUS_SRC_ALPHA` fallback, the projected decals' fuzz pass included. Before this a
spectre drew solid at the default fuzz type. A model whose actor is not in exactly `STYLE_Normal` loses the
faces `gl_RenderModel` culls (clockwise front faces, counter-clockwise on the HUD; `ComputeModelCull`, tested
against `gl_FrontFacing` in the shader), unless MODELDEF gives a world model `DONTCULLBACKFACES` (a HUD model
ignores it, as UZDoom's does); `FORCECULLBACKFACES` culls any model, in the world or on the HUD, whatever
its style, and wins over `DONTCULLBACKFACES`. A blended HUD model writes depth as GL's HUD step does. GL does
subtract a subtract-style model: `Draw` turns its style to fuzz only after setting the subtract blend.
A subtract sprite in coloured fog is drawn as GL draws it, in two pieces: the subtraction without fog,
then `CM_FOGLAYER`'s fog colour at the fog's opacity over it (`CaptureFogLayer`, texFlags 8192); before
this the backend subtracted the fog's colour. Scenarios `shadowstyles`, `hudmodelcull`, `modelcullflags`,
`hudforcecull` and `subtract`.

Models too (`modelbuild.cpp`): the actor's light and style as a single-band sprite's, the pose from
`computation/modelpose_compute` (`ComputeModelMatrix`, `gl_RenderModel`'s VSMatrix calls; the momentum,
inherited, spin, align and roll-against angles; `ComputeModelInter`, the frame blend), and each model's
surfaces from `FModel::FrameSurfaces`, captured through `CaptureModelSurface`. GL's own model path uses
the same pose and blend, so the two cannot drift. Standalone drew no solid models before this, since only
`RenderScene` draws GL's model list, and none in stacked views or mirrors (scenario `modelstandalone`).

The weapon too (`pspritebuild.cpp`, `computation/pspritequad_compute`): each layer below the targeter as
`DrawPlayerSprites` and `DrawPSprite` draw it, with the weapon light (software lighting's curve, the
brighten a fullbright layer gives, bright fog), the 3D floor band the eye is in, the style and alpha
`AlterWeaponSprite` leaves, the overlay offsets and bob, and the targeter; recorded into the 2D capture
where GL's quad was. The bob is `P_BobWeapon`'s, which steps once a frame (`r_frameSerial`), so the
weapon bobs alike whichever renderers draw the frame. With `cl_interpolateweapons` (Zandronum 3.3's,
on by default) the weapon and flash layers are eased from where they stood last tic to where they stand
now by the tic fraction (`computation/weaponease_compute`), each renderer keeping its own ease and starting it
afresh on a new body, so a respawned weapon does not slide in from where the dead one stood. The weapon's style and alpha
are `ComputeWeaponStyle`, sharing the sprites' fuzz, transsouls and alpha1 rules, and a fullbright layer's
colour is `ComputeFullbrightColor`; `StyleOf` and `RenderStyleOf` carry an engine style to them and back.
The weapon's own layers take its class's `WeaponScaleX` and `WeaponScaleY` (`features/decorate-uzdoom`), the height
growing up from the view's bottom as UZDoom's does; the targeter keeps Doom's 1.0 by 1.2.
`fua_psprite_check 1` compares the derived quads with GL's bit for bit (`fua_psprite_report`): about
54,000 frames with a weapon drawn across Freedoom MAP01 and MAP04 firing and the Whodunit maps, 0 differed. GL's own record
now carries a player-translated layer's colours and an additive layer's blend, which it dropped.

A weapon MODELDEF gives a model is a HUD model (`HUDModelLayer`): the layer's model frame captured over the
world, posed as `gl_RenderHUDModel` poses it (`ComputeHUDModelMatrix`, in eye space, then into the mesh with
`ComputeEyeToMesh`), in the layer's colour and light without fog, and drawn at the near end of the depth
range so the world never covers it, as GL draws it after clearing the depth buffer. Scenario `hudmodel` puts
a voxel box on the pistol: beside GL, standalone and without GL it covers the pixels GL's does.

`fua_sprite_check 1` derives every sprite and model beside GL's and compares the two bit for bit, every
vertex of a model surface included, matching an actor's pieces within one walk; `fua_sprite_report`
prints what differed and how many model surfaces were compared. It matched on about 1.6 million
actor-frames across AOW03, wdiex02, WDI01, WDI09, WDI18 and dbab04, with XY billboards, `r_spriteclip 2`
and `3`, `r_sprite_blend`, `r_fuzztype`, dynamic sprite lights, invulnerability and light amplification;
and with models on about 4.2 million more actor-frames and 103,000 model surfaces across the Whodunit
maps. In standalone the actors only a mirror or stacked view sees count as "only ours", since GL walks
neither there.

## The tic stream (`fua_dg_gpusprites`, on by default)

Most actors look the same through a tic except for where they stand and which way they face the camera, so the
backend builds those once a tic and lets the vertex shader do the per-frame part. `BuildTicSprites` derives the
swept actors at the tic's end into a second dynamic stream (`levelmesh::DynTicScope`), uploaded once a tic; the
shader turns each quad to the view, slides it back along the tic's move by the part of the tic not yet shown and
XY-billboards it (`hwrender::ComputeSpriteMotionCorners`, the same maths on the CPU for the pieces it cannot pack).
Only sprites the shader draws exactly as the CPU would enter it: a face sprite of one light band, not rolled, not
shifted by `A_SpriteOffset` (`ComputeSpriteOffsetShift` moves the CPU's corners), not a player, not bobbing, without an actor shader, a shadow or a fog layer, and either steady through the tic (the same
height, floor and ceiling at both ends, `ComputeSteadyAcrossTic`, so its clip lift and floor glow hold) or off a
glowing floor with its clip idle at both ends (`ComputeSpriteClipIdle`); models, particles, decals and the views of mirrors and stacked
sectors stay on the frame's stream. Each frame `SplitFrameSprites` keeps a tic sprite only where this frame's view
keeps it and picks the same rotation (`TicPieceHolds`), and derives every other actor exactly into the frame's
stream.

Its bindless slots are reserved when it is made; later frames only hold its distinct keys (`KeepReservedSlot`) while
the stream and the slot table stand (`hwrender::ComputeTicSlotsHeld`) and reserve the frame stream's pieces.

The stream is made again when it is stale (`frame/computation/ticstream_compute`): a new fill of the render copy,
any cvar set since (`CVarSetGeneration`, so a setting changed in a paused game's menu reaches it), another view
actor, or another fixed colormap. A camera texture's view keeps it and its pass draws none of it
(`hwrender::ComputePassDrawsRun`), since that view derives its own actors.

Tools (dev-mode): `fua_dg_ticstats` prints the stream's pieces, those shown, the actors derived for the frame, the
tic runs a camera pass drew, the times it was made and the fill; `fua_dg_gpuview` draws only the actors it may carry,
or only the rest; `fua_debug_holdtics` and `fua_debug_steptic` hold the game between tics, `fua_debug_ticfrac`
pins the fraction, `fua_debug_viewyaw`/`viewdx`/`viewdy` move the view of a held tic and `fua_debug_fracs` prints
the fractions drawn. Scenario `gpusprites` draws a held tic both ways from five cameras at five fractions over
five maps (motion, terrain and clip, fog and styles with a mirror, models, a camera screen), changes settings
while the tic is held, then runs tics and holds the stream to one make a fill with no tic run in a camera's pass.
Scenario `netgpusprites` holds a netgame client's tic stream to its CPU path on a still scene of corpses, those on a
glowing floor carried as steady, on joining, after its own `reconnect` and after the server restarts the map.

## In-engine hooks

- `features/frame/standaloneframe.cpp`, the sprite sweep: `BuildSprites` for the actors in view, derived in
  chunks on `features/jobs`' pool (a model, or a sprite whose material is not made yet, on the main thread)
  and appended in sweep order, or one at a time with a check on; `BuildSprite` for each actor a stacked
  view's or mirror's walk reaches; `QueueParticle` for each particle the player's walk reaches, and
  `BuildQueuedParticles` as its `WalkHooks::walked`; with the tic stream on, `BuildTicSprites` when it is stale
  and `SplitFrameSprites` every frame instead of `BuildSprites`.
- `c_cvars.cpp` `FBaseCVar::ForceSet`: counts every cvar set (`CVarSetGeneration`), which makes the tic stream stale.
- `features/gameloop/loop.cpp`: `fua_debug_holdtics` and `fua_debug_steptic`; `r_utility.cpp` and
  `features/frame/playerview.cpp`: `fua_debug_ticfrac` and the held view's nudge; `features/hwrender/diligent`
  `dgdynamic.cpp`, `dgupload.cpp`, `dgviews.cpp` and `dgscene_glsl.h`: the tic region, its slots, the view the
  shader turns it to, and the shader.
- `features/sidebyside/glchecks.cpp`: GL's sprites, models and weapon as GL reports them, for the checks.
- `features/levelmesh/flatmesh.cpp` `RegisterSprite`: `NoteGLSprite`, GL's piece for the check, and the
  `ThingColor` fold.
- `features/levelmesh/modelmesh.cpp`: `ModelPieceLook`, a model's look for GL's capture and ours;
  `CaptureModelSurface` hands each piece to the listener `spritebuild.cpp` installs (`HearModelPiece`),
  which notes GL's surfaces for the check (`NoteGLSprite`) and holds a checked derived model's
  (`NoteDerivedSprite`). A sprite's frame is `features/materials/spriteframe`, and the dynamic light on it
  `features/levelmesh/pointlight`.
- `gl/models/gl_models.cpp` `gl_RenderModel` and `gl_RenderFrameModels`: `ModelPoseFor` with
  `ComputeModelMatrix`, `NextModelFrame`, each slot's surfaces and blend from `ModelSlotSurfaces`, and
  whether to cull from `ActorModelCull`.
- `features/models/md2model.cpp`, `md3model.cpp`, `voxelmodel.cpp`: `FrameSurfaces`, each model's
  surfaces worked out without GL and drawn from.
- `r_data/sprites.cpp` `R_InstallSprite`: a frame missing rotations is warned and drawn with its first
  (`ComputeFirstRotation`), where it was fatal.
- `features/frame/playerview.cpp` `RenderPlayerView`, every frame the backend draws: `CheckFrameSprites` after
  the scene, then `BuildPlayerSprites`, `BuildTargeterSprites` and `CheckFramePSprites`.

The render settings it reads (`glset`, `gl_fixedcolormap`, `currentmapsection`, `getExtraLight`) are
`features/rendersettings`'; GL's sprite cvars (`r_spriteclip`, `r_sprite_blend` and the rest) are still GL's.
Models are `features/models`: the loaders, MODELDEF and each model's geometry, which `CaptureModelSurface`
lerps on the CPU.
