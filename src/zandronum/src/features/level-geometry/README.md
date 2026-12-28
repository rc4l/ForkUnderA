# features/level-geometry

The map's sectors, lines and vertices for ACS, by index: `fua_` functions 24170-24192, and the `SI_` and `LI_` properties from
`SI_LINECOUNT` and `LI_V1` on. Modder reference: [`docs/modding/acs/Level_geometry.html`](../../../../../docs/modding/acs/Level_geometry.html).

- **In the map or not.** `P_PointInSector` always gives some sector, so a point in the void needs a test of its own. `EastRay` walks the
  blockmap east from the point to the first line it meets: the point is inside when the side facing it has a sector. The sector is still
  the BSP's, so a script and the engine never disagree about a point inside.
  - UZDoom's `Level.IsPointInLevel` reads the GL nodes instead, which our server need not have. The lines give every machine one answer.
  - Self-referencing lines and polyobjects' lines bound nothing and are left out.
- **A sector's shape** (`ComputeShape`) is worked out when first asked for and kept for the level: its vertices in the order of a walk along
  its walls, neighbours, bounds and area.
- **Nearest walls** search boxes that grow from 64 units, so a wall close by costs little. For an actor a wall is what stops it:
  `P_IsBlockedByLine`, and `P_LineOpening` with its own height and step, 3D floors included.
- **The play area** (`ComputePlayArea`) is worked out whole on the first question. From the mode's player starts it follows two-sided
  lines and the teleporters players can use, keeping for each sector the tallest step of the easiest way there.
  - It reads `SavedFloorPlane`, `SavedFlags` and the like, the map as loaded, so the answer is the same whenever it is asked and on every machine,
    late joiners included.
  - A sector counts as able to move when a mover special names its tag or it is behind an untagged door or lift, when MAPINFO's special
    actions or boss deaths (666, 667) may move it, or when it has 3D floors. A blocking line with health counts as able to open.
  - On a map with scripts of its own any tagged sector may move and any line with an ID may open. This errs toward "a player gets there".
  - Not seen: script teleports, line portals, jump pads, and bridges made of actors.
- **Actors** are a TID, an actor reference or 0, the activator: `SingleActorFromTID` resolves all three (`features/actor-refs`), and one that
  is gone gives -1.
- `fua_FindSpot` draws from a random stream of its own (`FuaSpot`), so it never changes what the game rolls.
- Nothing is sent or saved: every answer comes from the map and from sector heights the client already has.

## Hooks

- `p_acs.cpp`: the functions, and `features/acs-argcount` their minimum argument counts.
- `features/acs-traces`: `fua_SectorInfo` and `fua_LineInfo` hand this feature's properties over.
- `TakeVerticesFrom`: another feature's say in where a vertex is and how many there are (`features/level-edit`).
- `p_setup.cpp`: `RememberLevel` before the load drops its map things, keeping the teleporters' destinations, and `ForgetLevel` in
  `P_FreeLevelData`.

## Tests

- `computation/geometry_compute_test.cpp`, `computation/playarea_compute_test.cpp`.
- `fuactl scenarios levelgeometry`: a hall with a void pillar, ledges, a step, a slope, a shut sector, a window, a 3D floor, a polyobject and
  teleporters, every function's answer known (scripts in `tools/fuactl/fixtures/levelgeometry`). Actors with no TID, named by reference, go through
  the functions and through `ThingCountSector`, `GetActorFloorZ`, `TeleportInSector` and `Thing_Destroy`.
- `node scenarios/levelgeometry.mjs --uzdoom`: a grid of points over Freedoom maps against UZDoom's `Level.IsPointInLevel`.
- `fuactl scenarios netlevelgeometry`: the same scripts on a map with scripts of its own, from the server and from CLIENTSIDE scripts on a client, an observer and a late joiner.
