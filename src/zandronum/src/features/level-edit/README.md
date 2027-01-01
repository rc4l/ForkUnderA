# features/level-edit

The map's geometry changed by ACS: vertices, lines and sectors moved, lines split, sectors and 3D floors added, pits dug, and what was added removed again (`fua_` functions 24193-24206). Modder
reference: [`docs/modding/acs/Changing_the_level.html`](../../../../../docs/modding/acs/Changing_the_level.html).

- **Two steps.** A call checks its change against `MapModel`, a copy of the map's vertices and lines, and makes it there at once. `Commit`
  takes the model over into the map between tics (`AfterTic`), when neither a tic nor a frame reads it. A tic's changes share one commit.
- **What can be removed**: only what a script added. `RemoveVertex` joins a split line's two parts again, and `RemoveSector` takes the sector's lines,
  vertices, tag and running effects away (`leveltake`). Their slots serve the next addition.
- **Sectors in the void**: `AddSector` where no sector is makes one with one-sided walls, `outside`, like the sector of the nearest wall. It is a map
  section of its own (`JoinMapSections`), so nothing in the map sees it.
- **3D floors** (`ModelFloor`): the model lists each by its sector, control sector and engine flags, the map's own from its start. `Add3DFloor` and `Remove3DFloor`
  change the list, `AddSector` copies those of the sector it is in, and `leveltake` hands each change to `P_Attach3DFloor` and `P_Detach3DFloor`.
  `ComputeFloorKind` makes the flags for these and for `Sector_Set3DFloor`.
- **Pits** (`MapModel::Dig`): `ComputeDigPlan` cuts the blast's outline and the walls there where they meet, says what is on each side of every piece after, and
  leaves out the walls between pieces of one pit, so pits that meet are one sector or several by the `FUA_DIG_` flags (`DigFlag`). An outline too near a corner is tried again a little
  turned and smaller. `DigRecord` keeps each pit's digs, each once however many of its parts have it, and `ComputeDigDepth` reads its depth from them by the rule. One `Change::kDig` tells the tree and `leveltake` which lines have
  other sectors on their sides. Only clipping (`kDigClip`) puts a pit beside the map's own walls, which then stay when it is filled in (`MapModel::Fill`).
- **Uneven pits** (`MapModel::DigRough`): `ComputeRoughPolygon` draws the outline's corners in, and `ComputeLumps` says where the floor is deeper or less deep, all by one seed. Each lump is dug as
  a piece of the hole alone (`Blast::only`) and keeps the hole's digs, so it is no blast of its own to a later one.
- **What is refused** (`MapModel::Fits`): a line that would newly cross or touch another, jump over one that stays, or get shorter than a
  unit. So a sector never leaves the one round it, and the node builder never gets lines that cross.
- **Commit** makes again only what the changed lines touch (`CommitPatch`), so its cost follows the change and not the map:
  - The BSP tree's parts round the change (`LocalTree`), into the nodes, subsectors and segs those parts gave back or `MakeRoom` left spare.
  - A group of sectors that moves whole (`MoveWhole`) is checked by its outer walls alone, and its inside is parted once (`LocalTree::Shape`) and then only put where
    the group went, also after it stood. `m_exact` keeps where each corner really is, so a car that goes round for hours keeps its shape.
  - What of the group no partition from outside cuts is a core (`LocalTree::Core`): its nodes and subsectors stay as they are and only go along
    (`LevelPatch::carried`), so only what lies round it is made anew. The level's own partitions along a line that moves would cut one all the way,
    so each is known by its line (`NamePartitions`) and gives way once.
  - The changed lines' blockmap cells, their sectors' BSP grid cells and sound origins, and the actors and lights that stand there.
  - The renderer's level data, the frame's copy, the static mesh and the visibility walk, each from the same `LevelPatch` (`features/level-patch`)
    (`FLevelRenderer::PatchGeometry`). The mesh bakes the changed walls and flats at its next sweep, over their old ranges where they fit.
  - A wall that only moved or turned, and the flats of a core, are not baked: their vertices are put where they went (`PlaceSide`, `PlaceFlats`, on idle lanes,
    `meshmove_compute`) and those alone are sent. A piece that comes takes a place in the scene buffer that one of its material and size left (`SpareSlots`).
  - Everything points at the same `line_t`, `side_t` and `sector_t` as before.
- **The whole level** is made again, as a load does (`CommitWhole`), when a save is loaded or a part can't be made. The renderer's data alone is, on a map
  with stacked sectors or polyobjects or for a mirror, a horizon line or either end of a line portal. `leveledit/renderer_whole` counts those.
  - New lines, sides and sectors go in slots the load keeps free (`kSpareLines`, `kSpareSides`, `kSpareSectors`), so no array moves.
  - The vertices do move, into a new array: the map's own keep their indexes, and those the node builder makes come after them.
  - The game and the renderer share one tree, whatever nodes the map came with.
  - The map's REJECT table is dropped, since it holds for the map's own walls alone.
- **Actors** on a moved sector's floor or its solid 3D floors go with it, but those under a slab on ground level with the rest stay (`IsSlab`). A wall pushes those in its way ahead of it (`levelpush`, `ComputePush`), and each pushes the ones it
  meets in turn. One with no room ahead goes to the nearest spot that fits it (`ComputePushSpots`).
- **What goes along** with a moved sector (`levelfollow`): the sectors inside it (`MapModel::SectorsWithin`), the flats' pictures (`ComputeFollowedFlat`), slopes
  (`ComputeFollowedSlope`) and the 3D floors shown in it. A 3D floor takes its picture from its control sector, which stays, so each `F3DFloor` has how far its sector
  carried it, and the mesh bake and the automap add that (`PlaceOnFloor`). `sector_t::floorCarries` counts those, for `features/gamecopy` to copy the sector's 3D floors again. One that goes on in a sector outside, as water does, stays with that (`FloorsFollowing`). A sloped control
  sector tilts along when nothing else shows it. A floor or ceiling that only goes on with those of the sectors round the group, alike in all but its light, stays
  (`ComputeGoesOn`), so the ground under a 3D floor doesn't slide with it. A sector whose corners are all home again (`ResetVertex`) gets everything back.
- **A view on board** steps with the sector, since walls are drawn where they are now, and eases only the rider's own steps (`RideOf`).
- **A saved game** keeps the splits and added sectors in the order made and every moved vertex, the 3D floors added and removed and what each sector carried along, near the start of the level, and a load makes
  them again before anything that names a line or a sector (`SAVEVER` 4587). Pits are saved with their digs and the map's walls they reach (4588).
- **A damaged save** is refused before anything is made from it: `ComputeSavedSound` and the counts' limits keep every number inside the map's arrays and their spare slots.
- **Not in netgames**: nothing sends the changes, so `Allowed` refuses them there and says so once. `PrepareLevel` makes no spare room there either: a server without GL nodes
  couldn't, and a client that did would make its own blockmap while the server uses the map's.

## Hooks

- `p_acs.cpp`: the functions, and `features/acs-argcount` their minimum argument counts.
- `features/gameloop/loop.cpp`: `Commit` in `AfterTic`. `g_level.cpp`: `Serialize` in `G_SerializeLevel`, and the scroll values' free slots.
- `p_3dfloors.cpp`: `P_Attach3DFloor` and `P_Detach3DFloor`, with `ffloortype_e` in `p_3dfloorflags.h` for the pure code.
- `p_setup.cpp`, `p_udmf.cpp`, `p_buildmap.cpp`, `a_lightning.cpp`: the free slots. `p_setup.cpp` also has `P_RemakeBlockMap`, `P_RegroupLines`
  and `ForgetLevel` in `P_FreeLevelData`.
- `po_man.cpp`: `PO_DropLinks` and `PO_MakeLinks`. `features/dynlights`: `ADynamicLight::DropLinks` and `MakeLinks`.
- `nodebuild.cpp`: no part deeper than `DEEPEST_NODE` is parted again, since a very short wall cut near its end stays as it was, and `CreateNode` went on until the stack ended (`nodes/too_deep` counts them).
- `features/portals`: `P_ClearLinePortal` for an added or removed line, and `P_IsLinePortalEnd`, since neither end of a line portal can be split.
- `r_utility.cpp`: `RideOf` in the view's setup. `features/levelmesh/flatmesh.cpp` and `am_map.cpp`: `PlaceOnFloor`.
- `r_renderer.h`, `features/frame/levelrenderer.cpp`, `features/levelprep`: `PatchGeometry`, and `ForgetGeometry` and `PrepareGeometry` for a whole level.
- `features/gamecopy`, `features/levelmesh`, `features/visibility`: `PatchLevel` and `PatchWalk`, called by `PatchGeometry`.
- `features/hwrender/diligent`: `dglights.cpp` takes the changed nodes, and `dgupload.cpp` leaves room for new sides and sectors and sends all changed pieces in merged runs (`SendPatched`).
- `features/surfaces`, `staticmesh.cpp`, `dgupload.cpp`: a surface whose subsector got another number is sent again in the same frame (`ComputeRepaintWaits`), since its light and whether it is drawn go by that number (`gpu/late_links` counts the late ones).
- `features/bspgrid`: `Patch`. `p_tags`: a removed sector's and line's tags.
- `features/effects`, `features/destructible`, `features/level-geometry`: `GeometryChanged`. This feature also installs itself in `features/level-geometry`
  (`TakeVerticesFrom`), so `fua_VertexX` answers for a change of the same tic.

## Tests

- `computation/*_test.cpp`: the model, the tree's parts against `ComputeTreeFaults`, blockmap cells, the line grid, pushing and tags.
- The command `fua_leveledit_check` checks the whole tree. `fua_leveledit_patch 0` makes the whole level again each time and
  `fua_leveledit_patchmesh 0` the renderer's data, for a comparison.
- `fuactl scenarios leveledit`: every function and refusal on a template map, a barrel stopped by an added sector, one carried and one pushed,
  what was added taken away again, and all of it again after a save and a load (scripts in `tools/fuactl/fixtures/leveledit`).
- `fuactl scenarios leveledit3dfloor`: a 3D floor whose sector and control sector a script made carries a barrel, over two saves, and goes again.
- `fuactl scenarios leveleditdig`: three blasts in a row under five rules, clipped ones, a barrel that falls in and is lifted, a save, pits filled in and dug again, and uneven ones over a save.
- `fuactl scenarios leveleditdigpictures`: the same patched against made again whole, on every renderer.
- `fuactl scenarios netleveledit`: a netgame's server and clients refuse every edit, and none makes spare room.
- `fuactl scenarios leveleditpictures`: a changed map against one built in that shape, picture by picture, on every renderer.
- `fuactl scenarios leveledittrain`: three cars of 14 sectors each go round a loop of map spots by the compiler's `lib/fua_path.bcs`, stopping exactly at each station, with the
  player and passengers aboard, over a save.
- `fuactl scenarios nodesdeep`: a map with two crossing walls a thirtieth of a unit long, which overran the stack at load before `DEEPEST_NODE`.
- `fuactl scenarios leveleditchase`: walkers led by `features/smart-chase` past walls that move and sectors that come and go, its maps against a full reading after each.
- `fuactl scenarios leveleditportal`: a line portal moved at both ends and a sector added beside it, against a map built in that shape, on every renderer.
- `fuactl scenarios leveleditwhole`: a real map changed all over, patched against made again whole, on every renderer.
