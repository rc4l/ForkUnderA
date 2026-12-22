# features/bigmaps

Two faults that stopped big maps loading, reported by the snapshot netcode's author.

- **UDMF coordinates past 16.16.** The loader reads vertex and thing positions through `FLOAT2FIXED`, which is
  16.16 in an int32, although positions are 48.16 at run time. A room at x 40,176 loaded at -25,360, over the
  rest of the map, with no word said. Until the loader and everything after it are widened, a coordinate
  outside -32768 to 32767.99998 units is refused with a script error naming the block, the key and the
  value (`ComputeUdmfCoordinateFits`). Binary maps are 16-bit by format and cannot reach it.
- **Recursive walks over a region.** `P_FloodZone` (sound zones) and `DoSetMapSection` (map sections) recursed
  once per neighbour, and a connected region of about 32,000 sectors overflowed the stack. Both now walk with
  a stack of their own (`ComputeFloodFill`).

`tools/fuactl/scenarios/bigmaps.mjs` judges both: a map with a vertex at x 40,176 must be refused, and a
corridor of 40,000 sectors must load, once whole and once cut into sound zones per row so only the map-section
walk is deep.

## In-engine hooks

- `p_udmf.cpp` `UDMFParserBase::CheckCoordinate`, used by `ParseThing` (`x`, `y`, `height`) and `ParseVertex`
  (`x`, `y`, `zfloor`, `zceiling`).
- `p_setup.cpp` `P_FloodZone`: `ComputeFloodFill` over sectors through two-sided lines that are not zone boundaries.
- `features/levelprep/levelprep.cpp` `DoSetMapSection`: `ComputeFloodFill` over subsectors through partner segs.
