# event-scripts

Starts typed ACS scripts (`OPEN`, `ENTER`, `EVENT`, `KILL` and the rest) without looking through every script, hands a
damage event's three actors to its scripts without a temporary actor, and lets a mod say which events an `EVENT` script
handles. Modder reference: [`docs/modding/lumps/MAPINFO.html`](../../../../../docs/modding/lumps/MAPINFO.html#event-scripts).

- **Scripts by type.** Each ACS module lists its scripts of each type once, when their order is final (`IndexTypedScripts`).
  An event walks that list in the order the module holds it, modules in load order, so the scripts that start and their
  order are what the walk over every script gave.
- **A damage event's actors.** `GAMEMODE_HandleDamageEvent` keeps target, source and inflictor in a `DamageEvent` on the
  stack, and each script copies them as it is made. It used to spawn a `MapSpot` for every hit to carry them. Events nest,
  each with its own. A target one script removes reads as no actor in the next, and one it morphs as the morphed actor
  (`SubstitutePointers`), as the `MapSpot`'s pointers did.
- **The `MapSpot`'s random draw stays.** Spawning it drew once from the `SpawnActor` stream, so each damage event still does,
  handled or not. Without that draw a demo recorded earlier plays with other numbers after its first hit.
- **`fua_eventscript`.** Each `EVENT` script has a 64-bit mask of the events it handles, all of them unless MAPINFO lists
  it. The masks of the loaded scripts together say which events any script handles; another event ends before anything is
  prepared, with the result it was given. Zandronum's events count from 0 and have the low 48 bits, FUA's own from 1000
  and have the high 16. The build fails if an event has no bit of its own (`gamemode.cpp`).
- **Lists are matched by text.** Making an `FName` as MAPINFO is read would give the name a lower index, and named scripts
  sort by index, so a listed script would change its place in its module.
- **Always quoted.** An engine without the key skips a list of strings, but its scanner takes a bare `40,` as one word and stops at the
  string after it, so a bare number is an error here too.
- **Started by hand.** `ACS_Execute` on an `EVENT` script ignores the lists and, for a damage event's number, still reads
  the activator's own target, master and tracer.

## Netcode

Nothing on the wire changes. A `CLIENTSIDE` event script is sent with the damaged actor as its activator. It was sent with
the `MapSpot`, which no client ever had, so each client waited for it and then ran the script with no activator.

A client starts no event scripts, so damage it deals itself, to an actor of its own, now stays as it was. It used to
become 1 for an actor with `+USEDAMAGEEVENTSCRIPT`.

## Hooks

- `p_acs.cpp`, `p_acs.h`: `IndexTypedScripts`, `StartTypedScripts`, `CountTypedScripts`, `StaticUnloadModules`, `DLevelScript`'s constructor.
- `gamemode.cpp`: `GAMEMODE_HandleEvent`, `GAMEMODE_HandleSpawnEvent`, `GAMEMODE_HandleDamageEvent`. `gamemode_enums.h`: `GAMEEVENT_e`, for its names.
- `gi.cpp`, `g_mapinfo.cpp`: the key, and its reset before MAPINFO is read again. `dobject.cpp`: `StaticPointerSubstitution`.

## Tests

- `computation/eventscripts_compute_test.cpp`: the lists by type, and the masks.
- `tools/fuactl/scenarios/eventscripts.mjs`, `neteventscripts.mjs`: two libraries that log each start, alone and hosted. The first
  also counts the `SpawnActor` draws of a hit.
