# mapinfo-auth

Which map-defining lumps a server compares with a joining client's, beyond `MAPINFO` itself. The engine also
reads `ZMAPINFO`, `UMAPINFO` and whatever a `MAPINFO` includes, so a client whose copies differ is refused too.

- An include from the core pk3 is not compared: the base map info is chosen by IWAD, and Doom 2, its BFG edition
  and Freedoom players may join each other. Both ends run the same build, so its lumps cannot differ otherwise.
- An IWAD's own `UMAPINFO` is not compared: the re-released Heretic carries one and the original does not.
- A `UMAPINFO` that a `MAPINFO` or `ZMAPINFO` of the same file overrides is compared all the same, as an overridden
  `MAPINFO` is.

## In-engine hooks

- `network.cpp` `NETWORK_Construct`: `ZMAPINFO` and `UMAPINFO` on the protected lump list, the IWAD's `UMAPINFO` skipped.
- `g_mapinfo.cpp` `FMapInfoParser::ParseMapInfo`: marks each include with `NETWORK_AddLumpForAuthentication`, as
  DECORATE's are marked.

## Tests

- Unit: `mapinfoauth_compute_test.cpp`.
- Netgame: `tools/fuactl/scenarios/netmapinfo.mjs`.
