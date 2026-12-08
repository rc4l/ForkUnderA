// [Kaori-Chani] A rocket that hits a post a few tics after it leaves its gunner, whose Death aims a
// client-side shot at its target, the gunner, with the clients at 200 ms: exit 0 when each client
// shows one shot a death, each aimed at the gunner, where a hit inside the enter's re-send window
// lost the mirror its target.
//
// usage:  node scenarios/netdeathtarget.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

export const GUNNER = "ZxAimGunner", GUNNER_ED = 20478, GUNNER_TID = 26;
export const ROCKET = "ZxAimRocket", POST = "ZxAimPost", POST_ED = 20479, SHOT = "ZxAimShot";
export const ROCKET_RADIUS = 6, POST_RADIUS = 10, SPEED = 10;
// [Kaori-Chani] The rocket leaves SIDE units to the gunner's right and flies east to the post, so
// from where it dies the gunner stands 45 degrees off the line back along its flight.
export const GUNNER_SPOT = [128, 256], SIDE = 48, POST_SPOT = [192, 208];
// [Kaori-Chani] The rockets the gunner fires, and the tics between them.
export const VOLLEY = 4, GAP_TICS = 35;
// [Kaori-Chani] How long a death stands, past the read, and the sprite it stands in.
export const DEATH_TICS = 350, DEATH_SPRITE = "MISLB";
// [Kaori-Chani] The server's tics from the wake to the read: the volley and a margin.
export const READ_TICS = (VOLLEY - 1) * GAP_TICS + 35;
// [Kaori-Chani] How far a shot's angle may stand off the bearing to the gunner, which a shot aimed
// back along the flight misses by 45.
export const AIM_TOLERANCE = 10;
// [Kaori-Chani] A round trip of about 14 tics, so each hit comes while the enter is still re-sent.
export const LAG = "200,200";

const fire = `    TROO F 1 A_SpawnProjectile("${ROCKET}", 32, ${SIDE}, 0, CMF_AIMDIRECTION)\n`
  + `    TROO A ${GAP_TICS - 1}\n`;

// [Kaori-Chani] The rocket does no damage, so the post stands for the whole volley, and its shot
// stands where it was spawned, turned to whatever it was aimed at.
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
    MISL B ${DEATH_TICS} A_SpawnProjectile("${SHOT}", 0, 0, 0, 0)
    Stop
  }
}

Actor ${POST} ${POST_ED}
{
  Radius ${POST_RADIUS}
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

Actor ${SHOT}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  +MISSILE
  +NOCLIP
  Speed 0
  States
  {
  Spawn:
    TNT1 A 3000
    Stop
  }
}
`;

// [Kaori-Chani] Puked on the server: the gunner wakes, sees a player and fires its volley.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] },
];

export function buildTargetMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 576, angle: 90, type: 1 });
  addPlayerStarts(m, [[448, 576], [640, 576], [832, 576]]);
  m.thing({ x: GUNNER_SPOT[0], y: GUNNER_SPOT[1], angle: 0, type: GUNNER_ED, id: GUNNER_TID,
    dormant: true });
  m.thing({ x: POST_SPOT[0], y: POST_SPOT[1], angle: 0, type: POST_ED });
  return m;
}

export function buildTargetPk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildTargetMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] How far a shot's angle stands off the bearing from it to the gunner, in degrees.
export function aimOff(r) {
  const bearing = Math.atan2(GUNNER_SPOT[1] - r.y, GUNNER_SPOT[0] - r.x) * (180 / Math.PI);
  return Math.abs((((r.angle - bearing) % 360) + 540) % 360 - 180);
}

// [Kaori-Chani] One machine's rockets standing in their death, its shots aimed at the gunner, and
// the furthest off of those aimed elsewhere, null for none.
export function aimCounts(rows) {
  let deaths = 0, aimed = 0, off = 0, worst = null;
  for (const r of rows || []) {
    if ((r.c === ROCKET) && (r.sprite === DEATH_SPRITE)) deaths += 1;
    if (r.c !== SHOT) continue;
    const d = aimOff(r);
    if (d <= AIM_TOLERANCE) aimed += 1;
    else {
      off += 1;
      worst = (worst === null) ? d : Math.max(worst, d);
    }
  }
  return { deaths, aimed, off, worst };
}

// [Kaori-Chani] The server's faults: a volley that didn't all die at the post, or a shot, which
// only a client makes.
export function serverFaults({ deaths, aimed, off }) {
  const faults = [];
  if (deaths !== VOLLEY)
    faults.push(`it holds ${deaths} dead ${ROCKET}, not the volley's ${VOLLEY}`);
  if (aimed + off) faults.push(`it made ${aimed + off} ${SHOT}, which only a client makes`);
  return faults;
}

// [Kaori-Chani] A client's faults: aimed shots other than one a server death, or any shot aimed
// elsewhere, as one aimed back along its flight for a target lost.
export function clientFaults({ aimed, off, worst }, deaths) {
  const faults = [];
  if (aimed !== deaths)
    faults.push(`it shows ${aimed} ${SHOT} aimed at the gunner, not one for each of the server's `
      + `${deaths} deaths`);
  if (off)
    faults.push(`${off} ${SHOT} aim elsewhere, up to ${worst.toFixed(1)} degrees off the gunner`);
  return faults;
}

// [Kaori-Chani] The counts for the PASS and FAIL lines alike: the server's deaths, and each named
// client's shots aimed at the gunner and elsewhere.
export function countsText(deaths, named) {
  return `the server's deaths: ${deaths}; ${SHOT} aimed at the gunner/elsewhere: `
    + named.map(([name, { aimed, off }]) => `${name} ${aimed}/${off}`).join(", ");
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, READ_TICS);
  const server = aimCounts(await actorRows(sc, { all: true }));
  const faults = serverFaults(server).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const counts = aimCounts(await actorRows(m.c, { all: true }));
    faults.push(...clientFaults(counts, server.deaths).map((f) => `${who(m)}: ${f}`));
    named.push([who(m), counts]);
  }
  const r = result(label, faults, `each client shows one ${SHOT} a death, aimed at the gunner`);
  return { ...r, line: `${r.line}; ${countsText(server.deaths, named)}` };
}

// [Kaori-Chani] Legacy as the control, where each client's own copy keeps its target, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, lag: LAG, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, lag: LAG,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdeathtarget", wad: buildTargetPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
