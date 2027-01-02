# net-client

What a client does with what arrives from its server.

- A packet from the server is unreliable (parsed at once), reliable (sequenced and stored) or stray, with
  neither header (`ComputePacketHeaderKind`). A stray one is dropped with a warning naming its first byte:
  reading a sequence from its body set the highest received sequence to garbage, and the client quit with
  "Missing more than 2048 packets".
- The stray packet was the server's `SERVER_LAUNCHER_IGNORING`: a client's server browser queries the server
  it plays on, and a second client from the same address within ten seconds is told it is ignored. That reply
  now goes to the browser (`features/server-browser` `ShouldRouteToBrowser`). Two players behind one address
  (a household, a LAN party) hit it; `netsync`'s observer hit it on every other join.
- A sequence that jumps by more than 256 is warned about, and the quit names both sequences.
- The packet ring uses all its `PACKET_BUFFER_SIZE` slots (`ComputeNextPacketSlot`); its index was a byte, so it
  kept 256. With every slot live the stored bytes can wrap over a packet still waiting for a gap to fill, so a
  slot whose bytes a new packet lands on is forgotten (`ComputeOverwritesSlot`) and asked for again.
- A reliable packet that arrives past the next one waits until the gap fills
  (`ComputeReliableWaits`). Each stored packet keeps its arrival, and the drain times its wait;
  the sound commands it carries are counted by kind with that wait (`ComputeNoteHeldSound`), and a
  hold runs while any received packet waits (`ComputeNoteWaiting`). features/net-snapshot's report
  prints the window (`CLIENT_ReliableHoldStats`, `ComputeHoldReport`) as `[snap] reliable holds`
  and `[snap] held sounds` (`netsoundloss`).
- A datagram's parse reads its arrival as now (`SocketParseScope`, `ParseClockMS`, `ComputeParseClockMS`): the
  stored packets' arrival and hold times above and features/net-snapshot's fold clock. A threaded client parses
  what it set aside up to a tic after it arrived, and timed at the parse the holds and the mirrors' motion moved
  with the tic boundary. A demo's packets read `I_MSTime`. A pong echoes the server's time advanced by that wait
  (`ComputePongTime`), so the server reads the ping as answered on arrival: a ping a tic high rewound unlagged too far.
- A parse that writes, or may write, a sector, side or line says so (`NoteMapWrite`, read as `MapWrites`): the
  sector, line and side lookups of the spec's commands (`CLIENT_FindSectorByID` and the rest; a sector's sounds
  count too), the hand-written mover, texture, by-tag and script commands, a full update's start, and
  features/net-snapshot's mover, polyobject and GONE records. features/gamecopy's fill then compares the map whole
  instead of trusting the tic's end scan. A write missed here is taken by the next tic's scan, a tic late.

- A player the server's `map` command disconnects (`SERVER_ReconnectNewLevel`) reconnects without
  `CCF_STARTASSPECTATOR` (`ComputeRejoinsAfterMapNew`, `ComputeConnectFlags`), so it comes back playing where
  every client used to come back spectating (`netmapchange`). The server's own rules (join password, teams, join
  queue) still decide.

- `-connect` with `-joinlink <name>` is a link's join (a browser page made for one experience, `tools/web/README.md`): the join
  screen and a failure name it, a failed one opens the server browser on the reason, and one that lands spectating asks to
  play at once (`ComputeAsksToPlay`, `NoteLinkJoinStarted` in `features/server-browser`), which puts the player in line when the
  game can't take them yet. `cl_startasspectator 0` only leaves such a player watching.

- An actor the server places stands on the floor under its box, but never above the height the server gave it
  (`ComputeServerHeldFloorZ`). When the box floor read above that height (a position a fraction of a unit off put the box
  over one more step), the client fell back to the floor under the actor's centre, and gravity dropped it there: on
  narrow stairs an Arachnotron the server held at -64 lay dead at -128 on every client (`netmonsterstairs`). A spawn
  the server sends, as a late joiner gets every actor, reads the box floor the same way, where it read the centre's (after
  the 3D-floor pass in `CLIENT_SpawnThing`, which set the centre's floor again and undid it when it ran first).
- `P_CheckPosition` stops at the first actor it touches, before it reads a line, so an actor the server places
  against another kept the floor under its centre: a Mancubus touching an Arachnotron on narrow steps sank 48 on a
  client. Its floor is then read from the map's lines alone (`ComputeRereadFloorFromLines`, `P_FindFloorCeiling`),
  except for the console player, whose prediction keeps its own.

## Owns

`cl_main.cpp`, `cl_main.h`, `cl_commands.cpp`, `cl_commands.h`, `cl_pred.cpp`, `cl_demo.cpp`, `cl_demo.h`,
`cl_statistics.cpp` and `cl_statistics.h`.

## Public header

`cl_main.h` (the connection, the server tic it holds), `cl_commands.h` (what a client sends) and `netclient.h`
(`CopyPackets`, the server packets applied that may change the render copy, which it refills on; `MapWrites`; `ParseClockMS`).

- A stop of a player's sound channel (`A_StopSound`, `A_StopSounds`, `A_StopSoundEx`) is the server's to tell, in its
  place among the sounds it tells: a client leaves every actor's to it but its own player's
  (`LeavesStopToServer`), whose weapon it runs a ping ahead. Every client runs every player's weapon a tic or two
  off the server's sounds, so its own stop cut the shot that followed.
- What a client stopped itself on a player it notes (`NoteOwnStop`, for two seconds), and the server's word of the same
  stop, a ping later, uses the note up (`ComputeTakeOwnStop`) and ends only the sounds the server started (`CHAN_TOLD`,
  `S_StopToldSound`): before, it cut the shot the player's own weapon had fired since (`netownshot`, `netownloop`). A stop no state here
  ran, as ACS `StopSound`'s, ends all.

## Files

- `computation/packetheader_compute.{h,cpp}` with its `_test.cpp`.
- `computation/copypacket_compute.{h,cpp}` (`ComputeCommandChangesCopy`) with its `_test.cpp`.
- `computation/reliablehold_compute.{h,cpp}` (the hold report's window and figures) with its
  `_test.cpp`.
- `computation/rejoin_compute.{h,cpp}` with its `_test.cpp`.
- `computation/netstats_compute.{h,cpp}` (`ComputeSharePercent`, the percentage behind `stat nettraffic`'s
  compression factor and zstd share from Zandronum 3.3, called by `cl_statistics.cpp`'s tracker getters)
  with its `_test.cpp`.
- `computation/serverfloor_compute.{h,cpp}` (`ComputeServerHeldFloorZ`, `ComputeRereadFloorFromLines`) with its `_test.cpp`.
- `computation/parseclock_compute.{h,cpp}` (`ComputeParseClockMS`) with its `_test.cpp`.
- `computation/netgraph_compute.{h,cpp}` (where `cl_netgraph`'s graphs, gridlines, points and legends land, from
  Zandronum 3.3; `cl_statistics.cpp`'s `NetGraph::Draw` only draws them) with its `_test.cpp`.
- `computation/movedrain_compute.{h,cpp}` (`ComputeConsistentArrivals`, `ComputeMoveDrainOrder` on the server's own
  `ComputeRunsSecondMoveCmd`, `ComputeTickSavesPrevPosition`) with its `_test.cpp`.
- `computation/ownstop_compute.{h,cpp}` (`ComputeNoteOwnStop`, `ComputeTakeOwnStop`) with its `_test.cpp`.
- `netclient.{h,cpp}` (the packets applied), `rejoin.{h,cpp}` (the map command's reconnect) and `ownstops.{h,cpp}`
  (who stops a player's sounds).

## In-engine hooks

- `cl_main.cpp` `ServerCommands::MovePlayer` and `MoveLocalPlayer` go into the player's move buffer, and
  `UpdatePlayerExtraData` into its extra-data buffer, while `CLIENT_UsingCommandBuffers` says so (`cl_buffercommands`,
  or in a clientside demo's playback what its recorder used, Zandronum 3.3), and `CLIENT_TickCommandBuffers`
  drains each kind by `ComputeMoveDrainOrder`, from `CLIENT_Tick` and from `g_game.cpp` `G_Ticker` after a playback's
  packet; `p_mobj.cpp` `AActor::Tick` leaves a buffered player's previous position to that drain
  (`tools/fuactl/scenarios/netmovebuffer.mjs`, `tools/fuactl/scenarios/clientdemo.mjs`).
- `stats.cpp` `FStat::PrintStat` draws the net graph above the stats while `nettraffic` is one
  (`CLIENTSTATISTICS_DrawNetGraph`, `tools/fuactl/scenarios/netgraph.mjs`).
- `cl_main.cpp` `CLIENT_ParsePacket` is the seam `net/parse`, owned by the main thread, and counts the packet
  (`NoteCopyPacket`) for `features/gamecopy`'s fill, unless its every command is a sound or a ping
  (`computation/copypacket_compute`, `ComputeCommandChangesCopy`).
- `cl_main.cpp` `CLIENT_ReadPacketHeader` (the header kind, the ring slot, the overwritten slots, the jump warning) and
  `CLIENT_CheckForMissingPackets` (the quit's sequences).
- `cl_main.cpp` the hold report: `CLIENT_ReadPacketHeader` stamps a packet's arrival and whether
  it waits, `CLIENT_GetPackets`' drain times each parse and notes the hold, and each sound
  command's `Execute` counts itself (`client_NoteHeldSound`).
- `cl_main.cpp` `CLIENT_GetPackets`: `SERVER_LAUNCHER_IGNORING` is among the launcher replies routed to the
  browser.
- `cl_main.cpp` `MapNew::Execute` (`NoteMapNew`), `CLIENT_AttemptConnection` (`ConnectFlags`), and
  `EndSnapshot::Execute` and `CLIENT_QuitNetworkGame` (`ForgetRejoin`).
- A client never tells its server its screen size: ACS `GetScreenWidth` and `GetScreenHeight` are 0 in a script the server runs, and a
  CLIENTSIDE script's own screen. Zandronum sent it from every frame of a resize, and 100 in ten seconds is a command flood, which bans;
  the server reads past an older client's `CLC_SETVIDEORESOLUTION` (`tools/fuactl/scenarios/netresize.mjs`).
- `cl_main.cpp` `CLIENT_MoveThing` (the floor read again from the lines when blocked, then `ComputeServerHeldFloorZ`) and
  `CLIENT_SpawnThing` (`ComputeServerHeldFloorZ` after the 3D-floor pass).
- `s_sound.cpp` `S_StopSound` on an actor (`NoteOwnStop`) and `S_StopToldSound` (`TakeOwnStop`), which `cl_main.cpp`
  `ServerCommands::StopSound` calls; `cl_main.cpp` marks the actor sounds the server starts `CHAN_TOLD`.
- `thingdef_codeptr.cpp` `StopSoundFromState` (`LeavesStopToServer`), and on a server the stop told once.
