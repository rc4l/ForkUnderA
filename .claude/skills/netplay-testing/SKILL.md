---
name: netplay-testing
description: >-
  How to test real netplay in ForkUnderA: a locked server and clients on loopback (fuactl netplay), simulated ping and loss per client, comparing a server's world with a client's (netdiff), capturing what a server sends (netcap), and writing a hosted scenario that fails first, with observer clients where they judge something. Use for any change to netcode, the transport, unlagged, client prediction, server sends, or anything a netgame splits between machines, and whenever a report says desync, rubber-banding, missed hits or "the other player didn't see it".
---

# Testing netplay

The wire format has unit tests (`netcode-testing`). This skill is for what only a running netgame shows:
whether a client ends up holding the server's world, whether players who did not cause a change see it,
and whether unlagged puts targets where the shooter saw them. All of it runs on loopback, locally; CI
plays no game (`AGENTS.md`), so these never go in a workflow.

Run from `tools/fuactl` as `node src/cli.mjs …`, with `FUACTL_ENGINE` at the build to test.

## A netgame in one command

```bash
node src/cli.mjs netplay --players 1 --observers 1 [--map MAP01] [--iwad W] [--file a.wad] [--lag 100,0] [--loss 0,10] [--cvar k=v] [--server-cvar k=v]
node src/cli.mjs netdiff            # the server against every client of the running set; exit 1 on a difference
node src/cli.mjs netcap record --out cap --seconds 5   # what the server wrote for each client, to cap.netcap
node src/cli.mjs netcap diff a.netcap b.netcap         # commands whose counts changed, and where each client's stream parts
node src/cli.mjs netplay --quit     # stops the set by its tokens
```

- The set is a locked dedicated server (bridge `--port`, default 7820, game port 10820) and clients on the
  ports above it, all bound to `127.0.0.1` so no firewall prompt appears. Each client joins as a player and
  the command returns once the server holds every one spawned (`net.state`). It is recorded in
  `.netplay-session.json` for the other commands.
- `--cvar` reaches the clients alone and `--server-cvar` the server, as a scenario config's `clientCvars` and `serverCvars` do; every hosted server runs the snapshot netcode at level 3 (`SNAP_SERVER_CVARS`: `fua_snap 1`, `fua_snap_send 1`, `fua_snap_nolegacy 3`) unless `--server-cvar` or the config says otherwise, and a scenario run plays only its level 3 configs unless `--config` names others.
- `--lag` and `--loss` are per client, comma-separated: `fua_net_fakeping` adds that many ms to the client's
  round trip (half each way) and `fua_net_fakeloss` drops that percent of its packets each way
  (`features/net-transport`). `--jitter` (`fua_net_fakejitter`) holds each packet up to that many ms more, in
  order, so packets arrive in bursts. A lone value applies to every client; a scenario config takes `jitter` too.
- `--for-user` leaves the first client's input unlocked for the user to play, with every other client locked.
- Ports: the user's own game is on bridge 7801; netplay uses 7820 and up and game ports 10820 and up, the
  scenarios 7840 and 10840 by default. A game port is always its bridge port + 3000 (`--port P` on netplay and
  scenarios hosts on P+3000), so a session's own bridge port (787x) keeps its game port its own too; an engine that
  finds its game port taken binds the next one up, and fuactl then stops the set rather than let its clients join
  another session's server. Quit by token (`netplay --quit`, `quit --port P`), never by process name.
- Cheats are on from launch (`sv_cheats 1`), since a latched change reaches a joined client only with the next
  map; `god` and `give` typed on a client work, and so do the dev-mode tools (`features/dev-mode`), which a
  client of a server without cheats is refused. A scenario config's `cheats: false` launches without. `setpos` and `sim.pause` are refused in a netgame: drive players with
  `+forward`, `+attack`, `input.look`, or place them with the map's starts.

## Reading a netgame

- `rpc net.state`: role, a client's connection, the server tic it last heard of and its ping, a server's
  clients with each one's slot state, ping and last confirmed tic.
- `rpc player.camera` on a client: where its player stands, and its `fov` and `desiredFov`, which a server's
  `sv_minfov` and `sv_maxfov` bound.
- `rpc player.layers '{"player":N}'`: every weapon layer of a player (default the console player), each with its
  state's owner and offset, sprite, frame, tics, offsets, scale, rotation, pivot, alpha, flags and translation.
- `rpc world.actors` lists synced actors by network id, each with its `fz` floor, `clip` floorclip and
  `px`/`py`/`pz`, where it was when its tic began, which the renderer interpolates from
  (carried inventory left out, `owned: 1` keeps it), and its `rf`/`rf2` render words. On a snapshot
  client an id held by a mirror alone (level 3) lists that mirror, marked `mirror: 1`, and `mirrors: 1`
  lists every mirror beside the legacy copy that shares its id (levels 1-2), which is what the client draws;
  `dormant: 1` marks a dormant actor, an undrawn light among them, `all: 1` lists lights at all, and
  `members: 1` adds each actor's speed, friction, step and drop heights, special, reaction time and args;
  `world.sectorstate` and `world.sidestate` page through the map's look. `sim.hash` is not comparable
  between a server and a client. `rpc world.cameratextures` lists each camera texture's camera by
  net id, a level-3 client's mirrors marked `mirror: 1`. `rpc world.thinkers {class}` counts live
  thinkers by class, to hold a client's sector light thinkers to the server's. `rpc world.skybox`
  gives the default skybox's class and tid, or null, a mirror marked `mirror: 1`; `{sector}` adds
  that sector's ceiling and floor skyboxes and its `noceiling` and `nofloor` bits.
  `fua_dev_requestsnapshot` (dev mode) has a client in the game ask for its full update again.
- `netdiff` compares the map once and the actors against the server's history at the tic each client last
  heard of, leaving the client's own predicted pawn's position out. Settle movers before trusting a map diff.
- `fua_unlagged_report [reset]` (server and client): each hitscan's target where unlagged rewound it on the
  server, and where the shooter's own client held it, its mirror at snapshot level 3.
- `stats latency/` on a client: `packet_to_frame_ms` from a packet applied to the frame that drew it,
  `input_to_frame_ms` from input to the first frame after a tic carried it. `perfgate` and `abperf` run
  against any one instance of a set by `--port`; a server's tick is under `sim/`.
- `stats net/`: bytes and packets in and out a frame.

## A hosted scenario

`compareNetplay` (template.mjs) builds the scenario's map and, for each of its `configs`
(`{ name, players, observers, lag, loss, serverCvars, clientCvars, broadcast }`), brings up a set and hands it
to `judgeNetplay(set, label, { wadPath, config })`. The models: `netsync` (scripted changes, a kill, a late
joiner), `unlaggedhit` (rewound hits), `unlaggedmissile` (missiles run through lag), `netbroadcast` (what an observer sees of another's actions),
`waddownload` (fetching a missing wad, two clients at once), `lanbrowse` (a LAN listing joined) and
`netmapstate` (every family only a server writes of a sector and a line, and a wall's offset, scale and flags, each on a wall of its own so a late joiner gets them by the commands that write a side past its setters), `netstall` (ping measured through a
server tick stalled by `fua_debug_server_stall_ms`) and `farhitscan` (a pistol at 400 monsters 6,400+ units away, each
shot's client trace against the server's, what the observer holds) and `netmapchange` (`changemap` through the
intermission, each client's own `reconnect`, then `map`, each judged on the accounts, playing, the world and a
kill) and `netmusic` (ACS `SetMusic` and `SetMusicVolume` from the server, the song and volume the player and a
late joiner after each hear, and each one's music cache, from a wad and from a deflated pk3) and `netjoinstomp`
(joiners spawning onto starts that monsters hold, each corpse the telefrag threw held where the server stopped it). `fireUntilDead` holds a client's fire on the first live actor of a class and `joinGame` waits a join out. A config's `maps` limits it to those maps, and its `wad`
(a wad or a pk3 buffer, such as udmf.mjs's `pk3(files, { deflate: true })` writes as mods ship them) replaces the
scenario's file for it. After each judge it fails an instance
whose netcode seams another thread entered (`fua_seams`), a client whose render copy missed a change its change
logs should have listed (`fua_copy_prescan_check`, on for every client from launch, late joiners included, since
a late joiner takes the set's client cvars; `fillMisses`), and a server that sent a map change a tic late because
no Touch marked it (`fua_net_replication`; `fua_net_replication_misses 1` prints each).

- **ACS on every machine.** `src/netacs.mjs` runs a single-player ACS scenario's scripts on a netgame:
  `withNetCopies` makes each step's script NET and adds its CLIENTSIDE copy (number + 1000) and script 30000,
  which starts a copy on every client as a mod's server code does; `runSteps` runs each step on the clients,
  then on the server (so the server's answers show no copy reached it), keeping each machine's output by tag
  for the scenario's own judge (a step's `clients: false` or `server: false` runs it on one side, such as a
  server-only removal); `netJudge` is the usual judgeNetplay, the steps then a late joiner's; `changeMap`
  follows a changemap to every client. A machine whose right answer differs from single player's (a synced
  actor's health, state a late joiner arrives to) names it, as `netacsparity`'s `ANSWERS` do through
  `answerFor`; library scripts get their copies in their `.bcs` (`netacsfuncref`).

- **Joining as a player does.** `addClient(set, { files: [], via: "browser" })` launches a client without the
  set's wads and joins from its browser (`browser.add`, `browser.select`, `fua_join_selected_server`) with
  the browser on screen, since a download that finishes with it shut waits for the player to come back;
  `via: "lan"` waits for the server's LAN announce instead (`broadcast: true` in the config). Clients ask
  no public server registry.

- **Running many at once.** `scenarios 'net*' --jobs 3 --port P` runs the scenarios three side by side, worker k
  on P + 20k (`WORKER_PORT_SPAN`): netgames always, the others on the hidden desktops a suite uses unless their
  comparison is marked `alone`. The longest (by the last run's times) start first, and one that fails beside
  others runs again alone, only the games that failed, passing if it passes there;
  each line ends with the scenario's time. A gate that knows
  some scenarios fail (a mode not finished yet) lists them in a file for `--expect-fail FILE`, one
  `scenario FAIL ...` line each, the start of that scenario's FAIL line: a scenario failing only listed lines is not
  run again alone and does not fail the run, any other failing line still does, and an entry that no longer fails
  is named for dropping. `tools/fuactl/expect-fail.txt` is the list gate runs use (`--expect-fail expect-fail.txt`
  from tools/fuactl); add a known failure there with its reason, and drop it once it passes. `--quick` keeps each netgame's first config per map (its plain LAN one),
  for a small change's check before the full run before a PR. A set's first client boots beside its server;
  later ones wait for the one before, so each keeps its player number.

- **Make it fail first.** `scenarios NAME --side CONFIG --cvar fua_debug_netdrop=ID` leaves a server command
  unsent (`ID` or `ID/EXT`, named by `netcap`), and `--cvar fua_debug_unlagged_ticoffset=3` makes a client
  report a server tic three behind; a list of ids is one value (`fua_debug_netdrop=151,135`), and
  `fua_debug_server_stall_ms` stalls the server's tick once a second. A netgame scenario that passes with the
  fault switched on tests nothing.
- **Hold the server to the change first.** Agreement between two worlds that never changed proves nothing,
  so check the server's own world did what the script or player meant before comparing.
- **Compare a world at rest.** A client steps a walking monster along its direction itself and the server
  corrects it only when it turns, so a live, chasing monster reads up to a step off (8 units for a zombieman);
  kill what woke before `clientAgreement`. And a gunshot wakes every monster that hears it with sight of the
  shooter, deaf (`ambush`) or not: keep sleepers in a closed room or past two `blocksound` lines
  (`m.block(..., () => ({ blocksound: true }))`, as `farhitscan` and `netmapchange` do).
- **Judge by state read at the server's tic, not by pictures**: what a client draws depends on its view and
  timing. Coarse picture checks only, if any.
  Except where the mesh is the question: a client's state can agree while it draws the map's start, so `netonetime`
  (one-time switch and lines, a reconnect, a late joiner) also compares each client's pictures from one spot with the
  player's own before it left; see the `moved-sectors` skill.

## When to add an observer

| Add one | Why |
|---|---|
| A change one player causes (doors, pickups, kills, projectiles, gunfire) | a send only to the causer, or a change only predicted there, looks right everywhere but on everyone else |
| How a remote player looks (position, angle, animation) | that is what an opponent aims at |
| Hit results (pain, death, frags) | the server judges the hit; the observer proves the result reached everyone |
| Late join (`addClient(set, { role: "latejoin" })`) | a joiner must get all state |
| One client on a bad link (`--loss 0,10`) | each client must converge on its own |
| Two clients downloading from one server | wad-serve's admission only runs with concurrent clients |

Not for: the feel of a player's own movement (only the acting client and the user judge that), the wire
format (unit tests), server-only measures (tick time, ping), or single-client flows.
