// [Doruk-Aksoy] Sub-tic speeds on real monsters (features/subtic): exit 0 when imps that keep DoomImp's own states and AI, stepped a tic at a time,
// show each attack, walking, pain and death frame for exactly as long as their speeds say: a class's fua_AnimSpeed on Missile and See, a speed ACS
// sets on one imp, Pain at half speed and Death at twice, each beside a plain imp shown at the stock times. A build without the feature fails to
// load the properties.
//
// usage:  node scenarios/subticmonsters.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const DAMAGE_ACTOR = 201, SET_ANIM_SPEED = 24120;
// [Doruk-Aksoy] Tics stepped one at a time and read.
export const TRACE = 700;
export const STRINGS = ["Normal", "Missile"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

// [Doruk-Aksoy] DoomImp's frames and how long each shows at speed 1: two 3-tic frames a walking letter, its attack, its pain, and its death after I, which dying takes 0-3 random tics off.
const WALK = { A: 6, B: 6, C: 6, D: 6 };
const ATTACK = { E: 8, F: 8, G: 6 };
const PAIN = { H: 4 };
const DEATH = { J: 8, K: 6, L: 6 };
const scaled = (frames, speed) => Object.fromEntries(Object.entries(frames).map(([k, v]) => [k, v / speed]));

// [Doruk-Aksoy] Each imp: its class (DoomImp with properties only), tid, lines, and the frame times it must show, by what it is judged on.
export const IMPS = [
  { tid: 1, name: "ZxImpPlain", lines: [], walk: WALK, attack: ATTACK },
  { tid: 2, name: "ZxImpQuick", lines: ['fua_AnimSpeed "Missile", 2', 'fua_AnimSpeed "See", 0.5'], walk: scaled(WALK, 0.5), attack: scaled(ATTACK, 2) },
  { tid: 3, name: "ZxImpAcs", lines: [], walk: WALK, attack: scaled(ATTACK, 2) },
  { tid: 4, name: "ZxImpPain", lines: ["PainChance 256"], pain: PAIN },
  { tid: 5, name: "ZxImpPainSlow", lines: ["PainChance 256", 'fua_AnimSpeed "Pain", 0.5'], pain: scaled(PAIN, 0.5) },
  { tid: 6, name: "ZxImpDie", lines: ["Health 1"], death: DEATH },
  { tid: 7, name: "ZxImpDieFast", lines: ["Health 1", 'fua_AnimSpeed "Death", 2'], death: scaled(DEATH, 2) },
];

export const DECORATE = IMPS.map((k) => `actor ${k.name} : DoomImp\n{\n${k.lines.map((l) => `\t${l}\n`).join("")}}`).join("\n");

const damage = (tid, amount) => [...callFunc(DAMAGE_ACTOR, [tid, 0, 0, 0, amount, S.Normal]), PCD.DROP];
// [Doruk-Aksoy] Script 1: the three walking imps set on the player, whom the harness's notarget hides from their sight, ZxImpAcs's Missile at 2 by tid; a second later both dying imps killed; then both pain imps hurt every 40 tics.
export const script1 = (at) => {
  const s = new AcsScript().emit(...[1, 2, 3].flatMap((tid) => callSpecial(SPECIAL.Thing_Hate, [tid, 0, 0])), ...callFunc(SET_ANIM_SPEED, [S.Missile, 2 * 65536, 3]), PCD.DROP, PCD.DELAYDIRECT, 35, ...damage(6, 1), ...damage(7, 1));
  for (let i = 0; i < 14; i++) s.emit(PCD.DELAYDIRECT, 40, ...damage(4, 1), ...damage(5, 1));
  return s.emit(PCD.TERMINATE).words(at);
};

export function buildMonstersPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 96, y: 384, angle: 0, type: 1 });
  // [Doruk-Aksoy] A line across the far side facing the player, so each sees it and none shoots through another.
  IMPS.forEach((k, i) => m.thing({ x: 704, y: 96 + 96 * i, angle: 180, type: 20740 + i, id: k.tid }));
  const behavior = acsScripts([{ code: script1, type: SCRIPT.CLOSED, number: 1 }], STRINGS);
  const decorate = DECORATE.replace(/actor (\w+) : DoomImp/g, (m0, n) => `actor ${n} : DoomImp ${20740 + IMPS.findIndex((k) => k.name === n)}`);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: Buffer.from(decorate, "latin1") }]);
}

// [Doruk-Aksoy] A frame trace's runs: each frame letter, how many tics in a row it showed, the letter after it (null at the trace's end), and whether it opened the trace.
export function runsOf(letters) {
  const runs = [];
  for (const l of letters) {
    if (runs.length && runs[runs.length - 1].letter === l) runs[runs.length - 1].len++;
    else runs.push({ letter: l, len: 1, next: null });
  }
  runs.forEach((r, i) => { r.next = i + 1 < runs.length ? runs[i + 1].letter : null; r.first = i === 0; });
  return runs;
}

// [Doruk-Aksoy] A run is whole when the trace saw it start and the frame it was cut into is the one its sequence goes on to, so a walk cut short by an attack is not judged.
const FOLLOWS = { A: "B", B: "C", C: "D", D: "A", E: "F", F: "G", G: "A", I: "J", J: "K", K: "L", L: "M" };
const isWhole = (r, group) => !r.first && r.next !== null && (group === "pain" ? r.next !== r.letter : r.next === FOLLOWS[r.letter]);
// [Doruk-Aksoy] How many whole runs each group must show at least.
const ENOUGH = { walk: 4, attack: 2, pain: 3, death: 3 };

// [Doruk-Aksoy] What is wrong with one imp's trace: a whole run of a judged frame lasting other than its time, or too few whole runs to judge.
export function impFaults(imp, letters) {
  const runs = runsOf(letters);
  const faults = [];
  for (const group of ["walk", "attack", "pain", "death"]) {
    const times = imp[group];
    if (!times) continue;
    const whole = runs.filter((r) => r.letter in times && isWhole(r, group));
    if (whole.length < ENOUGH[group]) faults.push(`${imp.name} showed ${whole.length} whole ${group} frames, not ${ENOUGH[group]} or more`);
    const wrong = whole.filter((r) => r.len !== times[r.letter]);
    if (wrong.length) faults.push(`${imp.name} ${group}: ${wrong.slice(0, 4).map((r) => `${r.letter} ${r.len} tics, not ${times[r.letter]}`).join(", ")}${wrong.length > 4 ? ` (${wrong.length} wrong)` : ""}`);
  }
  if (imp.death && letters[letters.length - 1] !== "M") faults.push(`${imp.name} ends on ${letters[letters.length - 1]}, not its corpse M`);
  return faults;
}

// [Doruk-Aksoy] Each imp's frame letter this tic, by class, from world.actors' "TROOE"-style sprites.
async function lettersNow(c) {
  const rows = (await c.rpc("world.actors", { all: 1, limit: 4096 }))?.actors || [];
  return Object.fromEntries(IMPS.map((k) => [k.name, String(rows.find((r) => r.c === k.name)?.sprite || "?").slice(-1)]));
}

async function stepOne(c) {
  const stepped = c.waitEvent("stepped", 20000);
  await c.rpc("sim.step", { tics: 1 });
  await stepped;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  await cap.exec(c, "puke 1", { quietMs: 60 });
  await c.rpc("sim.pause", {});
  const traces = Object.fromEntries(IMPS.map((k) => [k.name, []]));
  for (let t = 0; t < TRACE; t++) {
    await stepOne(c);
    const now = await lettersNow(c);
    for (const k of IMPS) traces[k.name].push(now[k.name]);
  }
  await c.rpc("sim.resume", {}).catch(() => {});
  const faults = IMPS.flatMap((k) => impFaults(k, traces[k.name]));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: over ${TRACE} tics every imp showed its attack, walking, pain and death frames for exactly its speeds' times`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "subticmonsters", wad: buildMonstersPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
