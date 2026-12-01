// [Doruk-Aksoy] MBF21 codepointers switched from DSDA's ways to UZDoom's: exit 0 when A_MonsterProjectile's missile flies at its own Speed toward a
// target on a ledge, A_JumpIfCloser measures the exact distance across the ground, a massacred actor's A_SpawnObject spawns no monster, a
// DeHackEd jump to frame 0 removes its actor, and a player's DeHackEd NoiseAlert, with no target, wakes nobody, offline and on a server whose
// clients get the missile as the server holds it.
//
// usage:  node scenarios/mbfuzalign.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, checksScript, counterValue, judgeChecksCounter, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const COUNTER_CVAR = "zx_uzalign";
export const STRINGS = [COUNTER_CVAR, "ZxCloserSeen", "ZxSpawned", "ZxHeard"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const TID = { nulled: 20 };
export const BOLT_SPEED = 10, SPEED_TOLERANCE = 0.03;
// [Doruk-Aksoy] The closer-checker sits 71 units along each axis from the player: 100.4 exact, about 107 by P_AproxDistance, either side of 103.
export const CLOSER_OFFSET = 71, CLOSER_DISTANCE = 103;
export const PLAYER = { x: 1216, y: 576 };
export const LEDGE = { x0: 1024, y0: 384, x1: 1408, y1: 768, height: 128 };
// [Doruk-Aksoy] A listener facing away behind a solid pillar, out of every player's sight, which only a sound alert wakes.
export const LISTENER = { x: 256, y: 900 }, PILLAR = { x0: 320, y0: 800, x1: 384, y1: 1000 };

export const DECORATE = [
  "actor ZxBolt", "{", "\tRadius 6", "\tHeight 8", `\tSpeed ${BOLT_SPEED}`, "\tDamage 0", "\tProjectile", "\tStates", "\t{", "\tSpawn:", "\t\tBAL1 A -1", "\t\tStop", "\t}", "}",
  "actor ZxShooter 20371", "{", "\tHealth 1000", "\tRadius 20", "\tHeight 56", "\tMonster", "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A 4 A_Look", "\t\tLoop",
  "\tSee:", "\t\tPOSS E 10 A_FaceTarget", '\t\tPOSS F 2 A_MonsterProjectile("ZxBolt", 0, 0, 0, 0)', "\t\tLoop", "\t}", "}",
  "actor ZxCloser 20372", "{", "\tHealth 1000", "\tRadius 20", "\tHeight 56", "\tMonster", "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A 4 A_Look", "\t\tLoop",
  "\tSee:", `\t\tPOSS A 2 A_JumpIfCloser(${CLOSER_DISTANCE}, "Seen")`, "\t\tPOSS A -1", "\t\tStop",
  "\tSeen:", '\t\tPOSS A 1 A_SpawnItemEx("ZxCloserSeen")', "\t\tPOSS A -1", "\t\tStop", "\t}", "}",
  "actor ZxCloserSeen", "{", "\t+NOGRAVITY", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A -1", "\t\tStop", "\t}", "}",
  "actor ZxSpawner 20373", "{", "\tHealth 10", "\tRadius 20", "\tHeight 56", "\tMonster", "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A -1", "\t\tStop",
  // [Doruk-Aksoy] The spawn waits out the massacre's own pass, which would otherwise kill what it spawned and hide it from the count.
  "\tDeath:", "\t\tTNT1 A 3", '\t\tTNT1 A 1 A_SpawnObject("ZxSpawned", 0, 0, 0, 0, 0, 0, 0)', "\t\tTNT1 A -1", "\t\tStop", "\t}", "}",
  "actor ZxSpawned", "{", "\tHealth 10", "\tRadius 20", "\tHeight 56", "\tMonster", "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A -1", "\t\tStop", "\t}", "}",
  "actor ZxListener 20374", "{", "\tHealth 1000", "\tRadius 20", "\tHeight 56", "\tMonster", "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A 4 A_Look", "\t\tLoop",
  "\tSee:", '\t\tPOSS A 1 A_SpawnItemEx("ZxHeard")', "\t\tPOSS A -1", "\t\tStop", "\t}", "}",
  "actor ZxHeard", "{", "\t+NOGRAVITY", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A -1", "\t\tStop", "\t}", "}",
  ""].join("\n");

// [Doruk-Aksoy] A DEHEXTRA thing whose second frame runs A_JumpIfHealthBelow with no state (frame 0) under a threshold its health is below, and the pistol's ready frame (10) a NoiseAlert.
export const DEHACKED = [
  "Patch File for DeHackEd v3.0", "", "Doom version = 2021", "Patch format = 6", "",
  "Thing 155", "ID # = 20370", "Initial frame = 1120", "",
  "Frame 1120", "Duration = 1", "Next frame = 1121", "",
  "Frame 1121", "Duration = 1", "Next frame = 1122", "Args2 = 100000", "",
  "Frame 1122", "Duration = -1", "Next frame = 1122", "",
  "[CODEPTR]", "FRAME 1121 = JumpIfHealthBelow", "FRAME 10 = NoiseAlert", "",
].join("\n");

export const READ = {
  tidcount: (tid) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, tid, PCD.THINGCOUNT],
  classcount: (name) => [PCD.PUSHNUMBER, S[name], PCD.PUSHNUMBER, 0, PCD.THINGCOUNTNAME],
};
export const CHECKS = [
  ["a DeHackEd jump to frame 0 removes its actor", "tidcount", TID.nulled, 0],
  ["A_JumpIfCloser measures the exact distance", "classcount", "ZxCloserSeen", 1],
  ["a massacred actor's A_SpawnObject spawns no monster", "classcount", "ZxSpawned", 0],
  ["a player's NoiseAlert, with no target, wakes nobody", "classcount", "ZxHeard", 0],
];

export function buildUzAlignMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(LEDGE.x0, LEDGE.y0, LEDGE.x1, LEDGE.y1, { heightfloor: LEDGE.height, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    room, () => ({ texturebottom: "STARTAN2" }));
  m.block(PILLAR.x0, PILLAR.y0, PILLAR.x1, PILLAR.y1, { heightfloor: 0, heightceiling: 0, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    room, () => ({ texturetop: "STARTAN2", texturebottom: "STARTAN2" }));
  m.thing({ x: PLAYER.x, y: PLAYER.y, angle: 180, type: 1 });
  addPlayerStarts(m, [[PLAYER.x, PLAYER.y + 96], [PLAYER.x, PLAYER.y - 96]]);
  m.thing({ x: 256, y: PLAYER.y, angle: 0, type: 20371 });
  m.thing({ x: PLAYER.x - CLOSER_OFFSET, y: PLAYER.y - CLOSER_OFFSET, angle: 45, type: 20372 });
  m.thing({ x: 256, y: 192, angle: 0, type: 20373 });
  m.thing({ x: 512, y: 192, angle: 0, type: 20370, id: TID.nulled });
  m.thing({ x: LISTENER.x, y: LISTENER.y, angle: 180, type: 20374 });
  return m;
}

export function buildUzAlignPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildUzAlignMap(), { behavior: acsScripts([{ code: checksScript(CHECKS, READ), open: false, number: 1 }], STRINGS) })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "dehacked.txt", data: DEHACKED },
    { name: "cvarinfo.txt", data: `server int ${COUNTER_CVAR} = 0;\n` },
  ]);
}

// [Doruk-Aksoy] The bolt's speed in one instance's rows, its snapshot mirror where it has one, or null without a bolt.
export function boltSpeed(rows) {
  const mine = rows.filter((r) => r.c === "ZxBolt");
  const r = mine.find((x) => x.mirror) || mine[0];
  return r ? { speed: Math.hypot(r.vx, r.vy, r.vz), climbs: r.vz > 0 } : null;
}

// [Doruk-Aksoy] A client's velocity for a bolt the server holds is kept to quarter units on the wire, so a client is held to the server's within that.
export const CLIENT_VELOCITY_TOLERANCE = 0.26;

// [Doruk-Aksoy] Where a client's copy of one of the server's bolts differs from it by more than the wire's rounding, or the client has none of them.
export function judgeClientBolts(serverRows, clientRows) {
  const server = new Map(serverRows.filter((r) => r.c === "ZxBolt").map((r) => [r.netid, r]));
  const shared = clientRows.filter((r) => r.c === "ZxBolt" && server.has(r.netid));
  if (!shared.length) return ["holds none of the server's bolts"];
  return shared.flatMap((c) => {
    const s = server.get(c.netid);
    const off = Math.max(Math.abs(c.vx - s.vx), Math.abs(c.vy - s.vy), Math.abs(c.vz - s.vz));
    return off > CLIENT_VELOCITY_TOLERANCE ? [`bolt ${c.netid} at (${c.vx}, ${c.vy}, ${c.vz}), the server's (${s.vx}, ${s.vy}, ${s.vz})`] : [];
  });
}

// [Doruk-Aksoy] Where a bolt reading is off: missing, not climbing toward the ledge, or faster or slower than its Speed.
export function judgeBolt(bolt) {
  if (!bolt) return ["no ZxBolt was fired"];
  const faults = [];
  if (!bolt.climbs) faults.push("the bolt does not climb toward the target on the ledge");
  if (Math.abs(bolt.speed - BOLT_SPEED) > SPEED_TOLERANCE) faults.push(`the bolt flies at ${bolt.speed.toFixed(3)}, not its Speed ${BOLT_SPEED}`);
  return faults;
}

// [Doruk-Aksoy] Waits for the shooter's bolt (sampled for two seconds), then massacres, pukes the checks and reads the counter.
async function runChecks(cs, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }), rows = actorRows } = deps;
  const [server] = cs;
  await waitTics(server, 20);
  // [Doruk-Aksoy] Every instance's rows read together once the server has a bolt in flight, the shooter firing on a loop.
  let seen = cs.map(() => []);
  for (let i = 0; i < 20; i++) {
    seen = [];
    for (const c of cs) seen.push(await rows(c, { mirrors: 1 }));
    if (boltSpeed(seen[0])) break;
    await waitTics(server, 3);
  }
  await exec(server, "kill monsters");
  await waitTics(server, 5);
  await exec(server, "puke 1");
  await waitTics(server, 3);
  return { seen, counter: judgeChecksCounter(CHECKS, counterValue(await exec(server, COUNTER_CVAR), COUNTER_CVAR)) };
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { seen, counter } = await runChecks([c], deps);
  const faults = [...judgeBolt(boltSpeed(seen[0])), ...counter];
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: the bolt flew at its Speed, the exact distance, the massacre, frame 0 and NoiseAlert as UZDoom's`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const members = [set.server, ...set.clients];
  const { seen, counter } = await runChecks(members.map((m) => m.c), deps);
  const faults = [...judgeBolt(boltSpeed(seen[0])), ...counter].map((f) => `the server: ${f}`);
  set.clients.forEach((m, k) => faults.push(...judgeClientBolts(seen[0], seen[k + 1]).map((f) => `${who(m)}: ${f}`)));
  return result(label, faults, "the server's bolt flew at its Speed and its checks held, and every client holds the server's bolt");
}

// [Doruk-Aksoy] Notarget toggled back off (the launch turns it on), since a notarget player's NoiseAlert wakes nobody on either mapping.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 }, commands: ["notarget"] }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfuzalign", wad: buildUzAlignPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
