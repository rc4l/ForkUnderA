// [Kaori-Chani] A speed-50 missile fired at a barrel, the clients at 150 ms: exit 0 when no
// machine's copy of the missile, read each tic, reaches more than 8 units past the barrel's near
// edge, where at level 3 a mirror flew on past it until the death record came.
//
// usage:  node scenarios/netovershoot.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const GUNNER = "ZxRocketeer", GUNNER_ED = 20461, GUNNER_TID = 23;
export const ROCKET = "ZxSlowRocket", BARREL = "ZxBarrel", BARREL_ED = 20462;
export const ROCKET_RADIUS = 11, BARREL_RADIUS = 10;
// [Kaori-Chani] The gunner faces the barrel east along y 256; the starts stand well off that line.
export const GUNNER_SPOT = [128, 256], BARREL_SPOT = [1024, 256];
export const NEAR_EDGE = BARREL_SPOT[0] - BARREL_RADIUS;
// [Kaori-Chani] How far past the near edge a missile's front may reach, and how near it must come
// for a read to count as the flight.
export const LIMIT = 8, APPROACH = 60;
// [Kaori-Chani] Each machine's own tics read from the wake: the flight takes about 18.
export const READ_TICS = 70;
export const LAG = "150,150";

// [Kaori-Chani] The missile does no damage, so the barrel stands for the next round.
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
    TROO F 1 A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)
    TROO A -1
    Stop
  }
}

Actor ${ROCKET}
{
  Projectile
  Radius ${ROCKET_RADIUS}
  Height 8
  Speed 50
  Damage 0
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
    MISL B 8
    Stop
  }
}

Actor ${BARREL} ${BARREL_ED}
{
  Radius ${BARREL_RADIUS}
  Height 42
  Health 1000
  +SOLID
  +SHOOTABLE
  +NODAMAGE
  +NOBLOOD
  States
  {
  Spawn:
    BAR1 AB 6
    Loop
  }
}
`;

// [Kaori-Chani] Puked on the server: the gunner wakes, sees a player and fires once.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] },
];

export function buildOvershootMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1536, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 64], [832, 64], [1280, 64]]);
  m.thing({ x: GUNNER_SPOT[0], y: GUNNER_SPOT[1], angle: 0, type: GUNNER_ED, id: GUNNER_TID,
    dormant: true });
  m.thing({ x: BARREL_SPOT[0], y: BARREL_SPOT[1], angle: 0, type: BARREL_ED });
  return m;
}

export function buildOvershootPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildOvershootMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The missile's front in one read, its centre plus its radius, or null without one.
export function frontOf(rows) {
  const r = (rows || []).find((a) => a.c === ROCKET);
  return r ? r.x + ROCKET_RADIUS : null;
}

// [Kaori-Chani] A flight's furthest front over its reads, and how many reads held the missile.
export function furthest(reads) {
  let front = null, seen = 0;
  for (const rows of reads) {
    const f = frontOf(rows);
    if (f === null) continue;
    seen += 1;
    front = front === null ? f : Math.max(front, f);
  }
  return { front, seen };
}

// [Kaori-Chani] A machine's faults: no missile, one that never came near the barrel, or one whose
// front reached past the near edge by more than the limit.
export function overshootFaults({ front, seen }, tics) {
  if (!seen) return [`it never showed ${ROCKET} in ${tics} tics`];
  if (front < NEAR_EDGE - APPROACH)
    return [`${ROCKET}'s front came no nearer than ${(NEAR_EDGE - front).toFixed(1)} units short `
      + "of the barrel"];
  const past = front - NEAR_EDGE;
  if (past > LIMIT)
    return [`${ROCKET} reached ${past.toFixed(1)} units past the barrel's near edge, over the `
      + `${LIMIT} allowed (${seen} reads held it)`];
  return [];
}

// [Kaori-Chani] The PASS line's margins: each named machine's furthest front past the near edge.
export function frontsText(named) {
  return named.map(([name, { front }]) => `${name} ${(front - NEAR_EDGE).toFixed(1)}`).join(", ");
}

// [Kaori-Chani] One machine's world.actors on each of its own tics, from the first read for `tics`.
async function readEachTic(c, tics) {
  const reads = [];
  let first = null, last = null;
  for (;;) {
    const reply = await c.rpc("world.actors", { limit: 100000, all: true });
    const t = reply?.tic;
    if (typeof t === "number" && t !== last) {
      if (first === null) first = t;
      last = t;
      reads.push(reply.actors || []);
      if (t - first >= tics) return reads;
    }
    await cap.sleep(5);
  }
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const faults = [];
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  const members = [set.server, ...set.clients];
  const reads = await Promise.all(members.map((m) => readEachTic(m.c, READ_TICS)));
  const flights = reads.map(furthest);
  members.forEach((m, i) => {
    faults.push(...overshootFaults(flights[i], READ_TICS).map((f) => `${who(m)}: ${f}`));
  });
  return result(label, faults, `no machine's ${ROCKET} reached more than ${LIMIT} units past `
    + "the barrel; the furthest front past its near edge: "
    + frontsText(members.map((m, i) => [who(m), flights[i]])));
}

// [Kaori-Chani] Legacy as the control, where each client's own copy is blocked, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, lag: LAG, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, lag: LAG,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netovershoot", wad: buildOvershootPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
