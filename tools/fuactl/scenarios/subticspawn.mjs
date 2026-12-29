// [Doruk-Aksoy] Spawning from frames passed through in one tic (features/subtic): exit 0 when three A_SpawnItemEx frames a spawner passes in one
// tic, by their quarter-tic durations or by a Spawn speed of 4, each spawn their moving shot, at that code pointer's own offset and on the same
// tic as a stock spawner's three 0-tic frames do. A build that skips the code pointers of frames it passes through spawns none.
//
// usage:  node scenarios/subticspawn.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Each shot's forward offset from its spawner and its speed, in map units.
export const OFFSETS = [32, 64, 96];
const SHOT_SPEED = 1, SPAWNER_X = 128, ENUM = 20810;
const spawn = (ofs) => `A_SpawnItemEx("ZxShot", ${ofs}, 0, 16, ${SHOT_SPEED}, 0, 0, 0, SXF_NOCHECKPOSITION)`;

// [Doruk-Aksoy] Each spawner: its class, row, why it is judged, its lines and its Spawn frames; all three spawn on their 3rd tic, the stock one by 0-tic
// frames. +SYNCHRONIZED keeps a placed thing's first frame from its random 1..n tics.
export const SPAWNERS = [
  { name: "ZxSpawnStock", y: 128, why: "the stock spawner's 0-tic frames", lines: [],
    frames: ["TNT1 A 3", ...OFFSETS.map((o) => `TNT1 A 0 ${spawn(o)}`), "TNT1 A -1"] },
  // [Doruk-Aksoy] A carry runs ahead, so the lead quarter-tic frame takes the 3rd tic and the three after it pass together on that tic's end.
  { name: "ZxSpawnFrac", y: 256, why: "three quarter-tic frames", lines: [],
    frames: ["TNT1 A 2", "TNT1 A 0.25", ...OFFSETS.map((o) => `TNT1 A 0.25 ${spawn(o)}`), "TNT1 A -1"] },
  { name: "ZxSpawnSpeed", y: 384, why: "three 1-tic frames at Spawn speed 4", lines: ['fua_AnimSpeed "Spawn", 4', 'fua_MinAnimTics "Spawn", 0'],
    frames: ["TNT1 A 8", "TNT1 A 1", ...OFFSETS.map((o) => `TNT1 A 1 ${spawn(o)}`), "TNT1 A -1"] },
];

export const DECORATE = `actor ZxShot\n{\n\tRadius 2\n\tHeight 2\n\t+NOINTERACTION\n\tStates\n\t{\n\tSpawn:\n\t\tTNT1 A -1\n\t\tStop\n\t}\n}\n` +
  SPAWNERS.map((s, i) => `actor ${s.name} ${ENUM + i}\n{\n${s.lines.map((l) => `\t${l}\n`).join("")}\t+NOINTERACTION\n\t+SYNCHRONIZED\n\tStates\n\t{\n\tSpawn:\n${s.frames.map((f) => `\t\t${f}\n`).join("")}\t\tStop\n\t}\n}\n`).join("");

export function buildSpawnPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 768, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 32, angle: 90, type: 1 });
  SPAWNERS.forEach((s, i) => m.thing({ x: SPAWNER_X, y: s.y, angle: 0, type: ENUM + i }));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] One spawner's shots from world.actors rows, nearest first: how far each has gone past its own offset, and its speed.
export function shotsOf(rows, s) {
  return rows.filter((r) => r.c === "ZxShot" && Math.abs(r.y - s.y) < 0.5).sort((a, b) => a.x - b.x)
    .map((r, i) => ({ moved: r.x - SPAWNER_X - (OFFSETS[i] ?? 0), velX: r.vx }));
}

// [Doruk-Aksoy] What is wrong with one spawner's shots beside the stock one's: another count, a shot off its own offset, or another distance moved.
export function shotFaults(s, shots, stock) {
  if (shots.length !== OFFSETS.length) return [`${s.why} spawned ${shots.length} shots, not ${OFFSETS.length}`];
  const faults = [];
  shots.forEach((sh, i) => {
    if (sh.velX !== SHOT_SPEED) faults.push(`${s.why}: shot ${i + 1} moves ${sh.velX} a tic, not ${SHOT_SPEED}`);
    if (stock[i] && sh.moved !== stock[i].moved) faults.push(`${s.why}: shot ${i + 1} is ${sh.moved} past its offset, the stock one's ${stock[i].moved}`);
  });
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  await c.rpc("sim.pause", {});
  const rows = (await c.rpc("world.actors", { all: true }))?.actors || [];
  await c.rpc("sim.resume", {});
  const stock = shotsOf(rows, SPAWNERS[0]);
  const faults = [];
  for (const s of SPAWNERS) faults.push(...shotFaults(s, shotsOf(rows, s), s === SPAWNERS[0] ? [] : stock));
  // [Doruk-Aksoy] All three on one tic, so the stock shots have moved alike.
  if (stock.length === OFFSETS.length && new Set(stock.map((sh) => sh.moved)).size !== 1) faults.push(`the stock shots moved ${stock.map((sh) => sh.moved).join(", ")}`);
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: frames passed in one tic by fraction and by speed each spawned their shot at its own offset, on the stock spawner's tic`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "subticspawn", wad: buildSpawnPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
