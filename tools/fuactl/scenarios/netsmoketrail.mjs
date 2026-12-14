// [Kaori-Chani] Rocket volleys in three lanes and four standing actors, the clients at
// cl_rockettrails 2: exit 0 when no smoke mirror reaches a client, and each client shows its own
// visible smoke wherever stock's Tick would make it, about as much as the server's effects byte and
// flags make at stock's cadence, where at level 3 the server's smoke came as hidden mirrors.
//
// usage:  node scenarios/netsmoketrail.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const GUNNER_TID = 24, VOLLEY = 6, SPEED = 20;
// [Kaori-Chani] The smoke is RocketSmokeTrail's replacement, which every spawn of it makes, so a
// stock one drawn anywhere is a spawn that skipped it.
export const SMOKE = "ZxSmoke", STOCK_SMOKE = "RocketSmokeTrail";
export const RF_INVISIBLE = 0x8000, MF_MISSILE = 0x10000;
// [Kaori-Chani] How long a puff stands, without rising, so all of a volley's is there at the read.
export const SMOKE_LIFE = 175;
// [Kaori-Chani] The tics a cut rocket flies with ROCKETTRAIL before A_ChangeFlag takes it off.
export const CUT_TICS = 40;
// [Kaori-Chani] A rocket of its own flags, a child of stock's Rocket adding none, and one whose
// trail is cut mid-flight, each fired east along its own line by its own gunner.
export const LANES = [
  { name: "own", gunner: "ZxVolleyGunner", ed: 20471, rocket: "ZxSmokeRocket", y: 192 },
  { name: "child", gunner: "ZxChildGunner", ed: 20472, rocket: "ZxChildRocket", y: 320 },
  { name: "cut", gunner: "ZxCutGunner", ed: 20473, rocket: "ZxCutRocket", y: 448,
    cut: CUT_TICS },
];
// [Kaori-Chani] Map-placed actors standing with ROCKETTRAIL: a chimney, a NOINTERACTION one whose
// Tick never reaches the smoke, and two whose NOINTERACTION the wake's script clears and sets.
export const SPOTS = [
  { name: "chimney", cls: "ZxChimney", ed: 20474, at: [1024, 640] },
  { name: "quiet", cls: "ZxQuiet", ed: 20475, at: [1408, 640] },
  { name: "woken", cls: "ZxWoken", ed: 20476, at: [640, 640], tid: 25, flip: 0 },
  { name: "hushed", cls: "ZxHushed", ed: 20477, at: [256, 640], tid: 26, flip: 1 },
];
export const FLIPPED = SPOTS.filter((spot) => spot.tid), FLAG = "NOINTERACTION";
export const STRINGS = [FLAG];
export const GUNNER_X = 128, WALL_X = 1792, ROOM_Y = 768;
// [Kaori-Chani] Each gunner's radius, and each rocket's, stock's Rocket's as ZxSmokeRocket's.
export const GUNNER_RADIUS = 16, ROCKET_RADIUS = 11;
// [Kaori-Chani] How far off a lane's line or a spot, or past a lane's end, a smoke actor may be.
export const PATH_SLACK = 16;
// [Kaori-Chani] Stock's smoke cadence, a spawn each fourth tic a rocket ticks with its trail on.
export const PERIOD = 4;
// [Kaori-Chani] Where a cut rocket stands at its cut, and the slack past it, one spawn's spacing.
export const CUT_X = GUNNER_X + (SPEED * CUT_TICS), CUT_SLACK = SPEED * PERIOD;
// [Kaori-Chani] How far a client's own smoke in a lane or at the chimney may sit from its expected.
export const COUNT_BAND = 0.15;
// [Kaori-Chani] Tics before the wake, a puff's life, so the chimney's standing smoke is whole on
// every machine; then tics from the wake to the read, as each volley goes over 24 and flies 82.
export const WAIT_TICS = SMOKE_LIFE, READ_TICS = 140;
// [Kaori-Chani] The chimney's smoke at the read: the puffs spawned within a puff's life, at stock's
// cadence, a life up to 3 tics short of SMOKE_LIFE by stock's draw.
export const CHIMNEY_SMOKE = Math.floor(SMOKE_LIFE / PERIOD);
// [Kaori-Chani] A flipped spot's smoke at the read: the woken's from the wake, and the hushed's
// left from the puffs spawned a life before the read, at stock's cadence.
export const WOKEN_SMOKE = Math.floor(READ_TICS / PERIOD);
export const HUSHED_SMOKE = Math.ceil((SMOKE_LIFE - READ_TICS) / PERIOD);

const gunnerDecorate = ({ gunner, ed, rocket }) => `
Actor ${gunner} ${ed}
{
  Monster
  Radius ${GUNNER_RADIUS}
  Height 56
  Health 1000
  +LOOKALLAROUND
  States
  {
  Spawn:
    TROO A 2 A_Look
    Loop
  See:
${Array(VOLLEY).fill(`    TROO F 4 A_SpawnProjectile("${rocket}", 32, 0, 0, CMF_AIMDIRECTION)`)
    .join("\n")}
    TROO A -1
    Stop
  }
}
`;

// [Kaori-Chani] The own and cut rockets do no damage; the child keeps all of Rocket's, its blast
// at the far wall; the chimney and hushed have only the trail, the quiet and woken NOINTERACTION.
export const DECORATE = `${LANES.map(gunnerDecorate).join("")}
Actor ZxSmokeRocket
{
  Projectile
  Radius ${ROCKET_RADIUS}
  Height 8
  Speed ${SPEED}
  Damage 0
  +ROCKETTRAIL
  States
  {
  Spawn:
    TNT1 A 1
    Loop
  Death:
    TNT1 A 8
    Stop
  }
}

Actor ZxChildRocket : Rocket {}

Actor ZxCutRocket : ZxSmokeRocket
{
  States
  {
  Spawn:
    TNT1 A ${CUT_TICS}
    TNT1 A 0 A_ChangeFlag("ROCKETTRAIL", false)
  Fly:
    TNT1 A 1
    Loop
  }
}

Actor ZxChimney 20474
{
  Radius 8
  Height 16
  +ROCKETTRAIL
  States
  {
  Spawn:
    CAND A -1
    Stop
  }
}

Actor ZxQuiet 20475
{
  Radius 8
  Height 16
  +NOINTERACTION
  +ROCKETTRAIL
  States
  {
  Spawn:
    CAND A -1
    Stop
  }
}

Actor ZxWoken 20476
{
  Radius 8
  Height 16
  +NOINTERACTION
  +ROCKETTRAIL
  States
  {
  Spawn:
    CAND A -1
    Stop
  }
}

Actor ZxHushed 20477
{
  Radius 8
  Height 16
  +ROCKETTRAIL
  States
  {
  Spawn:
    CAND A -1
    Stop
  }
}

Actor ${SMOKE} replaces ${STOCK_SMOKE}
{
  +NOBLOCKMAP +NOGRAVITY +NOCLIP +NOTELEPORT
  States
  {
  Spawn:
    RSMK A ${SMOKE_LIFE}
    Stop
  }
}
`;

// [Kaori-Chani] Puked on the server: the three gunners wake, see a player and fire their volleys,
// and the woken spot's NOINTERACTION is cleared and the hushed one's set.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]),
      ...FLIPPED.flatMap((spot) => [...callFunc(ACSF.SetActorFlag,
        [spot.tid, STRINGS.indexOf(FLAG), spot.flip]), PCD.DROP]),
      PCD.TERMINATE] },
];

export function buildSmokeMap() {
  const m = new UdmfMap();
  m.room(0, 0, WALL_X, ROOM_Y, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 64], [832, 64], [1024, 64]]);
  for (const lane of LANES)
    m.thing({ x: GUNNER_X, y: lane.y, angle: 0, type: lane.ed, id: GUNNER_TID, dormant: true });
  for (const spot of SPOTS)
    m.thing({ x: spot.at[0], y: spot.at[1], angle: 0, type: spot.ed,
      ...(spot.tid ? { id: spot.tid } : {}) });
  return m;
}

export function buildSmokePk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildSmokeMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The lane whose line a row stands on, the gunner to the wall with the slack, else
// undefined.
export const laneOf = (r) => LANES.find((lane) => (Math.abs(r.y - lane.y) <= PATH_SLACK)
  && (r.x >= GUNNER_X - PATH_SLACK) && (r.x <= WALL_X + PATH_SLACK));

// [Kaori-Chani] The spot a row stands at, with the slack, else undefined.
export const spotOf = (r) => SPOTS.find((spot) => (Math.abs(r.x - spot.at[0]) <= PATH_SLACK)
  && (Math.abs(r.y - spot.at[1]) <= PATH_SLACK));

// [Kaori-Chani] Each lane's rockets' flights, by net id, from the server's reads: the first and
// last tic each was read a missile, which judge the volley, not the smoke.
export function flights(reads) {
  const byLane = Object.fromEntries(LANES.map((lane) => [lane.name, new Map()]));
  for (const { tic, rows } of reads) {
    for (const r of rows || []) {
      const lane = LANES.find((l) => l.rocket === r.c);
      if (!lane || !r.netid || !(r.fl & MF_MISSILE)) continue;
      const byId = byLane[lane.name];
      const f = byId.get(r.netid);
      if (f) f.last = Math.max(f.last, tic);
      else byId.set(r.netid, { first: tic, last: tic });
    }
  }
  return byLane;
}

// [Kaori-Chani] The tics a rocket's trail ticks, its moves to the wall and the one it hits on,
// from its spawn step, halved under the gunner's radius as P_CheckMissileSpawn does.
export function flightTics() {
  let step = SPEED;
  do step /= 2; while (step >= GUNNER_RADIUS);
  return Math.floor((WALL_X - ROCKET_RADIUS - (GUNNER_X + step)) / SPEED) + 1;
}

// [Kaori-Chani] The smoke a lane's volley makes at stock's cadence, from the map, as the server's
// reads skip tics under load; a cut rocket's trail is on for its first CUT_TICS tics alone.
export function expectedSmoke(lane) {
  const ticks = flightTics();
  return VOLLEY * Math.floor((lane.cut ? Math.min(ticks, lane.cut) : ticks) / PERIOD);
}

// [Kaori-Chani] Smoke that held a net id over a machine's reads: the most in one read, and how
// many came, an id counted again when it comes back after a read without it.
export function netIdSmoke(reads, pick) {
  let peak = 0, total = 0, prev = new Set();
  for (const { rows } of reads) {
    const now = new Set();
    for (const r of rows || []) if (r.c === SMOKE && r.netid && pick(r)) now.add(r.netid);
    for (const id of now) if (!prev.has(id)) total += 1;
    peak = Math.max(peak, now.size);
    prev = now;
  }
  return { peak, total };
}

// [Kaori-Chani] One machine's smoke: its own visible smoke by lane and at each spot but the quiet,
// and in the cut lane past the cut; any at the quiet actor; its own hidden or off every lane and
// spot; any stock smoke; and the mirrors, hidden or not.
export function smokeCounts(rows) {
  const counts = { shown: Object.fromEntries([...LANES.map((lane) => [lane.name, 0]),
    ...SPOTS.filter((spot) => spot.name !== "quiet").map((spot) => [spot.name, 0])]), quiet: 0,
    pastCut: 0, hidden: 0, off: 0, stock: 0, mirrors: 0, hiddenMirrors: 0 };
  for (const r of rows || []) {
    if (r.c === STOCK_SMOKE) counts.stock += 1;
    if (r.c !== SMOKE) continue;
    const hidden = (r.rf & RF_INVISIBLE) !== 0;
    const spot = spotOf(r);
    if (spot?.name === "quiet") counts.quiet += 1;
    if (r.mirror) {
      counts.mirrors += 1;
      if (hidden) counts.hiddenMirrors += 1;
      continue;
    }
    const lane = laneOf(r);
    const place = lane ? lane.name : (spot && (spot.name !== "quiet")) ? spot.name : null;
    if (hidden) counts.hidden += 1;
    else if (place) counts.shown[place] += 1;
    if (!lane && !spot) counts.off += 1;
    else if (lane?.cut && !hidden && (r.x > CUT_X + CUT_SLACK)) counts.pastCut += 1;
  }
  return counts;
}

// [Kaori-Chani] The server's faults: a lane whose volley it didn't fly whole, or smoke at the quiet
// actor.
export function serverFaults(byLane, counts) {
  const faults = LANES.filter((lane) => byLane[lane.name].size !== VOLLEY).map((lane) =>
    `it flew ${byLane[lane.name].size} ${lane.rocket}, not the volley's ${VOLLEY}`);
  if (counts.quiet) faults.push(`it shows ${counts.quiet} ${SMOKE} at the quiet actor`);
  return faults;
}

// [Kaori-Chani] A client's faults: a smoke mirror, stock smoke for the replacement, its own smoke
// hidden or off every lane and spot, smoke at the quiet actor, and in each judged place, its
// visible smoke outside the band about what the place makes, or smoke past the cut.
export function clientSmokeFaults(counts, expected, judged = judgedPlaces(true)) {
  const faults = [];
  if (counts.mirrors) faults.push(`it holds ${counts.mirrors} ${SMOKE} mirror(s), `
    + `${counts.hiddenMirrors} carrying the server's RF_INVISIBLE`);
  if (counts.stock) faults.push(`it shows ${counts.stock} ${STOCK_SMOKE}, not the replacement`);
  if (counts.hidden) faults.push(`${counts.hidden} of its own ${SMOKE} are hidden, at `
    + "cl_rockettrails 2");
  if (counts.off) faults.push(`${counts.off} of its own ${SMOKE} stand off every lane and spot`);
  if (counts.quiet) faults.push(`it shows ${counts.quiet} ${SMOKE} at the quiet actor, whose Tick `
    + "never reaches the smoke");
  for (const name of judged) {
    const shown = counts.shown[name], want = expected[name];
    if (Math.abs(shown - want) > want * COUNT_BAND)
      faults.push(`the ${name} ${name === "chimney" ? "spot" : "lane"} shows ${shown} of its own `
        + `${SMOKE}, not within ${COUNT_BAND * 100}% of ${want}`);
    if ((name === "cut") && counts.pastCut)
      faults.push(`the cut lane shows ${counts.pastCut} of its own ${SMOKE} past the cut, so it `
        + "kept the trail the server's effects byte dropped");
  }
  return faults;
}

// [Kaori-Chani] A client's faults at the flipped spots: the woken's own visible smoke under half
// what it makes from the wake, or the hushed's over twice what's left from before it.
export function flipFaults(shown) {
  const faults = [];
  if (shown.woken < WOKEN_SMOKE / 2)
    faults.push(`the woken spot shows ${shown.woken} of its own ${SMOKE}, under half the `
      + `${WOKEN_SMOKE} it makes from the wake, so the script's clear of ${FLAG} didn't reach it`);
  if (shown.hushed > HUSHED_SMOKE * 2)
    faults.push(`the hushed spot shows ${shown.hushed} of its own ${SMOKE}, over twice the `
      + `${HUSHED_SMOKE} left from before the wake, so the script's set of ${FLAG} didn't `
      + "reach it");
  return faults;
}

// [Kaori-Chani] The PASS line's flipped spots: each named client's visible smoke at each.
export const flipText = (named) => `the flipped spots against woken ${WOKEN_SMOKE}, hushed `
  + `${HUSHED_SMOKE}: ` + named.map(([name, { shown }]) =>
    `${name} woken ${shown.woken}, hushed ${shown.hushed}`).join("; ");

// [Kaori-Chani] The PASS line's margins: each named client's visible smoke by place, and its share
// off what the place makes.
export function marginsText(named, expected, judged = judgedPlaces(true)) {
  return named.map(([name, { shown }]) => `${name} ` + judged.map((place) => {
    const want = expected[place];
    const share = want > 0 ? ((shown[place] - want) / want) * 100 : 0;
    return `${place} ${shown[place]} (${share >= 0 ? "+" : ""}${share.toFixed(1)}%)`;
  }).join(", ")).join("; ");
}

// [Kaori-Chani] The saving, for the PASS and FAIL lines alike: the server's smoke that held a net
// id, and the smoke mirrors each client received.
export function savingText(server, named) {
  return `the server's ${SMOKE} with a net id: peak ${server.peak}, ${server.total} spawned; `
    + `${SMOKE} mirrors received: ${named.map(([name, n]) => `${name} ${n}`).join(", ")}`;
}

// [Kaori-Chani] One machine's world.actors on each of its own tics, from the first read for `tics`;
// a client's mirrors are listed without `all`.
async function readEachTic(c, tics) {
  const reads = [];
  let first = null, last = null;
  for (;;) {
    const reply = await c.rpc("world.actors", { limit: 100000 });
    const t = reply?.tic;
    if (typeof t === "number" && t !== last) {
      if (first === null) first = t;
      last = t;
      reads.push({ tic: t, rows: reply.actors || [] });
      if (t - first >= tics) return reads;
    }
    await cap.sleep(5);
  }
}

// [Kaori-Chani] The places a config judges, the chimney with the lanes: legacy never sends an
// effects change, its flag command having no set for the byte, so the cut lane is the snapshot's.
export const judgedPlaces = (snap) => [...LANES.filter((lane) => snap || !lane.cut)
  .map((lane) => lane.name), "chimney"];

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  const faults = [];
  const snap = Number(config?.serverCvars?.fua_snap ?? 0) !== 0;
  const judged = judgedPlaces(snap);
  const reading = Promise.all([set.server, ...set.clients]
    .map((m) => readEachTic(m.c, WAIT_TICS + READ_TICS)));
  await cap.waitTics(sc, WAIT_TICS);
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  const [serverReads, ...clientReads] = await reading;
  const byLane = flights(serverReads);
  const expected = Object.fromEntries([...LANES.map((lane) => [lane.name, expectedSmoke(lane)]),
    ["chimney", CHIMNEY_SMOKE]]);
  // [Kaori-Chani] The clients first, as a volley's first puffs end about a second after the read.
  const counts = new Map();
  for (const m of set.clients) counts.set(m, smokeCounts(await actorRows(m.c, { all: true })));
  const serverCounts = smokeCounts(await actorRows(sc, { all: true }));
  faults.push(...serverFaults(byLane, serverCounts).map((f) => `${who(set.server)}: ${f}`));
  for (const m of set.clients)
    faults.push(...[...clientSmokeFaults(counts.get(m), expected, judged),
      ...flipFaults(counts.get(m).shown)].map((f) => `${who(m)}: ${f}`));
  const named = set.clients.map((m) => [who(m), counts.get(m)]);
  const unjudged = LANES.filter((lane) => !judged.includes(lane.name)).map((lane) =>
    `; the ${lane.name} lane unjudged here, the flights' ${expected[lane.name]}: `
    + named.map(([name, c]) => `${name} ${c.shown[lane.name]}, ${c.pastCut} past the cut`)
      .join(", ")).join("");
  const saving = savingText(netIdSmoke(serverReads, (r) => !r.mirror),
    set.clients.map((m, i) => [who(m), netIdSmoke(clientReads[i], (r) => r.mirror).total]));
  const r = result(label, faults, `no smoke mirror reached a client, none smoked at the quiet `
    + `actor, and each shows its own ${SMOKE}; against `
    + `${judged.map((name) => `${name} ${expected[name]}`).join(", ")}: `
    + marginsText(named, expected, judged) + unjudged + `; ${flipText(named)}`);
  return { ...r, line: `${r.line}; ${saving}` };
}

// [Kaori-Chani] Legacy as the control, where each client's own copies smoke, then level 3.
export const CLIENT_CVARS = { cl_rockettrails: 2 };
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS,
    clientCvars: CLIENT_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, clientCvars: CLIENT_CVARS },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netsmoketrail", wad: buildSmokePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
