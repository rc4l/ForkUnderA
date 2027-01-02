# features/gamecopy

What the renderer reads of the game, copied in the handoff once a tic, so a frame drawn while the next tic runs
never reads what that tic is changing.

- `fields.h` is the one declaration: each `ZX_COPY_FIELD(kind, name, ...)` line is a field the renderer reads,
  and from that line come the copy's struct, its fill, the comparison that tells it changed, its blend between
  two tics, its hash and its dump, `fua_copy_check`'s comparison against the live game, and the boundary
  tripwire's pattern for reading it live. `ZX_ACTOR_FIELD` and `ZX_ACTOR_DERIVED` lines declare an actor
  record's members, copied or worked out by the fill.
- Map structures keep their copy beside the live fields (`sector->rc`, `side->rc`, ...), so the renderer walks the
  same pointers and reads `rc`; actors are copied as records (`actors.h`), in thinker order and linked per sector
  in thinglist order, so the renderer holds no live actor. The links come from what the walk of the actor list
  notes of each actor's chain (`computation/actorchains_compute`), and every sector's chain is walked only when a
  chain's head is not in the list. Records no live actor holds come after them from the source a higher feature
  installs with `SetExtraActorSource` (`features/effects`) and from `ActorsAcrossPortals` (`portalactors.cpp`, an actor standing across a portal), each first in its sector's chain with an id from
  `NextSerial`.
- A line whose alpha, special or drawing flags change marks its sides changed as it is taken
  (`computation/linereshape_compute`), since the level mesh rebakes a wall only for its side's or sector's
  change; ZDCMP2's forcefield faded out by `TranslucentLine` kept the alpha it was first baked with.
- `select.h`: code that reads either the live structures or the copy takes a `Sel`, `LiveSel` for the live
  structures (the fake flats' live entry points) or `CopySel` for the backend's copy.
- `PlaneSerial`: another number whenever any sector's planes in the copy changed. The wall bake works a vertex's
  heights out again when they are from an older one (`vertex_t::rcHeightsAt`), where every moved plane used to mark
  each vertex it and its 3D floors' sectors touch.

## In-engine hooks

- `r_utility.cpp`: `R_SetupFrameFromRecord` sets a view up from a record alone (GL's `R_SetupFrame` takes an actor
  and also moves the live game and bumps `validcount`); the copied light lists and height transfers set the blend;
  `R_ClearPastViewer` works by id; `FRenderer::RenderCameraRecord` draws a camera texture from a record.
- `d_main.cpp` `D_PrepareDisplay` and `features/gameloop/loop.cpp` `AfterTic`: `FillMap` between tics.
  On a client it fills again when a server packet was applied since (`features/net-client` `CopyPackets`,
  `ComputeFillDue`), where it filled every frame, comparing the whole map each time. A packet of sounds alone is
  not counted (`ComputeCommandChangesCopy`): a snapshot server's small reliable packet ahead of each tic's chunks,
  parsed in a frame of its own, had made 2.5 fills a tic of 2 for a whole session.
- A sector change the fill takes bumps `rcShape`, `rcPlacement` or `rcLook`, which the level mesh's caches key on; a
  plane a joining client is sent after its level baked reaches the mesh only that way. Scenarios `netonetime` and
  `singlereload` judge the pictures after a reconnect, a late join and a reload of the same map.
- `BlendMap` bumps a polyobject's sides' `rcShape` when a frame's blend moves its vertices, as a wall scroll's
  blend does, since the mesh bakes polyobject walls from them; without it every frame of a tic drew the tic's
  first, while the walk clipped against each frame's blend (scenario `polyobjseam`).
- `features/gameloop/loop.cpp` `Playsim`: `ScanAtTicEnd`, the sectors, sides and lines the tic changed found on the
  thread that ran it against the states the copy last took (`g_sectorTaken`, `g_sideTaken`, `g_lineTaken`), so the
  fill compares only those, what the frames blended and what they marked seen (`computation/prescan_compute`). A
  main-thread change to game data made beside the tic (`features/handoff/effects.cpp` `EffectsRun`) or a new level
  turns the fill back to the whole map. The same scan lists the actors in thinker order with each sector's links,
  the light lists that changed, the sides holding decals and the seen bits that changed; the actor list and light lists are taken only
  when no thinker or actor joined or left a list since (`actorlists.h` `NoteActorLists`, called from
  `p_maputl.cpp` `UnlinkFromWorld` and `LinkToWorld` and `p_user.cpp`'s prediction restore, and `NoteThinkerLists`,
  from `dthinker.cpp` `FThinkerList::AddTail` and `DThinker::Remove`), since the medals ticked after the playsim
  spawn icons. A fill without that list keeps the last fill's while no thinker joined or left a thinker list
  (`ComputeActorListKept`), reading each actor's sector chain again across the pool instead of walking the thinkers.
  Every actor list is read from arrays mirroring the thinker lists in their order (`computation/thinkerorder_compute`,
  kept by `NoteThinkerAdded` and `NoteThinkerRemoved` from `dthinker.cpp` `FThinkerList::AddTail` and
  `DThinker::Remove`, each thinker holding its place in `dthinker.h` `DThinker::rcOrderBucket`/`rcOrderSlot`), whose
  loads do not wait on each other as a walk down the lists' links does; `fua_copy_prescan_check` holds the arrays to
  the lists on every fill.
  The scan's sector and line compares and its actor list are split across the pool of
  the thread scanning (`scanpool.h` `ScanPool`): on the game thread its own (`features/jobs` `TicPool`), which
  leaves the frames' pool to them. Each chunk gathers into a part of its own and the parts are joined in order
  (`features/jobs/computation/joinparts_compute`, `ComputeOrderChunks`), so every list is the
  one a single thread makes; the few actors with no id get theirs after the join, in thinker order.
  The actor records are taken across the job pool. A netgame client whose tics run inline makes no scan
  (`ComputePrescanWanted`): its fill never trusts one, so a scan there only held its frames back. A client whose tics
  run on the game thread (`fua_client_gamethread`, the default) scans and trusts the map half
  (`ComputeMapScanUntrusted`), not the actors' while ghost mirrors are relinked at each fill
  (`ComputeActorScanUntrusted`); a server write it parses after the scan (`features/net-client` `NoteMapWrite`, the
  stamp's `mapWrites`) voids that fill's trust, as does any change noted since (the stamp's `notes`), which an actor the
  parse spawns may make (scenario netskyboxwall) and a map reset does (`NoteMapLoaded`, scenario netresettotals), and any server
  packet it parses after the scan (`CopyPackets`, the stamp's `packets`) voids the actors' half and its pre-taken
  records, since a legacy command sets an actor's state or moves it. Its fill lists the changed
  sectors, sides and lines and the sides holding decals from their logs itself, as a tic's end does
  (`ComputeFillListsNoted`). It fills on almost every frame a server packet reaches (`ComputeFillDue`).
  The same scan then takes the actor and light records into second sets on the scanning pool (`PreTakeActors`,
  `lights.cpp` `PreTakeLights`), which a fill whose actor list the scan made swaps in, telling each actor its record
  and each light its target's record there, and taking the medal icons the main thread moved again
  (`RetakeIcons`). It takes the floor and ceiling marks (`decals.cpp` `PreTakeFlatDecals`) too, which that fill
  swaps in, and `fua_copy_prescan_check` holds them to the live ones (`CheckPreTakenMarks`). A change to the console player's camera or cheats since, which a record reads, turns it back to
  taking them (`ComputePreTakeUsable`); `fua_dev_copy_pretake 0` always does. On Complex Doom this took a Vulkan
  tic frame's handoff from 1.3 ms to 0.4 ms.
- `fua_copy_prescan_check` holds each fill to the whole-map scan that the tic's end scan or a client's logs spared
  it, a sector, side or line the slice found changed with no note counted as missed (`fuactl fixture prescancheck`, with tics on the
  game thread), and each swapped-in actor and light record to one taken then (`CheckPreTaken`,
  `computation/lightrecord_compute`). Every client of `fuactl`'s netplay scenarios runs with it on (`fillMisses`).
- Sectors, sides, lines and the sides' decals are not compared whole at a tic's end or a client's fill. They are
  noted where they change (`computation/changelog_compute`), each kind in a log of its own (`NotedKind`):
  - `r_defs.h`: every `sector_t` and `side_t` setter calls `NoteChanged` (`NoteSectorChanged`, `NoteSideChanged`),
    as do `p_sectors.cpp` `SetColor` and `SetFade`. A pointer outside the map's arrays, as `p_trace.cpp`'s dummy
    sector or `p_xlat.cpp`'s stack lines, is not noted.
  - The code writing copied fields directly calls `NoteChanged` after the write: a sector's `special`, `Flags`,
    `MoreFlags`, `FogDensity`, `reflect`, glow and light (`p_spec.cpp`, `p_lights.cpp`, `p_plats.cpp`,
    `p_floor.cpp`, `p_lnspec.cpp`, `fogdensity.cpp`, `a_skies.cpp`, `a_waterzone.cpp`, `a_returnzone.cpp`,
    `sectorglow.cpp`, `ghostactor.cpp`), and a line's `flags`, `special`, `args` and `Alpha` (`p_lnspec.cpp`,
    `p_acs.cpp`, `p_spec.cpp` `P_ActivateLine`, `p_map.cpp` `P_UsePuzzleItem`, `p_doors.cpp` `DAnimatedDoor`,
    `a_strifeitems.cpp`, `levelmesh.cpp` `fua_make_mirror`). A side's are `p_spec.cpp`'s scrollers setting
    `WALLF_NOAUTODECALS` and `cl_main.cpp`'s `SetSideFlags`.
  - `cl_main.cpp` `CLIENT_FindSectorByID` and `CLIENT_FindLineByID`, which every server command naming one looks it
    up through, note it, so a client needs no note in each handler; `seen.cpp` `SetLive` notes what it marks seen.
  - `g_shared/a_decals.cpp` `StickToWall` calls `NoteDecalSide`, which keeps the side listed until its last decal goes.

  The scan compares only what was noted since the last fill, plus a slice of `kVerifySlice` items of each kind
  compared whole.
  - A change nobody noted is still taken within a few seconds, and counted in `copy/sectors_untracked`,
    `copy/sides_untracked` and `copy/lines_untracked`, which should read 0.
  - A level's start compares everything, and `p_saveg.cpp` `P_SerializeWorld` after a load and `g_game.cpp`
    `GAME_ResetMap` call `NoteMapLoaded`, since they write the map without the setters. Their next scan therefore
    compares every sector, side and line and finds every decal.

  On Sunder MAP11 the side compare had been 5.4-7.2 ms of a tic, with 65,929 sides of 624 bytes.
- Three things are kept from fill to fill and read again only where they changed, which `fua_copy_prescan_check` holds
  to the live game after every fill (`CheckKept`, `CheckSeen`; scenario `copykept`):
  - Each subsector's light list (`lights.cpp`, `computation/lightlists_compute`). `a_dynlight.cpp` calls
    its `LightLinkListener`, here `NoteLightLinked`, where a light's node joins or leaves a list. The tic's end reads the lists noted into runs of
    their own (`ComputeStageLists`), since frames still read the kept ones, and the fill takes those
    (`ComputeTakeStaged`), or reads them itself when it does not trust the scan. The lists name a light by its slot
    (`dynlight.h` `ADynamicLight::rcSlot`, `features/dynlights/computation/lightslot_compute`), which stays the same as
    other lights come and go; `LightAt` finds the record a slot has in this fill. `copy/light_lists_changed` counts
    the lists read again.
  - Each sector's sky viewpoints (`FillSkyBoxes`), looked up again for the sectors noted since the last fill, and for
    all when the level's default moved. Every write goes through `sector_t::SetSkyBox`, which notes the sector, as does
    `DObject::StaticPointerSubstitution`; a write that did not would leave a freed viewpoint in the copy. Their record
    indices are looked up once for each run of sectors sharing one and written only where the index changed
    (`computation/indexruns_compute`).
  - The subsectors' seen bits (`seen.cpp`). Only the frames' marks and a load set the live ones, so they are read
    whole only after `NoteMapLoaded`.
- `actor.h`: `AActor::rcListed`, an actor's place in the list the tic's end made.
- `features/postprocess`: `SetDrawnShaders`, installed at startup, hands it the copied shader state and the copy's
  level time, since it sits below this feature.
- `features/frame/playerview.cpp`: `BeginRecordViewpoint`, and the camera textures from `CameraTextures`.
- `p_effect.h`: guarded, and `ActiveParticles` declared for the particle copy.
- `features/gamecopy/gamecopy.cpp` `InitLevel`: room for the level's new textures and translations
  (`FTextureManager::ReserveHeadroom`), so the arrays a frame reads do not move during a tic.

- `d_main.cpp` `D_Display`: `FillMap` and `CheckBeforeViews`, after the server's early return, then `PoseFrame`.
- `features/frame/playerview.cpp` `BeginPlayerFrame`: `NoteShownPlayers`, where the frame shows each
  player, which `features/net-snapshot` keeps for the next move command.
- A frame's pose (`SetFramePoseSource`, `PoseRecord`, `computation/framepose_compute`): once per drawn frame, inline or
  beside a tic, on the main thread after any fill and before the views, the source features/net-snapshot installs may
  place records it names by the index and id it took at the fill. A pose sets a record's place and angle with its
  tic-start ones equal, so the frame's blend leaves it there, and redoes its cull point. Its animation, sector and
  sector links stay the fill's, and the next fill takes every record from the live actors again. The source reads
  only what the game thread does not write during a tic, never a live actor. With `fua_copy_check` on there is no
  pose, since that check holds every record to its live actor. `copy/frame_pose` times it and `copy/posed` counts
  the records posed.
- `r_utility.cpp` `R_SetupFrame`: `BlendMap` and `CheckAfterInterpolation` after `DoInterpolations`.
- `r_utility.cpp` `R_InterpolateView`: a frozen level and a game mode's end-of-level pause from the copied level
  (`flags2`, `endLevelDelay`).
- `features/frame/levelrenderer.cpp` `PreprocessLevel`: `InitLevel`.
- `features/frame/levelrenderer.cpp` `CleanLevelData`: `ForgetLevel`, so the full console a level is freed for (endgame, a client leaving) fills nothing from it. Scenario `endgame`.
- `r_data/r_interpolate.cpp`: each interpolation's `CopyForRender` adds its blend.
- `r_defs.h`: the `rc` state on sectors, sides, lines and vertices and their change counters.
- `actor.h`: `AActor::rcRecord` (its record, written between tics only) and `BobOffsetAt`.
- `players.h`: each player's record and each view source (a player's camera or a camera texture's viewpoint)
  with the quakes shaking it, where the chase camera stands from it, and the weapon style its inventory gives.
  `r_utility.cpp` `R_SetupFrame` sets a view up from these and names its camera (`SetViewCamera`); the
  view setup, FOV, screen blend and weapon read them too.
- Game code split so the fill can take what it works out: `p_pspr.cpp` `P_WeaponBobInputs` and `WeaponBobFrom`,
  `v_blend.cpp` `V_PlayerBlendLayers` (the screen blends one by one, added again by `AddScreenBlend`), and
  `g_shared/a_quake.cpp` `FQuakeState` with `StaticGetQuakes` and `StaticQuakeIntensities`, so a frame sums
  the quakes at its own point through the tic.
- `fua_copy_monsters` prints where each living monster, a client's mirrors too, stands and between which places the last copied tic draws it.
- `fua_copy_check` ignores the seen bits the walks set on the live map (`ML_MAPPED`, `SECF_DRAWN`); `fua_seen_count`
  counts them, which `fuactl fixture seencheck` holds above zero on Vulkan alone. While it is on, a view GL does not
  draw moves the live game too (`CopyCheckOn`), so the blends are still held to the interpolations.
- Every actor gets an id at its first fill (`AActor::rcSerial`, `computation/serial_compute`), never reused, which
  the renderer's caches key on (the view interpolation, the camera change, the damage tint, light links);
  `RecordById` finds one, counting a miss in `copy/stale_ids`. `CopyTic` and `CopyLevel` say what the copy is of.
- `xfloors.cpp`: each sector's 3D floors and light list copied into `extsector_t::rcXFloor`, their planes, textures
  and light levels pointed at the copy's (`computation/memberindex_compute`), the colormaps their `GetColormap` gave
  kept beside them, and blended with their models' planes. After a level's first fill and blend, only the sectors
  reading a sector the fill took or the frames blended are copied again, and only those following a plane the blend
  moved are blended (`computation/groupindex_compute`; `fua_copy_prescan_check` copies the rest and reports any that
  changed). The copies are made across the lanes, except a sector whose 3D floors mix fog into their colormaps
  (`computation/mixcolormap_compute`), since that lookup adds to a shared list. `GetPlaneLight` and `HeightSecOf` read them.
- `lights.cpp`: every dynamic light and each subsector's light list, its links kept until a relink changes them
  (each record holds its carrier's record index, `targetRecord`, for the backend's per-pixel model lights),
  (`rcLinkGeneration`); the records are taken across `features/jobs`' pool, each lane writing only its own, as the
  actors are. The subsector lists walk only the subsectors the lights touch (`computation/lightlists_compute`), not
  every subsector. A light's links are read from `rcLinked`, what its last relink linked, by
  `features/dynlights/computation/linkids_compute`, not by chasing its nodes; the lists still chase them, since
  that walk is what brings the nodes into cache for the lists' own.
- `particles.cpp`, `decals.cpp`: the particles with their subsector lists, and each side's wall decals.
- `tintsubject.cpp`: features/damage-tint's game half, read into each actor record: how much a sector hurts (features/sector-damage)
  and whether an actor's floor hurts it unprotected (`TintSubjectOf`).
- `level.h`: the level's clocks, flags, sky scroll, fog and skies (`ZX_LEVEL_FIELD` lines in `fields.h`).
- `seen.cpp`: the seen bits the walks mark, kept by the renderer and merged into the live map before each tic
  (`ApplySeen`) and at each fill (`MergeSeen`), which also takes back what a load or reset changed. The tic's end
  reads every subsector's bit, but a sector's or line's only when its own scan found it changed since the last
  fill (`computation/seenmerge_compute`), since the rest still hold the bits that fill took. A fill with no scan,
  as every client's is, reads every subsector's bit too, and a sector's or line's only when its own whole compare
  found it changed (`TakeChangedSeen`, `ComputeSeenSource`).
- `polyobjs.cpp`: each polyobject split along the level's BSP where a frame draws it, as UZDoom relinks an
  interpolated polyobject, and where the tic left it only once a frame draws it there. A polyobject turning is drawn
  away from there in nearly every frame, and linking Ar Luminae's 21 anew for it took 0.31 ms of each tic (counter
  `copy/poly_split`, scenario `polyobjhidden`); moving the tic's BSP vertices instead left the halves of a door that
  met that tic as one wall, and the walk culled what showed between them (scenario `polyobjseam`). Splitting
  (`PO_SplitByPartition`, shared with linking) tests a node against the box round the segs and sorts them one by one
  only where the box meets the partition (`computation/polysplit_compute`).
  A subsector's polyobject BSP is built by the first visibility walk to enter it, on that walk's lane
  (`features/jobs` `LaneOnce`), and kept until its parts change (`computation/polyparts_compute`), so polyobjects
  turning out of sight cost their split alone. Every one on the map was built each tic and again each frame, 4.4 ms a
  frame and 2.3 a tic on Ar Luminae's 21 (scenario `polyobjhidden`, counter `copy/poly_built`).
  It is built with few splitters tried (`FNodeBuilder::BuildMini`'s `quick`), which took Ar Luminae's largest from
  0.89 ms to under 0.1 while another lane waited for it.
  A wall whose cut would be merged into its own end stays whole on the side it mostly lies on
  (`computation/polycut_compute`, hooked in `nodebuild.cpp` `SideOfSeg`). The builder merges points within 6/65536 of
  a unit, and its guard only looked at cuts in the first or last thousandth of a wall, so a shorter one was cut into
  itself until the lane's stack ran out (scenario `polyobjsliver`). `CreateNode` also stops a polyobject BSP at a depth
  (`ComputeMaySplit`). UZDoom's builder has the same guard; a map's own nodes are built as before.
- What frames blend is gathered from the live interpolations on `features/jobs`' `BesidePool` while the fill's other
  steps run (`BeginBlendGather`), and the sectors and sides the fill takes are taken across the lanes.
- `BlendMap` blends the moving planes on the lanes, sorted by sector at the fill so that each chunk holds whole
  sectors (`features/jobs` `ComputeRunStart`), and then the 3D floors that follow them, each writing its own sector's copy.
- Sky viewpoints (`SkyBoxOf`, `DefaultSkyBox`) and camera textures (`CameraTextures`) are records too.

<!-- boundary:begin (python3 tools/boundary_tripwire.py --doc writes this section) -->
## What crosses the boundary

Generated from the field tables and the `ZX_SEAM` declarations; do not edit by hand.

Copied by `features/gamecopy/fields.h`:

- actor: `x`, `y`, `z`, `PrevX`, `PrevY`, `PrevZ`, `velx`, `vely`, `velz`, `angle`, `PrevAngle`, `pitch`, `roll`, `PrevRoll`, `sprite`, `frame`, `scaleX`, `scaleY`, `RenderStyle`, `renderflags`, `renderflags2`, `alpha`, `Translation`, `flags`, `flags2`, `flags3`, `flags5`, `state`, `tics`, `radius`, `renderradius`, `height`, `floorclip`, `floorz`, `ceilingz`, `Speed`, `Sector`, `fua_material`, `fua_materialSlot`, `subsector`, `reactiontime`, `health`
- actor, worked out by the fill: `who`, `viewHider`, `id`, `type`, `target`, `nextInSector`, `shownSprite`, `shownScaleX`, `shownScaleY`, `visible`, `isPlayer`, `playerIndex`, `inventory`, `cameraIcon`, `bobPosition`, `bobStrength`, `fillcolor`, `attackRadius`, `attackHeight`, `attackRise`, `attackSides`, `playerBody`, `tintActive`, `tintTexture`, `modelFootprint`, `modelReach`, `spriteOffsetX`, `spriteOffsetY`, `viewYaw`, `viewPitch`, `viewRoll`, `absViewAngles`, `leans`, `spriteAngleLock`, `spriteAngle`, `spriteRotation`, `halfTurned`, `reversed`, `prevPitch`, `prevScaleX`, `prevScaleY`, `prevAlpha`, `lightLevel`, `addLightLevel`, `visibleStartAngle`, `visibleEndAngle`, `visibleStartPitch`, `visibleEndPitch`, `angledRollOffset`, `changedModels`
- decal: `LeftDistance`, `Z`, `ScaleX`, `ScaleY`, `Alpha`, `AlphaColor`, `Translation`, `PicNum`, `RenderFlags`, `RenderStyle`, `Sector`
- flatdecal: `ContactX`, `ContactY`, `ContactZ`, `Normal`, `Travel`, `AnchorSector`, `AnchorPlane`, `AnchorOffset`
- level: `time`, `maptime`, `flags`, `flags2`, `skyspeed1`, `skyspeed2`, `fadeto`, `outsidefog`
- level, worked out by the fill: `sky1`, `sky2`, `endLevelDelay`, `freeSpectate`
- line: `flags`, `special`, `Alpha`, `args`, `portaltransferred`, `portaldest`, `portalalign`
- player: `viewz`, `playerstate`, `cheats`, `bSpectating`, `extralight`, `fixedcolormap`, `fixedlightlevel`, `DesiredFOV`, `FOV`, `centering`, `MinPitch`, `MaxPitch`, `timefreezer`, `BlendR`, `BlendG`, `BlendB`, `BlendA`
- player, worked out by the fill: `who`, `number`, `mo`, `camera`, `lightPower`, `hasWeapon`, `weaponFOVScale`, `weaponType`, `weaponYAdjust`, `weaponModels`, `hudModel`, `bobIn`, `layers`, `screenBlend`
- sector: `planes`, `floorplane`, `ceilingplane`, `ColorMap`, `FogDensity`, `special`, `lightlevel`, `MoreFlags`, `Flags`, `reflect`
- side: `textures`, `Light`, `Flags`
- vertex: `x`, `y`

Seams:

- `copy/blend` (Main), `features/gamecopy/gamecopy.cpp`
- `copy/fill` (Handoff), `features/gamecopy/gamecopy.cpp`
- `copy/seen` (Handoff), `features/gamecopy/seen.cpp`
- `font/load` (Main), `v_font.cpp`
- `gc/collect` (GameData), `dobjgc.cpp`
- `gc/full` (Handoff), `dobjgc.cpp`
- `gc/object` (GameData), `dobject.cpp`
- `gc/tic_collect` (GameData), `dobjgc.cpp`
- `handoff/after_tic` (Handoff), `features/gameloop/loop.cpp`
- `handoff/before_tic` (Handoff), `features/gameloop/loop.cpp`
- `handoff/effects` (Handoff), `features/handoff/effects.cpp`
- `handoff/hud_record` (Handoff), `features/gameloop/hud.cpp`
- `handoff/snapshot` (Handoff), `features/handoff/snapshot.cpp`
- `handoff/ticker_begin` (Handoff), `features/gameloop/loop.cpp`
- `handoff/ticker_end` (Handoff), `features/gameloop/loop.cpp`
- `net/launcher_reply` (Main), `features/federated-server-registry/sv_serverregistry.cpp`
- `net/parse` (Main), `cl_main.cpp`
- `net/receive` (Main), `network.cpp`
- `net/send` (Main), `network.cpp`
- `net/server_tick` (Main), `sv_main.cpp`
- `render/flush_textures` (Main), `features/hwrender/diligent/dgpipelines.cpp`
- `render/pairasks` (Main), `features/hwrender/diligent/dgpipelines.cpp`
- `render/scene` (Main), `features/hwrender/diligent/dgscene.cpp`
- `render/slot_report` (Main), `features/hwrender/diligent/dgpipelines.cpp`
- `render/upload` (Main), `features/hwrender/diligent/dgupload.cpp`
- `sky/map` (Main), `r_sky.cpp`
- `sound/channels` (GameData), `s_sound.cpp`
- `sound/deferred` (Handoff), `s_sound.cpp`
- `sound/music` (GameData), `s_sound.cpp`
- `texture/glow_color` (Main), `features/materials/textureinfo.cpp`
- `texture/grow` (Idle), `textures/texturemanager.cpp`
- `tic/playsim` (GameThread), `features/gameloop/loop.cpp`
- `translation/palette` (Main), `features/materials/translationpalette.cpp`
- `translation/player` (Main), `r_data/r_translate.cpp`
- `wad/read` (Main), `resourcefiles/resourcefile.cpp`
- `wad/read` (Main), `w_wad.cpp`
- `wipe/randoms` (Idle), `features/wipe/wiperandoms.cpp`

Handed to the handoff, by helper:

- `AskMainFor`: `botcommands.cpp`, `features/acs-keyinput/keyinput.cpp`, `features/change-model/changemodel.cpp`, `p_acs.cpp`, `v_font.cpp`, `v_video.cpp`
- `QueuePrint`: `c_console.cpp`
- `QueueUI`: `g_game.cpp`, `s_sound.cpp`
- `QueuedBesideTic`: `features/postprocess/postprocess.cpp`, `features/video-scale/videoscale.cpp`, `features/view-fog/viewfog.cpp`, `s_sound.cpp`
- `QueuedForHandoff`: `am_map.cpp`, `c_console.cpp`, `features/music-cache/musiccache.cpp`, `menu/menu.cpp`, `r_data/r_translate.cpp`, `r_sky.cpp`, `r_utility.cpp`, `s_sound.cpp`
- `RunOrQueue`: `features/actormaterials/actormaterials.cpp`, `features/wad-folders/zx_wadfolders.cpp`, `p_conversation.cpp`, `p_user.cpp`
- `RunOrQueueFor`: `c_cmds.cpp`, `features/config-import/zx_configimport.cpp`, `features/hwrender/diligent/dgdiag.cpp`, `features/hwrender/diligent/dgtexture.cpp`, `features/portals/portalcross.cpp`
<!-- boundary:end -->
