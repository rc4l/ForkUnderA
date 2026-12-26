# features/gameloop

The single-player loop: each tic's schedule, inline or on the game thread, the handoff's work around it, and the
HUD recorded for the frames drawn beside it. It sits above `features/gamecopy`, `features/frame` and
`features/draw2d`, and uses `features/handoff`'s seams, queues and worker.

- `loop.cpp` `RunTic`: each tic as TryRunTics runs it, the handoff's work before it (`handoff/before_tic`: console
  and menu tickers, tic-scheduled RPCs, the seen bits the frames marked), G_Ticker's halves (`handoff/ticker_begin`,
  `handoff/ticker_end`) around the playsim's tic (`tic/playsim`), and after it (`handoff/after_tic`: the profiler,
  the trace, gametic, input and the render copy). `FrameBegins` and `FrameEnds` take the main thread out of the
  handoff for a single-player frame, so a handoff seam a frame enters counts as a violation.
- `fua_gamethread` (on by default; `loop.cpp` `GameThreadFrame`, `features/handoff/gamethread.cpp`): the playsim's
  part of a tic (`P_Ticker`) on one worker, started by the handoff after `G_TickerBegin` and taken back after the next tic boundary, so its result
  shows exactly a tic later than inline, smoothly, the frame's blend counted from that boundary (`I_GetTime(true)`).
  Frames beside it (`D_DisplayBesideTic`) read only the copy and the recorded HUD and take no input; one drawn
  after its boundary holds positions (`handoff/held_frames`). `computation/threadedtic_compute` decides each tic's
  schedule: inline whenever GL draws, a wipe, the automap, a menu or the console is up, the demo loop moves on, or
  `fua_copy_check` holds the copy to the live game.
  A quit or restart takes it back first.
- Catch-up while tics run threaded (queue #70): a frame owed more than one tic runs inline only those that fit
  `kInlineCatchUpMs` at the last tic's playsim cost (`ComputeInlineCatchUp`), and the rest go to the game thread a
  handoff each with frames drawn beside them. The tics left owed (`ComputeOwedAfterStart`, `handoff/owed_tics`) take
  the tic in flight back as soon as it finishes and start the next (`ComputeDueWithOwed`), since one take-back a slot
  kept a tic owed for good after a hitch once tics cost more than the budget. A take-back frame fills the render copy
  once, after any tics it runs inline, not at the take-back too: a DnD client's two 13 ms fills in one frame outlasted
  a tic and every other tic ran inline (`fuactl scenarios takebackfill`, with `fua_debug_fill_us` slowing each fill).
  `NetUpdate` makes input at most `kThreadedTicBacklog` tics ahead
  (`ComputeTicBacklogLimit`), so a game whose tics cost more than a tic's time slows down rather than freezing
  a frame per owed tic or answering the player later and later. `handoff/backlog_tics` and
  `handoff/inline_catchup` count both; `fua_debug_playsim_us` makes every tic's playsim that slow
  (`fuactl scenarios ticoverload`). The inline schedule (`fua_gamethread 0`) still catches up in one frame, as stock does.
- One worker while tics fall behind (`computation/oneworker_compute`, `zx::jobs::LimitFrameWorkers`): the frame's
  workers slow the playsim beside them, enough on a Ryzen 7 2700 to run Chillax MAP13 with Complex Doom at 30 tics a
  second where one worker held 35 (623 and 722 of 725 tics). Two windows of 35 clock tics in a row must each lose
  tics to a playsim over its budget, so neither a hitch, long frames nor a game steadily a tic behind starts it. Then
  a 160-tic trial swaps between one worker and all of them every four tics, and one worker stays only where its tics
  took at most 0.92 of the time, start to start; a failed trial waits 10 s before the next, doubling up to 80 s.
  Swapping matters: a fight's own swings passed a plain before-and-after in up to 32% of 80-tic stretches of Sunder
  MAP11 with Complex Doom where nothing had changed, and the swaps in up to 1%. So does the length: 80 tics left those
  swings a standard deviation of 0.04 in the result, 160 leave 0.02 to 0.03. The workers come back once the playsim has room
  for their cost (`ComputeRoomForWorkers`), not when the game has caught up, and a switch back that fails soon doubles
  the next wait. The game thread's own `TicPool` keeps its workers. `handoff/one_worker` counts the tics started
  beside one worker, `fua_gamethread_report` prints them with the trials and the last one's result, and
  `fua_gamethread_oneworker 0` turns it off (`fuactl scenarios oneworker`).
- A tic about to finish at a frame's top (`ComputeTakeBackWaitMs`): the main thread takes a finished tic back only
  there, so one that just missed it waited out another frame, and a 20 ms playsim ran 25 tics a second at 50 fps and 30
  at 60. While the game is behind, the frame waits for a tic that should finish within half a frame, going by the tic
  before the last (`ComputeNextTicMs`), since a fight's costs repeat every second tic, and draws first otherwise. Every tic still gets the frame it starts with. `handoff/takeback_wait` times the
  waits and `fua_gamethread_wait 0` turns them off (`fuactl scenarios takebackwait`).
- `hud.cpp` `RecordHUD`/`ReplayHUD`: the level's HUD drawn into a capture (`features/draw2d` `BeginCapture2D`) in the
  handoff when a tic has run or the layout changed (`computation/hudrecord_compute`), and replayed by every frame
  GL does not draw; `fua_hud_record 0` draws it live, which `fuactl fixture hudcheck` holds it to.
- After each tic it copies the projected decals' owner alpha (`features/levelmesh` `CopyProjectedDecalOwners`)
  with the render copy, so a frame beside a tic never reads an engine decal.
- A pending mode or view size change (`setmodeneeded`, `setsizeneeded`) keeps the next tic inline, so a frame with
  no tic in flight applies it; `fua_gamethread_report` prints the tics run on the thread and the frames held.
- `P_Ticker` leaves whether the tic moved anything in `p_NoInterpolate`, which `TickerEnd` gives the renderer's
  `r_NoInterpolate` with the tic taken back; set from the game thread it froze a frame beside the tic at the full
  blend, and the view lurched a tic and stepped back (queue #51). A tic is taken back on the clock tic after the
  one it started in, where the frame's blend is anchored, unless tics are owed, when the next starts with it. Before each tic `TickerBegin` notes the loaded fonts
  (`V_FontsForTic`), and each frame beside one serves what it asked the main thread for (`ServeAsks`).
- A level-entry autosave arriving while another action such as a map change is pending leaves that action in place
  (`computation/autosaveaction_compute`); it replaced a `map` command sent a tic after arriving, so the game saved
  the level it was leaving and stayed there (`fuactl scenarios umapinfo` on slow Linux runs).

## The client game thread: not for players yet

`fua_client_gamethread` stays a dev-mode switch, off by default, until snapshot level 3 (`fua_snap_nolegacy 3`) is
the default; only then should it be offered to players, in a PR of its own. Like every dev-mode setting, a client
takes it only from a server with `sv_cheats` on.

To visit for smoothness first: with it on, snapshot mirrors (monsters, lost souls, missiles) move unevenly.
`GhostFrame` places them only in a fill, and a threaded client fills only in a take-back's frame: 35 fills a second, 4 or 5
frames apart (27.6–38.5 ms) at 144 Hz, against 47 inline, where arriving packets add fills between tics. Measured
2026-12-16 on Eviternity II MAP02 (one client at 40 ms, snapshot level 3); PresentMon showed the display pacing
evenly either way, so what a player sees is the mirrors' own steps. A fix places mirrors on the frames between tics
without touching them while a tic is in flight, which needs the snapshot code's owner to agree on `GhostFrame`.

## In-engine hooks

- `d_net.cpp` `TryRunTics`: each tic is `RunTic`; `Net_TicsDue` (the tics due, input taken, none run) and
  `Net_PendingLocalTurn` (the turn built and not yet shown, which `R_InterpolateView` adds beside a tic).
  `NetUpdate` holds the input made ahead to `ComputeTicBacklogLimit` while `TicsRunThreaded`, which
  `ComputeTicsRunThreaded` keeps to single player: a client or a server keeps the net layer's backlog, a
  threaded client too, since the server paces its tics.
- `d_main.cpp` `D_RunFrame`: `GameThreadFrame` first in the single-player branch, the frame-top work that can load
  wads or maps or answer RPCs only with no tic in flight, and `FinishInFlight` before a quit or a restart
  (installed as handoff's `SetTicFinisher`, for features below the loop);
  `D_Display` defers a mode or view size change while one is in flight.
- `g_game.cpp` `G_AddViewAngle`/`G_AddViewPitch`: beside a tic they read the console player and level from the copy.
- `features/jobs/jobs.cpp`: the pool leaves a core for the game thread when it is on.
- `d_net.cpp` `Net_DoCommand` `DEM_DOAUTOSAVE`: `ComputeAutosaveAction`.
- `g_game.cpp` `G_Ticker`: `G_TickerBegin`, `G_TickerPlaysim` and `G_TickerEnd`, the playsim's tic split out.
- `p_tick.cpp` `P_Ticker`: sets `p_NoInterpolate` where it set `r_NoInterpolate`; `cl_demo.cpp`'s skipped tics hand
  it over the same way.
- `d_main.cpp` `D_RunFrame`'s single-player branch: `D_PrepareDisplay` (the render copy, its check and the console
  player's camera) in the handoff, then `D_Display` between `FrameBegins` and `FrameEnds`.
- `d_main.cpp` `D_RunFrame`'s client branch: with `fua_client_gamethread` (dev mode) `ClientThreadedFrame` runs a
  client's tics through `GameThreadFrame`; a client starts a threaded tic only while both switches are on
  (`ComputeGameThreadEnabled`), so switching it off mid-game goes back inline at the next take-back, and the input
  backlog is the net layer's either way (`ComputeTicsRunThreaded`). `ClientPacketsAtFrameTop` parses packets with no tic in flight and beside
  one only sets them aside with their arrival (`ComputeClientPacketRead`, `network.cpp` `NETWORK_DeferPackets`);
  `FinishTic` parses them at the take-back, before the fill (`ParseAtTakeBack`). These two alone decide when a
  threaded client's packets are applied. Its tic's packet leaves after the next tic's `TickerBegin`, not at the
  take-back's `TickerEnd` (`CLIENT_HoldTicSend`, `CLIENT_SendTicPacket`): the move went out a tic after it was made,
  and the take-back parse's acks now ride the same packet. `D_PrepareDisplay` attaches a lagging client's notice
  (`computation/clientlag_compute`), which `D_Display` made beside a tic in flight.
