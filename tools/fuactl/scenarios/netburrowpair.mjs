// [Kaori-Chani] Burrow-capable missiles meeting, the clients at 150 ms: exit 0 when no machine's
// rocket flies more than 8 units past a burrow-capable missile it meets in the open, as neither is
// burrowing and the server's stops, and every machine's two bolts meeting inside a wall, both
// burrowing, pass each other and come out its far faces, a legacy client judged only on seeing
// each flight.
//
// usage:  node scenarios/netburrowpair.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const ROCKET = "ZxBurrowRocket", TARGET = "ZxBurrowTarget", TARGET_ED = 20468;
export const BOLT = "ZxBurrowBolt", BOLT_WEST = "ZxBurrowBoltWest";
export const ROCKET_RADIUS = 11, TARGET_RADIUS = 10, SPEED = 50, BOLT_SPEED = 10;
// [Kaori-Chani] The map spot each missile is fired from, a MapSpot.
export const MAP_SPOT = 9001, OPEN_SPOT_TID = 40, EAST_SPOT_TID = 41, WEST_SPOT_TID = 42;
// [Kaori-Chani] The sprite a missile flies in, burrowing included, the only one read.
export const FLY_SPRITE = "MISLA";
// [Kaori-Chani] The open lane: its y, where its rocket starts and the target's centre.
export const OPEN_Y = 256, OPEN_X = 128, TARGET_X = 1024, SPOT_HEIGHT = 32;
// [Kaori-Chani] The through lane: its y, and the void between its two rooms, 96 thick, under the
// class's BurrowDistance of 128, each bolt starting 100 from its near face.
export const THROUGH_Y = 640, WALL_WEST = 720, WALL_EAST = 816, BOLT_RUNUP = 100;
// [Kaori-Chani] How far off its lane's y a row still stands on it.
export const LANE_BAND = 64;
// [Kaori-Chani] How far past the target's near edge a missile's front may reach.
export const LIMIT = 8;
// [Kaori-Chani] How near the server's rocket must come, as its last read in flight can be up to a
// tic's travel short, and how far short of that a client's may stop where the snapshot draws it.
export const APPROACH = 2 * SPEED, SHORT = SPEED + LIMIT;
// [Kaori-Chani] Each machine's own tics read from the puke: the bolts are out by about 22.
export const READ_TICS = 70;
export const LAG = "150,150";

// [Kaori-Chani] Whether the snapshot draws a client's missiles, so its reach is judged: a
// legacy client's own copy flies by legacy's timing, which isn't this port's to judge.
export const snapshotDraws = (config) => Number(config?.serverCvars?.fua_snap ?? 0) !== 0;

// [Kaori-Chani] Every missile burrows walls and does no damage; the target stands still in the
// blockmap, shootable, and the bolts are shootable too, so each stops what it meets unless both are
// burrowing.
export const DECORATE = `
Actor ${ROCKET}
{
  Projectile
  +CANBURROW
  Radius ${ROCKET_RADIUS}
  Height 8
  Speed ${SPEED}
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

Actor ${TARGET} ${TARGET_ED}
{
  Projectile
  -NOBLOCKMAP
  +SHOOTABLE
  +NODAMAGE
  +NOBLOOD
  +CANBURROW
  Radius ${TARGET_RADIUS}
  Height 40
  Health 1000
  Speed 0
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  }
}

Actor ${BOLT} : ${ROCKET}
{
  -NOBLOCKMAP
  +SHOOTABLE
  +NODAMAGE
  +NOBLOOD
  Health 1000
  Speed ${BOLT_SPEED}
}

Actor ${BOLT_WEST} : ${BOLT}
{
}
`;

export const STRINGS = [ROCKET, BOLT, BOLT_WEST];

const fire = (tid, cls, angle, speed) => [...[tid, STRINGS.indexOf(cls), angle, speed * 8, 0, 0, 0]
  .flatMap((v) => [PCD.PUSHNUMBER, v]), PCD.SPAWNPROJECTILE];

// [Kaori-Chani] Puked on the server: the rocket east at the target, and a bolt into each face of
// the wall at once, so they meet at its middle.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...fire(OPEN_SPOT_TID, ROCKET, 0, SPEED), ...fire(EAST_SPOT_TID, BOLT, 0, BOLT_SPEED),
      ...fire(WEST_SPOT_TID, BOLT_WEST, 128, BOLT_SPEED), PCD.TERMINATE] },
];

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = () => ({ side: { texturemiddle: "STARTAN2" } });

export function buildPairMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1536, 512, ROOM, WALL);
  m.room(0, THROUGH_Y - 64, WALL_WEST, THROUGH_Y + 64, ROOM, WALL);
  m.room(WALL_EAST, THROUGH_Y - 64, 1536, THROUGH_Y + 64, ROOM, WALL);
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 64], [512, 64], [640, 64]]);
  const spot = (x, y, id) => m.thing({ x, y, height: SPOT_HEIGHT, angle: 0, type: MAP_SPOT, id });
  spot(OPEN_X, OPEN_Y, OPEN_SPOT_TID);
  spot(WALL_WEST - BOLT_RUNUP, THROUGH_Y, EAST_SPOT_TID);
  spot(WALL_EAST + BOLT_RUNUP, THROUGH_Y, WEST_SPOT_TID);
  m.thing({ x: TARGET_X, y: OPEN_Y, height: 16, angle: 180, type: TARGET_ED });
  return m;
}

export function buildPairPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildPairMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

const inFlight = (r, cls, y) => (r.c === cls) && (r.sprite === FLY_SPRITE)
  && (Math.abs(r.y - y) < LANE_BAND);

// [Kaori-Chani] How far past the target's near edge the open lane's rocket in flight reaches in one
// read, and how far each bolt's back is past the wall's far face, each undefined for none.
export function reachIn(rows) {
  const reach = {};
  const most = (key, v) => {
    reach[key] = (reach[key] === undefined) ? v : Math.max(reach[key], v);
  };
  for (const r of rows || []) {
    if (inFlight(r, ROCKET, OPEN_Y)) most("open", r.x + ROCKET_RADIUS - (TARGET_X - TARGET_RADIUS));
    if (inFlight(r, BOLT, THROUGH_Y)) most("east", r.x - ROCKET_RADIUS - WALL_EAST);
    if (inFlight(r, BOLT_WEST, THROUGH_Y)) most("west", WALL_WEST - r.x - ROCKET_RADIUS);
  }
  return reach;
}

// [Kaori-Chani] Each missile's furthest reach over a flight's reads, null for none, and how many
// reads held it in flight.
export function furthest(reads) {
  const out = Object.fromEntries(["open", "east", "west"].map((k) => [k, { past: null, seen: 0 }]));
  for (const rows of reads) {
    for (const [key, p] of Object.entries(reachIn(rows))) {
      out[key].seen += 1;
      out[key].past = (out[key].past === null) ? p : Math.max(out[key].past, p);
    }
  }
  return out;
}

// [Kaori-Chani] A machine's faults: a missile never in flight, then, unless it's a client not
// `drawn`, the rocket short of the target (the server's) or of the server's reach, or past it by
// over the limit, and a bolt whose back never cleared the wall's far face.
export function pairFaults(flight, tics, server = null, drawn = true) {
  const faults = [];
  for (const [key, cls] of [["open", ROCKET], ["east", BOLT], ["west", BOLT_WEST]]) {
    if (!flight[key].seen) faults.push(`${cls} never showed in flight in ${tics} tics`);
  }
  if ((server !== null) && !drawn) return faults;
  const { past, seen } = flight.open;
  const reach = server ? server.open.past : null;
  if (seen && (server === null) && (past < -APPROACH))
    faults.push(`the open lane's ${ROCKET} came no nearer than ${(-past).toFixed(1)} units short `
      + `of the ${TARGET}`);
  else if (seen && (reach !== null) && (reach - past > SHORT))
    faults.push(`the open lane's ${ROCKET} stopped ${(reach - past).toFixed(1)} units short of the `
      + `server's furthest reach, over the ${SHORT} allowed`);
  else if (seen && (past > LIMIT))
    faults.push(`the open lane's ${ROCKET} reached ${past.toFixed(1)} units past the ${TARGET}'s `
      + `near edge, over the ${LIMIT} allowed (${seen} reads held it)`);
  for (const [key, cls] of [["east", BOLT], ["west", BOLT_WEST]]) {
    const out = flight[key].past;
    if (flight[key].seen && (out < 0))
      faults.push(`the through lane's ${cls} never came out of the wall: its back got no further `
        + `than ${(-out).toFixed(1)} units short of the far face`);
  }
  return faults;
}

// [Kaori-Chani] The PASS and FAIL lines' margins: each named machine's furthest reaches.
export function reachText(named) {
  const v = (p) => ((p === null) ? "none" : p.toFixed(1));
  return named.map(([name, f]) => `${name} open ${v(f.open.past)}, east bolt out `
    + `${v(f.east.past)}, west bolt out ${v(f.west.past)}`).join("; ");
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

export async function judgeNetplay(set, label, { config } = {}) {
  const drawn = snapshotDraws(config);
  const faults = [];
  await cap.exec(set.server.c, "puke 1", { quietMs: 100 });
  const members = [set.server, ...set.clients];
  const reads = await Promise.all(members.map((m) => readEachTic(m.c, READ_TICS)));
  const flights = reads.map(furthest);
  members.forEach((m, i) => {
    const server = (i === 0) ? null : flights[0];
    faults.push(...pairFaults(flights[i], READ_TICS, server, drawn).map((f) => `${who(m)}: ${f}`));
  });
  const r = result(label, faults, `every machine's ${ROCKET} stopped within ${LIMIT} units of the `
    + `${TARGET} it met in the open, and its two bolts passed each other inside the wall`);
  return { ...r, line: `${r.line}; the furthest reaches: `
    + reachText(members.map((m, i) => [who(m), flights[i]])) };
}

// [Kaori-Chani] Legacy as the control, whose clients get the server's runs and are judged only on
// their flights, then level 3, where a mirror's run is the wire's burrow bit.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, lag: LAG, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, lag: LAG,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netburrowpair", wad: buildPairPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
