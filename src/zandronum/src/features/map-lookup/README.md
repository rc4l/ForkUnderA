# map-lookup

Two launch steps asked whether each MAPINFO map is there by opening it with `P_OpenMapData`: the skirmish and
callvote menus' level list (`ZA_Levels`), which leaves out maps that are declared but missing (such as No Rest for
the Living's in the BFG edition), and `NETWORK_Construct`, which marks each map's wad as no longer optional. For a map
stored as a file in a pk3 (`maps/NAME.wad`), opening it unpacks the whole embedded wad: DnD with Lexicon spent
4.5 s of its launch in each. Such a map is now found by its lump alone. A map in a WAD, or an external file, is still
opened, as reading it unpacks nothing.

- **Computation:** `computation/maplookup_compute` (`ComputeMapPresence`, `ComputeMapFileLump`), tested in
  `maplookup_compute_test.cpp`.

## Hooks

- `p_setup.cpp`: `P_FindMap`, the lookup both callers use.
- `menu/menudef.cpp`: `InitLevelsList`, for each map not marked `noskirmish`.
- `network.cpp`: `NETWORK_Construct`, for each map's wad.

A pk3's map file whose embedded wad holds no valid map is now listed, and its pk3 is mandatory; picking it fails as
the `map` command does.
