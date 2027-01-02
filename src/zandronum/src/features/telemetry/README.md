# telemetry

What runs in players' builds, what each diagnostic costs and the rules for adding one: `docs/diagnostics.md`.

It is built only with `FUA_DIAGNOSTICS` (test builds; the bridge turns it on). Without it `telemetry.cpp`, `allocwatch.cpp` and `census.cpp`
are not compiled and `telemetry.h` is inline no-ops, so a feature reports through the same lines in both builds and a public one pays
nothing. `NowNs` is the engine's clock in both.

One registry every feature reports its performance through. Counters are named `group/name` and read or fed once a frame. Timed regions work on any thread. A flight recorder keeps the last frames and seconds (`kFrameRows` and `kSecondRows` in `telemetry.cpp`). Console commands, files and the bridge read it, on every platform the engine builds for. `fua_stats` lists every counter there is, so this file names groups and where they come from rather than each counter.

- `telemetry.h`/`.cpp`, the registry:
  - Registering: `Register` takes a `CounterSpec`. A counter is a gauge (a level read when sampled, at most once its interval), a total (summed over a frame) or a timing (milliseconds). `RegisterBreakdown` adds readings made on request, such as memory by tag; one registered with `soaked` false is listed but not judged by a soak.
  - Feeding: `Add`, `Set`, `ZX_COUNT`, `ZX_ZONE` (a scope timed into a timing counter, and into the trace while one is captured) and `Region` (a span timed by hand). `TimedNs` is a timing's running total, for a reader that keeps its own intervals.
  - Frames: `FrameMark` ends a frame and `TicMark` counts a game tic. `NameThisThread` names a thread in traces.
  - Hitches: a frame over twice the recent median and over `fua_telemetry_hitch_ms` is kept with the regions it spent most in.
  - Turning it off: `fua_telemetry 0` stops a diagnostics build's timed regions; the counters stay. A public build has none.
  - Console commands:
    - `fua_stats [json|watch] [prefix]`: the counters as a table, as JSON, or on screen through the stat overlay (`ADD_STAT(telemetry)`). `fua_stats watch off` hides them.
    - `fua_capture start [name] | stop`: every counter each frame and every timed region on every thread, written as `telemetry/<name>.csv` and `<name>-trace.json`. Perfetto and `chrome://tracing` open the trace.
    - `fua_flightdump [name]`: the flight recorder as `-frames.csv`, `-seconds.csv` and `-hitches.txt`, plus its summary.
    - `fua_hitches [n]`: the last slow frames.
    - `fua_memsnap [name]` and `fua_memdiff [a] [b]`: every gauge and breakdown kept under a name, and what changed between two snapshots or between one and now.
    - `fua_soak begin | mark | verdict [warmup] [json] [-prefix ...]`: a mark after each repetition of an action, and whether any count of bytes, objects, handles or threads kept growing past the warm-up (`ComputeSoakVerdict`). A counter registered with `CounterSpec::soaked` false, such as a peak or the heaps' committed bytes, which settle rather than leak, is not judged, and neither is a reading under a `-prefix`. The JSON carries each growth's line and the whole report.
  - Output: `SetFileOfferer` hands a written file to the player, which a browser does as a download. `SetGameReadable`, which the handoff installs, says when the game's own state may be read; the census's thinker counts keep their last value while a tic is in flight. `SetSoakReady`, which `d_main.cpp` installs, holds a soak mark asked for during a wipe until the frame after it has destroyed the wipe's copies of both screens, which would read as memory kept; the browser's soak waits for each mark's line.
- `allocwatch.cpp` replaces the global `operator new`/`delete` (still `malloc` and `free` underneath), except in a ThreadSanitizer build (`features/sanitizer`):
  - It counts the allocations live and made each frame.
  - `fua_allocsites start | report [n] | stop` records each new allocation's call stack from then on. A report lists the stacks still holding the most, named through the platform's symbols.
  - Diligent's memory goes through it too (`EngineMemoryAllocator`, `hwrender/diligent/dgmemory.cpp`).
- `census.cpp`: what the level and the engine's tables hold, the audio channels in use, and the engine's own heap (`GC::AllocBytes`).
- `osprobe.h`, one file per platform that CMake picks (`FUA_TELEMETRY_PROBE`). A reading a platform cannot take stays negative and shows as `n/a`. The heap readings (`mem/heap_bytes`, `mem/all_heaps_bytes`, `mem/heaps_committed_bytes`) walk the allocator's heaps under their locks, which in a big level stalled a frame for about 50 ms twice a second, so they are taken only for a soak, a `fua_memsnap`/`fua_memdiff`, or with `fua_telemetry_heaps 1`, and read `n/a` otherwise:
  - Windows: memory counters, handles, the process heap's summary and every heap's (allocated and committed, so fragmentation shows as their gap), DXGI's per-process video memory, and the breakdown `mem/win/`, committed memory by kind (private read-write, executable, other, mapped), which places growth outside every heap. Stacks come from `RtlCaptureStackBackTrace` and names from dbghelp, whose session `SymbolNames` opens per call under `DbgHelpLock`, which the bridge's sampler holds too.
  - Linux: `/proc/self/status` (read through `features/fileio`), open descriptors and glibc's heap statistics.
  - macOS: the task's VM info, threads, descriptors and the malloc zones.
  - Linux and macOS share `osprobe_stack_posix.cpp`: stacks from `backtrace` and names from `dladdr`.
  - The browser: wasm memory and the heap in use, the JavaScript heap where the browser reports one, and every WebGPU buffer and texture the page made and has neither destroyed nor collected (`web/gpu.js` `track`), in all as `gpu/process_bytes` and by label as `gpu/page/`.
- `computation/telemetry_compute.h`, tested: everything above that is arithmetic or text, from the frame ring and its statistics to the soak verdict, the hitch report, the tag ledger, texture sizes and the throttle gauges are read under.
- `computation/allocsites_compute.h`: the allocation table `fua_allocsites` records into. It is fixed in size when made, so recording never allocates. Its stack text drops the allocator's own frames. Tested.

`fuactl` drives all of it (`tools/fuactl/src/telemetry.mjs`):
- Views of the console commands: `console`, `stats`, `record`, `flight`, `hitches`, `memsnap` and `memdiff`.
- `soak`: repeats an action, `reload` or console texts separated by `|`, each that starts a level waited on and `check: resize WxH` sizing the window; prints each cycle's time and frame time and fails on growth or a slowdown; `--ignore` leaves readings out, and `--judge-port` judges another instance, a server the soaking one joins and leaves.
- `compare`: two `fua_stats json` readings side by side.
- `perfgate`: the counters at a view against this machine's saved baseline, kept under `~/.forkundera/baselines/`.

The `soak`, `wadsoak` and `wadsoaktitle` scenarios, the browser checks on reloading and on what a level change lets go of, and `tools/web/probe.mjs --soak` run the soak. `tools/zone-tripwire.sh` keeps every counter named `group/name`, every timed region's name to one site, and every zone `perf.ticprof` reads timed.

## Found with it

- Every new game leaked each player's userinfo CVars, because `TMap::TransferFrom` replaced them without deleting them (`userinfo_t::TransferFrom`), found with `fua_allocsites`.
- A frame of about 50 ms every 500 ms while flying a Sunder MAP11 fight was the probe walking every heap for its gauges on the main thread, found by `record` (the slow frames 500 ms apart, no timed region covering them) and then `sample --stacks` (`HeapSummary` under `FrameMark`).
- Above 1080p the light cluster table overflowed and every pixel looped over every dynamic light: a Sunder MAP11 fight spent about 25 times the GPU time on the world that it needed, found by `record` per setting from the player's save and a cliff between two window sizes; the grid is now the same cells at every resolution.
- A browser numbers WebGPU textures and buffers apart, so a buffer sharing a kept texture's handle was left for the garbage collector (queue #48), found by comparing `gpu/page/` with `gpu/mem/tag/`.
- A `wad_reload` restart leaked what startup makes and only exit freed: actor light lists, the Huffman codec, the client's net buffer, weapon order entries and the startup screen; a music change leaked its reader and WAD handle, and a sound load a reader; the backend kept its textures for freed materials at the title. Found by soaking reloads and diffing two `fua_allocsites` reports.
- Every Vulkan level load kept about 4.5 MB on NVIDIA, whose driver holds on to a freed descriptor set's memory. Each fill of the material array made 22 new 4098-descriptor sets, about 18 fills a level, and every batch got one more for a binding the array made unneeded. Found by diffing the process heap's blocks by size, then catching the driver's requests of that size with their stacks. The fills now share 2 bindings and refill retired ones, and batches on the array make none.

## In-engine hooks

- `features/framephase/framephase.cpp`: each phase feeds `phase/<name>`, and `FrameBoundary` calls `FrameMark`.
- `d_net.cpp` `TryRunTics`, `g_game.cpp` `G_Ticker` and `p_tick.cpp` `P_Ticker`: the `sim/` zones and `TicMark`, which the bridge's `perf.ticprof` reads (`features/mcp-bridge/computation/ticprof_compute.h` names them).
- `features/levelmesh/staticmesh.cpp` `MeshRegisterPiece`: `levelmesh/repaint_material`, `_alpha`, `_shading`, `_normal` and `_scroll`, the surfaces repainted each frame by what changed (`ComputeRepaintCauses`).
- `features/hwrender/diligent/dgscene.cpp` `SendToBuffer`, the backend's one buffer write: `gpu/upload_bytes` and the breakdown `gpu/upload/`, each buffer's bytes per frame since it was last read; `dgupload.cpp`'s repaint drain counts `gpu/repaint_sent` (records sent, gaps bridged) and `gpu/repaint_same` (records that came out as the GPU holds them and were not sent); `dgupload.cpp` times `scene/sectorlight`, the sector light table read and its changes sent; `dgdynamic.cpp` counts `gpu/sprites_packed` and `gpu/sprites_whole` each frame, and `gpu/dyn_words_short` for a frame whose dynamic words did not fit.
- `dthinker.cpp` `TickThinkers`: with `fua_telemetry_thinkers 1`, each thinker's tick by class, as the breakdown `sim/thinker/`.
- `features/destructible/destructible.cpp` `GeometryRadiusAttack`: `sim/destructible_radius`, an explosion's geometry pass, entered only on a level with a destructible part.
- `features/visibility/viswalk.cpp`: the `vis/` zones.
- `features/net-snapshot/ghostactor.cpp` `GhostFrame`: the `ghost/` zones of its passes, the main
  loop's parts (`ghost/seg_`, one mirror in 16 timed, added 16 times) and its counts.
- `features/gamecopy/`: the fill's `copy/` zones and counts (seen bits, sectors, sides and their scan and take,
  3D floors, polyobjects, actors with their list, take and links, lights with their records and subsector lists,
  particles, decals, views, interpolations,
  sides taken, polyobjects linked again, polyobject subsectors and those whose BSP was built), `copy/prescan` (the tic-end scan, on the game thread when tics run there),
  `copy/prescanned` (fills that used it), `copy/sectors_untracked`, `copy/sides_untracked` and `copy/lines_untracked` (those the scan's
  slice found changed that nothing noted, which should read 0), `copy/noted_list` (a client fill listing from the logs), `copy/stale_ids` and `copy/packets_unfilled` (a client's server packets of sounds alone, which
  took no fill, `cl_main.cpp`); `features/handoff/`: every seam's `group/name` timing, `handoff/threaded_tics`,
  `handoff/held_frames` and `handoff/show_delay`, and the game thread named "game" in a recording's trace;
  `features/gameloop/loop.cpp`: `handoff/backlog_tics` (the tics a threaded frame was owed) and `handoff/inline_catchup` (those it ran inline).
- `features/sprites/spritebuild.cpp` and `features/levelmesh/walldecals.cpp`: `scene/` zones, `scene/particles` the
  particles the player's walk reached; `features/frame/standaloneframe.cpp`: `scene/actor_sweep`, the actors culled against the view before any is derived.
- `features/levelmesh/staticmesh.cpp` `DynAppend`, `DynReserve`: `levelmesh/dyn_dropped`, the vertices a frame's dynamic stream turned away past the ceiling the device's storage buffers set, which should read 0.
- `features/modelreach/modelreach.cpp`: `modelreach/prepare`, the sectors found under the actors wider than their radius, and `modelreach/wide`, how many there were.
- `features/jobs/jobs.cpp`: a `JobObserver` (`jobpool_compute.h`) on telemetry's clock times the `jobs/` regions and names each worker "job N".
- `features/hwrender/rendererrate.cpp`: vid_fps's split, under `frame/`.
- `features/frame-limit/framelimit.cpp`: the `frame/limit_wait` zone, the wait before a present that `vid_maxfps` or `cl_capfps` holds.
- `features/dynres/dynres.cpp`: `frame/dynres_scale`, `frame/dynres_budget_ms` and `frame/dynres_changes`, none of them soaked.
- `features/hwrender/diligent/`:
  - `dgscene.cpp`, `dg2d.cpp`, `dgsky.cpp`, `dgviews.cpp` and `dgdynamic.cpp`: the `draw/` and `scene/` zones and the `frame/vsync` gauge.
  - `dgframe.cpp` and `dgupload.cpp`: the `load/` zones, the present interval and `fua_frametimes`'s per-frame parts under `frame/` and `levelmesh/`, and the scene buffer's rebuilds.
  - `dggputimer.cpp`: each pass's GPU time under `gpu/`, from duration queries; the frame's is timed for `features/dynres` with telemetry off too;
    `gpu/decals_ms` and `gpu/sorted_ms` are the main view's deferred decals and sorted pass, inside its `gpu/world_ms`;
    `gpu/sky_views_ms`, `gpu/stack_views_ms` and `gpu/mirror_views_ms` are the frame's other views of the level, drawn before it;
    `dgdecals.cpp`'s `gpu/decal_marks`, `gpu/decal_whole` and `gpu/decal_mpixels` count the main view's marks drawn, those over
    the whole screen, and the pixels their rectangles cover.
  - `dgmemory.cpp`: every texture and buffer made through `CreateDeviceTexture`/`CreateDeviceBuffer`, under `gpu/mem/` and the breakdown `gpu/mem/tag/`. At shutdown it reports what is still held.
  - `dgdevice_vk.cpp`: `VK_EXT_memory_budget` under `gpu/vk_`, the device's heaps and the host's apart.
  - `dgscene.cpp`'s `CompileShader` and `CreatePipeline`, and `dgprobe.cpp`'s `CreateDeviceTexture` and `CreateDeviceBuffer`: the shaders and
    pipelines made, under `gpu/made/`, each timed (`gpu/make_shader`, `gpu/make_pipeline`, `gpu/make_texture`, `gpu/make_buffer`), with
    `gpu/made/shader_hits` the shaders `CompileShader` found already compiled, and
    `dgtexture.cpp`'s `gpu/make_material`, a material decoded, uploaded and mipped.
  - `dgframe.cpp`: `gpu/made/in_play` and the per-frame `gpu/made_in_play`, what was made while the level was played rather than loaded,
    which `fua_dg_made` lists (`computation/madeinplay_compute`) and `fuactl scenarios madeinplay` holds at no shader or pipeline.
  - `dgtexture.cpp`: `load/precache_backend` and `load/precached_textures`, the level's marked textures made ahead.
  - `dgpipelines.cpp`: `load/user_shaders`, every GLDEFS shader's programs compiled at launch (`PrecompileUserShaders`).
  - `dgpostprocess.cpp`: `load/post_shaders`, the GLDEFS post-process shaders' programs started at launch; `draw/postprocess_scene` and `draw/postprocess_screen`, their stages; `gpu/post/passes`, the passes a frame ran; and `dggputimer.cpp`'s `gpu/post_scene_ms` and `gpu/post_screen_ms` (`features/postprocess`).
  - `dgscene.cpp` `UpdateBufferIfChanged`: `gpu/upload_spared`, the bytes a frame did not send because the buffer already held them (the light grid and the 2D layer).
  - `dgpipelines.cpp` `MeasureSlotWorkingSet`: `gpu/slots/frame_set` and `gpu/slots/window_2s`, the distinct material keys dynamic pieces asked for in the last frame and the last 2 s, `gpu/slots/new`, the keys first asked for each frame, and `gpu/slots/recycled`, the slots given to new keys; `RefreshBindless` times `draw/bindless_refill` and `FillMaterialArraySRB` counts `gpu/slots/written`, the descriptors a refill writes (only those changed since a reused binding's fill).
  - `dgpipelines.cpp` `CommitInLoop` and `SwitchPipeline`: `gpu/commits_checked`, the commits in the draw loops that check every resource's state (walking the whole material array under bindless), and `gpu/pipeline_switches`, the pipelines those loops bind.
- `g_level.cpp`, `p_setup.cpp`, `textures/texturemanager.cpp` and `s_sound.cpp`: the `load/` zones and `audio/update`.
- `s_sound.cpp` `S_ChangeMusic`: `audio/music_change`, and inside it `audio/music_open` (`I_RegisterSong`) and `audio/music_start`; `S_StopMusic`: `audio/music_stop`.
- `features/music-cache/musiccache.cpp`: `audio/music_read` (a compressed song inflated whole, at a music change that missed the cache or at the level's precache), `load/music_precache` (the level's songs found and inflated) and the gauge `audio/music_cache_bytes`.
- `network.cpp`: the `net/` totals. `files.cpp` `FileReader::Read`: `io/read_bytes`.
- The netcode's own: `features/net-transport`'s `net/held`, `net/fake_dropped`, `net/held_released` and
  `net/held_send_failed`, and a server receive thread's `net/receive_dropped`; `features/net-replication`'s `net/replication_sent` and `net/replication_missed`;
  `features/latency`'s `latency/`; and the timed seams `net/parse` and `net/launcher_reply`.
- `features/crashreport/zx_crashreport.cpp`: the summary goes into the Sentry extras, throttled. `features/web/webcrash.cpp` hands it to the page for `web/crashreport.js`.
- `features/web/webhost.cpp`: the file offerer downloads what the registry writes (`Module.fuaOfferFile`).
- `d_main.cpp`: `SetSoakReady` from `D_WipeRunning` and the frames since a wipe (`features/mainloop`'s `ComputeAtRestAfterWipe`).
- `mcp_rpc.cpp` `perf.counters`: every counter, as `fua_stats json` gives it. `mcp_sample.cpp`: holds `DbgHelpLock` around its dbghelp session.
- `src/CMakeLists.txt`: `telemetry.cpp`, `allocwatch.cpp` and `census.cpp` in the engine's sources, and the probe in `SYSTEM_SOURCES`.
