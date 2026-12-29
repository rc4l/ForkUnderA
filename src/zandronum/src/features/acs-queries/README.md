# features/acs-queries

ACS actor queries: actors found in the blockmap or by class, filtered, sorted and kept as handles,
`fua_` functions 24040-24049, and `fua_HandleMatches` (24026), one actor against one filter. Modder reference:
[`docs/modding/acs/Actor_queries.html`](../../../../../docs/modding/acs/Actor_queries.html).

- A query lives on its script (`DLevelScript::fua_queries`), so it is freed with the script and saved
  with it. A script holds up to 16; the 17th `fua_QueryCreate` returns 0 with one warning a map.
- Ids are a serial number per machine that never repeats within a game, so another script's id or a
  freed one finds nothing, and a hub map's scripts coming back never collide with the current map's.
  A new game (`P_ClearACSVars(true)`) starts them over; savegames keep the last one in a chunk (`fqId`)
  of their own. Tracers (`features/acs-traces`) take their ids from the same serial (`NextObjectId`)
  and save through the same `SerializeNamedRun`.
- A run looks up its filters' classes and handles once, then tests each actor in
  `ComputeQueryFilterOrder`'s order; `FQ_FLAG` looks its flag up once per class it meets. Results are
  sorted by `ComputeQuerySort` (stable, capped at 1024) before any actor is given a handle; the count
  before the cut is the query's `total`, read by `fua_FoundTotal`.
- `FQ_DATA` (19) and `FQ_HASDATA` (20) read the actor data of `features/acs-handles`, the key saved as a name like a class's.
  `FQ_DATA` needs its value (`ComputeFilterNeeds`), and an unset key never matches one, 0 included.
- The range runs to each actor's origin. Shape filters change it (`ComputeQueryShape`): `FQ_2D` drops
  height, `FQ_EDGES` measures to the box, and `FQ_CENTRE` (17) to the actor's middle, `z + height / 2` with
  the fixed-point halving's lost bit, tested with `A_RadiusGive`'s own squared sums
  (`ComputeQueryInRange`), so a scan replacing an `A_RadiusGive` from the same centre keeps the same
  actors. `FQ_CENTRE` changes nothing next to `FQ_2D`, and `FQ_EDGES` wins over it.
- On a snapshot-netcode client, no query finds a mirror (`NETFL_MIRROR`) whose actor has a hidden
  legacy copy, the one scripts read (below level 3). A mirror that stands in for its actor
  (`netsnapshot::MirrorStandsIn`, no legacy copy, as at level 3) is the actor: the class query adds
  the standing mirrors after its thinker walk (`netsnapshot::StandingMirrorAt`), and an area query
  finds one once it is in the blockmap.
- Scripts save their queries from SAVEVER 4540, as one run of ints (`ComputeFlattenQueries`) with class
  and flag names saved as names; a damaged run loads as no queries. From 4579 each query's total follows
  its results; older saves take the result count.

## Hooks

- `p_acs.h`: `DLevelScript::fua_queries`.
- `p_acs.cpp`: the ten functions, `DLevelScript::Serialize`, and `P_ClearACSVars(true)` resetting the ids.
- `g_game.cpp`: the id chunk in savegames.
- `g_level.cpp`: `EnterLevel`, so the full-script warning shows once a map.
- `version.h`: SAVEVER 4540, and 4579 for the totals.
- `features/acs-argcount`: each function's minimum argument count.

## Tests

- `computation/queries_compute_test.cpp`: filter kinds and defaults, cost order and short-circuiting,
  range shapes (`FQ_CENTRE` against `ComputeRadiusGiveInRange` at the boundary), stable capped sorts, ids,
  the 16-query and 32-filter limits, clearing, and saved queries with totals, older runs and damaged inputs.
- `fuactl scenarios acsqueries`: every filter, both sorts and a cap, class queries leaving carried
  inventory out and finding a `NOBLOCKMAP` puff, a result whose actor went, 16 queries and one warning,
  another script's and a freed id, and a script waiting mid-loop across a savegame, with the id counter
  surviving a new game and the load. It fails with `ReadIds` taken out.
- `fuactl scenarios reftools`, `netreftools`: `FQ_DATA` and `FQ_HASDATA`, on a client finding its own copies once, the server's
  value of a `FUASYNC` key, and none of its other data.
- `fuactl scenarios netacsqueries`: the blockmap and class queries, the cap and a held query as CLIENTSIDE
  copies on the player's client, an observer and a late joiner, then on the server, each in its own world
  with its own ids; `FQ_PLAYER` finds every player in the game. It runs on the snapshot netcode at
  level 3, the default; at `fua_snap_nolegacy 2` taking out the `NETFL_MIRROR` skip finds every barrel twice on a client;
  with snapshots off, leaving the imp's `SVC_KILLTHING` unsent (`fua_debug_netdrop=55`) fails the
  clients' alive and dead filters.
