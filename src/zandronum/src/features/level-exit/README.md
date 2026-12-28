# Level exits

With GAMEINFO's `fua_levelexitevents = true`, an exit the map asks for runs the `event` scripts first (`GAMEEVENT_FUA_LEVELEXIT`),
whose result lets it go, holds it, or refuses it. A held exit waits for `fua_ResumeLevelExit()`. For modders:
`docs/modding/acs/Level_exits.html`. Without the key exits work as before, messages included.

- `computation/levelexit_compute.*`: which specials are exits, whether the event runs, what an answer means and does to the line, the
  properties, what a damage floor does, and the savegame record.
- `levelexit.*`: the held exit, the event, the commit, the origin scope and `sv_fua_nodeathexits`.

## How it works

- **Requests and exits are apart.** `G_ExitLevel`, `G_SecretExitLevel` and `G_ChangeLevel` still end the level now, with no event. Only
  the map's own exits (the hooks below) ask first, so an admin's map change, the limits and any new caller never wait.
- **Who asked** comes from an `OriginScope` around the special that runs, active only when that special itself is an exit: ACS
  passes its own trigger line to every special, so a line argument proves nothing. An exit in a script a line started is `BY_SCRIPT`.
- **The exit rules** (`CheckIfExitIsGood`) run at the request, not at the resume. The "exited the level" message and MBF21's kill
  moved to the commit. The next map is worked out there too, so it follows a rotation changed while the exit was held.
- **A held exit's line** counts as repeatable for that activation, so its switch pops back and its special stays.
- **It is forgotten** by any level end or load and by a map reset. The savegame's `fxIt` chunk is read after `G_InitNew`, which clears it.
- **Clients** hold and decide nothing. `A_BrainDie` runs on clients too: with the key on, a client leaves the exit to the server, or
  it would end its own level while the server holds the exit.
- **`sv_fua_nodeathexits`** makes the floors that end a level plain exits: a touch asks, nobody is hurt, everyone lives through an
  MBF21 death exit. It needs no key, and the source stays `BY_SECTOR`.

## Hooks

- `gamemode_enums.h` (the event's number), `gi.h`/`gi.cpp` (the key), `g_level.h`/`g_level.cpp` (`G_IsUnloading`, `G_ResolveExitMap`, the clears),
  `g_game.cpp` (the savegame chunk, the map reset), `p_spec.cpp` (the line's scope and repeat, the message, the floors),
  `p_lnspec.cpp` (the four exit specials), `p_enemy.cpp` (`A_BossDeath`), `g_doom/a_bossbrain.cpp`, `g_strife/a_entityboss.cpp`,
  `g_strife/a_programmer.cpp`, `invasion.cpp`, `sv_main.cpp` and `bots.cpp` (a player who left), `p_acs.cpp` (`ChangeLevel` and the
  functions 24220 to 24222), `features/acs-argcount`.

## Tests

- `LevelExit.*` unit tests.
- `fuactl scenarios levelexit`: every kind and source on UDMF, Doom and Hexen maps, holding, resuming, refusing, saving, the flag, and
  the key off. Its `guide` part runs each example of `docs/modding/acs/Level_exits.html` alone, so a changed example is tested there.
- `fuactl scenarios netlevelexit`: the same online at snapshot level 3, with a late joiner, a player who leaves, admin map
  changes, the time limit and a survival restart, and the guide's vote with two players (`vote`).
- `fixtures/levelexit/lexit.bcs` is their library; compile it with `zt-bcc -target fua` after a change.
