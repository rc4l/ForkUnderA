import { test } from "node:test";
import assert from "node:assert/strict";
import { directRunArgs, directRunPick, level3Configs, compareCounter, compareEachLaunch, compareNetplay, compareOfflineAndOnline, withConfigCvars, compareOverTime, compareQuit, compareTemplate, compareSequence, compareSoak, judge, judgeCounter, holdWaitMs, judgeQuit, judgeSoak, judgeWindowPoint, judgeNoteBeside, scenarioOutcome, isMain, sideCommands, vantageCommands, boxWithin, runScenarioIfMain, scenarioOptions, scenarioRun, platformSkip, templateScenarioFiles, probeChoices, withSideCvars, withEverySideCvars, matrixSets, matrixAdjust, failedGamesAdjust, portAdjust, launchRenderer, sideAdjust, webgpuOptions, openglOptions, apiOptions, noUzdoomAdjust, judgedAgainstUzdoom, scenarioApiPasses, launchBackendApi, writeTemplateFile, writeFileOnce, readScenarioTimes, writeScenarioTimes, FILL_CHECK, WEBGPU_CEILING, OPENGL_CEILING, UZDOOM_VS_OURS, ComputeMatchedSides, ComputeUzdoomSide, uzdoomVsOurs, grab, TWIN_FRAME_CLOCK, sideApi, sideApiArgs, assertLaunchMode, firstConfigs, quickAdjust, pickAdjust, pickMissing, workerPort, WORKER_PORT_SPAN, suiteJobs, DEFAULT_SUITE_JOBS, runPool, scenarioBeside, compareHosted, ComputeOursPinnedTics } from "../src/template.mjs";
import { pathToFileURL, fileURLToPath } from "node:url";
import { OURS_BESIDE_UZDOOM, HOLD_TICS, PINNED_SETTLE_TICS } from "../src/uzdoomvantage.mjs";
import { encodePNG } from "../src/pngcore.mjs";
import crypto from "node:crypto";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { tempDir } from "../src/tempdir.mjs";

// [rc4l] A decoded-frame stand-in: w x h, every pixel the same RGB.
function flat(w, h, rgb) {
  const data = Buffer.alloc(w * h * 3);
  for (let i = 0; i < w * h; i++) data.set(rgb, i * 3);
  return { w, h, channels: 3, colorType: 2, data };
}

const BOXES = { sky: { box: [0, 0, 1, 0.5], ceiling: 6 } };

// [rc4l] #33's white sprite lasted one frame, so its template reads the engine's count rather than a picture.
test("a counter passes at or under its ceiling, and fails over it or when the engine never printed it", () => {
  const counter = { label: "slots past the fill", pattern: "(\\d+) since load", ceiling: 0 };
  assert.deepEqual(judgeCounter("MAP01", "dyn slots: 2 past the fill (0 since load)", counter),
    { line: "PASS MAP01 slots past the fill: 0 (ceiling 0)", failed: 0 });
  assert.deepEqual(judgeCounter("MAP01", "dyn slots: 2 past the fill (14 since load)", counter),
    { line: "FAIL MAP01 slots past the fill: 14 (ceiling 0)", failed: 1 });
  assert.deepEqual(judgeCounter("MAP01", "Unknown command", counter),
    { line: "FAIL MAP01: no slots past the fill in the engine's answer", failed: 1 });
});

test("a failing counter says what its value means when it can, and a passing one does not", () => {
  const counter = { label: "checks", pattern: "is (\\d+)", ceiling: 1, floor: 1, explain: (map, v) => [`${map} bits ${v.toString(2)}`, "second"] };
  assert.deepEqual(judgeCounter("MAP02", "is 5", counter), { line: "FAIL MAP02 checks: 5 (ceiling 1): MAP02 bits 101; second", failed: 1 });
  assert.deepEqual(judgeCounter("MAP02", "is 1", counter), { line: "PASS MAP02 checks: 1 (ceiling 1)", failed: 0 });
});

test("a counter with a floor passes at or over it and fails under it", () => {
  const counter = { label: "particles drawn", pattern: "particles: (\\d+) drawn", floor: 1 };
  assert.deepEqual(judgeCounter("MAP01", "particles: 40 drawn this frame", counter),
    { line: "PASS MAP01 particles drawn: 40 (floor 1)", failed: 0 });
  assert.deepEqual(judgeCounter("MAP01", "particles: 0 drawn this frame", counter),
    { line: "FAIL MAP01 particles drawn: 0 (floor 1)", failed: 1 });
});

test("the renderer is read from dumprenderer's report, and none when it printed none", () => {
  assert.equal(launchRenderer("MCP_RENDERER\nrenderer=vulkan\nscreen_width=1280\n"), "vulkan");
  assert.equal(launchRenderer("MCP_RENDERER\nrenderer=opengl\n"), "opengl");
  assert.equal(launchRenderer("Unknown command"), null);
  assert.equal(launchRenderer(undefined), null);
});

test("a box under its ceiling passes and one over it fails", () => {
  const frames = {
    same: { uz: flat(32, 32, [10, 10, 10]), vk: flat(32, 32, [12, 12, 12]) },
    wall: { uz: flat(32, 32, [10, 10, 10]), vk: flat(32, 32, [200, 10, 10]) },
  };
  const r = judge("MAP01", frames, BOXES, [32, 32]);
  assert.equal(r.failed, 1);
  assert.match(r.lines[0], /^PASS MAP01 same/);
  assert.match(r.lines[1], /^FAIL MAP01 wall/);
});

test("a missing capture is a failure, never a pass", () => {
  const r = judge("MAP01", { gone: { uz: flat(32, 32, [0, 0, 0]), vk: null } }, BOXES, [32, 32]);
  assert.equal(r.failed, 1);
  assert.match(r.lines[0], /capture failed/);
});

test("frames of the wrong size fail rather than compare the wrong pixels", () => {
  const r = judge("MAP01", { small: { uz: flat(16, 16, [0, 0, 0]), vk: flat(16, 16, [0, 0, 0]) } }, BOXES, [32, 32]);
  assert.equal(r.failed, 1);
  assert.match(r.lines[0], /boxes assume 32x32/);
});

test("a box that names its vantage is judged only at that vantage", () => {
  const frames = { step: { uz: flat(32, 32, [0, 0, 0]), vk: flat(32, 32, [90, 0, 0]) },
    lintel: { uz: flat(32, 32, [0, 0, 0]), vk: flat(32, 32, [0, 0, 0]) } };
  const r = judge("MAP01", frames, { gap: { box: [0, 0, 1, 1], ceiling: 1, vantage: "lintel" } }, [32, 32]);
  assert.equal(r.failed, 0);
  assert.equal(r.lines.length, 1);
  assert.match(r.lines[0], /^PASS MAP01 lintel/);
});

test("a scenario imported rather than run keeps its options for probing", () => {
  const url = "file:///scenarios/imported.mjs";
  runScenarioIfMain(url, () => ({ name: "imported" }));
  assert.equal(scenarioOptions(url)().name, "imported");
  assert.equal(scenarioOptions("file:///scenarios/never.mjs"), null);
});

test("a scenario run directly takes its port bare and its engine by --engine", () => {
  assert.deepEqual(directRunArgs(["7850", "--engine", "F:/b/forkundera.exe"]), { port: 7850, engine: "F:/b/forkundera.exe", maps: null, configs: null });
  assert.deepEqual(directRunArgs(["--engine", "e.exe"]), { port: null, engine: "e.exe", maps: null, configs: null });
  assert.deepEqual(directRunArgs(["--engine"]), { port: null, engine: null, maps: null, configs: null });
});

test("a direct run keeps the maps and configs it names, by lists or again", () => {
  assert.deepEqual(directRunArgs(["--map", "MAP02,MAP03", "--map", "MAP07", "--config", "snap3"]), { port: null, engine: null, maps: ["MAP02", "MAP03", "MAP07"], configs: ["snap3"] });
  const opts = { name: "x", maps: ["MAP01", "MAP02", "MAP03"], configs: [{ name: "legacy" }, { name: "snap" }, { name: "snap3" }] };
  assert.deepEqual(directRunPick(opts, { maps: ["MAP03", "MAP01"], configs: null }), { ...opts, maps: ["MAP01", "MAP03"] });
  assert.deepEqual(directRunPick(opts, { maps: null, configs: ["snap3"] }).configs, [{ name: "snap3" }]);
  assert.deepEqual(directRunPick(opts, {}), opts);
  assert.throws(() => directRunPick(opts, { maps: ["MAP09"] }), /no map MAP09: the scenario has MAP01, MAP02, MAP03/);
  assert.throws(() => directRunPick({ name: "y", maps: ["MAP01"] }, { configs: ["lan"] }), /no config lan: the scenario has $/);
});

test("an imported scenario runs as one call through the comparison it named", async () => {
  const url = "file:///scenarios/runnable.mjs";
  const seen = [];
  runScenarioIfMain(url, () => ({ name: "runnable", port: 7 }), async (opts) => { seen.push(opts.port); return { lines: ["PASS a"], failed: 0 }; });
  const out = await scenarioRun(url)();
  assert.deepEqual(seen, [7]);
  assert.deepEqual(out, { lines: ["PASS a", "all runnable checks within their limits"], code: 0 });
  assert.equal(scenarioRun("file:///scenarios/never.mjs"), null);
  await scenarioRun(url, (o) => ({ ...o, port: 9 }))();
  assert.deepEqual(seen, [7, 9]);
});

// [MGOOOOOO] A map a client joins late has no offline pass, and both passes' lines and failures add up.
test("the offline pass leaves out the maps named online only", async () => {
  const seen = {};
  const pass = (kind) => async (o) => { seen[kind] = o.maps; return { lines: [`${kind} ${o.maps.join(",")}`], failed: 1 }; };
  const out = await compareOfflineAndOnline({ maps: ["MAP01", "MAP02", "MAP03"], onlineOnly: ["MAP02"] }, { offline: pass("off"), online: pass("on") });
  assert.deepEqual(seen, { off: ["MAP01", "MAP03"], on: ["MAP01", "MAP02", "MAP03"] });
  assert.deepEqual(out, { lines: ["off MAP01,MAP03", "on MAP01,MAP02,MAP03"], failed: 2 });
  await compareOfflineAndOnline({ maps: ["MAP01"] }, { offline: pass("off"), online: pass("on") });
  assert.deepEqual(seen.off, ["MAP01"]);
});

test("a scenario that reads Windows' own window state is skipped elsewhere, not failed", async () => {
  assert.equal(platformSkip(["windows"], "win32"), null);
  assert.equal(platformSkip(["windows"], "linux"), "it reads Windows' own window state, which linux lacks");
  assert.equal(platformSkip(["readback"], "linux"), null, "an API's needs are the API pass's to judge");
  assert.equal(platformSkip(undefined, "linux"), null);
  const url = "file:///scenarios/winonly.mjs";
  let ran = false;
  runScenarioIfMain(url, () => ({ name: "winonly", needs: ["windows"] }), async () => { ran = true; return { lines: [], failed: 0 }; });
  const out = await scenarioRun(url)();
  assert.equal(ran, process.platform === "win32");
  if (process.platform !== "win32") assert.equal(out.skipped, true);
});

test("one side of a scenario takes extra cvars, and a side that is not there is named", () => {
  const opts = { name: "mapreload", sides: [{ name: "uz", uzdoom: true }, { name: "reload", cvars: { a: 1 }, commands: ["map MAP01"] }] };
  const out = withSideCvars(opts, "reload", { fua_x: "1" });
  assert.deepEqual(out.sides[1], { name: "reload", cvars: { a: 1, fua_x: "1" }, commands: ["map MAP01"] });
  assert.equal(out.sides[0], opts.sides[0]);
  assert.deepEqual(opts.sides[1].cvars, { a: 1 });
  assert.deepEqual(withSideCvars({ name: "x" }, "vk", { b: 2 }).sides, [UZDOOM_VS_OURS[0], { ...UZDOOM_VS_OURS[1], cvars: { b: 2 } }]);
  assert.throws(() => withSideCvars(opts, "nope", {}), /mapreload has no side nope \(uz, reload\)/);
  const both = { name: "b", sides: [{ name: "vk" }], configs: [{ name: "lan" }] };
  assert.deepEqual(withSideCvars(both, "vk", { q: "1" }).sides, [{ name: "vk", cvars: { q: "1" } }]);
  assert.deepEqual(withSideCvars(both, "lan", { q: "1" }).configs[0].serverCvars, { q: "1" });
});

test("only files that register a template scenario are run, all of them or those named", () => {
  const dir = tempDir("fuactl-scen-");
  fs.writeFileSync(path.join(dir, "a.mjs"), "runScenarioIfMain(import.meta.url, () => ({}));");
  fs.writeFileSync(path.join(dir, "b.mjs"), "runScenarioIfMain(import.meta.url, () => ({}));");
  fs.writeFileSync(path.join(dir, "measure.mjs"), "await launchSomething();");
  fs.writeFileSync(path.join(dir, "bench.json"), "{}");
  try {
    assert.deepEqual(templateScenarioFiles(dir).sort(), ["a.mjs", "b.mjs"]);
    assert.deepEqual(templateScenarioFiles(dir, ["b", "measure"]), ["b.mjs"]);
  } finally { fs.rmSync(dir, { recursive: true, force: true }); }
});

// [Doruk-Aksoy] `scenarios net*` runs every netgame scenario named so, where each had to be named in full.
test("a scenario name holding * matches any run of characters, and other characters only themselves", () => {
  const dir = tempDir("fuactl-scen-");
  for (const f of ["netsync.mjs", "netskin.mjs", "decalnet.mjs", "net.x.mjs", "netAx.mjs"]) fs.writeFileSync(path.join(dir, f), "runScenarioIfMain(import.meta.url, () => ({}));");
  try {
    assert.deepEqual(templateScenarioFiles(dir, ["net*"]).sort(), ["net.x.mjs", "netAx.mjs", "netskin.mjs", "netsync.mjs"]);
    assert.deepEqual(templateScenarioFiles(dir, ["*net"]), ["decalnet.mjs"]);
    assert.deepEqual(templateScenarioFiles(dir, ["net.x"]), ["net.x.mjs"], "a dot is a dot, not any character");
    assert.deepEqual(templateScenarioFiles(dir, ["skin", "net*k"]), [], "a pattern matches the whole name");
    assert.deepEqual(templateScenarioFiles(dir, ["netsync", "*skin"]).sort(), ["netskin.mjs", "netsync.mjs"]);
  } finally { fs.rmSync(dir, { recursive: true, force: true }); }
});

// [Doruk-Aksoy] A quick run keeps each map's first netgame config, as a little change's check before a full run takes the rest.
test("a quick run cuts each netgame to the first config each map runs, and leaves other scenarios and skips alone", () => {
  const lan = { name: "lan" }, ping = { name: "ping100", lag: "100" }, two = { name: "only2", maps: ["MAP02"] }, three = { name: "only3", maps: ["MAP03"] };
  assert.deepEqual(firstConfigs(["MAP01"], [lan, ping]), [lan]);
  assert.deepEqual(firstConfigs(["MAP02", "MAP03"], [two, ping, three]), [two, ping], "MAP03's first is the config every map runs, ahead of its own");
  assert.deepEqual(firstConfigs(["MAP03"], [two, three]), [three]);
  assert.deepEqual(firstConfigs(["MAP09"], [two]), []);
  const netgame = Object.assign(async () => {}, { netgame: true });
  const opts = { name: "n", maps: ["MAP01"], configs: [lan, ping] };
  assert.deepEqual(quickAdjust()(opts, netgame).configs, [lan]);
  assert.equal(quickAdjust()(opts, async () => {}), opts, "a comparison that is no netgame keeps its configs");
  assert.equal(quickAdjust()({ name: "t", sides: [] }, netgame).configs, undefined);
  assert.equal(quickAdjust(() => null)(opts, netgame), null);
  assert.deepEqual(quickAdjust(() => ({ skip: "why" }))(opts, netgame), { skip: "why" });
  assert.deepEqual(quickAdjust((o) => ({ ...o, configs: [ping, lan] }))(opts, netgame).configs, [ping], "over what the run adjusted");
});

// [Doruk-Aksoy] `fuactl scenarios netmirrorworld --config level3-lan` ran all four of its configs, the flag never read.
test("a suite run's --map and --config cut each scenario to the ones it has and skip one with none of them", () => {
  const lan = { name: "level3-lan" }, ping = { name: "level3-ping100" }, two = { name: "level2-lan" };
  const net = { name: "n", maps: ["MAP01", "MAP02"], configs: [lan, ping, two] };
  assert.deepEqual(pickAdjust({ configs: ["level3-lan"] })(net).configs, [lan]);
  assert.deepEqual(pickAdjust({ configs: ["level2-lan", "level3-lan"] })(net).configs, [lan, two], "in the scenario's own order");
  assert.deepEqual(pickAdjust({ maps: ["MAP02"] })(net), { ...net, maps: ["MAP02"] });
  assert.deepEqual(pickAdjust({ configs: ["level3-lan", "other-only"] })(net).configs, [lan], "a name another scenario has is no error here");
  assert.deepEqual(pickAdjust({})(net), net);
  assert.deepEqual(pickAdjust({ configs: ["level3-lan"] })({ name: "o", maps: ["MAP01"], sides: [] }), { skip: "it has no config level3-lan" });
  assert.deepEqual(pickAdjust({ maps: ["MAP09"] })(net), { skip: "it has no map MAP09" });
  assert.equal(pickAdjust({ configs: ["level3-lan"] }, () => null)(net), null);
  assert.deepEqual(pickAdjust({ configs: ["level3-lan"] }, () => ({ skip: "why" }))(net), { skip: "why" });
  assert.deepEqual(pickAdjust({ configs: ["level3-lan"] }, (o, c) => ({ ...o, configs: [ping, lan].map((x) => ({ ...x, api: c })) }))(net, "opengl").configs, [{ ...lan, api: "opengl" }], "over what the run adjusted");
  assert.deepEqual(quickAdjust(pickAdjust({ configs: ["level3-ping100"] }))(net, Object.assign(async () => {}, { netgame: true })).configs, [ping], "--quick keeps what --config left");
});

test("a run that names no config leaves out those under level 3, and one with none at level 3 is skipped", () => {
  const legacy = { name: "legacy", serverCvars: { fua_snap: 0 } }, two = { name: "two", serverCvars: { fua_snap_nolegacy: 2 } }, plain = { name: "lan" };
  const mixed = { name: "x", maps: ["MAP01"], configs: [legacy, two, plain] }, old = { name: "y", maps: ["MAP01"], configs: [legacy, two] };
  assert.deepEqual(level3Configs(mixed.configs), [plain]);
  assert.deepEqual(directRunPick(mixed).configs, [plain]);
  assert.deepEqual(directRunPick(mixed, { configs: ["legacy", "two"] }).configs, [legacy, two], "named, they run");
  assert.throws(() => directRunPick(old), /no config at snapshot level 3: name one of legacy, two with --config/);
  assert.deepEqual(pickAdjust({})(old), { skip: "it has no config at snapshot level 3 (legacy, two)" });
  assert.deepEqual(pickAdjust({ configs: ["two"] })(old).configs, [two]);
});

test("a suite run refuses the --map and --config names none of its scenarios has", () => {
  const scenarios = [{ name: "a", maps: ["MAP01"], configs: [{ name: "lan" }] }, { name: "b", maps: ["MAP02"], sides: [] }];
  assert.deepEqual(pickMissing(scenarios, { maps: ["MAP02", "MAP07"], configs: ["lan", "ping"] }), { maps: ["MAP07"], configs: ["ping"] });
  assert.deepEqual(pickMissing(scenarios, { maps: null, configs: null }), { maps: [], configs: [] });
  assert.deepEqual(pickMissing([], { configs: ["lan"] }), { maps: [], configs: ["lan"] });
});

test("each worker's ports are a block of their own above the base", () => {
  assert.deepEqual([0, 1, 2].map((w) => workerPort(7878, w)), [7878, 7878 + WORKER_PORT_SPAN, 7878 + 2 * WORKER_PORT_SPAN]);
  assert.ok(WORKER_PORT_SPAN > 9, "continuedisconnect launches at its base + 9");
});

test("a pool runs up to its jobs at once of those allowed beside others, then the rest alone on worker 0, results in order", async () => {
  const log = [];
  let running = 0, most = 0;
  const fn = async (item, worker) => {
    running++; most = Math.max(most, running);
    log.push(`start ${item.n}@${worker}`);
    await new Promise((r) => setTimeout(r, item.ms));
    running--;
    log.push(`end ${item.n}`);
    return item.n * 10;
  };
  const items = [{ n: 1, ms: 30 }, { n: 2, ms: 5, alone: true }, { n: 3, ms: 5 }, { n: 4, ms: 5 }, { n: 5, ms: 5, alone: true }];
  const out = await runPool(items, 2, fn, { beside: (i) => !i.alone });
  assert.deepEqual(out, [10, 20, 30, 40, 50]);
  assert.equal(most, 2);
  assert.deepEqual(log.slice(0, 2), ["start 1@0", "start 3@1"]);
  assert.ok(log.indexOf("start 4@1") < log.indexOf("end 1"), "a free worker takes the next while another still runs");
  assert.deepEqual(log.slice(-4), ["start 2@0", "end 2", "start 5@0", "end 5"], "the ones run alone wait for the rest, in their order");
  log.length = 0; most = 0;
  assert.deepEqual(await runPool(items, 1, fn, { beside: (i) => !i.alone }), [10, 20, 30, 40, 50]);
  assert.equal(most, 1);
  assert.deepEqual(log.filter((l) => l.startsWith("start")), ["start 1@0", "start 2@0", "start 3@0", "start 4@0", "start 5@0"], "one job keeps the items' order");
  assert.deepEqual(await runPool([], 3, fn), []);
  assert.deepEqual(await runPool([{ n: 7, ms: 1 }], 4, fn), [70], "no more workers than items");
});

test("a hidden suite with a port runs four workers unless --jobs says otherwise, anything else one", () => {
  assert.equal(suiteJobs({ port: 7873, hidden: true }), DEFAULT_SUITE_JOBS);
  assert.equal(DEFAULT_SUITE_JOBS, 4);
  assert.equal(suiteJobs({ jobs: "2", port: 7873, hidden: true }), 2);
  assert.equal(suiteJobs({ jobs: "1", port: 7873, hidden: true }), 1);
  assert.equal(suiteJobs({ hidden: true }), 1, "no port to place workers on");
  assert.equal(suiteJobs({ port: 7873, hidden: false }), 1, "visible picture checks refuse other engines");
  assert.ok(Number.isNaN(suiteJobs({ jobs: "x" })));
});

// [Doruk-Aksoy] A suite whose last item is its longest ends waiting on it; one scenario's two passes beside each other would share capture names.
test("a pool starts the costliest first, unknown costs before known, and never runs two of one key at once", async () => {
  const log = [];
  const running = new Set();
  let clash = false;
  const fn = async (item) => {
    if (running.has(item.key)) clash = true;
    running.add(item.key);
    log.push(item.n);
    await new Promise((r) => setTimeout(r, item.ms));
    running.delete(item.key);
    return item.n;
  };
  const items = [{ n: 1, ms: 5, key: "a", cost: 1 }, { n: 2, ms: 5, key: "b", cost: 9 }, { n: 3, ms: 20, key: "a" }, { n: 4, ms: 5, key: "c", cost: 5 }];
  const out = await runPool(items, 2, fn, { key: (i) => i.key, cost: (i) => i.cost ?? Infinity });
  assert.deepEqual(out, [1, 2, 3, 4]);
  assert.deepEqual(log.slice(0, 2), [3, 2], "the unknown cost, then the costliest");
  assert.equal(clash, false);
  assert.ok(log.indexOf(1) > log.indexOf(4), "item 1 waits for its key while item 4 runs");
});

test("a netgame scenario runs beside others anywhere, any other comparison only on hidden desktops and unless marked alone", () => {
  runScenarioIfMain("file:///scenarios/besidenet.mjs", () => ({ name: "besidenet" }), compareNetplay);
  runScenarioIfMain("file:///scenarios/besidehosted.mjs", () => ({ name: "besidehosted" }), compareHosted);
  runScenarioIfMain("file:///scenarios/besidepixels.mjs", () => ({ name: "besidepixels" }), compareTemplate);
  const timing = async () => ({ lines: [], failed: 0 });
  timing.alone = true;
  runScenarioIfMain("file:///scenarios/besidetiming.mjs", () => ({ name: "besidetiming" }), timing);
  const names = ["besidenet", "besidehosted", "besidepixels", "besidetiming", "never"];
  assert.deepEqual(names.map((n) => scenarioBeside(`file:///scenarios/${n}.mjs`)), [true, true, false, false, false]);
  assert.deepEqual(names.map((n) => scenarioBeside(`file:///scenarios/${n}.mjs`, true)), [true, true, true, false, false]);
});

test("a probe takes the named map, vantage and side of ours, else the first map, vantage and side of ours", () => {
  const opts = { maps: ["MAP01", "MAP02"], vantages: [{ name: "a" }, { name: "b" }],
    sides: [{ name: "uz", uzdoom: true }, { name: "vk" }, { name: "vk2" }] };
  const plain = probeChoices(opts);
  assert.deepEqual([plain.map, plain.vantage.name, plain.side.name], ["MAP01", "a", "vk"]);
  const named = probeChoices(opts, { map: "MAP02", vantage: "b", side: "vk2" });
  assert.deepEqual([named.map, named.vantage.name, named.side.name], ["MAP02", "b", "vk2"]);
  assert.throws(() => probeChoices(opts, { side: "uz" }), /no side uz/, "UZDoom is never probed through our bridge");
  assert.equal(probeChoices({ maps: ["MAP01"], vantages: [{ name: "a" }] }).side.name, "vk");
  assert.throws(() => probeChoices(opts, { vantage: "z" }), /no vantage z/);
  assert.throws(() => probeChoices(opts, { side: "z" }), /no side z/);
  assert.throws(() => probeChoices(opts, { map: "MAP09" }), /no map MAP09/);
});

test("a scenario's own sides are compared by name", () => {
  const frames = { far: { flat: flat(32, 32, [40, 40, 40]), clustered: flat(32, 32, [0, 0, 0]) } };
  const r = judge("MAP01", frames, BOXES, [32, 32], ["flat", "clustered"]);
  assert.equal(r.failed, 1);
  assert.match(r.lines[0], /^FAIL MAP01 far/);
});

test("a scenario exits 0 only when nothing failed, and 3 when it refused to run", () => {
  assert.deepEqual(scenarioOutcome("x", { lines: ["PASS a"], failed: 0 }), { lines: ["PASS a", "all x checks within their limits"], code: 0 });
  assert.equal(scenarioOutcome("x", { lines: [], failed: 2 }).code, 1);
  assert.equal(scenarioOutcome("x", { lines: [], failed: 1, refused: true }).code, 3);
  // [Doruk-Aksoy] A comparison that cannot judge here skips, its reason its only line.
  assert.deepEqual(scenarioOutcome("x", { lines: ["skipped: why"], failed: 0, skipped: true }), { lines: ["skipped: why"], code: 0, skipped: true });
});

test("a scenario counts as main only when node was started on that very file", () => {
  const url = pathToFileURL("/repo/scenarios/a.mjs").href;
  assert.equal(isMain(url, "/repo/scenarios/a.mjs"), true);
  assert.equal(isMain(url, "/repo/test/a.test.mjs"), false);
  assert.equal(isMain(url, undefined), false);
});

test("a side sets its cvars first and then runs its commands, in order", () => {
  assert.deepEqual(sideCommands({ cvars: { fua_surface_bands: 0, gl_lights: 1 }, commands: ["fua_mapbake_now"] }),
    ["fua_surface_bands 0", "gl_lights 1", "fua_mapbake_now"]);
  assert.deepEqual(sideCommands({ name: "uz", uzdoom: true }), []);
  assert.deepEqual(vantageCommands({ atVantage: ["fua_mesh_blank"] }), ["fua_mesh_blank"]);
  assert.deepEqual(vantageCommands({ name: "uz", uzdoom: true }), []);
});

test("a box with a floor must change by at least that much, and one with a ceiling by no more", () => {
  assert.equal(boxWithin(0.0, { floor: 1 }), false);
  assert.equal(boxWithin(2.4, { floor: 1 }), true);
  assert.equal(boxWithin(0.0, { ceiling: 0.05 }), true);
  assert.equal(boxWithin(0.3, { ceiling: 0.05 }), false);
  const frames = { pool: { before: flat(32, 32, [10, 10, 10]), after: flat(32, 32, [10, 10, 10]) } };
  const r = judge("MAP01", frames, { water: { box: [0, 0, 1, 1], floor: 1 } }, [32, 32], ["before", "after"]);
  assert.equal(r.failed, 1);
  assert.match(r.lines[0], /^FAIL MAP01 pool .* floor 1$/);
});

test("a box can be judged per pixel, where block means would hide a ripple", () => {
  const stripes = (phase) => ({ w: 32, h: 32, channels: 3, colorType: 2,
    data: Buffer.from(Array.from({ length: 32 * 32 }, (_, i) => ((i + phase) % 2 ? [200, 200, 200] : [0, 0, 0])).flat()) });
  const frames = { pool: { before: stripes(0), after: stripes(1) } };
  assert.equal(judge("MAP01", frames, { water: { box: [0, 0, 1, 1], floor: 1 } }, [32, 32], ["before", "after"]).failed, 1);
  assert.equal(judge("MAP01", frames, { water: { box: [0, 0, 1, 1], floor: 1, block: 1 } }, [32, 32], ["before", "after"]).failed, 0);
});

test("a run-wide side change skips a scenario without that side instead of ending the run", async () => {
  const opts = { name: "x", sides: [{ name: "uz", uzdoom: true }, { name: "vk" }] };
  assert.deepEqual(sideAdjust("vk", { a: "1" })(opts).sides[1].cvars, { a: "1" });
  assert.equal(sideAdjust("blanked", { a: "1" })(opts), null);
  const url = "file:///scenarios/sideless.mjs";
  let ran = false;
  runScenarioIfMain(url, () => ({ name: "sideless", sides: [{ name: "flat" }, { name: "clustered" }] }), async () => { ran = true; return { lines: [], failed: 0 }; });
  const out = await scenarioRun(url, sideAdjust("vk", {}))();
  assert.equal(ran, false);
  assert.equal(out.skipped, true);
  assert.equal(out.code, 0);
  assert.match(out.lines[0], /skipped: no side to run \(flat, clustered\)/);
  const why = await scenarioRun(url, () => ({ skip: "it needs ray tracing" }))();
  assert.deepEqual(why, { lines: ["skipped: it needs ray tracing"], code: 0, skipped: true });
});

test("the backend's API is read from dumprenderer", () => {
  assert.equal(launchBackendApi("MCP_RENDERER\nrenderer=vulkan\nbackend_api=WebGPU\n"), "WebGPU");
  assert.equal(launchBackendApi("renderer=vulkan backend_api=Direct3D 11 dyn_vertex_ceiling=5"), "Direct3D 11");
  assert.equal(launchBackendApi("renderer=opengl\n"), null);
  assert.equal(launchBackendApi(undefined), null);
});

const PINNED = { fua_debug_frameclock: TWIN_FRAME_CLOCK };

test("a WebGPU run launches our side on each API, every box at one ceiling", () => {
  const opts = {
    name: "s",
    sides: [{ name: "vk", cvars: { r_x: 1 } }],
    boxes: { MAP01: { wall: { box: [0, 0, 8, 8], ceiling: 9, floor: 3, block: 8, vantage: "a" } } },
  };
  const w = webgpuOptions(opts);
  assert.deepEqual(w.sides, [
    { name: "vk", cvars: { r_x: 1 }, launchCvars: PINNED },
    { name: "wgpu_vk", cvars: { r_x: 1 }, launchCvars: PINNED, api: "webgpu" },
  ]);
  assert.deepEqual(w.boxes.MAP01.wall, { box: [0, 0, 8, 8], block: 8, vantage: "a", pair: ["vk", "wgpu_vk"], ceiling: WEBGPU_CEILING });
  assert.equal(webgpuOptions({ name: "uzonly", sides: [{ name: "uz", uzdoom: true }], boxes: {} }), null);
  assert.equal(webgpuOptions({ name: "pair", boxes: {} }).sides[1].name, "vk");
});

// [Doruk-Aksoy] UZDoom is the reference on every API, so a scenario with a UZDoom side runs ours on the API against it at its own limits.
test("an API run of a scenario with a UZDoom side puts our sides on the API and keeps UZDoom and the boxes", () => {
  const boxes = { MAP01: { wall: { box: [0, 0, 1, 1], ceiling: 3 } } };
  const o = openglOptions({ name: "sky", sides: uzdoomVsOurs({ commands: ["puke 2"] }), boxes });
  assert.deepEqual(o.sides, [{ name: "uz", uzdoom: true, commands: ["puke 2"] }, { name: "vk", commands: ["puke 2"], api: "opengl" }]);
  assert.equal(o.boxes, boxes);
  assert.deepEqual(webgpuOptions({ name: "d", boxes }).sides, [UZDOOM_VS_OURS[0], { name: "vk", api: "webgpu" }]);
});

// [Doruk-Aksoy] Linux has no UZDoom, so there its reference is our own Vulkan.
test("with no UZDoom an API run judges a UZDoom scenario's picture against our Vulkan and skips one judged by UZDoom's own run", () => {
  const boxes = { MAP01: { wall: { box: [0, 0, 1, 1], ceiling: 3 } } };
  const linux = apiOptions("opengl", { uzdoom: false });
  const o = linux({ name: "sky", sides: uzdoomVsOurs({ commands: ["puke 2"] }), boxes, pinTics: true });
  assert.deepEqual(o.sides.map((s) => [s.name, s.api, s.commands]), [["vk", undefined, ["puke 2"]], ["ogl_vk", "opengl", ["puke 2"]]]);
  assert.deepEqual(o.boxes.MAP01.wall.pair, ["vk", "ogl_vk"]);
  assert.equal(o.boxes.MAP01.wall.ceiling, OPENGL_CEILING);
  assert.equal(o.pinTics, true, "kept, so compareTemplate pins both of ours to the same tics");
  // [Doruk-Aksoy] Ours drew without the framing they have beside UZDoom, so each screenshot's console notice landed in the next picture (objmodel on Linux).
  const own = linux({ name: "sky", sides: [{ name: "uz", uzdoom: true }, { name: "vk", launchCvars: { crosshair: 6 } }], boxes });
  for (const s of own.sides) assert.deepEqual({ ...s.launchCvars, fua_debug_frameclock: undefined }, { ...OURS_BESIDE_UZDOOM, crosshair: 6, fua_debug_frameclock: undefined }, s.name);
  assert.deepEqual(linux({ name: "d", boxes }).sides.map((s) => s.name), ["vk", "ogl_vk"], "compareTemplate's default sides are UZDoom's too");
  assert.match(linux({ name: "probe", sides: [{ name: "uz", uzdoom: true }, { name: "vk" }] }, compareCounter).skip, /judged by UZDoom's own run/);
  assert.deepEqual(linux({ name: "s", sides: [{ name: "vk" }], boxes }).sides.map((s) => s.name), ["vk", "ogl_vk"], "a scenario of ours alone is as before");
});

test("with no UZDoom the pass as written skips a scenario judged against UZDoom and keeps the rest", () => {
  const plain = noUzdoomAdjust();
  assert.match(plain({ name: "sky", sides: uzdoomVsOurs() }).skip, /judged against UZDoom/);
  assert.match(plain({ name: "d" }).skip, /judged against UZDoom/);
  const ours = { name: "s", sides: [{ name: "vk" }] };
  assert.equal(plain(ours), ours);
  assert.equal(plain({ name: "c" }, compareCounter).skip, undefined, "only compareTemplate's default sides are UZDoom's");
  assert.equal(plain({ name: "n" }, compareNetplay).skip, undefined);
  const inner = noUzdoomAdjust((opts) => ({ ...opts, seen: true }));
  assert.equal(inner(ours).seen, true);
  assert.equal(judgedAgainstUzdoom({ sides: [{ name: "vk" }] }), false);
});

// [Doruk-Aksoy] OpenGL is judged against Vulkan as WebGPU is, at its own ceiling and under its own side's name.
test("an OpenGL run launches our side on each API, every box at OpenGL's ceiling", () => {
  const opts = {
    name: "s",
    sides: [{ name: "vk", cvars: { r_x: 1 } }],
    boxes: { MAP01: { wall: { box: [0, 0, 8, 8], ceiling: 9, floor: 3, block: 8, vantage: "a" } } },
  };
  const o = openglOptions(opts);
  assert.deepEqual(o.sides, [
    { name: "vk", cvars: { r_x: 1 }, launchCvars: PINNED },
    { name: "ogl_vk", cvars: { r_x: 1 }, launchCvars: PINNED, api: "opengl" },
  ]);
  assert.deepEqual(o.boxes.MAP01.wall, { box: [0, 0, 8, 8], block: 8, vantage: "a", pair: ["vk", "ogl_vk"], ceiling: OPENGL_CEILING });
  assert.ok(OPENGL_CEILING < WEBGPU_CEILING, "OpenGL lays a picture out row for row as Vulkan does, so it is held closer than WebGPU");
  const alone = openglOptions({ name: "quitclean", sides: [{ name: "vk" }] }, compareQuit);
  assert.deepEqual(alone.sides, [{ name: "ogl", api: "opengl" }]);
  // [Doruk-Aksoy] A scenario of its own checks and no boxes (dbedge) runs on OpenGL alone rather than throwing.
  const own = openglOptions({ name: "dbedge", sides: [{ name: "vk", launchCvars: { m: 1 } }] }, async () => ({ lines: [], failed: 0 }));
  assert.deepEqual(own.sides, [{ name: "ogl", launchCvars: { m: 1 }, api: "opengl" }]);
});

// [Doruk-Aksoy] A scenario judging pairs of its own Vulkan sides (hwmaterials) runs every side on both APIs: its checks again on OpenGL, and each side held to its twin.
test("an OpenGL run of a scenario of side pairs twins every side and keeps its checks", () => {
  const o = openglOptions({
    name: "pairs",
    sides: [{ name: "vk1", launchCvars: { a: 0 } }, { name: "vk2", launchCvars: { a: 1 } }, { name: "vk3" }],
    boxes: { MAP01: {
      lit: { vantage: "n", box: [0, 0, 1, 1], pair: ["vk2", "vk1"], floor: 8 },
      same: { vantage: "n", box: [0, 0, 1, 1], pair: ["vk3", "vk1"], ceiling: 1 },
    } },
  });
  assert.deepEqual(o.sides.map((s) => [s.name, s.api || "vulkan"]), [
    ["vk1", "vulkan"], ["vk2", "vulkan"], ["vk3", "vulkan"], ["ogl_vk1", "opengl"], ["ogl_vk2", "opengl"], ["ogl_vk3", "opengl"],
  ]);
  assert.deepEqual(o.sides[4].launchCvars, { ...PINNED, a: 1 }, "a twin keeps its side's settings");
  // [Doruk-Aksoy] Both launches of a pair hold animations at one clock, which a side's own pin overrides.
  assert.deepEqual(o.sides[1].launchCvars, o.sides[4].launchCvars);
  const own = openglOptions({ name: "clock", sides: [{ name: "vk", launchCvars: { fua_debug_frameclock: 5 } }], boxes: { MAP01: {} } });
  assert.deepEqual(own.sides.map((sd) => sd.launchCvars.fua_debug_frameclock), [5, 5]);
  const b = o.boxes.MAP01;
  assert.deepEqual(b.ogl_lit, { vantage: "n", box: [0, 0, 1, 1], pair: ["ogl_vk2", "ogl_vk1"], floor: 8 });
  assert.deepEqual(b.ogl_same, { vantage: "n", box: [0, 0, 1, 1], pair: ["ogl_vk3", "ogl_vk1"], ceiling: 1 });
  assert.deepEqual(b["lit~vk2"], { box: [0, 0, 1, 1], block: undefined, vantage: "n", pair: ["vk2", "ogl_vk2"], ceiling: OPENGL_CEILING });
  assert.deepEqual(Object.keys(b).sort(), ["lit~vk1", "lit~vk2", "ogl_lit", "ogl_same", "same~vk1", "same~vk3"]);
  // [Doruk-Aksoy] A box naming a side that is not ours keeps no check of its own on OpenGL, only our side against its twin.
  const g = openglOptions({ name: "pair", sides: [{ name: "vk" }], boxes: { MAP01: { x: { box: [0, 0, 1, 1], pair: ["ref", "vk"], ceiling: 2 } } } });
  assert.deepEqual(Object.keys(g.boxes.MAP01), ["x~vk"]);
});

// [Doruk-Aksoy] OpenGL reads a frame back at once, so only what it lacks (ray tracing, a bindless table) is skipped.
test("an OpenGL run skips only what OpenGL cannot do", () => {
  assert.match(openglOptions({ name: "rt", boxes: {}, needs: ["raytracing"] }).skip, /ray tracing, which OpenGL lacks/);
  // [Doruk-Aksoy] OpenGL has no bindless table, so a scenario judging its slots (slotrecycle) is skipped there and kept on WebGPU.
  assert.match(openglOptions({ name: "slots", boxes: {}, needs: ["bindless"] }, compareEachLaunch).skip, /a bindless texture table, which OpenGL lacks/);
  assert.equal(webgpuOptions({ name: "slots", boxes: {}, needs: ["bindless"], sides: [{ name: "vk" }] }, compareEachLaunch).skip, undefined);
  assert.equal(openglOptions({ name: "wipe", boxes: {}, needs: ["readback"], sides: [{ name: "vk" }] }, compareEachLaunch).skip, undefined);
  // [Doruk-Aksoy] A netgame runs again with its clients on OpenGL, unless it needs what OpenGL lacks.
  assert.deepEqual(openglOptions({ name: "net", configs: [{ name: "lan" }, { name: "ping", lag: "100" }] }, compareNetplay).configs, [{ name: "lan", api: "opengl" }, { name: "ping", lag: "100", api: "opengl" }]);
  assert.deepEqual(openglOptions({ name: "net" }, compareNetplay).configs, []);
  assert.match(openglOptions({ name: "net", configs: [], needs: ["raytracing"] }, compareNetplay).skip, /ray tracing/);
  assert.throws(() => apiOptions("metal"), /no backend API metal/);
});

// [Doruk-Aksoy] A suite runs every scenario as written and again on OpenGL, unless it asks for one API, or for as written alone.
test("a suite runs each scenario as written and on OpenGL by default", () => {
  assert.deepEqual(scenarioApiPasses(), [null, "opengl"]);
  assert.deepEqual(scenarioApiPasses({ opengl: true }), ["opengl"]);
  assert.deepEqual(scenarioApiPasses({ webgpu: true, opengl: true }), ["webgpu"]);
  assert.deepEqual(scenarioApiPasses({ noOpengl: true }), [null]);
  assert.deepEqual(scenarioApiPasses({ d3d12: true, d3d11: true }), ["d3d12", "d3d11"]);
  assert.deepEqual(scenarioApiPasses({ opengl: true, d3d11: true }), ["opengl", "d3d11"]);
});

// [Doruk-Aksoy] Direct3D 12 skips only what needs ray queries, and Direct3D 11 what needs a material array too, as OpenGL does.
test("a Direct3D pass skips what its API lacks and judges the rest against Vulkan", () => {
  const rt = { needs: ["raytracing"], sides: [{ name: "vk" }] };
  const bindless = { needs: ["bindless"], sides: [{ name: "vk" }] };
  assert.match(apiOptions("d3d12")(rt).skip, /ray tracing, which Direct3D 12 lacks/);
  assert.equal(apiOptions("d3d12")(bindless).skip, undefined);
  assert.match(apiOptions("d3d11")(bindless).skip, /bindless texture table, which Direct3D 11 lacks/);
  const o = apiOptions("d3d11")({ sides: [{ name: "vk" }], boxes: { MAP01: { wall: { box: [0, 0, 8, 8], vantage: "a" } } } });
  assert.deepEqual(o.sides.map((s) => [s.name, s.api]), [["vk", undefined], ["d11_vk", "d3d11"]]);
});

// [Doruk-Aksoy] A judge of the world alone, such as two builds' traces side by side, has nothing a backend API changes.
test("a scenario that judges only the world skips every backend API pass", () => {
  const judge = async () => ({ lines: [], failed: 0 });
  judge.judgedAlone = true;
  judge.worldOnly = true;
  const opts = { sides: [{ name: "reference" }, { name: "ours" }] };
  for (const api of ["opengl", "d3d11", "d3d12", "webgpu"]) assert.match(apiOptions(api)(opts, judge).skip, /judges only the world/);
  const pictures = async () => ({ lines: [], failed: 0 });
  pictures.judgedAlone = true;
  assert.equal(apiOptions("opengl")(opts, pictures).skip, undefined);
});

test("a WebGPU run of a scenario judged against itself runs on WebGPU alone with its own limits", () => {
  const w = webgpuOptions({ name: "particles", counter: { command: "c" }, sides: [{ name: "vk", cvars: { s: 1 } }] }, compareCounter);
  assert.deepEqual(w.sides, [{ name: "wgpu", cvars: { s: 1 }, api: "webgpu" }]);
  assert.equal(w.boxes, undefined);
  const boxes = { MAP01: { moving: { box: [0, 0, 1, 1], floor: 1 } } };
  const t = webgpuOptions({ name: "scroll", boxes }, compareOverTime);
  assert.deepEqual(t.sides, [{ name: "wgpu", api: "webgpu" }]);
  assert.equal(t.boxes, boxes);
});

// [rc4l] Queue #46: a quit crashed in the frame fence's static destructor, which printed to a console already freed.
test("a quit passes only when the engine left cleanly", () => {
  assert.deepEqual(judgeQuit("MAP01 vk", { gone: { code: 0 }, crashed: false }), { line: "PASS MAP01 vk: quit cleanly", failed: 0 });
  assert.deepEqual(judgeQuit("MAP01 vk", { gone: { code: 3221225477 }, crashed: true }), { line: "FAIL MAP01 vk: the engine crashed on its way out", failed: 1 });
  assert.deepEqual(judgeQuit("MAP01 vk", { gone: null, crashed: false }), { line: "FAIL MAP01 vk: the engine did not exit", failed: 1 });
  assert.deepEqual(judgeQuit("MAP01 vk", { gone: { code: 1 }, crashed: false }), { line: "FAIL MAP01 vk: the engine exited with 1", failed: 1 });
  assert.deepEqual(judgeQuit("MAP01 vk", { gone: { code: null, signal: "SIGKILL" }, crashed: false }), { line: "FAIL MAP01 vk: the engine exited with SIGKILL", failed: 1 });
});

// [rc4l] The backend left window pixels unscaled, so at vid_scalefactor 0.5 every menu hover landed twice as far in.
test("a window point passes only at the render pixel under it, in a frame the scale took", () => {
  const want = { from: [1000, 600], x: 500, y: 300, width: 640, height: 360 };
  assert.deepEqual(judgeWindowPoint("MAP01 vk", { x: 500, y: 301, width: 640, height: 360 }, want), { line: "PASS MAP01 vk: window 1000,600 at render 500,301 of 640x360, want 500,300 of 640x360", failed: 0 });
  assert.equal(judgeWindowPoint("MAP01 vk", { x: 1000, y: 600, width: 640, height: 360 }, want).failed, 1);
  assert.equal(judgeWindowPoint("MAP01 vk", { x: 500, y: 300, width: 1280, height: 720 }, want).failed, 1, "the scale never took");
  assert.equal(judgeWindowPoint("MAP01 vk", { x: 500, y: 300, width: 640, height: 400 }, want).failed, 1);
});

// [rc4l] The renderer's "changes on the next launch" took a line of its own; the restart note belongs beside the row, and only once it was changed.
test("a note passes only beside its row and only while the row is changed", () => {
  const read = (...rows) => ({ texts: rows.flatMap(([y, ...parts]) => parts.map(([x, text]) => ({ x, y, w: 10, text }))) });
  const spec = { row: "Renderer", note: "(restart", absent: ["next launch"] };
  const plain = read([100, [300, "Fullscreen"], [500, "Yes"]], [130, [300, "Renderer"], [500, "Vulkan (Recommended)"]], [160, [300, "Aspect"]]);
  const noted = read([100, [300, "Fullscreen"]], [130, [300, "Renderer"], [500, "OpenGL"], [700, "(restart the game to apply)"]], [160, [300, "Aspect"]]);
  assert.deepEqual(judgeNoteBeside("MAP01 vk", { before: plain, changed: noted, back: plain }, spec),
    { line: 'PASS MAP01 vk: "(restart" beside "Renderer" only while changed', failed: 0 });
  const centred = read([130, [300, "Renderer"], [500, "Vulkan (Recommended)"]], [139, [900, "(restart)"]], [160, [300, "Aspect"]]);
  assert.equal(judgeNoteBeside("MAP01 vk", { before: plain, changed: centred, back: plain }, spec).failed, 0, "a smaller note centred on the row");
  assert.equal(judgeNoteBeside("MAP01 vk", { before: plain, changed: plain, back: plain }, spec).line, "FAIL MAP01 vk: no note after the change");
  const ownLine = read([130, [300, "Renderer"], [500, "OpenGL"]], [160, [300, "(restart the game to apply)"]]);
  assert.equal(judgeNoteBeside("MAP01 vk", { before: plain, changed: ownLine, back: plain }, spec).line, "FAIL MAP01 vk: the note is on a line of its own");
  const over = { texts: [{ x: 300, y: 130, w: 60, text: "Renderer" }, { x: 500, y: 130, w: 330, text: "OpenGL" }, { x: 800, y: 130, w: 400, text: "(restart to apply)" }] };
  assert.equal(judgeNoteBeside("MAP01 vk", { before: plain, changed: over, back: plain }, spec).line, "FAIL MAP01 vk: the note overlaps the row");
  const clear = { texts: [{ x: 300, y: 130, w: 60, text: "Renderer" }, { x: 500, y: 130, w: 300, text: "OpenGL" }, { x: 800, y: 130, w: 400, text: "(restart to apply)" }] };
  assert.equal(judgeNoteBeside("MAP01 vk", { before: plain, changed: clear, back: plain }, spec).failed, 0, "touching is not overlapping");
  const leftOf = read([130, [300, "Renderer"], [200, "(restart)"]]);
  assert.equal(judgeNoteBeside("MAP01 vk", { before: plain, changed: leftOf, back: plain }, spec).failed, 1);
  assert.equal(judgeNoteBeside("MAP01 vk", { before: noted, changed: noted, back: noted }, spec).line,
    "FAIL MAP01 vk: the note shows before any change; the note still shows after changing back");
  assert.equal(judgeNoteBeside("MAP01 vk", { before: read(), changed: read(), back: read() }, spec).line, 'FAIL MAP01 vk: no "Renderer" row');
  const old = read([130, [300, "Renderer"], [500, "OpenGL"], [700, "(restart to apply)"]], [160, [300, "(the renderer changes on the next launch)"]]);
  assert.equal(judgeNoteBeside("MAP01 vk", { before: plain, changed: old, back: plain }, spec).line, 'FAIL MAP01 vk: "next launch" still shows');
  assert.equal(judgeNoteBeside("MAP01 vk", { before: {}, changed: noted, back: {} }, { row: "Renderer", note: "(restart" }).failed, 0);
});

// [rc4l] A new game leaked every player's userinfo cvars, about 1,400 allocations a level load, until a soak named them.
test("a soak passes only when the engine judged counters and none kept growing", () => {
  assert.deepEqual(judgeSoak("MAP01 vk", { pass: true, marks: 6, judged: 44, grew: [] }), { line: "PASS MAP01 vk: 44 counters held over 6 marks", failed: 0 });
  assert.deepEqual(judgeSoak("MAP01 vk", { pass: false, marks: 2, judged: 0 }), { line: "FAIL MAP01 vk: judged nothing (2 marks)", failed: 1 });
  const grew = [{ name: "mem/heap_bytes", text: "mem/heap_bytes grew 700 KB a cycle (3.4 MB over 5 cycles)" }, { name: "census/actors", text: "census/actors grew 8.00 a cycle (40.00 over 5 cycles)" }];
  assert.deepEqual(judgeSoak("MAP01 vk", { pass: false, marks: 6, judged: 44, grew }),
    { line: "FAIL MAP01 vk: kept growing: mem/heap_bytes grew 700 KB a cycle (3.4 MB over 5 cycles); census/actors grew 8.00 a cycle (40.00 over 5 cycles)", failed: 1 });
});

test("only the comparisons that judge a launch against itself are marked so", () => {
  assert.ok(compareCounter.judgedAlone && compareOverTime.judgedAlone && compareSequence.judgedAlone && compareQuit.judgedAlone && compareSoak.judgedAlone && compareEachLaunch.judgedAlone);
  assert.ok(!compareTemplate.judgedAlone);
});

test("a WebGPU run of a quit runs on WebGPU alone", () => {
  const w = webgpuOptions({ name: "quitclean", sides: [{ name: "vk", launchCvars: { v: 1 } }] }, compareQuit);
  assert.deepEqual(w.sides, [{ name: "wgpu", api: "webgpu", launchCvars: { v: 1 } }]);
});

test("a WebGPU run skips what WebGPU cannot do: ray tracing, or reading a frame back at once", () => {
  assert.match(webgpuOptions({ name: "rt", boxes: {}, needs: ["raytracing"] }).skip, /needs ray tracing/);
  assert.match(webgpuOptions({ name: "wipe", boxes: {}, needs: ["readback"] }, compareEachLaunch).skip, /reads each presented frame back/);
});

// [rc4l] A capture sequence names its frames, and each box the two it is judged between.
test("a box naming a pair of captures is judged between those two", () => {
  const frames = { side: { clean: flat(32, 32, [10, 10, 10]), marked: flat(32, 32, [60, 60, 60]), resized: flat(32, 32, [10, 10, 10]) } };
  const boxes = {
    made: { box: [0, 0, 1, 1], pair: ["clean", "marked"], floor: 2 },
    kept: { box: [0, 0, 1, 1], pair: ["marked", "resized"], ceiling: 1 },
  };
  const r = judge("MAP01", frames, boxes, [32, 32], ["clean", "marked"]);
  assert.equal(r.failed, 1);
  assert.match(r.lines[0], /^PASS MAP01 side\s+made/);
  assert.match(r.lines[1], /^FAIL MAP01 side\s+kept/);
  const missing = judge("MAP01", { side: { clean: frames.side.clean, marked: frames.side.marked } }, boxes, [32, 32], ["clean", "marked"]);
  assert.equal(missing.failed, 1);
  assert.equal(missing.lines[1], "FAIL MAP01 side kept: no capture marked or resized");
});

test("a WebGPU run of a capture sequence runs on WebGPU alone with its boxes as they are", () => {
  const boxes = { MAP01: { kept: { box: [0, 0, 1, 1], pair: ["a", "b"], ceiling: 1 } } };
  const w = webgpuOptions({ name: "sequence", boxes }, compareSequence);
  assert.deepEqual(w.sides, [{ name: "wgpu", api: "webgpu" }]);
  assert.equal(w.boxes, boxes);
});

test("a matrix names one cvar set per value, each laid on every side over the run's own adjustment", () => {
  assert.deepEqual(matrixSets("fua_gamethread=0,1"), [{ fua_gamethread: "0" }, { fua_gamethread: "1" }]);
  assert.throws(() => matrixSets("nonsense"), /cvar=a,b/);
  const opts = { name: "t", sides: [{ name: "uz", uzdoom: true }, { name: "vk", cvars: { x: "2" } }] };
  const every = withEverySideCvars(opts, { y: "1" });
  assert.deepEqual(every.sides.map((s) => s.cvars), [{ y: "1" }, { x: "2", y: "1" }]);
  assert.deepEqual(withEverySideCvars({ name: "d" }, { y: "1" }).sides.map((s) => s.cvars.y), UZDOOM_VS_OURS.map(() => "1"));
  const run = matrixAdjust({ y: "1" }, sideAdjust("vk", { z: "3" }));
  assert.deepEqual(run(opts).sides[1].cvars, { x: "2", z: "3", y: "1" });
  assert.equal(matrixAdjust({ y: "1" }, () => null)(opts), null);
  assert.deepEqual(matrixAdjust({ y: "1" }, () => ({ skip: "why" }))(opts), { skip: "why" });
  assert.deepEqual(matrixAdjust({ y: "1" })(opts).sides[0].cvars, { y: "1" });
  // [Doruk-Aksoy] Without the comparison the OpenGL pass ran a netgame again on Vulkan clients under --matrix.
  const net = { name: "n", configs: [{ name: "lan" }] };
  const netgame = Object.assign(async () => {}, { netgame: true });
  assert.deepEqual(matrixAdjust({ y: "1" }, openglOptions)(net, netgame).configs.map((c) => c.api), ["opengl"]);
});

test("a matrix reaches every netplay config's server and clients, over each one's own cvars, and adds no sides", () => {
  const net = { name: "n", configs: [{ name: "lan", serverCvars: { fua_snap: 1, fua_snap_nolegacy: 2 } }, { name: "ping100", clientCvars: { q: "1" } }] };
  const run = matrixAdjust({ fua_snap_nolegacy: "3" })(net);
  assert.deepEqual(run.configs.map((c) => [c.serverCvars, c.clientCvars]), [
    [{ fua_snap: 1, fua_snap_nolegacy: "3" }, { fua_snap_nolegacy: "3" }],
    [{ fua_snap_nolegacy: "3" }, { q: "1", fua_snap_nolegacy: "3" }],
  ]);
  assert.equal(run.sides, undefined);
  assert.deepEqual(net.configs[0].serverCvars, { fua_snap: 1, fua_snap_nolegacy: 2 });
  // [Doruk-Aksoy] A scenario with offline sides and netplay configs both, such as id24sbardef, lost the setting on its sides.
  const both = matrixAdjust({ y: "1" })({ name: "b", sides: [{ name: "vk", cvars: { x: "2" } }], configs: [{ name: "lan" }] });
  assert.deepEqual(both.sides.map((s) => s.cvars), [{ x: "2", y: "1" }]);
  assert.deepEqual(both.configs.map((c) => [c.serverCvars, c.clientCvars]), [[{ y: "1" }, { y: "1" }]]);
});

test("a netgame scenario run again plays only the map and config pairs that failed", async () => {
  const opts = { name: "n", maps: ["MAP01", "MAP02", "MAP03"],
    configs: [{ name: "lan", lag: "1" }, { name: "ping" }, { name: "loss", maps: ["MAP01"] }] };
  const games = [["MAP01", "lan"], ["MAP02", "ping"], ["MAP01", "ping"]];
  const again = failedGamesAdjust(games)(opts);
  assert.deepEqual(again.maps, ["MAP01", "MAP02"]);
  assert.deepEqual(again.configs, [{ name: "lan", lag: "1", maps: ["MAP01"] },
    { name: "ping", maps: ["MAP02", "MAP01"] }]);
  const played = [];
  const deps = { launch: async (o) => { played.push(o.map); return { clients: [] }; },
    close: () => {}, seams: () => [], fills: () => [], crash: () => null, replication: () => null };
  const judgeNetplay = async (set, label) =>
    ({ line: label, failed: label === "MAP01 ping" ? 1 : 0 });
  const first = await compareNetplay({ ...opts, wad: Buffer.from("PWAD"), judgeNetplay }, deps);
  assert.deepEqual([first.failed, first.failedGames, played.length], [1, [["MAP01", "ping"]], 7]);
  const out = scenarioOutcome("n", first);
  assert.deepEqual([out.code, out.failedGames], [1, [["MAP01", "ping"]]]);
  const second = await compareNetplay({ ...failedGamesAdjust(out.failedGames)(opts),
    wad: Buffer.from("PWAD"),
    judgeNetplay: async (set, label) => ({ line: label, failed: 0 }) }, deps);
  assert.deepEqual(second, { lines: ["MAP01 ping"], failed: 0 });
});

test("a scenario that can't tell its failed games, or isn't run, is adjusted as it was", () => {
  const opts = { name: "n", maps: ["MAP01"], configs: [{ name: "lan" }] };
  for (const none of [undefined, null, []]) assert.equal(failedGamesAdjust(none)(opts), opts);
  const games = [["MAP01", "lan"]], skip = { skip: "why" };
  assert.equal(failedGamesAdjust(games, () => skip)(opts), skip);
  assert.equal(failedGamesAdjust(games, () => null)(opts), null);
});

test("a suite's port goes on every scenario over the run's own adjustment, a skipped or absent one left as it is", () => {
  const opts = { name: "t", port: 7796, sides: [{ name: "vk" }] };
  assert.equal(portAdjust(7872)(opts).port, 7872);
  assert.equal(portAdjust(7872)(opts).gamePort, 10872, "a netgame's server hosts on that port's own game port, not the default every suite shares");
  assert.equal(opts.port, 7796, "the scenario's own options are left alone");
  const seen = [];
  const run = portAdjust(7872, (o, compare) => { seen.push(compare); return withEverySideCvars(o, { y: "1" }); });
  const out = run(opts, "compare");
  assert.deepEqual([out.port, out.sides[0].cvars, seen], [7872, { y: "1" }, ["compare"]]);
  assert.equal(portAdjust(7872, () => null)(opts), null);
  assert.deepEqual(portAdjust(7872, () => ({ skip: "why" }))(opts), { skip: "why" });
});

test("a netplay scenario hosts each configuration on each map, judges the set and always closes it", async () => {
  const launched = [], closed = [];
  const deps = {
    launch: async (o) => { launched.push(o); if (o.lag === "bad") throw new Error("never joined"); return { id: launched.length }; },
    close: async (set) => closed.push(set.id),
    seams: async (set) => (set.id === 1 ? ["observer player 1: 2 seam violations, the first in net/parse (game)"] : []),
    fills: async (set) => (set.id === 1 ? ["latejoin player 2: its render copy missed 1 changes of the map, the first side 3 changed past the tic's end scan or the change logs"] : []),
    replication: async (set) => (set.id === 1 ? "the server sent 3 changed rows a tic late, untouched, the first sector 4 (families 2)" : ""),
  };
  const configs = [{ name: "lan", players: 1, observers: 1, broadcast: true }, { name: "elsewhere", maps: ["MAP02"] }, { name: "ping", lag: "100", cheats: false, clientCvars: { cl_unlagged: 1 } }, { name: "broken", lag: "bad" }];
  const judged = [];
  const r = await compareNetplay({ name: "nt", wad: Buffer.from("PWAD"), maps: ["MAP01"], configs, judgeNetplay: async (set, label, info) => { judged.push([set.id, label, info.config.name]); return set.id === 2 ? { line: `FAIL ${label}`, failed: 1 } : { lines: [`PASS ${label}`], failed: 0 }; } }, deps);
  assert.deepEqual(judged, [[1, "MAP01 lan", "lan"], [2, "MAP01 ping", "ping"]]);
  assert.deepEqual(r.lines, ["PASS MAP01 lan", "FAIL MAP01 lan: observer player 1: 2 seam violations, the first in net/parse (game)",
    "FAIL MAP01 lan: latejoin player 2: its render copy missed 1 changes of the map, the first side 3 changed past the tic's end scan or the change logs",
    "FAIL MAP01 lan: the server sent 3 changed rows a tic late, untouched, the first sector 4 (families 2)", "FAIL MAP01 ping", "FAIL MAP01 broken: never joined"]);
  assert.equal(r.failed, 5);
  assert.deepEqual(closed, [1, 2]);
  assert.deepEqual([launched[0].players, launched[0].observers, launched[1].players, launched[1].lag], [1, 1, 1, "100"]);
  assert.deepEqual([launched[0].clientCvars, launched[1].clientCvars], [FILL_CHECK, { ...FILL_CHECK, cl_unlagged: 1 }], "every client holds its fills to the whole-map compare");
  assert.deepEqual([launched[0].broadcast, launched[1].broadcast], [true, false]);
  assert.deepEqual([launched[0].cheats, launched[1].cheats], [true, false]);
  assert.deepEqual([launched[0].basePort, launched[0].gamePort], [7840, 10840]);
  await compareNetplay({ name: "nt", wad: Buffer.from("PWAD"), maps: ["MAP01"], port: 7870, configs: [{ name: "lan" }], judgeNetplay: async () => ({ lines: [], failed: 0 }) }, deps);
  assert.deepEqual([launched.at(-1).basePort, launched.at(-1).gamePort], [7870, 10870], "a set's game port follows its bridge port");
  assert.equal(compareNetplay.judgedAlone, true);
  assert.match(webgpuOptions({}, compareNetplay).skip, /netgame/);
});

// [Doruk-Aksoy] A config on OpenGL launches its clients there and fails when one reports another renderer.
test("a netplay config on another API launches its clients on it and checks each one does", async () => {
  const launched = [], checked = [];
  const deps = { launch: async (o) => { launched.push(o); return { clients: [{ c: "c1", role: "player" }, { c: "c2", role: "observer" }] }; }, close: async () => {}, seams: async () => [], fills: async () => [], replication: async () => "",
    mode: async (c, name, want, who) => { checked.push([c, name, want, who]); if (c === "c2" && launched.length > 1) throw new Error(`side ${name} asked for OpenGL and the client reports Vulkan`); } };
  const judgeNetplay = async (set, label) => ({ lines: [`PASS ${label}`], failed: 0 });
  const ok = await compareNetplay({ name: "ntapi", wad: Buffer.from("PWAD"), maps: ["MAP01"], configs: [{ name: "lan", api: "opengl" }, { name: "vk" }], judgeNetplay }, deps);
  assert.deepEqual([launched[0].api, "api" in launched[1]], ["opengl", false]);
  assert.deepEqual(checked, [["c1", "MAP01 lan player", "opengl", "client"], ["c2", "MAP01 lan observer", "opengl", "client"]]);
  assert.equal(ok.failed, 0);
  const bad = await compareNetplay({ name: "ntapi", wad: Buffer.from("PWAD"), maps: ["MAP01"], configs: [{ name: "lan", api: "opengl" }], judgeNetplay }, deps);
  assert.equal(bad.failed, 1);
  assert.match(bad.lines.join(" | "), /MAP01 lan observer asked for OpenGL and the client reports Vulkan/);
});

test("a netplay instance that crashed under the judge fails with its crash, whether the judge returned or threw", async () => {
  const checked = [];
  const deps = { launch: async (o) => ({ id: o.lag }), close: async () => {}, seams: async (set) => { checked.push(set.id); return []; }, fills: async () => [], replication: async () => "",
    crash: (set) => (set.id === "dead" || set.id === "threw" ? new Error("server engine crashed -- s.log.crash") : null) };
  const r = await compareNetplay({ name: "ntcrash", wad: Buffer.from("PWAD"), maps: ["MAP01"], configs: [{ name: "dead", lag: "dead" }, { name: "threw", lag: "threw" }, { name: "fine", lag: "fine" }],
    judgeNetplay: async (set, label) => { if (set.id === "threw") throw new Error("rpc timeout"); return { lines: [`PASS ${label}`], failed: 0 }; } }, deps);
  assert.deepEqual(r.lines, ["PASS MAP01 dead", "FAIL MAP01 dead: server engine crashed -- s.log.crash", "FAIL MAP01 threw: server engine crashed -- s.log.crash", "PASS MAP01 fine"]);
  assert.equal(r.failed, 2);
  assert.deepEqual(checked, ["fine"], "a crashed set skips the checks that would only time out");
});

test("a netplay configuration may bring its own file, a pk3 named as one beside the scenario's wad", async () => {
  const launched = [], judgedFiles = [];
  const deps = { launch: async (o) => { launched.push(o); return { id: launched.length }; }, close: async () => {}, seams: async () => [], fills: async () => [], replication: async () => "" };
  const zip = Buffer.from([0x50, 0x4b, 0x03, 0x04, 1, 2]);
  await compareNetplay({ name: "ntfile", wad: Buffer.from("PWAD"), maps: ["MAP01"], configs: [{ name: "wad" }, { name: "pk3", wad: zip }],
    judgeNetplay: async (set, label, info) => { judgedFiles.push(info.wadPath); return { line: `PASS ${label}`, failed: 0 }; } }, deps);
  assert.match(path.basename(launched[0].files[0]), /^fua-ntfile-[0-9a-f]{10}-template\.wad$/);
  assert.match(path.basename(launched[1].files[0]), /^fua-ntfile-pk3-[0-9a-f]{10}-template\.pk3$/);
  assert.deepEqual(judgedFiles, launched.map((o) => o.files[0]));
  assert.deepEqual(fs.readFileSync(launched[1].files[0]), zip);
});

test("a template file is named for what it holds, a pk3 by its zip header, and by its content's hash", () => {
  const written = [];
  const write = (file, data) => written.push(data.length);
  const sha = (b) => crypto.createHash("sha1").update(b).digest("hex").slice(0, 10);
  assert.equal(writeTemplateFile("a", Buffer.from("PWAD...."), "/t", write), path.join("/t", `fua-a-${sha("PWAD....")}-template.wad`));
  assert.equal(writeTemplateFile("b", Buffer.from([0x50, 0x4b, 3, 4]), "/t", write), path.join("/t", `fua-b-${sha(Buffer.from([0x50, 0x4b, 3, 4]))}-template.pk3`));
  assert.equal(writeTemplateFile("c", Buffer.from("PK"), "/t", write), path.join("/t", `fua-c-${sha("PK")}-template.wad`));
  assert.notEqual(writeTemplateFile("a", Buffer.from("PWAD..!."), "/t", write), writeTemplateFile("a", Buffer.from("PWAD...."), "/t", write), "two contents never share a file");
  assert.deepEqual(written, [8, 4, 2, 8, 8]);
});

// [Doruk-Aksoy] Suites side by side wrote one scenario's file over itself while an engine loaded it.
test("a file written once is left alone after, and no part file stays behind", () => {
  const dir = tempDir("fua-once-");
  const file = path.join(dir, "x.wad");
  writeFileOnce(file, Buffer.from("first"));
  writeFileOnce(file, Buffer.from("second"));
  assert.equal(fs.readFileSync(file, "utf8"), "first");
  assert.deepEqual(fs.readdirSync(dir), ["x.wad"]);
});

test("scenario times are read back as written, and a missing or broken file reads as none", () => {
  const dir = tempDir("fua-times-");
  const file = path.join(dir, "times.json");
  assert.deepEqual(readScenarioTimes(file), {});
  writeScenarioTimes({ "opengl|a.mjs": 12.5 }, file);
  assert.deepEqual(readScenarioTimes(file), { "opengl|a.mjs": 12.5 });
  fs.writeFileSync(file, "{broken");
  assert.deepEqual(readScenarioTimes(file), {});
  writeScenarioTimes({}, path.join(dir, "missing", "times.json"));
});

test("--side names a netplay configuration and its cvars reach that configuration's server and clients", () => {
  const opts = { name: "n", configs: [{ name: "lan" }, { name: "ping", serverCvars: { a: 1 } }] };
  const r = withSideCvars(opts, "ping", { fua_debug_netdrop: "47" });
  assert.deepEqual(r.configs[1], { name: "ping", serverCvars: { a: 1, fua_debug_netdrop: "47" }, clientCvars: { fua_debug_netdrop: "47" } });
  assert.deepEqual(r.configs[0], { name: "lan" });
  assert.throws(() => withConfigCvars(opts, "wan", {}), /no configuration wan \(lan, ping\)/);
  assert.equal(sideAdjust("wan", {})(opts), null);
  assert.equal(sideAdjust("lan", { x: 1 })(opts).configs[0].clientCvars.x, 1);
});

test("a counter's hold is waited out for twice its game time, never under 30 s", () => {
  assert.equal(holdWaitMs(35), 30000);
  assert.equal(holdWaitMs(35 * 34), 68000);
});

// [Doruk-Aksoy] A scenario launching its own engine runs on the API its pass gives its side, and fails on a launch that runs another.
test("a scenario of its own launch takes its side's API and refuses a launch on another", async () => {
  assert.equal(sideApi({}), "vulkan");
  assert.equal(sideApi({ sides: [{ name: "vk" }] }), "vulkan");
  const pass = openglOptions({ name: "own" }, async () => ({ lines: [], failed: 0 }));
  assert.equal(sideApi(pass), "opengl");
  assert.deepEqual(sideApiArgs(pass), ["-opengl"]);
  assert.deepEqual(sideApiArgs({}), []);
  const said = (text) => ({ exec: async () => text });
  await assertLaunchMode(null, "ogl", "opengl", "launch", said("renderer=vulkan backend_api=OpenGL"));
  await assert.rejects(assertLaunchMode(null, "ogl", "opengl", "launch", said("renderer=vulkan backend_api=Vulkan")), /side ogl asked for .* and the launch reports/);
  await assert.rejects(assertLaunchMode(null, "vk", "vulkan", "client", said("")), /the client reports no renderer/);
});

// [Doruk-Aksoy] UZDoom's pictures come first, so its tics are known before ours are taken, and ours draw with the parity pins beside it.
test("our sides beside a UZDoom side take its pins under their own, after UZDoom's, and nothing changes without one", () => {
  const sides = [{ name: "vk", launchCvars: { crosshair: 6 } }, { name: "uz", uzdoom: true }];
  assert.deepEqual(ComputeMatchedSides(sides), [sides[1], { name: "vk", launchCvars: { ...OURS_BESIDE_UZDOOM, crosshair: 6 } }]);
  const alone = [{ name: "a" }, { name: "b" }];
  assert.equal(ComputeMatchedSides(alone), alone);
});

test("a UZDoom side's cvars and commands go under UZDoom's names, its uzdoom settings over them, pinned when asked", () => {
  const side = { name: "uz", uzdoom: true, cvars: { r_texture_filter: 4, fua_x: 1 }, commands: ["god", "r_mirror_envmap 0", "puke 2"], atVantage: ["fua_y 1"] };
  assert.deepEqual(ComputeUzdoomSide(side), { name: "uz", cvars: { gl_texture_filter: 4 }, commands: ["gl_mirror_envmap 0", "puke 2"], atVantage: [] });
  assert.deepEqual(ComputeUzdoomSide({ name: "uz", uzdoom: { cvars: { crosshair: 6 }, backend: "vulkan" }, cvars: { r_lightmode: 3 } }, true),
    { name: "uz", cvars: { crosshair: 6 }, commands: [], atVantage: [], backend: "vulkan", pinned: true });
  assert.deepEqual(uzdoomVsOurs({ commands: ["x"] }), [{ name: "uz", uzdoom: true, commands: ["x"] }, { name: "vk", commands: ["x"] }]);
  assert.deepEqual(uzdoomVsOurs(), UZDOOM_VS_OURS);
});

test("a template pictures UZDoom, then ours at UZDoom's tic for each vantage when pinned, and judges them", async () => {
  const before = process.env.FUACTL_ENGINE;
  process.env.FUACTL_ENGINE = fileURLToPath(import.meta.url);
  const grey = (v) => { const f = path.join(os.tmpdir(), `fua-template-test-${v}.png`); fs.writeFileSync(f, encodePNG(4, 4, Buffer.alloc(48, v))); return f; };
  const asked = [], taken = [];
  const uzdoomFrames = (o) => { asked.push(o); return { files: { a: grey(10), b: grey(10) }, tics: { a: 80, b: 100 } }; };
  const pins = [], atTics = [];
  const launched = [];
  const engine = async ({ side, pinned, wadPath }, body) => { assert.deepEqual(side.launchCvars, OURS_BESIDE_UZDOOM); pins.push(pinned); launched.push(wadPath); return body({}); };
  const take = async (c, exe, tag, at, side, tic, atTic) => { taken.push([tag, tic]); atTics.push(atTic); return tag.endsWith("_a_vk") ? grey(10) : tag.endsWith("_b_vk") ? grey(90) : null; };
  try {
    const opts = { name: "tt", wad: Buffer.from("PWAD"), maps: ["MAP01"], vantages: [{ name: "a", at: { x: 1, y: 2 } }, { name: "b", at: { x: 3, y: 4 } }],
      boxes: { MAP01: { all: { box: [0, 0, 1, 1], ceiling: 2 } } }, size: [4, 4], pinTics: true };
    const r = await compareTemplate(opts, { uzdoomFrames, engine, take });
    assert.deepEqual(taken, [["tt_MAP01_a_vk", 80], ["tt_MAP01_b_vk", 100]]);
    assert.deepEqual([asked[0].side, asked[0].map, asked[0].size], [{ name: "uz", cvars: {}, commands: [], atVantage: [], pinned: true }, "MAP01", [4, 4]]);
    assert.equal(r.failed, 1);
    assert.match(r.lines.join("\n"), /PASS MAP01 a/);
    assert.match(r.lines.join("\n"), /FAIL MAP01 b/);
    const withCommands = [{ name: "uz", uzdoom: true }, { name: "vk", commands: ["puke 2"] }];
    pins.length = 0; atTics.length = 0;
    await compareTemplate({ ...opts, sides: withCommands }, { uzdoomFrames, engine, take });
    assert.deepEqual([pins, atTics], [[true], [["puke 2"], []]], "pinned, the side's commands wait for the first vantage's tic");
    taken.length = 0; pins.length = 0; atTics.length = 0;
    await compareTemplate({ ...opts, pinTics: false, sides: withCommands }, { uzdoomFrames, engine, take });
    assert.deepEqual(taken.map((x) => x[1]), [null, null], "unpinned, ours is pictured when it stands there");
    assert.deepEqual([pins, atTics], [[false], [[], []]], "unpinned, the side runs its commands at launch");
    const unlogged = await compareTemplate(opts, { uzdoomFrames: () => ({ files: { a: grey(10), b: grey(10) }, tics: { a: 80 } }), engine, take });
    assert.match(unlogged.lines[0], /^FAIL MAP01: UZDoom logged no tic for b$/);
    asked.length = 0;
    await compareTemplate({ ...opts, sides: [{ name: "uz", uzdoom: true, wad: Buffer.from("PWAD-uz") }, { name: "vk" }] }, { uzdoomFrames, engine, take });
    assert.match(path.basename(asked[0].filePath), /^fua-tt-uz-[0-9a-f]{10}-template\.wad$/, "a UZDoom side with its own wad loads that one");
    assert.equal(fs.readFileSync(asked[0].filePath, "latin1"), "PWAD-uz");
    assert.equal(asked[0].side.wad, undefined);
    launched.length = 0;
    await compareTemplate({ ...opts, sides: [{ name: "uz", uzdoom: true }, { name: "vk", wad: Buffer.from("PWAD-vk") }] }, { uzdoomFrames, engine, take });
    assert.match(path.basename(launched[0]), /^fua-tt-vk-[0-9a-f]{10}-template\.wad$/, "a side of ours with its own wad loads that one");
    assert.equal(fs.readFileSync(launched[0], "latin1"), "PWAD-vk");
    const none = await compareTemplate(opts, { uzdoomFrames: () => { throw new Error("no UZDoom at x"); }, engine, take });
    assert.deepEqual(none, { lines: ["FAIL MAP01: no UZDoom at x"], failed: 1 });
  } finally { if (before === undefined) delete process.env.FUACTL_ENGINE; else process.env.FUACTL_ENGINE = before; }
});

// [Doruk-Aksoy] Linux's lighttable pictured its OpenGL and Vulkan sides at whatever tic each reached, and rooms whose light changes every tic differed by up to 50.
test("with no UZDoom side a pinned scenario pictures every side of ours at the same computed tics", async () => {
  const before = process.env.FUACTL_ENGINE;
  process.env.FUACTL_ENGINE = fileURLToPath(import.meta.url);
  const grey = (v) => { const f = path.join(os.tmpdir(), `fua-template-test-${v}.png`); fs.writeFileSync(f, encodePNG(4, 4, Buffer.alloc(48, v))); return f; };
  const vantages = [{ name: "a", at: { x: 1, y: 2 } }, { name: "b", at: { x: 3, y: 4 } }];
  assert.deepEqual(ComputeOursPinnedTics(vantages), { a: PINNED_SETTLE_TICS, b: PINNED_SETTLE_TICS + HOLD_TICS + 3 });
  const taken = [], pins = [], atTics = [];
  const engine = async ({ pinned }, body) => { pins.push(pinned); return body({}); };
  const take = async (c, exe, tag, at, side, tic, atTic) => { taken.push([tag, tic]); atTics.push(atTic); return grey(10); };
  try {
    const opts = { name: "tp", wad: Buffer.from("PWAD"), maps: ["MAP01"], vantages, boxes: { MAP01: { all: { box: [0, 0, 1, 1], ceiling: 2, pair: ["vk", "ogl_vk"] } } }, size: [4, 4],
      sides: [{ name: "vk", commands: ["r_lightmode 0"] }, { name: "ogl_vk", api: "opengl", commands: ["r_lightmode 0"] }] };
    const r = await compareTemplate({ ...opts, pinTics: true }, { uzdoomFrames: () => { throw new Error("no UZDoom asked for"); }, engine, take });
    assert.equal(r.failed, 0);
    const tics = ComputeOursPinnedTics(vantages);
    assert.deepEqual(taken, [["tp_MAP01_a_vk", tics.a], ["tp_MAP01_b_vk", tics.b], ["tp_MAP01_a_ogl_vk", tics.a], ["tp_MAP01_b_ogl_vk", tics.b]]);
    assert.deepEqual([pins, atTics], [[true, true], [["r_lightmode 0"], [], ["r_lightmode 0"], []]], "each side's commands run at the first vantage's tic");
    taken.length = 0;
    await compareTemplate(opts, { uzdoomFrames: () => { throw new Error("no UZDoom asked for"); }, engine, take });
    assert.deepEqual(taken.map((x) => x[1]), [null, null, null, null], "unpinned scenarios are pictured as they stand");
  } finally { if (before === undefined) delete process.env.FUACTL_ENGINE; else process.env.FUACTL_ENGINE = before; }
});

test("a pinned grab pauses, and refuses a map already past its pinned tic", async () => {
  const calls = [];
  const c = { rpc: async (m) => { calls.push(m); return m === "sim.tic" ? { leveltime: 120 } : {}; } };
  await assert.rejects(grab(c, "x.exe", "t_a", { x: 0, y: 0 }, {}, 100), /t_a: the map is at tic 120, past the pinned 100/);
  assert.deepEqual(calls, ["sim.pause", "sim.tic"]);
});

test("a pinned grab holds the whole hold after standing, as UZDoom's handler stands its player the tic its wait starts", async () => {
  const steps = [];
  const c = { waitEvent: async () => {}, onEvent: () => { throw new Error("stop"); }, rpc: async (m, a) => {
    if (m === "sim.tic") return { leveltime: 100 };
    if (m === "sim.step") { steps.push(a.tics); return {}; }
    if (m === "sim.pause" || m === "player.setpos") return {};
    throw new Error("stop");
  } };
  await assert.rejects(grab(c, "x.exe", "t_a", { x: 0, y: 0 }, {}, 100), /stop/);
  assert.deepEqual(steps, [HOLD_TICS]);
});
