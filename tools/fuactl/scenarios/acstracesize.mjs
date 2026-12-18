// [Doruk-Aksoy] Thick ACS traces (features/acs-traces, fua_TracerSize): exit 0 when a tracer with a size meets every imp whose box is within its radius
// of the centre line once and in order with TR_HitOffset, the same set at 45 degrees (round corners, where square ones would reach the 40-unit imp), no imp
// hidden behind a pillar beside the line, a floating Cacodemon 40 above the line with a half-height of 48 and not 24, fua_LineTrace's first actor by
// the pad, walls only where the centre line meets them, refused sizes, and a size kept across a savegame.
//
// usage:  node scenarios/acstracesize.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { logged } from "./acshandles.mjs";
import { FN as TRACE_FN, TR as TRACE_TR, TRF, HIT, KIND, ACT, FQ, fits } from "./acstraces.mjs";

export const FN = { ...TRACE_FN, TracerSize: 24062 };
export const TR = { ...TRACE_TR, HitOffset: 21, HitOffsetZ: 22 };
const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const CACODEMON = 3005;
const TAGS = ["a1", "d1", "p1", "h1", "l1", "z1", "v1", "v2"];
const STRINGS = [...TAGS, " ", "tid"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
// [Doruk-Aksoy] The imps by their boxes' gap from the line: the corridor's, the diagonal's, and the pillar room's hidden and open ones; the Cacodemon.
export const TID = { A0: 40, A20: 41, A40: 42, A80: 43, D0: 50, D20: 51, D40: 52, D80: 53, HIDDEN: 60, OPEN: 61, CACO: 70 };
const LINE_TAG = { A: 5, C: 6 };
const G = { T: 0, RESUME: 1 };

const fx = (n) => Math.round(n * 65536);
const fn = (name, ...args) => callFunc(FN[name], args);
const run = (...calls) => calls.flatMap((c) => [...c, PCD.DROP]);
const tr = (t, prop, ...hit) => fn("TraceResult", t, TR[prop], ...hit);
const tidOf = (h) => fn("GetField", h, S.tid);
const size = (t, ...s) => fn("TracerSize", t, ...s.map(fx));
// [Doruk-Aksoy] Every shootable actor recorded, the first wall or plane kept and stopped at.
const shootables = (t) => run(fn("TracerClear", t), fn("TraceRule", t, KIND.ACTOR, ACT.RECORD, FQ.SHOOTABLE), fn("TraceRule", t, KIND.ACTOR, ACT.SKIP),
  fn("TraceRule", t, KIND.ANY, ACT.STOP));
const trace = (t, { x, y, z = 32, dx = 1, dy = 0, dist = 4000 }) => fn("Trace", t, fx(x), fx(y), fx(z), fx(dx), fx(dy), 0, fx(dist));
// [Doruk-Aksoy] The rules and a size set, then the trace's hit count.
const sized = (t, lane, ...s) => [...shootables(t), ...run(size(t, ...s)), ...trace(t, lane)];

// [Doruk-Aksoy] The corridor along y 200, the 45-degree lane from (100, 1100), the pillar room along y 4200 and the Cacodemon's along y 5200.
const A = { x: 100, y: 200 }, D = { x: 100, y: 1100, dy: 1, dist: 2400 }, C = { x: 100, y: 4200 }, H = { x: 100, y: 5200, dist: 1000 };
// [Doruk-Aksoy] A point `along` the diagonal lane and `across` it, left of the way it heads for positive.
const diag = (along, across) => ({ x: D.x + along - across / Math.SQRT2, y: D.y + along + across / Math.SQRT2 });

export function buildMap() {
  const m = new UdmfMap();
  const ix = {};
  const tagged = (tag) => (edge) => ({ side: { texturemiddle: "STARTAN2" }, line: edge === "east" ? { id: tag } : {} });
  const corridor = m.room(0, 0, 2048, 512, ROOM, tagged(LINE_TAG.A));
  m.room(0, 1000, 2048, 3048, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const pillars = m.room(0, 4000, 2048, 4400, ROOM, tagged(LINE_TAG.C));
  // [Doruk-Aksoy] A closed sector 6 to 24 units north of the line, between it and the hidden imp.
  m.block(1000, 4206, 1300, 4224, { ...ROOM, heightceiling: 0 }, pillars);
  m.room(0, 5000, 1024, 5400, { ...ROOM, heightceiling: 512 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.room(3000, 0, 3256, 256, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  ix.aEast = m.lines.findIndex((l) => l.id === LINE_TAG.A);
  ix.cEast = m.lines.findIndex((l) => l.id === LINE_TAG.C);
  ix.corridor = corridor;
  m.thing({ x: 3128, y: 128, angle: 0, type: 1 });
  // [Doruk-Aksoy] Imps 20 in radius, boxes 0, 20, 40 and 80 from the corridor's line, deaf and facing away from it.
  const imp = (x, y, id) => m.thing({ x, y, angle: 0, type: THING.DoomImp, id, ambush: true });
  imp(600, 200, TID.A0);
  imp(900, 240, TID.A20);
  imp(1200, 140, TID.A40);
  imp(1500, 300, TID.A80);
  // [Doruk-Aksoy] On the diagonal a box's nearest corner is its centre's distance less 20 times root 2.
  [[400, 0, TID.D0], [800, 20, TID.D20], [1200, -40, TID.D40], [1600, 80, TID.D80]].forEach(([along, gap, id]) => {
    const p = diag(along, gap === 0 ? 0 : Math.sign(gap) * (Math.abs(gap) + 20 * Math.SQRT2));
    imp(p.x, p.y, id);
  });
  imp(1150, 4246, TID.HIDDEN);
  imp(1700, 4246, TID.OPEN);
  // [Doruk-Aksoy] A Cacodemon floats where it is put: its bottom 40 above the line at z 32.
  m.thing({ x: 600, y: 5200, height: 72, angle: 0, type: CACODEMON, id: TID.CACO, ambush: true });
  return { m, ix };
}
const { ix } = buildMap();

const t = [PCD.PUSHGLOBALVAR, G.T];
// [Doruk-Aksoy] Each script's checks, as [words, want], a want of [value, slack] allowing that much either way.
const CHECKS = {
  // [Doruk-Aksoy] The corridor: a line meets the imp on it and the east wall; a radius of 32 also the one 20 away, beside it, and nothing further.
  a1: [
    [sized(t, A, 0), 2], [tidOf(tr(t, "HitActor", 0)), TID.A0], [tr(t, "HitOffset", 0), 0], [tr(t, "HitLine", 1), ix.aEast],
    [sized(t, A, 32), 3], [tidOf(tr(t, "HitActor", 0)), TID.A0], [tidOf(tr(t, "HitActor", 1)), TID.A20],
    [tr(t, "HitOffset", 0), 0], [tr(t, "HitOffset", 1), [fx(20), 2]], [tr(t, "HitOffsetZ", 1), 0],
    // [Doruk-Aksoy] Met where the pad's round corner first touches it, on the line: 880 less root(32^2 - 20^2), within a 16.16 fraction of the 4000-unit trace.
    [tr(t, "HitX", 1), [fx(880 - Math.sqrt(32 * 32 - 20 * 20)), fx(0.1)]], [tr(t, "HitY", 1), fx(200)],
    [tr(t, "HitType", 2), HIT.WALL], [tr(t, "HitLine", 2), ix.aEast], [tr(t, "HitX", 2), [fx(2048), fx(0.1)]],
    [sized(t, A, 64), 4], [tidOf(tr(t, "HitActor", 2)), TID.A40], [tr(t, "HitOffset", 2), [fx(40), 2]],
  ],
  // [Doruk-Aksoy] At 45 degrees the same imps by their boxes' gaps; a square pad would reach 45 at a corner, taking in the one 40 away.
  d1: [
    [sized(t, D, 0), 1], [tidOf(tr(t, "HitActor", 0)), TID.D0],
    [sized(t, D, 32), 2], [tidOf(tr(t, "HitActor", 1)), TID.D20], [tr(t, "HitOffset", 1), [fx(20), fx(0.05)]],
    [sized(t, D, 42), 3], [tidOf(tr(t, "HitActor", 2)), TID.D40],
  ],
  // [Doruk-Aksoy] The pillar beside the line hides the imp behind it from the line and stops nothing; the imp in the open as far away is met.
  p1: [
    [sized(t, C, 0), 1], [tr(t, "HitLine", 0), ix.cEast],
    [sized(t, C, 40), 2], [tidOf(tr(t, "HitActor", 0)), TID.OPEN], [tr(t, "HitOffset", 0), [fx(26), 2]], [tr(t, "HitLine", 1), ix.cEast],
  ],
  // [Doruk-Aksoy] The Cacodemon 40 above the line: a half-height of 48 meets it, 24 doesn't, and a radius of 32 alone is a half-height of 32.
  h1: [
    [sized(t, H, 0, 48), 2], [tidOf(tr(t, "HitActor", 0)), TID.CACO], [tr(t, "HitOffsetZ", 0), [fx(40), 2]], [tr(t, "HitOffset", 0), 0],
    [sized(t, H, 0, 24), 1], [sized(t, H, 32), 1], [sized(t, H, 0), 1],
  ],
  // [Doruk-Aksoy] fua_LineTrace past the corridor's first imp: a line goes on to the wall, a radius of 32 stops at the imp beside it.
  l1: [
    [[...run(size(t, 0)), ...fn("LineTrace", t, 0, 0, fx(4000), 0, TRF.ABSPOSITION, fx(32), fx(700), fx(200))], HIT.WALL],
    [[...run(size(t, 32)), ...fn("LineTrace", t, 0, 0, fx(4000), 0, TRF.ABSPOSITION, fx(32), fx(700), fx(200))], HIT.ACTOR],
    [tidOf(tr(t, "HitActor")), TID.A20], [tr(t, "HitOffset"), [fx(20), 2]],
  ],
  // [Doruk-Aksoy] Sizes below 0 or past 256, and an unknown tracer, are refused; 256 itself is taken.
  z1: [[size(t, -1), 0], [size(t, 257), 0], [size(t, 1, -1), 0], [size(t, 1, 257), 0], [fn("TracerSize", 999999, fx(1)), 0], [size(t, 256), 1],
    [size(t, 0), 1]],
};

function logWords(tag, values) {
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
    ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG];
}
const traced = (tag) => [...fn("TracerCreate"), PCD.ASSIGNGLOBALVAR, G.T, ...logWords(tag, CHECKS[tag].map(([w]) => w)), PCD.TERMINATE];
const SCRIPTS = { 1: traced("a1"), 2: traced("d1"), 3: traced("p1"), 4: traced("h1"), 5: traced("l1"), 6: traced("z1"),
  7: [PCD.PUSHNUMBER, 1, PCD.ASSIGNGLOBALVAR, G.RESUME, PCD.TERMINATE] };

// [Doruk-Aksoy] Script 20 gives a tracer rules and a size, waits across a savegame, then traces the corridor with it; it goes first in the lump so its offsets start at 0.
function waitingScript() {
  const s = new AcsScript();
  const w = [PCD.PUSHSCRIPTVAR, 0];
  s.emit(...fn("TracerCreate"), PCD.ASSIGNSCRIPTVAR, 0, ...shootables(w), ...logWords("v1", [size(w, 32)]));
  s.label("wait").emit(PCD.PUSHGLOBALVAR, G.RESUME).jump(PCD.IFGOTO, "done").emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "wait");
  s.label("done").emit(...logWords("v2", [trace(w, A), tidOf(tr(w, "HitActor", 1))]), PCD.TERMINATE);
  return s.words(0);
}

export function buildPk3() {
  const scripts = [{ code: waitingScript(), type: SCRIPT.CLOSED, number: 20 },
    ...Object.entries(SCRIPTS).map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number: Number(number) }))];
  const { m } = buildMap();
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) }]);
}

export const WANT = { ...Object.fromEntries(Object.entries(CHECKS).map(([tag, checks]) => [tag, checks.map(([, w]) => w)])), v1: [1], v2: [3, TID.A20] };

export function judge(logs) {
  const faults = [];
  for (const [tag, values] of Object.entries(WANT)) {
    const got = logged(logs[tag], tag);
    if (!got) { faults.push(`script ${tag} logged nothing (${String(logs[tag]).trim().slice(0, 100)})`); continue; }
    values.forEach((w, i) => { if (!fits(got[i], w)) faults.push(`${tag}[${i}] is ${got[i]}, not ${JSON.stringify(w)}`); });
  }
  return faults;
}

// [Doruk-Aksoy] A locked launch comes up without monsters unless asked.
const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

async function judgeLaunch(c, inst, label) {
  const exec = (text) => cap.exec(c, text, { quietMs: 400 });
  const enter = async (command) => {
    await exec(command);
    await cap.waitInLevel(c, undefined, { pressThrough: true });
    await cap.waitTics(c, 5);
  };
  await cap.waitTics(c, 10);
  const logs = {};
  for (const [n, tag] of [[1, "a1"], [2, "d1"], [3, "p1"], [4, "h1"], [5, "l1"], [6, "z1"]]) logs[tag] = await exec(`puke ${n}`);
  logs.v1 = await exec("puke 20");
  await exec("save fuactl_acstracesize.zds");
  await cap.waitTics(c, 10);
  await enter("map MAP01");
  await enter("load fuactl_acstracesize.zds");
  logs.v2 = await exec("puke 7");
  const faults = judge(logs);
  const count = Object.values(WANT).reduce((n, v) => n + v.length, 0);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${count} thick-trace values right: imps met by their boxes' gaps once and in order, the same at 45 degrees, none behind a pillar, a Cacodemon by the half-height, the first actor of a thick fua_LineTrace, walls by the centre line, refused sizes, and a size kept across a savegame`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "acstracesize", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
