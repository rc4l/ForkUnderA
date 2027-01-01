// [Kaori-Chani] Two fast projectiles flown into a wall: exit 0 when each client shows as long a
// trail along the line of flight as the server spawned, and no trail event reached it, where at
// level 3 the server sent an event for each trail actor and a mirror, never ticking, made none.
// [MGOOOOOO] The trail is whole as well, from the muzzle to the wall with no gap and nothing past it, at level 2 with a ping too, where a hidden copy made it from wherever its mirror stood.
//
// usage:  node scenarios/netfasttrail.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { readEngineLog, LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { eventsReceived } from "./netmirrorworld.mjs";

export const GUNNER = "ZxGunner", GUNNER_ED = 20441, GUNNER_TID = 22;
// [Kaori-Chani] The base Effect's route, by MissileType, and an override's, the flame's.
export const FAST_TRAIL = "ZxFastTrail", FLAME_TRAIL = "ZxFlameTrail";
export const TRAILS = [FAST_TRAIL, FLAME_TRAIL];
// [Kaori-Chani] The gunner faces the east wall along y 256; the starts stand well off that line.
export const GUNNER_SPOT = [128, 256], WALL_X = 1792, LINE_Y = 256;
// [Kaori-Chani] How far off the line of flight, or past either end, a trail actor may stand.
export const PATH_SLACK = 16;
// [Kaori-Chani] How far a client's count may sit from the server's, and the events a client may get
// against the server's trail.
export const COUNT_BAND = 0.15, EVENT_SHARE = 0.1;
// [MGOOOOOO] The most two neighbours of the fast shot's trail may stand apart, or its first from the server's: the shot leaves one every 5 units.
export const MOST_APART = 12;
// [Kaori-Chani] Tics from the wake to the read: the shots go within a few, and fly about 42.
export const READ_TICS = 105;
const MORE = 350;

// [Kaori-Chani] Both shots fly at 40, eight Effects a tic; the flame's spawns one in four, and each
// trail stands 175 tics, so the whole path is still there at the read.
export const DECORATE = `
Actor ${GUNNER} ${GUNNER_ED}
{
  Monster
  Radius 16
  Height 56
  Health 1000
  +LOOKALLAROUND
  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
    TROO F 1 A_SpawnProjectile("ZxFastShot", 32, 0, 0, CMF_AIMDIRECTION)
    TROO F 1 A_SpawnProjectile("ZxFlameShot", 32, 0, 0, CMF_AIMDIRECTION)
    TROO A -1
    Stop
  }
}

Actor ZxFastShot : FastProjectile
{
  Radius 2
  Height 4
  Speed 40
  Damage 0
  MissileType "${FAST_TRAIL}"
  States
  {
  Spawn:
    TNT1 A 1
    Loop
  Death:
    TNT1 A 1
    Stop
  }
}

Actor ZxFlameShot : CFlameMissile
{
  Radius 2
  Height 4
  Speed 40
  Damage 0
  States
  {
  Spawn:
    TNT1 A 1
    Loop
  Death:
    TNT1 A 1
    Stop
  }
}

Actor ${FAST_TRAIL}
{
  +NOBLOCKMAP +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A 175
    Stop
  }
}

Actor ${FLAME_TRAIL} replaces CFlameFloor
{
  +NOBLOCKMAP +NOGRAVITY
  States
  {
  Spawn:
    TNT1 A 175
    Stop
  }
}
`;

// [Kaori-Chani] Puked on the server: the gunner wakes, sees a player and fires both shots.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] },
];

export function buildTrailMap() {
  const m = new UdmfMap();
  m.room(0, 0, WALL_X, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 64], [832, 64], [1024, 64]]);
  m.thing({ x: GUNNER_SPOT[0], y: GUNNER_SPOT[1], angle: 0, type: GUNNER_ED, id: GUNNER_TID,
    dormant: true });
  return m;
}

export function buildTrailPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildTrailMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] Whether a row stands on the line of flight, the gunner to the wall, with the slack.
export const onPath = (r) => (Math.abs(r.y - LINE_Y) <= PATH_SLACK)
  && (r.x >= GUNNER_SPOT[0] - PATH_SLACK) && (r.x <= WALL_X + PATH_SLACK);

// [MGOOOOOO] Where the fast shot's trail starts and each stretch without one, by the places along the path in order.
export function trailStretches(places) {
  const xs = [...places].sort((a, b) => a - b);
  return { first: xs[0], gaps: xs.slice(1).map((x, i) => [xs[i], x]).filter(([a, b]) => b - a > MOST_APART) };
}

// [Kaori-Chani] One machine's trail: each class's rows on the path, how many stand off it, and how
// many are mirrors, a record spent on a trail.
export function trailCounts(rows) {
  const counts = { off: 0, mirrors: 0, ...trailStretches((rows || []).filter((r) => r.c === FAST_TRAIL && onPath(r)).map((r) => r.x)) };
  for (const cls of TRAILS) counts[cls] = 0;
  for (const r of rows || []) {
    if (!TRAILS.includes(r.c)) continue;
    if (r.mirror) counts.mirrors += 1;
    if (onPath(r)) counts[r.c] += 1;
    else counts.off += 1;
  }
  return counts;
}

// [Kaori-Chani] The server's faults: a trail it never spawned along the path, or one off it.
export function serverTrailFaults(counts) {
  const faults = TRAILS.filter((cls) => !(counts[cls] > 0))
    .map((cls) => `it spawned no ${cls} along the path`);
  if (counts.off) faults.push(`${counts.off} trail actor(s) stand off the path`);
  return faults;
}

// [Kaori-Chani] A client's faults: a count outside the band about the server's, a trail actor off
// the path or a mirror, or trail events, more than a tenth of the server's trail, that reached it.
export function clientTrailFaults(counts, server, received) {
  const faults = [];
  for (const cls of TRAILS) {
    const want = server[cls];
    if (!(want > 0)) continue;
    if (Math.abs(counts[cls] - want) > want * COUNT_BAND)
      faults.push(`it shows ${counts[cls]} ${cls}, not within ${COUNT_BAND * 100}% of the `
        + `server's ${want}`);
  }
  if (counts.off) faults.push(`${counts.off} trail actor(s) stand off the path`);
  if (counts.gaps?.length) faults.push(`its trail has ${counts.gaps.length} gap(s): ${counts.gaps.map((g) => g.map(Math.round).join(" to ")).join(", ")}`);
  if (counts.first - server.first > MOST_APART) faults.push(`its trail starts at ${Math.round(counts.first)}, the server's at ${Math.round(server.first)}`);
  if (counts.mirrors) faults.push(`${counts.mirrors} trail actor(s) are mirrors, the server's `
    + "records spent on a trail it makes itself");
  const spawned = TRAILS.reduce((n, cls) => n + (server[cls] || 0), 0);
  if (received > spawned * EVENT_SHARE)
    faults.push(`${received} cosmetic events reached it against the server's ${spawned} trail `
      + "actors, so it was sent the trail it makes itself");
  return faults;
}

// [Kaori-Chani] A report on each client, waited for, so the counts before it are cleared.
async function reportNow(set, command) {
  const from = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of set.clients) await cap.exec(m.c, command, { quietMs: 120 });
  const unreported = () => set.clients.some((m) =>
    !/\[snap\] /.test(readEngineLog(m.inst).slice(from.get(m))));
  for (let t = 0; t < MORE && unreported(); t += 5) await cap.waitTics(set.server.c, 5);
  await cap.waitTics(set.server.c, 35);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const faults = [];
  await reportNow(set, "fua_snap_stats 1");
  for (const m of set.clients) await cap.exec(m.c, "fua_snap_stats 60", { quietMs: 120 });
  const before = new Map(set.clients.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const server = trailCounts(await actorRows(sc, { all: true }));
  faults.push(...serverTrailFaults(server).map((f) => `${who(set.server)}: ${f}`));
  const counts = new Map();
  for (const m of set.clients) counts.set(m, trailCounts(await actorRows(m.c, { all: true })));
  await reportNow(set, "fua_snap_stats 1");
  for (const m of set.clients) {
    const received = eventsReceived(readEngineLog(m.inst).slice(before.get(m)));
    faults.push(...clientTrailFaults(counts.get(m), server, received)
      .map((f) => `${who(m)}: ${f}`));
    await cap.exec(m.c, "fua_snap_stats 0", { quietMs: 120 });
  }
  return result(label, faults, "every client shows the server's trail, and was sent none of it");
}

// [Doruk-Aksoy] Level 3.
export const CONFIGS = [
  { name: "level2", players: 1, observers: 1, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "level2ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netfasttrail", wad: buildTrailPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
