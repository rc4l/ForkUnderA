// [Kaori-Chani] Three sectors the server's OPEN script strobes, glows and flickers, and a joiner
// whose ping outlasts the 3-second wait for its full update, so it asks again and takes a second
// one: exit 0 when every client holds each light thinker class as many times as the server does,
// where each re-sent light made another and the second update stacked two on a sector.
//
// usage:  node scenarios/netrelights.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { parseCapture, commandNames, commandName, ENUMS } from "../src/netcap.mjs";

export const STROBE_TAG = 1, GLOW_TAG = 2, FLICKER_TAG = 3;
// [Kaori-Chani] Past GAMESTATE_RESEND_TIME's 3 seconds, so the joiner's request goes again.
export const JOINER_PING = 3500;

export const SCRIPTS = [
  { number: 1, type: SCRIPT.OPEN, code: [
    ...callSpecial(SPECIAL.Light_Strobe, [STROBE_TAG, 255, 64, 10, 10]),
    ...callSpecial(SPECIAL.Light_Glow, [GLOW_TAG, 255, 64, 35]),
    ...callSpecial(SPECIAL.Light_Flicker, [FLICKER_TAG, 255, 64]),
    PCD.TERMINATE] },
];

export function buildRelightsMap() {
  const m = new UdmfMap();
  const room = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 160 };
  const wall = () => ({ side: { texturemiddle: "STARTAN2" } });
  m.room(0, 0, 1024, 512, room, wall);
  for (const [i, tag] of [STROBE_TAG, GLOW_TAG, FLICKER_TAG].entries())
    m.room(1100 + i * 200, 0, 1228 + i * 200, 128, { ...room, id: tag }, wall);
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 64], [192, 64], [256, 64]]);
  return m;
}

export function buildRelightsPk3() {
  const behavior = acsScripts(SCRIPTS, [], { enhanced: true });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildRelightsMap(), { behavior })) },
  ]);
}

// [Kaori-Chani] A world.thinkers reply's counts by class.
export const countsOf = (reply) =>
  Object.fromEntries((reply?.thinkers || []).map((t) => [t.class, t.count]));

// [Kaori-Chani] A client's light faults: each class the server holds, as many times.
export function lightFaults(client, server) {
  const faults = [];
  for (const cls of new Set([...Object.keys(server), ...Object.keys(client)])) {
    if ((client[cls] || 0) !== (server[cls] || 0))
      faults.push(`${client[cls] || 0} ${cls} thinkers, not the server's ${server[cls] || 0}`);
  }
  return faults;
}

// [Kaori-Chani] How many full updates a capture began, which must be two for the test to count.
export function fullUpdates(lines, names) {
  return lines.filter((l) => commandName(names, l.id, l.ext) === "SVC_BEGINSNAPSHOT").length;
}

const lightsOf = async (c) => countsOf(await c.rpc("world.thinkers", { class: "Lighting" }));

export async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const capFile = path.join(os.tmpdir(), `fua-netrelights-${label.replace(/\W+/g, "-")}.netcap`)
    .replace(/\\/g, "/");
  fs.rmSync(capFile, { force: true });
  await cap.waitTics(sc, 35);
  await cap.exec(sc, `fua_netcap_start "${capFile}"`);
  const joiner = await addClient(set, { role: "observer", lag: JOINER_PING });
  // [Kaori-Chani] Long enough for the second request's update to arrive at the joiner's ping.
  await cap.waitTics(sc, 350);
  await cap.exec(sc, "fua_netcap_stop");
  const text = fs.existsSync(capFile) ? fs.readFileSync(capFile, "utf8") : "";
  const updates = fullUpdates(parseCapture(text), commandNames(fs.readFileSync(ENUMS, "utf8")));
  const server = await lightsOf(sc);
  const faults = [];
  if (Object.keys(server).length !== 3) faults.push(`the server holds ${JSON.stringify(server)}`);
  if (updates < 2) faults.push(`the joiner took ${updates} full updates, so nothing was repeated`);
  for (const m of set.clients) {
    const own = lightFaults(await lightsOf(m.c), server);
    faults.push(...own.map((f) => `${m === joiner ? "the joiner" : who(m)}: ${f}`));
  }
  return result(label, faults, `after ${updates} full updates every client held the server's `
    + "light thinkers once each");
}

// [Kaori-Chani] Light thinkers are the same at every level, so legacy and the snapshot's two.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 0, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap", players: 1, observers: 0, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 0,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netrelights", wad: buildRelightsPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
