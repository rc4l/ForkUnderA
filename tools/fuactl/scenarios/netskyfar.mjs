// [Doruk-Aksoy] Skybox viewpoints a server script turns and slides every tic, near the player, past the snapshot's cull and far past it: exit 0 when every machine of a
// netgame sees each viewpoint's angle and position change about as often as UZDoom, running the same pk3, does, and never holds either longer than MAX_STALL_TICS.
//
// usage:  node scenarios/netskyfar.mjs [--port P]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { acsScripts, AcsScript, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { runUzdoomBesideIn, uzdoomEntered } from "../src/uzdoom.mjs";
import { onSnapshots, addPlayerStarts, drawnRows } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Each viewpoint's room corner, its tid and its name: inside fua_snap_cull_dist (4096), past it, and past fua_csnap_cull_far (6000) by twice.
export const VIEWPOINTS = [
  { name: "near", tid: 11, x0: 2048, y0: 0 },
  { name: "mid", tid: 12, x0: 5120, y0: 1024 },
  { name: "far", tid: 13, x0: 12288, y0: 2048 },
].map((v) => ({ ...v, baseX: v.x0 + 128, y: v.y0 + 256, z: 128 }));
// [Doruk-Aksoy] Per tic the script turns each viewpoint ANGLE_STEP (of 65536 a turn, a quarter of a byte angle) and slides it SLIDE_STEP (fixed, a quarter unit) east, back every SLIDE tics, as slow sky spins and drifts do.
export const ANGLE_STEP = 64, SLIDE_STEP = 16384, SLIDE = 256;
// [Doruk-Aksoy] The parts of a pose judged apart, since a wire may round one and not the other.
export const PARTS = ["angle", "x"];
// [Doruk-Aksoy] Tics sampled on each machine and logged by UZDoom, after SETTLE_TICS.
export const SAMPLE_TICS = 105, SETTLE_TICS = 35;
// [Doruk-Aksoy] A machine passes with at least MIN_SHARE of UZDoom's changing tics and no pose held past MAX_STALL_TICS, the gap snapshot smoothing bridges.
export const MIN_SHARE = 0.5, MAX_STALL_TICS = 4;
// [MGOOOOOO] The tics a slide takes to cross a whole unit, which is how often a wire that carries no less can move it.
export const UNIT_TICS = 65536 / SLIDE_STEP;
// [Doruk-Aksoy] The sky room's SkyPicker names the far viewpoint, so the sky the player sees is the one farthest away.
export const PICKED = 13;
// [Doruk-Aksoy] The p-code acs.mjs does not name.
const MULTIPLY = 16;
export const LOG_SCRIPT = 2;
const STRINGS = ["skypose ", " "];

// [Doruk-Aksoy] Script 1 (OPEN): every tic, each viewpoint's angle k * ANGLE_STEP and x baseX + (k % SLIDE) * SLIDE_STEP, k counting tics.
export function moverWords(at = 0) {
  const s = new AcsScript().emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0).label("loop");
  for (const v of VIEWPOINTS) {
    s.emit(PCD.PUSHNUMBER, v.tid, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, ANGLE_STEP, MULTIPLY, PCD.PUSHNUMBER, 65536, PCD.MODULUS, PCD.SETACTORANGLE);
    s.emit(PCD.PUSHNUMBER, v.tid, PCD.PUSHNUMBER, v.baseX * 65536, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, SLIDE, PCD.MODULUS, PCD.PUSHNUMBER, SLIDE_STEP, MULTIPLY, PCD.ADD,
      PCD.PUSHNUMBER, v.y * 65536, PCD.PUSHNUMBER, v.z * 65536, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP);
  }
  s.emit(PCD.INCSCRIPTVAR, 0, PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "loop");
  return s.words(at);
}

// [Doruk-Aksoy] Script 2 (closed, puked on UZDoom): SAMPLE_TICS tics of "skypose <tic> <tid> <angle> <x>", one line a viewpoint, angle and x as ACS reads them.
export function loggerWords(at = 0) {
  const s = new AcsScript().emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0).label("loop");
  for (const v of VIEWPOINTS) {
    s.emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, PCD.PUSHSCRIPTVAR, 0, PCD.PRINTNUMBER);
    for (const read of [[], [PCD.GETACTORANGLE], [PCD.GETACTORX]]) s.emit(PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, PCD.PUSHNUMBER, v.tid, ...read, PCD.PRINTNUMBER);
    s.emit(PCD.ENDLOG);
  }
  s.emit(PCD.INCSCRIPTVAR, 0, PCD.DELAYDIRECT, 1, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, SAMPLE_TICS, PCD.LT).jump(PCD.IFGOTO, "loop").emit(PCD.TERMINATE);
  return s.words(at);
}

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 64], [128, 448], [192, 256]]);
  m.thing({ x: 512, y: 256, angle: 0, type: THING.SkyPicker, arg0: PICKED });
  for (const v of VIEWPOINTS) {
    m.room(v.x0, v.y0, v.x0 + 512, v.y0 + 512, { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 },
      () => ({ side: { texturemiddle: "BRICK1" } }));
    m.thing({ x: v.baseX, y: v.y, height: v.z, angle: 0, type: THING.SkyViewpoint, id: v.tid });
  }
  return m;
}

export function buildPk3() {
  const behavior = acsScripts([{ code: (at) => moverWords(at), number: 1 }, { code: (at) => loggerWords(at), open: false, number: LOG_SCRIPT }], STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior })) },
    { name: "mapinfo.txt", data: `map MAP01 "Far skyboxes"\n{\n}\n` },
  ]);
}

// [Doruk-Aksoy] How often one viewpoint's pose changed, from samples [{ tic, key }] in tic order: the share of sampled tic-to-tic steps that changed it, the longest
// run of tics one pose was held, how many steps were sampled, and the span; a step over a skipped tic says nothing about one tic, so only adjacent tics count.
export function poseStats(samples) {
  let steps = 0, changed = 0, stall = 0, since = samples.length ? samples[0].tic : 0;
  for (let i = 1; i < samples.length; i++) {
    const moved = samples[i].key !== samples[i - 1].key;
    if (samples[i].tic - samples[i - 1].tic === 1) { steps++; if (moved) changed++; }
    if (moved) { stall = Math.max(stall, samples[i - 1].tic - since + 1); since = samples[i].tic; }
  }
  if (samples.length) stall = Math.max(stall, samples[samples.length - 1].tic - since + 1);
  const span = samples.length ? samples[samples.length - 1].tic - samples[0].tic : 0;
  return { share: steps ? changed / steps : 0, stall, steps, span };
}

// [Doruk-Aksoy] poseStats of each part of samples [{ tic, angle, x }], by part.
export const partStats = (samples) => Object.fromEntries(PARTS.map((p) => [p, poseStats(samples.map((s) => ({ tic: s.tic, key: s[p] })))]));

// [Doruk-Aksoy] UZDoom's log as samples by tid: each "skypose" line's tic, angle and x.
export function parseUzdoomLog(log) {
  const byTid = new Map();
  for (const line of log.split(/\r?\n/)) {
    const m = /^skypose (\d+) (\d+) (-?\d+) (-?\d+)/.exec(line.trim());
    if (!m) continue;
    const tid = Number(m[2]);
    if (!byTid.has(tid)) byTid.set(tid, []);
    byTid.get(tid).push({ tic: Number(m[1]), angle: m[3], x: m[4] });
  }
  return byTid;
}

// [Doruk-Aksoy] The viewpoint a world.actors row is, by the y it alone stands on, or undefined.
export const viewpointOf = (row) => VIEWPOINTS.find((v) => Math.abs(row.y - v.y) < 1);

// [Doruk-Aksoy] One sample's rows as poses { angle, x } by tid, and how many rows each viewpoint had, as the renderer draws one of them.
export function keysOf(rows) {
  const keys = new Map(), counts = new Map();
  for (const r of rows || []) {
    if (r.c !== "SkyViewpoint") continue;
    const v = viewpointOf(r);
    if (!v) continue;
    counts.set(v.tid, (counts.get(v.tid) || 0) + 1);
    if (!keys.has(v.tid) || r.mirror) keys.set(v.tid, { angle: r.angle.toFixed(4), x: r.x.toFixed(4) });
  }
  return { keys, counts };
}

// [Doruk-Aksoy] statsFaults for each part of one viewpoint, `reference` UZDoom's partStats or null.
export const partFaults = (name, stats, reference) => PARTS.flatMap((p) => statsFaults(`${name} ${p}`, stats[p], reference && reference[p]));

// [Doruk-Aksoy] What is wrong with one part of a machine's viewpoint against UZDoom's, or an empty list.
export function statsFaults(name, stats, reference) {
  const faults = [];
  if (stats.steps < SAMPLE_TICS / 2) faults.push(`${name}: only ${stats.steps} tic-to-tic steps sampled`);
  const coarse = !!reference && stats.share < MIN_SHARE * reference.share;
  if (coarse) faults.push(`${name}: changed on ${pct(stats.share)} of tics, under ${pct(MIN_SHARE)} of UZDoom's ${pct(reference.share)}`);
  // [MGOOOOOO] One that fails its share already moves in whole units, so only a hold beyond such a step says that it stands still.
  const limit = MAX_STALL_TICS + (coarse ? UNIT_TICS : 0);
  if (stats.stall > limit) faults.push(`${name}: held one pose ${stats.stall} tics, over ${limit}`);
  return faults;
}

const pct = (f) => `${Math.round(f * 100)}%`;
// [Doruk-Aksoy] One viewpoint's numbers as a line part: each part's updates a second and its longest hold in tics.
export const describe = (name, stats) => `${name} ${PARTS.map((p) => `${p} ${(stats[p].share * 35).toFixed(1)}/s hold ${stats[p].stall}`).join(", ")}`;

// [Doruk-Aksoy] UZDoom on the same pk3: the logger puked once the map settles, its lines judged as a reference; { line, failed, reference } with reference by tid.
export async function uzdoomSide({ run = runUzdoomBesideIn } = {}) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "netskyfar-uzdoom-"));
  const file = path.join(dir, "netskyfar.pk3");
  fs.writeFileSync(file, buildPk3());
  let log = "";
  try {
    log = (await run({ pk3: file, map: "MAP01", chain: `wait ${SETTLE_TICS};puke ${LOG_SCRIPT};wait ${SAMPLE_TICS + 35};quit`, dir, backend: "gl" })).log;
  } catch (e) {
    return { line: `FAIL UZDoom: ${e.message}`, failed: 1, reference: null };
  }
  if (!uzdoomEntered(log, "MAP01")) return { line: `FAIL UZDoom: never entered MAP01 (${dir})`, failed: 1, reference: null };
  const byTid = parseUzdoomLog(log);
  const reference = new Map(), parts = [], faults = [];
  for (const v of VIEWPOINTS) {
    const s = partStats(byTid.get(v.tid) || []);
    reference.set(v.tid, s);
    parts.push(describe(v.name, s));
    faults.push(...partFaults(v.name, s, null));
    if (PARTS.some((p) => s[p].share === 0)) faults.push(`${v.name}: never moved, so the script did not run`);
  }
  return faults.length ? { line: `FAIL UZDoom: ${faults.join("; ")} (${dir})`, failed: 1, reference }
    : { line: `PASS UZDoom: ${parts.join("; ")}`, failed: 0, reference };
}

// [Doruk-Aksoy] Every tic one machine runs for SAMPLE_TICS, polled as fast as the bridge answers, the first answer for a tic kept.
export async function sampleMachine(c) {
  const byTid = new Map(VIEWPOINTS.map((v) => [v.tid, []]));
  const extra = new Map();
  let first = null, last = null;
  const deadline = Date.now() + 30000;
  while (Date.now() < deadline) {
    const res = await c.rpc("world.actors", { all: true, mirrors: true });
    if (!res || res.tic === undefined) continue;
    if (first === null) first = res.tic;
    if (res.tic !== last) {
      last = res.tic;
      const { keys, counts } = keysOf(drawnRows(res.actors));
      for (const [tid, pose] of keys) byTid.get(tid).push({ tic: res.tic, ...pose });
      for (const [tid, n] of counts) if (n > 1) extra.set(tid, n);
    }
    if (res.tic - first >= SAMPLE_TICS) break;
    await new Promise((r) => setTimeout(r, 4));
  }
  return { byTid, extra };
}

// [Doruk-Aksoy] Each machine's numbers per viewpoint against UZDoom's.
// [MGOOOOOO] A line for each fault, since the known-failure list goes by how a line starts and would take a new fault that shares one for the known one.
export function judgeMachine(name, { byTid, extra }, reference) {
  const parts = [], lines = [];
  for (const v of VIEWPOINTS) {
    const samples = byTid.get(v.tid);
    if (!samples.length) { lines.push(`FAIL ${name}: ${v.name}: no SkyViewpoint row`); continue; }
    const s = partStats(samples), numbers = describe(v.name, s);
    parts.push(numbers);
    lines.push(...partFaults(v.name, s, reference && reference.get(v.tid)).map((f) => `FAIL ${name}: ${f} [${numbers}]`));
    if (extra.has(v.tid)) lines.push(`FAIL ${name}: ${v.name}: ${extra.get(v.tid)} rows`);
  }
  return lines.length ? { lines, failed: 1 } : { lines: [`PASS ${name}: ${parts.join("; ")}`], failed: 0 };
}

export async function judgeNetplay(set, label, reference) {
  const lines = [];
  let failed = 0;
  await cap.waitTics(set.server.c, SETTLE_TICS);
  for (const inst of [{ c: set.server.c, role: "server", player: -1 }, ...set.clients]) {
    const r = judgeMachine(`${label} ${inst.role}${inst.player >= 0 ? ` player ${inst.player}` : ""}`, await sampleMachine(inst.c), reference);
    lines.push(...r.lines);
    failed += r.failed;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] The snapshot netcode at level 3, on a LAN and at 100 ms.
export const CONFIGS = onSnapshots([
  { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } },
  { name: "snap3-ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { fua_snap_nolegacy: 3 } },
]);

// [Doruk-Aksoy] UZDoom first, whose numbers every machine of each netgame is held to.
export async function compareWithUzdoom(opts, { uzdoom = uzdoomSide, online = compareNetplay } = {}) {
  const uz = await uzdoom();
  const net = await online({ ...opts, judgeNetplay: (set, label) => judgeNetplay(set, label, uz.reference) });
  return { lines: [uz.line, ...net.lines], failed: uz.failed + net.failed };
}
compareWithUzdoom.netgame = compareWithUzdoom.besideOthers = compareWithUzdoom.judgedAlone = true;

runScenarioIfMain(import.meta.url, () => ({ name: "netskyfar", wad: buildPk3(), maps: ["MAP01"], configs: CONFIGS }), compareWithUzdoom);
