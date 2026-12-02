// [Doruk-Aksoy] MBF21 boss flags the UZDoom way: exit 0 when, on a map whose MAPINFO has only e1m8special, a DECORATE monster flagged +E1M8BOSS
// (MAP01) and a stock Baron, which carries the flag now (MAP02), each lower the tag 666 floor by dying, offline and on a server and its clients.
//
// usage:  node scenarios/mbfbossdeath.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const RAISED = 64;
// [Doruk-Aksoy] The room is sector 0 and the tagged block sector 1, as UdmfMap numbers them.
export const BLOCK_SECTOR = 1;
// [Doruk-Aksoy] Each map's boss: MAP01 a DECORATE monster with the flag, MAP02 the stock Baron (DoomEdNum 3003).
export const MAPS = { MAP01: { boss: 20399, what: "a +E1M8BOSS monster" }, MAP02: { boss: 3003, what: "the stock Baron" } };

export const DECORATE = [
  "actor ZxE1Boss 20399", "{", "\tHealth 10", "\tRadius 20", "\tHeight 56", "\tMonster", "\t+E1M8BOSS", "\tStates", "\t{", "\tSpawn:", "\t\tPOSS A -1", "\t\tStop",
  "\tDeath:", "\t\tPOSS H 5", "\t\tPOSS L -1 A_BossDeath", "\t\tStop", "\t}", "}", ""].join("\n");

// [Doruk-Aksoy] Only the e1m8special key, which the MBF21 flag answers; before, such a map never got past A_BossDeath's level check.
export const MAPINFO = Object.keys(MAPS).map((name) => `map ${name} "${name}"\n{\n  e1m8special\n  specialaction_lowerfloor\n}\n`).join("\n");

export function buildBossMap(name) {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(768, 768, 960, 960, { heightfloor: RAISED, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192, id: 666 },
    room, () => ({ texturebottom: "STARTAN2" }));
  m.thing({ x: 128, y: 128, angle: 45, type: 1 });
  addPlayerStarts(m, [[256, 128], [128, 256]]);
  m.thing({ x: 512, y: 512, angle: 0, type: MAPS[name].boss });
  return m;
}

export function buildBossPk3() {
  return pk3([
    ...Object.keys(MAPS).map((name) => ({ name: `maps/${name}.wad`, data: wad(mapLumps(name, buildBossMap(name))) })),
    { name: "decorate.txt", data: DECORATE },
    { name: "mapinfo.txt", data: MAPINFO },
  ]);
}

// [Doruk-Aksoy] The tagged block's floor on one instance, or null when it cannot be read.
async function blockFloor(c) {
  const rows = (await c.rpc("world.sectorstate", { first: BLOCK_SECTOR, count: 1 }).catch(() => null))?.sectors;
  return rows && rows[0] ? rows[0].floor : null;
}

// [Doruk-Aksoy] Where the floor is not where the boss's death should have put it.
export function judgeFloor(floor, who, what) {
  if (floor === null) return [`${who}: the tagged floor could not be read`];
  return floor < RAISED - 0.5 ? [] : [`${who}: the tag 666 floor stayed at ${floor} after ${what} died`];
}

// [Doruk-Aksoy] Kills the boss on the instance that runs the game, and waits out its death frames and the floor's 64-unit descent.
async function killBoss(c, deps) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  await waitTics(c, 10);
  await exec(c, "kill monsters");
  await waitTics(c, 120);
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { floor = blockFloor } = deps;
  const map = MAPS[/MAP\d\d/.exec(label)[0]];
  await killBoss(c, deps);
  const faults = judgeFloor(await floor(c), "the game", map.what);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: ${map.what} lowered the floor by e1m8special`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { floor = blockFloor } = deps;
  const map = MAPS[deps.map || /MAP\d\d/.exec(label)[0]];
  await killBoss(set.server.c, deps);
  const faults = judgeFloor(await floor(set.server.c), "the server", map.what);
  for (const m of set.clients) faults.push(...judgeFloor(await floor(m.c), who(m), map.what));
  return result(label, faults, `${map.what} lowered the floor by e1m8special on the server and every client`);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfbossdeath", wad: buildBossPk3(), maps: Object.keys(MAPS), sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
