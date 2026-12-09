# skirmish-levels

The skirmish and callvote menus' level list (`ZA_Levels`) is built at launch. It used to open every MAPINFO map with
`P_OpenMapData` to leave out maps that are declared but missing, such as No Rest for the Living's in the BFG edition.
For a map stored as a file in a pk3 (`maps/NAME.wad`), opening it unpacks the whole embedded wad: DnD with Lexicon
spent 4.5 s of its launch there. Such a map is now listed by its lump alone. A map in a WAD, or an external file, is
still opened, as reading it unpacks nothing.

- **Computation:** `computation/skirmishlevels_compute` (`ComputeMapPresence`), tested in `skirmishlevels_compute_test.cpp`.

## Hooks

- `menu/menudef.cpp`: `LevelListed`, which `InitLevelsList` asks for each map not marked `noskirmish`.

A pk3's map file whose embedded wad holds no valid map is now listed; picking it fails as the `map` command does.
