// Launch a bridge-enabled engine instance under fuactl's supervision.
import { spawn, spawnSync } from "node:child_process";
import { AsyncLocalStorage } from "node:async_hooks";
import net from "node:net";
import crypto from "node:crypto";
import path from "node:path";
import fs from "node:fs";
import os from "node:os";
import { validationMode, validationLaunch, noteValidation } from "./validation.mjs";
import { prunePeriodically, writeLogDirOwner } from "./logdirs.mjs";
import { pidAlive } from "./registry.mjs";
import { scaled } from "./timeouts.mjs";

// Where each platform's compile script leaves a staged binary, relative to the repo root. The
// folder is the data dir too: it holds the pk3s and iwads/, so a launched engine finds its game
// data and `screenshot` writes the PNG there.
const STAGED_ENGINES = [
  "build/ForkUnderA.app/Contents/MacOS/forkundera",	// mac_compile.sh
  "dist-windows/forkundera.exe",				// windows_build_run.ps1
  "dist-linux/forkundera",					// linux_compile.sh
];

// Resolve the engine binary + its data dir. Override with FUACTL_ENGINE.
//
// [rc4l] All three platforms, not just the .app. This listed only the mac path, so on Windows every
// command that needs the binary failed with "engine binary not found" -- including `ui screenshot`,
// which is talking to an ALREADY RUNNING instance over a port and wants the path only to know where
// the PNG lands. `ui read` and every `rpc` worked, so the tool looked fine right up until the one
// call that reads a file back off disk. Found driving a Windows build.
// [rc4l] A path with forward slashes, which the engine's command line and its console (where a backslash escapes) both take.
export const slashed = (p) => String(p).split(path.sep).join("/");

export function resolveEngine() {
  const env = process.env.FUACTL_ENGINE;
  // cwd is either the repo root or tools/fuactl, so each candidate is tried from both.
  const candidates = env ? [env] : STAGED_ENGINES.flatMap((rel) => [
    path.resolve(process.cwd(), rel),
    path.resolve(process.cwd(), "../..", rel),
  ]);
  for (const c of candidates) if (fs.existsSync(c)) return c;
  throw new Error(`engine binary not found (set FUACTL_ENGINE). tried:\n  ${candidates.join("\n  ")}`);
}

// [rc4l] An engine exit code as words, since 3221225781 says nothing and "a DLL is missing" says what to do.
const EXIT_NAMES = new Map([
  [0xc0000135, "a DLL next to the binary is missing -- run the staged build, or copy dist-windows' DLLs beside it"],
  [0xc0000005, "access violation -- the engine crashed; see the .crash file beside its log"],
  [0xc00000fd, "stack overflow"],
  [0xc0000409, "fail-fast / stack buffer overrun"],
]);
export function describeExit(code) {
  if (code == null) return "still running";
  const unsigned = code < 0 ? code + 0x100000000 : code;
  const name = EXIT_NAMES.get(unsigned);
  return name ? `${code} (0x${unsigned.toString(16)}: ${name})` : String(code);
}

// [Doruk-Aksoy] The fatal error an engine log holds (features/fatallog's marker line and the indented lines under it), or null.
export const FATAL_MARKER = "fua: FATAL ERROR -- ";
export function fatalFromLog(text) {
  const lines = String(text).split(/\r?\n/);
  const at = lines.findIndex((l) => l.startsWith(FATAL_MARKER));
  if (at < 0) return null;
  const out = [lines[at].slice(FATAL_MARKER.length)];
  for (const l of lines.slice(at + 1)) {
    if (!l.startsWith("  ")) break;
    out.push(l.slice(2));
  }
  return out.join("\n");
}

// [Doruk-Aksoy] Calls onFatal once with the fatal error the log at logPath comes to hold, polling every intervalMs; returns a function that stops watching.
export function watchFatal(logPath, onFatal, intervalMs = 500) {
  const timer = setInterval(() => {
    let text;
    try { text = fs.readFileSync(logPath, "utf8"); } catch { return; }
    const fatal = fatalFromLog(text);
    if (fatal == null) return;
    clearInterval(timer);
    onFatal(fatal);
  }, intervalMs);
  return () => clearInterval(timer);
}

// [rc4l] How many lines of a process listing (tasklist rows, or `ps -A -o comm=` names) are the engine.
export function countEngineLines(listing) {
  return String(listing).split(/\r?\n/).filter((l) => /^(.*[\\/])?forkundera(\.exe)?(\s|$)/i.test(l.trim())).length;
}

// [rc4l] Engines running on this machine, because GL readback under another engine's window is undefined.
export function engineProcessCount() {
  const out = process.platform === "win32"
    ? spawnSync("tasklist", ["/FI", "IMAGENAME eq forkundera.exe", "/NH"], { encoding: "utf8" }).stdout
    : spawnSync("ps", ["-A", "-o", "comm="], { encoding: "utf8" }).stdout;
  return countEngineLines(out || "");
}

export function freePort() {
  return new Promise((resolve, reject) => {
    const srv = net.createServer();
    srv.once("error", reject);
    srv.listen(0, "127.0.0.1", () => {
      const p = srv.address().port;
      srv.close(() => resolve(p));
    });
  });
}

// The engine command line for one instance, given the per-instance config path. Split out from the
// spawn so the argument list is testable without starting a process -- the cvars here decide what a
// harness run can and cannot do, and one wrong value is invisible until a drive silently no-ops.
// [rc4l] What size this instance renders at, in ONE place.
//
// A harness capture is only comparable to what someone reports if it frames the same thing, and
// framing is aspect ratio: at an identical camera a 4:3 window and a 16:10 one show different
// slices of the world. Reproducing a report at 640x480 against a 1280x800 window therefore looks
// like the wrong position even when x, y, z, yaw and pitch match to three decimals -- which cost
// several rounds of "that is not where I was standing", and it was the tool, not the position.
//
// opts.width/height override; otherwise a hands-on instance gets a window worth playing in and a
// locked one gets a quarter of it -- the SAME SHAPE, at half the width in each direction.
//
// The shape is the part that matters and the part that was wrong. A locked instance rendered
// 640x480 while a hands-on one rendered 1280x800: 4:3 against 16:10. At an identical camera those
// two show different amounts of the world sideways, so a capture reproducing a report framed a
// visibly different scene -- and the conclusion drawn from that, repeatedly, was that the POSITION
// was wrong. It was the aspect ratio.
//
// 1024x640 rather than a smaller 16:10 size because the engine SNAPS to a mode it knows: asking
// for 640x400 gets 640x480 back, silently, and the ini then says one thing while the captures say
// another. Verified by reading the size out of the PNG, which is the only claim worth believing.
export function resolutionOf(opts = {}) {
  return {
    w: Number(opts.width) || (opts.allowOsInput ? 1280 : 1024),
    h: Number(opts.height) || (opts.allowOsInput ? 800 : 640),
  };
}

// [rc4l] A --res WxH flag as the width and height a launch takes, both undefined when the flag is absent.
export function resFlag(flag) {
  if (!flag || flag === true) return { width: undefined, height: undefined };
  const [width, height] = String(flag).split("x").map(Number);
  return { width, height };
}

// [rc4l] Seed the per-instance ini, because +set is too late for the video mode.
//
// vid_defwidth and vid_defheight are CVAR_GLOBALCONFIG: the engine reads them out of the ini while
// initialising video, which happens BEFORE the +set commands on the command line are executed. So
// passing them as +set silently did nothing -- the harness asked for 640x400 for months and always
// got 640x480, the engine default, and nobody noticed because both are small and 4:3.
// [Doruk-Aksoy] opts.startCvars go there too, for a setting read before video starts (fua_dev_opengl_version).
// [Doruk-Aksoy] opts.iniSections ({ section: { key: value } }) follow it, for a config as an older build saved it (configmigrate).
export function writeInstanceIni(configPath, opts = {}) {
  const { w, h } = resolutionOf(opts);
  const lines = (entries) => Object.entries(entries || {}).map(([k, v]) => `${k}=${v}`);
  const body = [
    "[GlobalSettings]",
    `vid_defwidth=${w}`,
    `vid_defheight=${h}`,
    "fullscreen=false",
    ...lines(opts.startCvars),
    ...Object.entries(opts.iniSections || {}).flatMap(([section, entries]) => [`[${section}]`, ...lines(entries)]),
    "",
  ].join("\n");
  fs.writeFileSync(configPath, body, "utf8");
  return { w, h };
}

// [rc4l] The level number -warp takes for a MAPxx name.
export function warpNumber(map) {
  const m = /^MAP(\d+)$/i.exec(String(map));
  if (!m) throw new Error(`-warp takes a MAPxx map, not ${map}`);
  return Number(m[1]);
}

// [rc4l] A console command's words, a double-quoted run being one word without its quotes.
export function commandWords(text) {
  return [...String(text).matchAll(/"([^"]*)"|(\S+)/g)].map((m) => (m[1] !== undefined ? m[1] : m[2]));
}

// [rc4l] Engine arguments every launch takes from FUACTL_ENGINE_ARGS, space-separated, such as -nosound where a runner has no sound device.
export function envEngineArgs(env = process.env) {
  return String((env && env.FUACTL_ENGINE_ARGS) || "").split(/\s+/).filter(Boolean);
}

// [rc4l] A harness launch's game socket on loopback (-useip 127.0.0.1), so Windows Firewall never asks about an instance only the harness talks to; one that hosts, joins, is played by hand or names its own address keeps every interface.
export function loopbackArgs({ extraArgs = [], connect, allowOsInput } = {}) {
  const ownNetwork = extraArgs.some((a) => a === "-host" || a === "-useip");
  return ownNetwork || connect || allowOsInput ? [] : ["-useip", "127.0.0.1"];
}

// [Doruk-Aksoy] Where a launch's own game port comes from: clear of Zandronum's 10666 and 10667 and of netplay's server at 10950.
export const GAME_PORT_BASE = 11000;
export const GAME_PORT_SPAN = 4000;

// [Doruk-Aksoy] A launch's -port from its bridge port, unless it hosts or names its own, since a client binds 10667 by default and another client there shares the socket.
export function gamePortArgs({ port, extraArgs = [] } = {}) {
  if (port == null || extraArgs.some((a) => a === "-host" || a === "-port")) return [];
  return ["-port", String(GAME_PORT_BASE + (port % GAME_PORT_SPAN))];
}

// [Doruk-Aksoy] The IWAD every launch naming none runs, the one shipped beside the binary, as one the engine cannot find opens its modal picker.
export const DEFAULT_IWAD = "freedoom2.wad";

export function engineArgs(opts = {}, configPath) {
  // [Doruk-Aksoy] `iwad: null` leaves -iwad out, for a launch whose config or mod says which one it runs.
  const args = opts.iwad === null ? [] : ["-iwad", opts.iwad || DEFAULT_IWAD];
  // Isolated config, per instance. Without -config the engine reads AND writes the user's shared
  // ini, so a bridge run would both inherit whatever cvars the user happens to have archived (not a
  // clean, reproducible baseline) and, on exit, save its own overrides -- e.g. use_mouse 0 -- back
  // into that ini and break the user's real mouse. A fresh file starts from engine defaults, which is
  // identical across instances and never touches the user's config.
  args.push("-config", configPath);
  // [Doruk-Aksoy] A driven launch keeps its identity keys, Continue records and wad stores in a folder beside its config, never the player's (features/userdir), unless opts.userDir names one.
  const userDir = opts.userDir ?? (opts.allowOsInput ? null : path.join(path.dirname(configPath), "profile"));
  if (userDir) args.push("-fua_userdir", userDir);
  // [Doruk-Aksoy] opts.cacheDir gives it node and shader caches of its own, empty for a cold run.
  if (opts.cacheDir) args.push("-fua_cachedir", opts.cacheDir);
  // [Doruk-Aksoy] Its saves too, so two launches saving one name at once (a scenario and its variant, or both API passes) never load each other's.
  const saveDir = opts.saveDir ?? (opts.allowOsInput ? null : path.join(path.dirname(configPath), "saves"));
  if (saveDir) args.push("-savedir", saveDir);
  args.push(
    "-skill", String(opts.skill ?? 3),
    "+set", "fullscreen", "0",
    // [rc4l] A hands-on instance gets a window worth looking at. 640x400 is the harness size because
    // it makes screenshot pairs cheap to diff, and it is miserable to actually play in.
    // [rc4l] Still passed, but the ini below is what actually decides it -- see writeInstanceIni.
    "+set", "vid_defwidth", String(resolutionOf(opts).w),
    "+set", "vid_defheight", String(resolutionOf(opts).h),
    // Bridge instances are driven by the harness, never by a human at the window. Disable OS mouse
    // and joystick so a stray cursor drifting over one instance's window can't turn its view (a live
    // level grabs the mouse) and silently diverge a deterministic run from its twin. All synthetic
    // input still arrives through the bridge (input.event / input.look / input.axis), untouched.
    //
    // [rc4l] ...unless the human IS the driver. use_mouse 0 would leave --play with a keyboard-only
    // instance, which is not what "let me run around and show you" means.
    "+set", "use_mouse", opts.allowOsInput ? "1" : "0",
    "+set", "use_joystick", "0",
    // [rc4l] A driven launch measures and compares frames, so its scene stays at full scale (features/dynres) unless its cvars pin one; a hands-on one runs as players do.
    ...(opts.allowOsInput ? [] : ["+set", "vid_fua_dynres", "0"]),
    // [Doruk-Aksoy] A driven launch is silent, netplay's server and client and the MCP's included, unless its own cvars (set after) raise a volume, as a song that must start does.
    ...(opts.allowOsInput ? [] : ["+set", "snd_sfxvolume", "0", "+set", "snd_musicvolume", "0"]),
    // [Doruk-Aksoy] Nor does it pause when its window has no focus, which it never has, since Linux's first level otherwise stayed frozen until a map command.
    ...(opts.allowOsInput ? [] : ["+set", "i_pauseinbackground", "0"]),
    // [rc4l] m_use_mouse is deliberately LEFT ALONE. It used to be forced to 0 here to silence the
    // menu cursor, but menu.cpp:859 drops every GUI mouse event when it is 0 -- including the ones
    // the harness injects. So `ui click`, `ui rightclick` and `ui drag` returned {"clicked":[x,y]}
    // and did nothing at all, on every platform. A harness must not disable the input it then
    // injects. Keeping a stray physical cursor out is the input lock's job
    // (ZANDRONUM_BRIDGE_INPUT_LOCK), not a cvar's.
  );
  if (opts.seed != null) args.push("-rngseed", String(opts.seed));
  // [Doruk-Aksoy] The validation layer from the device's creation, for a launch made under FUACTL_VALIDATE (validationLaunch).
  args.push(...validationLaunch(opts.validate || "").args);
  // [rc4l] Arbitrary cvars, applied BEFORE the map loads. Some only take effect at level start --
  // sv_nomonsters is the obvious one -- so setting them over the bridge afterwards is too late and
  // the instance comes up full of monsters shooting at whatever is being measured.
  if (opts.cvars) {
    for (const [k, v] of Object.entries(opts.cvars)) args.push("+set", k, String(v));
  }
  if (opts.extraArgs) args.push(...opts.extraArgs);
  args.push(...loopbackArgs(opts));
  args.push(...gamePortArgs(opts));
  args.push(...envEngineArgs(opts.env));

  // [rc4l] The map goes LAST, because the engine runs `+` commands in the order they appear.
  //
  // This used to sit above the cvars, directly under a comment promising they were applied first.
  // They were not: +map ran, the level spawned, and only then did sv_nomonsters arrive -- so every
  // instance came up full of monsters despite being asked for none, including the hands-on build.
  // Monsters shove the player off a recorded position and shoot whatever is being measured, which
  // is the one thing a measurement instance must not have.
  // [rc4l] connectArg connects as a shortcut does, with -connect, which -record needs to start a clientside demo.
  if (opts.connect) args.push(opts.connectArg ? "-connect" : "+connect", opts.connect);
  // [rc4l] A demo brings its own map, which a +map before it would load first and trace as the demo's.
  else if (opts.playdemo) args.push("-playdemo", opts.playdemo);
  // [rc4l] A recording starts with the game the engine itself starts (-record with -warp), since a +recordmap on the command line is dropped and a +map after -record loads the level twice.
  else if (opts.record) args.push("-record", opts.record, "-warp", String(warpNumber(opts.map || "MAP01")));
  // [rc4l] A savegame brings its own level, as a demo does.
  else if (opts.loadgame) args.push("-loadgame", opts.loadgame);
  else args.push("+map", opts.map || "MAP01");

  // [rc4l] ...and anything that only means something once a level EXISTS goes after it.
  //
  // Cheats are the case: `god` acts on a player pawn, so issued before the map it is either
  // ignored or applied to nothing. That is the mirror of the cvar bug above -- same command line,
  // opposite ordering requirement -- so both sides are stated here rather than left to whoever
  // adds the next argument.
  // [rc4l] Word by word, since the engine quotes an argument holding a space, which makes "+recordmap f.lmp MAP01" one unknown command.
  for (const c of opts.postMap || []) {
    const [head, ...tail] = commandWords(c);
    args.push(`+${head}`, ...tail);
  }

  return args;
}

// [rc4l] Why a binary's folder cannot start the engine, or null: without a fua_core_*.pk3 beside it the engine stops on a modal error box.
export function missingCoreData(dir, listing = fs.readdirSync(dir)) {
  if (listing.some((f) => /^fua_core_.+\.pk3$/i.test(f))) return null;
  return `no fua_core_*.pk3 beside ${dir} -- copy the staged folder's *.pk3 next to the binary, or the engine stops on a modal error`;
}

// [Doruk-Aksoy] Whether an instance's window drops the OS's keyboard and mouse: unless it is hands-on, or windowMessages asks it to take the key messages a test posts, which never takes focus.
export function launchesInputLocked(opts = {}) {
  return !opts.allowOsInput && !opts.windowMessages;
}

// [Doruk-Aksoy] Whether an instance opens without taking the user's foreground: `focus` false or true decides for this launch (--no-focus, --focus, the MCP tool's `focus`), else FUACTL_NO_FOCUS (set, and not 0) for every launch; a hands-off instance never takes it either way.
export function launchesWithoutFocus(opts = {}, env = process.env) {
  if (opts.focus === false || opts.windowMessages) return true;
  if (opts.focus === true) return false;
  const v = env.FUACTL_NO_FOCUS;
  return v != null && v !== "" && v !== "0";
}

// [rc4l] Whether an instance runs on the hidden desktop: `hidden` decides for this launch, a launch asking for focus is watched and stays visible, else FUACTL_HIDDEN (set, and not 0) decides; Windows only.
export function launchesHidden(opts = {}, env = process.env, platform = process.platform) {
  if (platform !== "win32") return false;
  if (opts.hidden != null) return !!opts.hidden;
  if (opts.focus === true) return false;
  const v = env.FUACTL_HIDDEN;
  return v != null && v !== "" && v !== "0";
}

// [rc4l] The program and arguments that start bin: itself, or the hiddenrun helper starting it on the hidden desktop.
export function launchCommand(bin, args, hidden, helper) {
  return hidden ? { exe: helper(), args: [bin, ...args] } : { exe: bin, args };
}

// [rc4l] The hiddenrun helper, built on first use.
async function hiddenRunHelper() {
  const [{ ensureNative }, { pickCmake }] = await Promise.all([import("./native.mjs"), import("./shot.mjs")]);
  return ensureNative("hiddenrun", pickCmake());
}

// Spawn one instance. opts: { iwad, map, skill, seed, port, token, logDir, extraArgs, host, focus, hidden }.
export async function launchInstance(opts = {}) {
  const bin = opts.engine || resolveEngine();
  const dir = path.dirname(bin);
  const missing = missingCoreData(dir);
  if (missing) throw new Error(missing);
  const port = opts.port || (await freePort());
  const token = opts.token || crypto.randomBytes(12).toString("hex");
  // [Doruk-Aksoy] A folder of fuactl's own goes once its job is done, the launches clearing finished ones as they go.
  if (!opts.logDir) prunePeriodically();
  const logDir = opts.logDir || fs.mkdtempSync(path.join(os.tmpdir(), "fuactl-"));
  const log = path.join(logDir, `engine-${port}.log`);
  const iniPath = path.join(logDir, "fua-bridge.ini");
  // Written BEFORE the engine starts, or the video mode is already chosen by the time it is read.
  writeInstanceIni(iniPath, opts);
  // [Doruk-Aksoy] With the bridge port resolved, which the game port is drawn from.
  const validate = opts.validate ?? validationMode();
  const args = engineArgs({ ...opts, port, validate }, iniPath);

  // [rc4l] CAPTURE the engine's own stdout and stderr. This was "ignore".
  //
  // The bridge tees the CONSOLE to its log, which covers everything the engine prints on purpose --
  // and nothing about how it died. An engine that hits a fatal error, an unhandled exception or a
  // failed allocation says so on stderr and then exits, and with stdio ignored that message went
  // nowhere: the log simply stopped mid-line and the process was gone. Chasing a crash that reports
  // nothing was costing whole test runs to learn one bit ("it died").
  const stdioLog = path.join(logDir, `engine-${port}.stdio.log`);
  const stdioFd = fs.openSync(stdioLog, "a");
  const hidden = launchesHidden(opts);
  const helper = hidden ? await hiddenRunHelper() : null;
  const command = launchCommand(bin, args, hidden, () => helper);
  const proc = spawn(command.exe, command.args, {
    cwd: dir,
    stdio: ["ignore", stdioFd, stdioFd],
    env: {
      ...process.env,
      ...validationLaunch(validate).env,
      ZANDRONUM_BRIDGE_PORT: String(port),
      ZANDRONUM_BRIDGE_PARENT_PID: String(process.pid), // watchdog reaps if fuactl dies
      ZANDRONUM_BRIDGE_TOKEN: token,
      ZANDRONUM_BRIDGE_LOG: log,
      // Hands-off: the window drops OS keyboard/mouse; only harness-injected input reaches the sim.
      ZANDRONUM_BRIDGE_INPUT_LOCK: launchesInputLocked(opts) ? "1" : "",
      // [Doruk-Aksoy] The window opens under the user's and never pulls itself forward (the engine's MCP_NoFocus).
      ZANDRONUM_BRIDGE_NO_FOCUS: launchesWithoutFocus(opts) ? "1" : "",
    },
  });
  // [Doruk-Aksoy] A binary that cannot start fails this launch, where its unheard 'error' event ended the whole suite.
  try { await started(proc, command.exe); } finally { if (!proc.pid) fs.closeSync(stdioFd); }
  if (!opts.logDir && proc.pid) {
    try { writeLogDirOwner(logDir, { enginePid: proc.pid }); } catch { /* [Doruk-Aksoy] Without it the folder is kept a day, as an older launch's is. */ }
  }
  return noteLaunch({ proc, pid: proc.pid, port, token, host: opts.host || "127.0.0.1", log, stdioLog, logDir, engine: bin, validate, hidden, cvars: { ...opts.cvars } });
}

// [Doruk-Aksoy] The launches of the stoppingLeftInstances call they run under, so scenarios side by side each stop only their own.
const launchScope = new AsyncLocalStorage();

// [Doruk-Aksoy] Records inst with the run it was launched under, if any, and hands it back.
export function noteLaunch(inst) {
  const mine = launchScope.getStore();
  if (mine) mine.push(inst);
  return inst;
}

// [Doruk-Aksoy] fn's value once every instance it launched and left running is stopped, which a throw between a launch and its finally would leave holding its port; its last line stays last.
export async function stoppingLeftInstances(fn, stop = stopInstance) {
  const mine = [];
  const stopLeft = async () => {
    const left = mine.filter((i) => i.proc && i.proc.exitCode == null && !i.proc.signalCode);
    for (const i of left) { try { await stop(i); } catch { /* [Doruk-Aksoy] One that cannot be stopped is still counted. */ } }
    return left.length;
  };
  let out;
  try { out = await launchScope.run(mine, fn); } catch (e) { await stopLeft(); throw e; }
  const left = await stopLeft();
  if (!left || !out || !Array.isArray(out.lines) || !out.lines.length) return out;
  return { ...out, lines: [...out.lines.slice(0, -1), `stopped ${left} engine${left === 1 ? "" : "s"} it left running`, out.lines.at(-1)] };
}

// [Doruk-Aksoy] Resolves once proc has started, and rejects naming what could not start when it never does.
export function started(proc, what) {
  return new Promise((resolve, reject) => {
    proc.once("spawn", resolve);
    proc.once("error", (e) => reject(new Error(`${what} could not start: ${e.code || e.message}`)));
  });
}

// [rc4l] How proc ended ({ code, signal }) once it has, or null when it is still running after timeoutMs.
export function exited(proc, timeoutMs) {
  if (proc.exitCode != null || proc.signalCode) return Promise.resolve({ code: proc.exitCode, signal: proc.signalCode });
  return new Promise((resolve) => {
    const onExit = (code, signal) => { clearTimeout(timer); resolve({ code, signal }); };
    // [MGOOOOOO] A timed-out wait lets go of its listener, so a loop polling the end adds none.
    const timer = setTimeout(() => { proc.off("exit", onExit); resolve(null); }, timeoutMs);
    proc.once("exit", onExit);
  });
}

// [MGOOOOOO] Waits with no timeout for proc to end, runs `ended`, and gives the code a command staying up beside it leaves with: the engine's own, or 1 for a signal.
export function exitCodeOnEnd(proc, ended = () => {}) {
  return new Promise((resolve) => {
    const done = (code, signal) => { ended(); resolve(code ?? (signal ? 1 : 0)); };
    if (proc.exitCode != null || proc.signalCode) done(proc.exitCode, proc.signalCode);
    else proc.once("exit", done);
  });
}

// Ask an instance to quit cleanly (SIGTERM -> engine's clean-quit path), then hard-kill after grace.
export async function stopInstance(inst, graceMs = 4000, deps = {}) {
  const how = await endInstance(inst, graceMs, deps);
  // [Doruk-Aksoy] Read once the engine is gone, so its log holds every message the validation layer sent.
  noteValidation(inst);
  return how;
}

// [Doruk-Aksoy] Kills an instance as a crash does and returns only once its engine is gone, since the next one on its user folder would find its identity key locked and play as a copy; throws when it never goes.
export async function killInstance(inst, limitMs = scaled(60000), { read = readStdioLog, alive = pidAlive, ...deps } = {}) {
  const engine = inst.hidden ? hiddenEnginePid(read(inst)) : null;
  await stopInstance(inst, limitMs, { ...deps, read, signal: "SIGKILL" });
  if (!(await exited(inst.proc, limitMs)) || (engine && alive(engine))) throw new Error(`the killed engine (pid ${engine || inst.pid}) was still there after ${limitMs / 1000} s`);
}

// [Doruk-Aksoy] `signal` SIGKILL ends the engine without its shutdown handlers on every platform, where the SIGTERM default is a clean quit on Linux and macOS.
async function endInstance(inst, graceMs, { killPid = (pid, sig) => process.kill(pid, sig), read = readStdioLog, signal = "SIGTERM" } = {}) {
  if (!inst.proc || inst.proc.exitCode != null || inst.proc.signalCode) return "already-exited";
  const gone = exited(inst.proc, graceMs);
  // [Doruk-Aksoy] A hidden instance's engine is ended itself: hiddenrun, waiting on it, exits once Windows has closed the engine's files and sockets, where ending hiddenrun left them held for a while after (a database still locked, a game port still bound).
  const engine = inst.hidden ? hiddenEnginePid(read(inst)) : null;
  try { if (engine) killPid(engine, signal); else inst.proc.kill(signal); } catch { /* ignore */ }
  let how = "clean";
  if (!(await gone)) {
    try { inst.proc.kill("SIGKILL"); } catch { /* ignore */ }
    how = "forced";
  }
  // [rc4l] A hidden instance's engine dies after its hiddenrun, when the job closes, so the next launch waits for it to let go of its ports.
  if (inst.hidden) await pidGone(engine, graceMs);
  return how;
}

// [rc4l] The engine's pid hiddenrun wrote to the stdio log, or null.
export function hiddenEnginePid(text) {
  const m = String(text || "").match(/^hiddenrun: pid (\d+)/m);
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] The engine's own pid, which a hidden instance's proc (hiddenrun) is not, for whatever reads its windows or samples it.
export function enginePid(inst, read = readStdioLog) {
  return (inst.hidden && hiddenEnginePid(read(inst))) || inst.pid;
}

function readStdioLog(inst) {
  try { return fs.readFileSync(inst.stdioLog, "utf8"); } catch { return ""; }
}

// [rc4l] Resolves once pid is gone (or null), or after timeoutMs.
export async function pidGone(pid, timeoutMs, alive = pidAlive, wait = (ms) => new Promise((r) => setTimeout(r, ms))) {
  for (let left = timeoutMs; pid != null && alive(pid) && left > 0; left -= 50) await wait(50);
}
