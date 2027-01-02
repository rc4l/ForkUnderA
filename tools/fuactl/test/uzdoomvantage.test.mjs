import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { ComputeUzdoomCvarName, ComputeUzdoomCvars, ComputeUzdoomCommands, ComputeVantageCase, ComputeVantageZscript, ComputeVantageChain, ComputeVantageTics,
  ComputeUzdoomFrameKey, ComputeVantageShotName, ComputeVantageTicsEven, uzdoomVantageFrames, VANTAGE_EVENT, VANTAGE_MAPINFO, VANTAGE_CVARINFO, HOLD_TICS, SETTLE_TICS, PINNED_SETTLE_TICS, DEFAULT_BACKEND,
  OURS_BESIDE_UZDOOM, UZDOOM_BASE, ComputeUzdoomSettings, ComputeUzdoomCvarPlacement } from "../src/uzdoomvantage.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import { readWad } from "../src/udmf.mjs";
import { tempDir } from "../src/tempdir.mjs";

test("our settings go under UZDoom's names, r_lightmode as gl_maplightmode, and ours alone are dropped", () => {
  assert.equal(ComputeUzdoomCvarName("r_texture_filter"), "gl_texture_filter");
  assert.equal(ComputeUzdoomCvarName("r_mirror_envmap"), "gl_mirror_envmap");
  assert.equal(ComputeUzdoomCvarName("r_lightmode"), "gl_maplightmode");
  assert.equal(ComputeUzdoomCvarName("r_lights"), "r_dynlights", "UZDoom's gl_lights does nothing");
  assert.equal(ComputeUzdoomCvarName("r_drawplayersprites"), "r_drawplayersprites", "a name UZDoom shares is kept");
  assert.equal(ComputeUzdoomCvarName("crosshair"), "crosshair");
  assert.equal(ComputeUzdoomCvarName("fua_debug_frameclock"), null);
  assert.equal(ComputeUzdoomCvarName("FUA_X"), null);
  assert.deepEqual(ComputeUzdoomCvars({ r_fuzztype: 2, fua_x: 1, screenblocks: 10 }), { gl_fuzztype: 2, screenblocks: 10 });
  assert.deepEqual(ComputeUzdoomCvars(), {});
});

// [Doruk-Aksoy] Ours picks scaler and factor in one number, UZDoom in two.
test("r_texture_hqresize splits into UZDoom's mode and factor, as a cvar and as a command", () => {
  const each = [0, 1, 2, 3, 4, 5, 6, 7, 8, 9].map((n) => ComputeUzdoomSettings("r_texture_hqresize", n).map((s) => s[1]));
  assert.deepEqual(each, [[0, 1], [1, 2], [1, 3], [1, 4], [2, 2], [2, 3], [2, 4], [3, 2], [3, 3], [3, 4]]);
  assert.deepEqual(ComputeUzdoomSettings("r_texture_hqresize", 12), [["gl_texture_hqresizemode", 0], ["gl_texture_hqresizemult", 1]], "out of range is off, as ours clamps it");
  assert.deepEqual(ComputeUzdoomCvars({ r_texture_hqresize: 4 }), { gl_texture_hqresizemode: 2, gl_texture_hqresizemult: 2 });
  assert.deepEqual(ComputeUzdoomCommands(["r_texture_hqresize 5", "r_texture_hqresize"]), ["gl_texture_hqresizemode 2", "gl_texture_hqresizemult 3", "r_texture_hqresize"]);
  assert.deepEqual(ComputeUzdoomSettings("fua_x", 1), []);
});

// [Doruk-Aksoy] damagetint turns god mode off on our launch, which starts with it on; the same line would turn UZDoom's on.
test("our console lines go under UZDoom's names, without god or a line of ours alone", () => {
  assert.deepEqual(ComputeUzdoomCommands(["god", " r_mirror_envmap 0 ", "fua_dg_rtmirrors 1", "puke 2", "screenblocks 10"]),
    ["gl_mirror_envmap 0", "puke 2", "screenblocks 10"]);
  assert.deepEqual(ComputeUzdoomCommands(), []);
});

test("a vantage's case stands the player where player.setpos would, its height and facing only when named", () => {
  assert.equal(ComputeVantageCase({ x: 1, y: -2.5, z: 16, angle: 90, pitch: 10 }, 3), "\t\tcase 3: Stand(mo, 1.0000, -2.5000, 16.0000, true, 90.0000, true, 10.0000); break;");
  assert.equal(ComputeVantageCase({ x: 0, y: 0, yaw: 45 }, 0), "\t\tcase 0: Stand(mo, 0.0000, 0.0000, 0, false, 45.0000, true, 0.0000); break;");
  assert.equal(ComputeVantageCase({ x: 0, y: 0 }, 1), "\t\tcase 1: Stand(mo, 0.0000, 0.0000, 0, false, 0, false, 0.0000); break;");
});

test("the handler reads fua_at each tic, stands the player once per new index and logs the map tic", () => {
  const z = ComputeVantageZscript([{ name: "a", at: { x: 1, y: 2 } }, { name: "b", at: { x: 3, y: 4, angle: 180 } }]);
  assert.match(z, /^version "4\.10"/);
  assert.match(z, new RegExp(`override void WorldTick\\(\\)[\\s\\S]*CVar\\.FindCVar\\("${VANTAGE_EVENT}"\\)`));
  assert.match(z, /override void OnRegister\(\) \{ seen = -1; \}/);
  assert.match(z, /if \(i == seen\) return;\n\t\tseen = i;/);
  assert.match(z, /if \(i < 0 \|\| mo == null\) return;/);
  assert.match(z, /case 0: Stand\(mo, 1\.0000, 2\.0000/);
  assert.match(z, /case 1: Stand\(mo, 3\.0000, 4\.0000, 0, false, 180\.0000, true/);
  assert.match(z, /Console\.Printf\("fua_at %d %d", i, level\.maptime\)/);
  assert.match(z, /mo\.ClearInterpolation\(\);/);
  assert.match(z, /mo\.PlayIdle\(\);/);
  assert.match(VANTAGE_MAPINFO, /AddEventHandlers = "FuaVantage"/);
  assert.equal(VANTAGE_CVARINFO, "nosave int fua_at = -1;\n");
});

test("a run settles, runs the side's commands, then stands, holds and pictures each vantage before it quits", () => {
  const vantages = [{ name: "a" }, { name: "b" }];
  assert.equal(ComputeVantageChain(vantages),
    `wait ${SETTLE_TICS};fua_at 0;wait ${HOLD_TICS};wait 1;screenshot fua_v0;wait 2;fua_at 1;wait ${HOLD_TICS};wait 1;screenshot fua_v1;wait 2;wait 35;quit`);
  assert.equal(ComputeVantageChain([vantages[0]], { settleTics: PINNED_SETTLE_TICS, holdTics: 5, commands: ["puke 2"], atVantage: ["x 1"] }),
    `wait ${PINNED_SETTLE_TICS};puke 2;fua_at 0;wait 5;x 1;wait 1;screenshot fua_v0;wait 2;wait 35;quit`);
  assert.equal(ComputeVantageShotName(4), "fua_v4");
});

test("the tic UZDoom stood at each vantage is read from its log", () => {
  assert.deepEqual(ComputeVantageTics("MAP01 - x\nfua_at 0 85\nnoise fua_at 9 9\nfua_at 1 103\r\n"), { 0: 85, 1: 103 });
  assert.deepEqual(ComputeVantageTics(""), {});
});

test("frames are keyed by everything that makes them", () => {
  const base = { exeStamp: "u|1|2", fileBytes: Buffer.from("PWAD"), map: "MAP01", vantages: [{ name: "a", at: { x: 1 } }], side: { name: "uz" }, size: [4, 4], chain: "c" };
  const key = ComputeUzdoomFrameKey(base);
  assert.match(key, /^[0-9a-f]{40}$/);
  assert.equal(ComputeUzdoomFrameKey({ ...base, vantages: [{ name: "renamed", at: { x: 1 } }] }), key, "a vantage's name alone changes no picture");
  for (const change of [{ exeStamp: "u|1|3" }, { fileBytes: Buffer.from("IWAD") }, { map: "MAP02" }, { vantages: [{ name: "a", at: { x: 2 } }] },
    { side: { name: "uz", cvars: { a: 1 } } }, { size: [8, 4] }, { chain: "d" }, { script: "class X {}" }, { cvarinfo: "server int fua_at = -1;\n" }, { base: { cl_capfps: 0 } }]) assert.notEqual(ComputeUzdoomFrameKey({ ...base, ...change }), key);
});

test("our launch beside UZDoom takes the parity pins without a crosshair, and UZDoom hides its crosshair and weapon", () => {
  assert.equal(OURS_BESIDE_UZDOOM.crosshair, 0);
  assert.equal(OURS_BESIDE_UZDOOM.r_lightmode, 8);
  assert.deepEqual([UZDOOM_BASE.crosshair, UZDOOM_BASE.r_drawplayersprites, UZDOOM_BASE.cl_capfps, UZDOOM_BASE.gl_lightmode], [0, 0, 1, 1]);
  assert.equal(DEFAULT_BACKEND, "gl");
});

// [Doruk-Aksoy] A fake UZDoom run: it writes the log and each vantage's picture into its folder, as `shots` says.
function fakeRun({ size = [4, 4], value = 90, entered = true, shots = null, logTics = true, tics = null } = {}) {
  const calls = [];
  const run = (opts) => {
    calls.push(opts);
    fs.mkdirSync(opts.dir, { recursive: true });
    const count = (opts.chain.match(/screenshot /g) || []).length;
    const lines = [entered ? `${opts.map} - Test` : "nothing"];
    for (let i = 0; i < count; i++) {
      if (logTics) lines.push(`fua_at ${i} ${tics ? tics[i] : 80 + i}`);
      if (!shots || shots.includes(i)) fs.writeFileSync(path.join(opts.dir, `fua_v${i}.png`), encodePNG(size[0], size[1], Buffer.alloc(size[0] * size[1] * 3, value)));
    }
    return { log: lines.join("\n") + "\n", dir: opts.dir };
  };
  return { run, calls };
}

function setup() {
  const dir = tempDir("fua-vantage-test-");
  const exe = path.join(dir, "uzdoom.exe");
  fs.writeFileSync(exe, "exe");
  const filePath = path.join(dir, "s.wad");
  fs.writeFileSync(filePath, "PWAD");
  return { dir, exe, filePath, cacheRoot: path.join(dir, "cache") };
}

const VANTAGES = [{ name: "a", at: { x: 1, y: 2 } }, { name: "b", at: { x: 3, y: 4 } }];

test("UZDoom's pictures are taken once and kept until something that makes them changes", async () => {
  const s = setup();
  try {
    const f = fakeRun();
    const opts = { name: "t", filePath: s.filePath, iwad: "f.wad", map: "MAP01", vantages: VANTAGES, side: { name: "uz", cvars: { gl_x: 1 }, pinned: true }, size: [4, 4], exe: s.exe, cacheRoot: s.cacheRoot, run: f.run };
    const got = await uzdoomVantageFrames(opts);
    assert.deepEqual(got.tics, { a: 80, b: 81 });
    assert.deepEqual(Object.keys(got.files), ["a", "b"]);
    assert.ok(fs.existsSync(got.files.a) && got.files.a.startsWith(path.join(s.cacheRoot, "t-MAP01-uz")));
    const call = f.calls[0];
    assert.deepEqual(call.files[0], s.filePath);
    assert.match(call.files[1], /fua-vantage\.wad$/);
    const lumps = readWad(fs.readFileSync(call.files[1]));
    assert.deepEqual(lumps.map((l) => l.name), ["MAPINFO", "CVARINFO", "ZSCRIPT"]);
    assert.equal(lumps[1].data.toString("latin1"), VANTAGE_CVARINFO);
    assert.equal(call.backend, DEFAULT_BACKEND);
    assert.deepEqual(call.size, { width: 4, height: 4 });
    assert.match(call.chain, new RegExp(`^wait ${PINNED_SETTLE_TICS};`));
    assert.deepEqual(call.extra.slice(-2), ["+gl_x", 1], "the side's cvars over UZDoom's base");
    assert.deepEqual(await uzdoomVantageFrames(opts), got);
    assert.equal(f.calls.length, 1, "unchanged, so UZDoom is not run again");
    await uzdoomVantageFrames({ ...opts, side: { name: "uz", backend: "vulkan" } });
    assert.equal(f.calls.length, 2);
    assert.equal(f.calls[1].backend, "vulkan");
    assert.match(f.calls[1].chain, new RegExp(`^wait ${SETTLE_TICS};`));
    assert.equal((await uzdoomVantageFrames({ ...opts, side: {}, run: fakeRun({ logTics: false }).run })).tics.a, null, "a tic UZDoom never logged is null");
  } finally { fs.rmSync(s.dir, { recursive: true, force: true }); }
});

test("UZDoom's pictures fail loudly: no UZDoom, never in the map, a picture missing, the wrong size, or all blank", async () => {
  const s = setup();
  try {
    const opts = { name: "t", filePath: s.filePath, map: "MAP01", vantages: VANTAGES, size: [4, 4], exe: s.exe, cacheRoot: s.cacheRoot };
    await assert.rejects(() => uzdoomVantageFrames({ ...opts, exe: path.join(s.dir, "none.exe"), run: fakeRun().run }), /no UZDoom at .*FUACTL_UZDOOM/);
    await assert.rejects(() => uzdoomVantageFrames({ ...opts, run: fakeRun({ entered: false }).run }), /UZDoom never entered MAP01/);
    await assert.rejects(() => uzdoomVantageFrames({ ...opts, run: fakeRun({ shots: [0] }).run }), /UZDoom gave no picture at b on MAP01/);
    await assert.rejects(() => uzdoomVantageFrames({ ...opts, run: fakeRun({ size: [8, 4] }).run }), /UZDoom's picture at a is 8x4, not 4x4/);
    await assert.rejects(() => uzdoomVantageFrames({ ...opts, run: fakeRun({ value: 0 }).run }), /UZDoom's gl pictures of MAP01 are all blank/);
    assert.ok(!fs.existsSync(path.join(s.cacheRoot, "t-MAP01-uz", "frames.json")), "a failed run keeps no record");
  } finally { fs.rmSync(s.dir, { recursive: true, force: true }); }
});

test("a negative setting goes to UZDoom's console once the map is up, since its command line reads -1 as a switch", () => {
  assert.deepEqual(ComputeUzdoomCvarPlacement({ cl_capfps: 1, colorset: -1, gl_spriteclip: "1", name: "-x" }),
    { args: ["+cl_capfps", 1, "+gl_spriteclip", "1"], lines: ["colorset -1", "name -x"] });
  assert.deepEqual(ComputeUzdoomCvarPlacement({}), { args: [], lines: [] });
});

test("vantage tics are even only when every gap is the first's, as lighttable's slipped log was not", () => {
  const slipped = { 0: 349, 1: 367, 2: 385, 3: 403, 4: 423, 5: 439 };
  assert.equal(ComputeVantageTicsEven(slipped, 6), false);
  assert.equal(ComputeVantageTicsEven({ 0: 348, 1: 366, 2: 384, 3: 402 }, 4), true);
  assert.equal(ComputeVantageTicsEven({ 0: 10, 1: 50 }, 2), true, "two vantages have one gap");
  assert.equal(ComputeVantageTicsEven({ 0: 10, 2: 46 }, 3), false, "a vantage it never logged");
});

test("a pinned side whose logged tics slipped fails and keeps nothing, while an unpinned one keeps its pictures", async () => {
  const s = setup();
  try {
    const three = [...VANTAGES, { name: "c", at: { x: 5, y: 6 } }];
    const opts = { name: "t", filePath: s.filePath, map: "MAP01", vantages: three, size: [4, 4], exe: s.exe, cacheRoot: s.cacheRoot };
    const uneven = fakeRun({ tics: [80, 98, 118] }).run;
    await assert.rejects(() => uzdoomVantageFrames({ ...opts, side: { name: "uz", pinned: true }, run: uneven }), /UZDoom's vantage tics on MAP01 are uneven \(80, 98, 118\)/);
    assert.ok(!fs.existsSync(path.join(s.cacheRoot, "t-MAP01-uz", "frames.json")));
    assert.deepEqual((await uzdoomVantageFrames({ ...opts, side: { name: "uz" }, run: uneven })).tics, { a: 80, b: 98, c: 118 });
  } finally { fs.rmSync(s.dir, { recursive: true, force: true }); }
});
