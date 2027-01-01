import { test } from "node:test";
import assert from "node:assert/strict";
import { EventEmitter } from "node:events";
import fs from "node:fs";
import { spawn, spawnSync } from "node:child_process";
import os from "node:os";
import path from "node:path";
import { resolveEngine, engineArgs, launchesWithoutFocus, launchesInputLocked, launchesHidden, launchCommand, hiddenEnginePid, enginePid, pidGone, killInstance, DEFAULT_IWAD, loopbackArgs, gamePortArgs, envEngineArgs, commandWords, warpNumber, describeExit, countEngineLines, missingCoreData, resFlag, exited, started, stopInstance, stoppingLeftInstances, noteLaunch, slashed } from "../src/launch.mjs";
import { sweepDirFor, pickCmake, resolveTarget, readSession, sessionFileFor, restartSessionFile, cameraFromFlags, cvarValueFrom, parseCvarFlag, spotLaunch, spotMode, parkFileFor, parkedLaunch, PARKED, clearPortSessions, liveTarget, pidAlive, buildErrors, summarizeGtest, testBinaries, combineGtest, sourcesStamp, standAt, launchFileFor, holdingLaunchFile, launchInProgress, awaitLaunch, atFromCamera, releaseOf, stepTag, stageCompanions, stageMusicData, MUSIC_DATA } from "../src/shot.mjs";
import { tempDir } from "../src/tempdir.mjs";

// Run `fn` with cwd moved to `dir` and FUACTL_ENGINE cleared, then put both back.
function inDir(dir, fn) {
  const cwd = process.cwd();
  const env = process.env.FUACTL_ENGINE;
  delete process.env.FUACTL_ENGINE;
  process.chdir(dir);
  try {
    return fn();
  } finally {
    process.chdir(cwd);
    if (env !== undefined) process.env.FUACTL_ENGINE = env;
  }
}

// A repo root with one staged binary at `rel`, plus the tools/fuactl folder a command may run from.
function repoWith(rel) {
  const root = fs.realpathSync(tempDir("fuactl-resolve-"));
  const bin = path.join(root, rel);
  fs.mkdirSync(path.dirname(bin), { recursive: true });
  fs.writeFileSync(bin, "");
  fs.mkdirSync(path.join(root, "tools", "fuactl"), { recursive: true });
  return { root, bin };
}

// [rc4l] The list held only the mac .app, so on Windows every command needing the binary died with
// "engine binary not found" -- including `ui screenshot`, which only wants the folder the PNG lands
// in. Swept over all three so a platform cannot be added to the compile scripts and missed here.
for (const rel of [
  "build/ForkUnderA.app/Contents/MacOS/forkundera",
  "dist-windows/forkundera.exe",
  "dist-linux/forkundera",
]) {
  test(`resolveEngine finds a binary staged at ${rel}`, () => {
    const { root, bin } = repoWith(rel);

    assert.equal(inDir(root, resolveEngine), bin, "from the repo root");
    assert.equal(inDir(path.join(root, "tools", "fuactl"), resolveEngine), bin, "from tools/fuactl");
  });
}

test("resolveEngine prefers FUACTL_ENGINE over anything staged", () => {
  const { root, bin } = repoWith("dist-windows/forkundera.exe");
  const override = path.join(root, "elsewhere", "forkundera");
  fs.mkdirSync(path.dirname(override), { recursive: true });
  fs.writeFileSync(override, "");

  const cwd = process.cwd();
  const env = process.env.FUACTL_ENGINE;
  process.env.FUACTL_ENGINE = override;
  process.chdir(root);
  try {
    assert.equal(resolveEngine(), override);
    assert.notEqual(resolveEngine(), bin);
  } finally {
    process.chdir(cwd);
    if (env === undefined) delete process.env.FUACTL_ENGINE; else process.env.FUACTL_ENGINE = env;
  }
});

// ---------------------------------------------------------------- the command line

// Read the value `+set <name> V` sets, or undefined when the cvar is never set.
function setValue(args, name) {
  for (let i = 0; i + 2 < args.length; i++) {
    if (args[i] === "+set" && args[i + 1] === name) return args[i + 2];
  }
  return undefined;
}

test("a harness instance keeps the OS mouse out of the game", () => {
  // use_mouse is the one that stops a stray cursor: on Windows it gates OS mouse buttons, movement
  // and wheel out of the GUI (i_input.cpp), and in a live level it stops the view being turned.
  const args = engineArgs({}, "x.ini");

  assert.equal(setValue(args, "use_mouse"), "0");
  assert.equal(setValue(args, "use_joystick"), "0");
});

// [Doruk-Aksoy] A test engine wrote Continue records and test wads into the player's own folder, and a disconnecting test client was sent back to an earlier test's save.
test("a driven launch keeps its user folder beside its config, a hands-on one the player's, and userDir names another", () => {
  const valueOf = (args) => { const i = args.indexOf("-fua_userdir"); return i < 0 ? null : args[i + 1]; };
  assert.equal(valueOf(engineArgs({}, path.join("tmp", "fuactl-x", "fua-bridge.ini"))), path.join("tmp", "fuactl-x", "profile"));
  assert.equal(valueOf(engineArgs({ allowOsInput: true }, "x.ini")), null);
  assert.equal(valueOf(engineArgs({ userDir: "shared" }, "x.ini")), "shared");
  assert.equal(valueOf(engineArgs({ allowOsInput: true, userDir: "mine" }, "x.ini")), "mine");
});

// [Doruk-Aksoy] A cold run's caches start empty in a folder of its own, while every other launch shares the platform's.
test("only cacheDir gives a launch caches of its own", () => {
  const valueOf = (args) => { const i = args.indexOf("-fua_cachedir"); return i < 0 ? null : args[i + 1]; };
  assert.equal(valueOf(engineArgs({}, "x.ini")), null);
  assert.equal(valueOf(engineArgs({ cacheDir: "cold" }, "x.ini")), "cold");
});

// [Doruk-Aksoy] On Linux an unfocused window's first level stayed paused (leveltime 1) until a map command, so dbedge's first scripts never ran.
test("a driven launch never pauses in the background unless its cvars say so, and a hands-on one does as players' do", () => {
  const last = (args) => { let v = null; for (let i = 0; i < args.length - 2; i++) if (args[i] === "+set" && args[i + 1] === "i_pauseinbackground") v = args[i + 2]; return v; };
  assert.equal(last(engineArgs({}, "x.ini")), "0");
  assert.equal(last(engineArgs({ cvars: { i_pauseinbackground: 1 } }, "x.ini")), "1");
  assert.equal(last(engineArgs({ allowOsInput: true }, "x.ini")), null);
});

// [Doruk-Aksoy] acsshaders and acsshadersopt saved one name into the shared save folder at once on Linux, so a load brought in the other's save.
test("a driven launch saves beside its config, a hands-on one where the player's saves go, and saveDir names another", () => {
  const valueOf = (args) => { const i = args.indexOf("-savedir"); return i < 0 ? null : args[i + 1]; };
  assert.equal(valueOf(engineArgs({}, path.join("tmp", "fuactl-x", "fua-bridge.ini"))), path.join("tmp", "fuactl-x", "saves"));
  assert.equal(valueOf(engineArgs({ allowOsInput: true }, "x.ini")), null);
  assert.equal(valueOf(engineArgs({ saveDir: "shared" }, "x.ini")), "shared");
});

// [Doruk-Aksoy] focus false or true decides for one launch, and otherwise FUACTL_NO_FOCUS (set, and not 0) for every launch.
test("a launch leaves the user's foreground alone when asked to, or when FUACTL_NO_FOCUS says so", () => {
  assert.equal(launchesWithoutFocus({}, {}), false);
  assert.equal(launchesWithoutFocus({ windowMessages: true }, {}), true);
  assert.equal(launchesWithoutFocus({}, { FUACTL_NO_FOCUS: "1" }), true);
  assert.equal(launchesWithoutFocus({}, { FUACTL_NO_FOCUS: "0" }), false);
  assert.equal(launchesWithoutFocus({}, { FUACTL_NO_FOCUS: "" }), false);
  assert.equal(launchesWithoutFocus({ focus: false }, {}), true);
  assert.equal(launchesWithoutFocus({ focus: true }, { FUACTL_NO_FOCUS: "1" }), false);
});

// [rc4l] hidden decides for one launch, else FUACTL_HIDDEN, and only on Windows.
test("a launch runs on the hidden desktop when asked to or when FUACTL_HIDDEN says so, on Windows only", () => {
  assert.equal(launchesHidden({}, {}, "win32"), false);
  assert.equal(launchesHidden({}, { FUACTL_HIDDEN: "1" }, "win32"), true);
  assert.equal(launchesHidden({}, { FUACTL_HIDDEN: "0" }, "win32"), false);
  assert.equal(launchesHidden({}, { FUACTL_HIDDEN: "" }, "win32"), false);
  assert.equal(launchesHidden({ hidden: false }, { FUACTL_HIDDEN: "1" }, "win32"), false);
  assert.equal(launchesHidden({ hidden: true }, {}, "win32"), true);
  assert.equal(launchesHidden({ hidden: true }, { FUACTL_HIDDEN: "1" }, "linux"), false);
  assert.equal(launchesHidden({ focus: true }, { FUACTL_HIDDEN: "1" }, "win32"), false);
  assert.equal(launchesHidden({ focus: false }, { FUACTL_HIDDEN: "1" }, "win32"), true);
});

test("a hidden engine's pid is read from hiddenrun's line in the stdio log", () => {
  assert.equal(hiddenEnginePid("hiddenrun: pid 4312 on desktop fuactl-hidden\nfatal: x\n"), 4312);
  assert.equal(hiddenEnginePid("no relay here\n"), null);
  assert.equal(hiddenEnginePid(undefined), null);
});

// [Doruk-Aksoy] cameraidle and windowresize looked for hiddenrun's windows, which has none, so a hidden suite failed them.
test("an instance's engine pid is hiddenrun's child when hidden, else its own process", () => {
  const read = () => "hiddenrun: pid 5232 on desktop fuactl-hidden-4308\n";
  assert.equal(enginePid({ pid: 4308, hidden: true }, read), 5232);
  assert.equal(enginePid({ pid: 4308, hidden: true }, () => ""), 4308);
  assert.equal(enginePid({ pid: 4308, hidden: false }, read), 4308);
});

test("pidGone waits while the pid lives, up to its limit, and not at all for no pid", async () => {
  let checks = 0;
  await pidGone(7, 1000, () => ++checks < 3, async () => {});
  assert.equal(checks, 3);
  let waits = 0;
  await pidGone(7, 120, () => true, async () => { waits++; });
  assert.equal(waits, 3);
  await pidGone(null, 1000, () => { throw new Error("asked"); });
});

test("a hidden launch starts the engine through hiddenrun, its arguments after the engine's path", () => {
  const helper = () => "C:/h/hiddenrun.exe";
  assert.deepEqual(launchCommand("C:/e/forkundera.exe", ["-iwad", "x.wad"], true, helper), { exe: "C:/h/hiddenrun.exe", args: ["C:/e/forkundera.exe", "-iwad", "x.wad"] });
  assert.deepEqual(launchCommand("C:/e/forkundera.exe", ["-iwad", "x.wad"], false, () => { throw new Error("built"); }), { exe: "C:/e/forkundera.exe", args: ["-iwad", "x.wad"] });
});

// [Doruk-Aksoy] A launch naming no IWAD gets the Freedoom 2 that ships beside the binary, since one the engine cannot find opens its modal IWAD picker and hangs the launch.
test("a launch naming no IWAD runs freedoom2.wad", () => {
  assert.deepEqual(engineArgs({}, "x.ini").slice(0, 2), ["-iwad", DEFAULT_IWAD]);
  assert.equal(DEFAULT_IWAD, "freedoom2.wad");
  assert.deepEqual(engineArgs({ iwad: "doom2.wad" }, "x.ini").slice(0, 2), ["-iwad", "doom2.wad"]);
  assert.ok(!engineArgs({ iwad: null }, "x.ini").includes("-iwad"));
});

// [Doruk-Aksoy] The layer has to be on when the device is made, so it rides the command line rather than a cvar set once the level is up.
test("a validated launch turns fua_dg_validation on from the command line, and an ordinary one leaves it alone", () => {
  assert.equal(setValue(engineArgs({ validate: "core" }, "x.ini"), "fua_dg_validation"), "1");
  assert.equal(setValue(engineArgs({ validate: "sync" }, "x.ini"), "fua_dg_validation"), "1");
  assert.equal(setValue(engineArgs({}, "x.ini"), "fua_dg_validation"), undefined);
});

// [rc4l] A driven run compares frames and frame times, which a scale chosen by the GPU's load would make differ between runs.
test("a driven instance draws its scene at full scale, and a hands-on one as players do", () => {
  assert.equal(setValue(engineArgs({}, "x.ini"), "vid_fua_dynres"), "0");
  assert.equal(setValue(engineArgs({ allowOsInput: true }, "x.ini"), "vid_fua_dynres"), undefined);
  // [rc4l] A side's own cvars come after, so a scenario pinning a scale is not overruled.
  const args = engineArgs({ cvars: { vid_fua_dynres: 1 } }, "x.ini");
  assert.ok(args.lastIndexOf("vid_fua_dynres") > args.indexOf("vid_fua_dynres"));
});

// [Doruk-Aksoy] Every driven launch is silent, the netplay pairs and the MCP's too, while a hands-on one plays as players hear it and a scenario's own volume still wins.
test("a driven instance is muted, and a hands-on one is not", () => {
  assert.equal(setValue(engineArgs({}, "x.ini"), "snd_sfxvolume"), "0");
  assert.equal(setValue(engineArgs({}, "x.ini"), "snd_musicvolume"), "0");
  assert.equal(setValue(engineArgs({ allowOsInput: true }, "x.ini"), "snd_sfxvolume"), undefined);
  const args = engineArgs({ cvars: { snd_musicvolume: 0.001 } }, "x.ini");
  assert.ok(args.lastIndexOf("snd_musicvolume") > args.indexOf("snd_musicvolume"));
});

test("a harness instance does NOT disable the menu mouse it injects into", () => {
  // [rc4l] m_use_mouse used to be forced to 0 here. menu.cpp drops every GUI mouse event when it is
  // 0, injected ones included, so `ui click` reported {"clicked":[x,y]} and did nothing -- on every
  // platform. Setting it at all is the bug; the physical cursor is use_mouse's job, above.
  assert.equal(setValue(engineArgs({}, "x.ini"), "m_use_mouse"), undefined);
});

test("every instance gets its own config, never the user's ini", () => {
  // Without -config the engine reads the user's real ini and writes its overrides back on exit,
  // which both poisons a clean baseline and breaks the mouse of whoever owns the machine.
  const args = engineArgs({}, "/tmp/run-7/fua-bridge.ini");
  const at = args.indexOf("-config");

  assert.notEqual(at, -1, "-config is not optional");
  assert.equal(args[at + 1], "/tmp/run-7/fua-bridge.ini");
});

test("seed and map reach the command line, and a client connects instead of loading a map", () => {
  const local = engineArgs({ seed: 777, map: "MAP07", skill: 4 }, "x.ini");
  assert.deepEqual(local.slice(local.indexOf("-rngseed"), local.indexOf("-rngseed") + 2), ["-rngseed", "777"]);
  assert.equal(local[local.indexOf("+map") + 1], "MAP07");
  assert.equal(local[local.indexOf("-skill") + 1], "4");

  const client = engineArgs({ connect: "127.0.0.1:10666" }, "x.ini");
  assert.equal(client[client.indexOf("+connect") + 1], "127.0.0.1:10666");
  assert.equal(client.includes("+map"), false, "a joining client must not also load a local map");

  const recorder = engineArgs({ connect: "127.0.0.1:10666", connectArg: true }, "x.ini");
  assert.equal(recorder[recorder.indexOf("-connect") + 1], "127.0.0.1:10666");
  assert.equal(recorder.includes("+connect") || recorder.includes("+map"), false, "a client connecting on its command line neither types connect nor loads a map");
});

test("cvars are set BEFORE the map loads, not after it", () => {
  // [rc4l] The engine runs `+` arguments in the order given, and a level-start cvar set after +map
  // does nothing to the level already standing. sv_nomonsters is the one that bites: an instance
  // asked for no monsters came up full of them, and they shove the player off the position a repro
  // was recorded at and shoot whatever is being measured.
  //
  // A comment above the cvar loop claimed this ordering for a long time while the code did the
  // opposite, so it is asserted here rather than described there.
  const args = engineArgs({ map: "MAP07", cvars: { sv_nomonsters: 1, fua_vulkan: 1 } }, "x.ini");

  for (const key of ["sv_nomonsters", "fua_vulkan"]) {
    const at = args.indexOf(key);
    assert.notEqual(at, -1, `${key} never reached the command line`);
    assert.ok(at < args.indexOf("+map"), `${key} is set after +map, so the level never sees it`);
  }
});

test("resolveEngine names every path it tried when it finds nothing", () => {
  const root = fs.realpathSync(tempDir("fuactl-resolve-"));

  assert.throws(() => inDir(root, resolveEngine), (err) => {
    // The message is the whole fix for a mis-set path, so it has to list the real candidates.
    assert.match(err.message, /FUACTL_ENGINE/);
    assert.match(err.message, /dist-windows/);
    assert.match(err.message, /dist-linux/);
    assert.match(err.message, /ForkUnderA\.app/);
    return true;
  });
});

test("an exit code the engine dies with is named, signed or not", () => {
  // [rc4l] 3221225781 is what a run from build-win/ printed when its DLLs were not beside it.
  assert.match(describeExit(3221225781), /0xc0000135: a DLL next to the binary is missing/);
  assert.match(describeExit(-1073741819), /0xc0000005: access violation/);
  assert.equal(describeExit(1), "1");
  assert.equal(describeExit(null), "still running");
});

test("engines are counted from tasklist's lines, and its no-match message counts as none", () => {
  const two = "\r\nforkundera.exe    1234 Console    1  512,000 K\r\nforkundera.exe    5678 Console    1  498,000 K\r\n";
  assert.equal(countEngineLines(two), 2);
  assert.equal(countEngineLines("INFO: No tasks are running which match the specified criteria.\r\n"), 0);
});

test("engines are counted from ps names on macOS and Linux, and nothing merely like one counts", () => {
  const ps = "launchd\n/Applications/ForkUnderA.app/Contents/MacOS/forkundera\nforkundera\nforkundera-helper\nbash\n";
  assert.equal(countEngineLines(ps), 2);
});

test("a pair lands in sweep/ beside whichever engine is running", () => {
  assert.equal(sweepDirFor("/repo/dist-windows/forkundera.exe"), "/repo/dist-windows/sweep");
  assert.equal(sweepDirFor("/repo/build-win/Release/forkundera.exe"), "/repo/build-win/Release/sweep");
});

test("cmake comes from FUACTL_CMAKE, then any Visual Studio 2022 edition, then PATH", () => {
  const pf = "/pf";
  const pro = path.join(pf, "Microsoft Visual Studio/2022", "Professional", "Common7/IDE/CommonExtensions/Microsoft/CMake/CMake/bin/cmake.exe");
  assert.equal(pickCmake({ FUACTL_CMAKE: "/x/cmake", ProgramFiles: pf }, () => true), "/x/cmake");
  assert.equal(pickCmake({ ProgramFiles: pf }, (p) => p === pro), pro);
  const x86 = "C:/Program Files (x86)/Microsoft Visual Studio/2022/BuildTools/";
  assert.ok(pickCmake({ ProgramFiles: pf }, (p) => p.replace(/\\/g, "/").startsWith(x86)).replace(/\\/g, "/").startsWith(x86), "Build Tools installs under Program Files (x86)");
  assert.equal(pickCmake({}, () => false), "cmake");
});

test("a command means --port first, then the last play session, and nothing when there is neither", () => {
  const s = { port: 7801, token: "s", engine: "/b/forkundera.exe", pid: 42 };
  assert.deepEqual(resolveTarget({ port: "7799", token: "t" }, s), { port: 7799, token: "t", engine: null, pid: null });
  assert.deepEqual(resolveTarget({}, s), { port: 7801, token: "s", engine: "/b/forkundera.exe", pid: 42 });
  assert.deepEqual(resolveTarget({ token: "t" }, { port: 7801, token: "s" }), { port: 7801, token: "t", engine: null, pid: null });
  assert.equal(resolveTarget({}, null), null);
  assert.deepEqual(resolveTarget({ port: "7801" }, s), { port: 7801, token: "s", engine: "/b/forkundera.exe", pid: 42 });
  assert.deepEqual(resolveTarget({ port: "7801", token: "t" }, s).pid, null, "a token given by hand is not the session's engine");
  assert.deepEqual(resolveTarget({ token: "t" }, s).pid, null);
  assert.deepEqual(resolveTarget({ port: "7799" }, s), { port: 7799, token: null, engine: null, pid: null });
  assert.equal(sessionFileFor("/x/.play-session", 7801), "/x/.play-session-7801");
  // [rc4l] play --restart --port 7801 replaces the instance on 7801, never the last launch on another port.
  assert.equal(restartSessionFile("/x/.play-session", "7801"), "/x/.play-session-7801");
  assert.equal(restartSessionFile("/x/.play-session", undefined), "/x/.play-session");
});

// [rc4l] A build launched from build-win writes its captures beside itself, so a shot that looked beside the staged binary found nothing.
test("a play session records the binary it launched and its engine's process", () => {
  const dir = tempDir("session-");
  const file = path.join(dir, ".play-session");
  fs.writeFileSync(file, "PORT=7799\nTOKEN=abc\nPID=4242\nENGINE=F:/A B/build-win/Release/forkundera.exe\n");
  assert.deepEqual(readSession(file), { port: 7799, token: "abc", engine: "F:/A B/build-win/Release/forkundera.exe", pid: 4242 });
  fs.writeFileSync(file, "PORT=7799\nTOKEN=abc\n");
  assert.deepEqual(readSession(file), { port: 7799, token: "abc", engine: null, pid: null });
  assert.equal(readSession(path.join(dir, "absent")), null);
});

// [rc4l] ready connected with a dead launch's token, or none, while play still checked the new engine's world, and once knocked play off a one-client bridge.
test("ready connects only with a token whose engine is still running", () => {
  const alive = (pid) => pid === 7;
  assert.equal(liveTarget({ port: 7799, token: "t", pid: 7 }, alive), true);
  assert.equal(liveTarget({ port: 7799, token: "t", pid: 8 }, alive), false, "a stale session names a dead engine");
  assert.equal(liveTarget({ port: 7799, token: "t", pid: null }, alive), true, "no pid to check: --token given by hand");
  assert.equal(liveTarget({ port: 7799, token: null, pid: 7 }, alive), false);
  assert.equal(liveTarget(null, alive), false);
  assert.equal(pidAlive(process.pid), true);
  const gone = spawnSync(process.execPath, ["-e", ""]).pid;
  assert.equal(pidAlive(gone), false);
});

test("the live camera stands as the position a spot or standAt takes", () => {
  assert.deepEqual(atFromCamera({ x: 1, y: 2, z: 3, yaw: 90, pitch: -10, viewz: 44, map: "MAP01" }), { x: 1, y: 2, z: 3, angle: 90, pitch: -10 });
});

// [rc4l] Queue #38 showed only for two tics of a crouch, and a held action stepped tic by tic is how it was caught.
test("a held action is let go by its minus form, and each stepped tic's capture sorts in order", () => {
  assert.equal(releaseOf("+crouch"), "-crouch");
  assert.equal(releaseOf("+use"), "-use");
  assert.equal(stepTag("cs", 3), "cs_03");
  assert.equal(stepTag("cs", 12), "cs_12");
});

test("a camera comes from --spot, else --at with --face, else nowhere", () => {
  const dir = tempDir("spots-");
  const spots = path.join(dir, "spots.json");
  fs.writeFileSync(spots, JSON.stringify({ spots: { s: { x: 1, y: 2, z: 3, angle: 90, shows: "it" } } }));
  assert.deepEqual(cameraFromFlags({ spot: "s", at: "9,9,9" }, spots), { x: 1, y: 2, z: 3, angle: 90, pitch: 0, shows: "it" });
  assert.deepEqual(cameraFromFlags({ at: "4,5,6", face: "180,-30" }, spots), { x: 4, y: 5, z: 6, angle: 180, pitch: -30 });
  assert.deepEqual(cameraFromFlags({ at: "4,5,6" }, spots, "90,0"), { x: 4, y: 5, z: 6, angle: 90, pitch: 0 });
  assert.equal(cameraFromFlags({}, spots), null);
  assert.equal(cameraFromFlags({ spot: "s", force: true }, spots).force, 1);   // [rc4l] a spot saved where something now stands
  assert.equal(cameraFromFlags({ force: true }, spots), null);
});

test("a cvar's value is read off the console echo, and anything else is no value", () => {
  assert.equal(cvarValueFrom('"fua_mesh_sky" is "true"'), "true");
  assert.equal(cvarValueFrom('"gl_plane_reflection" is "0"\n'), "0");
  assert.equal(cvarValueFrom("Unknown command \"nope\""), null);
});

test("a binary folder with no fua_core pk3 is refused before the engine can open an error box", () => {
  // [rc4l] A comparison build copied without its pk3s popped "Cannot find fua_core_v0.3.0.pk3" on the user's screen at every launch.
  assert.match(missingCoreData("/x", ["forkundera.exe", "zmusic.dll"]), /no fua_core_\*\.pk3 beside \/x/);
  assert.equal(missingCoreData("/x", ["forkundera.exe", "fua_core_v0.3.0.pk3"]), null);
  assert.match(missingCoreData("/x", ["fua_core_.pk3"]), /no fua_core/);
});

test("--cvar reads as name=value pairs, a bare name meaning 1, and nothing when it is absent", () => {
  assert.deepEqual(parseCvarFlag("fua_dg_standalone=0, gl_lights=1,sv_cheats"), { fua_dg_standalone: "0", gl_lights: "1", sv_cheats: "1" });
  assert.equal(parseCvarFlag(undefined), undefined);
  assert.equal(parseCvarFlag(true), undefined);
  assert.deepEqual(parseCvarFlag("a=b=c,"), { a: "b=c" });
  assert.deepEqual(parseCvarFlag("fua_debug_netdrop=151,135,232/4,sv_cheats=1"), { fua_debug_netdrop: "151,135,232/4", sv_cheats: "1" });
  assert.deepEqual(parseCvarFlag("135,a=1"), { 135: "1", a: "1" });
});

test("a spot launches its map with its wads found by name in the store, and names what is missing", () => {
  const dir = tempDir("spotlaunch-");
  const spots = path.join(dir, "spots.json");
  fs.writeFileSync(spots, JSON.stringify({ spots: { s: { map: "WDI04", x: 0, y: 0, z: 0, angle: 0,
    loaded: { iwad: "doom2.wad", pwads: ["Whodunit_Fixed2.pk3 fc8a", "wdi_touchupv9.11.wad 2ccc", "gone.pk3"] } }, bare: { map: "MAP01", view: { width: 900, height: 900, scale: 1, fov: 90 } } } }));
  const r = spotLaunch(spots, "s", "/store", ["whodunit_fixed2.pk3", "WDI_TOUCHUPV9.11.WAD", "other.wad"]);
  assert.equal(r.map, "WDI04");
  assert.deepEqual(r.files, [path.join("/store", "whodunit_fixed2.pk3"), path.join("/store", "WDI_TOUCHUPV9.11.WAD")]);
  assert.deepEqual(r.missing, ["gone.pk3"]);
  assert.equal(r.view, null, "a spot saved before views were recorded");
  assert.deepEqual(spotLaunch(spots, "bare", path.join(dir, "nowhere")), { map: "MAP01", files: [], missing: [], view: { width: 900, height: 900, scale: 1, fov: 90 }, mode: null });
  assert.throws(() => spotLaunch(spots, "nope", "/store", []), /no such spot: nope/);
  fs.rmSync(dir, { recursive: true, force: true });
});

// [rc4l] Every exclusive scenario run meant saving the user's camera, quitting their window and relaunching it there by hand.
test("a parked instance relaunches at its camera with its wads, in the mode it ran", () => {
  const dir = tempDir("park-");
  const park = parkFileFor(path.join(dir, ".play-session"), 7801);
  assert.equal(park, path.join(dir, ".play-session-7801.park"));
  const record = (renderer) => ({ spots: { [PARKED]: { map: "WDI18", x: -656, y: -480, z: 0, angle: 296, pitch: -3.6,
    loaded: { iwad: "doom2.wad", pwads: ["whodunit_fixed2.pk3 fc8a"] }, renderer } } });
  fs.writeFileSync(park, JSON.stringify(record({})));
  const r = parkedLaunch(park, "/store", ["whodunit_fixed2.pk3"]);
  assert.deepEqual([r.map, r.files, r.missing, r.mode], ["WDI18", [path.join("/store", "whodunit_fixed2.pk3")], [], null]);
  assert.deepEqual([r.at.x, r.at.y, r.at.angle, r.at.pitch], [-656, -480, 296, -3.6]);
  fs.writeFileSync(park, JSON.stringify(record({ backend: "vulkan", mode: "opengl" })));
  assert.equal(parkedLaunch(park, "/store", []).mode, "opengl");
  fs.rmSync(dir, { recursive: true, force: true });
});

// [rc4l] `ready --port 7799` read the last launch's token there and waited its whole timeout on a dead one.
test("a launch clears the session files that name its port and leaves another port's alone", () => {
  const dir = tempDir("sessions-");
  const shared = path.join(dir, ".play-session");
  fs.writeFileSync(shared, "PORT=7799\nTOKEN=old\n");
  fs.writeFileSync(sessionFileFor(shared, 7799), "PORT=7799\nTOKEN=old\n");
  fs.writeFileSync(sessionFileFor(shared, 7801), "PORT=7801\nTOKEN=theirs\n");
  assert.deepEqual(clearPortSessions(shared, 7799), [shared, sessionFileFor(shared, 7799)]);
  assert.equal(readSession(sessionFileFor(shared, 7801)).token, "theirs");
  fs.writeFileSync(shared, "PORT=7801\nTOKEN=theirs\n");
  assert.deepEqual(clearPortSessions(shared, 7799), [], "the shared file names another port, and 7799's is gone already");
  assert.equal(readSession(shared).port, 7801);
  fs.rmSync(dir, { recursive: true, force: true });
});

// [rc4l] A `rpc sim.tic` poll started beside `play` killed the launch on a one-client bridge four times in one session, and still must not act before the launch has set the world up.
test("a command waits while a launch on its port checks its world, and not for a dead or finished one", async () => {
  const dir = tempDir("launching-");
  const shared = path.join(dir, ".play-session");
  const file = launchFileFor(shared, 7799);
  const alive = (pid) => pid === 7;
  let during = null;
  const r = await holdingLaunchFile(shared, 7799, async () => { during = launchInProgress(file, alive); return "up"; }, 7);
  assert.equal(r, "up");
  assert.equal(during, true);
  assert.equal(fs.existsSync(file), false, "released once the launch is up");
  await assert.rejects(holdingLaunchFile(shared, 7799, async () => { throw new Error("no playable level"); }, 7), /no playable level/);
  assert.equal(fs.existsSync(file), false, "released when the launch fails too");
  fs.writeFileSync(file, "PORT=7799\nPID=8\n");
  assert.equal(launchInProgress(file, alive), false, "a killed launch's file names a dead process");
  assert.equal(await awaitLaunch(shared, 7799, { isAlive: alive }), false);
  fs.writeFileSync(file, "PORT=7799\nPID=7\n");
  setTimeout(() => fs.rmSync(file, { force: true }), 60);
  assert.equal(await awaitLaunch(shared, 7799, { isAlive: alive, pollMs: 10 }), true);
  fs.writeFileSync(file, "PORT=7799\nPID=7\n");
  assert.equal(await awaitLaunch(shared, 7799, { isAlive: alive, pollMs: 10, timeoutMs: 30 }), true, "bounded by its timeout");
  assert.equal(launchInProgress(path.join(dir, "absent"), alive), false);
  fs.rmSync(dir, { recursive: true, force: true });
});

// [rc4l] A build run beside a running engine failed to link with nothing saying why.
test("a build's errors are read off its log, and a binary held open is named as that", () => {
  const out = "a.cpp(3): error C2065: x\nb.cpp: warning C4996: y\nLINK : fatal error LNK1104: cannot open file 'forkundera.exe'\n";
  assert.deepEqual(buildErrors(out), { errors: ["a.cpp(3): error C2065: x", "LINK : fatal error LNK1104: cannot open file 'forkundera.exe'"], locked: true });
  assert.deepEqual(buildErrors("ok\n"), { errors: [], locked: false });
});

test("a unit test run reports how many passed and which failed, each once", () => {
  const out = "[==========] 3 tests ran.\n[  PASSED  ] 2 tests.\n[  FAILED  ] 1 test, listed below:\n[  FAILED  ] Suite.Case\n[  FAILED  ] Suite.Case (0 ms)\n";
  assert.deepEqual(summarizeGtest(out), { passed: 2, failed: ["Suite.Case"] });
  assert.deepEqual(summarizeGtest("nothing"), { passed: 0, failed: [] });
});

test("a tests build runs every unit test binary it made and sums them", () => {
  const made = (p) => !p.includes("_net");
  assert.deepEqual(testBinaries("R", made).map((p) => p.split(String.fromCharCode(92)).join("/")), ["R/build-tests/Release/zandrox_tests.exe"]);
  assert.equal(testBinaries("R", () => true).length, 2);
  assert.deepEqual(combineGtest([{ passed: 3, failed: [], status: 0 }, { passed: 2, failed: ["A.B"], status: 1 }]), { passed: 5, failed: ["A.B"], status: 1, binaries: 2 });
  assert.deepEqual(combineGtest([{ passed: 1, failed: [], status: 0 }, { passed: 0, failed: [], status: 127 }]).status, 127);
  assert.deepEqual(combineGtest([]), { passed: 0, failed: [], status: 0, binaries: 0 });
});

// [rc4l] play --spot at WDI18's #29 spot died on an occupied spot and left no instance at all.
test("a spot refused as occupied is stood on anyway, and any other refusal still fails", async () => {
  const fake = (refuse) => {
    const calls = [];
    return { calls, rpc: async (method, args) => { calls.push(args); if (refuse(args)) throw new Error(refuse(args)); return {}; } };
  };
  const at = { x: 1, y: 2, z: 3, angle: 90 };
  const ok = fake(() => null);
  await standAt(ok, at, () => {});
  assert.deepEqual(ok.calls, [{ x: 1, y: 2, z: 3, angle: 90, pitch: 0 }]);
  const said = [];
  const busy = fake((a) => (a.force ? null : "that spot is solid or occupied -- pass force:1 to go there anyway"));
  await standAt(busy, at, (m) => said.push(m));
  assert.equal(busy.calls.length, 2);
  assert.equal(busy.calls[1].force, 1);
  assert.equal(said.length, 1);
  const broken = fake(() => "no such map");
  await assert.rejects(standAt(broken, at, () => {}), /no such map/);
  const forced = fake(() => "that spot is solid or occupied");
  await assert.rejects(standAt(forced, { ...at, force: 1 }, () => {}), /occupied/);
  assert.equal(forced.calls.length, 1);
});

// [rc4l] A new *_compute.cpp linked only on the second build, since the glob is read at configure time.
test("the globbed sources' stamp ignores order and path separators, and changes when a file appears", () => {
  const a = sourcesStamp(["features/b/x_compute.cpp", "features\\a\\y_compute.cpp"]);
  assert.equal(a, sourcesStamp(["features/a/y_compute.cpp", "features/b/x_compute.cpp"]));
  assert.notEqual(a, sourcesStamp(["features/a/y_compute.cpp", "features/b/x_compute.cpp", "features/c/z_compute.cpp"]));
});

// [rc4l] play, fps and the sweep's --size each split WxH by hand until they shared this.
test("a --res flag is a width and height, and an absent one leaves both to the launch default", () => {
  assert.deepEqual(resFlag("1280x800"), { width: 1280, height: 800 });
  assert.deepEqual(resFlag(undefined), { width: undefined, height: undefined });
  assert.deepEqual(resFlag(true), { width: undefined, height: undefined });
});

test("a launch runs as players do, on the API its extra arguments name and never on -gl", () => {
  assert.ok(!engineArgs({}, "x.ini").includes("-gl"));
  const vk = engineArgs({ extraArgs: ["-vulkan"] }, "x.ini");
  assert.ok(vk.includes("-vulkan"));
  assert.ok(!engineArgs({ gl: true }, "x.ini").includes("-gl"), "the old flag asks for nothing");
});

// [rc4l] play --spot and --unpark launch again in the mode a report was seen in.
test("a spot's mode is the API it saved, Vulkan for a record from GL (Legacy), and none with no record", () => {
  assert.equal(spotMode(undefined), null);
  assert.equal(spotMode({}), null);
  assert.equal(spotMode({ mode: "webgpu", backend: "vulkan" }), "webgpu");
  assert.equal(spotMode({ mode: "opengl", backend: "vulkan" }), "opengl");
  assert.equal(spotMode({ backend: "vulkan" }), "vulkan");
  assert.equal(spotMode({ backend: "opengl", mode: "beside" }), "vulkan", "GL (Legacy)'s modes are gone");
});

// [rc4l] The staged binary's symbols went stale while its exe moved on, so samples and crashes of it named no function.
// [Doruk-Aksoy] And DXC's two DLLs, without which a staged Direct3D 12 compiles with FXC.
test("the pk3s, the symbols and DXC are staged beside the exe, and nothing else from the build", () => {
  assert.deepEqual(stageCompanions(["forkundera.exe", "forkundera.pdb", "fua_core.pk3", "brightmaps.pk3", "zdoom.ilk", "other.pdb", "dxcompiler.dll", "dxil.dll", "other.dll"]),
    ["forkundera.pdb", "fua_core.pk3", "brightmaps.pk3", "dxcompiler.dll", "dxil.dll"]);
});

// [Doruk-Aksoy] A staged build carries the soundfont and FM banks MIDI plays with and their licences, and not each folder's README.
test("each music data folder stages its own data and texts, and nothing else", () => {
  const [fonts, banks] = MUSIC_DATA;
  assert.deepEqual([fonts.dir, banks.dir], ["soundfonts", "fm_banks"]);
  assert.deepEqual(stageMusicData(["GeneralUser-GS.sf2", "GeneralUser-GS-LICENSE.txt", "README.md", "Other.SF3", "x.wopn"], fonts.data),
    ["GeneralUser-GS.sf2", "GeneralUser-GS-LICENSE.txt", "Other.SF3"]);
  assert.deepEqual(stageMusicData(["xg.wopn", "xg-readme.txt", "GENMIDI.GS.wopl", "README.md", "a.sf2"], banks.data),
    ["xg.wopn", "xg-readme.txt", "GENMIDI.GS.wopl"]);
});

// [rc4l] A process that has not gone yet, which says what it was asked and leaves when told.
function fakeProc() {
  const proc = Object.assign(new EventEmitter(), { exitCode: null, signalCode: null, asked: [] });
  proc.kill = (sig) => { proc.asked.push(sig); };
  return proc;
}

test("how a process ended, once it has, or null while it runs on", async () => {
  assert.deepEqual(await exited({ exitCode: 0, signalCode: null }, 10), { code: 0, signal: null });
  const proc = fakeProc();
  const later = exited(proc, 1000);
  proc.emit("exit", 7, null);
  assert.deepEqual(await later, { code: 7, signal: null });
  assert.equal(await exited(fakeProc(), 10), null);
});

test("a wait for the end that times out lets go of its listener, so polling it never piles them up", async () => {
  const proc = fakeProc();
  for (let i = 0; i < 12; i++) assert.equal(await exited(proc, 1), null);
  assert.equal(proc.listenerCount("exit"), 0);
});

test("a command staying up beside its engine leaves when the engine ends, with its code, 1 for a signal, after stopping its watch", async () => {
  const { exitCodeOnEnd } = await import("../src/launch.mjs");
  let stopped = 0;
  assert.equal(await exitCodeOnEnd({ exitCode: 3, signalCode: null }, () => stopped++), 3);
  assert.equal(stopped, 1);
  const proc = fakeProc();
  const later = exitCodeOnEnd(proc, () => stopped++);
  const early = await Promise.race([later, new Promise((r) => setTimeout(() => r("still up"), 20))]);
  assert.equal(early, "still up");
  proc.emit("exit", 0, null);
  assert.equal(await later, 0);
  assert.equal(stopped, 2);
  const killed = fakeProc();
  const gone = exitCodeOnEnd(killed);
  killed.emit("exit", null, "SIGKILL");
  assert.equal(await gone, 1);
});

test("an instance asked to stop goes cleanly, or is killed when it will not", async () => {
  assert.equal(await stopInstance({ proc: { exitCode: 0 } }), "already-exited");
  const willing = fakeProc();
  willing.kill = (sig) => { willing.asked.push(sig); willing.emit("exit", 0, null); };
  assert.equal(await stopInstance({ proc: willing }, 1000), "clean");
  assert.deepEqual(willing.asked, ["SIGTERM"]);
  const stuck = fakeProc();
  assert.equal(await stopInstance({ proc: stuck }, 10), "forced");
  assert.deepEqual(stuck.asked, ["SIGTERM", "SIGKILL"]);
});

// [Doruk-Aksoy] dbedge's hard kill was a SIGTERM on Linux, which the engine answers with a clean quit that pruned the outbox the case looks for.
test("a stop asked for SIGKILL sends it, to the engine a hidden launch names too", async () => {
  const proc = fakeProc();
  proc.kill = (sig) => { proc.asked.push(sig); proc.emit("exit", null, sig); };
  assert.equal(await stopInstance({ proc }, 1000, { signal: "SIGKILL" }), "clean");
  assert.deepEqual(proc.asked, ["SIGKILL"]);
  const helper = fakeProc(), sent = [];
  await stopInstance({ proc: helper, hidden: true }, 1000, { signal: "SIGKILL", read: () => "hiddenrun: pid 77\n", killPid: (pid, sig) => { sent.push([pid, sig]); helper.emit("exit", 0, null); } });
  assert.deepEqual(sent, [[77, "SIGKILL"]]);
});

// [Doruk-Aksoy] On a slow machine a kill that gave up after 4 s let the next client find its identity key locked and join as a copy.
test("a kill returns once the engine is gone, and throws when it never goes", async () => {
  const slow = fakeProc();
  let ended = false;
  slow.kill = (sig) => { slow.asked.push(sig); setTimeout(() => { ended = true; slow.signalCode = sig; slow.emit("exit", null, sig); }, 30); };
  await killInstance({ proc: slow }, 5000);
  assert.ok(ended);
  assert.deepEqual(slow.asked, ["SIGKILL"]);
  await assert.rejects(killInstance({ proc: fakeProc(), pid: 9 }, 10), /pid 9\) was still there after 0\.01 s/);
  const helper = fakeProc();
  const hidden = { read: () => "hiddenrun: pid 77\n", killPid: () => { helper.exitCode = 0; helper.emit("exit", 0, null); } };
  await killInstance({ proc: helper, hidden: true }, 10, { ...hidden, alive: () => false });
  await assert.rejects(killInstance({ proc: helper, hidden: true }, 10, { ...hidden, alive: () => true }), /pid 77/);
});

// [Doruk-Aksoy] Ending hiddenrun let stop return while Windows still held the engine's files: dbedge read a locked database, netgames found their port bound.
test("a hidden instance is stopped by ending its engine, then waiting for hiddenrun to see it gone", async () => {
  const helper = fakeProc();
  const killed = [];
  const read = () => "hiddenrun: pid 4242 on desktop fuactl-hidden-1\n";
  const how = stopInstance({ proc: helper, hidden: true }, 1000, { read, killPid: (pid) => { killed.push(pid); helper.emit("exit", 0, null); } });
  assert.equal(await how, "clean");
  assert.deepEqual(killed, [4242]);
  assert.deepEqual(helper.asked, [], "hiddenrun itself is left to exit");
  const early = fakeProc();
  assert.equal(await stopInstance({ proc: early, hidden: true }, 10, { read: () => "", killPid: () => assert.fail("no pid to kill") }), "forced");
  assert.deepEqual(early.asked, ["SIGTERM", "SIGKILL"], "before hiddenrun names its engine, hiddenrun is ended as before");
});

// [Doruk-Aksoy] gpusprites timed out between its launch and its try, and its engine ran on for an hour holding the port every later scenario wanted.
test("a run's launches still running when it returns or throws are stopped, and its last line is kept after saying so", async () => {
  const stopped = [];
  const stop = async (inst) => { stopped.push(inst.name); inst.proc.exitCode = 0; };
  const running = (name) => noteLaunch({ name, proc: { exitCode: null, signalCode: null } });
  const out = await stoppingLeftInstances(async () => { running("left"); const done = running("done"); done.proc.exitCode = 0; return { lines: ["FAIL a", "1 failed"], code: 1 }; }, stop);
  assert.deepEqual(stopped, ["left"]);
  assert.deepEqual(out.lines, ["FAIL a", "stopped 1 engine it left running", "1 failed"]);
  stopped.length = 0;
  await assert.rejects(stoppingLeftInstances(async () => { running("thrown"); throw new Error("rpc timeout"); }, stop), /rpc timeout/);
  assert.deepEqual(stopped, ["thrown"]);
  // [Doruk-Aksoy] A run that stops its own leaves its lines alone, and a launch outside any run is nobody's to stop.
  assert.deepEqual(await stoppingLeftInstances(async () => ({ lines: ["ok"], code: 0 }), stop), { lines: ["ok"], code: 0 });
  running("outside");
  assert.deepEqual(stopped, ["thrown"]);
  // [Doruk-Aksoy] One that will not stop is named rather than ending the run.
  const out2 = await stoppingLeftInstances(async () => { running("a"); running("b"); return { lines: ["x"], code: 0 }; }, async (inst) => { if (inst.name === "a") throw new Error("gone"); });
  assert.deepEqual(out2.lines, ["stopped 2 engines it left running", "x"]);
});

// [rc4l] The engine's console reads a backslash as an escape, so every path fuactl hands it goes forward.
test("a path handed to the engine has forward slashes", () => {
  assert.equal(slashed(["C:", "wads", "a.wad"].join(path.sep)), "C:/wads/a.wad");
  assert.equal(slashed("/already/forward"), "/already/forward");
});

test("a demo launch plays the demo instead of loading a map first", () => {
  const args = engineArgs({ playdemo: "C:/f/gtfix.lmp", postMap: ["fua_simtrace 70 t.txt"] }, "x.ini");
  assert.ok(!args.includes("+map"));
  const at = args.indexOf("-playdemo");
  assert.equal(args[at + 1], "C:/f/gtfix.lmp");
  assert.deepEqual(args.slice(-3), ["+fua_simtrace", "70", "t.txt"]);
});

test("a savegame launch loads the save instead of a map, its trace armed after", () => {
  const args = engineArgs({ loadgame: "C:/f/gtmod.zds", postMap: ["fua_simtrace 70 t.txt"] }, "x.ini");
  assert.ok(!args.includes("+map"));
  assert.equal(args[args.indexOf("-loadgame") + 1], "C:/f/gtmod.zds");
  assert.deepEqual(args.slice(-3), ["+fua_simtrace", "70", "t.txt"]);
});

test("a post-map command goes to the engine word by word, quotes dropped", () => {
  assert.deepEqual(commandWords('recordmap "C:/a b/f.lmp" MAP01'), ["recordmap", "C:/a b/f.lmp", "MAP01"]);
  assert.deepEqual(commandWords("god"), ["god"]);
  assert.deepEqual(engineArgs({ postMap: ["give all"] }, "x.ini").slice(-2), ["+give", "all"]);
});

test("a recording launch records the game the engine starts on the map, without loading it first", () => {
  const args = engineArgs({ record: "C:/f/gtfix.lmp", map: "MAP04" }, "x.ini");
  assert.ok(!args.includes("+map"));
  const at = args.indexOf("-record");
  assert.deepEqual(args.slice(at, at + 4), ["-record", "C:/f/gtfix.lmp", "-warp", "4"]);
  assert.equal(warpNumber("map11"), 11);
  assert.throws(() => warpNumber("E1M1"), /MAPxx/);
});

test("FUACTL_ENGINE_ARGS adds its arguments to every launch", () => {
  assert.deepEqual(envEngineArgs({ FUACTL_ENGINE_ARGS: " -nosound  +set foo 1 " }), ["-nosound", "+set", "foo", "1"]);
  assert.deepEqual(envEngineArgs({}), []);
  assert.ok(engineArgs({ env: { FUACTL_ENGINE_ARGS: "-nosound" } }, "x.ini").includes("-nosound"));
});

// [rc4l] Every harness launch bound its game socket to every interface, and Windows Firewall asked about each one; the user could not allow it.
test("a harness launch keeps its game socket on loopback unless it hosts, joins, is played by hand or names its own address", () => {
  assert.deepEqual(loopbackArgs({}), ["-useip", "127.0.0.1"]);
  assert.deepEqual(loopbackArgs({ extraArgs: ["-file", "a.wad"] }), ["-useip", "127.0.0.1"]);
  assert.deepEqual(loopbackArgs({ extraArgs: ["-host", "-port", "10670"] }), []);
  assert.deepEqual(loopbackArgs({ extraArgs: ["-useip", "10.0.0.2"] }), []);
  assert.deepEqual(loopbackArgs({ connect: "127.0.0.1:10670" }), []);
  assert.deepEqual(loopbackArgs({ allowOsInput: true }), []);
  const args = engineArgs({}, "x.ini");
  assert.deepEqual(args.slice(args.indexOf("-useip"), args.indexOf("-useip") + 2), ["-useip", "127.0.0.1"]);
});

// [Doruk-Aksoy] A Zandronum 3.3 client beside a harness one both took UDP 10667, the port every client binds by default, so each launch gets one of its own, kept clear of 10666, 10667 and netplay's 10950.
test("a launch binds its own game port from its bridge port, unless it hosts or names one", () => {
  assert.deepEqual(gamePortArgs({ port: 7799 }), ["-port", "14799"]);
  assert.deepEqual(gamePortArgs({ port: 52000 }), ["-port", "11000"]);
  assert.deepEqual(gamePortArgs({ port: 65535 }), ["-port", "12535"]);
  assert.deepEqual(gamePortArgs({ port: 7799, extraArgs: ["-host", "+sv_hostname", "x"] }), []);
  assert.deepEqual(gamePortArgs({ port: 7799, extraArgs: ["-port", "10700"] }), []);
  assert.deepEqual(gamePortArgs({}), []);
  const args = engineArgs({ port: 7799 }, "x.ini");
  assert.deepEqual(args.slice(args.indexOf("-port"), args.indexOf("-port") + 2), ["-port", "14799"]);
});

test("fatalFromLog reads the fatal error features/fatallog writes, with its indented lines", async () => {
  const { fatalFromLog, FATAL_MARKER } = await import("../src/launch.mjs");
  assert.equal(fatalFromLog("LoadActors: Load actor definitions.\n"), null);
  assert.equal(fatalFromLog(`LoadActors\r\n${FATAL_MARKER}Script error, "a.pk3:decorate.txt" line 2:\r\n  Expected '{'\r\nfua: ENGINE HANG\r\n`),
    "Script error, \"a.pk3:decorate.txt\" line 2:\nExpected '{'");
  assert.equal(fatalFromLog(`${FATAL_MARKER}Could not find map FEET01`), "Could not find map FEET01");
});

test("watchFatal calls back once the log holds a fatal error, and not before", async () => {
  const { watchFatal, FATAL_MARKER } = await import("../src/launch.mjs");
  const dir = tempDir("fuactl-fatal-");
  const log = path.join(dir, "engine.stdio.log");
  const seen = [];
  const stop = watchFatal(log, (f) => seen.push(f), 10);
  await new Promise((r) => setTimeout(r, 40));
  assert.deepEqual(seen, []);
  fs.writeFileSync(log, `${FATAL_MARKER}broken\n`);
  await new Promise((r) => setTimeout(r, 60));
  fs.appendFileSync(log, `${FATAL_MARKER}again\n`);
  await new Promise((r) => setTimeout(r, 40));
  stop();
  assert.deepEqual(seen, ["broken"]);
  fs.rmSync(dir, { recursive: true, force: true });
});


// [Doruk-Aksoy] netstockextras' copy without Linux's binary threw an unheard spawn 'error' that ended the whole suite, where it should fail one launch.
test("started rejects, naming the binary, when the binary is missing", async () => {
  const missing = path.join(os.tmpdir(), "fuactl-no-such-engine", "forkundera");
  await assert.rejects(started(spawn(missing, [], { stdio: "ignore" }), missing), (e) => e.message === `${missing} could not start: ENOENT`);
});

test("started resolves once the process has started", async () => {
  const proc = new EventEmitter();
  const p = started(proc, "x");
  proc.emit("spawn");
  await p;
});

test("started names an error without a code by its message", async () => {
  const proc = new EventEmitter();
  const p = started(proc, "x");
  proc.emit("error", new Error("refused"));
  await assert.rejects(p, /x could not start: refused/);
});

test("a launch drops the OS's input unless it is hands-on or takes a test's posted key messages", () => {
  assert.equal(launchesInputLocked({}), true);
  assert.equal(launchesInputLocked({ allowOsInput: true }), false);
  assert.equal(launchesInputLocked({ windowMessages: true }), false);
});
