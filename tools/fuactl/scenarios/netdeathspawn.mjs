// [Kaori-Chani] Three lanes of rockets whose Death starts with zero-tic states that each spawn a
// client-side marker, then a visible state that spawns another: exit 0 when each client's markers
// match the server's deaths, in the lane that hits a wall, the one that hits an actor, and the one
// whose rocket spawns into a post and dies on its first tic, its Death arriving with its enter.
//
// usage:  node scenarios/netdeathspawn.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const GUNNER = "ZxDeathGunner", GUNNER_ED = 20476, GUNNER_TID = 25;
export const ROCKET = "ZxDeathRocket", POST = "ZxDeathPost", POST_ED = 20477;
export const HEAD = "ZxDeathHead", TAIL = "ZxDeathTail";
// [Kaori-Chani] The zero-tic states heading the rocket's Death, each spawning one head marker.
export const HEADS = 2;
// [Kaori-Chani] Each lane's gunner fires east along its line, one into the east wall, one into a
// post, and one into a post at its muzzle; the starts stand between the lanes.
export const GUNNER_X = 128, ROOM = [1536, 1024], LANE_BAND = 64;
// [Kaori-Chani] The muzzle post's centre past the gunner's, close enough that the rocket's spawn
// check, half its speed ahead, finds it inside the post.
export const MUZZLE_GAP = 22;
export const LANES = [{ name: "wall", y: 256 }, { name: "actor", y: 768, post: 1024 },
  { name: "spawnhit", y: 128, post: GUNNER_X + MUZZLE_GAP }];
// [Kaori-Chani] The rockets each gunner fires, and the tics between them.
export const VOLLEY = 4, GAP_TICS = 35;
// [Kaori-Chani] How long a death stands, past the read, and the sprite it stands in.
export const DEATH_TICS = 350, DEATH_SPRITE = "MISLB";
// [Kaori-Chani] The server's tics from the wake to the read: the volley, the wall lane's flight of
// about 70 tics, and a margin.
export const READ_TICS = (VOLLEY - 1) * GAP_TICS + 70 + 35;

const fire = `    TROO F 1 A_SpawnProjectile("${ROCKET}", 32, 0, 0, CMF_AIMDIRECTION)\n`
  + `    TROO A ${GAP_TICS - 1}\n`;
const marker = (cls) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, `
  + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
const lasting = (name) => `Actor ${name}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n`
  + "  Spawn:\n    TNT1 A 3000\n    Stop\n  }\n}\n";

// [Kaori-Chani] The rocket flies one looping state, as stock's Rocket does, and does no damage, so
// the post stands for the whole volley.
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
${fire.repeat(VOLLEY)}    TROO A -1
    Stop
  }
}

Actor ${ROCKET}
{
  Projectile
  Radius 6
  Height 8
  Speed 20
  Damage 0
  States
  {
  Spawn:
    MISL A 1
    Loop
  Death:
${`    TNT1 A 0 ${marker(HEAD)}\n`.repeat(HEADS)}    MISL B ${DEATH_TICS} ${marker(TAIL)}
    Stop
  }
}

Actor ${POST} ${POST_ED}
{
  Radius 10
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

${lasting(HEAD)}
${lasting(TAIL)}`;

// [Kaori-Chani] Puked on the server: the gunners wake, see a player and fire their volleys.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] },
];

export function buildDeathMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 512, angle: 90, type: 1 });
  addPlayerStarts(m, [[640, 512], [832, 512], [1280, 512]]);
  for (const lane of LANES)
    m.thing({ x: GUNNER_X, y: lane.y, angle: 0, type: GUNNER_ED, id: GUNNER_TID, dormant: true });
  for (const lane of LANES.filter((l) => l.post))
    m.thing({ x: lane.post, y: lane.y, angle: 0, type: POST_ED });
  return m;
}

export function buildDeathPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDeathMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] The lane a row stands in, by its y, or null off both.
export const laneOf = (r) => LANES.find((lane) => Math.abs(r.y - lane.y) < LANE_BAND) || null;

// [Kaori-Chani] One machine's rockets standing in their visible death and its markers, by lane, and
// its markers off both lanes.
export function deathCounts(rows) {
  const lanes = Object.fromEntries(LANES.map((lane) => [lane.name,
    { deaths: 0, head: 0, tail: 0 }]));
  let off = 0;
  for (const r of rows || []) {
    const kind = ((r.c === ROCKET) && (r.sprite === DEATH_SPRITE)) ? "deaths"
      : (r.c === HEAD) ? "head" : (r.c === TAIL) ? "tail" : null;
    if (!kind) continue;
    const lane = laneOf(r);
    if (lane) lanes[lane.name][kind] += 1;
    else if (kind !== "deaths") off += 1;
  }
  return { lanes, off };
}

// [Kaori-Chani] The server's faults: a lane whose volley didn't all die there, or a marker, which
// only a client makes.
export function serverFaults({ lanes, off }) {
  const faults = LANES.filter((lane) => lanes[lane.name].deaths !== VOLLEY).map((lane) =>
    `the ${lane.name} lane holds ${lanes[lane.name].deaths} dead ${ROCKET}, not the volley's `
    + `${VOLLEY}`);
  const made = off + LANES.reduce((n, lane) => n + lanes[lane.name].head + lanes[lane.name].tail,
    0);
  if (made) faults.push(`it made ${made} markers, which only a client makes`);
  return faults;
}

// [Kaori-Chani] A client's faults: in each lane, head or tail markers other than the server's
// deaths there spawn, and any marker off both lanes.
export function clientFaults({ lanes, off }, deaths) {
  const faults = [];
  for (const lane of LANES) {
    const n = deaths[lane.name], { head, tail } = lanes[lane.name];
    if (head !== HEADS * n)
      faults.push(`the ${lane.name} lane shows ${head} ${HEAD}, not the ${HEADS * n} the zero-tic `
        + `states of its ${n} deaths spawn`);
    if (tail !== n)
      faults.push(`the ${lane.name} lane shows ${tail} ${TAIL}, not the ${n} the visible states `
        + `of its ${n} deaths spawn`);
  }
  if (off) faults.push(`${off} markers stand off both lanes`);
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
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const server = deathCounts(await actorRows(sc, { all: true }));
  const deaths = Object.fromEntries(LANES.map((lane) => [lane.name,
    server.lanes[lane.name].deaths]));
  const faults = serverFaults(server).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const counts = deathCounts(await actorRows(m.c, { all: true }));
    faults.push(...clientFaults(counts, deaths).map((f) => `${who(m)}: ${f}`));
    named.push([who(m), counts]);
  }
  const r = result(label, faults, `each client's markers match the server's deaths, ${HEADS} `
    + `${HEAD} and one ${TAIL} a death`);
  return { ...r, line: `${r.line}; ${countsText(deaths, named)}` };
}

// [Kaori-Chani] Legacy as the control, where each client's own copy runs the whole chain, then
// level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdeathspawn", wad: buildDeathPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
