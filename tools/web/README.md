# tools/web

Tools for the browser build. `docs/web-port-design.md` has the plan they serve.

## Emscripten

The web build pins Emscripten **4.0.0**, the version Diligent's own web CI builds with. Install emsdk outside the repo and point `EMSDK` at it:

```bash
git clone https://github.com/emscripten-core/emsdk.git
cd emsdk && ./emsdk install 4.0.0 && ./emsdk activate 4.0.0
export EMSDK=$PWD
```

The scripts need CMake and Ninja on `PATH`. On Windows, Visual Studio's copies work from Git Bash.

## Building and running

```bash
EMSDK=/path/to/emsdk ./web_compile.sh
EMSDK=/path/to/emsdk ./web_run.sh [--no-build] [--no-open] [--port N] [query]
```

A player's page is the game, the Discord link, and the Source and License links under it. `?dev=1` brings back the console, the WAD panel, the fullscreen button and the Freedoom licence link.

`web_compile.sh` first builds OpenSSL for wasm into `build-web-deps/openssl/` (`openssl.sh`, once, for the player's identity), then the `web` preset into `build-web/`, and stages the page, module and data into `dist-web/`. OpenSSL's build needs a make: on Windows, install emsdk's MinGW once (`./emsdk install mingw-7.1.0-64bit`) and pass `MAKE=/path/to/emsdk/mingw/7.1.0_64bit/bin/mingw32-make.exe`. The page plays online over WebRTC (`src/zandronum/src/features/net-webrtc`). `ZX_WITH_SYMBOLS=1` keeps function names in the wasm for readable crash stacks, `JOBS=N` caps the compile, and `ZX_KEEP_GOING=1` reports every compile error at once. `web_run.sh` builds when anything changed, serves `dist-web/` and opens the browser at it, with the query on the address (such as `map=MAP01`).

### A game the page doesn't carry

A link can name a game the player has to bring, since a commercial IWAD is never served: `?iwad=doom2.wad&map=MAP01`. The page then asks for the file in a pop-up (`web/iwad.js` decides, `web/iwaddialog.js` draws).
- It recommends the file and offers Freedoom, where `config/iwadsubstitutes.txt` names a stand-in that the page carries. `&freedoom=0` turns Freedoom off, for a page that plays that game's own levels.
- Only the versions in `config/iwadversions.txt` count, by SHA-256. A game with no line there is taken by its file name.
- The file stays in the browser, so the next visit starts on it with no pop-up. In Chrome and Edge the player can give a folder instead (`web/folder.js`), which the engine's downloads also look in first and are saved to.
- Nothing is asked for a free IWAD (`config/iwadallowlist.txt`) or one staged with the page (`--wads`).
- A phone or tablet is first told it isn't supported yet, and can go on.

`stage.mjs` writes those three lists into `data/iwads.json`.

### The player's settings

Every settings file a player has used is kept in their browser, and each page starts on the one it was last on. "Upload an ini" under the game opens the list, where they can switch, rename, download or delete one, or bring one from ForkUnderA, Zandronum, UZDoom or GZDoom (`web/ini.js` decides, `web/inidialog.js` draws, `web/iniformat.js` tells which program wrote it). The file is kept as given, and the engine converts it when it starts (`-fua_importconfig`, `features/config-import`).

### The game's own files

"View WADs" under the game lists the IWAD and files the engine starts on, the player's own copy included, and saves them from the page's memory (`web/cache.js` decides, `web/cachedialog.js` draws). One still downloading is saved once it is here. `web/popup.js` is the window it shares with "Upload an ini", and the game starts once neither is open.

### A page made for one experience

A site can write an experience into its copy of `index.html`, and the page then starts straight into that server (`web/experience.js`). [forkundera-game-server](https://github.com/rc4l/forkundera-game-server) makes these pages for its `/play/` links:

```html
<script type="application/json" id="experience">
{ "name": "Rocket Jumping Extreme", "connect": "203.0.113.5:10666", "iwad": "doom2.wad", "freedoom": true,
  "files": [{ "name": "rjumpextreme.wad", "url": "/wads/rjumpextreme.wad", "size": 5242880 }] }
</script>
```

- `files` are in the order the server loads them, and are served from the page's own origin.
- `iwad` is asked for as above, with `freedoom` in place of `&freedoom=0`. A free one can be among `files` instead, and is then loaded as the game.
- `"ini": { "id": "gvh/player.ini", "text": "..." }` gives a player settings to start on, over their own, the first time. Pages with the same `id` share the file from then on, and all others share another.
- The engine is started with `-connect` and `-joinlink <name>`. A link's player arrives spectating and asks to join at once, so a game that can't take them yet puts them in line. A join that fails opens the server browser on the reason.
- The page's own files can sit in another folder, named by a `<base href>`.

## serve.mjs

```bash
node tools/web/serve.mjs <dir> [port]
```

Serves a build from `localhost`. It sends wasm's MIME type, plus the cross-origin isolation headers that Emscripten threads need (`ISOLATION_HEADERS` in `headers.mjs`, which the demo site's Worker sends too).

## smoke.mjs

```bash
node tools/web/smoke.mjs <url> [--until REGEX] [--seconds N] [--shot out.png] [--headless false] [--evaluate JS --after N] [--profile DIR] [--software true] [--downloadDir DIR]
```

Loads a page in headless Chrome with WebGPU on and prints its console.
- It stops at the first console line matching `--until`, or when time runs out, and saves a screenshot if asked.
- The exit status is 1 when `--until` never matched.
- `--evaluate` runs JavaScript in the page `--after` seconds in (10 by default), such as `Module.fuaCommand("map MAP02")`, and prints its result.
- `--profile` keeps the browser profile in DIR between runs, so a second run sees what the first stored.
- `--software true` puts WebGPU on SwiftShader, Chrome's CPU renderer.
- Chrome always runs muted, since a headless Chrome still plays to the machine's speakers; a run's caller can let the page's audio start without a click (`smoke({ autoplay })`).
- `--downloadDir DIR` keeps the page's downloads in DIR, and the run waits for them to finish.
- The page can ask for input a person would give by logging `check: click` (the page's middle), `check: press Tab` (also `Escape`, `Enter`) or `check: resize 900x700` (the window). Input from inside the page doesn't count as a person's, so a click can't start the sound that way.

A check or run that matches nothing also says when the page stopped answering, which means it hung rather than ran slowly. `--stacks true` catches where, with the debugger on from the start, so leave it off for anything timed: it slows WebAssembly.

## safari.mjs

```bash
node tools/web/safari.mjs dist-web [--map MAP01] [--next MAP02] [--shot out.png]
```

Runs a staged build in real Safari through `safaridriver`, which needs Develop > Allow Remote Automation: it starts, a click starts the sound, a second map loads, and nothing is logged as an error. Exit 1 names each fault. `check.mjs` is Chrome's and Firefox's, so this is the one to run for a change to the page.

## stage.mjs

```bash
node tools/web/stage.mjs [build-web] [dist-web] [--wads a.wad,b.wad]
```

Copies the module, the page and the data the page writes into the engine's file system, with its manifest, and points the page's Source link at the commit checked out. `--wads` adds files of your own, such as an IWAD and a map the query then names (`?iwad=doom2.wad&file=map.wad&map=MAP01`).

## demo/

```bash
node tools/web/demo/stage.mjs [dist-web]
npx wrangler deploy -c tools/web/demo/wrangler.jsonc
node tools/web/demo/verify.mjs [url] [--no-browser] [--target Demo|INSTANCE-N] [--site DIR]
node tools/web/demo/launch.mjs Demo|INSTANCE-N <unpacked browser build> <work folder>
```

The demo site, a Cloudflare Worker serving a staged page under `/demo/` at the custom domain `wrangler.jsonc` names.
- The Worker adds the cross-origin isolation headers to every response, which static hosts such as GitHub Pages cannot send.
- Workers' static assets take no file over `ASSET_LIMIT` (`stage.mjs`), so the stage stores each larger one, such as Freedoom's IWAD, as `<name>.gz`, which the Worker sends gzipped for the browser to unpack.
- `stage.mjs` writes into the folder `wrangler.jsonc` uploads. CI's `ForkUnderA-web` artifact is a staged page to start from (`gh run download <run> -n ForkUnderA-web -D <dir>`).
- `verify.mjs` checks the deployed site against that folder as a player meets it, and exits 1 on any problem:
  - the bare address redirects to the page, keeping its query;
  - every file comes back isolated and unchanged, with a 304 for a revisit;
  - Chrome starts the page twice on one profile.
- `npx wrangler dev` from the folder serves the same thing locally. The Worker's logic is in `respond.mjs`, since its entry may export only its handler.

Every published release carries its browser build, `ForkUnderA-<version>-web.zip`, built by `_web.yml` at the release's version, since a browser player joins only servers on that very version. The **Launch a release on the web** workflow (`web-launch.yml`) puts one on the site:
- `INSTANCE-1` to `INSTANCE-5` serve it at `/instance-1/` to `/instance-5/`, and `Demo` replaces the demo page. A later launch to the same place replaces it.
- An instance is a Worker of its own, `fua-demo-instance-N`, on routes for its folder, which Cloudflare runs in front of the demo's domain. `launch.mjs` stages the page and writes the config to deploy it with, and `verify.mjs --target` checks it without the browser visits, since CI plays no game.
- Instances share the demo's site, so a player's home and WADs, kept in IndexedDB, are the same on all of them.
- It deploys with the repository secrets `CLOUDFLARE_API_TOKEN_WEB_BUILD_RELEASES` and `CLOUDFLARE_USER_ID_WEB_BUILD_RELEASES`, the Cloudflare account's ID.

## probe.mjs

```bash
node tools/web/probe.mjs [dist-web] [--query Q] [--run "god; wait 1000; +attack"] [--autoplay] [--software] [--seconds N] [--browser chrome|firefox] [--wad a.wad,b.wad] [--save game.zds] [--wgsl FIND=>REPLACE] [--shots DIR]
node tools/web/probe.mjs [dist-web] [--query Q] --soak reload|TEXT [--cycles N] [--settle MS] [--warmup N] [--visits N] [--heap] [--seconds N]
```

Plays a staged page through console lines (with `wait N` between them, in milliseconds) and reports what it did: what the lines printed, each sound it started, any started again, the screen textures it held before and after, and its WebGPU errors. `--autoplay` lets its audio run without a click. Three steps look rather than act: `frames` prints the browser's frame pacing since the last `frames` (median, p99 and longest gap, and the gaps over 20 and 50 ms), `level` the RMS the audio output carried since the last `level`, and `gpucalls` the page's busiest WebGPU calls a second since the last `gpucalls` (bind groups by layout, bytes written and copied by buffer), which found queue #48's decal pass making 13,000 bind groups a second. A step `ab CVAR A B` frames the view with the cvar at A and at B, sets it back, and prints how far the two frames sit apart (16-pixel block means, as the scenarios judge), at full scale unless the cvar is dynamic resolution's own; `--shots DIR` keeps the frames. The page has the focus, as a player's does. `--browser firefox` plays it in Firefox instead (`firefox.mjs`, over WebDriver BiDi): headless Firefox offers no WebGPU adapter, so its window opens and is moved off the screen, silent.

`--wad` serves WADs from anywhere to the page as if they were staged, so a template map plays on any build (`--query "file=a.wad&map=MAP01"`). `--save` writes a save into the page's home and loads it before the steps, so a run starts in the player's fight rather than at the map's start; begin the steps with a `wait` for the load, and give the query the save's WADs. A player's own browser save leaves their page as a download when they type `fua_offer <save name>` in the game console. `--wgsl FIND=>REPLACE` rewrites every WGSL shader the page makes, to try a shader change without building again: `--wgsl "(1.0f / gl_FragCoord.w)=>vPixelPos.w"` tried queue #68's fix on a build from before it.

`--soak` instead repeats an action on the query's map (`reload` loads it again; other text is console lines separated by `|`, and a `check: resize WxH` line resizes the page), marks memory after each, and prints the engine's `fua_soak` verdict on the cycles after `--warmup` (1), exiting 1 when something kept growing. Before each mark the driver collects the page's garbage as a heap snapshot does (`check: gc`), which reaches the 800 KB a level reload that the page's own `gc()` left and the soak once read as growth (queue #69); where no driver answers, the page calls `gc()` itself (Chrome runs with `--expose-gc`). `--visits N` loads the page N-1 times on one profile before the run, so the run is a returning player's (queue #69), and `--heap` takes a heap snapshot at the first judged mark and at the end and prints what grew between them by constructor (`heap.mjs`); both need Chrome.

The page code, the watches and the soak among it, is shared with the checks (`page.mjs`).

## check.mjs

```bash
node tools/web/check.mjs [dist-web] [--software] [--only TEXT] [--browser chrome|firefox]
```

Serves a staged build and runs `CHECKS` (in `check.mjs`, each named for what it proves) in headless Chrome, in order on one profile, since a later check can read what an earlier one stored.
- It prints PASS or FAIL for each, with the console's last lines (and the screenshot, where the check judges one) for a failure, and exits 1 if any failed.
- An error the page's WebGPU device reports fails whichever check it came in.
- `--only TEXT` runs the checks whose names contain TEXT, or any of several texts split at `|`, in the suite's order on one profile (`--only "configured once|reloading the level"` runs a check before the soak).
- `--software` runs WebGPU on SwiftShader, for a machine with no GPU.
- CI runs none of them, since it plays no game: run them here after changing the engine, the page or its shaders.
- `--browser firefox` runs the checks marked `firefox` in Firefox and skips the rest, since Firefox's WebGPU is not Chrome's.
- A check can carry its own map: `query` opens it with its own query, and `serveData(name, bytes)` (`page.mjs`) as its `init` serves the WAD as if staged; the light grid check plays `scenarios/pointlight.mjs`'s hall that way.

## webgpu-check

```bash
tools/web/webgpu-check/build.sh
```

Builds Diligent's WebGPU backend for the browser on its own, into `build-webgpu-check/`.
- `triangle.html` attaches to a device created by the page and draws the engine's GLSL triangle. It proves the toolchain, the device hand-off and the in-module shader conversion:

  ```bash
  node tools/web/serve.mjs build-webgpu-check 8088
  node tools/web/smoke.mjs http://localhost:8088/triangle.html --until "presented 3 frames"
  ```

- `shadercheck.js` runs shaders through Diligent's WebGPU conversion (glslang to SPIR-V, Tint to WGSL). It prints each failure, and for a vertex stage the highest output location it uses. Feed it the engine's own shaders, dumped by a launch with `+set fua_dg_shaderdump <dir>`:

  ```bash
  node build-webgpu-check/shadercheck.js <dir>/*.vert <dir>/*.frag
  ```
