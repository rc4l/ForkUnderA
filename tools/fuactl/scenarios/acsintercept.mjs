// [Doruk-Aksoy] fua_InterceptTime and fua_SpawnIntercept (features/acs-intercept), offline: exit 0 when the times and the spawned projectiles' velocities,
// positions and angles match the closed-form solve, the shooter turns to the lead angle, the projectile's target is the shooter and its tracer the target,
// an unreachable target gives 0, an empty type spawns nothing but still turns the shooter, and a led shot hits a target crossing at 8 a tic while the same
// shot turned a quarter away misses it, and a monster walking in a room of its own (velocity 0) is led by its motion, its steps included.
//
// usage:  node scenarios/acsintercept.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

export const FN = { InterceptTime: 24013, SpawnIntercept: 24014, GetActorMotion: 24015 };
export const FI = { FIXEDSPEED: 1, SETANGLE: 2, TARGETZVEL: 4, SETTRACER: 8, FLATSOLVE: 16 };
const ONE = 65536, APROP_HEALTH = 0, APROP_TARGETTID = 26, APROP_TRACERTID = 27;
export const TID = { shooter: 40, runner: 41, walker: 42, probe: 50, timed: 51, turned: 52, empty: 53 };
export const STRINGS = ["ic", " ", "ich", "ZxIcProbe", "ZxIcShot", "ZxIcMiss", "", "icw", "icwnone"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const SHOOTER = { x: 64, y: 256, z: 64 }, RUNNER = { x: 512, y: 256, z: 64, height: 56 }, HIT_DAMAGE = 10, RUNNER_HEALTH = 1000;
export const WALKER = { x: 1400, y: 300, height: 56, speed: 8, stepTics: 4 }, WALK_WAIT = 70;
// [Doruk-Aksoy] Map variable 0 holds the channel array fua_GetActorMotion writes y and z to.
const CHANNEL = 0;

// [Doruk-Aksoy] A runner that keeps its speed in the air and takes no thrust, a probe that flies through everything and is gone in 8 tics, two shots, and a wanderer.
export const DECORATE = [
  `actor ZxIcRunner 30911\n{\n\t+SOLID\n\t+SHOOTABLE\n\t+NOGRAVITY\n\t+NOFRICTION\n\t+DONTTHRUST\n\thealth ${RUNNER_HEALTH}\n\tradius 16\n\theight ${RUNNER.height}\n\tstates\n\t{\n\tSpawn:\n\t\tBAR1 A -1\n\t\tstop\n\t}\n}`,
  "actor ZxIcProbe\n{\n\tProjectile\n\t+NOCLIP\n\tradius 2\n\theight 2\n\tstates\n\t{\n\tSpawn:\n\t\tBAL1 A 8\n\t\tstop\n\t}\n}",
  `actor ZxIcShot\n{\n\tProjectile\n\tradius 4\n\theight 4\n\tdamage (${HIT_DAMAGE})\n\tstates\n\t{\n\tSpawn:\n\t\tBAL1 A -1\n\t\tstop\n\tDeath:\n\t\tBAL1 C 1\n\t\tstop\n\t}\n}`,
  "actor ZxIcMiss : ZxIcShot\n{\n\tdamage (1000)\n}",
  `actor ZxIcWalker 30912\n{\n\tMonster\n\tSpeed ${WALKER.speed}\n\tRadius 20\n\tHeight ${WALKER.height}\n\tstates\n\t{\n\tSpawn:\n\t\tPOSS AB ${WALKER.stepTics} A_Wander\n\t\tloop\n\t}\n}`,
].join("\n");

const fx = (v) => Math.round(v * ONE);
const fn = (name, ...args) => callFunc(FN[name], args);
const drop = (words) => [...words, PCD.DROP];
const runnerVel = (vx, vy) => drop(callFunc(ACSF.SetActorVelocity, [TID.runner, fx(vx), fx(vy), 0, 0, 0]));
const vel = (tid) => ["GetActorVelX", "GetActorVelY", "GetActorVelZ"].map((f) => callFunc(ACSF[f], [tid]));
const pos = (tid) => [PCD.GETACTORX, PCD.GETACTORY, PCD.GETACTORZ].map((op) => [PCD.PUSHNUMBER, tid, op]);
const angle = (tid) => [PCD.PUSHNUMBER, tid, PCD.GETACTORANGLE];
const prop = (tid, p) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, p, PCD.GETACTORPROPERTY];
// [Doruk-Aksoy] fua_SpawnIntercept with every argument, the type a string's index.
const spawn = (type, speed, flags, angoff, spawnOff, time, newtid, zaim) =>
  fn("SpawnIntercept", TID.shooter, TID.runner, S[type], fx(speed), flags, 0, 0, 0, fx(angoff), ...spawnOff.map(fx), fx(time), newtid, fx(zaim));
const log = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG];

// [Doruk-Aksoy] The earliest t with |d + v t| = s t, or null.
export function solve(d, v, s) {
  const dot = (a, b) => a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
  const a = dot(v, v) - s * s, b = 2 * dot(d, v), c = dot(d, d);
  const disc = b * b - 4 * a * c;
  if (disc < 0) return null;
  const roots = [(-b - Math.sqrt(disc)) / (2 * a), (-b + Math.sqrt(disc)) / (2 * a)].filter((r) => r > 0);
  return roots.length ? Math.min(...roots) : null;
}

// [Doruk-Aksoy] GetActorAngle's answer for a direction: the Doom angle's top 16 bits.
export const acsAngle = (dx, dy) => Math.floor(Math.round(((Math.atan2(dy, dx) / (2 * Math.PI)) % 1 + 1) % 1 * 2 ** 32) / ONE) % ONE;

const DX = RUNNER.x - SHOOTER.x;
const T_CROSS = solve([DX, 0, 0], [0, 8, 0], 16);
const T_MID = solve([DX, 0, RUNNER.height / 2], [0, 8, 0], 16);
const TIMED = (() => {
  const p = [DX, 8 * 20, 64], vz = p[2] / 20, h = Math.sqrt(256 - vz * vz), a = Math.atan2(p[1], p[0]);
  return { vx: Math.cos(a) * h, vy: Math.sin(a) * h, vz };
})();

// [Doruk-Aksoy] What script 1 logs after "ic", in order: each check's name, the words that push its answer, and the answer, exact or [low, high].
export const CHECKS = [
  ["the time to a still target", fn("InterceptTime", TID.shooter, TID.runner, fx(16), 0, 0, 0, 0, 0), fx(DX / 16)],
  ["the time to a target crossing at 8", [...runnerVel(0, 8), ...fn("InterceptTime", TID.shooter, TID.runner, fx(16), 0, 0, 0, 0, 0)], fx(T_CROSS)],
  ["the time to a target running away at 20", [...runnerVel(20, 0), ...fn("InterceptTime", TID.shooter, TID.runner, fx(16))], 0],
  ["the time fua_SpawnIntercept aimed for", [...runnerVel(0, 8), ...spawn("ZxIcProbe", 16, FI.SETANGLE | FI.SETTRACER, 0, [8, 16, 4], 0, TID.probe, 0)], fx(T_CROSS)],
  ["the probe's x velocity", vel(TID.probe)[0], fx(DX / T_CROSS)],
  ["the probe's y velocity", vel(TID.probe)[1], fx(8)],
  ["the probe's z velocity", vel(TID.probe)[2], 0],
  ["the probe's x, 16 forward", pos(TID.probe)[0], fx(SHOOTER.x + 16)],
  ["the probe's y, 8 right", pos(TID.probe)[1], fx(SHOOTER.y - 8)],
  ["the probe's z, 4 up", pos(TID.probe)[2], fx(SHOOTER.z + 4)],
  ["the shooter's angle after FI_SETANGLE", angle(TID.shooter), acsAngle(DX, 8 * T_CROSS)],
  ["the probe's angle", angle(TID.probe), acsAngle(DX, 8 * T_CROSS)],
  ["the probe's target", prop(TID.probe, APROP_TARGETTID), TID.shooter],
  ["the probe's tracer", prop(TID.probe, APROP_TRACERTID), TID.runner],
  ["the time given with FI_FIXEDSPEED", spawn("ZxIcProbe", 16, FI.FIXEDSPEED, 0, [0, 0, 0], 20, TID.timed, 64), fx(20)],
  ["the fixed-speed probe's z velocity, 64 over 20 tics", vel(TID.timed)[2], fx(TIMED.vz)],
  ["the fixed-speed probe's x velocity", vel(TID.timed)[0], fx(TIMED.vx)],
  ["the fixed-speed probe's y velocity", vel(TID.timed)[1], fx(TIMED.vy)],
  ["the time with a quarter turn of angoff", spawn("ZxIcProbe", 16, 0, 0.25, [0, 0, 0], 0, TID.turned, 0), fx(T_CROSS)],
  ["the turned probe's x velocity", vel(TID.turned)[0], fx(-8)],
  ["the turned probe's y velocity", vel(TID.turned)[1], fx(DX / T_CROSS)],
  ["the turned probe's angle", angle(TID.turned), acsAngle(-8, DX / T_CROSS)],
  ["the time with no type, aiming at half the height", [PCD.PUSHNUMBER, TID.shooter, PCD.PUSHNUMBER, 0, PCD.SETACTORANGLE,
    ...fn("SpawnIntercept", TID.shooter, TID.runner, S[""], fx(16), FI.SETANGLE, 0, 0, 0, 0, 0, 0, 0, 0, TID.empty)], fx(T_MID)],
  ["the shooter's angle after an empty type", angle(TID.shooter), acsAngle(DX, 8 * T_MID)],
  ["actors the empty type spawned", [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, TID.empty, PCD.THINGCOUNT], 0],
];

// [Doruk-Aksoy] Script 2: the runner back at its spot crossing at 8, a led shot at its middle and the same shot turned a quarter away.
const SHOTS = [PCD.PUSHNUMBER, TID.runner, PCD.PUSHNUMBER, fx(RUNNER.x), PCD.PUSHNUMBER, fx(RUNNER.y), PCD.PUSHNUMBER, fx(RUNNER.z), PCD.PUSHNUMBER, 0,
  PCD.SETACTORPOSITION, PCD.DROP, ...runnerVel(0, 8),
  ...drop(fn("SpawnIntercept", TID.shooter, TID.runner, S.ZxIcShot, fx(16))),
  ...drop(fn("SpawnIntercept", TID.shooter, TID.runner, S.ZxIcMiss, fx(16), 0, 0, 0, 0, fx(-0.25)))];

// [Doruk-Aksoy] Script 4: waits up to WALK_WAIT tics for a tic the walker moves on, then logs the shooter's and walker's positions, the walker's motion x, y and the time to it.
const motion = (tid) => callFunc(FN.GetActorMotion, [tid, CHANNEL]);
const channelY = [PCD.PUSHNUMBER, 0, PCD.PUSHMAPARRAY, CHANNEL];
export const WALK_ROW = ["sx", "sy", "sz", "wx", "wy", "wz", "mx", "my", "t"];
export const script4 = (at) => new AcsScript()
  .label("wait").emit(...motion(TID.walker)).jump(PCD.IFGOTO, "found").emit(...channelY).jump(PCD.IFGOTO, "found")
  .emit(PCD.DELAYDIRECT, 1, PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, WALK_WAIT, PCD.LT).jump(PCD.IFGOTO, "wait")
  .emit(...log("icwnone", []), PCD.TERMINATE)
  .label("found").emit(...log("icw", [...pos(TID.shooter), ...pos(TID.walker), motion(TID.walker), channelY,
    fn("InterceptTime", TID.shooter, TID.walker, fx(16))]), PCD.TERMINATE)
  .words(at);

export function buildInterceptPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 900, angle: 0, type: 1 });
  m.thing({ x: SHOOTER.x, y: SHOOTER.y, height: SHOOTER.z, angle: 0, type: 9001, id: TID.shooter });
  m.thing({ x: RUNNER.x, y: RUNNER.y, height: RUNNER.z, type: 30911, id: TID.runner });
  m.room(1100, 0, 1700, 600, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: WALKER.x, y: WALKER.y, angle: 0, type: 30912, id: TID.walker });
  const scripts = [
    { code: [...log("ic", CHECKS.map(([, words]) => words)), ...runnerVel(0, 0), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 1 },
    { code: [...SHOTS, PCD.TERMINATE], type: SCRIPT.CLOSED, number: 2 },
    { code: [...log("ich", [prop(TID.runner, APROP_HEALTH)]), PCD.TERMINATE], type: SCRIPT.CLOSED, number: 3 },
    { code: script4, type: SCRIPT.CLOSED, number: 4 },
  ];
  const behavior = acsScripts(scripts, STRINGS, { enhanced: true, arrays: [{ mapvar: CHANNEL, size: 2 }] });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] The numbers a log printed after its tag, or null.
export function logged(text, tag) {
  const m = new RegExp(`(?:^|\\n)${tag}((?: -?\\d+)+)`).exec(String(text));
  return m ? m[1].trim().split(" ").map(Number) : null;
}

// [Doruk-Aksoy] What is wrong with script 1's answers, each within a raw step of the closed form, and the runner's health after the two shots.
export function judgeAnswers(got, health) {
  if (!got) return ["script 1 logged nothing"];
  const faults = [];
  CHECKS.forEach(([what, , want], i) => {
    if (got[i] === undefined || Math.abs(got[i] - want) > 1) faults.push(`${what} gave ${got[i]}, not ${want}`);
  });
  const left = health?.[0];
  if (left !== RUNNER_HEALTH - HIT_DAMAGE) faults.push(left === RUNNER_HEALTH ? "the led shot missed the crossing runner"
    : left === undefined ? "script 3 logged nothing" : `the runner has ${left} health, not ${RUNNER_HEALTH - HIT_DAMAGE}, so the turned shot hit too`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with script 4's row: no moving tic, or a time other than the closed form's with the walker's motion as its velocity.
export function judgeWalker(text) {
  if (/(?:^|\n)icwnone/.test(String(text))) return [`the walker never moved in ${WALK_WAIT} tics`];
  const got = logged(text, "icw");
  if (!got || got.length !== WALK_ROW.length) return ["script 4 logged no walker row"];
  const r = Object.fromEntries(WALK_ROW.map((k, i) => [k, got[i] / ONE]));
  const d = [r.wx - r.sx, r.wy - r.sy, r.wz + WALKER.height / 2 - r.sz];
  const led = solve(d, [r.mx, r.my, 0], 16), still = solve(d, [0, 0, 0], 16);
  if (led === null) return [`the walker moving (${r.mx}, ${r.my}) outruns a shot of 16`];
  if (Math.abs(got[8] - fx(led)) > 2) return [`the time to the walker moving (${r.mx.toFixed(3)}, ${r.my.toFixed(3)}) is ${r.t.toFixed(4)}, not ${led.toFixed(4)}${Math.abs(got[8] - fx(still)) <= 2 ? ", the time to it standing still" : ""}`];
  return [];
}

export async function judgeLaunch(c, inst, label) {
  await cap.exec(c, "map MAP01", { quietMs: 200 });
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 10);
  const got = logged(await cap.exec(c, "puke 1", { quietMs: 400 }), "ic");
  await cap.waitTics(c, 10);
  await cap.exec(c, "puke 2", { quietMs: 100 });
  await cap.waitTics(c, 70);
  const health = logged(await cap.exec(c, "puke 3", { quietMs: 400 }), "ich");
  const heard = cap.listen(c);
  await cap.exec(c, "puke 4", { quietMs: 60 });
  await cap.waitTics(c, WALK_WAIT + 10);
  heard.off();
  const faults = [...judgeAnswers(got, health), ...judgeWalker(heard.text())];
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CHECKS.length} answers as the closed form, the led shot hit the crossing runner and the turned one missed, and the walker was led by its motion`,
    failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] Monsters on, for the walker.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "acsintercept", wad: buildInterceptPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
