# features/mcp-bridge — the native "programmable engine" control bridge

An in-engine control plane that turns ForkUnderA into a **typed, inspectable, deterministic simulator**
an agent (or CLI, or CI) can drive over a loopback socket. Formerly an injected overlay from the
ZandronumMCP repo; now first-class engine code, rewritten around a typed RPC + event protocol with
determinism controls, structured state, and self-supervising lifecycle.

## Build gating — never in releases

Compiled **only** when the CMake option `FUA_MCP_BRIDGE` is `ON` (default `OFF`). A release binary
therefore contains **zero** bridge code and no remote-control surface. Turn it on for a dev build:

```
ZX_MCP_BRIDGE=1 ./mac_compile.sh        # -> -DFUA_MCP_BRIDGE=ON
$env:ZX_MCP_BRIDGE=1; .\windows_compile.ps1 -SkipDeps   # Windows (PowerShell); same for windows_build.ps1
```

When OFF, `mcp_bridge.h` makes the entry points `inline` no-ops, so the two call-site anchors stay
byte-identical and simply vanish.

## Runtime safety (even in a dev build)

- **Opt-in**: the listener starts only when `ZANDRONUM_BRIDGE_PORT` is set.
- **Loopback only**: binds `127.0.0.1`.
- **Token**: if `ZANDRONUM_BRIDGE_TOKEN` is set, a client must present it before any command runs, so no
  other local process can drive an armed bridge.
- **Any number of clients**: each connection has its own reader thread and token check; a reply goes to the client that asked, while events and console output go to every authed one.
- **Self-supervised lifecycle** (see below).

## Files

| File | Role |
|------|------|
| `mcp_bridge.cpp` | Transport + lifecycle. **Engine-free** (no engine headers). Loopback socket, request queue, `SIGTERM/SIGINT`→clean-quit, pidfile registry, orphan watchdog. |
| `mcp_rpc.cpp` | The RPC dispatch + handlers (**engine-facing**): determinism, structured state, input, run on the main thread. |
| `mcp_bridge.h` | Entry points; inline no-op stubs when `FUA_MCP_BRIDGE` is off. |
| `mcp_crash.cpp` / `mcp_event.cpp` / `mcp_hud.cpp` / `mcp_renderinfo.cpp` | Backends: crash backtrace, input injection, HUD/frame capture, renderer info (`dumprenderer`). |
| `computation/mcprpc_compute.{h,cpp,_test.cpp}` | Pure, unit-tested core: NDJSON framing, JSON field extraction, the FNV state-hash mixer, step planning. Strings are escaped by `features/json`, and frame times summed up by `features/perfstats`. |
| `computation/bridgeclient_compute.{h,cpp,_test.cpp}` | Pure, unit-tested reading of one connection: its line framing, its token gate and its hello, and which socket results retry (a signal's interruption) or close it. |
| `computation/ticprof_compute.{h,cpp,_test.cpp}` | Pure, unit-tested core of `perf.ticprof`: which `features/telemetry` zones a tic is split into, each tic's phases from their totals, and the event's JSON. |
| `computation/acsprofile_compute.{h,cpp,_test.cpp}` | Pure, unit-tested core of `perf.acsprofile` (`mcp_acsprofile.{h,cpp}`): a run's tally, the split's keys, the rows' order and the reply's JSON. |
| `computation/streammoves_compute.{h,cpp,_test.cpp}` | Pure, unit-tested core of the sim trace's `r` lines: which random streams a traced tic moved, frame streams left out, so `tracediff` names the stream whose draws shifted. |
| `computation/simjournal_compute.{h,cpp,_test.cpp}` | Pure, unit-tested core of the sim trace's journal (`sim.trace` with `journal`, `fua_simtrace N FILE journal`): the `J` line of each actor new or shown differently once a tic has run, the `X` line of each actor gone, and the `d` line of each hit's outcome (`P_DamageMobj` wraps the hit to report it). |

## In-place anchors (the only edits outside this feature)

1. `d_main.cpp` — `#include "mcp_bridge.h"` + `MCP_Bridge_Poll();` at the top of each `D_DoomLoop`
   iteration (before the `NETWORK_GetState()` switch). Runs every frame in all net modes.
2. `c_console.cpp` — `#include "mcp_bridge.h"` + `MCP_Bridge_TeeOutput(outlinecopy);` after `I_PrintStr`,
   mirroring every console line as an `out` event.
3. `p_acs.cpp` — `DLevelScript::RunScript` reads its activator's class as it starts while `MCP_AcsCaller_On()`, and hands
   each run to `MCP_AcsCaller_AddRun` beside acsprofile's own count; `FBehavior::StaticUnloadModules` calls `MCP_AcsCaller_Forget()`.

All compile to nothing when the bridge is off.

## Wire protocol v2 (NDJSON over loopback TCP)

```
request  {"id":<int>,"cmd":"<name>","args":{...}}
response {"id":<int>,"ok":true,"result":{...}}  |  {"id":<int>,"ok":false,"error":"<msg>"}
event    {"t":"event","event":"<name>","data":{...}}
hello    {"t":"hello","engine":"forkundera","bridge":"2.0.0","pid":N,"caps":[...]}
```

### Commands

- `ping`, `capabilities` (self-describing), `console.exec {text}` (held while the engine starts, as after a `wad_reload`, and run in order once it is up, since the console stores a command then as a thinker the title's first demo throws away; answers `{"held":true}`)
- **Determinism**: `sim.tic`, `sim.hash`, `sim.seed {op:get|set,value}`, `sim.pause`, `sim.resume`,
  `sim.step {tics}`, `sim.snapshot {slot}`, `sim.restore {slot}`; `sim.tic` also answers the map and the level's
  effective `compatflags` and `compatflags2`, its `levelname`, and the `maptitle` the automap draws
- **Structured state**: `state.player`, `state.actors {limit}`; `world.actors {netid, limit, players, all, owned, mirrors}`
  lists the synced actors in network id order (`netrpc_compute`), with positions and velocities to a
  thousandth of a map unit and both render words, so two instances of one netgame can be compared actor by actor.
  A snapshot client's mirrors, parked in `STAT_INFO` with NetID 0, are listed under their snapshot id
  (`MirrorCount`, `MirrorAt`), marked `mirror`: where no legacy copy holds the id, or every one with `mirrors`
  (`ComputeListsMirror`). A dormant actor is marked `dormant`, so a light left undrawn can be told
  from a drawn one. An actor in a sticky chain lists `stuck`, the sticks it carries, and
  `rides`, set when it is stuck to a host, as a projectile mirror's stop reads the chain. An actor
  in a ThruBits group lists `thru`, its groups, and one holding a name tag, its own or its class's,
  lists `tag`, the tag it shows. One drawn turned over by reversed gravity lists `turned`. A row
  with a blend flag (`+INTERPOLATEANGLES`, `+INTERPOLATESCALE`, `+INTERPOLATEALPHA`) adds its
  `pitch`, and under `from` the angle, pitch, roll, drawn scale and view alpha the renderer blends
  from this tic, by the render copy's own rule (`ShownStartsOf`).
  `world.sectorstate {first, count, offsets}`, `world.sidestate {first, count, offsets}` and `world.linestate {first, count}`
  page through every sector's plane heights, light, colour, fade, flats, gravity, friction, special,
  reverb, reflection, scale and rotation, every sidedef's textures, light and flags, and every line's alpha and the
  flags clients move by (`features/net-protocol/lineflags.h`). `offsets` adds the planes' and wall parts' texture offsets, which scrollers
  move on each machine's own clock, so netdiff leaves them out.
  `world.translation {translation | name}` reads one translation table, by an actor's translation value or a
  TRNSLATE name: its remap and colours, with the game palette's colours and order (`ComputeIntListJson`).
  `world.cameratextures` lists every camera texture (`SetCameraToTexture`): its texture, field of
  view and camera by the net id scripts see, marked `mirror` for a snapshot mirror
  (`ComputeCameraTexRowJson`).
  `world.thinkers {class}` counts the live thinkers of each class by type name (`Strobe` for
  `DStrobe`), `class` keeping that class and its subclasses (`ComputeThinkerCountJson`); it walks
  the thinking lists only, as `FThinkerIterator` does, so `STAT_INFO`'s mirrors aren't counted.
  `world.skybox` gives the level's default skybox, `features/portals`' slot 0: null for none, else its
  class and tid, marked `mirror` for a snapshot mirror (`ComputeSkyboxJson`). With `args.sector`
  it adds that sector's ceiling and floor skyboxes in the same form, and its `noceiling` and
  `nofloor` bits, which a `SkyPicker` with no viewpoint sets (`ComputeSectorSkyboxJson`), each read from
  the plane's portal slot as the pointer and bit it replaced (`P_SkyboxPlaneOf`).
  `world.portals` lists `features/portals`' two tables: each sector portal's type, flags, plane, origin and
  destination sectors, displacement, plane height and skybox (`ComputeSectorPortalJson`), and each line
  portal's lines, type, flags, default flags, alignment, displacement and angle (`ComputeLinePortalJson`).
  `args.sector` adds that sector's two slots and plane flags (`planes`), `args.line` that line's portal and
  the slot a Sector_SetPortal copy gave it (`lineportal`), -1 for none.
  `player.shown {player}` lists the frames that drew a player since it was last asked of them, which
  starts them being kept: each one's client tic with its fraction and the place it showed them at
  (`ComputeShownFrameJson`), and `lost`, the frames past the 4096 kept. For a player whose records
  are played it adds how many tics of theirs waited as that tic was played (`waits`) and where the
  newest had them (`nx`, `ny`, `nz`), so a frame's delay behind the news a client has is told
  without either machine's clock. A level-3 mirror is moved
  by a frame's pose, so `world.actors`, read between frames, can't tell what the screen had.
- **Netgames**: `net.state` is this instance's side of a netgame: its role, a client's connection, the
  server tic it last heard of and its ping, and a server's clients with each one's ping and the last
  server tic it said it saw. `fuactl netdiff` and `netplay` read it.
- **Input**: `input.event {evtype,subtype,data1,data2}`
- **Perf**: `perf.capture {frames}` → async `perf` event with p50/p95/p99 + 1%-low fps and the coarse
  sim/render split; `perf.counters` → actor/segment counts and every `features/telemetry` counter. The sim|render boundary is one anchor
  before `D_Display` (no markers in the hot render path). Use `fuactl perf-ab` for a deterministic
  ablation — measure a scene, perturb it with everything else held constant, diff → a *causal*
  frametime delta attributed to CPU (sim) vs GPU-ish (render).
- **Per-tic sim profiling**: `perf.ticprof {tics}` → async `ticprof` event with a per-tic array of
  `{total, pticker, thinkers, effects, specials, fxpool}` milliseconds (`mcp_ticprof.{h,cpp}`; `fxpool` is FUA_EFFECT's records), read once a tic from
  `features/telemetry`'s `sim/` zones, so it errs while `fua_telemetry` is off. `total` is the whole `G_Ticker` including net-command execution, so a cheat like
  `kill monsters` shows up in the tic that runs it. Combine with `sim.pause` + `sim.step` to dissect
  a specific tic — this is how the kill-storm tic train was decomposed without external samplers.
- **Script cost**: `perf.acsprofile {reset, callers, limit}` → acsprofile's instruction counts per script and per
  function as `{callers_on, scripts, functions, callers}` rows of `{module, name, total, runs, min, max}`, names whole.
  `callers true` also splits each script's runs by the class of the actor each run started with (`caller`, "" for
  none) until `callers false`; `reset true` clears every count first. Counts are instructions, so a driven run's are exact.
- **Sampling (Windows)**: `perf.sample {seconds, hz, top, engine, tic_min, tic_max, stacks}` → async
  `sample` event with the functions the main thread was in (`mcp_sample.cpp`). `stacks 1` also walks each
  sample's stack by the images' unwind data while the thread is held, with no allocation, and adds an
  `inclusive` table (each function's share of the samples it was anywhere on the stack of,
  `ComputeInclusiveRanks`); `fuactl sample --port P --stacks` prints both.
- **Server discovery**: `browser.refresh` kicks both halves of a browser refresh (LAN broadcast and
  the federated registry); `browser.list` returns the browser's servers as data -- name, address,
  `lan`, the reported `country`, the resolved `flag` and its index, players, the server's own `download`
  endpoint, ping. `browser.add {address}` lists and queries a server by address, as Continue probes one,
  and `browser.select {address}` makes it the one `fua_join_selected_server` joins (`fuactl` netplay's
  browser and LAN joins). The console's
  `dumpserverlist` prints none of the discovery fields, which is why this exists. Assert on `flag`:
  a server whose own GeoIP lookup failed reports `XIP` and the browser geolocates it from the
  address instead, leaving `country` empty by design. Driven by `fuactl browser` and the
  `server-discovery-e2e` skill.

`sim.hash` mixes `level.time` + the RNG position + every actor's transform/health (FNV-1a) into a stable
fingerprint. Two instances at the same `level.time` with identical simulation return the same value; a
mismatch is a desync — this is what makes cross-instance session checks possible.

## Lifecycle — no more hanging instances

- **Clean quit**: `SIGTERM`/`SIGINT` set a flag honored on the main thread, which calls `exit(0)` →
  the engine's full `atexit`/`call_terms` teardown (GL/SDL/Cocoa). No mid-render hard kill, so no macOS
  window-server wedge.
- **Registry**: every armed instance writes `~/.forkundera/instances/<pid>.json` on startup and removes
  it on clean exit — discoverable however it was launched.
- **Watchdog**: if launched with `ZANDRONUM_BRIDGE_PARENT_PID`, the engine self-quits (cleanly, then
  hard as a last resort) when its controller dies.
- **Reaper**: `fuactl reap` reads the registry, SIGTERMs live instances, and prunes dead entries — so the
  registry is self-healing.

## Driving it — fuactl

The companion tool `tools/fuactl` is the CLI + MCP frontend over this bridge:

```
fuactl session --instances 2 --seed 42 --map MAP01   # determinism + desync check
fuactl launch --map MAP01                             # one supervised instance
fuactl rpc sim.hash --port <p> --token <t>            # one raw RPC
fuactl reap --kill                                    # reap orphans
fuactl mcp                                            # MCP stdio server for agents
```

## Supersedes

This replaces the injected `engine-bridge/` overlay + `apply-bridge` in the ZandronumMCP repo (now
redundant for ForkUnderA) and the old console-scrape readers (`mcp_actorstate.cpp`, the `mcp_*vars.inc`
lumps), whose actor reads are now first-class `state.*` RPCs.
