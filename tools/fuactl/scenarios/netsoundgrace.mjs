// [Kaori-Chani] fua_snap_sound_entergrace's A/B: a gunner keeps four missiles flying into a wall,
// each dying at its own age, and each config reports how the server sent their launch and death
// sounds (positional or by id) and how each client played them, at 18, 2 and 0 frames of grace.
//
// usage:  node scenarios/netsoundgrace.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const GUNNER = "ZxGraceGunner", GUNNER_ED = 20490, GUNNER_TID = 23;
export const GUNNER_SPOT = [64, 256], WALL_X = 1200;
// [Kaori-Chani] Each missile's speed, so that it reaches the wall about this many tics old.
export const SHOTS = [
  { cls: "ZxGraceAge4", speed: 280, age: 4 },
  { cls: "ZxGraceAge10", speed: 113, age: 10 },
  { cls: "ZxGraceAge20", speed: 56, age: 20 },
  { cls: "ZxGraceAge40", speed: 28, age: 40 },
];
// [Kaori-Chani] The tics between volleys, the counted window, and the most a report is waited for.
export const VOLLEY_TICS = 8, WINDOW_TICS = 350;
const MORE = 350;
// [Kaori-Chani] The values compared, each on the server alone, since only the server reads it.
export const GRACES = [18, 2, 0];

const shotDef = ({ cls, speed }) => `
Actor ${cls} : ZxGraceShot
{
  Speed ${speed}
}
`;

// [Kaori-Chani] A volley every VOLLEY_TICS, each missile with the imp's launch and death sounds.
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
${SHOTS.map((s, i) => `    TROO F ${i === SHOTS.length - 1 ? VOLLEY_TICS : 0} `
    + `A_SpawnProjectile("${s.cls}", 32, 0, 0, CMF_AIMDIRECTION)`).join("\n")}
    Loop
  }
}

Actor ZxGraceShot
{
  Projectile
  Radius 4
  Height 8
  Damage 0
  SeeSound "imp/attack"
  DeathSound "imp/shotx"
  States
  {
  Spawn:
    BAL1 A 1
    Loop
  Death:
    BAL1 C 6
    Stop
  }
}
${SHOTS.map(shotDef).join("")}`;

// [Kaori-Chani] Puked on the server: the gunner wakes, sees a player and starts its volleys.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...callSpecial(SPECIAL.Thing_Activate, [GUNNER_TID]), PCD.TERMINATE] },
];

// [Kaori-Chani] One room, the gunner at its west end facing the east wall, the starts off its line
// and near enough to hear both ends of each flight.
export function buildGraceMap() {
  const m = new UdmfMap();
  m.room(0, 0, WALL_X, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 400, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[600, 64], [800, 64], [1000, 64]]);
  m.thing({ x: GUNNER_SPOT[0], y: GUNNER_SPOT[1], angle: 0, type: GUNNER_ED, id: GUNNER_TID,
    dormant: true });
  return m;
}

export function buildGracePk3() {
  const behavior = acsScripts(SCRIPTS, []);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildGraceMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

const sum = (log, re) => {
  let found = false;
  const n = [];
  for (const m of String(log).matchAll(re)) {
    found = true;
    m.slice(1).forEach((v, i) => { n[i] = (n[i] || 0) + Number(v); });
  }
  return found ? n : null;
};

// [Kaori-Chani] The server's sound lines over a window, summed: sent, positional and culled, and
// sent by id or by name; null where it printed no sound line.
export function serverSounds(log) {
  const ev = sum(log, new RegExp(String.raw`\[snap\] sound events: (\d+) sent \((\d+) positional, `
    + String.raw`\d+ from routed cosmetics\), (\d+) culled`, "g"));
  if (!ev) return null;
  const ids = sum(log, /\[snap\] sound ids: (\d+) by id, (\d+) by name/g) || [0, 0];
  return { sent: ev[0], positional: ev[1], culled: ev[2], byId: ids[0], byName: ids[1] };
}

// [Kaori-Chani] A client's sound lines over a window, summed: where its point sounds played, and
// the sounds it played by id or dropped; null where it printed neither line.
export function clientSounds(log) {
  const pt = sum(log, new RegExp(String.raw`\[snap\] point sounds: (\d+) on the mirror at once, `
    + String.raw`(\d+) re-attached \(\+(\d+) late\), (\d+) refused at the start, `
    + String.raw`(\d+) ended at the point, (\d+) not tracked \(list full\), `
    + String.raw`(\d+) mirror channel busy`, "g"));
  const ids = sum(log, /\[snap\] sound ids: table [^|]*\| (\d+) played by id, (\d+) DROPPED/g);
  if (!pt && !ids) return null;
  const [onMirror, attached, late, refused, ended, untracked, busy] = pt || [0, 0, 0, 0, 0, 0, 0];
  const [byId, dropped] = ids || [0, 0];
  return { onMirror, attached, late, refused, ended, untracked, busy, byId, dropped };
}

// [Kaori-Chani] A window's faults: a machine that reported no sounds, a server that sent none, or
// a client that dropped one; the figures themselves are the A/B's, judged by the reader.
export function graceFaults(server, clients) {
  const faults = [];
  if (!server) faults.push("the server printed no sound events line");
  else if (!(server.sent > 0)) faults.push("the server sent no sounds in the window");
  for (const [name, c] of clients) {
    if (!c) faults.push(`${name} printed no point sounds or sound ids line`);
    else if (c.dropped) faults.push(`${name} DROPPED ${c.dropped} sound(s) sent by id`);
  }
  return faults;
}

// [Kaori-Chani] The PASS line's figures, the server's then each client's.
export function graceText(server, clients) {
  const s = `server sent ${server.sent} (${server.positional} positional, ${server.byId} by id, `
    + `${server.byName} by name), ${server.culled} culled`;
  const c = clients.map(([name, x]) => `${name}: points ${x.onMirror} on the mirror, `
    + `${x.attached} re-attached (+${x.late} late), ${x.ended} ended at the point, `
    + `${x.refused} refused, ${x.untracked} untracked, ${x.busy} busy; ${x.byId} played by id`);
  return [s, ...c].join(" | ");
}

// [Kaori-Chani] A report on every machine, waited for, so the counts before it are cleared.
async function reportNow(set, machines, command) {
  const from = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  for (const m of machines) await cap.exec(m.c, command, { quietMs: 120 });
  const unreported = () => machines.some((m) =>
    !/\[snap\] /.test(readEngineLog(m.inst).slice(from.get(m))));
  for (let t = 0; t < MORE && unreported(); t += 5) await cap.waitTics(set.server.c, 5);
  await cap.waitTics(set.server.c, 35);
}

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const machines = [set.server, ...set.clients];
  await reportNow(set, machines, "fua_snap_stats 1");
  for (const m of machines) await cap.exec(m.c, "fua_snap_stats 60", { quietMs: 120 });
  const before = new Map(machines.map((m) => [m, readEngineLog(m.inst).length]));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, WINDOW_TICS);
  await reportNow(set, machines, "fua_snap_stats 1");
  const slice = (m) => readEngineLog(m.inst).slice(before.get(m));
  const server = serverSounds(slice(set.server));
  const clients = set.clients.map((m) => [who(m), clientSounds(slice(m))]);
  for (const m of machines) await cap.exec(m.c, "fua_snap_stats 0", { quietMs: 120 });
  const faults = graceFaults(server, clients);
  const grace = config?.serverCvars?.fua_snap_sound_entergrace;
  return result(label, faults,
    faults.length ? "" : `entergrace ${grace}: ${graceText(server, clients)}`);
}

// [Kaori-Chani] Level 3 at each grace, on the LAN and at 100 ms, where belief's own round trip is
// longer than 2 frames.
export const CONFIGS = ["lan", "ping100"].flatMap((net) => GRACES.map((g) => ({
  name: `grace${g}-${net}`, players: 1, observers: 1,
  ...(net === "ping100" ? { lag: "100,100" } : {}),
  serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_snap_sound_entergrace: g },
})));

runScenarioIfMain(import.meta.url, () => ({ name: "netsoundgrace", wad: buildGracePk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
