# Leaving players

`GAMEEVENT_FUA_PLAYERLEAVING` (1001) runs the `event` scripts while a player who leaves the game still has their body and inventory, so
a mod can save them. `DISCONNECT` scripts and `GAMEEVENT_PLAYERLEAVESSERVER` start after both are gone, and keep their timing. For
modders: `docs/modding/acs/Leaving_players.html`.

- `computation/playerleaving_compute.*`: the event's numbers, who leaves the game, and when the event runs.
- `playerleaving.*`: `BeforeLeaving`, which unmorphs the player and runs the event, and `IsLeaving`.

## How it works

- **Once for each start of the `DISCONNECT` scripts, before them.** `ComputeLeavesGame` decides both: a player or a dead spectator leaves
  the game, a true spectator does not. The caller works it out before the event, so a handler cannot part the two.
- **Before anything of the player's goes.** A disconnect resets custom player values, shaders and view fog first and drops important items
  later, so the event comes before all of them.
- **A skull is the body.** `A_SkullPop` gives the inventory to the skull and makes it every script's activator.
  `PLAYER_SetSpectator` puts the old, empty body back, so the event runs before that.
- **While the event runs the player cannot leave again.** `IsLeaving` has a disconnect, a bot's removal, a change to spectator,
  `KickFromGame` and `SetDeadSpectator` for that player do nothing, since the leave they are in goes on after the event.
- **A handler may change the body.** `BeforeLeaving` unmorphs the player again and clears `players[].mo` when the body was destroyed, so
  callers read it afterwards. The server disconnects a spectator without a body, as it does any player without one.
- **Database writes** made in the event are committed by the same tic's `DATABASE_EndTic`, which runs on an empty server too. The
  event comes before `zx::accounts::Left`, so the account is released after them (`features/account-sessions`).
- **The wire** carries nothing new, and clients run no event scripts.

## Hooks

- `gamemode_enums.h` (the event's number).
- `sv_main.cpp` `SERVER_DisconnectClient`, `bots.cpp` `BOTS_RemoveBot`, `p_interaction.cpp` `PLAYER_SetSpectator`.
- `p_acs.cpp`: `KickFromGame` (`ACSF_ForceToSpectate`) and `SetDeadSpectator`.

`d_net.cpp`'s peer-to-peer leave has no event.

## Tests

- `PlayerLeaving.*` unit tests.
- `fuactl scenarios netplayerleaving`: every way to leave a server, dead spectators, handlers that act on their player, an idle and a
  hung client, a server killed after its last player left, and no handler.
- `fuactl scenarios playerleaving`: bots and spectating without a server.
- `fixtures/playerleaving/leaving.bcs` is their library; compile it with `zt-bcc -target fua` after a change.
