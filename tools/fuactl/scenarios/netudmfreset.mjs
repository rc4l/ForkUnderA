// [Doruk-Aksoy] udmfreset's statues in survival on the snapshot netcode: the server hurts and kills them and resets the map; exit 0 when the server holds each with
// the health the map gave it (the placed dead one dead again) and every client, an observer and a late joiner included, holds each statue's health and frame as the server does.
//
// usage:  node scenarios/netudmfreset.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { STATUE, STATUES, STATUE_HEALTH, buildUdmfResetMap, buildUdmfResetPk3 } from "./udmfreset.mjs";

export const STARTS = [[384, 128], [640, 128], [768, 128]];

// [Doruk-Aksoy] udmfreset's map with a start for each netgame player.
export function buildNetUdmfResetPk3() {
  const m = buildUdmfResetMap();
  addPlayerStarts(m, STARTS);
  return buildUdmfResetPk3(m);
}

// [Doruk-Aksoy] Where each statue stands: buildUdmfResetMap's x for the i-th one.
export const STATUE_X = STATUES.map((_, i) => 128 + i * 192);

// [Doruk-Aksoy] A machine's statues by STATUES order, each the row standing at its x, or null.
export function statueRows(rows) {
  const statues = (rows || []).filter((r) => r.c === STATUE);
  return STATUE_X.map((x) => statues.find((r) => Math.abs(r.x - x) < 1) ?? null);
}

// [Doruk-Aksoy] What the server must hold after the reset: three doubled statues at twice the class's health, the placed dead one dead, the half-health one at half.
export const WANT_HEALTH = [2 * STATUE_HEALTH, 2 * STATUE_HEALTH, 2 * STATUE_HEALTH, null, STATUE_HEALTH / 2];
// [Doruk-Aksoy] The statue's spawn frame, which a statue placed dead shows only if it came back standing.
export const SPAWN_SPRITE = "POSSA";

export function judgeServer(rows) {
  return rows.flatMap((r, i) => {
    const name = STATUES[i].name;
    if (!r) return [`the ${name} statue is missing`];
    if (WANT_HEALTH[i] === null) return r.health > 0 || r.sprite === SPAWN_SPRITE ? [`the ${name} statue stands at health ${r.health}, showing ${r.sprite}`] : [];
    return r.health === WANT_HEALTH[i] ? [] : [`the ${name} statue's health is ${r.health}, not ${WANT_HEALTH[i]}`];
  });
}

// [Doruk-Aksoy] A client's faults: each statue whose health or frame differs from the server's.
export function judgeClient(rows, server) {
  return server.flatMap((s, i) => {
    if (!s) return [];
    const r = rows[i], name = STATUES[i].name;
    if (!r) return [`holds no ${name} statue`];
    const faults = [];
    if (r.health !== s.health) faults.push(`the ${name} statue's health is ${r.health}, not the server's ${s.health}`);
    if (r.sprite !== s.sprite) faults.push(`the ${name} statue shows ${r.sprite}, not the server's ${s.sprite}`);
    return faults;
  });
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }), rows = actorRows, join = addClient } = deps;
  const sc = set.server.c;
  await waitTics(sc, 35);
  await exec(sc, "puke 1");
  await waitTics(sc, 35);
  await exec(sc, "resetmap");
  await waitTics(sc, 70);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  const server = statueRows(await rows(sc));
  const faults = judgeServer(server).map((f) => `the server: ${f}`);
  for (const m of new Set([...set.clients, joiner])) faults.push(...judgeClient(statueRows(await rows(m.c, { mirrors: 1 })), server).map((f) => `${who(m)}: ${f}`));
  return result(label, faults, "the reset gave every statue the health the map gave it, and every client and a late joiner hold each as the server does");
}

// [Doruk-Aksoy] A countdown that outlasts the run, so only the test's own reset happens.
export const CONFIGS = [{ name: "snap-survival", players: 1, observers: 1,
  serverCvars: { ...SNAP_SERVER_CVARS, survival: 1, sv_survivalcountdowntime: 600, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netudmfreset", wad: buildNetUdmfResetPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
