// [MGOOOOOO] Polygon attack hitboxes (features/hitshape): exit 0 when script 1 logs, for radius-64 targets with fua_HitSides and without, which hitscans, top-entry shots,
// [MGOOOOOO] narrow and wide projectiles and blasts reach them across a box's corner and an octagon's flat side, what ACS reads of the property, DECORATE's
// [MGOOOOOO] A_SetHitSize and ACS setting it, and script 2 the runtime values kept through a savegame.
//
// usage:  node scenarios/hitsides.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, ACSF, PCD, SCRIPT, callFunc } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const P = { SPAWN: 149 };
export const APROP_FUA_HitSides = 62;
const APROP_Health = 0;

export const STRINGS = ["hitsides", " ", "ZxSpot", "ZxBall", "ZxWideBall", "ZxBomb", "ZxBombOld", "ZxPuff", "None", "saved"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

const fixed = (v) => Math.round(v * 65536);
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const spawn = (cls, x, y, z, tid) => [...push(cls, fixed(x), fixed(y), fixed(z), tid, 0), P.SPAWN, PCD.DROP];
const health = (tid) => [...push(tid, APROP_Health), PCD.GETACTORPROPERTY];
const sides = (tid) => [...push(tid, APROP_FUA_HitSides), PCD.GETACTORPROPERTY];
const setSides = (tid, n) => [...push(tid, APROP_FUA_HitSides, n), PCD.SETACTORPROPERTY];

const H = Math.SQRT1_2;
// [MGOOOOOO] A 45-degree line and the side its offset is measured toward, which faces an octagon's flat side and a box's corner.
const DIAGONAL = { dir: [H, H], side: [-H, H], turn: 8192 };
const EAST = { dir: [1, 0], side: [0, 1], turn: 0 };
// [MGOOOOOO] Every probe starts this far back along its line from the point nearest the target, and a hitscan reaches only this far, so nothing reaches the next target.
const BACK = 300, RANGE = 450;
// [MGOOOOOO] A blast this far from a target's centre, off the integers so neither damage formula rounds on an edge.
const BLAST = 145.5;
const SHOT = 7, BALL = 10, HEALTH = 1000;
// [MGOOOOOO] A shot falling 1 in 4 from 151 up crosses the 64-high top 348 out, 58 off the axis and 48 past the centre: inside the box, outside the octagon.
const TOP = { offset: 58, shootz: 151, pitch: 2555, range: 600 };

// [MGOOOOOO] Targets 768 apart on a grid, 6 across and 5 down, each probed on its own lane.
const slot = (i) => [512 + 768 * (i % 6), 512 + 768 * Math.floor(i / 6)];
const EDNUM = { ZxBox: 20500, ZxOct: 20501, ZxPoly12: 20502, ZxOctHit: 20503, ZxOctOdd: 20504, ZxPolyMax: 20505, ZxDecoFlip: 20506 };

// [MGOOOOOO] Each target: its class, how it is probed, and the value logged for it; `read` is a property read taken before anything fires.
export const TARGETS = [
  { cls: "ZxBox", probe: "shot", line: DIAGONAL, offset: 80, want: HEALTH - SHOT, what: "a box hitscanned past its centre at 80 on the diagonal, health" },
  { cls: "ZxOct", probe: "shot", line: DIAGONAL, offset: 80, want: HEALTH, what: "an octagon hitscanned past its centre at 80 on the diagonal, health" },
  { cls: "ZxBox", probe: "shot", line: DIAGONAL, offset: 60, want: HEALTH - SHOT, what: "a box hitscanned at 60 on the diagonal, health" },
  { cls: "ZxOct", probe: "shot", line: DIAGONAL, offset: 60, want: HEALTH - SHOT, what: "an octagon hitscanned at 60 on the diagonal, health" },
  { cls: "ZxOct", probe: "shot", line: EAST, offset: 60, want: HEALTH - SHOT, what: "an octagon hitscanned at 60 along an axis, health" },
  { cls: "ZxPoly12", probe: "shot", line: DIAGONAL, offset: 70, want: HEALTH, what: "a 12-sided target, its corner 66.3 out, hitscanned at 70 on the diagonal, health" },
  { cls: "ZxPoly12", probe: "shot", line: DIAGONAL, offset: 62, want: HEALTH - SHOT, what: "a 12-sided target hitscanned at 62 on the diagonal, health" },
  { cls: "ZxBox", probe: "shot", line: DIAGONAL, offset: 70, want: HEALTH - SHOT, what: "a box hitscanned at 70 on the diagonal, health" },
  { cls: "ZxOctHit", probe: "shot", line: DIAGONAL, offset: 80, want: HEALTH, what: "a radius-16 octagon with HitRadius 64 hitscanned at 80 on the diagonal, health" },
  { cls: "ZxOctHit", probe: "shot", line: DIAGONAL, offset: 60, want: HEALTH - SHOT, what: "a radius-16 octagon with HitRadius 64 hitscanned at 60 on the diagonal, health" },
  { cls: "ZxBox", probe: "shot", line: DIAGONAL, offset: 80, setTo: 8, want: HEALTH, what: "a box ACS made an octagon, hitscanned at 80 on the diagonal, health" },
  { cls: "ZxDecoFlip", probe: "shot", line: DIAGONAL, offset: 80, want: HEALTH, what: "a box A_SetHitSize made an octagon, hitscanned at 80 on the diagonal, health" },
  { cls: "ZxOct", probe: "shot", line: DIAGONAL, offset: 80, setTo: 0, want: HEALTH - SHOT, what: "an octagon ACS set back to a box, hitscanned at 80 on the diagonal, health" },
  { cls: "ZxBox", probe: "top", want: HEALTH - SHOT, what: "a box shot down onto its top 58 off the axis and 48 past the centre, health" },
  { cls: "ZxOct", probe: "top", want: HEALTH, what: "an octagon shot down onto the same point of its top, health" },
  { cls: "ZxBox", probe: "ball", line: DIAGONAL, offset: 80, ball: "ZxBall", want: HEALTH - BALL, what: "a box a radius-2 projectile passed at 80 on the diagonal, health" },
  { cls: "ZxOct", probe: "ball", line: DIAGONAL, offset: 80, ball: "ZxBall", want: HEALTH, what: "an octagon a radius-2 projectile passed at 80 on the diagonal, health" },
  { cls: "ZxOct", probe: "ball", line: DIAGONAL, offset: 60, ball: "ZxBall", want: HEALTH - BALL, what: "an octagon a radius-2 projectile passed at 60 on the diagonal, health" },
  { cls: "ZxBox", probe: "ball", line: DIAGONAL, offset: 100, ball: "ZxWideBall", want: HEALTH - BALL, what: "a box a radius-24 projectile passed at 100 on the diagonal, health" },
  { cls: "ZxOct", probe: "ball", line: DIAGONAL, offset: 100, ball: "ZxWideBall", want: HEALTH, what: "an octagon a radius-24 projectile passed at 100 on the diagonal, health" },
  { cls: "ZxOct", probe: "ball", line: DIAGONAL, offset: 80, ball: "ZxWideBall", want: HEALTH - BALL, what: "an octagon a radius-24 projectile passed at 80 on the diagonal, health" },
  { cls: "ZxBox", probe: "blast", line: EAST, bomb: "ZxBomb", want: HEALTH - 59, what: "a box a blast 145.5 off along an axis hurt, health" },
  { cls: "ZxBox", probe: "blast", line: DIAGONAL, bomb: "ZxBomb", want: HEALTH - 80, what: "a box a blast 145.5 off on the diagonal hurt, health" },
  { cls: "ZxOct", probe: "blast", line: EAST, bomb: "ZxBomb", want: HEALTH - 59, what: "an octagon a blast 145.5 off along an axis hurt, health" },
  { cls: "ZxOct", probe: "blast", line: DIAGONAL, bomb: "ZxBomb", want: HEALTH - 59, what: "an octagon a blast 145.5 off on the diagonal hurt, health" },
  { cls: "ZxOct", probe: "blast", line: EAST, bomb: "ZxBombOld", want: HEALTH - 59, what: "an octagon an OLDRADIUSDMG blast 145.5 off along an axis hurt, health" },
  { cls: "ZxOct", probe: "blast", line: DIAGONAL, bomb: "ZxBombOld", want: HEALTH - 59, what: "an octagon an OLDRADIUSDMG blast 145.5 off on the diagonal hurt, health" },
  { cls: "ZxBox", probe: "blast", line: DIAGONAL, bomb: "ZxBombOld", want: HEALTH - 81, what: "a box an OLDRADIUSDMG blast 145.5 off on the diagonal hurt, health" },
  { cls: "ZxOctOdd", probe: "read", want: 8, what: "APROP_FUA_HitSides of fua_HitSides 10" },
  { cls: "ZxPolyMax", probe: "read", want: 32, what: "APROP_FUA_HitSides of fua_HitSides 1000" },
].map((t, i) => ({ ...t, tid: 100 + i, at: slot(i) }));

const tidOf = (what) => TARGETS.find((t) => t.what.startsWith(what)).tid;
const ACS_FLIP = tidOf("a box ACS made an octagon"), DECO_FLIP = tidOf("a box A_SetHitSize"), SET_BACK = tidOf("an octagon ACS set back");
const PLAIN_BOX = tidOf("a box hitscanned past"), PLAIN_OCT = tidOf("an octagon hitscanned past");

// [MGOOOOOO] The property reads, taken after ACS sets its two targets and before anything fires.
export const READS = [
  { words: sides(PLAIN_BOX), want: 4, what: "APROP_FUA_HitSides of a box" },
  { words: sides(PLAIN_OCT), want: 8, what: "APROP_FUA_HitSides of fua_HitSides 8" },
  { words: sides(ACS_FLIP), want: 8, what: "APROP_FUA_HitSides ACS set to 8" },
  { words: callFunc(ACSF.CheckActorProperty, [ACS_FLIP, APROP_FUA_HitSides, 8]), want: 1, what: "CheckActorProperty of those 8 sides" },
  { words: sides(DECO_FLIP), want: 8, what: "APROP_FUA_HitSides A_SetHitSize set to 8" },
  { words: sides(SET_BACK), want: 4, what: "APROP_FUA_HitSides ACS set back to 0" },
  ...TARGETS.filter((t) => t.probe === "read").map((t) => ({ words: sides(t.tid), want: t.want, what: t.what })),
];

// [MGOOOOOO] Every value script 1 logs, in order: the reads, then each probed target's health.
export const CHECKS = [...READS, ...TARGETS.filter((t) => t.probe !== "read")];
export const SAVED = [{ tid: ACS_FLIP, want: 8 }, { tid: DECO_FLIP, want: 8 }, { tid: SET_BACK, want: 4 }];

// [MGOOOOOO] Where a probe starts: `offset` off the target's centre toward the line's side, BACK behind the point nearest it.
const startOf = (t) => {
  const { dir, side } = t.line;
  return [t.at[0] + t.offset * side[0] - BACK * dir[0], t.at[1] + t.offset * side[1] - BACK * dir[1]];
};
const SPOT = 900;

// [MGOOOOOO] One probe's words: a hitscan from a spot, a projectile given its speed, or a bomb that goes off a tic later.
export function probeWords(t, i) {
  const tid = SPOT + i;
  if (t.probe === "shot") {
    const [x, y] = startOf(t);
    return [...spawn(S.ZxSpot, x, y, 8, tid), ...callFunc(ACSF.LineAttack, [tid, t.line.turn, 0, SHOT, S.ZxPuff, S.None, fixed(RANGE), 0, 0]), PCD.DROP];
  }
  if (t.probe === "top") {
    const x = t.at[0] - BACK, y = t.at[1] + TOP.offset;
    return [...spawn(S.ZxSpot, x, y, TOP.shootz - 16, tid), ...callFunc(ACSF.LineAttack, [tid, 0, TOP.pitch, SHOT, S.ZxPuff, S.None, fixed(TOP.range), 0, 0]), PCD.DROP];
  }
  if (t.probe === "ball") {
    const [x, y] = startOf(t);
    return [...spawn(S[t.ball], x, y, 24, tid), ...callFunc(ACSF.SetActorVelocity, [tid, fixed(10 * t.line.dir[0]), fixed(10 * t.line.dir[1]), 0, 0, 0]), PCD.DROP];
  }
  if (t.probe === "blast")
    return spawn(S[t.bomb], t.at[0] + BLAST * t.line.dir[0], t.at[1] + BLAST * t.line.dir[1], 24, tid);
  return [];
}

// [MGOOOOOO] Script 1: ACS sets two targets' sides, the reads go into map variables, every probe fires, and after the projectiles land every value goes on one line.
export function buildScript() {
  const sets = TARGETS.filter((t) => "setTo" in t).flatMap((t) => setSides(t.tid, t.setTo));
  const reads = READS.flatMap((r, i) => [...r.words, PCD.ASSIGNMAPVAR, i]);
  const probes = TARGETS.flatMap((t, i) => probeWords(t, i));
  const values = CHECKS.flatMap((c, i) => [...push(S[" "]), PCD.PRINTSTRING, ...(i < READS.length ? [PCD.PUSHMAPVAR, i] : health(c.tid)), PCD.PRINTNUMBER]);
  return [...sets, ...reads, ...probes, PCD.DELAYDIRECT, 70, PCD.BEGINPRINT, ...push(S.hitsides), PCD.PRINTSTRING, ...values, PCD.ENDLOG, PCD.TERMINATE];
}

// [MGOOOOOO] Script 2: the runtime side counts after a savegame round trip.
export function buildSavedScript() {
  return [PCD.BEGINPRINT, ...push(S.saved), PCD.PRINTSTRING, ...SAVED.flatMap((s) => [...push(S[" "]), PCD.PRINTSTRING, ...sides(s.tid), PCD.PRINTNUMBER]), PCD.ENDLOG, PCD.TERMINATE];
}

const target = (name, ednum, body) => `Actor ${name} : ZxBox ${ednum}\n{\n${body}}\n`;
export const DECORATE = [
  `Actor ZxBox ${EDNUM.ZxBox}\n{\n\tRadius 64\n\tHeight 64\n\tHealth ${HEALTH}\n\tMass 100000\n\tPainChance 0\n\t+SOLID\n\t+SHOOTABLE\n\t+NOBLOOD\n\t+DONTTHRUST\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`,
  target("ZxOct", EDNUM.ZxOct, "\tfua_HitSides 8\n"),
  target("ZxPoly12", EDNUM.ZxPoly12, "\tfua_HitSides 12\n"),
  target("ZxOctHit", EDNUM.ZxOctHit, "\tRadius 16\n\tHitRadius 64\n\tfua_HitSides 8\n"),
  target("ZxOctOdd", EDNUM.ZxOctOdd, "\tfua_HitSides 10\n"),
  target("ZxPolyMax", EDNUM.ZxPolyMax, "\tfua_HitSides 1000\n"),
  target("ZxDecoFlip", EDNUM.ZxDecoFlip, "\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 0 NoDelay A_SetHitSize(-1, -1, 8)\n\t\tTNT1 A -1\n\t\tStop\n\t}\n"),
  `Actor ZxSpot\n{\n\tRadius 1\n\tHeight 16\n\t+NOBLOCKMAP\n\t+NOSECTOR\n\t+NOGRAVITY\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`,
  `Actor ZxBall\n{\n\tRadius 2\n\tHeight 8\n\tSpeed 10\n\tDamage (${BALL})\n\tProjectile\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 45\n\t\tStop\n\tDeath:\n\t\tTNT1 A 1\n\t\tStop\n\t}\n}\n`,
  `Actor ZxWideBall : ZxBall\n{\n\tRadius 24\n}\n`,
  `Actor ZxBomb\n{\n\t+NOBLOCKMAP\n\t+NOGRAVITY\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 2\n\t\tTNT1 A 0 A_Explode(100, 200, 0)\n\t\tStop\n\t}\n}\n`,
  `Actor ZxBombOld : ZxBomb\n{\n\t+OLDRADIUSDMG\n}\n`,
  `Actor ZxPuff\n{\n\t+NOINTERACTION\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 1\n\t\tStop\n\t}\n}\n`,
].join("");

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

export function buildPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 4864, 4096, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 96, y: 96, angle: 90, type: 1 });
  for (const t of TARGETS) m.thing({ x: t.at[0], y: t.at[1], angle: 0, type: EDNUM[t.cls], id: t.tid });
  const scripts = [{ code: buildScript(), type: SCRIPT.CLOSED, number: 1 }, { code: buildSavedScript(), type: SCRIPT.CLOSED, number: 2 }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [MGOOOOOO] What is wrong with the log against each check's answer and the saved side counts.
export function judgeLog(log) {
  const text = String(log);
  const line = /hitsides((?: -?\d+)+)/.exec(text);
  if (!line) return [`script 1 logged no checks (${text.trim().slice(0, 160)})`];
  const got = line[1].trim().split(" ").map(Number);
  if (got.length !== CHECKS.length) return [`script 1 logged ${got.length} values, not ${CHECKS.length}`];
  const faults = CHECKS.flatMap((c, i) => (got[i] === c.want ? [] : [`${c.what} is ${got[i]}, not ${c.want}`]));
  const saved = /saved((?: -?\d+)+)/.exec(text);
  if (!saved) return [...faults, "script 2 (the side counts after a savegame) logged nothing"];
  const kept = saved[1].trim().split(" ").map(Number);
  SAVED.forEach((s, i) => { if (kept[i] !== s.want) faults.push(`target ${s.tid}'s side count after a savegame is ${kept[i]}, not ${s.want}`); });
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 90);
  await cap.exec(c, "save fuactl_hitsides.zds", { quietMs: 200 });
  await cap.waitTics(c, 10);
  await cap.exec(c, "load fuactl_hitsides.zds", { quietMs: 300 });
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 5);
  await cap.exec(c, "puke 2", { quietMs: 300 });
  heard.off();
  const faults = judgeLog(heard.text());
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CHECKS.length} hit-shape checks (hitscans, top entries, projectiles, blasts, ACS and DECORATE) and the savegame's side counts`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "hitsides", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
