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
nothing drawn yet, since UZDoom heeds them on linked portals alone. Linked stacks are kept but neither drawn nor crossed.

A visual line portal (Line_SetPortal type 0, Line_QuickPortal) shows its far side from its line's front, as
UZDoom's HWLineToLinePortal does: the walk moves the eye through it (`WalkLinePortal`) and the
backend renders that eye's view as it renders a mirror's reflection (`RenderLineView`), clipped to the destination line,
into the part of a shared picture its window shows. So what a mirror shows, a portal does: skyboxes, stacks, reflective
floors, and the mirrors and portals beyond it. Portals nest to `r_portal_recursions` (default 4, at most 16) and
mirrors to `r_mirror_recursions`, counted together, where UZDoom's one `r_portal_recursions` limits both; past its limit a
window is black. The view fog's centre moves through it with the eye. The player's view, a skybox and those through
mirrors and other line portals show it; a stacked view and a camera texture do not, and with ray-traced mirrors a
portal's view shows no mirrors. Nothing crosses it: every
line portal is capped at visual (`kLinePortalTypeSupported`), so later steps raise the cap as they make each type
work. Line_SetPortalTarget points one at another line, or at none, when its wall shows again. A server sends each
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

Linked portals will make every distance, angle and offset between two actors go through the portals
between them. Code that relates two actors calls the `AActor` members in `actor.h`, never
`P_AproxDistance`, `R_PointToAngle2` or a subtraction of their coordinates:

- `AproxDistance (other)`, `AproxDistance3D (other)`: the distance.
- `AngleTo (other)`, `AngleTo (other, xofs, yofs)`: the angle, the second to a point offset from it.
- `Vec2To (other)`, `Vec3To (other)`: the offset to it, as a `fixedvec2` or `fixedvec3`.

Each reads the other actor through `PosRelative (this)`, the one place the portals' offset will be added.
Until then it is the actor's own position, so each returns exactly what the raw arithmetic did. A
position that is not an actor's (a spawn point, a trace's start, a vertex) still uses the raw calls;
linked portals handle those in their own step.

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
  `features/hwrender/diligent/dgviews.cpp`: `CollectLinePortals`, `RenderPortalNode`, `DrawPortalSurface`.
- `features/visibility/viswalk.cpp` `DeriveSkyWalls`: a copied wall as one sky wall, and an EE plane or horizon
  portal's walls, as `SkyPlane` and `SkyTop`/`SkyBottom` raise them, into `features/horizon`'s `AddPortalWall`.
  `levelmesh/flatmesh.cpp` `BakeSectorPlane`: such a plane takes its own alpha, as a stack's does. `levelmesh/wallcache.cpp`
  `LineDrawsNoWall` and `surfaces/surfacebuild.cpp` `BuildDerivedWallSpan`: no texture or decals on it, nor on a
  line portal's window (`ComputeWallShowsLinePortal`).
- `features/gamecopy`, `sv_commands.cpp`, `features/net-snapshot/capture.cpp` and `ghostactor.cpp`,
  `mcp_rpc.cpp` (`world.skybox`, `world.portals`): the default skybox and each plane's slot.
- `p_udmf.cpp` `ParsePortalPlaneKey`: the UDMF keys.
- `actionspecials.h`: Line_SetPortalTarget (107), Line_SetPortal (156) and Line_QuickPortal (301).
- `p_lnspec.cpp` `LS_Line_SetPortalTarget`: `P_ChangePortal`. `g_game.cpp` `GAME_ResetMap`: `P_ResetLinePortals`, each
  portal back to where map setup left it. Both tell `zx::netreplication::TouchRetargetedLine` of each line they changed.
- `features/net-replication` `mapstate.cpp`: `P_LinePortalDestination`, the family a server sends. `cl_main.cpp`
  `FuaSetLinePortalTarget::Execute`: `P_SetLinePortalDestination`. `mcp_rpc.cpp` `world.linestate`: each line's `portal`.

## Tests

- `computation/portals_compute_test.cpp`.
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
