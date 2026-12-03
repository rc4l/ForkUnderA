// [Doruk-Aksoy] MBF's smart monster move (uzdoom@d15f450fe, 196a4c0b3): exit 0 when a walker chasing the player down a corridor turns back
// stepping into hurting floors with AVOIDHAZARDS or the level's compat bit, turns back stepping off a tagged lift with STAYONLIFT or its
// compat bit, and never otherwise, read by fua_dev_smartmove offline, then on a server whose clients see the walkers where it holds them.
//
// usage:  node scenarios/mbfsmartmove.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const HURTS = { ...ROOM, texturefloor: "NUKAGE1", damageamount: 5, hurtmonsters: true };
export const LIFT_TAG = 5, WIDTH = 256, BOUNDARY = 1280, END = 1536;
// [Doruk-Aksoy] Each corridor's sectors west to east: three hurting strips, or five tagged lifts with plain floor between, four steps off a lift each a chance to turn.
export const HAZARD_SEGMENTS = [[0, 384, ROOM], [384, 448, HURTS], [448, 704, ROOM], [704, 768, HURTS], [768, 1024, ROOM], [1024, 1088, HURTS], [1088, BOUNDARY, ROOM]];
export const LIFT_SEGMENTS = [[0, 256, { ...ROOM, id: LIFT_TAG }],
  ...Array.from({ length: 8 }, (_, i) => [256 + i * 128, 384 + i * 128, i % 2 ? { ...ROOM, id: LIFT_TAG } : ROOM])];
// [Doruk-Aksoy] Where the walker must have come to, past its first strip or lift, for a count of none to mean anything.
export const REACH = { hazard: 448, lift: 384 };

export const WALKERS = { ZxWalker: 20340, ZxHazardWalker: 20341, ZxLiftWalker: 20342 };
export const DECORATE = [
  "actor ZxWalker 20340", "{", "\tHealth 100000", "\tRadius 16", "\tHeight 56", "\tSpeed 16", "\tMonster", "\t-COUNTKILL", "\tStates", "\t{",
  "\tSpawn:", "\t\tPOSS A 4 A_Look", "\t\tLoop", "\tSee:", "\t\tPOSS AB 2 A_Chase", "\t\tLoop", "\tDeath:", "\t\tPOSS H -1", "\t\tStop", "\t}", "}",
  "actor ZxHazardWalker : ZxWalker 20341 { +AVOIDHAZARDS }",
  "actor ZxLiftWalker : ZxWalker 20342 { +STAYONLIFT }", ""].join("\n");

// [Doruk-Aksoy] Each map: its corridor, its walker, the MAPINFO compat flag it sets, and the turns fua_dev_smartmove must count (at least one, or none).
export const MAPS = {
  MAP01: { kind: "hazard", walker: "ZxHazardWalker", expect: { hazard: true, lift: false } },
  MAP02: { kind: "hazard", walker: "ZxWalker", expect: { hazard: false, lift: false } },
  MAP03: { kind: "hazard", walker: "ZxWalker", compat: "compat_avoidhazards", expect: { hazard: true, lift: false } },
  MAP04: { kind: "lift", walker: "ZxLiftWalker", expect: { hazard: false, lift: true } },
  MAP05: { kind: "lift", walker: "ZxWalker", expect: { hazard: false, lift: false } },
  MAP06: { kind: "lift", walker: "ZxWalker", compat: "compat_stayonlift", expect: { hazard: false, lift: true } },
};

// [Doruk-Aksoy] A corridor of sectors sharing their dividing lines, the last one opening on the player's room past a line monsters cannot cross.
export function buildCorridor(segments, walker) {
  const m = new UdmfMap();
  const all = [...segments, [BOUNDARY, END, { ...ROOM, id: LIFT_TAG }]];
  const sectors = all.map(([, , props]) => m.sector(props));
  // [Doruk-Aksoy] A repeatable lift line no one uses, so every tagged sector counts as a lift.
  const lift = { special: 62, arg0: LIFT_TAG, arg1: 16, arg2: 105, repeatspecial: true, playeruse: true };
  all.forEach(([x0, x1], i) => {
    m.wall(x0, WIDTH, x1, WIDTH, sectors[i], { texturemiddle: "STARTAN2" });
    m.wall(x1, 0, x0, 0, sectors[i], { texturemiddle: "STARTAN2" });
    if (i === 0) m.wall(x0, 0, x0, WIDTH, sectors[i], { texturemiddle: "STARTAN2" }, lift);
    if (i === all.length - 1) m.wall(x1, WIDTH, x1, 0, sectors[i], { texturemiddle: "STARTAN2" });
    else m.opening(x1, WIDTH, x1, 0, sectors[i], sectors[i + 1], {}, {}, x1 === BOUNDARY ? { blockmonsters: true } : {});
  });
  m.thing({ x: 128, y: WIDTH / 2, angle: 0, type: WALKERS[walker] });
  m.thing({ x: 1408, y: WIDTH / 2, angle: 180, type: 1 });
  addPlayerStarts(m, [[1408, 48], [1408, 208]]);
  return m;
}

export const MAPINFO = Object.entries(MAPS).map(([name, map]) => `map ${name} "${name}"\n{\n${map.compat ? `  ${map.compat} = 1\n` : ""}}\n`).join("\n");

export function buildSmartMovePk3() {
  return pk3([
    ...Object.entries(MAPS).map(([name, map]) => ({
      name: `maps/${name}.wad`, data: wad(mapLumps(name, buildCorridor(map.kind === "hazard" ? HAZARD_SEGMENTS : LIFT_SEGMENTS, map.walker))),
    })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: MAPINFO },
  ]);
}

// [Doruk-Aksoy] fua_dev_smartmove's counts, or null when it printed none.
export function turnCounts(text) {
  const m = /fua_dev_smartmove: lift (\d+) hazard (\d+)/.exec(String(text));
  return m ? { lift: Number(m[1]), hazard: Number(m[2]) } : null;
}

// [Doruk-Aksoy] Where a map's counts and its walker's furthest reach differ from what it expects.
export function judgeTurns(mapName, counts, reached) {
  const map = MAPS[mapName];
  if (!counts) return ["fua_dev_smartmove printed nothing"];
  const faults = [];
  for (const why of ["hazard", "lift"]) {
    if (map.expect[why] && counts[why] < 1) faults.push(`${map.walker} never turned for a ${why}`);
    if (!map.expect[why] && counts[why] > 0) faults.push(`${map.walker} turned ${counts[why]} times for a ${why}`);
  }
  if (!(reached >= REACH[map.kind])) faults.push(`${map.walker} reached x ${reached}, short of ${REACH[map.kind]}`);
  return faults;
}

const furthest = (rows, walker) => Math.max(-Infinity, ...rows.filter((r) => r.c === walker && !r.mirror).map((r) => r.x));

// [Doruk-Aksoy] The walker walked for ten seconds, its furthest x sampled each second, then the counts read.
async function walkAndCount(c, walker, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }), rows = actorRows } = deps;
  let reached = -Infinity;
  for (let s = 0; s < 10; s++) {
    await waitTics(c, 35);
    reached = Math.max(reached, furthest(await rows(c), walker));
  }
  return { counts: turnCounts(await exec(c, "fua_dev_smartmove")), reached };
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const mapName = /MAP\d\d/.exec(label)[0];
  const { counts, reached } = await walkAndCount(c, MAPS[mapName].walker, deps);
  const faults = judgeTurns(mapName, counts, reached);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: ${MAPS[mapName].walker} turned ${counts.hazard} times for hazards and ${counts.lift} for lifts`, failed: 0 };
}

// [Doruk-Aksoy] A client's walker, its snapshot mirror where it has one, more than a step from the server's once both lie dead.
export function judgeAgreement(walker, server, client, tolerance = 8) {
  const s = server.find((r) => r.c === walker && !r.mirror);
  const mine = client.filter((r) => r.c === walker);
  const c = mine.find((r) => r.mirror) || mine[0];
  if (!s || !c) return [`no ${walker} on ${s ? "the client" : "the server"}`];
  const d = Math.hypot(c.x - s.x, c.y - s.y);
  return d > tolerance ? [`${walker} at (${c.x}, ${c.y}), the server's at (${s.x}, ${s.y})`] : [];
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }), rows = actorRows } = deps;
  const mapName = deps.map || /MAP\d\d/.exec(label)[0];
  const walker = MAPS[mapName].walker;
  const { counts, reached } = await walkAndCount(set.server.c, walker, { waitTics, exec, rows });
  const faults = judgeTurns(mapName, counts, reached).map((f) => `the server: ${f}`);
  await exec(set.server.c, "kill monsters");
  await waitTics(set.server.c, 70);
  const server = await rows(set.server.c);
  for (const m of set.clients) faults.push(...judgeAgreement(walker, server, await rows(m.c, { mirrors: 1 })).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `${walker} turned as MBF's AI does on the server, and every client holds it where the server does`);
}

// [Doruk-Aksoy] Monsters kept offline; online the two flagged walkers on the legacy netcode and on snapshots.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1, maps: ["MAP01", "MAP04"] },
  { name: "snap", players: 1, observers: 1, maps: ["MAP01", "MAP04"], serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfsmartmove", wad: buildSmartMovePk3(), maps: Object.keys(MAPS), sides: SIDES, configs: CONFIGS,
  judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
