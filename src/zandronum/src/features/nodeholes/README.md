# features/nodeholes

ZDBSP can leave holes in a very detailed map's GL nodes: an area no subsector covers, bounded by
minisegs without a partner. A floor or ceiling is drawn subsector by subsector, so the sky showed
through there (a triangle of ZDCMP2's cavern ceiling, sector 7177; that map has four, two of them
slivers too thin to see).

UZDoom adds a dummy subsector per hole (`MapLoader::FixHoles`,
[gzdoom@49bfdbef9f](https://github.com/ZDoom/gzdoom/commit/49bfdbef9f0643e495c80734762822f429586df5)).
Ours draws a subsector only where a view's walk reached it, and no node leads to a dummy, so the drawn
subsectors on a hole's edge carry its triangles with their own flats instead. A translucent plane is
filled by one of them only, or it would blend twice. Minisegs that are each other's partners after all
are linked first, as `FixMinisegReferences` does.

`computation/nodeholes_compute` finds the loops and cuts them into triangles; `nodeholes.cpp` reads the
level's segs and keeps the triangles by subsector.

## In-engine hooks

- `features/levelprep/levelprep.cpp` `PrepareLevel`: `FindHoles`, before the subsectors' "hacked" flags
  are read from the partners. `CleanLevel`: `ForgetHoles`.
- `features/levelmesh/flatmesh.cpp` `StoreFlat`: `FillFor`, the triangles baked after the subsector's fan.

The scenario `nodehole` draws a map whose shipped nodes have a hole, against UZDoom.
