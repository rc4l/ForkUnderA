// [Kaori-Chani] Imps a server script kills, whose Death starts with zero-tic states that each spawn
// a client-side marker, then a visible state that spawns another, in two lanes: one killed on its
// spawn tic, so its mirror's first record is the corpse, and one killed after standing seen: exit 0
// when each client's markers match the server's deaths, where at level 3 a mirror first seen as the
// corpse ran at most the visible state (B.50); the seen lane's death, which a detour runs, guards.
// [Kaori-Chani] Two more lanes, one for each, kill monsters and decorations whose Death is only the
// zero-tic states, so the server destroys each as it dies: the same markers, and no body left. A
// last lane kills such ones past fua_snap_cull_dist from every client, which sees no less of them.
//
// usage:  node scenarios/netseeddeath.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const IMP = "ZxSeedImp", HEAD = "ZxSeedHead", TAIL = "ZxSeedTail";
// [Kaori-Chani] The zero-tic states heading the imp's Death, each spawning one head marker.
export const HEADS = 2;
// [Kaori-Chani] The imps' spots in each lane, apart as a corpse stays solid.
export const SPOT_XS = [320, 448, 576, 704];
// [Kaori-Chani] The monster and the decoration with no body, by turns in their lanes; the latter's
// Death follows straight on from its resting state.
export const GONE = ["ZxGoneImp", "ZxGoneBarrel"];
// [Kaori-Chani] The tics a seen imp stands alive before its kill, past its mirror's first records.
export const HOLD_TICS = 70;
// [Kaori-Chani] Each lane's row, script, first tid and the tics its imps stand before the kill.
export const LANES = [{ name: "seed", y: 640, script: 1, tid: 40, hold: 0 },
  { name: "seen", y: 448, script: 2, tid: 50, hold: HOLD_TICS },
  { name: "goneseed", y: 832, script: 3, tid: 60, hold: 0, gone: true },
  { name: "goneseen", y: 960, script: 4, tid: 70, hold: HOLD_TICS, gone: true },
  { name: "gonefar", y: 5200, script: 5, tid: 80, hold: HOLD_TICS, gone: true }];
// [Kaori-Chani] The starts' row, every client's distance from the far lane past fua_snap_cull_dist.
export const START_Y = 192, CULL_DIST = 4096;
export const classAt = (lane, k) => (lane.gone ? GONE[k % GONE.length] : IMP);
// [Kaori-Chani] How far from a lane's row a row is still in it.
export const LANE_BAND = 64;
// [Kaori-Chani] The tics between one kill and the next, and how long a death stands, past the read.
export const GAP_TICS = 35, DEATH_TICS = 350, DEATH_SPRITE = "TROOI";
// [Kaori-Chani] The server's tics from the pukes to the read: the hold, the kills and a margin.
export const READ_TICS = HOLD_TICS + (SPOT_XS.length - 1) * GAP_TICS + 70;
// [Kaori-Chani] ACS's Spawn, which stock acs.mjs doesn't name, and its strings.
export const PCD_SPAWN = 149;
export const STRINGS = [IMP, ...GONE];

const marker = (cls) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
const heads = `    TNT1 A 0 ${marker(HEAD)}\n`.repeat(HEADS);
const lasting = (name) => `Actor ${name}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n`
  + "  Spawn:\n    TNT1 A 3000\n    Stop\n  }\n}\n";

// [Kaori-Chani] The imp stands still until the script kills it, its Death the markers' chain.
export const DECORATE = `
Actor ${IMP}
{
  Monster
  Radius 16
  Height 56
  Health 10
  States
  {
  Spawn:
    TROO A -1
    Stop
  Death:
${heads}    TROO I ${DEATH_TICS} ${marker(TAIL)}
    Stop
  }
}

Actor ${GONE[0]}
{
  Monster
  Radius 16
  Height 56
  Health 10
  States
  {
  Spawn:
    TROO A -1
    Stop
  Death:
${heads}    Stop
  }
}

Actor ${GONE[1]}
{
  +SOLID
  +SHOOTABLE
  +NOBLOOD
  Radius 16
  Height 32
  Health 10
  States
  {
  Spawn:
    BAR1 A -1
  Death:
${heads}    Stop
  }
}

${lasting(HEAD)}
${lasting(TAIL)}`;

// [Kaori-Chani] A lane's k-th actor spawned at its spot, and killed by its health, so it takes
// Death.
export const spawnAt = (lane, k) => [PCD.PUSHNUMBER, STRINGS.indexOf(classAt(lane, k)),
  PCD.PUSHNUMBER,
  SPOT_XS[k] * 65536, PCD.PUSHNUMBER, lane.y * 65536, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER,
  lane.tid + k, PCD.PUSHNUMBER, 64, PCD_SPAWN, PCD.DROP];
export const killAt = (lane, k) => callSpecial(SPECIAL.Thing_Destroy, [lane.tid + k, 0]);

// [Kaori-Chani] A lane's script: the seed lane kills each imp on its spawn tic, before any capture
// saw it alive, and the seen lane spawns them all and kills each after its hold, GAP_TICS apart.
export function laneScript(lane) {
  const kills = SPOT_XS.flatMap((_, k) => [...(lane.hold ? [] : spawnAt(lane, k)),
    ...killAt(lane, k), PCD.DELAYDIRECT, GAP_TICS]);
  const lead = lane.hold
    ? [...SPOT_XS.flatMap((_, k) => spawnAt(lane, k)), PCD.DELAYDIRECT, lane.hold] : [];
  return [...lead, ...kills, PCD.TERMINATE];
}

// [Kaori-Chani] Each lane's script, puked on the server.
export const SCRIPTS = LANES.map((lane) => ({ number: lane.script, type: SCRIPT.CLOSED,
  code: laneScript(lane) }));

export function buildSeedMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 5504, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: START_Y, angle: 90, type: 1 });
  addPlayerStarts(m, [384, 640, 768].map((x) => [x, START_Y]));
  return m;
}

export function buildSeedPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSeedMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The lane a row stands in, by its y, or null off both.
export const laneOf = (r) => LANES.find((lane) => Math.abs(r.y - lane.y) < LANE_BAND) || null;

// [Kaori-Chani] One machine's imps standing in their visible death and its markers, by lane, and
// its markers off both lanes.
export function deathCounts(rows) {
  const lanes = Object.fromEntries(LANES.map((lane) => [lane.name,
    { deaths: 0, head: 0, tail: 0, left: 0 }]));
  let off = 0;
  for (const r of rows || []) {
    const kind = ((r.c === IMP) && (r.sprite === DEATH_SPRITE)) ? "deaths"
      : (r.c === HEAD) ? "head" : (r.c === TAIL) ? "tail" : GONE.includes(r.c) ? "left" : null;
    if (!kind) continue;
    const lane = laneOf(r);
    if (lane) lanes[lane.name][kind] += 1;
    else if ((kind === "head") || (kind === "tail")) off += 1;
  }
  return { lanes, off };
}

// [Kaori-Chani] The server's faults: a lane whose imps didn't all die, one of the others left, or a
// marker, which only a client makes.
export function serverFaults({ lanes, off }) {
  const faults = LANES.filter((lane) => !lane.gone && (lanes[lane.name].deaths !== SPOT_XS.length))
    .map((lane) => `the ${lane.name} lane holds ${lanes[lane.name].deaths} dead ${IMP}, not the `
      + `script's ${SPOT_XS.length}`);
  faults.push(...leftFaults(lanes));
  const made = off + LANES.reduce((n, lane) => n + lanes[lane.name].head + lanes[lane.name].tail,
    0);
  if (made) faults.push(`it made ${made} markers, which only a client makes`);
  return faults;
}

// [Kaori-Chani] The gone lanes whose actors a machine still has.
const leftFaults = (lanes) => LANES.filter((lane) => lanes[lane.name].left).map((lane) =>
  `the ${lane.name} lane still holds ${lanes[lane.name].left} of ${GONE.join(" and ")}`);

// [Kaori-Chani] The deaths each lane had: the server's bodies, or every actor in a gone one.
export const deathsOf = ({ lanes }) => Object.fromEntries(LANES.map((lane) => [lane.name,
  lane.gone ? SPOT_XS.length - lanes[lane.name].left : lanes[lane.name].deaths]));

// [Kaori-Chani] A client's faults: in each lane, head or tail markers other than the server's
// deaths there spawn, an actor left in a gone one, and any marker off the lanes.
export function clientFaults({ lanes, off }, deaths) {
  const faults = leftFaults(lanes);
  for (const lane of LANES) {
    const n = deaths[lane.name], { head, tail } = lanes[lane.name], tails = lane.gone ? 0 : n;
    if (head !== HEADS * n)
      faults.push(`the ${lane.name} lane shows ${head} ${HEAD}, not the ${HEADS * n} the zero-tic `
        + `states of its ${n} deaths spawn`);
    if (tail !== tails)
      faults.push(`the ${lane.name} lane shows ${tail} ${TAIL}, not the ${tails} the visible `
        + `states of its ${n} deaths spawn`);
  }
  if (off) faults.push(`${off} markers stand off the lanes`);
  return faults;
}

// [Kaori-Chani] The counts for the PASS and FAIL lines alike: the server's deaths by lane, and each
// named client's head and tail markers there.
export function countsText(deaths, named) {
  const lanes = (f) => LANES.map((lane) => `${lane.name} ${f(lane)}`).join(", ");
  return `the server's deaths: ${lanes((lane) => deaths[lane.name])}; head/tail markers: `
    + named.map(([name, { lanes: l }]) => `${name} `
      + lanes((lane) => `${l[lane.name].head}/${l[lane.name].tail}`)).join("; ");
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  for (const lane of LANES) await cap.exec(sc, `puke ${lane.script}`, { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const server = deathCounts(await actorRows(sc, { all: true }));
  const deaths = deathsOf(server);
  const faults = serverFaults(server).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const counts = deathCounts(await actorRows(m.c, { all: true }));
    faults.push(...clientFaults(counts, deaths).map((f) => `${who(m)}: ${f}`));
    named.push([who(m), counts]);
  }
  const r = result(label, faults, `each client's markers match the server's deaths, ${HEADS} `
    + `${HEAD} a death and one ${TAIL} a body`);
  return { ...r, line: `${r.line}; ${countsText(deaths, named)}` };
}

// [Doruk-Aksoy] Level 3.
export const CONFIGS = [
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netseeddeath", wad: buildSeedPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
