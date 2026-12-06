// [Doruk-Aksoy] Q-Zandronum's standalone ACS functions at 24100-24106 (features/acs-qzandronum), offline: exit 0 when CheckSolidFooting tells the floor, an
// actor stood on, the air and a missing actor apart, GetNetworkState, UnlaggedReconcile, UnlaggedRestore and InCampaign give 0, TagActive sees a floor
// mover start and finish, and VelIntercept aims straight at a still target, leads a crossing one by the law of sines, aims straight at one moving along
// the line of fire (Q-Zandronum's NaN), and finds its target through an actor pointer.
//
// usage:  node scenarios/acsqzandronum.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

export const FN = { CheckSolidFooting: 24100, GetNetworkState: 24101, UnlaggedReconcile: 24102, UnlaggedRestore: 24103, TagActive: 24104, InCampaign: 24105,
  VelIntercept: 24106, SetActorVelocity: 23 };
const ONE = 65536, LSPEC3 = 6, AAPTR_PLAYER1 = 0x40;
export const TID = { box: 31, rider: 32, float: 33, missing: 99, shooter: 40, runner: 41 };
export const MOVER_TAG = 5;
export const STRINGS = ["qz", " ", "qzt"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] A box the rider falls onto and stands on, a ball floating without gravity, and a runner a script sets moving, all solid.
export const DECORATE = [
  "actor ZxQzBox 30901\n{\n\t+SOLID\n\tradius 16\n\theight 32\n\tstates\n\t{\n\tSpawn:\n\t\tBAR1 A -1\n\t\tstop\n\t}\n}",
  "actor ZxQzRider 30902\n{\n\t+SOLID\n\t+CANPASS\n\tradius 8\n\theight 16\n\tstates\n\t{\n\tSpawn:\n\t\tBAR1 A -1\n\t\tstop\n\t}\n}",
  "actor ZxQzFloat 30903\n{\n\t+SOLID\n\t+NOGRAVITY\n\tradius 8\n\theight 16\n\tstates\n\t{\n\tSpawn:\n\t\tBAR1 A -1\n\t\tstop\n\t}\n}",
  "actor ZxQzRunner 30904\n{\n\t+NOGRAVITY\n\t+NOBLOCKMAP\n\tradius 8\n\theight 16\n\tstates\n\t{\n\tSpawn:\n\t\tBAR1 A -1\n\t\tstop\n\t}\n}",
].join("\n");

const fn = (name, ...args) => callFunc(FN[name], args);
const drop = (words) => [...words, PCD.DROP];
const angleAfter = (...args) => [...drop(fn("VelIntercept", ...args)), PCD.PUSHNUMBER, TID.shooter, PCD.GETACTORANGLE];
const log = (tag, values, before = []) => [...before, PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING,
  ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];

// [Doruk-Aksoy] What script 1 logs after "qz", in order, each check's name and the words that push its answer.
export const CHECKS = [
  ["footing of the player on the floor", fn("CheckSolidFooting", 0)],
  ["footing of the rider on the box", fn("CheckSolidFooting", TID.rider)],
  ["footing of the rider within a 32.0 threshold", fn("CheckSolidFooting", TID.rider, 32 * ONE)],
  ["footing of the floating ball", fn("CheckSolidFooting", TID.float)],
  ["footing of no actor", fn("CheckSolidFooting", TID.missing)],
  ["GetNetworkState", fn("GetNetworkState")],
  ["UnlaggedReconcile offline", fn("UnlaggedReconcile", 0)],
  ["UnlaggedRestore offline", fn("UnlaggedRestore", 0)],
  ["InCampaign", fn("InCampaign")],
  ["TagActive before the mover", fn("TagActive", MOVER_TAG)],
  ["TagActive with the floor lowering", [PCD.PUSHNUMBER, MOVER_TAG, PCD.PUSHNUMBER, 64, PCD.PUSHNUMBER, 64, LSPEC3, SPECIAL.Floor_LowerByValue, ...fn("TagActive", MOVER_TAG)]],
  ["VelIntercept at a still target", angleAfter(TID.shooter, TID.runner, 20 * ONE)],
  ["VelIntercept at a crossing target", [...drop(fn("SetActorVelocity", TID.runner, 0, 10 * ONE, 0, 0, 0)), ...angleAfter(TID.shooter, TID.runner, 20 * ONE)]],
  ["VelIntercept along the line of fire", [...drop(fn("SetActorVelocity", TID.runner, 10 * ONE, 0, 0, 0, 0)), ...angleAfter(TID.shooter, TID.runner, 20 * ONE)]],
  ["VelIntercept at player 1 by pointer", angleAfter(TID.shooter, AAPTR_PLAYER1, 20 * ONE, 1)],
];

// [Doruk-Aksoy] The answers: CSF_SOLIDGROUND 1, CSF_SOLIDACTORS 2, CSF_INAIR 0, NETSTATE_SINGLE 0; angles as GetActorAngle's fractions of a turn, a lead of
// asin(10 / 20 * m) for m from 1.0 to 1.2 (30 to 36.87 degrees), and player 1 due south of the shooter.
export const WANT = [1, 2, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, [5450, 6720], 0, 49152];

export function buildQzPk3() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(384, 64, 448, 128, { heightfloor: 0, heightceiling: 256, texturefloor: "FLAT14", textureceiling: "CEIL3_5", lightlevel: 192, id: MOVER_TAG }, room,
    () => ({ texturebottom: "STARTAN2" }), () => ({ texturebottom: "STARTAN2" }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  m.thing({ x: 256, y: 160, type: 30901, id: TID.box });
  m.thing({ x: 256, y: 160, height: 64, type: 30902, id: TID.rider });
  m.thing({ x: 160, y: 160, height: 64, type: 30903, id: TID.float });
  m.thing({ x: 64, y: 400, height: 64, angle: 90, type: THING.MapSpot, id: TID.shooter });
  m.thing({ x: 320, y: 400, height: 56, type: 30904, id: TID.runner });
  const scripts = [
    { code: log("qz", CHECKS.map(([, words]) => words)), type: SCRIPT.CLOSED, number: 1 },
    { code: log("qzt", [fn("TagActive", MOVER_TAG)]), type: SCRIPT.CLOSED, number: 2 },
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS, { enhanced: true }) })) },
    { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] The numbers a log printed after its tag, or null.
export function logged(text, tag) {
  const m = new RegExp(`(?:^|\\n)${tag}((?: -?\\d+)+)`).exec(String(text));
  return m ? m[1].trim().split(" ").map(Number) : null;
}

// [Doruk-Aksoy] What is wrong with script 1's answers and script 2's once the floor stopped.
export function judgeAnswers(got, after) {
  if (!got) return ["script 1 logged nothing"];
  const faults = [];
  CHECKS.forEach(([what], i) => {
    const want = WANT[i], v = got[i];
    const ok = Array.isArray(want) ? v >= want[0] && v <= want[1] : v === want;
    if (!ok) faults.push(`${what} gave ${v}, not ${Array.isArray(want) ? want.join(" to ") : want}`);
  });
  if (!after || after[0] !== 0) faults.push(`TagActive after the floor stopped gave ${after}, not 0`);
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] A rider stands on another actor only where actors are not infinitely tall.
  await cap.exec(c, "compat_nopassover 0", { quietMs: 200 });
  await cap.exec(c, "map MAP01", { quietMs: 200 });
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 35);
  const got = logged(await cap.exec(c, "puke 1", { quietMs: 400 }), "qz");
  await cap.waitTics(c, 35);
  const after = logged(await cap.exec(c, "puke 2", { quietMs: 400 }), "qzt");
  const faults = judgeAnswers(got, after);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CHECKS.length + 1} answers as Q-Zandronum's, VelIntercept leading by ${got[12]} and never NaN`,
    failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "acsqzandronum", wad: buildQzPk3(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
