import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { uzdoomExe, uzdoomIni, pictureSizeFault, PARITY_SIZE, MATCHED_LIGHTING, MATCHED_FRAMING, MATCHED_FILTERING, matchedCvars, uzdoomCommandLine, logFileIn, runUzdoom, runUzdoomIn, runUzdoomBeside, runUzdoomBesideIn, runBesideUs, newestPng, uzdoomScreenshot, uzdoomEntered, LOG_NAME, UZDOOM_BACKENDS, parityApis, parityUzdoomBackend, ourApiFault, OUR_API_NAMES } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";

test("the UZDoom to run is FUACTL_UZDOOM, else the Release build beside the repository", () => {
  assert.equal(uzdoomExe({ FUACTL_UZDOOM: "X:/u/uzdoom.exe" }), "X:/u/uzdoom.exe");
  assert.match(uzdoomExe({}), /UZDoom-build[\\/]Release[\\/]uzdoom\.exe$/);
});

test("the log is a bare name, since UZDoom writes log-<name>.txt in its working directory and fails on a path", () => {
  const line = uzdoomCommandLine({ exe: "u.exe", iwad: "f.wad", pk3: "p.pk3", map: "MAP02", chain: "wait 35;puke 1;quit", dir: "D", extra: ["+crosshair", 0] });
  assert.match(line, /\+logfile uzdoom \+crosshair 0 \+wait 1;map MAP02;/);
  assert.equal(LOG_NAME, "uzdoom");
  assert.equal(logFileIn("D", () => false), path.join("D", "log-uzdoom.txt"));
  // [Doruk-Aksoy] A release writes the bare name, which is the log only where master's is absent.
  assert.equal(logFileIn("D", (f) => f === path.join("D", "uzdoom")), path.join("D", "uzdoom"));
  assert.equal(logFileIn("D", () => true), path.join("D", "log-uzdoom.txt"));
  assert.match(line, /^"u\.exe" -iwad "f\.wad" -file "p\.pk3" -config "D[\\/]uzdoom\.ini" -nosound -nomusic /);
  assert.doesNotMatch(line, /-nolights/, "UZDoom's stock lights stay on, as ours are");
  assert.match(line, /\+wait 1;map MAP02;wait 35;puke 1;quit$/);
  assert.match(line, / \+i_pauseinbackground 0 \+vid_activeinbackground 1 /);
  assert.match(line, / \+vid_preferbackend 1 /, "Vulkan by default");
  assert.doesNotMatch(uzdoomCommandLine({ exe: "u.exe", map: "MAP01", chain: "quit", dir: "D" }), /-file/);
  // [Doruk-Aksoy] UZDoom ignores -width and -height; vid_setsize sets its client area, which its ini's win_w/win_h (the frame included) do not.
  assert.doesNotMatch(line, /-width|-height/);
  assert.match(line, / \+vid_setsize 1024 640 /);
});

// [Doruk-Aksoy] A PNG's signature and IHDR, all pngSize reads.
function pngHeader(w, h) {
  const b = Buffer.alloc(24);
  Buffer.from([0x89, 0x50, 0x4e, 0x47, 0x0d, 0x0a, 0x1a, 0x0a]).copy(b, 0);
  b.writeUInt32BE(13, 8); b.write("IHDR", 12, "latin1"); b.writeUInt32BE(w, 16); b.writeUInt32BE(h, 20);
  return b;
}

// [Doruk-Aksoy] A fake UZDoom: a folder with an exe and a launcher that logs, and screenshots, only on the run `on`.
function fake(on, png = true, entered = true, size = PARITY_SIZE) {
  const dir = tempDir("uzdoom-test-");
  const exe = path.join(dir, "uzdoom.exe");
  fs.writeFileSync(exe, "");
  const calls = [];
  const run = (cmd, args, opts) => {
    calls.push(opts.env.FUACTL_LAUNCH_CMDLINE);
    const at = args[args.indexOf("-Dir") + 1];
    if (calls.length === on) {
      fs.writeFileSync(logFileIn(at), `${entered ? (/;map (\S+?);/.exec(opts.env.FUACTL_LAUNCH_CMDLINE) || [])[1] + " - Test\n" : ""}parity 1\n`);
      if (png) fs.writeFileSync(path.join(at, "shot.png"), pngHeader(size.width, size.height));
    }
  };
  return { dir, exe, calls, run };
}

test("a run reads the log UZDoom wrote, tries again when it wrote none, and needs a UZDoom", () => {
  const f = fake(2);
  assert.equal(runUzdoom({ exe: f.exe, map: "MAP01", chain: "quit", dir: f.dir, run: f.run }), "MAP01 - Test\nparity 1\n");
  assert.equal(f.calls.length, 2);
  // [Doruk-Aksoy] UZDoom ignores -width and -height, so its ini gives it our window size: it shot 1520x825 against our 1024x640, and a light's reach summed over pixel columns read 22% more.
  assert.equal(fs.readFileSync(path.join(f.dir, "try2", "uzdoom.ini"), "utf8"), uzdoomIni());
  assert.equal(uzdoomIni(), "[GlobalSettings]\nwin_w=1024\nwin_h=640\nvid_fullscreen=false\n");
  assert.match(uzdoomIni({ width: 800, height: 500 }), /win_w=800\nwin_h=500/);
  assert.match(f.calls[1], /-config "[^"]*try2[\\/]uzdoom\.ini"/);
  assert.equal(runUzdoom({ exe: f.exe, map: "MAP01", chain: "quit", dir: path.join(f.dir, "none"), run: () => {}, tries: 1 }), "");
  assert.throws(() => runUzdoom({ exe: path.join(f.dir, "missing.exe"), map: "MAP01", chain: "quit", dir: f.dir }), /no UZDoom at .*FUACTL_UZDOOM/);
});

// [Doruk-Aksoy] A template's UZDoom side loads the scenario's file and its vantage wad, at the scenario's picture size, and reads its pictures from the folder the run that logged used.
test("a run loads each file after the pk3, at the size asked, and says which folder its log came from", () => {
  const line = uzdoomCommandLine({ exe: "u.exe", iwad: "f.wad", pk3: "p.pk3", files: ["a.wad", "b.wad"], map: "MAP01", chain: "quit", dir: "D", size: { width: 1280, height: 720 } });
  assert.match(line, /-file "p\.pk3" -file "a\.wad" -file "b\.wad" -config/);
  assert.match(line, / \+vid_setsize 1280 720 /);
  assert.match(uzdoomCommandLine({ exe: "u.exe", files: ["a.wad"], map: "MAP01", chain: "quit", dir: "D" }), /-iwad "[^"]+" -file "a\.wad" -config/);
  const f = fake(2);
  const got = runUzdoomIn({ exe: f.exe, map: "MAP01", chain: "quit", dir: f.dir, run: f.run, size: { width: 1280, height: 720 } });
  assert.deepEqual(got, { log: "MAP01 - Test\nparity 1\n", dir: path.join(f.dir, "try2") });
  assert.match(fs.readFileSync(path.join(got.dir, "uzdoom.ini"), "utf8"), /win_w=1280\nwin_h=720/);
  assert.deepEqual(runUzdoomIn({ exe: f.exe, map: "MAP01", chain: "quit", dir: path.join(f.dir, "one"), run: () => {}, tries: 1 }), { log: "", dir: path.join(f.dir, "one") });
  runUzdoomIn({ exe: f.exe, map: "MAP01", chain: "quit", dir: path.join(f.dir, "ini"), run: () => {}, tries: 1, ini: "[Extra]\nk=v\n" });
  assert.equal(fs.readFileSync(path.join(f.dir, "ini", "uzdoom.ini"), "utf8"), `${uzdoomIni()}[Extra]\nk=v\n`);
});

// [Doruk-Aksoy] UZDoom runs on the backend asked for, by vid_preferbackend's value, and refuses one it does not have.
test("UZDoom runs on Vulkan or OpenGL as asked", () => {
  assert.deepEqual(UZDOOM_BACKENDS, { gl: 0, vulkan: 1 });
  assert.match(uzdoomCommandLine({ exe: "u.exe", map: "MAP01", chain: "quit", dir: "D", backend: "gl" }), / \+vid_preferbackend 0 /);
  assert.throws(() => uzdoomCommandLine({ exe: "u.exe", map: "MAP01", chain: "quit", dir: "D", backend: "metal" }), /no UZDoom backend metal/);
  const f = fake(1);
  uzdoomScreenshot({ exe: f.exe, map: "MAP01", dir: f.dir, run: f.run, backend: "gl", blank: () => false });
  assert.match(f.calls[0], / \+vid_preferbackend 0 /);
});

// [Doruk-Aksoy] A harness runs ours on both APIs unless told one, and UZDoom on OpenGL unless told Vulkan.
test("a parity harness runs ours on Vulkan and OpenGL against UZDoom's OpenGL by default", () => {
  assert.deepEqual(parityApis([]), ["vulkan", "opengl"]);
  assert.deepEqual(parityApis(["--api", "opengl"]), ["opengl"]);
  assert.deepEqual(parityApis(["--api", "vulkan"]), ["vulkan"]);
  assert.deepEqual(parityApis(["--api", "both"]), ["vulkan", "opengl"]);
  assert.throws(() => parityApis(["--api", "webgpu"]), /--api takes vulkan, opengl or both/);
  assert.equal(parityUzdoomBackend([]), "gl");
  assert.equal(parityUzdoomBackend(["--uzdoom-backend", "vulkan"]), "vulkan");
  assert.equal(parityUzdoomBackend(["--uzdoom-backend", "gl"]), "gl");
  assert.throws(() => parityUzdoomBackend(["--uzdoom-backend", "d3d"]), /--uzdoom-backend takes gl or vulkan/);
});

// [Doruk-Aksoy] A blank picture is an error naming the backend, since a black UZDoom shot would match a black one of ours.
test("a blank UZDoom picture is an error", () => {
  const f = fake(1);
  assert.throws(() => uzdoomScreenshot({ exe: f.exe, map: "MAP01", dir: f.dir, run: f.run, backend: "gl", blank: () => true }), /UZDoom's gl picture of MAP01 is blank/);
});

test("a screenshot is the newest picture the run left, without the crosshair or weapon, or an error with the log's end", () => {
  const f = fake(1);
  const png = uzdoomScreenshot({ exe: f.exe, pk3: "p.pk3", map: "MAP03", dir: f.dir, run: f.run, blank: () => false });
  assert.equal(path.basename(png), "shot.png");
  assert.match(f.calls[0], /\+crosshair 0 \+r_drawplayersprites 0 \+wait 1;map MAP03;wait 70;screenshot;wait 35;quit$/);
  const none = fake(1, false);
  assert.throws(() => uzdoomScreenshot({ exe: none.exe, map: "MAP03", dir: none.dir, run: none.run }), /no screenshot of MAP03[\s\S]*parity 1/);
  assert.equal(newestPng(tempDir("uzdoom-empty-")), null);
});

// [Doruk-Aksoy] A leading +map is a startup warp that leaves UZDoom's OpenGL black, so on every backend the chain loads the map a tic in, and no run takes focus.
test("the chain loads the map a tic in on either backend, and no run takes focus", () => {
  for (const backend of Object.keys(UZDOOM_BACKENDS)) {
    const line = uzdoomCommandLine({ exe: "u.exe", map: "MAP04", chain: "wait 70;screenshot;quit", dir: "D", backend });
    assert.match(line, / \+wait 1;map MAP04;wait 70;screenshot;quit$/);
    assert.doesNotMatch(line, /\+map/);
  }
  const dir = tempDir("uzquiet-");
  let args = null;
  runUzdoom({ exe: process.execPath, dir, chain: "quit", backend: "gl", tries: 1, run: (cmd, a) => { args = a; return { status: 0 }; } });
  assert.deepEqual(args.slice(-6), ["-Exe", process.execPath, "-Dir", dir, "-TimeoutMs", "60000"]);
});

// [Kaori-Chani] A box whose execution policy restricts scripts would refuse the launcher.
test("runUzdoomIn runs its launcher past the execution policy", () => {
  const dir = tempDir("uzpolicy-");
  let cmd = null, args = null;
  const run = (c, a) => { cmd = c; args = a; return { status: 0 }; };
  runUzdoomIn({ exe: process.execPath, dir, chain: "quit", tries: 1, run });
  assert.equal(cmd, "powershell");
  assert.deepEqual(args.slice(0, 4), ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File"]);
  assert.equal(path.basename(args[4]), "uzdoom-launch.ps1");
});

// [Doruk-Aksoy] A title screen is not blank, so a run must log entering its map before its picture counts.
test("a picture counts only when UZDoom logged entering its map", () => {
  assert.equal(uzdoomEntered("Init complete.\nMAP21 - Unnamed\n", "MAP21"), true);
  assert.equal(uzdoomEntered("map21 - x", "MAP21"), true);
  assert.equal(uzdoomEntered("Can't find map MAP01;wait\nCaptured Screenshot.png\n", "MAP01"), false);
  assert.equal(uzdoomEntered("MAP210 - other\n", "MAP21"), false);
  const f = fake(1, true, false);
  assert.throws(() => uzdoomScreenshot({ exe: f.exe, map: "MAP05", dir: f.dir, run: f.run, blank: () => false }), /UZDoom never entered MAP05/);
});

// [Doruk-Aksoy] A build without the OpenGL device runs Vulkan on -opengl, so a harness must refuse its picture rather than call it OpenGL's.
test("our launch counts only on the API it asked for", () => {
  assert.deepEqual(OUR_API_NAMES, { vulkan: "Vulkan", webgpu: "WebGPU", opengl: "OpenGL", d3d12: "Direct3D 12", d3d11: "Direct3D 11" });
  assert.equal(ourApiFault("d3d12", "renderer=vulkan\nbackend_api=Direct3D 12\n"), null);
  assert.match(ourApiFault("d3d11", "renderer=vulkan\nbackend_api=Direct3D 12\n"), /asked for d3d11 and runs Direct3D 12/);
  assert.equal(ourApiFault("opengl", "renderer=vulkan backend_api=OpenGL"), null);
  assert.equal(ourApiFault("vulkan", "renderer=vulkan backend_api=Vulkan"), null);
  assert.match(ourApiFault("opengl", "renderer=vulkan backend_api=Vulkan"), /asked for opengl and runs Vulkan; does this build have the opengl device/);
  assert.match(ourApiFault("vulkan", "renderer=opengl"), /runs opengl/);
  assert.match(ourApiFault("vulkan", ""), /runs no renderer/);
});

// [Doruk-Aksoy] Both engines default to these now, and a parity run still pins them so a player's saved settings never reach it.
test("a parity shot keeps its crosshair and weapon off, then pins the caller's cvars on each engine", async () => {
  const { uzdoomExtra, oursCvarList } = await import("../uzdoom/shots.mjs");
  // [Doruk-Aksoy] Both engines are pinned to UZDoom's own light and fog modes unless a harness asks for others.
  assert.deepEqual(MATCHED_LIGHTING, { ours: { r_lightmode: 8, r_fogmode: 2 }, uzdoom: { gl_lightmode: 1, gl_fogmode: 2 } });
  // [Doruk-Aksoy] And framed alike: UZDoom drew its full status bar over a shorter view while ours drew the fullscreen HUD.
  assert.deepEqual(MATCHED_FRAMING, { screenblocks: 12, show_messages: 0 });
  // [Doruk-Aksoy] And filtered alike: our unfiltered floor against UZDoom's mode 6 read as 5% more light in lightparity.
  assert.deepEqual(MATCHED_FILTERING, { ours: { r_texture_filter: 0, r_texture_filter_anisotropic: 1 }, uzdoom: { gl_texture_filter: 0, gl_texture_filter_anisotropic: 1 } });
  assert.deepEqual(matchedCvars("ours"), { screenblocks: 12, show_messages: 0, r_lightmode: 8, r_fogmode: 2, r_texture_filter: 0, r_texture_filter_anisotropic: 1 });
  assert.deepEqual(matchedCvars("uzdoom", { lighting: false }), { screenblocks: 12, show_messages: 0, gl_texture_filter: 0, gl_texture_filter_anisotropic: 1 });
  assert.throws(() => matchedCvars("gzdoom"), /no parity side gzdoom/);
  assert.deepEqual(uzdoomExtra(),["+crosshair", 0, "+r_drawplayersprites", 0]);
  assert.deepEqual(uzdoomExtra({ gl_lightmode: 1 }), ["+crosshair", 0, "+r_drawplayersprites", 0, "+gl_lightmode", 1]);
  assert.equal(oursCvarList(), "crosshair=0,r_drawplayersprites=0,fua_render_in_background=1");
  assert.equal(oursCvarList({ r_lightmode: 8 }), "crosshair=0,r_drawplayersprites=0,fua_render_in_background=1,r_lightmode=8");
});

// [Doruk-Aksoy] Each light mode is compared at the same number in both engines, switched live in one launch of each.
test("UZDoom is put in each shared light mode from its console, and its run screenshots every mode on every map in order", async () => {
  const { uzdoomModeCommands, uzdoomChain, SHARED_MODES, UZDOOM_ONLY_MODES, SETTLE_TICS, FOG_MODES, settingsOf, settingName } = await import("../uzdoom/sectorlightparity.mjs");
  assert.deepEqual(SHARED_MODES, [0, 1, 2, 3, 4, 8]);
  assert.deepEqual(UZDOOM_ONLY_MODES, [5, 16]);
  assert.deepEqual(uzdoomModeCommands(3), ["gl_maplightmode 3"]);
  assert.deepEqual(uzdoomModeCommands(8), ["resetcvar gl_maplightmode", "gl_lightmode 1"]);
  assert.deepEqual(uzdoomModeCommands(16), ["resetcvar gl_maplightmode", "gl_lightmode 2"]);
  assert.throws(() => uzdoomModeCommands(5), /no light mode 5/);
  assert.deepEqual(FOG_MODES, [1, 2]);
  const settings = settingsOf([0, 8], [2]);
  assert.deepEqual(settings, [{ fog: 2, mode: 0 }, { fog: 2, mode: 8 }]);
  assert.deepEqual(settingsOf([3], [1, 2]).map(settingName), ["fog 1 mode 3", "fog 2 mode 3"]);
  assert.equal(uzdoomChain(["MAP01", "MAP02"], settings, { settle: 70 }),
    `wait 70;gl_fogmode 2;gl_maplightmode 0;wait ${SETTLE_TICS};screenshot;gl_fogmode 2;resetcvar gl_maplightmode;gl_lightmode 1;wait ${SETTLE_TICS};screenshot;`
    + `map MAP02;wait 70;gl_fogmode 2;gl_maplightmode 0;wait ${SETTLE_TICS};screenshot;gl_fogmode 2;resetcvar gl_maplightmode;gl_lightmode 1;wait ${SETTLE_TICS};screenshot;wait 35;quit`);
});

test("a frame's regions read their mean brightness, and readings agree within the tolerance or a share of UZDoom's", async () => {
  const { readRegions, judgeReadings, REGIONS, TOLERANCE } = await import("../uzdoom/sectorlightparity.mjs");
  const data = Buffer.alloc(10 * 10 * 3);
  for (let y = 5; y < 10; y++) for (let x = 0; x < 10; x++) data.fill(90, (y * 10 + x) * 3, (y * 10 + x) * 3 + 3);
  assert.deepEqual(readRegions({ w: 10, h: 10, channels: 3, colorType: 2, data }, { top: [0, 1, 0, 0.5], bottom: [0, 1, 0.5, 1], none: [0, 1, 0.5, 0.5] }), { top: 0, bottom: 90, none: NaN });
  const same = Object.fromEntries(Object.keys(REGIONS).map((r) => [r, 100]));
  assert.deepEqual(judgeReadings(same, { ...same, wall: 100 + TOLERANCE + 5 }), []);
  assert.deepEqual(judgeReadings(same, { ...same, wall: 115, near: 0 }), ["wall 115 against UZDoom's 100", "near 0 against UZDoom's 100"]);
  assert.deepEqual(judgeReadings({ ...same, far: 4 }, { ...same, far: 0 }), []);
  assert.deepEqual(judgeReadings({ ...same, far: 9 }, { ...same, far: 16 }), ["far 16 against UZDoom's 9"]);
});

// [Doruk-Aksoy] UZDoom shot 1520x825 against our 1024x640 for every parity harness until the size was checked, so a picture of any other size fails.
test("a parity picture of any size but PARITY_SIZE fails, saying whose and what size", () => {
  assert.deepEqual(PARITY_SIZE, { width: 1024, height: 640 });
  assert.equal(pictureSizeFault("a.png", "UZDoom's", PARITY_SIZE, () => ({ width: 1024, height: 640 })), null);
  assert.equal(pictureSizeFault("a.png", "UZDoom's", PARITY_SIZE, () => ({ width: 1520, height: 825 })), "UZDoom's picture is 1520x825, not 1024x640 (a.png)");
  assert.equal(pictureSizeFault("a.png", "our vulkan", PARITY_SIZE, () => null), "our vulkan picture a.png is no PNG");
  const wide = fake(1, true, true, { width: 1520, height: 825 });
  assert.throws(() => uzdoomScreenshot({ exe: wide.exe, map: "MAP01", dir: wide.dir, run: wide.run, tries: 1, blank: () => false }), /UZDoom's picture is 1520x825, not 1024x640/);
});

// [Doruk-Aksoy] objparity was judged by eye, and a run whose first argument was a flag took no pictures and still exited 0.
test("objparity holds our picture to UZDoom's by its mean and worst block", async () => {
  const { judgeObjPictures, MAX_MEAN, MAX_BLOCK } = await import("../uzdoom/objparity.mjs");
  const img = (fill) => { const data = Buffer.alloc(64 * 64 * 3, 100); fill(data); return { w: 64, h: 64, channels: 3, colorType: 2, data }; };
  const same = img(() => {});
  assert.deepEqual(judgeObjPictures(same, img(() => {})), []);
  // [Doruk-Aksoy] One 16x16 block 60 brighter: a model out of place, which the mean of the whole frame would hide.
  const moved = img((d) => { for (let y = 0; y < 16; y++) for (let x = 0; x < 16; x++) d.fill(160, (y * 64 + x) * 3, (y * 64 + x) * 3 + 3); });
  assert.deepEqual(judgeObjPictures(same, moved), [`it differs from UZDoom's by 3.75 on average, past ${MAX_MEAN}`, `a block differs by 60.00, past ${MAX_BLOCK}`]);
  const dim = img((d) => d.fill(98));
  assert.deepEqual(judgeObjPictures(same, dim), [`it differs from UZDoom's by 2.00 on average, past ${MAX_MEAN}`]);
});

// [Doruk-Aksoy] A scenario's UZDoom runs with the suite's process free, so the scenarios beside it go on.
test("UZDoom run beside others lets this process go on, tries again as the held run does, and gives the same log", async () => {
  const f = fake(2);
  let ticks = 0;
  const beat = setInterval(() => ticks++, 5);
  const run = async (...a) => { await new Promise((r) => setTimeout(r, 60)); f.run(...a); };
  const got = await runUzdoomBesideIn({ exe: f.exe, map: "MAP01", chain: "quit", dir: f.dir, run });
  clearInterval(beat);
  assert.deepEqual(got, { log: "MAP01 - Test\nparity 1\n", dir: path.join(f.dir, "try2") });
  assert.ok(ticks >= 5, `${ticks} beats while UZDoom ran`);
  assert.equal(await runUzdoomBeside({ exe: f.exe, map: "MAP01", chain: "quit", dir: path.join(f.dir, "none"), run: async () => {}, tries: 1 }), "");
  await assert.rejects(runUzdoomBeside({ exe: path.join(f.dir, "missing.exe"), chain: "quit", dir: f.dir }), /no UZDoom at/);
});

test("a program run beside us settles when it ends and when it cannot start", async () => {
  const dir = tempDir("uzbeside-"), out = path.join(dir, "ran");
  await runBesideUs(process.execPath, ["-e", `require("fs").writeFileSync(${JSON.stringify(out)}, "1")`], {});
  assert.ok(fs.existsSync(out));
  assert.equal((await runBesideUs(path.join(dir, "missing.exe"), [], {})).code, "ENOENT");
});
