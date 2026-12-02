// [Doruk-Aksoy] UZDoom's ThruBits and ALLOWTHRUBITS/ALLOWTHRUFLAGS (features/thru-bits): exit 0 when script 1 logs UZDoom's answer for each lane of walls, each wall in a group or none,
// [Doruk-Aksoy] for a mover spawned into it, a mover dropped onto it, a stomper teleported onto it, a projectile, two hitscans and two rails through it, DECORATE reading the field,
// [Doruk-Aksoy] and ours alone, APROP_FUA_ThruBits read, set and kept through a savegame.
//
// usage:  node scenarios/thrubits.mjs              ours, against the answers below
//         node scenarios/thrubits.mjs --uzdoom     UZDoom (FUACTL_UZDOOM), against UZDoom's answers, where the ACS property is unknown
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, ACSF, PCD, SCRIPT, callFunc } from "../src/acs.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { runUzdoom } from "../src/uzdoom.mjs";

const P = { SPAWN: 149, GT: 22, DIVIDE: 17 };
const F = { GetUserVariable: 25 };
export const APROP_FUA_ThruBits = 56;
const APROP_Health = 0, TeleportOther = 76, TELEPORT_DEST = 14, TOP_BIT = -2147483647;

export const STRINGS = ["thru", " ", "ZxMover", "ZxMoverAllow", "ZxBall", "ZxPuffThru", "ZxPuffNoFlags", "None", "user_bits", "saved"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

const fixed = (v) => Math.round(v * 65536);
const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const spawn = (cls, x, y, z, tid) => [...push(cls, fixed(x), fixed(y), fixed(z), tid, 0), P.SPAWN];
const health = (tid) => [...push(tid, APROP_Health), PCD.GETACTORPROPERTY];
const alive = (tid) => [...health(tid), ...push(0), P.GT];
const groups = (tid) => [...push(tid, APROP_FUA_ThruBits), PCD.GETACTORPROPERTY];
const setGroups = (tid, bits) => [...push(tid, APROP_FUA_ThruBits, bits), PCD.SETACTORPROPERTY];

// [Doruk-Aksoy] Walls by lane: Allow is in group 1 with ALLOWTHRUBITS, Bit1 in group 1 without it, Bit2 in group 2, Wall in none.
export const WALLS = [
  { tid: 10, cls: "ZxWallAllow", x: 200, y: 200 }, { tid: 11, cls: "ZxWallBit1", x: 200, y: 300 }, { tid: 12, cls: "ZxWallBit2", x: 200, y: 400 },
  { tid: 13, cls: "ZxWall", x: 200, y: 500 }, { tid: 17, cls: "ZxWallAllow", x: 400, y: 200 }, { tid: 18, cls: "ZxWall", x: 400, y: 400 },
  { tid: 26, cls: "ZxWallAllow", x: 600, y: 200 }, { tid: 27, cls: "ZxWall", x: 600, y: 400 }, { tid: 19, cls: "ZxWallAllow", x: 300, y: 1050 },
  { tid: 20, cls: "ZxWall", x: 500, y: 1050 }, { tid: 21, cls: "ZxWallAllow", x: 300, y: 900 }, { tid: 22, cls: "ZxWall", x: 500, y: 900 },
  { tid: 23, cls: "ZxWall", x: 800, y: 200 }, { tid: 28, cls: "ZxWallAllow", x: 300, y: 750 }, { tid: 29, cls: "ZxWall", x: 500, y: 750 },
];
const EDNUM = { ZxWall: 20420, ZxWallAllow: 20421, ZxWallBit1: 20422, ZxWallBit2: 20423, ZxReader: 20424, ZxStomper: 20425, ZxRailer: 20426 };
const SHOOTER = 50, READER = 24, DROP_PASS = 60, DROP_STAND = 61, BALL = 80;

// [Doruk-Aksoy] Each check pushes one value; `now` ones are taken in order before the wait and kept in map variables, the rest read after it.
export const CHECKS = [
  { what: "a group-1 mover spawned into an ALLOWTHRUBITS group-1 wall", now: true, words: spawn(S.ZxMover, 200, 200, 0, 101), want: 1 },
  { what: "a group-1 mover spawned into a group-1 wall, neither with ALLOWTHRUBITS", now: true, words: spawn(S.ZxMover, 200, 300, 0, 102), want: 0 },
  { what: "an ALLOWTHRUBITS group-1 mover spawned into that wall", now: true, words: spawn(S.ZxMoverAllow, 200, 300, 0, 103), want: 1 },
  { what: "a group-1 mover spawned into a group-2 wall", now: true, words: spawn(S.ZxMover, 200, 400, 0, 104), want: 0 },
  { what: "an ALLOWTHRUBITS mover spawned into a wall in no group", now: true, words: spawn(S.ZxMoverAllow, 200, 500, 0, 105), want: 0 },
  { what: "a group's mover dropped onto its ALLOWTHRUBITS wall, height", words: [...push(DROP_PASS), PCD.GETACTORZ, ...push(65536), P.DIVIDE], want: 0 },
  { what: "a group's mover dropped onto a wall in no group, height", words: [...push(DROP_STAND), PCD.GETACTORZ, ...push(65536), P.DIVIDE], want: 56 },
  { what: "an ALLOWTHRUBITS wall a TELESTOMP group mover teleported onto, alive", words: alive(26), want: 1 },
  { what: "a wall in no group a TELESTOMP group mover teleported onto, alive", words: alive(27), want: 0 },
  { what: "an ALLOWTHRUBITS wall a group projectile flew through, health", words: health(19), want: 100 },
  { what: "the wall in no group behind it, health", words: health(20), want: 90 },
  { what: "an ALLOWTHRUBITS wall shot by an ALLOWTHRUFLAGS group puff and a puff without ALLOWTHRUFLAGS, health", words: health(21), want: 93 },
  { what: "the wall in no group behind it, health", words: health(22), want: 93 },
  // [Doruk-Aksoy] Rails pierce: the first rail's puff passes its group's wall, the second's hits it, and both hit the wall behind.
  { what: "an ALLOWTHRUBITS wall railed by an ALLOWTHRUFLAGS group puff and a puff without ALLOWTHRUFLAGS, health", words: health(28), want: 93 },
  { what: "the wall in no group behind it, health", words: health(29), want: 86 },
  { what: "DECORATE's ThruBits field read into user_bits", words: callFunc(F.GetUserVariable, [READER, S.user_bits]), want: 5 },
  { what: "APROP_FUA_ThruBits of a group-1 wall", now: true, words: groups(10), want: 1, uzdoom: 0 },
  { what: "an ALLOWTHRUBITS group-1 mover spawned into a wall APROP_FUA_ThruBits put in group 1", now: true,
    words: [...setGroups(23, 1), ...spawn(S.ZxMoverAllow, 800, 200, 0, 106)], want: 1, uzdoom: 0 },
  { what: "APROP_FUA_ThruBits set to groups 1 and 32", now: true, words: [...setGroups(23, TOP_BIT), ...groups(23)], want: TOP_BIT, uzdoom: 0 },
  { what: "CheckActorProperty of those groups", words: callFunc(ACSF.CheckActorProperty, [23, APROP_FUA_ThruBits, TOP_BIT]), want: 1, uzdoom: 0 },
];

// [Doruk-Aksoy] The moves whose outcome is read after the wait: two drops, two teleports, a projectile and two hitscans.
const ACTIONS = [
  ...spawn(S.ZxMover, 400, 200, 80, DROP_PASS), PCD.DROP, ...spawn(S.ZxMover, 400, 400, 80, DROP_STAND), PCD.DROP,
  ...push(72, 70, 0), PCD.LSPEC1 + 2, TeleportOther, ...push(73, 71, 0), PCD.LSPEC1 + 2, TeleportOther,
  ...spawn(S.ZxBall, 100, 1050, 16, BALL), PCD.DROP, ...callFunc(ACSF.SetActorVelocity, [BALL, fixed(16), 0, 0, 0, 0]), PCD.DROP,
  ...callFunc(ACSF.LineAttack, [SHOOTER, 0, 0, 7, S.ZxPuffThru, S.None, fixed(1024), 0, 0]), PCD.DROP,
  ...callFunc(ACSF.LineAttack, [SHOOTER, 0, 0, 7, S.ZxPuffNoFlags, S.None, fixed(1024), 0, 0]), PCD.DROP,
];

// [Doruk-Aksoy] Script 1: the moves, the `now` checks into map variables, a wait for drops and the projectile, then every check's value on one line.
export function buildScript() {
  const now = CHECKS.flatMap((c, i) => (c.now ? [...c.words, PCD.ASSIGNMAPVAR, i] : []));
  const values = CHECKS.flatMap((c, i) => [...push(S[" "]), PCD.PRINTSTRING, ...(c.now ? [PCD.PUSHMAPVAR, i] : c.words), PCD.PRINTNUMBER]);
  return [...ACTIONS, ...now, PCD.DELAYDIRECT, 50, PCD.BEGINPRINT, ...push(S.thru), PCD.PRINTSTRING, ...values, PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 2: the wall's groups after a savegame round trip.
export function buildSavedScript() {
  return [PCD.BEGINPRINT, ...push(S.saved), PCD.PRINTSTRING, ...push(S[" "]), PCD.PRINTSTRING, ...groups(23), PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE];
}

const wall = (bits) => `${bits}\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\tDeath:\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`;
export const DECORATE = [
  `Actor ZxWall ${EDNUM.ZxWall}\n{\n\tRadius 20\n\tHeight 56\n\tHealth 100\n\tMass 100000\n\t+SOLID\n\t+SHOOTABLE\n\t+NOBLOOD\n\t+DONTTHRUST\n${wall("")}`,
  `Actor ZxWallAllow : ZxWall ${EDNUM.ZxWallAllow}\n{\n\tThruBits 1\n\t+ALLOWTHRUBITS\n}\n`,
  `Actor ZxWallBit1 : ZxWall ${EDNUM.ZxWallBit1}\n{\n\tThruBits 1\n}\n`,
  `Actor ZxWallBit2 : ZxWall ${EDNUM.ZxWallBit2}\n{\n\tThruBits 2\n}\n`,
  `Actor ZxMover\n{\n\tRadius 16\n\tHeight 32\n\tThruBits 1\n\t+SOLID\n\t+CANPASS\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`,
  `Actor ZxMoverAllow : ZxMover\n{\n\t+ALLOWTHRUBITS\n}\n`,
  `Actor ZxStomper : ZxMover ${EDNUM.ZxStomper}\n{\n\t+TELESTOMP\n}\n`,
  `Actor ZxBall\n{\n\tRadius 4\n\tHeight 8\n\tDamage (10)\n\tThruBits 1\n\tProjectile\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\tDeath:\n\t\tTNT1 A 1\n\t\tStop\n\t}\n}\n`,
  `Actor ZxPuffThru\n{\n\tThruBits 1\n\t+ALLOWTHRUFLAGS\n\t+ALLOWTHRUBITS\n\t+NOINTERACTION\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 1\n\t\tStop\n\t}\n}\n`,
  `Actor ZxPuffNoFlags : ZxPuffThru\n{\n\t-ALLOWTHRUFLAGS\n}\n`,
  `Actor ZxRailer ${EDNUM.ZxRailer}\n{\n\t+NOINTERACTION\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 35\n\t\tTNT1 A 1 A_CustomRailgun(7, 0, "", "", 1, 0, 0, "ZxPuffThru")\n\t\tTNT1 A 1 A_CustomRailgun(7, 0, "", "", 1, 0, 0, "ZxPuffNoFlags")\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`,
  `Actor ZxReader ${EDNUM.ZxReader}\n{\n\tThruBits 5\n\tvar int user_bits;\n\t+NOINTERACTION\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A 0 NoDelay A_SetUserVar("user_bits", ThruBits)\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n`,
].join("");

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };

export function buildPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1152, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 90, type: 1 });
  for (const w of WALLS) m.thing({ x: w.x, y: w.y, angle: 0, type: EDNUM[w.cls], id: w.tid });
  m.thing({ x: 900, y: 600, angle: 0, type: EDNUM.ZxReader, id: READER });
  m.thing({ x: 100, y: 900, angle: 0, type: THING.MapSpot, id: SHOOTER });
  // [Doruk-Aksoy] The railer fires east along its lane a second after the map starts, before script 1 reads the walls.
  m.thing({ x: 100, y: 750, angle: 0, type: EDNUM.ZxRailer });
  // [Doruk-Aksoy] The stompers wait in a corner, each teleported onto a wall's spot.
  m.thing({ x: 800, y: 800, angle: 0, type: EDNUM.ZxStomper, id: 72 });
  m.thing({ x: 900, y: 800, angle: 0, type: EDNUM.ZxStomper, id: 73 });
  m.thing({ x: 600, y: 200, angle: 0, type: TELEPORT_DEST, id: 70 });
  m.thing({ x: 600, y: 400, angle: 0, type: TELEPORT_DEST, id: 71 });
  const scripts = [{ code: buildScript(), type: SCRIPT.CLOSED, number: 1 }, { code: buildSavedScript(), type: SCRIPT.CLOSED, number: 2 }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] What is wrong with the log against each check's answer, UZDoom's where it differs, and the saved groups (ours only).
export function judgeLog(log, engine = "ours") {
  const text = String(log);
  const line = /thru((?: -?\d+)+)/.exec(text);
  if (!line) return [`script 1 logged no checks (${text.trim().slice(0, 160)})`];
  const got = line[1].trim().split(" ").map(Number);
  if (got.length !== CHECKS.length) return [`script 1 logged ${got.length} values, not ${CHECKS.length}`];
  const want = (c) => (engine === "uzdoom" && "uzdoom" in c ? c.uzdoom : c.want);
  const faults = CHECKS.flatMap((c, i) => (got[i] === want(c) ? [] : [`${c.what} is ${got[i]}, not ${want(c)}`]));
  if (engine === "ours") {
    const saved = /saved (-?\d+)/.exec(text);
    if (!saved) faults.push("script 2 (the groups after a savegame) logged nothing");
    else if (Number(saved[1]) !== TOP_BIT) faults.push(`the groups after a savegame are ${saved[1]}, not ${TOP_BIT}`);
  }
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 70);
  await cap.exec(c, "save fuactl_thrubits.zds", { quietMs: 200 });
  await cap.waitTics(c, 10);
  await cap.exec(c, "load fuactl_thrubits.zds", { quietMs: 300 });
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 5);
  await cap.exec(c, "puke 2", { quietMs: 300 });
  heard.off();
  const faults = judgeLog(heard.text());
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${CHECKS.length} ThruBits checks (spawns, drops, telefrags, a projectile, hitscans, rails, DECORATE and ACS) and the savegame answer as UZDoom's`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];
export const UZDOOM_CHAIN = "wait 35;puke 1;wait 90;quit";

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "thrubits-uzdoom-"));
  const pk3File = path.join(dir, "thrubits.pk3");
  fs.writeFileSync(pk3File, buildPk3());
  const faults = judgeLog(runUzdoom({ pk3: pk3File, map: "MAP01", chain: UZDOOM_CHAIN, dir, extra: ["+sv_nomonsters", "1"] }), "uzdoom");
  console.log(faults.length ? `FAIL UZDoom: ${faults.join("; ")}` : `PASS UZDoom: ${CHECKS.length} checks give these answers (${dir})`);
  process.exit(faults.length ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "thrubits", wad: buildPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
