# account-sessions

A player's account is in one place at a time, and what their leave scripts save is there when they come back.

## What it does

- **The last player to leave.** A server with no clients does not run its game, so a `DISCONNECT` script that waits
  (`Delay(2)`) never got to save the last player. The game now goes on for `sv_fua_emptytics` tics (default 35, at
  most 350) after the last client leaves. 0 stops at once, as Zandronum does. A map change or a new client ends the
  countdown, and a server nobody has joined yet never starts one.
- **One server at a time.** Servers sharing one database file (`features/database`) record in it which server each
  account is on. A joiner whose account is still on another server is held for up to 5 seconds, then refused with
  `NETWORK_ERRORCODE_ACCOUNTELSEWHERE`. The client says why and does not go to a spare account.
- **A crashed player.** A joiner who proves an account whose connection here has been silent for 5 seconds replaces
  it: the old connection leaves as on a timeout, its leave scripts run, then the joiner is let in. A connection that
  is still sending keeps its account, and the joiner is refused as before. One silent for 2 to 5 seconds has the
  joiner wait, since it may be either. `features/join-admission` lets such a joiner past `sv_maxclientsperip` as far
  as this decision, and one with another account is refused while their address is over the limit.

## How a join goes

1. `SERVER_FuaAuthReadProof` checks the proof and calls `Proven`. The slot now waits.
2. `ComputeJoinStep` decides from the facts, at once and then each tic: another connection here, leave scripts still
   running, and the account's state in the database.
3. `Admit` sets the client's account name and `SERVER_FinishLevelAuthentication` goes on with the join.

Nothing here blocks the game: the database part runs on the writer thread, and the join asks for its state.

## How an account leaves

`Left` starts the leave time when the client had spawned. When it is over, and no other connection here has the
account, `DATABASE_ReleaseAccount` gives it up once every write queued by then is in the shared file.

## Files

- `computation/accountsessions_compute.{h,cpp}`: the decision, the empty server's countdown and the leave times, with their `_test.cpp`.
- `accountsessions.{h,cpp}`: the slots, the cvar and the calls below.

## In-engine hooks

- `features/identity/zx_identitynet.cpp` `SERVER_FuaAuthReadProof`: `IsWaiting`, `Proven`.
- `sv_main.cpp`: `SERVER_AuthenticateClientLevel` calls `Answer`; `SERVER_DisconnectClient` and
  `SERVER_SetupNewConnection` call `Left`; `SERVER_Tick` calls `Tick` after `G_Ticker`.
- `g_game.cpp` `G_TickerBegin`: `PlaysimRuns`. `g_level.cpp` `G_DoLoadLevel`: `LevelChanged`.
- `cl_main.cpp` `CLIENT_ProcessCommand`: the refusal's message.
- `accountsessions.cpp` calls `features/join-admission`: `Proven`, `LetIn`, `OverLimit` and `IsEarlyExtra`.

## Limits

- With every slot taken, a crashed player's own silent connection may hold the last one. The server is full to them
  until it times out, since the check for a free slot comes before the proof.
- Changing a database setting that reopens the file (`fua_db_sessions`, `fua_db_queue`, `databasefile`, …) lets go of
  this server's accounts for a moment before it asks for them again. A join on another server in that moment gets in.
- Servers on different machines do not share a file, so they do not share this either.

## Testing

`fuactl scenarios netdbsessions` runs two servers on one file with clients holding copies of one key: leaving one
server for the other, a copied key, a hung server, a killed one, both asked at once, a killed client, a client whose
engine restarts as it joins (`features/identity` keeps its key), and the last player's leave with `sv_fua_emptytics` at its default and at 0.
