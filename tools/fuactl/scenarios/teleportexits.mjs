// [Doruk-Aksoy] features/teleport-dests: the teleport exits kept in a list. Exit 0 when a teleport by sector tag lands on the right one of several after each change to them:
// [Doruk-Aksoy] at the map's start, once one is spawned in a lower sector, removed, or moved to another sector, after a save with a spawned one is loaded, and after the map starts again.
//
// usage:  node scenarios/teleportexits.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, callSpecial, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result } from "../src/netacs.mjs";

export const TAG = 7, FIRST_TID = 8, SPAWNED_TID = 9, SECOND_TID = 10;
// [Doruk-Aksoy] The two tagged pads, `low` the lower-numbered sector, which starts with no exit; `high` holds two, the first placed first.
export const PADS = { low: [128, 256, 256, 384], high: [512, 256, 768, 384] };
export const SPOTS = { low: [192, 320], lowAgain: [160, 288], first: [576, 320], second: [704, 320] };
const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const FIX = 65536;

export function buildExitsMap() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const box of [PADS.low, PADS.high]) m.block(...box, { ...ROOM, id: TAG }, room);
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  m.thing({ x: SPOTS.first[0], y: SPOTS.first[1], angle: 0, type: THING.TeleportDest, id: FIRST_TID });
  m.thing({ x: SPOTS.second[0], y: SPOTS.second[1], angle: 0, type: THING.TeleportDest, id: SECOND_TID });
  return m;
}

export const STRINGS = ["TeleportDest"];
const spot = ([x, y]) => [x * FIX, y * FIX, 0];
// [Doruk-Aksoy] Puked by number: 1 teleports the player by tag alone, 2 spawns an exit on the low pad, 3 removes it, 4 removes the high pad's first, 5 moves its second to the low pad.
export const SCRIPTS = [
  callSpecial(SPECIAL.Teleport_NoFog, [0, 0, TAG, 0]),
  [...callFunc(ACSF.SpawnForced, [0, ...spot(SPOTS.low), SPAWNED_TID, 0]), PCD.DROP],
  callSpecial(SPECIAL.Thing_Remove, [SPAWNED_TID]),
  callSpecial(SPECIAL.Thing_Remove, [FIRST_TID]),
  [PCD.PUSHNUMBER, SECOND_TID, ...spot(SPOTS.lowAgain).flatMap((v) => [PCD.PUSHNUMBER, v]), PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP],
].map((code, i) => ({ code: [...code, PCD.TERMINATE], type: SCRIPT.CLOSED, number: i + 1, flags: SCRIPTF.NET }));

export const buildExitsPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildExitsMap(), { behavior: acsScripts(SCRIPTS, STRINGS) })) }]);

// [Doruk-Aksoy] Each step: what is done before the teleport (a script's number, or save, load or map) and the spot it must land on.
export const STEPS = [
  { name: "at the map's start", does: [], lands: "first" },
  { name: "with an exit spawned in the lower sector", does: [2], lands: "low" },
  { name: "with the spawned exit removed after a save", does: ["save", 3], lands: "first" },
  { name: "with the first exit removed", does: [4], lands: "second" },
  { name: "with the second moved to the lower sector", does: [5], lands: "lowAgain" },
  { name: "with the save loaded", does: ["load"], lands: "low" },
  { name: "with the map started again", does: ["map"], lands: "first" },
];

// [Doruk-Aksoy] The name of the spot a player stands on, to the unit, or its position.
export function spotAt(at) {
  const hit = Object.entries(SPOTS).find(([, [x, y]]) => Math.abs(at.x - x) < 1 && Math.abs(at.y - y) < 1);
  return hit ? hit[0] : `(${at.x}, ${at.y})`;
}

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, sleep = cap.sleep, waitInLevel = cap.waitInLevel, exists = fs.existsSync, exec = (cc, text) => cap.exec(cc, text, { quietMs: 300 }),
    savePath = path.join(os.tmpdir(), "fua-teleportexits.zds").replaceAll("\\", "/") } = deps;
  const restart = async (command) => { await exec(c, command); await sleep(1500); await waitInLevel(c); await waitTics(c, 10); };
  const DO = { save: async () => { await exec(c, `save "${savePath}"`); await waitTics(c, 10); }, load: () => restart(`load "${savePath}"`), map: () => restart("map MAP01") };
  const faults = [];
  await waitTics(c, 10);
  for (const step of STEPS) {
    for (const what of step.does) {
      if (DO[what]) await DO[what]();
      else await exec(c, `puke ${what}`);
      await waitTics(c, 4);
      if (what === "save" && !exists(savePath)) faults.push("no save was written");
    }
    await exec(c, "puke 1");
    await waitTics(c, 4);
    const landed = spotAt(await c.rpc("player.camera", {}));
    if (landed !== step.lands) faults.push(`${step.name} the player landed on ${landed}, not ${step.lands}`);
  }
  return result(label, faults, `${STEPS.length} teleports by tag each landed on the exit a search of the level finds`);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "teleportexits", wad: buildExitsPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
