// [Kaori-Chani] How high a missile explodes on a client where a wall stops it, when the floor past
// the wall is above it, or the ceiling below: rockets fired down at the side of a raised pillar and
// of one closed to the ceiling, up at a wall hanging from a lowered ceiling, and level at a raised
// pillar as the control, each death's first copy lost with its record at level 3, as a bad link
// loses it: exit 0 when each client draws each explosion within 8 units of the server's height and,
// at level 3, the flight up to it on the server's path.
//
// usage:  node scenarios/netblockedheight.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, repliesEachTic, who, result } from "../src/netacs.mjs";
import { atLevel3, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { ACK_DELAY, lossReportOf, serverReport } from "./netdeathloss.mjs";

export const DOWN = "ZxDownGunner", DOWN_ED = 20561, UP = "ZxUpGunner", UP_ED = 20562;
export const LEVEL = "ZxLevelGunner", LEVEL_ED = 20563;
export const GUNNER_TID = 27, ROCKET = "ZxBlockedRocket", FLY_SPRITE = "MISLA";
export const ROCKET_RADIUS = 11, ROCKET_HEIGHT = 8, SPEED = 20;
// [Kaori-Chani] The rockets go this many degrees down from DOWN_FROM, up from UP_FROM, or level.
export const PITCH = 8, DOWN_FROM = 160, UP_FROM = 32, LEVEL_FROM = 72;
export const ROOM = [1536, 1408], CEILING = 256, GUNNER_X = 128;
// [Kaori-Chani] Each lane's block, its west face at FACE_X, deeper and wider than a rocket's tic.
export const FACE_X = 768, BLOCK = 128;
// [Kaori-Chani] The lanes by their y, each with its block's floor and ceiling.
export const LANES = [
  { name: "pillar", y: 192, gunner: DOWN_ED, floor: 160, ceiling: CEILING },
  { name: "closed", y: 448, gunner: DOWN_ED, floor: CEILING, ceiling: CEILING },
  { name: "hanging", y: 704, gunner: UP_ED, floor: 0, ceiling: 48 },
  { name: "level", y: 960, gunner: LEVEL_ED, floor: 160, ceiling: CEILING },
];
export const LANE_BAND = 64;
// [Kaori-Chani] How far from the server's height a client's may be, and how much further than that
// each lane's block lies, or the lane would judge nothing.
export const LIMIT = 8, CLEAR = 5 * LIMIT;
// [Kaori-Chani] The tics an explosion stands, long past the wait for its lost record, and those
// each machine is read for, the gunners' wake and a flight of about 32 before it.
export const DEATH_TICS = 35, READ_TICS = 100;

const gunner = (name, ed, from, pitch) => `
Actor ${name} ${ed}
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
    TROO F 1 A_SpawnProjectile("${ROCKET}", ${from}, 0, 0, CMF_AIMDIRECTION, ${pitch})
    TROO A -1
    Stop
  }
}
`;

export const DECORATE = `${gunner(DOWN, DOWN_ED, DOWN_FROM, PITCH)}
${gunner(UP, UP_ED, UP_FROM, -PITCH)}
${gunner(LEVEL, LEVEL_ED, LEVEL_FROM, 0)}
Actor ${ROCKET}
{
  Projectile
  Radius ${ROCKET_RADIUS}
  Height ${ROCKET_HEIGHT}
  Speed ${SPEED}
  Damage 0
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
    MISL B ${DEATH_TICS}
    Stop
  }
}
`;

// [Kaori-Chani] Puked on the server: the gunners wake, and each sees a player and fires once.
export const SCRIPTS = [{ number: 1, type: SCRIPT.CLOSED,
  code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] }];

export function buildBlockedMap() {
  const m = new UdmfMap();
  const props = { heightfloor: 0, heightceiling: CEILING, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 };
  const room = m.room(0, 0, ...ROOM, props, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const l of LANES) {
    m.block(FACE_X, l.y - BLOCK / 2, FACE_X + BLOCK, l.y + BLOCK / 2,
      { ...props, heightfloor: l.floor, heightceiling: l.ceiling }, room,
      () => ({ texturebottom: "STARTAN2", texturetop: "STARTAN2" }));
    m.thing({ x: GUNNER_X, y: l.y, angle: 0, type: l.gunner, id: GUNNER_TID, dormant: true });
  }
  m.thing({ x: 192, y: 1248, angle: 0, type: 1 });
  addPlayerStarts(m, [[320, 1248], [448, 1248], [576, 1248]]);
  return m;
}

export function buildBlockedPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildBlockedMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] One machine's rows of each lane's rocket over its reads, in flight and exploding.
export function rocketsOf(reads) {
  const lanes = Object.fromEntries(LANES.map((l) => [l.name, { flying: [], burst: [] }]));
  for (const rows of reads)
    for (const r of rows || []) {
      const lane = (r.c === ROCKET) && LANES.find((l) => Math.abs(r.y - l.y) < LANE_BAND);
      if (lane) lanes[lane.name][r.sprite === FLY_SPRITE ? "flying" : "burst"].push(r);
    }
  return lanes;
}

// [Kaori-Chani] The height of the server's path at x, by the line through its first and last rows.
export function pathZ(flying, x) {
  const a = flying[0], b = flying.at(-1);
  return a.z + (b.z - a.z) * (x - a.x) / (b.x - a.x);
}

// [Kaori-Chani] What makes the server's flight no test: no flight or explosion seen, one not at
// its block's face, or one within CLEAR of the plane past it that a client would draw it at.
export function serverFaults(lanes) {
  const faults = [];
  for (const l of LANES) {
    const { flying, burst } = lanes[l.name], z = burst[0]?.z;
    if ((flying.length < 2) || !burst.length)
      faults.push(`the ${l.name} lane showed ${flying.length} reads in flight and ${burst.length} `
        + "of an explosion, so the fixture is invalid");
    else if (Math.abs(burst[0].x + ROCKET_RADIUS - FACE_X) > SPEED)
      faults.push(`the ${l.name} lane's rocket exploded at x ${burst[0].x.toFixed(1)}, not at its `
        + "block's face, so the fixture is invalid");
    else if (((l.gunner === UP_ED) ? z + ROCKET_HEIGHT - l.ceiling : l.floor - z) < CLEAR)
      faults.push(`the ${l.name} lane's rocket exploded at z ${z.toFixed(1)}, too near its block's `
        + "plane, so the fixture is invalid");
  }
  return faults;
}

// [Kaori-Chani] How far off the server's height each lane's rocket was drawn at worst on a client,
// signed, null where none was seen, its explosion against the server's and its flight its path.
export function offBy(lanes, server) {
  const worst = (ds) => ds.reduce((w, d) => ((w === null) || (Math.abs(d) > Math.abs(w)) ? d : w),
    null);
  return Object.fromEntries(LANES.map(({ name }) => {
    const s = server[name], { flying, burst } = lanes[name];
    return [name, { burst: worst(burst.map((r) => r.z - s.burst[0].z)),
      flying: worst(flying.map((r) => r.z - pathZ(s.flying, r.x))) }];
  }));
}

// [Kaori-Chani] A client's faults by lane, its flights judged at level 3 alone, whose mirrors the
// change moves; a legacy copy's are the client's own.
export function heightFaults(off, level3) {
  const faults = [];
  const text = (d) => `${Math.abs(d).toFixed(1)} units ${d > 0 ? "above" : "below"}`;
  for (const { name } of LANES) {
    const { burst, flying } = off[name];
    if (burst === null) faults.push(`the ${name} lane never showed its explosion`);
    else if (Math.abs(burst) > LIMIT)
      faults.push(`the ${name} lane's explosion stood ${text(burst)} the server's`);
    if (level3 && (flying !== null) && (Math.abs(flying) > LIMIT))
      faults.push(`the ${name} lane's rocket flew ${text(flying)} the server's path`);
  }
  return faults;
}

// [Kaori-Chani] The PASS and FAIL lines' figures, each lane's explosion and flight.
export const offText = (off) => LANES.map(({ name }) => `${name} `
  + [off[name].burst, off[name].flying].map((d) => ((d === null) ? "none" : d.toFixed(1)))
    .join("/")).join(", ");

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c, level3 = atLevel3(config), members = [set.server, ...set.clients];
  if (level3) {
    await cap.exec(sc, "fua_snap_debug_deathloss 1", { quietMs: 100 });
    await cap.exec(sc, `fua_snap_debug_ackdelay ${ACK_DELAY}`, { quietMs: 100 });
    await serverReport(set);
    await cap.exec(sc, "fua_snap_stats 60", { quietMs: 100 });
  }
  await cap.exec(sc, "puke 1", { quietMs: 60 });
  const reads = await Promise.all(members.map(async (m) => (await repliesEachTic(m.c, READ_TICS,
    [["world.actors", { limit: 100000, all: true }]])).map((r) => r.replies[0]?.actors)));
  const lanes = reads.map(rocketsOf), notes = [];
  const faults = serverFaults(lanes[0]);
  if (!faults.length)
    for (const [i, m] of set.clients.entries()) {
      const off = offBy(lanes[i + 1], lanes[0]);
      faults.push(...heightFaults(off, level3).map((f) => `${who(m)}: ${f}`));
      notes.push(`${who(m)} ${offText(off)}`);
    }
  if (level3) {
    const { dropped } = lossReportOf(await serverReport(set));
    await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
    if (!(dropped >= set.clients.length))
      faults.push(`the server dropped ${dropped ?? "no reported"} datagrams, not one a client, so `
        + "no death's first copy was surely lost");
    notes.push(`${dropped} datagrams dropped`);
  }
  const r = result(label, faults, `each client drew each explosion within ${LIMIT} units of the `
    + "server's height");
  return { ...r, line: `${r.line}; explosion/flight off the server's: ${notes.join("; ")}` };
}

// [Kaori-Chani] Legacy is the control, whose explosion the server places by its own command.
const seats = { players: 1, observers: 1 };
export const CONFIGS = [
  { name: "legacy", ...seats, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netblockedheight", wad: buildBlockedPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
