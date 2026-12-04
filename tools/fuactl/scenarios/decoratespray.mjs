// [Doruk-Aksoy] A_SprayDecal (features/decorate-uzdoom): three sprayers a script spawns 100 units from a wall, one level, one pitched down and one out
// [Doruk-Aksoy] of reach; exit 0 when the game marks the wall twice offline, and in a netgame each client does while the server holds none.
// [Doruk-Aksoy] Where the marks land is uzdoom/spraydecalparity.mjs's, against UZDoom's pictures.
//
// usage:  node scenarios/decoratespray.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { parseDecalReport } from "./decalrules.mjs";
import { SPRAYERS, SPRAYER_Y, WALL_Y, sprayerDecorate } from "../uzdoom/spraydecalparity.mjs";

export const SPAWN_SCRIPT = 1, MARKS = SPRAYERS.filter((s) => s.marks).length;
// [Doruk-Aksoy] The map spot each sprayer is spawned at, by tid.
const spotTid = (i) => i + 1;

export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, WALL_Y, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  SPRAYERS.forEach((s, i) => m.thing({ x: s.x, y: SPRAYER_Y, angle: 90, type: 9001, id: spotTid(i) }));
  return m;
}

// [Doruk-Aksoy] Script 1 spawns each sprayer at its spot facing north (byte angle 64), so a client already joined runs its spray itself.
export function behavior() {
  const strings = SPRAYERS.map((s) => s.cls);
  const code = SPRAYERS.flatMap((s, i) => [...callFunc(ACSF.SpawnSpotForced, [i, spotTid(i), 0, 64]), PCD.DROP]);
  return acsScripts([{ code: [...code, PCD.TERMINATE], type: SCRIPT.CLOSED, number: SPAWN_SCRIPT }], strings);
}

export const buildSprayScenarioPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior: behavior() })) },
  { name: "decorate.txt", data: SPRAYERS.map(sprayerDecorate).join("\n") },
]);

// [Doruk-Aksoy] What is wrong with one machine's report: a game or client must hold every mark the sprayers make, a server none.
export function sprayReportFaults(who, report, server = false) {
  if (report.walls === null) return [`${who} gave no fua_decal_report`];
  const made = report.counts["wall made"] || 0;
  if (server) return made || report.walls ? [`${who} made ${made} wall marks and holds ${report.walls}`] : [];
  return made === MARKS && report.walls === MARKS ? [] : [`${who} made ${made} wall marks and holds ${report.walls}, not ${MARKS}`];
}

const report = async (c) => parseDecalReport(await cap.exec(c, "fua_decal_report", { quietMs: 400 }));

// [Doruk-Aksoy] Clears every report, has the server (or game) spawn the sprayers, and waits for their sprays.
async function spray(instances, host) {
  for (const c of instances) await cap.exec(c, "fua_decal_report reset", { quietMs: 200 });
  await cap.exec(host, `puke ${SPAWN_SCRIPT}`, { quietMs: 200 });
  await cap.waitTics(host, 20);
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  await spray([c], c);
  return result(label, sprayReportFaults("the game", await report(c)), `${MARKS} sprays marked the wall and the short one did not`);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  await spray([sc, ...set.clients.map((m) => m.c)], sc);
  for (const m of set.clients) await cap.waitTics(m.c, 10);
  const faults = sprayReportFaults("the server", await report(sc), true);
  for (const m of set.clients) faults.push(...sprayReportFaults(`the ${m.role}'s client`, await report(m.c)));
  return result(label, faults, `each client marked the wall ${MARKS} times and the server none`);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
export const CONFIGS = [{ name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "decoratespray", wad: buildSprayScenarioPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
