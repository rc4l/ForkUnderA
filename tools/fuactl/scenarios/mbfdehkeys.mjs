// [Doruk-Aksoy] Keys a DeHackEd patch touched, which become DehackedPickups: exit 0 when the automap's key pass takes a patched blue keycard as a
// key with its lock's colour, beside an unpatched red one (uzdoom@7b30f9350), on every instance offline and on a server and its clients.
//
// usage:  node scenarios/mbfdehkeys.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Doruk-Aksoy] DEHSUPP's thing 48 is BlueCard; any patch to a pickup makes it a DehackedPickup, here a width it already has.
export const DEHACKED = ["Patch File for DeHackEd v3.0", "", "Doom version = 21", "Patch format = 6", "", "Thing 48", `Width = ${20 * 65536}`, ""].join("\n");
export const BLUE_CARD = 5, RED_CARD = 13;

export function buildKeysMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 45, type: 1 });
  addPlayerStarts(m, [[256, 128], [128, 256]]);
  m.thing({ x: 768, y: 768, angle: 0, type: BLUE_CARD });
  m.thing({ x: 768, y: 256, angle: 0, type: RED_CARD });
  return m;
}

export function buildKeysPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildKeysMap())) },
    { name: "dehacked.txt", data: DEHACKED },
  ]);
}

// [Doruk-Aksoy] The keys fua_dev_automapkeys listed, as { name: colour }, or null without its line.
export function automapKeys(text) {
  const m = /automapkeys (\d+)((?: \S+=[0-9a-f]{6})*)/.exec(text || "");
  if (!m) return null;
  return Object.fromEntries(m[2].trim().split(/\s+/).filter(Boolean).map((p) => p.split("=")));
}

// [Doruk-Aksoy] Where one instance's automap keys fall short: both cards, the patched one a DehackedPickup with a lock colour.
export function judgeKeys(keys, when) {
  if (!keys) return [`${when}: fua_dev_automapkeys printed nothing`];
  const faults = [];
  const patched = Object.entries(keys).find(([name]) => name.startsWith("DehackedPickup"));
  if (!patched) faults.push(`${when}: the automap does not take the patched blue keycard as a key (${JSON.stringify(keys)})`);
  else if (patched[1] === "000000") faults.push(`${when}: the patched blue keycard has no lock colour`);
  if (!("RedCard" in keys)) faults.push(`${when}: the automap lost the unpatched red keycard`);
  return faults;
}

async function readKeys(c, deps) {
  const { exec = (cc, text) => cap.exec(cc, text, { quietMs: 400 }) } = deps;
  return automapKeys(await exec(c, "fua_dev_automapkeys"));
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics } = deps;
  await waitTics(c, 10);
  const faults = judgeKeys(await readKeys(c, deps), "the game");
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 } : { line: `PASS ${label}: the patched blue keycard is an automap key with its lock's colour`, failed: 0 };
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics } = deps;
  await waitTics(set.server.c, 10);
  const faults = judgeKeys(await readKeys(set.server.c, deps), "the server");
  for (const m of set.clients) faults.push(...judgeKeys(await readKeys(m.c, deps), who(m)));
  return result(label, faults, "every instance takes the patched blue keycard as an automap key with its lock's colour");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
// [Kaori-Chani] And level 3, where a client holds the keys only as mirrors, which the key pass's
// thinker walk never reaches.
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 },
  { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehkeys", wad: buildKeysPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
