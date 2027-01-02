# features/portals

The level's portal tables, as UZDoom keeps them since uzdoom@082042818b: what each sector plane and portal
line shows or leads to, held as data instead of in spawned actors.

- `sectorPortals` (`FSectorPortal`): skyboxes, stacks, linked stacks and Eternity's plane and horizon portals.
  A sector plane names one by index (`sector_t::Portals[2]`). Slot 0 is the default skybox and slot 1 the
  plain sky. Those two replace `level.DefaultSkybox` and the `SECF_NO*SKYBOX` bits.
- `linePortals` (`FLinePortal`): Line_SetPortal and Line_QuickPortal lines, named by `line_t::portalindex`.
  `line_t::portaltransferred` holds the sector portal a Sector_SetPortal type 5 line copied to a wall.

The renderer draws skyboxes and the two kinds of stack (thing pairs and Sector_SetPortal anchors), read from
the table. A frame draws one view per distinct skybox it sees, up to `fua_dg_skyportal_views` (default 4,
at most 8); skies past the cap show the first skybox's picture, as every sky did before. A view whose pictures can't be made is skipped and the rest still draw. A one-sided wall
whose line copies a sector portal (Sector_SetPortal type 5) shows that portal's skybox in place of its texture, or
the plain sky when the slot has none, as UZDoom's SkyLine does. An EE plane or horizon portal (Sector_SetPortal
types 3 and 4) hides its flat, as UZDoom's zero alpha does, and shows its origin sector's planes carried out to the
horizon (`features/horizon`): a horizon portal's where they stand, a plane portal's each its height's distance above
or below the eye, and a sky plane of the origin's as sky. A wall copying one shows it the same way. A stacked view
shows the stacks on its own plane that it looks into, up to `kStackNestLevels` (4) views deep, each a slot of its own
painted in its parent's pass; a stack on the other plane inside one is not drawn, as UZDoom's `screen->instack` skips it. A skybox's picture shows
the stacks standing in it the same way, on both planes, from the skybox's eye, and a line mirror's reflection or a line
portal's view those it looks into and those in the skyboxes it shows; a sky drawn smaller than the frame
(`fua_dg_skyportal_scale`) shows none, nor does a ray-traced mirror (`fua_dg_rtmirrors`). Plane flags change
nothing drawn on a plain stack, since UZDoom heeds them on linked portals alone (below).

A visual line portal (Line_SetPortal type 0, Line_QuickPortal) shows its far side from its line's front, as
UZDoom's HWLineToLinePortal does: the walk moves the eye through it (`WalkLinePortal`) and the
backend renders that eye's view as it renders a mirror's reflection (`RenderLineView`), clipped to the destination line,
into the part of a shared picture its window shows. So what a mirror shows, a portal does: skyboxes, stacks, reflective
floors, and the mirrors and portals beyond it. Portals nest to `r_portal_recursions` (default 4, at most 16) and
mirrors to `r_mirror_recursions`, counted together, where UZDoom's one `r_portal_recursions` limits both; past its limit a
window is black. The view fog's centre moves through it with the eye. The player's view, a skybox, a stacked view and those through
mirrors and other line portals show it; a camera texture does not, and with ray-traced mirrors a
portal's view shows no mirrors. Line_SetPortalTarget points one at another line, or at none, when its wall shows again. A server sends each
retarget as its own line family (`kLinePortalTarget`, `SVC2_FUASETLINEPORTALTARGET`), a late joiner included, and the
client applies it with `P_SetLinePortalDestination`, so `P_LinePortalMove` gives where a portal leads now on every
machine, a polyobject's moved line included, since it reads both lines' vertices each call.

A window (`BuildPortalWindow`, worked out each frame, so a moving sector's or a polyobject's stays right) fills the gap
between its line's two sides, the wall above and below it drawn as on any two-sided line:

- On a two-sided line the back is the sector behind it. The line's own middle texture hangs in front of the window, and
  the back's 3D floor faces and fog sheet are left out.
- On a one-sided line the back is the destination's front sector (`PortalFarSector`), so a shorter far room shows the
  wall's upper and lower textures, and that sector's move bakes the wall again (`g_windowWalls`). With a slope on either
  side the window is the whole wall. A floor- or ceiling-aligned portal raises the far heights to meet its own, where
  UZDoom returns early and draws nothing.
- Through a portal to a two-sided line, what lies on or behind the destination line is left out by the rule a mirror's
  walk uses (`ComputeMirrorSkipsLine`, UZDoom's `P_ClipLineToPortal`), so its near side never blocks the view.

Portal lines that continue each other are a view each, as UZDoom draws visual ones: it groups only linked portals
(`GroupLinePortals`), whose destinations can't change.

The rules are in `computation/portals_compute`, numbered as UZDoom numbers them: which specials make what,
UpdatePortal's demotions, skybox slots, old saves, UDMF keys and the rows `world.portals` returns.

## Through a line portal

`computation/portaleye_compute` moves an eye, or any point and facing, through a line portal as UZDoom's
`P_TranslatePortalXY`, `Angle` and `Z` do: turned about the origin line's first vertex, put at the destination
line's second vertex, and raised by the floors' or ceilings' difference for a floor- or ceiling-aligned portal.

- `P_LinePortalShows (portal)`: whether it shows its far side, a destination and the visible flag.
- `P_LinePortalMove (portal)`: its `PortalMove` now, the rise read from both lines' planes as they stand.
- `P_PortalPlanesStamp ()`: counts each change to which slot a plane or wall shows, so a reader that
  keeps a list of them knows when to read them again.
- `ComputePortalEye (move, pose)`: the pose on the far side; `ComputeInFrontOfLine` tells the side it is seen from.

The turn comes from the two lines' directions in doubles (exact for parallel and square lines), and is also what
`mAngleDiff` holds.

## Crossing a line portal

A teleport line portal (Line_SetPortal type 1) is drawn as a visual one is, and things go through it, as in UZDoom's
`P_TryMove`. An interactive one (type 2) also lets shots, aim and offsets through (below).
`ComputeLinePortalTypeSupported` is the strongest type a game plays: linked, but visual in a netgame, whose clients don't
predict a crossing yet. There things walk over the line into
the space behind it, as before. A save takes its portals' types from the map as this build sets it up
(`ComputeLoadedLinePortal`), so one from a build that only drew them crosses them too.

- `P_CheckPosition` lists the passable portal lines a move touches (`portalhit`, beside `spechit`), and the floors and
  ceilings on each one's far side narrow the move (`P_CheckPastPortals`). A one-sided destination is opened in a copy of
  its line, since the renderer may be reading the line itself.
- `P_TryMove` takes a move that goes in at a portal's front to its far side (`P_CrossLinePortal`): position, height,
  facing and velocity, the nearest portal first and one a move. A thing in the way there blocks the move. The lines touched
  on the near side aren't activated, as in UZDoom.
- `FCheckPosition::portalcrossed` tells whoever moves in steps, who turn what is left of the move (`P_TurnPastPortal`):
  `P_XYMovement`, a monster's `P_Move` and the fast projectile, which UZDoom's keeps going the old way.
- A use goes on past a portal (`FPathTraverse::PortalRelocate`). Lines there are activated, and their switch range judged,
  from where the user would stand (`FPortalPos`).
- The view between two tics follows its camera through each portal (`computation/portalviewpath_compute`), and the body it
  has already sent ahead isn't drawn until the next tic. A chase camera's view jumps instead.
- A polyobject's portal line passes over things that fit on both its sides. Its one-sided lines let things through.
- Sight and `P_OldTryMove` (the old-movement compatibility) don't go through.

## Shots and offsets through a portal

As in UZDoom, `Trace` and `P_AimLineAttack` go through teleport and interactive portals alike, while a position worked out
from an actor's goes through interactive ones alone. Monsters don't see through either.

- `Trace` goes on past a portal line met from its front between the floors and ceilings on both its sides
  (`ComputeShotOpensPortal`), the whole ray carried over. `FTraceResults` gives the ray as the hit's side has it (`SrcX` to
  `Vz`), how far it was turned (`PortalTurn`) and whether it went through any (`unlinked`), so whoever places something
  along a shot reads those, never the ray it asked for. `TRACE_PortalRestrict` keeps to this side.
- `FTranslatedLineTarget` (`p_local.h`) is what an aim or a line attack hit, with where the shot came from as the target
  sees it. `AngleFrom` turns an attacker to it, and `AttackAngle` is the way the hit pushes it. UZDoom turns a puncher the far side's
  way at a turned portal; ours faces them to the target as they see it. `Seekable` is NULL past a portal, since a missile
  would seek the wrong way.
- Damage through a portal pushes along the shot (`DMG_USEANGLE`), not away from the shooter's place.
- A rail's trail is a stretch on each side (`FRailSegment`, `ComputeRailAdvance`).
- `P_PortalOffset` moves a place beside an actor through the interactive portals between them, and `P_SpawnBeside` spawns
  there: missiles' spawn offsets, `A_SpawnItemEx` and its like, `A_Warp`, puffs and blood backed off a hit, trails, fogs,
  attached lights and every particle's step. Velocities aren't turned, as in UZDoom.
- Noise goes on into the sector a teleport or interactive portal leads to (`P_PortalSoundSector`).
- A chase camera stands past a portal behind the player and looks back through its turn (`ViewSource::chaseTurn`).
- Bots' paths, wall jumps and the blast check of destructible geometry keep to this side.

## Linked portals

A linked line (Line_SetPortal type 3) or plane (Sector_SetPortal type 6) joins two parts of the map as if they were side by
side or one over the other, after UZDoom's `portal.cpp`. They play in single player; a netgame still draws the lines only and
shows a linked plane as its flat.

- `P_LinkPortalGroups` floods the sectors joined by two-sided lines into groups (`sector_t::PortalGroup`) and tables the step
  between every two that portals connect (`computation/portalgroups_compute`). A pair that isn't two-way, or whose groups
  would stand in two places at once, is turned back into an interactive line or a closed plane. `world.portals` lists the links.
- `portalGroupsActive` is false on a level without them, and every hook below is that one test before any call, so monsters,
  missiles and sight pay nothing there. `p_sight.cpp`, `p_trace.cpp` and `p_maputl.cpp` build their hot loops twice (`kLinked`).
- `P_CheckPosition`, which monsters run most, is built twice too: `P_LevelHasPortals` picks once a move, and the copy for a
  level with neither line portals nor groups holds no portal code. Keep new portal work out of that copy, and time a crowd
  on a map without portals after any change to it.
- On a level with them, moves and looks away from any portal take the plain loops too: `P_LinkedNear` tests the sector's planes
  and whether the blockmap cells under the box hold a linked line or a line beside a linked plane (`P_PortalsRound`, one read where none is).
- **Position.** `PosRelative` adds the step between the two actors' groups, so the distances and angles below go through.
  `P_SeenFrom` is the same for a bare point and a sector or line.
- **Movement.** `P_CollectGroups` gives the groups a box reaches, and `FGroupLinesIterator` and `FMultiThingsIterator` walk
  their lines and things, so what stands past a portal blocks, carries and is stepped on. A thing whose middle passes a
  linked line, or whose feet pass a linked plane, moves to the far group by the step alone. `P_NextLowestFloorAt` and
  `P_NextHighestCeilingAt` look for floors and ceilings past the planes. A plane that moves in front of its portal closes it
  (`P_CheckPortalPlane`).
- **Sight, traces, aim and uses** go on into the next group from the same ray. Blasts, pushers, quakes and looks for things
  nearby use `FMultiThingsIterator` or `PosRelative`. Sounds, listeners, particles and the camera move by the step.
- **Drawing.** A linked plane is a stack to the renderer (`sector_t::StackOf`) unless a flag or a plane in front closes it
  (`ComputePlaneHidesPortal`), when its own flat shows. A light shines on into the groups its radius reaches
  (`features/dynlights` `FarPlace`). An actor across a portal's line or plane gets a second render record on the far side
  (`features/gamecopy/portalactors.cpp`, over `portalpairs.cpp`'s list of lines), teleport and interactive lines included. The automap lays each group where it is seen from the
  player's, and `am_portaloverlay` shows those of other layers in their own colour.
- **Polyobjects** carry linked lines: `P_LinkedPortalsMoved` moves the far groups' step along, and one that has any doesn't
  turn, as in UZDoom.

## What changed against the actor model

- A Sector_SetPortal stack no longer spawns two hidden `StackPoint` actors, so a map reset can't destroy them.
- A stack takes its alpha from the anchor line's arg 4, as UZDoom does. Before, it took the reference line's.
- A SkyPicker leaves a stack in place, as UZDoom's does, where before it overwrote it.
- A destroyed skybox's sectors show the default again (as before), and its slot is reused by the next skybox,
  so map resets don't grow the table. Its wall copies show the plain sky (slot 1). A map reset moves every slot showing a respawned skybox to the new
  actor, not only the default.
- Sector_SetPortal types 3 to 6 and Eternity's translated plane, horizon, two-way, linked and line-to-line
  portals (`xlat/eternity.txt`) now make table entries. Two-way portals are drawn as plain stacks.
- UDMF `portal_ceil_*` and `portal_floor_*` (`blocksound`, `disabled`, `nopass`, `norender`, `overlaytype`)
  set plane flags. Ours start at 16, past `PLANEF_SPRINGPAD`, and only savegames carry them, as part of the
  plane.
- Savegames from 4583 store the slots and both tables. An older save's skybox pointers and no-skybox bits are
  turned into slots on load (`P_TakeLegacySkyboxes`).
- The level-3 skybox table on the wire is unchanged: `P_SkyboxPlaneOf` reads a plane's slot back as the
  pointer and bit it replaced.

## Relative positions

Linked portals make every distance, angle and offset between two actors go through the portals
between them. Code that relates two actors calls the `AActor` members in `actor.h`, never
`P_AproxDistance`, `R_PointToAngle2` or a subtraction of their coordinates:

- `AproxDistance (other)`, `AproxDistance3D (other)`: the distance.
- `AngleTo (other)`, `AngleTo (other, xofs, yofs)`: the angle, the second to a point offset from it.
- `Vec2To (other)`, `Vec3To (other)`: the offset to it, as a `fixedvec2` or `fixedvec3`.

Each reads the other actor through `PosRelative (this)`, the one place the portals' step is added: on a level
without linked portals it is the actor's own position. A position that is not an actor's (a spawn point, a trace's
start, a vertex) goes through `P_SeenFrom`, or `P_GroupOffset` for two groups.

## In-engine hooks

- `p_setup.cpp`: `P_ClearPortals` in `P_FreeLevelData`, after the thinkers go and before the next level's
  things spawn. `P_ClearLinePortals` once the lines load, before the things spawn, so a SkyCamCompat's wall
  copies stand. `P_FinalizePortals` after `PO_Init`. Line_SetPortal's line id comes from its arg 1
  (`P_SetLineID`).
- `p_spec.cpp` `P_SpawnSpecials`: `P_SetupPortals` (the `*StackLookOnly` pairs), then
  `P_SpawnSectorSetPortal` and `P_SpawnLinePortal` for each line.
- `p_sectors.cpp`: `GetSkyBox`, `SetSkyBox`, `GetPortalType`, `SetPortal` and `SetSkyPortal` on the table.
- `g_shared/a_skies.cpp`: the default skybox (`P_Get/SetDefaultSkybox`), `P_ForgetSkybox` on destroy,
  SkyCamCompat through `P_CopyPortal`, SkyPicker through `SetSkyBox`, and the old save's `bAlways` and `Mate`
  read and dropped.
- `dobject.cpp` (pointer substitution) and `g_game.cpp` (map reset): `P_MoveSkybox`. `dobjgc.cpp`:
  `P_MarkPortals`.
- `p_saveg.cpp`, `g_level.cpp`: the slots, `P_SerializePortals`, `P_TakeLegacySkyboxes` and an old save's
  default skybox.
- `features/stackportals` `CollectPortalSectors`: the stacks from the table.
- `features/gamecopy`: `portaltransferred`, `portaldest` and `portalalign` in the line's copy (`fields.h`), and
  `WallSkyBoxOf`, each slot's skybox. The renderer reads a line portal's destination from `portaldest`, never the table.
  `PlaneHorizonOf` and `SlotHorizonOf`: each plane's slot, taken with its sky viewpoints and at `InitLevel`, and
  each slot's EE plane or horizon origin.
- `features/visibility/viswalk.cpp` `WalkStack`: a stacked view's walk runs the flats pass and walks the stacks it
  shows (`ComputeStackNests`); `levelmesh/flatmesh.cpp` `StackSlotFor` keys a view by portal and parent and adds up
  their moves; `hwrender/diligent/dgviewtargets.cpp` renders the last slot first and paints each in its parent's pass.
- `features/visibility/viswalk.cpp` `DeriveSkyWalls`: a line portal's window, and `WalkLinePortal` its view's walk
  (`LinePortalMove`, the eye from the render copy). `features/levelmesh/flatmesh.cpp` `MirrorWalk`: a portal's view
  filed by its origin line, not a mirror (`MirrorWalkIsMirror`), so `features/sprites` shows what hides in mirrors.
  `features/hwrender/diligent/dgviews.cpp`: `CollectLinePortals`, `RenderLineView`, `DrawPortalSurface`.
- `features/visibility/viswalk.cpp` `DeriveSkyWalls`: a copied wall as one sky wall, and an EE plane or horizon
  portal's walls, as `SkyPlane` and `SkyTop`/`SkyBottom` raise them, into `features/horizon`'s `AddPortalWall`.
  `levelmesh/flatmesh.cpp` `BakeSectorPlane`: such a plane takes its own alpha, as a stack's does. `levelmesh/wallcache.cpp`
  `LineDrawsNoWall` and `surfaces/surfacebuild.cpp` `BuildDerivedWallSpan`: no texture or decals on it, nor on a
  line portal's window (`ComputeWallShowsLinePortal`).
- `features/gamecopy`, `sv_commands.cpp`, `features/net-snapshot/capture.cpp` and `ghostactor.cpp`,
  `mcp_rpc.cpp` (`world.skybox`, `world.portals`): the default skybox and each plane's slot.
- `p_udmf.cpp` `ParsePortalPlaneKey`: the UDMF keys.
- `p_map.cpp`: `PIT_CheckLine`, `P_CheckPosition` and `P_TryMove` for the crossing, `P_UseTraverse` and `P_NoWayTraverse` for
  uses. `p_maputl.cpp`: `FPathTraverse::PortalRelocate`. `p_mobj.cpp`, `p_enemy.cpp`, `g_shared/a_fastprojectile.cpp`:
  `P_TurnPastPortal`. `p_spec.cpp`, `p_switch.cpp`: the position a use comes from. `po_man.cpp` `CheckMobjBlocking`.
- `p_trace.cpp`: `OpensIntoPortal`, `EnterLinePortal`. `p_map.cpp`: `aim_t`, `ShotPoint`, `P_LineAttack`, `P_RailAttack`,
  `P_AimCamera`. `p_maputl.cpp` `AddThingIntercepts`: things past a portal count from it on. `p_interaction.cpp`: the
  push. `p_enemy.cpp` `P_RecursiveSound`. `p_effect.cpp`: the rail's trail and particles. `features/gamecopy` `TakeViewSource`.
- `r_utility.cpp`: `R_AddViewCrossing`, sent from the tic by `portalcross.cpp`, `R_InterpolateView` along the path and
  `R_CrossingViewer`, which `features/sprites` `ViewRejects` leaves out.
- `actionspecials.h`: Line_SetPortalTarget (107), Line_SetPortal (156) and Line_QuickPortal (301).
- `p_lnspec.cpp` `LS_Line_SetPortalTarget`: `P_ChangePortal`. `g_game.cpp` `GAME_ResetMap`: `P_ResetLinePortals`, each
  portal back to where map setup left it. Both tell `zx::netreplication::TouchRetargetedLine` of each line they changed.
- `features/net-replication` `mapstate.cpp`: `P_LinePortalDestination`, the family a server sends. `cl_main.cpp`
  `FuaSetLinePortalTarget::Execute`: `P_SetLinePortalDestination`. `mcp_rpc.cpp` `world.linestate`: each line's `portal`.
- Linked portals: `P_LinkPortalGroups` from `P_FinalizePortals` and after a save loads, `P_RelinkAcrossGroups` once the things
  are in. `actor.h` `PosRelative`. `p_map.cpp`, `p_maputl.cpp`, `p_mobj.cpp`, `p_enemy.cpp`: the group walks, floors,
  ceilings and the step across. `p_sight.cpp`, `p_trace.cpp`. `p_map.cpp` `P_ChangeSector`: `P_CheckPortalPlane`.
  `s_sound.cpp`, `p_effect.cpp`, `r_utility.cpp`, `features/decals`, `features/plane-impact`, `features/warp`, `p_switch.cpp`:
  `P_SeenFrom` and `P_GroupOffset`. `po_man.cpp`: `P_CarriesLinkedPortal`, `P_LinkedPortalsMoved`. `am_map.cpp`:
  `AM_drawWallsOf`.
- `features/gamecopy/gamecopy.cpp` `AppendExtraActors`: the far-side records of `ActorsAcrossPortals`, which
  `features/sprites` `ViewRejects` leaves out for the eye's own body. `a_dynlight.cpp` `CollectWaysOn`, and `gamecopy/lights.cpp`,
  `levelmesh/pointlight.cpp` and `hwrender/diligent/dglights.cpp`: a light's far places.

## Tests

- `computation/portals_compute_test.cpp`, `portaleye_compute_test.cpp`, `portalcross_compute_test.cpp`,
  `portalshot_compute_test.cpp` and `portalviewpath_compute_test.cpp`.
- `computation/portalgroups_compute_test.cpp` and `features/dynlights/computation/farlight_compute_test.cpp`.
- `tools/fuactl/scenarios/linkedplay.mjs`: movers, missiles and a monster through linked lines and planes tic by tic, and sight,
  shots, blasts and a look past them, against UZDoom; the links, and a save.
- `tools/fuactl/scenarios/linkedview.mjs`: linked planes and a window, a thing in each, lights through them and a mirror past one, against UZDoom.
- `tools/fuactl/scenarios/linkedpoly.mjs`: linked lines on polyobjects that slid or were told to turn, tic by tic against UZDoom, and a save.
- `tools/fuactl/scenarios/linkedautomap.mjs`: the automap from each of three linked rooms, against UZDoom.
- `tools/fuactl/scenarios/linkedeye.mjs`: the view falling through a linked floor, a chase camera past a portal, and where sounds past one are heard from.
- `tools/fuactl/scenarios/lineportalcross.mjs`: movers, missiles, a monster and a use through teleport portals, tic by tic
  against UZDoom.
- `tools/fuactl/scenarios/lineportalshoot.mjs`: bullets, rails, punches, aim, noise, sight and offsets through interactive
  portals, each against UZDoom.
- `tools/fuactl/scenarios/lineportalview.mjs`: the frames drawn while the player crosses, and the pictures from just before
  a portal against those from behind where it leads.
- `portaltarget_wire_nettest.cpp`: the retarget's wire command.
- `tools/fuactl/scenarios/portaltable.mjs`: each portal form in one map, judged by `world.portals`, and a save
  round trip.
- `tools/fuactl/scenarios/skyboxmany.mjs`: two skyboxes in one view (MAP01) and four (MAP02), each judged against UZDoom.
- `tools/fuactl/scenarios/skyboxmanyfail.mjs`: the same with the first view's depth never made (`fua_dg_skyportal_failview 0`).
- `tools/fuactl/scenarios/skyboxwall.mjs`: a wall copying an EE skybox against UZDoom; `skyboxwallsave.mjs` the same
  wall through a save, and against `r_noskyboxes 1`.
- `tools/fuactl/scenarios/eeplanes.mjs`: an EE plane portal (MAP01) and a horizon portal with a sky origin
  ceiling (MAP02) on a yard's planes and copied to its wall, judged by colour, since UZDoom draws them black.
- `tools/fuactl/scenarios/stacknest.mjs`: three rooms stacked in a column, the top one seen through the middle
  one's ceiling from the bottom one, against UZDoom.
- `tools/fuactl/scenarios/skyboxstack.mjs`: a skybox whose floor or ceiling opens onto stacked rooms, turned, nested,
  and seen through the player's own stacked ceiling, against UZDoom.
- `tools/fuactl/scenarios/portalflags.mjs`: a disabled stack and a norender skybox still drawn, as UZDoom draws them.
- The sky and stack scenarios on every renderer, and netskybox, netskyspin, netstackpoints and copykept at
  level 3.
