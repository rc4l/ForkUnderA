// [Kaori-Chani] Missiles whose stop turns on what a script or the flight changed, the clients at
// 150 ms: exit 0 when no machine's missile in flight reaches more than 8 units past a post whose
// species ACS changed, a post whose group ACS took the missile out of, the gunner its reflected
// missile comes back to, or a gunner holding the id of the one that fired it, and each client the
// snapshot draws shows the one crash its NOBLOOD post gives, a legacy client judged only on seeing
// each lane's flight.
//
// usage:  node scenarios/netmissilerules.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const ROCKET = "ZxRuleRocket", MARK = "ZxCrashMark";
export const GUNNER = "ZxRuleGunner", GUNNER_ED = 20481, GUNNER_TID = 25;
export const KIN_POST = "ZxKinPost", KIN_POST_ED = 20482, KIN_TID = 26;
export const THRU_POST = "ZxThruPost", THRU_POST_ED = 20483;
export const CRASH_POST = "ZxCrashPost", CRASH_POST_ED = 20484;
export const MIRROR_POST = "ZxMirrorPost", MIRROR_POST_ED = 20485;
// [Kaori-Chani] The reused lane's gunner, which a script fires and removes, the holder of its class
// spawned on the spot ahead taking its id.
export const REUSE_GUNNER = "ZxReuseGunner", REUSE_GUNNER_ED = 20486, REUSE_TID = 27;
export const HOLDER_TID = 28, REUSE_SPOT_TID = 34;
// [Kaori-Chani] Where the holder stands, far enough east to stand long before the rocket comes.
export const REUSE_HOLDER_X = 1152;
// [Kaori-Chani] The species the rocket and the kin post share, and the one ACS gives the post.
export const KIN = "ZxKin", STRANGER = "ZxStranger";
// [Kaori-Chani] ACS properties by number: APROP_Species and APROP_FUA_ThruBits.
export const APROP_Species = 20, APROP_FUA_ThruBits = 56;
// [Kaori-Chani] The map spots the three scripted rockets leave from, by lane, and the TID the
// ThruBits lane's rocket takes.
export const MAP_SPOT = 9001, SPOT_TIDS = { species: 31, thru: 32, crash: 33 }, THRU_TID = 40;
export const ROCKET_RADIUS = 11, POST_RADIUS = 10, GUNNER_RADIUS = 16, SPEED = 20;
// [Kaori-Chani] The sprite a rocket flies in, the only one read, as a death stands where it hit.
export const FLY_SPRITE = "MISLA";
// [Kaori-Chani] The spots and the gunner stand west of the posts, everything facing east.
export const SPOT_X = 128, GUNNER_X = 256, POST_X = 768, SPOT_HEIGHT = 16;
// [Kaori-Chani] The lanes by their y: each judged edge, and the way a rocket crosses it, the
// reflected one coming back west to its gunner's east face.
export const LANES = [
  { name: "species", y: 256, edge: POST_X - POST_RADIUS, dir: 1 },
  { name: "thru", y: 448, edge: POST_X - POST_RADIUS, dir: 1 },
  { name: "crash", y: 640, edge: POST_X - POST_RADIUS, dir: 1 },
  { name: "reflected", y: 832, edge: GUNNER_X + GUNNER_RADIUS, dir: -1 },
  { name: "reused", y: 1024, edge: REUSE_HOLDER_X - GUNNER_RADIUS, dir: 1 },
];
// [Kaori-Chani] How far off its lane's y a row still stands on it.
export const LANE_BAND = 64;
// [Kaori-Chani] How far past its edge a rocket's front may reach.
export const LIMIT = 8;
// [Kaori-Chani] How near the server's rocket must come, and how far short of the server's reach a
// client's may stop where the snapshot draws it.
export const APPROACH = 2 * SPEED, SHORT = SPEED + LIMIT;
// [Kaori-Chani] The tics from the species change to the volley, so the change has reached every
// client, and from the volley to the ThruBits change, well before its rocket reaches the post.
export const SPECIES_TICS = 8, THRU_TICS = 6;
// [Kaori-Chani] The tics from the reused lane's shot to its gunner's removal, well after its
// rocket's enter is acked, so no enter re-sent tells a client the shooter has gone.
export const REUSE_TICS = 20;
// [Kaori-Chani] The server hands the id freed last out again at once, which the holder takes.
export const REUSE_CVARS = { fua_dev_reusenetids: 1 };
// [Kaori-Chani] Each machine's own tics read from the puke: the reflected rocket's flight out at
// 20 and back at 10 ends near tic 90.
export const READ_TICS = 130;
export const LAG = "150,150";
// [Kaori-Chani] Whether the snapshot draws a client's missiles, so its reach is judged.
export const snapshotDraws = (config) => Number(config?.serverCvars?.fua_snap ?? 0) !== 0;

const laneNamed = (name) => LANES.find((l) => l.name === name);

const post = (name, ed, lines) => `
Actor ${name} ${ed}
{
  Radius ${POST_RADIUS}
  Height 56
  Health 1000
  +SOLID
  +SHOOTABLE
  +NODAMAGE
${lines.map((l) => `  ${l}\n`).join("")}  States
  {
  Spawn:
    BAR1 A -1
    Stop
  }
}
`;

// [Kaori-Chani] The rocket passes its own species and group 1's ALLOWTHRUBITS posts, and a crash
// leaves a marker only a client makes; the posts take no damage, so they stand.
export const DECORATE = `
Actor ${ROCKET}
{
  Projectile
  Radius ${ROCKET_RADIUS}
  Height 8
  Speed ${SPEED}
  Damage 0
  Species "${KIN}"
  ThruBits 1
  +THRUSPECIES
  States
  {
  Spawn:
    MISL A 1
    Loop
  Crash:
    TNT1 A 0 A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    Goto Death
  Death:
    MISL B 8
    Stop
  }
}

Actor ${MARK}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 3000
    Stop
  }
}

Actor ${GUNNER} ${GUNNER_ED}
{
  Monster
  -COUNTKILL
  Radius ${GUNNER_RADIUS}
  Height 56
  Health 1000
  +NODAMAGE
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

Actor ${REUSE_GUNNER} ${REUSE_GUNNER_ED}
{
  Monster
  -COUNTKILL
  Radius ${GUNNER_RADIUS}
  Height 56
  Health 1000
  +NODAMAGE
  States
  {
  Spawn:
    TROO A -1
    Stop
  Fire:
    TROO F 1 A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)
    TROO A -1
    Stop
  }
}
${post(KIN_POST, KIN_POST_ED, [`Species "${KIN}"`])}${post(THRU_POST, THRU_POST_ED,
  ["ThruBits 1", "+ALLOWTHRUBITS"])}${post(CRASH_POST, CRASH_POST_ED, ["+NOBLOOD"])}${post(
  MIRROR_POST, MIRROR_POST_ED, ["+REFLECTIVE", "+MIRRORREFLECT"])}`;

export const STRINGS = [ROCKET, STRANGER, "Fire", REUSE_GUNNER];

const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
const fire = (lane, newtid = 0) => [...push(SPOT_TIDS[lane], STRINGS.indexOf(ROCKET), 0,
  SPEED * 8, 0, 0, newtid), PCD.SPAWNPROJECTILE];

// [Kaori-Chani] The reused lane's gunner fires, and later makes way for a holder of its class.
const reuse = () => [...push(REUSE_TID, STRINGS.indexOf("Fire"), 0), PCD.SETACTORSTATE, PCD.DROP,
  PCD.DELAYDIRECT, REUSE_TICS, ...callSpecial(SPECIAL.Thing_Remove, [REUSE_TID]),
  ...callFunc(ACSF.SpawnSpotForced, [STRINGS.indexOf(REUSE_GUNNER), REUSE_SPOT_TID, HOLDER_TID,
    128]), PCD.DROP];

// [Kaori-Chani] Puked on the server once every client is in: the kin post is made a stranger, three
// rockets fly and the gunner wakes, the ThruBits rocket leaves group 1, and the reused lane fires.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...push(KIN_TID, APROP_Species, STRINGS.indexOf(STRANGER)), PCD.SETACTORPROPERTY,
      PCD.DELAYDIRECT, SPECIES_TICS, ...fire("species"), ...fire("thru", THRU_TID),
      ...fire("crash"), ...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]),
      PCD.DELAYDIRECT, THRU_TICS, ...push(THRU_TID, APROP_FUA_ThruBits, 0),
      PCD.SETACTORPROPERTY, ...reuse(), PCD.TERMINATE] },
];

export function buildRulesMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1536, 1216, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 64], [832, 64], [1280, 64]]);
  for (const [lane, tid] of Object.entries(SPOT_TIDS))
    m.thing({ x: SPOT_X, y: laneNamed(lane).y, height: SPOT_HEIGHT, angle: 0, type: MAP_SPOT,
      id: tid });
  m.thing({ x: POST_X, y: laneNamed("species").y, angle: 180, type: KIN_POST_ED, id: KIN_TID });
  m.thing({ x: POST_X, y: laneNamed("thru").y, angle: 180, type: THRU_POST_ED });
  m.thing({ x: POST_X, y: laneNamed("crash").y, angle: 180, type: CRASH_POST_ED });
  const reflected = laneNamed("reflected").y;
  m.thing({ x: GUNNER_X, y: reflected, angle: 0, type: GUNNER_ED, id: GUNNER_TID, dormant: true });
  m.thing({ x: POST_X, y: reflected, angle: 180, type: MIRROR_POST_ED });
  const reused = laneNamed("reused").y;
  m.thing({ x: GUNNER_X, y: reused, angle: 0, type: REUSE_GUNNER_ED, id: REUSE_TID });
  m.thing({ x: REUSE_HOLDER_X, y: reused, angle: 180, type: MAP_SPOT, id: REUSE_SPOT_TID });
  return m;
}

export function buildRulesPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildRulesMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The lane a row stands on, by its y, null for none.
export function laneOf(r) {
  return LANES.find((l) => Math.abs(r.y - l.y) < LANE_BAND) || null;
}

// [Kaori-Chani] How far past its lane's edge each rocket in flight reaches in one read, by lane,
// the reflected lane's only once its rocket flies west.
export function pastIn(rows) {
  const past = {};
  for (const r of rows || []) {
    if ((r.c !== ROCKET) || (r.sprite !== FLY_SPRITE)) continue;
    const lane = laneOf(r);
    if (!lane || ((lane.dir < 0) && !(r.vx < 0))) continue;
    const p = (lane.dir > 0) ? r.x + ROCKET_RADIUS - lane.edge : lane.edge - (r.x - ROCKET_RADIUS);
    past[lane.name] = (past[lane.name] === undefined) ? p : Math.max(past[lane.name], p);
  }
  return past;
}

// [Kaori-Chani] Each lane's furthest reach past its edge over a flight's reads, null for none, and
// how many reads held its rocket there.
export function furthest(reads) {
  const lanes = Object.fromEntries(LANES.map((l) => [l.name, { past: null, seen: 0 }]));
  for (const rows of reads) {
    for (const [name, p] of Object.entries(pastIn(rows))) {
      const f = lanes[name];
      f.seen += 1;
      f.past = (f.past === null) ? p : Math.max(f.past, p);
    }
  }
  return lanes;
}

// [Kaori-Chani] A machine's faults by lane: no rocket in flight, then, unless it's a client not
// `drawn`, one short of its edge (the server's) or of the server's reach, or past over the limit.
export function rulesFaults(lanes, tics, server = null, drawn = true) {
  const faults = [];
  for (const { name } of LANES) {
    const { past, seen } = lanes[name];
    const reach = server ? server[name].past : null;
    if (!seen) faults.push(`the ${name} lane never showed ${ROCKET} in flight in ${tics} tics`);
    else if ((server !== null) && !drawn) continue;
    else if ((server === null) && (past < -APPROACH))
      faults.push(`the ${name} lane's ${ROCKET} came no nearer than ${(-past).toFixed(1)} units `
        + "short of its edge");
    else if ((reach !== null) && (reach - past > SHORT))
      faults.push(`the ${name} lane's ${ROCKET} stopped ${(reach - past).toFixed(1)} units short `
        + `of the server's furthest reach, over the ${SHORT} allowed`);
    else if (past > LIMIT)
      faults.push(`the ${name} lane's ${ROCKET} reached ${past.toFixed(1)} units past its edge, `
        + `over the ${LIMIT} allowed (${seen} reads held it)`);
  }
  return faults;
}

// [Kaori-Chani] One read's crash markers: on the crash lane, and anywhere else.
export function marksIn(rows) {
  const marks = { crash: 0, off: 0 };
  for (const r of rows || []) {
    if (r.c !== MARK) continue;
    if (laneOf(r) === laneNamed("crash")) marks.crash += 1;
    else marks.off += 1;
  }
  return marks;
}

// [Kaori-Chani] A machine's marker faults: the server makes none, a client the snapshot draws
// shows the one crash, and a legacy client isn't judged on them.
export function markFaults({ crash, off }, server, drawn) {
  if (server) return ((crash + off) > 0) ? [`it made ${crash + off} ${MARK}, which only a client `
    + "makes"] : [];
  if (!drawn) return [];
  const faults = [];
  if (crash !== 1)
    faults.push(`the crash lane shows ${crash} ${MARK}, not the 1 its NOBLOOD post's crash spawns`);
  if (off) faults.push(`${off} ${MARK} stand off the crash lane`);
  return faults;
}

// [Kaori-Chani] The server's reused lane: its gunner's id in the first read holding it and the
// holder's in the last, each null where no read does.
export function reuseIds(reads) {
  const at = (rows, x) => (rows || []).find((r) => (r.c === REUSE_GUNNER)
    && (laneOf(r) === laneNamed("reused")) && (Math.abs(r.x - x) < GUNNER_RADIUS));
  const gunner = reads.map((rows) => at(rows, GUNNER_X)).find(Boolean);
  const holder = [...reads].reverse().map((rows) => at(rows, REUSE_HOLDER_X)).find(Boolean);
  return { gunner: gunner?.netid ?? null, holder: holder?.netid ?? null };
}

// [Kaori-Chani] The server's fault when the holder didn't take its gunner's id, which would leave
// the reused lane's rule untested while its reach still passed.
export function reuseFaults({ gunner, holder }) {
  if ((gunner !== null) && (gunner === holder)) return [];
  return [`the reused lane's holder has id ${holder ?? "none"}, not its gunner's `
    + `${gunner ?? "unread"}, so the reuse went untested`];
}

// [Kaori-Chani] The PASS and FAIL lines' margins: each named machine's furthest reach by lane and
// its markers.
export function reachText(named) {
  const reach = (p) => ((p === null) ? "none" : p.toFixed(1));
  return named.map(([name, lanes, marks]) => `${name} `
    + LANES.map((l) => `${l.name} ${reach(lanes[l.name].past)}`).join(", ")
    + `, marks ${marks.crash}/${marks.off}`).join("; ");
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
  const marks = reads.map((r) => marksIn(r[r.length - 1]));
  members.forEach((m, i) => {
    const server = (i === 0) ? null : flights[0];
    faults.push(...rulesFaults(flights[i], READ_TICS, server, drawn).map((f) => `${who(m)}: ${f}`),
      ...markFaults(marks[i], i === 0, drawn).map((f) => `${who(m)}: ${f}`));
  });
  const ids = reuseIds(reads[0]);
  faults.push(...reuseFaults(ids).map((f) => `${who(set.server)}: ${f}`));
  const r = result(label, faults, `no machine's ${ROCKET} in flight reached more than ${LIMIT} `
    + "units past its lane's edge, and each drawn client showed the crash");
  return { ...r, line: `${r.line}; the holder took id ${ids.holder ?? "none"} from its gunner's `
    + `${ids.gunner ?? "unread"}; the furthest reach past each edge: `
    + reachText(members.map((m, i) => [who(m), flights[i], marks[i]])) };
}

// [Kaori-Chani] Legacy as the control, where only each client's flights are judged, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, lag: LAG,
    serverCvars: { ...LEGACY_SERVER_CVARS, ...REUSE_CVARS } },
  { name: "snap3", players: 1, observers: 1, lag: LAG,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, ...REUSE_CVARS } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netmissilerules", wad: buildRulesPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
