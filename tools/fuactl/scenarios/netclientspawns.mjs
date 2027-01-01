// [MGOOOOOO] What a class's own states spawn on each client, once each time the server's actor runs them: from the tics with no time of a death, a pain, a jump, a script's state and a spawn, from a
// missile and a fast projectile in flight, from one that sticks and one that burrows, from a loop a jump shortens and one a jump leads around, from loops of parts of a tic and one below a slowed label, from a class that asks a script, on a point-blank hit and a far one, from a thing switched on, turned on the spot, from a player's own steps, pain and death,
// and on a late joiner from what stands there; exit 0 when no client misses one or makes two, also on a map that has handed out more than half of its net ids.
//
// usage:  node scenarios/netclientspawns.mjs [port] [--config level2|legacy|snap3|snap3highids]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, callSpecial, gotoWord, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, playsPlayers, readEngineLog, addClient } from "../src/netplay.mjs";

const ROUNDS = 3, GAP = 35, WAKE = 1, HURT = 2, KILL = 3, NAME = 4, IDS = 5, SEND = 6, ANSWER = 901, WALL = 1280, SPOT_X = 1000, ROW = 96, FAR_X = 9000, PLAYER_TID = 900, NEW_TID = 800, STARTS = 320, GROWN = 2, FIRST_TIC = 30;
const mark = (cls, more = "0, 0, 0, 0, 0, 0, 0", flags = "") => `A_SpawnItemEx("${cls}", ${more}, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE${flags})`;
// [MGOOOOOO] The frames of a ring, eight effects of a tic with a turn ahead of each, the first with a label if it has one.
const ringOf = (key, label = "") => Array.from({ length: 8 }, (_, i) => [`${i ? "" : label}BAL1 A 0 A_SetAngle(angle + 45)`, `BAL1 A 0 ${mark(`ZxMark_${key}`, "0, 0, 0, 4, 0, 0, 0")}`]).flat();
// [MGOOOOOO] Each subject: how a round starts it, its states a line each, and what one round leaves on a client.
const SUBJECTS = [
  { key: "pop", says: "a death of tics with no time", how: "shoot", states: ["Spawn: BAL1 A 1", "Loop", `Death: TNT1 A 0 ${mark("ZxMark_pop")}`, "Stop"] },
  { key: "tail", says: "the last tic of a death", how: "shoot", states: ["Spawn: BAL1 A 1", "Loop", "Death: MISL B 4", `TNT1 A 0 ${mark("ZxMark_tail")}`, "Stop"] },
  { key: "near", says: "a point-blank hit", how: "near", states: ["Spawn: BAL1 A 1", "Loop", `Death: MISL B 4 ${mark("ZxMark_near")}`, "Stop"] },
  { key: "tracer", says: "a fast projectile's hit", how: "shoot", parent: "FastProjectile", states: [`Spawn: BAL1 A 1 ${mark("ZxMark_flight")}`, "Loop", `Death: BAL1 C 4 ${mark("ZxMark_tracer")}`, "Stop"] },
  { key: "lamp", says: "the start of a spawn", how: "spawn", states: ["Spawn: TNT1 A 0", `TNT1 A 0 ${mark("ZxMark_lamp")}`, "BAL1 AB 4", "Goto Spawn+2"] },
  { key: "onetic", says: "a spawn of one tic", how: "spawn", states: ["Spawn: TNT1 A 1", `TNT1 A 0 ${mark("ZxMark_onetic")}`, "BAL1 AB 4", "Goto Spawn+2"] },
  { key: "nodelay", says: "a spawn's own state", how: "spawn", states: [`Spawn: BAL1 A 4 NoDelay ${mark("ZxMark_nodelay")}`, "BAL1 B 4", "Goto Spawn+1"] },
  { key: "fork", says: "a spawn that jumps", how: "spawn", states: ["Spawn: TNT1 A 0", 'TNT1 A 0 A_JumpIf(1 == 1, "Side")', "BAL1 A -1", "Stop", `Side: TNT1 A 0 ${mark("ZxMark_fork")}`, "BAL1 B -1", "Stop"] },
  { key: "same", says: "a state given as it spawns", how: "same", states: ["Spawn: POSS A -1", "Stop", `Go: POSS B 0 ${mark("ZxMark_same")}`, "POSS B 4", "Stop"] },
  { key: "stuck", says: "a missile that sticks", how: "shoot", props: "+STICKY", states: ["Spawn: BAL1 A 1", "Loop", `Stick: BAL1 C 8 ${mark("ZxMark_stuck")}`, "BAL1 C -1", "Stop"] },
  { key: "dug", says: "a missile that burrows", how: "shoot", props: "+CANBURROW +BURROWDEADENDS BurrowDistance 32", states: ["Spawn: BAL1 A 1", "Loop", `Burrow: BAL1 D 8 ${mark("ZxMark_dug")}`, "BAL1 D -1", "Stop"] },
  { key: "missile", says: "a missile's hit", how: "shoot", states: [`Spawn: BAL1 A 1 ${mark("ZxMark_trail")}`, "Loop", `Death: BAL1 C 4 ${mark("ZxMark_missile")}`, "Stop"] },
  { key: "far", says: "a far missile's hit", how: "far", states: ["Spawn: BAL1 A 1", "Loop", `Death: BAL1 C 4 ${mark("ZxMark_far")}`, "Stop"] },
  { key: "farlamp", says: "the start of a far spawn", how: "farspawn", states: ["Spawn: TNT1 A 0", `TNT1 A 0 ${mark("ZxMark_farlamp")}`, "BAL1 AB 4", "Goto Spawn+2"] },
  { key: "plain", says: "a timed state", how: "spawn", states: ["Spawn: BAL1 A 4", `BAL1 B 4 ${mark("ZxMark_plain")}`, "BAL1 A 4", "Stop"] },
  { key: "grown", says: "the last tic of a thing that grew", how: "spawn", states: ["Spawn: BAL1 A 4", `BAL1 B 8 A_SetScale(${GROWN})`, `TNT1 A 0 ${mark("ZxMark_grown", undefined, " | SXF_TRANSFERSCALE")}`, "Stop"] },
  { key: "lastring", says: "a ring in the last tic of a thing", how: "spawn", want: 8, states: ["Spawn: BAL1 A 8", ...ringOf("lastring"), "Stop"] },
  { key: "sent", says: "the last tic of a thing a script sends there", how: "spawn", states: ["Spawn: BAL1 A 6", `BAL1 B 6 ACS_ExecuteAlways(${SEND}, 0)`, "Stop", `Go: TNT1 A 0 ${mark("ZxMark_sent")}`, "Stop"] },
  { key: "asks", says: "a class that asks a script", how: "spawn", states: ["Spawn: BAL1 A 4", `BAL1 B 4 ${mark("ZxMark_asks")}`, `BAL1 A 4 A_JumpIf(ACS_ExecuteWithResult(${ANSWER}, 0) == 1, "Never")`, "Stop", "Never: BAL1 A -1", "Stop"] },
  { key: "labels", says: "a frame after a jump whose second label asks a script", how: "spawn", states: ["Spawn: BAL1 A 4", `BAL1 B 1 A_Jump(256, 1, ACS_ExecuteWithResult(${ANSWER}, 0) + 1)`, `BAL1 B 4 ${mark("ZxMark_labels")}`, "BAL1 A 4", "Stop"] },
  { key: "hurt", says: "a pain", how: "hurt", states: ["Spawn: POSS A -1", "Stop", `Pain: POSS G 0 ${mark("ZxMark_hurt")}`, "POSS G 3", "Goto Spawn"] },
  { key: "aim", says: "a jump", how: "state", states: ["Spawn: POSS A -1", "Stop", 'Go: POSS B 3 A_Jump(256, "Shoot")', "Stop", `Shoot: POSS E 0 ${mark("ZxMark_aim")}`, "POSS E 4", "Goto Spawn"] },
  { key: "told", says: "a state a script sets", how: "state", states: ["Spawn: POSS A -1", "Stop", `Go: POSS B 0 ${mark("ZxMark_told")}`, "POSS B 4", "Goto Spawn"] },
  { key: "ring", says: "a ring", how: "state", want: 8, states: ["Spawn: BAL1 A -1", "Stop", ...ringOf("ring", "Go: "), "BAL1 A 5", "Goto Spawn"] },
  { key: "lit", says: "a thing switched on", how: "switch", parent: "SwitchableDecoration", states: ["Spawn: BAL1 A -1", "Stop", `Active: BAL1 B 10 ${mark("ZxMark_lit")}`, "Goto Spawn"] },
  { key: "herald", says: "a message", how: "state", want: 0, states: ["Spawn: BAL1 A -1", "Stop", 'Go: BAL1 B 5 A_Log("ZXHERALD")', 'BAL1 B 5 A_PrintBold("ZXBOLD")', "Goto Spawn"] },
  { key: "quick", says: "a loop its jump shortens", how: "loop", want: 0, about: 18, states: ["Spawn: BAL1 A -1", "Stop", `Go: TNT1 A 0 ${mark("ZxMark_quick")}`, 'TNT1 A 0 A_Jump(256, "Side")', "BAL1 A 6", "Goto Go", "Side: BAL1 B 2", "Goto Go"] },
  { key: "skip", says: "a frame its loop's jump goes around first", how: "loop", want: 0, about: 5, states: ["Spawn: BAL1 A -1", "Stop", 'Go: TNT1 A 0 A_Jump(256, "Side")', `BAL1 A 6 ${mark("ZxMark_skip")}`, "Goto Go", "Side: BAL1 B 2", "Goto Go+1"] },
  { key: "parts", says: "a flight's loop of parts of a tic", how: "shoot", want: 0, laps: 22, first: 2, miss: 1, states: ["Spawn: BAL1 A 0.3", `BAL1 B 0.3 ${mark("ZxMark_parts")}`, "Loop", "Death: BAL1 C 4", "Stop"] },
  { key: "over", says: "a flight's loop of a little over a tic", how: "shoot", want: 0, laps: 11, states: ["Spawn: BAL1 A 0.6", `BAL1 B 0.6 ${mark("ZxMark_over")}`, "Loop", "Death: BAL1 C 4", "Stop"] },
  { key: "slowed", says: "a loop below a slowed label that another part of the class plays", how: "loop", want: 0, about: 16, props: 'fua_AnimSpeed "See", 0.5', states: ["Spawn: BAL1 A -1", "Stop", "See: BAL1 B 2", `Round: BAL1 C 2 ${mark("ZxMark_slowed")}`, "Loop", "Go: BAL1 D 4", "Goto Round"] },
  { key: "looper", says: "a script a state ends", how: "state", want: 0, states: ["Spawn: BAL1 A -1", "Stop", 'Go: BAL1 B 15 ACS_NamedExecute("ZxLoop", 0)', 'BAL1 B 5 ACS_NamedTerminate("ZxLoop", 0)', "Goto Spawn"] },
];
const SHOT = "Projectile Radius 4 Height 4 Speed 20 Damage 0", STILL = "+NOGRAVITY Radius 4 Height 4";
// [MGOOOOOO] What a late joiner's client makes for itself: the first tic's of each thing still standing.
const STANDING = ["lamp", "onetic", "nodelay", "farlamp"];
const PROPS = { shoot: SHOT, near: SHOT, far: SHOT, spawn: STILL, farspawn: STILL, same: STILL, hurt: "Radius 16 Height 56 Health 1000 PainChance 256 +SOLID +SHOOTABLE +NOBLOOD", state: STILL, loop: STILL, switch: STILL };
const actor = (name, props, states) => `ACTOR ${name}\n{\n${props}\nStates\n{\n${states.join("\n")}\n}\n}\n`;
const LASTING = ["Spawn: TNT1 A 3000", "Stop"];
const DECORATE = [
  ...SUBJECTS.map((s, i) => actor(`Zx_${s.key}${s.parent ? ` : ${s.parent}` : ""} ${30600 + i}`, `${PROPS[s.how]} ${s.props || ""}`, s.states)),
  ...[...SUBJECTS.map((s) => s.key), "flight", "trail", "ouch", "moan", "died"].map((k) => actor(`ZxMark_${k}`, "+CLIENTSIDEONLY +NOINTERACTION", LASTING)),
  "ACTOR ZxLeaves : LeafSpawner 30640 { }\n",
  actor("ZxSign 30641", STILL, ["Spawn: POSS A 1 A_FaceConsolePlayer", "Loop"]),
  "ACTOR ZxPower : Inventory { Inventory.MaxAmount 1 }\n",
  actor("ZxPlayer : DoomPlayer", 'Player.StartItem "Pistol"\nPlayer.StartItem "Fist"', [`See: PLAY A 4 ${mark("ZxAura")}`, "PLAY BCD 4", "Loop", `Pain: PLAY G 0 ${mark("ZxMark_ouch")}`, 'PLAY G 0 A_PrintBold("ZXOUCH")', 'PLAY G 0 A_Log("ZXMOAN")', `PLAY G 8 ${mark("ZxMark_moan")}`, "Goto Spawn", `Death: PLAY H 0 ${mark("ZxMark_died")}`, "PLAY HIJKLM 6", "PLAY N -1", "Stop"]),
  actor("ZxAura", "+CLIENTSIDEONLY +NOINTERACTION", ["Spawn: TNT1 A 1", 'TNT1 A 0 A_JumpIfInTargetInventory("ZxPower", 1, "Show")', "TNT1 A 3000", "Stop", "Show: BAL1 A 3000", "Stop"]),
].join("\n");

const tidOf = (i) => 100 + i, yOf = (i) => ROW * (i + 1);
const num = (v) => [PCD.PUSHNUMBER, v];
const START = {
  shoot: (s, i) => [...num(tidOf(i)), ...num(i), ...num(0), ...num(160), ...num(0), ...num(0), ...num(0), PCD.SPAWNPROJECTILE],
  spawn: (s, i) => [...callFunc(ACSF.SpawnSpotForced, [i, tidOf(i), 0, 0]), PCD.DROP],
  hurt: (s, i) => callSpecial(119, [tidOf(i), 1, 0]),
  state: (s, i) => [...num(tidOf(i)), ...num(SUBJECTS.length), ...num(1), PCD.SETACTORSTATE, PCD.DROP],
  switch: (s, i) => callSpecial(SPECIAL.Thing_Activate, [tidOf(i)]),
};
START.loop = START.state;
START.near = START.far = START.shoot;
START.farspawn = START.spawn;
START.same = (s, i) => [...callFunc(ACSF.SpawnSpotForced, [i, tidOf(i), NEW_TID, 0]), PCD.DROP, ...num(NEW_TID), ...num(SUBJECTS.length), ...num(1), PCD.SETACTORSTATE, PCD.DROP];
// [MGOOOOOO] More net ids than half of what there are, handed out by actors gone in the tic they came, some a tic, so what comes after has one with its top bit set.
const HIGH_IDS = 33000, IDS_A_TIC = 1000, IDS_TICS = HIGH_IDS / IDS_A_TIC;
const handOut = [...Array.from({ length: IDS_A_TIC }, () => [...callFunc(ACSF.SpawnSpotForced, [SUBJECTS.findIndex((s) => s.key === "told"), tidOf(0), NEW_TID, 0]), PCD.DROP, ...callSpecial(SPECIAL.Thing_Remove, [NEW_TID])]).flat(),
  PCD.DELAYDIRECT, 1, PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0, ...num(IDS_TICS), PCD.LT];
// [MGOOOOOO] The kinds a round starts from a map spot, and where each stands.
const FROM_SPOT = Object.keys(START).filter((how) => /^(shoot|near|far|spawn|farspawn|same)$/.test(how));
const xOf = (s) => (s.how.startsWith("far") ? FAR_X + SPOT_X : s.how === "near" ? WALL - 8 : SPOT_X);

export function buildSpawnsPk3() {
  const m = new UdmfMap(), height = ROW * (SUBJECTS.length + 1);
  for (const x of [0, FAR_X]) m.room(x, 0, x + WALL, height, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[128 + STARTS, 128], [128 + STARTS, height - 128]]);
  SUBJECTS.forEach((s, i) => m.thing({ x: xOf(s), y: yOf(i), height: 64, angle: 0, type: FROM_SPOT.includes(s.how) ? THING.MapSpot : 30600 + i, id: tidOf(i) }));
  m.thing({ x: 640, y: 640, angle: 0, type: 30640, arg0: 10, arg1: 10 });
  m.thing({ x: 288, y: 640, height: 64, angle: 0, type: 30641 });
  const round = [...SUBJECTS.flatMap((s, i) => START[s.how](s, i)), PCD.DELAYDIRECT, GAP];
  // [MGOOOOOO] The loops stand still again once the rounds are over.
  const rest = SUBJECTS.flatMap((s, i) => (s.how === "loop" ? [...num(tidOf(i)), ...num(SUBJECTS.length + 2), ...num(1), PCD.SETACTORSTATE, PCD.DROP] : []));
  const scripts = [{ number: WAKE, type: SCRIPT.CLOSED, code: [...Array.from({ length: ROUNDS }, () => round).flat(), ...rest, PCD.TERMINATE] },
    ...[[HURT, 5], [KILL, 110]].map(([number, amount]) => ({ number, type: SCRIPT.CLOSED, code: [...[0, 1].flatMap((n) => callSpecial(SPECIAL.Thing_Damage, [PLAYER_TID + n, amount, 0])), PCD.TERMINATE] })),
    { number: SEND, type: SCRIPT.CLOSED, code: [...num(0), ...num(SUBJECTS.length), ...num(1), PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE] },
    { number: IDS, type: SCRIPT.CLOSED, code: (start) => [...handOut, PCD.IFGOTO, gotoWord(start)[1], PCD.TERMINATE] },
    { number: NAME, type: SCRIPT.ENTER, code: [...num(0), ...num(PLAYER_TID), PCD.PLAYERNUMBER, PCD.ADD, PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID, PCD.TERMINATE] },
    { number: ANSWER, type: SCRIPT.CLOSED, args: 1, code: [PCD.BEGINPRINT, ...num(SUBJECTS.length + 3), PCD.PRINTSTRING, PCD.ENDLOG, ...num(0), PCD.SETRESULTVALUE, PCD.TERMINATE] },
    { name: "ZxLoop", type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, code: [...Array.from({ length: 200 }, () => [PCD.BEGINPRINT, ...num(SUBJECTS.length + 1), PCD.PRINTSTRING, PCD.ENDLOG, PCD.DELAYDIRECT, 3]).flat(), PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, [...SUBJECTS.map((s) => `Zx_${s.key}`), "Go", "ZXLOOP", "Spawn", "ZXANSWER"]) })) },
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: 'gameinfo\n{\nplayerclasses = "ZxPlayer"\n}\nmap MAP01 "Spawns"\n{\n}\n' }]);
}

// [MGOOOOOO] How many ways the ring's markers went, each a direction from where they began, in eighths of a turn.
export const waysOf = (rows, x, y) => new Set(rows.map((r) => Math.round(Math.atan2(r.y - y, r.x - x) / (Math.PI / 4)) & 7)).size;

// [MGOOOOOO] A log file of each client's own, which alone holds what is printed in the middle of its screen: what they say so far, and their folder taken away.
async function openLogs(set) {
  const dirs = set.clients.map(() => fs.mkdtempSync(path.join(os.tmpdir(), "zx-mid-")));
  await Promise.all(set.clients.map((m, i) => cap.exec(m.c, `logfile "${path.join(dirs[i], "mid.log").replaceAll("\\", "/")}"`, { quietMs: 60 })));
  return { read: (i) => fs.readdirSync(dirs[i]).map((f) => fs.readFileSync(path.join(dirs[i], f), "latin1")).join("\n"),
    async close() {
      await Promise.all(set.clients.map((m) => cap.exec(m.c, "logfile", { quietMs: 60 })));
      for (const dir of dirs) fs.rmSync(dir, { recursive: true, force: true });
    } };
}

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player"), eye = set.clients.find((c) => c.role === "observer"), lines = [];
  const line = (ok, what, says) => lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${what}: ${says}`);
  await cap.waitTics(sc, 35);
  if (config.highIds) {
    await cap.exec(sc, `puke ${IDS}`, { quietMs: 30 });
    await cap.waitTics(sc, IDS_TICS + 10);
  }
  const logs = await openLogs(set);
  // [MGOOOOOO] The power their aura asks for, given once both watch.
  await cap.exec(player.c, "give ZxPower", { quietMs: 60 });
  await cap.waitTics(sc, 10);
  await cap.exec(player.c, "+forward", { quietMs: 30 });
  await cap.exec(sc, `puke ${WAKE}`, { quietMs: 30 });
  await cap.waitTics(sc, 40);
  await cap.exec(player.c, "-forward", { quietMs: 30 });
  await cap.waitTics(sc, ROUNDS * GAP + 35);
  const seen = await Promise.all(set.clients.map(({ c }) => actorRows(c, { all: true, mirrors: true })));
  const count = (rows, cls) => rows.filter((r) => r.c === cls).length;
  const each = (f) => seen.map((_, i) => [set.clients[i], i]).map(([m, i]) => `${who(m)} ${f(seen[i], m)}`).join(", ");
  if (process.env.ZX_CHANGES_LOG) console.log(JSON.stringify(seen[1].find((r) => r.c === "ZxSign")));
  for (const s of SUBJECTS.filter((x) => x.want !== 0)) {
    const want = (s.want ?? 1) * ROUNDS, got = (rows) => count(rows, `ZxMark_${s.key}`);
    line(seen.every((r) => got(r) === want), s.says, each((r) => `made ${got(r)} of ${want}`));
  }
  const steps = ROUNDS * Math.floor((WALL - SPOT_X) / 20);
  for (const [key, says] of [["flight", "a fast projectile's flight"], ["trail", "a missile's flight"]])
    line(seen.every((r) => Math.abs(count(r, `ZxMark_${key}`) - steps) <= ROUNDS * 2), says, each((r) => `made ${count(r, `ZxMark_${key}`)} of ${steps} or so`));
  // [MGOOOOOO] The old netcode's own copies go around that frame too and make it twice, as they do on main.
  for (const { key, says, about } of SUBJECTS.filter((s) => s.about && playsPlayers(config)))
    line(seen.every((r) => Math.abs(count(r, `ZxMark_${key}`) - about * ROUNDS) <= ROUNDS), says, each((r) => `made ${count(r, `ZxMark_${key}`)} of ${about * ROUNDS} or so`));
  // [MGOOOOOO] The passes the server's own missile makes in the 13 tics it flies, its first tic's all of them, and of a loop shorter than a tic one a flight may go in the second, where a client hears of it two tics late.
  for (const { key, says, laps, first = 0, miss = 0 } of SUBJECTS.filter((s) => s.laps && playsPlayers(config))) {
    const early = (rows) => rows.filter((r) => r.c === `ZxMark_${key}` && r.x <= SPOT_X + FIRST_TIC).length;
    line(seen.every((r) => count(r, `ZxMark_${key}`) <= laps * ROUNDS && count(r, `ZxMark_${key}`) >= (laps - miss) * ROUNDS && early(r) >= first * ROUNDS), says,
      each((r) => `made ${count(r, `ZxMark_${key}`)} of ${laps * ROUNDS}${first ? ` and ${early(r)} of ${first * ROUNDS} in its first tic` : ""}`));
  }
  for (const [key, says] of [["ring", "the ring's ways"], ["lastring", "the ways of the ring in a last tic"]]) {
    const at = yOf(SUBJECTS.findIndex((s) => s.key === key)), ways = seen.map((r) => waysOf(r.filter((x) => x.c === `ZxMark_${key}`), SPOT_X, at));
    line(ways.every((n) => n === 8), says, set.clients.map((m, i) => `${who(m)} sent them ${ways[i]} of 8 ways`).join(", "));
  }
  const sizes = seen.map((r) => r.filter((x) => x.c === "ZxMark_grown").map((x) => x.sx));
  line(sizes.every((l) => l.length > 0 && l.every((x) => x === GROWN)), "the size a thing that grew hands on", set.clients.map((m, i) => `${who(m)} made ${sizes[i].length} at scale ${sizes[i].join("/") || "none"}, the server's thing being at ${GROWN}`).join(", "));
  line(seen.every((r) => count(r, "Leaf1") + count(r, "Leaf2") > 0), "a leaf spawner", each((r) => `shows ${count(r, "Leaf1") + count(r, "Leaf2")} leaves`));
  const said = (word) => set.clients.map((m, i) => (/BOLD|OUCH/.test(word) ? logs.read(i) : readEngineLog(m.inst)).split(word).length - 1);
  const told = (word, want, what) => line(said(word).every((n) => n === want), what, set.clients.map((m, i) => `${who(m)} got it ${said(word)[i]} times of ${want}`).join(", "));
  told("ZXHERALD", ROUNDS, "a message in the console");
  told("ZXBOLD", ROUNDS, "a message to everybody");
  // [MGOOOOOO] The old netcode's copies ask it too, as they do on main.
  if (playsPlayers(config)) told("ZXANSWER", 0, "a script only the server is asked");
  const loops = said("ZXLOOP");
  await cap.waitTics(sc, 35);
  const on = said("ZXLOOP");
  line(loops.every((n, i) => n > 0 && on[i] === n), "a script a state ends", set.clients.map((m, i) => `${who(m)} ran it ${loops[i]} times, and ${on[i] - loops[i]} more after its end`).join(", "));
  const auras = seen.map((r) => r.filter((x) => x.c === "ZxAura")), shown = (list) => list.filter((x) => x.sprite?.startsWith("BAL1")).length;
  line(auras.every((a) => a.length > 0 && shown(a) === a.length), "a runner's aura", set.clients.map((m, i) => `${who(m)} shows ${shown(auras[i])} of ${auras[i].length}`).join(", "));
  if (process.env.ZX_CHANGES_LOG) console.log(readEngineLog(eye.inst).split(/\r?\n/).slice(-12).join("\n"));
  // [MGOOOOOO] Both players hurt, then killed, on each other's screen and their own; the script's own round is over, so nothing else is made.
  const both = set.clients.slice(), ownRow = (m, r) => (r.x < 128 + STARTS / 2) === (m.player === 0);
  for (const [script, key, says] of [[HURT, "ouch", "the players' pain"], [0, "moan", "the players' pain in its timed state"], [KILL, "died", "the players' deaths"]]) {
    if (script) await cap.exec(sc, `puke ${script}`, { quietMs: 30 });
    if (script) await cap.waitTics(sc, 30);
    const got = await Promise.all(both.map(async (m) => {
      const marks = (await actorRows(m.c, { all: true, mirrors: true })).filter((r) => r.c === `ZxMark_${key}`), own = marks.filter((r) => ownRow(m, r)).length;
      return [own, marks.length - own];
    }));
    if (key === "moan") { told("ZXOUCH", 2, "the players' message to everybody"); told("ZXMOAN", 2, "the players' message in the console"); }
    line(got.every(([own, other]) => own === 1 && other === 1), says, both.map((m, i) => `${who(m)} made ${got[i][0]} of 1 on its own and ${got[i][1]} of 1 on the other`).join(", "));
  }
  await logs.close();
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 40);
  const rows = await actorRows(late.c, { all: true, mirrors: true });
  line(STANDING.every((k) => count(rows, `ZxMark_${k}`) === ROUNDS), "a late joiner", `made ${STANDING.map((k) => `${count(rows, `ZxMark_${k}`)} of ${ROUNDS} for ${SUBJECTS.find((s) => s.key === k).says}`).join(", ")}`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 1, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "snap3highids", players: 1, observers: 1, highIds: true, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netclientspawns", wad: buildSpawnsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
