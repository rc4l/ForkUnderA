// [Kaori-Chani] A deathmatch with shoot-through-allies on, where a player's rockets meet a monster
// friendly to that player, one friendly to none and one hostile, the clients at 150 ms: exit 0
// when every machine's rocket passes the first and stops at the other two, as the server's does.
//
// usage:  node scenarios/netallies.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT, AcsScript } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const ROCKET = "ZxPlayerRocket", ALLY = "ZxAlly", ALLY_ED = 20466;
export const FOE = "ZxFoe", FOE_ED = 20467;
export const PLAYER_TID = 30, FRIEND_TID = 31;
export const ROCKET_RADIUS = 11, MONSTER_RADIUS = 20, SPEED = 50;
// [Kaori-Chani] SetActorProperty's master TID, which makes a monster friendly to a player's body.
export const APROP_MASTER_TID = 25;
// [Kaori-Chani] The sprite a rocket flies in, the only one read, as a death stands where it hit.
export const FLY_SPRITE = "MISLA";
// [Kaori-Chani] The player stands at the room's centre, each lane's monster this far along it.
export const CENTRE = 1024, DISTANCE = 384;
// [Kaori-Chani] The deathmatch starts stand south of the centre, off every lane, so no player
// spawns on the shooter there and telefrags it.
export const STARTS = [[CENTRE - 512, 256], [CENTRE + 512, 256]];
// [Kaori-Chani] The lanes by their angle byte and direction, and whether the server's rocket
// passes the monster on it, as only the friend is the player's ally.
export const LANES = [
  { name: "friend", angle: 0, dir: [1, 0], pass: true },
  { name: "stray", angle: 64, dir: [0, 1], pass: false },
  { name: "foe", angle: 128, dir: [-1, 0], pass: false },
];
// [Kaori-Chani] How far off its lane's line a rocket still flies on it.
export const LANE_BAND = 64;
// [Kaori-Chani] Each lane's monster's near edge along it.
export const EDGE = DISTANCE - MONSTER_RADIUS;
// [Kaori-Chani] How far past the near edge a stopped rocket's front may reach, and how far a
// passing one's must, its back then clear of the far edge.
export const LIMIT = 8, PASS_REACH = 2 * MONSTER_RADIUS + 2 * ROCKET_RADIUS;
// [Kaori-Chani] How near the server's rocket must come, as its last read in flight can be up to a
// tic's travel short, and how far short of that a client's may stop where the snapshot draws it.
export const APPROACH = 2 * SPEED, SHORT = SPEED + LIMIT;
// [Kaori-Chani] Whether the snapshot draws a client's rockets, so its stop short is judged: a
// legacy client's own copy stops by legacy's timing, which isn't this port's to judge.
export const snapshotDraws = (config) => Number(config?.serverCvars?.fua_snap ?? 0) !== 0;
// [Kaori-Chani] Each machine's own tics read from the puke: the flights take about 20.
export const READ_TICS = 70;
export const LAG = "150,150";
export const ALLIES_CVARS = { deathmatch: 1, sv_shootthroughallies: 1 };

// [Kaori-Chani] The rocket does no damage and the monsters never wake, so all three stand.
export const DECORATE = `
Actor ${ROCKET}
{
  Projectile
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

Actor ${ALLY} ${ALLY_ED}
{
  Monster
  -COUNTKILL
  +FRIENDLY
  Radius ${MONSTER_RADIUS}
  Height 56
  Health 1000
  Speed 0
  +NODAMAGE
  +NOBLOOD
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}

Actor ${FOE} ${FOE_ED}
{
  Monster
  -COUNTKILL
  Radius ${MONSTER_RADIUS}
  Height 56
  Health 1000
  Speed 0
  +NODAMAGE
  +NOBLOOD
  States
  {
  Spawn:
    TROO A -1
    Stop
  }
}
`;

export const STRINGS = [ROCKET];

const push = (...values) => values.flatMap((v) => [PCD.PUSHNUMBER, v]);
const fixed = (v) => Math.round(v * 65536);

// [Kaori-Chani] The first player to enter takes the TID, moves to the centre and becomes the
// friend's master, a later one never firing; puked on the server, the shooter fires down each lane.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...LANES.flatMap((l) => [...push(PLAYER_TID, STRINGS.indexOf(ROCKET), l.angle,
      SPEED * 8, 0, 0, 0), PCD.SPAWNPROJECTILE]), PCD.TERMINATE] },
  { number: 2, type: SCRIPT.ENTER,
    code: (at) => new AcsScript()
      .emit(...push(0, PLAYER_TID), PCD.THINGCOUNT).jump(PCD.IFGOTO, "taken")
      .emit(...callSpecial(SPECIAL.Thing_ChangeTID, [0, PLAYER_TID]),
        ...push(0, fixed(CENTRE), fixed(CENTRE), 0, 0), PCD.SETACTORPOSITION, PCD.DROP,
        ...push(FRIEND_TID, APROP_MASTER_TID, PLAYER_TID), PCD.SETACTORPROPERTY)
      .label("taken").emit(PCD.TERMINATE).words(at) },
];

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
  textureceiling: "CEIL3_5", lightlevel: 192 };

const laneNamed = (name) => LANES.find((l) => l.name === name);
const spotOn = (lane, d) => [CENTRE + lane.dir[0] * d, CENTRE + lane.dir[1] * d];

export function buildAlliesMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2 * CENTRE, 2 * CENTRE, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: CENTRE, y: CENTRE, angle: 0, type: 1 });
  for (const [x, y] of STARTS) m.thing({ x, y, angle: 90, type: 11 });
  const [fx, fy] = spotOn(laneNamed("friend"), DISTANCE);
  m.thing({ x: fx, y: fy, angle: 180, type: ALLY_ED, id: FRIEND_TID });
  const [sx, sy] = spotOn(laneNamed("stray"), DISTANCE);
  m.thing({ x: sx, y: sy, angle: 270, type: ALLY_ED });
  const [ex, ey] = spotOn(laneNamed("foe"), DISTANCE);
  m.thing({ x: ex, y: ey, angle: 0, type: FOE_ED });
  return m;
}

export function buildAlliesPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildAlliesMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The lane a row flies on, by how far along and across each lane's line it stands
// from the centre, and how far along it, null for none.
export function laneOf(r) {
  const dx = r.x - CENTRE, dy = r.y - CENTRE;
  for (const lane of LANES) {
    const along = dx * lane.dir[0] + dy * lane.dir[1];
    const across = Math.abs(dx * lane.dir[1] - dy * lane.dir[0]);
    if ((along > across) && (across < LANE_BAND)) return { lane, along };
  }
  return null;
}

// [Kaori-Chani] Each rocket in flight in one read that stands on a lane, with how far along it.
const onLanes = (rows) => (rows || []).filter((r) => (r.c === ROCKET) && (r.sprite === FLY_SPRITE))
  .map((r) => laneOf(r)).filter((on) => on !== null);

// [Kaori-Chani] How far past its lane's monster's near edge the front of each rocket in flight
// reaches in one read, by lane.
export function pastIn(rows) {
  const past = {};
  for (const { lane, along } of onLanes(rows)) {
    const p = along + ROCKET_RADIUS - EDGE;
    past[lane.name] = (past[lane.name] === undefined) ? p : Math.max(past[lane.name], p);
  }
  return past;
}

// [Kaori-Chani] How many rockets in flight one read holds on each lane, one shooter firing one.
export function countIn(rows) {
  const count = {};
  for (const { lane } of onLanes(rows)) count[lane.name] = (count[lane.name] ?? 0) + 1;
  return count;
}

// [Kaori-Chani] Each lane's furthest reach past its monster over a flight's reads, null for none,
// how many reads held its rocket in flight, and the most rockets in flight on it in one read.
export function furthest(reads) {
  const lanes = Object.fromEntries(LANES.map((l) => [l.name, { past: null, seen: 0, most: 0 }]));
  for (const rows of reads) {
    for (const [name, p] of Object.entries(pastIn(rows))) {
      const f = lanes[name];
      f.seen += 1;
      f.past = (f.past === null) ? p : Math.max(f.past, p);
    }
    for (const [name, n] of Object.entries(countIn(rows)))
      lanes[name].most = Math.max(lanes[name].most, n);
  }
  return lanes;
}

// [Kaori-Chani] A machine's faults by lane, `unjudged` aside: two rockets in flight at once, none,
// an ally not cleared, a stop short (a client's only where `drawn`), or one past over the limit.
export function alliesFaults(lanes, tics, server = null, unjudged = [], drawn = true) {
  const faults = [];
  for (const { name, pass } of LANES) {
    if (unjudged.includes(name)) continue;
    const { past, seen, most } = lanes[name];
    const reach = server ? server[name].past : null;
    if (most > 1)
      faults.push(`the ${name} lane held ${most} ${ROCKET}s in flight in one read, where its one `
        + "shooter fires one");
    if (!seen) faults.push(`the ${name} lane never showed ${ROCKET} in flight in ${tics} tics`);
    else if (pass && (past < PASS_REACH))
      faults.push(`the ${name} lane's ${ROCKET} reached ${past.toFixed(1)} units past the ally's `
        + `near edge, short of the ${PASS_REACH} that clears it`);
    else if (pass) continue;
    else if ((server === null) && (past < -APPROACH))
      faults.push(`the ${name} lane's ${ROCKET} came no nearer than ${(-past).toFixed(1)} units `
        + "short of its monster");
    else if (drawn && (reach !== null) && (reach - past > SHORT))
      faults.push(`the ${name} lane's ${ROCKET} stopped ${(reach - past).toFixed(1)} units short `
        + `of the server's furthest reach, over the ${SHORT} allowed`);
    else if (past > LIMIT)
      faults.push(`the ${name} lane's ${ROCKET} reached ${past.toFixed(1)} units past its `
        + `monster's near edge, over the ${LIMIT} allowed (${seen} reads held it)`);
  }
  return faults;
}

// [Kaori-Chani] The PASS and FAIL lines' margins: each named machine's furthest reach by lane.
export function frontsText(named) {
  const reach = (p) => ((p === null) ? "none" : p.toFixed(1));
  return named.map(([name, lanes]) => `${name} `
    + LANES.map((l) => `${l.name} ${reach(lanes[l.name].past)}`).join(", ")).join("; ");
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
  const unjudged = config?.unjudged || [];
  const drawn = snapshotDraws(config);
  const faults = [];
  await cap.exec(set.server.c, "puke 1", { quietMs: 100 });
  const members = [set.server, ...set.clients];
  const reads = await Promise.all(members.map((m) => readEachTic(m.c, READ_TICS)));
  const flights = reads.map(furthest);
  members.forEach((m, i) => {
    const [server, skip] = (i === 0) ? [null, []] : [flights[0], unjudged];
    faults.push(...alliesFaults(flights[i], READ_TICS, server, skip, drawn)
      .map((f) => `${who(m)}: ${f}`));
  });
  const aside = unjudged.length ? ` (the clients' ${unjudged.join(", ")} lane unjudged)` : "";
  const r = result(label, faults, `every machine's ${ROCKET} passed the player's ally and stopped `
    + `within ${LIMIT} units of the others${aside}`);
  return { ...r, line: `${r.line}; the furthest reach past each monster: `
    + frontsText(members.map((m, i) => [who(m), flights[i]])) };
}

// [Kaori-Chani] Legacy as the control, whose clients aren't sent a monster's friend player, so
// their copies stop at the friend, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, lag: LAG, unjudged: ["friend"],
    serverCvars: { ...LEGACY_SERVER_CVARS, ...ALLIES_CVARS } },
  { name: "snap3", players: 1, observers: 1, lag: LAG,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, ...ALLIES_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netallies", wad: buildAlliesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
