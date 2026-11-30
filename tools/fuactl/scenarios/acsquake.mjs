// [Doruk-Aksoy] QuakeEx's arguments 12 to 18 and UZDoom's flags (features/quake): exit 0 when a quake holds every argument script 1 gave it,
// a push is half the intensity as UZDoom's (ours threw players at the speed limit), QF_AFFECTACTORS kills a barrel by the quake's own damage
// while a quake without it and a QF_SHAKEONLY one hurt none, and a quake's roll turns the view while it runs and not after.
//
// usage:  node scenarios/acsquake.mjs
//         node scenarios/acsquake.mjs --uzdoom     UZDoom (FUACTL_UZDOOM): the same push and barrels, the reference
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, ACSF, PCD, SCRIPT, callFunc, AcsScript } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import * as cap from "../src/capture.mjs";

export const STRINGS = ["", "vel", " ", "status"];
const S = { none: 0, vel: 1, space: 2, status: 3 };
const fixed = (v) => Math.round(v * 65536);
export const QF = { WAVE: 0x20, THREE_D: 0x40, GROUNDONLY: 0x80, AFFECTACTORS: 0x100, SHAKEONLY: 0x200 };
const APROP_HEALTH = 0;
const MAPSPOT = 9001;

// [Doruk-Aksoy] Script 1's quake on the player, every argument set, and what the quake should then hold.
export const FULL = { intensity: [2, 1, 0], duration: 70, damrad: 0, tremrad: 640, flags: QF.WAVE | QF.THREE_D | QF.GROUNDONLY, wave: [1, 2, 0.5],
  falloff: 128, highpoint: 20, roll: 3, rollwave: 1.5, damagemul: 2, thrustmul: 0.25, damage: 5 };

// [Doruk-Aksoy] Spots the barrel quakes centre on and the barrels around them: one 64 units off each, and one well out of the first's radius.
export const SPOT = { affect: 40, plain: 41, shake: 42 };
export const BARREL = { hit: 31, far: 32, plain: 33, shaken: 34 };
export const AT = { affect: [500, 128], hit: [564, 128], far: [820, 128], plain: [500, 384], plainBarrel: [564, 384], shake: [260, 450], shaken: [324, 450] };
// [Doruk-Aksoy] Script 2's quake: one tic of intensity 3 on the player, so a single push of 1.5, half the intensity.
export const PUSH = { intensity: 3, samples: 6 };

export const quakeEx = (tid, q) => callFunc(ACSF.QuakeEx, [tid, ...q.intensity, q.duration, q.damrad, q.tremrad, S.none, q.flags, ...q.wave.map(fixed),
  q.falloff, q.highpoint, fixed(q.roll), fixed(q.rollwave), fixed(q.damagemul), fixed(q.thrustmul), q.damage]);
const plain = (over) => ({ intensity: [1, 1, 0], duration: 105, damrad: 128, tremrad: 128, flags: 0, wave: [1, 1, 1], falloff: 0, highpoint: 0, roll: 0,
  rollwave: 0, damagemul: 1, thrustmul: 0.5, damage: 100, ...over });

export const SCRIPT_FULL = [...quakeEx(0, FULL), PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] Radius_Quake's special number, and LSPEC5, which runs a special with five pushed arguments.
const RADIUS_QUAKE = 120;
const LSPEC5 = PCD.LSPEC1 + 4;

// [Doruk-Aksoy] Where the player starts, and how far the push may carry it in the six tics: UZDoom's speeds add up to under 8.
export const START = [64, 256];
export const MAX_TRAVEL = 10;

// [Doruk-Aksoy] Script 2: Radius_Quake's push (one tic, a tile's damage and tremor radius), which every build runs, then the player's velocity
// and place logged a tic apart, a line each, since a print does not outlive a delay.
export function pushScript(start = 0) {
  const field = (words) => [PCD.PUSHNUMBER, S.space, PCD.PRINTSTRING, ...words, PCD.PRINTNUMBER];
  const s = new AcsScript();
  s.emit(PCD.PUSHNUMBER, PUSH.intensity, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 0, LSPEC5, RADIUS_QUAKE,
    PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0).label("tic")
    .emit(PCD.DELAYDIRECT, 1, PCD.BEGINPRINT, PCD.PUSHNUMBER, S.vel, PCD.PRINTSTRING,
      ...field(callFunc(ACSF.GetActorVelX, [0])), ...field(callFunc(ACSF.GetActorVelY, [0])),
      ...field([PCD.PUSHNUMBER, 0, PCD.GETACTORX]), ...field([PCD.PUSHNUMBER, 0, PCD.GETACTORY]),
      PCD.ENDLOG, PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, PUSH.samples, PCD.LT).jump(PCD.IFGOTO, "tic")
    .emit(PCD.TERMINATE);
  return s.words(start);
}

// [Doruk-Aksoy] Script 3: the three barrel quakes at once.
export const SCRIPT_BARRELS = [...quakeEx(SPOT.affect, plain({ flags: QF.AFFECTACTORS })), PCD.DROP, ...quakeEx(SPOT.plain, plain({})), PCD.DROP,
  ...quakeEx(SPOT.shake, plain({ flags: QF.AFFECTACTORS | QF.SHAKEONLY })), PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] Script 4: each barrel's health in order, then the shaken one's x.
const health = (tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, APROP_HEALTH, PCD.GETACTORPROPERTY];
export const SCRIPT_STATUS = [PCD.BEGINPRINT, PCD.PUSHNUMBER, S.status, PCD.PRINTSTRING,
  ...Object.values(BARREL).flatMap((tid) => [PCD.PUSHNUMBER, S.space, PCD.PRINTSTRING, ...health(tid), PCD.PRINTNUMBER]),
  PCD.PUSHNUMBER, S.space, PCD.PRINTSTRING, PCD.PUSHNUMBER, BARREL.shaken, PCD.GETACTORX, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];

// [Doruk-Aksoy] Script 5: a quake rolling the view by up to twice 5 degrees for two seconds, shaking nothing else.
export const ROLL = 5;
export const SCRIPT_ROLL = [...quakeEx(0, plain({ intensity: [0, 0, 0], duration: 70, damrad: 0, tremrad: 640, flags: QF.SHAKEONLY, roll: ROLL, damage: 0 })), PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] A DECORATE actor whose second state calls A_QuakeEx with UZDoom's newer parameters (a thing's first-state action is skipped at spawn),
// far from the player with a tremor radius of 32 so it shakes no view; UZDoom loading the same lump holds the call to its signature.
export const QUAKER = { ednum: 20501, at: [960, 470], duration: 700, intensity: [1.5, 1, 0], tremrad: 32, flags: QF.SHAKEONLY, wave: [1, 1, 1], falloff: 16,
  highpoint: 5, roll: 2, rollwave: 0.5, damagemul: 1.5, thrustmul: 0.25, damage: 7 };
export const DECORATE = `actor ZxQuaker ${QUAKER.ednum}
{
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 1
    TNT1 A 1 A_QuakeEx(${QUAKER.intensity.join(", ")}, ${QUAKER.duration}, 0, ${QUAKER.tremrad}, "", QF_SHAKEONLY, ${QUAKER.wave.join(", ")}, ${QUAKER.falloff}, ${QUAKER.highpoint}, ${QUAKER.roll}, ${QUAKER.rollwave}, ${QUAKER.damagemul}, ${QUAKER.thrustmul}, ${QUAKER.damage})
    TNT1 A -1
    Stop
  }
}
`;

export function buildQuakeWad({ withScripts = (s) => s, withMap = () => {} } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  m.thing({ x: QUAKER.at[0], y: QUAKER.at[1], angle: 0, type: QUAKER.ednum });
  for (const [name, tid] of Object.entries(SPOT)) m.thing({ x: AT[name][0], y: AT[name][1], angle: 0, type: MAPSPOT, id: tid });
  const barrelAt = { hit: AT.hit, far: AT.far, plain: AT.plainBarrel, shaken: AT.shaken };
  for (const [name, tid] of Object.entries(BARREL)) m.thing({ x: barrelAt[name][0], y: barrelAt[name][1], angle: 0, type: THING.ExplosiveBarrel, id: tid });
  // [Doruk-Aksoy] Script 2 first, its jumps worked out from where the code begins.
  withMap(m);
  const scripts = [[2, pushScript(0)], [1, SCRIPT_FULL], [3, SCRIPT_BARRELS], [4, SCRIPT_STATUS], [5, SCRIPT_ROLL]];
  return wad([{ name: "DECORATE", data: Buffer.from(DECORATE, "latin1") },
    ...mapLumps("MAP01", m, { behavior: acsScripts(withScripts(scripts.map(([number, code]) => ({ code, type: SCRIPT.CLOSED, number }))), STRINGS) })]);
}

// [Doruk-Aksoy] What is wrong with the quake script 1 started, as world.quakes lists it.
export function judgeFull(rows) {
  const q = (rows || []).find((r) => r.start === FULL.duration);
  if (!q) return [`no quake of ${FULL.duration} tics running (${JSON.stringify(rows || []).slice(0, 160)})`];
  const want = { intensity: FULL.intensity, wave: FULL.wave, flags: FULL.flags, falloff: FULL.falloff, highpoint: FULL.highpoint, roll: FULL.roll,
    rollwave: FULL.rollwave, tremrad: FULL.tremrad, damrad: FULL.damrad, damagemul: FULL.damagemul, thrustmul: FULL.thrustmul, damage: FULL.damage };
  return Object.entries(want).filter(([k, v]) => JSON.stringify(q[k]) !== JSON.stringify(v)).map(([k, v]) => `the quake's ${k} is ${JSON.stringify(q[k])}, not ${JSON.stringify(v)}`);
}

// [Doruk-Aksoy] What is wrong with the DECORATE actor's quake, as world.quakes lists it: each of A_QuakeEx's parameters held.
export function judgeQuaker(rows) {
  const q = (rows || []).find((r) => r.start === QUAKER.duration);
  if (!q) return [`A_QuakeEx started no quake of ${QUAKER.duration} tics`];
  const want = { intensity: QUAKER.intensity, wave: QUAKER.wave, flags: QUAKER.flags, falloff: QUAKER.falloff, highpoint: QUAKER.highpoint, roll: QUAKER.roll,
    rollwave: QUAKER.rollwave, tremrad: QUAKER.tremrad, damagemul: QUAKER.damagemul, thrustmul: QUAKER.thrustmul, damage: QUAKER.damage };
  return Object.entries(want).filter(([k, v]) => JSON.stringify(q[k]) !== JSON.stringify(v)).map(([k, v]) => `A_QuakeEx's ${k} is ${JSON.stringify(q[k])}, not ${JSON.stringify(v)}`);
}

// [Doruk-Aksoy] Script 2's lines, a tic each: the player's speed in map units a tic, and how far it is from where it started.
export function parsePush(log) {
  const out = [...String(log).matchAll(/vel (-?\d+) (-?\d+) (-?\d+) (-?\d+)/g)].map((m) => ({ speed: Math.hypot(Number(m[1]), Number(m[2])) / 65536,
    travel: Math.hypot(Number(m[3]) / 65536 - START[0], Number(m[4]) / 65536 - START[1]) }));
  return out.length ? out : null;
}

// [Doruk-Aksoy] The speeds UZDoom's player logs after the push of 1.5, a tic apart as friction slows it (`--uzdoom`, 2026-11-30).
export const UZDOOM_SPEEDS = [1.359, 1.232, 1.116, 1.012, 0.917, 0.831];

// [Doruk-Aksoy] What is wrong with the push: the player carried no further than a push of 1.5 takes it, and each speed UZDoom's within a hundredth.
export function judgePush(samples, want = UZDOOM_SPEEDS) {
  if (!samples || !samples.length) return ["script 2 logged no speeds"];
  const faults = [];
  const far = Math.max(...samples.map((s) => s.travel));
  if (far > MAX_TRAVEL) faults.push(`the push threw the player ${far.toFixed(0)} units, not under ${MAX_TRAVEL}`);
  const speeds = samples.map((s) => s.speed);
  if (want.some((v, i) => !(Math.abs((speeds[i] ?? Infinity) - v) <= 0.01))) faults.push(`the player's speeds are ${speeds.map((v) => v.toFixed(3)).join(" ")}, not UZDoom's ${want.join(" ")}`);
  return faults;
}

// [Doruk-Aksoy] Script 4's log: each barrel's health and the shaken one's x.
export function parseStatus(log) {
  const m = /status((?: -?\d+){5})/.exec(String(log));
  if (!m) return null;
  const [hit, far, plainBarrel, shaken, shakenX] = m[1].trim().split(" ").map(Number);
  return { hit, far, plain: plainBarrel, shaken, shakenX: shakenX / 65536 };
}

export function judgeBarrels(s) {
  if (!s) return ["script 4 logged no barrels"];
  const faults = [];
  if (s.hit > 0) faults.push(`the barrel in the QF_AFFECTACTORS quake has ${s.hit} health, not dead`);
  if (s.far !== 20) faults.push(`the barrel outside its radius has ${s.far} health, not 20`);
  if (s.plain !== 20) faults.push(`the barrel in a quake without QF_AFFECTACTORS has ${s.plain} health, not 20`);
  if (s.shaken !== 20) faults.push(`the barrel in the QF_SHAKEONLY quake has ${s.shaken} health, not 20`);
  if (Math.abs(s.shakenX - AT.shaken[0]) < 0.5) faults.push("the QF_SHAKEONLY quake never pushed its barrel");
  return faults;
}

// [Doruk-Aksoy] What is wrong with the view's roll: some sample turned and none past twice the roll while the quake ran, and none after.
export function judgeRoll(during, after) {
  const faults = [];
  if (!during.some((r) => Math.abs(r) > 0.01)) faults.push("the quake never rolled the view");
  const over = during.find((r) => Math.abs(r) > ROLL * 2 + 0.01);
  if (over !== undefined) faults.push(`the view rolled ${over.toFixed(2)} degrees, past ${ROLL * 2}`);
  if (Math.abs(after) > 0.01) faults.push(`the view still rolls ${after.toFixed(2)} degrees after the quake`);
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const quakes = async () => (await c.rpc("world.quakes", {}).catch(() => null)) || {};
  await cap.exec(c, "puke 1", { quietMs: 50 });
  await cap.waitTics(c, 2);
  const first = (await quakes()).quakes;
  const faults = [...judgeFull(first), ...judgeQuaker(first)];
  faults.push(...judgePush(parsePush(await cap.exec(c, "puke 2", { quietMs: 400 }))));
  await cap.exec(c, "puke 3", { quietMs: 50 });
  await cap.waitTics(c, 120);
  faults.push(...judgeBarrels(parseStatus(await cap.exec(c, "puke 4", { quietMs: 200 }))));
  await cap.waitTics(c, 80);
  await cap.exec(c, "puke 5", { quietMs: 50 });
  const during = [];
  for (let i = 0; i < 10; i++) {
    await cap.waitTics(c, 3);
    during.push((await quakes()).viewroll ?? 0);
  }
  await cap.waitTics(c, 70);
  await cap.sleep(200);
  faults.push(...judgeRoll(during, (await quakes()).viewroll ?? 0));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the quake holds every argument, a push is half the intensity, QF_AFFECTACTORS kills a barrel while a plain or QF_SHAKEONLY quake hurts none, the roll turns the view only while it runs, and A_QuakeEx takes UZDoom's parameters`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

export const UZDOOM_CHAIN = "wait 35;puke 2;wait 10;puke 3;wait 120;puke 4;wait 10;quit";

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "acsquake-uzdoom-"));
  const file = path.join(dir, "acsquake.wad");
  fs.writeFileSync(file, buildQuakeWad());
  const log = runUzdoom({ pk3: file, map: "MAP01", chain: UZDOOM_CHAIN, dir, backend: "gl" });
  const push = parsePush(log);
  console.log(`UZDoom: speeds ${push ? push.map((s) => s.speed.toFixed(3)).join(" ") : "none"}, furthest ${push ? Math.max(...push.map((s) => s.travel)).toFixed(1) : "none"}; barrels ${JSON.stringify(parseStatus(log))} (${dir})`);
  const faults = [...judgePush(push), ...judgeBarrels(parseStatus(log))];
  console.log(faults.length ? `FAIL UZDoom: ${faults.join("; ")}` : "PASS UZDoom");
  process.exit(faults.length ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "acsquake", wad: buildQuakeWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
