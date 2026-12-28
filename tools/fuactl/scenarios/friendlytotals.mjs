// [Doruk-Aksoy] The map's monster total with friendly things placed on it: exit 0 when only the hostile monster is counted, each thing alone and all together, after a reset and a respawn,
// offline and on a server with a client and a late joiner, where a placed friendly of a +FRIENDLY class was taken off a total it was never in.
//
// usage:  node scenarios/friendlytotals.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { addPlayerStarts, actorRows, arriveOn, onSnapshots, result, who } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const HOSTILE = 20610, GUARD = 20611, SOUL = 20612, SPAWNER = 20613;
// [Doruk-Aksoy] How long a dead guard lies before it may respawn, and the wait that covers it and the engine's roll every 32 tics.
export const RESPAWN_TICS = 175, RESPAWNED_TICS = RESPAWN_TICS + 100;

// [Doruk-Aksoy] Still monsters: an ordinary one, a +FRIENDLY one that always respawns, one compat_nocountlost leaves out, and a spawner of the friendly one.
const still = (name, number, lines) => `actor ${name} ${number}
{
  Monster
  Radius 20
  Height 56
  ${lines.join("\n  ")}
  States
  {
  Spawn:
    POSS A -1
    Stop
  Death:
    POSS L 1 A_NoBlocking
    POSS L -1
    Stop
  }
}
`;
export const DECORATE = [
  still("ZxTotalHostile", HOSTILE, []),
  still("ZxTotalGuard", GUARD, ["+FRIENDLY", "+ALWAYSRESPAWN", `MinRespawnTics ${RESPAWN_TICS}`, "RespawnDice 255"]),
  still("ZxTotalSoul", SOUL, ["+COMPATSOULCOUNT"]),
  `actor ZxTotalSpawner : RandomSpawner ${SPAWNER}\n{\n  DropItem "ZxTotalGuard"\n}\n`,
].join("");

// [Doruk-Aksoy] Each placed thing and what it adds to the total.
export const ROWS = [
  { what: "an ordinary monster", type: HOSTILE, adds: 1 },
  { what: "an ordinary monster placed friendly", type: HOSTILE, keys: { friend: true }, adds: 0 },
  { what: "a +FRIENDLY monster", type: GUARD, adds: 0 },
  { what: "a +FRIENDLY monster placed friendly", type: GUARD, keys: { friend: true }, adds: 0 },
  { what: "a friendly spawner of a +FRIENDLY monster", type: SPAWNER, keys: { friend: true }, adds: 0 },
  { what: "an ordinary monster placed friendly and nocount", type: HOSTILE, keys: { friend: true, nocount: true }, adds: 0 },
  { what: "a monster compat_nocountlost leaves out, placed friendly", type: SOUL, keys: { friend: true }, adds: 0 },
];
export const TOTAL = ROWS.reduce((n, r) => n + r.adds, 0);
export const GUARDS = ROWS.filter((r) => r.type === GUARD || r.type === SPAWNER).length;
export const ALL_MAP = "MAP01";
export const rowMap = (i) => `MAP${String(i + 2).padStart(2, "0")}`;

function buildMap(rows) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[192, 64], [320, 64], [448, 64]]);
  rows.forEach((r, i) => m.thing({ x: 96 + i * 128, y: 384, angle: 270, type: r.type, ...(r.keys || {}) }));
  return m;
}

// [Doruk-Aksoy] MAP01 with every row, then a map of each row alone, so one thing's error cannot hide another's.
export function buildFriendlyTotalsPk3() {
  const maps = [[ALL_MAP, ROWS], ...ROWS.map((r, i) => [rowMap(i), [r]])];
  return pk3([...maps.map(([map, rows]) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(rows))) })),
    { name: "mapinfo.txt", data: maps.map(([map]) => `map ${map} "Friendly totals ${map}"\n{\n}\n`).join("") },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Doruk-Aksoy] Each machine whose total is not `want` at one moment.
export function totalFaults(when, totals, want = TOTAL) {
  return totals.filter((t) => t.total !== want).map((t) => `${when}: ${who(t)} counts ${t.total}, not ${want}`);
}

// [Doruk-Aksoy] The fault when the guards alive are not the number a step left, without which its total proves nothing.
export function guardFaults(when, rows, want) {
  const alive = rows.filter((r) => r.c === "ZxTotalGuard" && r.health > 0).length;
  return alive === want ? [] : [`${when}: ${alive} guards alive, not ${want}`];
}

const totalOf = async (c) => (await c.rpc("sim.tic", {}))?.totalmonsters;
const readTotals = (machines) => Promise.all(machines.map(async (m) => ({ role: m.role, total: await totalOf(m.c) })));

// [Doruk-Aksoy] The guards killed on `cheater`, then read on `sc` as dead before anything else happens.
async function killGuards(sc, cheater, when) {
  await cap.exec(cheater, "kill ZxTotalGuard", { quietMs: 60 });
  await cap.waitTics(sc, 10);
  return guardFaults(when, await actorRows(sc), 0);
}

// [Doruk-Aksoy] The guards killed and left to respawn, the total read on every machine after.
async function judgeRespawn(machines, cheater) {
  const sc = machines[0].c;
  const faults = await killGuards(sc, cheater, "killed to respawn");
  await cap.waitTics(sc, RESPAWNED_TICS);
  return [...faults, ...guardFaults("after the respawn", await actorRows(sc), GUARDS), ...totalFaults("after the respawn", await readTotals(machines))];
}

export async function judgeLaunch(c, inst, label) {
  const machines = [{ role: "server", c }];
  await cap.waitTics(c, 10);
  const faults = [...guardFaults("at the start", await actorRows(c), GUARDS), ...totalFaults("at the start", await readTotals(machines)), ...await judgeRespawn(machines, c)];
  for (const [i, r] of ROWS.entries()) {
    await cap.exec(c, `map ${rowMap(i)}`);
    if (!(await arriveOn(machines[0], rowMap(i)))) { faults.push(`never arrived on ${rowMap(i)}`); continue; }
    await cap.waitTics(c, 10);
    const total = await totalOf(c);
    if (total !== r.adds) faults.push(`${r.what} alone adds ${total}, not ${r.adds}`);
  }
  return result(label, faults, `the total stayed ${TOTAL} through a respawn, and each of ${ROWS.length} things alone added its own`);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, player = set.clients[0].c;
  const machines = () => [set.server, ...set.clients];
  await cap.waitTics(sc, 70);
  const faults = [...guardFaults("after joining", await actorRows(sc), GUARDS), ...totalFaults("after joining", await readTotals(machines()))];
  faults.push(...await killGuards(sc, player, "killed before the reset"));
  await cap.exec(sc, "resetmap");
  await cap.waitTics(sc, 70);
  faults.push(...guardFaults("after the reset", await actorRows(sc), GUARDS), ...totalFaults("after the reset", await readTotals(machines())));
  faults.push(...await judgeRespawn(machines(), player));
  await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, 70);
  faults.push(...totalFaults("after a late join", await readTotals(machines())));
  return result(label, faults, `every machine counted ${TOTAL} through a reset, a respawn and a late join`);
}

const COMPAT = { compat_nocountlost: 1 };
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0, ...COMPAT } }];
// [Doruk-Aksoy] Survival, which map resets need, with a countdown that outlasts the run, so only resetmap resets the map.
export const CONFIGS = onSnapshots([{ name: "snap3", players: 1, serverCvars: { survival: 1, sv_survivalcountdowntime: 600, ...COMPAT } }]);

runScenarioIfMain(import.meta.url, () => ({ name: "friendlytotals", wad: buildFriendlyTotalsPk3(), maps: [ALL_MAP], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
