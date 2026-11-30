// [Doruk-Aksoy] fua_SetActorOrigin and fua_SetActorSize (features/acs-position): exit 0 when the origin moves an actor into another whatever is there
// (SetActorPosition refusing the same move), answers 0 for TESTFIT where it doesn't fit and for no actor, keeps a moved actor sliding while NOINTERP snaps it,
// and the size refuses a resize into a wall with testpos, keeps a negative dimension and sets the rest.
//
// usage:  node scenarios/acsposition.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, ACSF, PCD, SCRIPT, callFunc, AcsScript } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

export const STRINGS = ["position", " ", "moved"];
const fixed = (v) => Math.round(v * 65536);
export const ORIGIN = { TESTFIT: 1, NOINTERP: 2 };
const APROP = { Height: 35, Radius: 36 };

// [Doruk-Aksoy] The barrels by tid: a blocker, the one moved onto it, one sliding and one snapping each tic, and one resized by the east wall.
export const BARREL = { blocker: 21, mover: 22, glide: 23, snap: 24, sized: 25 };
export const AT = { blocker: [300, 100], mover: [300, 300], glide: [500, 100], snap: [500, 300], sized: [990, 256] };
// [Doruk-Aksoy] How far the sliding and snapping barrels move a tic, and for how many tics.
export const STEP = 4, STEPS = 60;

const handle = (tid) => callFunc(ACSF.fua_GetActorHandle, [tid]);
const origin = (tid, [x, y], flags) => callFunc(ACSF.fua_SetActorOrigin, [handle(tid), fixed(x), fixed(y), 0, ...(flags === undefined ? [] : [flags])]);
const size = (tid, r, h, testpos) => callFunc(ACSF.fua_SetActorSize, [handle(tid), fixed(r), fixed(h), ...(testpos === undefined ? [] : [testpos])]);
const prop = (tid, p) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, p, PCD.GETACTORPROPERTY];
const setPosition = (tid, [x, y]) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, fixed(x), PCD.PUSHNUMBER, fixed(y), PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION];

// [Doruk-Aksoy] Script 1's checks, in order, each one value logged, with what it should be.
export const CHECKS = [
  { what: "fua_SetActorOrigin onto the blocker with TESTFIT", words: origin(BARREL.mover, AT.blocker, ORIGIN.TESTFIT), want: 0 },
  { what: "fua_SetActorOrigin back to its own spot", words: origin(BARREL.mover, AT.mover), want: 1 },
  { what: "SetActorPosition onto the blocker", words: setPosition(BARREL.mover, AT.blocker), want: 0 },
  { what: "fua_SetActorOrigin onto the blocker, forced", words: origin(BARREL.mover, AT.blocker), want: 1 },
  { what: "fua_SetActorOrigin with no actor", words: callFunc(ACSF.fua_SetActorOrigin, [0, 0, 0, 0]), want: 0 },
  { what: "fua_SetActorSize into the wall with testpos", words: size(BARREL.sized, 200, -1, 1), want: 0 },
  { what: "the radius after the refused resize", words: prop(BARREL.sized, APROP.Radius), want: fixed(10) },
  { what: "fua_SetActorSize to 4 by 8", words: size(BARREL.sized, 4, 8), want: 1 },
  { what: "fua_SetActorSize keeping the radius", words: size(BARREL.sized, -1, 12), want: 1 },
  { what: "the radius after", words: prop(BARREL.sized, APROP.Radius), want: fixed(4) },
  { what: "the height after", words: prop(BARREL.sized, APROP.Height), want: fixed(12) },
  { what: "fua_SetActorSize with no actor", words: callFunc(ACSF.fua_SetActorSize, [0, fixed(4), fixed(4)]), want: 0 },
];

export function buildScript() {
  return [PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING,
    ...CHECKS.flatMap((c) => [PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, ...c.words, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 2: STEPS tics of moving the sliding barrel and the snapping one STEP units east, a tic apart.
export function moveScript(start = 0) {
  const east = (tid, flags) => callFunc(ACSF.fua_SetActorOrigin, [handle(tid), [PCD.PUSHNUMBER, tid, PCD.GETACTORX, PCD.PUSHNUMBER, fixed(STEP), PCD.ADD],
    [PCD.PUSHNUMBER, tid, PCD.GETACTORY], [PCD.PUSHNUMBER, tid, PCD.GETACTORZ], flags]);
  const s = new AcsScript();
  s.emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0).label("tic")
    .emit(...east(BARREL.glide, 0), PCD.DROP, ...east(BARREL.snap, ORIGIN.NOINTERP), PCD.DROP, PCD.DELAYDIRECT, 1,
      PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, STEPS, PCD.LT).jump(PCD.IFGOTO, "tic")
    .emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 2, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE);
  return s.words(start);
}

export function buildPositionMap(withMap = () => {}) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  for (const [name, tid] of Object.entries(BARREL)) m.thing({ x: AT[name][0], y: AT[name][1], angle: 0, type: THING.ExplosiveBarrel, id: tid });
  withMap(m);
  return m;
}

export function buildPositionWad({ withScripts = (s) => s, withMap } = {}) {
  const scripts = [{ code: moveScript(0), type: SCRIPT.CLOSED, number: 2 }, { code: buildScript(), type: SCRIPT.CLOSED, number: 1 }];
  return wad(mapLumps("MAP01", buildPositionMap(withMap), { behavior: acsScripts(withScripts(scripts), STRINGS) }));
}

// [Doruk-Aksoy] Script 1's logged values, or null.
export function parsePosition(log) {
  const m = /position((?: -?\d+)+)/.exec(String(log));
  return m ? m[1].trim().split(" ").map(Number) : null;
}

export function judgeChecks(log) {
  const got = parsePosition(log);
  if (!got) return [`script 1 logged nothing (${String(log).trim().slice(0, 120)})`];
  return CHECKS.flatMap((c, i) => (got[i] === c.want ? [] : [`${c.what} is ${got[i]}, not ${c.want}`]));
}

// [Doruk-Aksoy] The row world.actors lists at `[x, y]`.
export const rowAt = (rows, [x, y]) => (rows || []).find((r) => r.c === "ExplosiveBarrel" && Math.abs(r.x - x) < 0.01 && Math.abs(r.y - y) < 0.01);

// [Doruk-Aksoy] What is wrong with the barrels after script 1: the mover on the blocker's spot beside it, the resized one 4 by 12.
export function judgeAfterChecks(rows) {
  const faults = [];
  // [Doruk-Aksoy] Barrels only: a barrel's dynamic lights stand on its spot too.
  const onBlocker = (rows || []).filter((r) => r.c === "ExplosiveBarrel" && Math.abs(r.x - AT.blocker[0]) < 0.01 && Math.abs(r.y - AT.blocker[1]) < 0.01);
  if (onBlocker.length !== 2) faults.push(`${onBlocker.length} barrels on the blocker's spot, not the blocker and the forced one`);
  const sized = rowAt(rows, AT.sized);
  if (!sized) faults.push("no resized barrel");
  else if (sized.rad !== 4 || sized.hgt !== 12) faults.push(`the resized barrel is ${sized.rad} by ${sized.hgt}, not 4 by 12`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with samples of the two movers during script 2, each { glide, snap } a world.actors row: the snapping one never between
// places, the sliding one now and then a step behind where it is drawn to.
export function judgeMotion(samples) {
  const moving = samples.filter((s) => s.glide && s.snap);
  if (moving.length < 5) return [`only ${moving.length} samples of the moving barrels`];
  const faults = [];
  if (moving.some((s) => s.snap.x !== s.snap.px)) faults.push("the snapping barrel slid");
  if (!moving.some((s) => Math.abs(s.glide.x - s.glide.px - STEP) < 0.01)) faults.push(`the sliding barrel never slid its ${STEP}-unit step`);
  return faults;
}

// [Doruk-Aksoy] world.actors while script 2 runs, each sample the two movers found by their y and nearness to their start.
export async function sampleMotion(read, deps = {}) {
  const { waitTics = async () => {} } = deps;
  const samples = [];
  for (let i = 0; i < 12; i++) {
    await waitTics(3);
    const rows = (await read()) || [];
    const mover = (y, x0) => rows.find((r) => Math.abs(r.y - y) < 0.01 && r.x > x0 - 0.01 && r.x <= x0 + STEP * STEPS + 0.01 && r.c === "ExplosiveBarrel");
    samples.push({ glide: mover(AT.glide[1], AT.glide[0]), snap: mover(AT.snap[1], AT.snap[0]) });
  }
  return samples;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const read = async () => (await c.rpc("world.actors", {}).catch(() => null))?.actors;
  const faults = judgeChecks(await cap.exec(c, "puke 1", { quietMs: 300 }));
  faults.push(...judgeAfterChecks(await read()));
  await cap.exec(c, "puke 2", { quietMs: 50 });
  faults.push(...judgeMotion(await sampleMotion(read, { waitTics: (n) => cap.waitTics(c, n) })));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CHECKS.length} checks: the origin moves whatever is there and answers TESTFIT, SetActorPosition refuses, a moving barrel slides and NOINTERP snaps it, and the size refuses the wall, keeps -1 and sets the rest`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "acsposition", wad: buildPositionWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
