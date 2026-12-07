// [Doruk-Aksoy] A level actor whose death ends in Stop, in survival on the snapshot netcode: exit 0 when the server hides it (survival keeps it for the
// map's reset) and no client, an observer and a late joiner included, still holds it, where a client's mirror kept its last death frame for good.
//
// usage:  node scenarios/netresethide.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

export const VANISHER = "ZxVanisher", VANISHER_TID = 40, DEATH_TICS = 9, HIDDEN_SPRITE = "TNT1A";

export const DECORATE = [
  `actor ${VANISHER} 20392`, "{", "\tHealth 10", "\tRadius 16", "\tHeight 32", "\t+SHOOTABLE", "\t+NOGRAVITY", "\t+NOBLOOD", "\tStates", "\t{",
  "\tSpawn:", "\t\tBAL1 A -1", "\t\tStop", "\tDeath:", "\t\tBAL1 C 3", "\t\tBAL1 D 3", "\t\tBAL1 E 3", "\t\tStop", "\t}", "}", ""].join("\n");

// [Doruk-Aksoy] Puked once every client is in, so each watches the death play out.
export const KILL_SCRIPT = [...callSpecial(SPECIAL.Thing_Destroy, [VANISHER_TID, 0]), PCD.TERMINATE];

export function buildResetHideMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128], [768, 128]]);
  m.thing({ x: 512, y: 640, angle: 0, type: 20392, id: VANISHER_TID });
  return m;
}

export function buildResetHidePk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildResetHideMap(), { behavior: acsScripts([{ code: KILL_SCRIPT, open: false, number: 1 }], []) })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Doruk-Aksoy] Where the server's own vanisher is off: gone (destroyed, so nothing here tests a hide), alive, or still drawn.
export function judgeServerVanisher(row) {
  if (!row) return [`destroyed the ${VANISHER} instead of hiding it, so the hide went untested`];
  const faults = [];
  if (row.health > 0) faults.push(`the ${VANISHER} is alive at health ${row.health}`);
  if (row.sprite !== HIDDEN_SPRITE) faults.push(`the ${VANISHER} shows ${row.sprite}, not hidden`);
  return faults;
}

// [Doruk-Aksoy] A client is right when it holds no copy at all of the hidden vanisher, legacy or mirror.
export function judgeClientVanisher(rows) {
  return rows.filter((r) => r.c === VANISHER).map((r) => `holds the hidden ${VANISHER} as ${r.mirror ? "a mirror" : "its copy"} showing ${r.sprite}`);
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }), rows = actorRows, join = addClient } = deps;
  const sc = set.server.c;
  await exec(sc, "puke 1");
  await waitTics(sc, DEATH_TICS + 35);
  await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  const serverRow = (await rows(sc)).find((r) => r.c === VANISHER);
  const faults = judgeServerVanisher(serverRow).map((f) => `the server: ${f}`);
  if (serverRow) for (const m of set.clients) faults.push(...judgeClientVanisher(await rows(m.c, { mirrors: 1 })).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, `the server hid the dead ${VANISHER} and no client holds it`);
}

// [Kaori-Chani] A countdown that outlasts the run, as survival's 10 s one could end mid-test, and
// the round's map reset brought the vanisher back.
export const CONFIGS = [{ name: "snap-survival", players: 1, observers: 1,
  serverCvars: { ...SNAP_SERVER_CVARS, survival: 1, sv_survivalcountdowntime: 600 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netresethide", wad: buildResetHidePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
