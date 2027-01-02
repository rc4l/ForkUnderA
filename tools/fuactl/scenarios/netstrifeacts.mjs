// [MGOOOOOO] What Strife's own actions change of the world when the server's actor runs them: a dying PowerCrystal darkens its sector, drops its floor and gives everyone a quest item, and a dying ForceFieldGuard opens the force field
// around it: exit 0 when a client, and one that joins later, has the map as the server has it.
//
// usage:  node scenarios/netstrifeacts.mjs [port] [--config level2|legacy|snap3]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who } from "../src/netacs.mjs";
import { slashed } from "../src/launch.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, addClient } from "../src/netplay.mjs";

const CRYSTAL = { ed: 14340, tid: 7 }, GUARD = { ed: 14341, tid: 8 }, FORCEFIELD = 33;
// [MGOOOOOO] The sectors and lines as they are made: the room's four walls, the platform's edges, then the field's.
const PLATFORM = 1, FIELD = [8, 9, 10, 11], ITEM = "QuestItem14", MESSAGE = "Blown Up the Crystal";
// [MGOOOOOO] The crystal stands in a frame of Doom's, as a map thing whose first sprite no file has never spawns.
const DECORATE = `ACTOR ZxCrystal : PowerCrystal ${CRYSTAL.ed}\n{\n  States\n  {\n  Spawn:\n    BAL1 A -1\n    Stop\n  }\n}\nACTOR ZxGuard : ForceFieldGuard ${GUARD.ed}\n{\n}\n`;

export function buildStrifePk3() {
  const m = new UdmfMap();
  const flats = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 };
  const room = m.room(0, 0, 1024, 1024, flats, () => ({ side: { texturemiddle: "STARTAN2" } }));
  const step = () => ({ texturebottom: "STARTAN2" }), grate = () => ({ texturemiddle: "MIDGRATE" });
  m.block(384, 448, 512, 576, { ...flats, heightfloor: 64, lightlevel: 255 }, room, step, () => ({}));
  m.block(704, 448, 832, 576, { ...flats }, room, grate, grate, () => ({ special: FORCEFIELD, blocking: true, blockeverything: true }));
  m.thing({ x: 128, y: 512, angle: 0, type: 1 });
  for (const type of [2, 3, 4]) m.thing({ x: 128, y: 512 - 96 * (type - 1), angle: 0, type });
  m.thing({ x: 448, y: 512, angle: 0, type: CRYSTAL.ed, id: CRYSTAL.tid });
  m.thing({ x: 768, y: 512, angle: 0, type: GUARD.ed, id: GUARD.tid });
  const go = [...callSpecial(SPECIAL.Thing_Damage, [CRYSTAL.tid, 1000, 0]), PCD.PUSHNUMBER, GUARD.tid, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE];
  return pk3([{ name: "DECORATE", data: DECORATE }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts([{ number: 1, type: SCRIPT.CLOSED, code: go }], ["Death"]) })) }]);
}

// [MGOOOOOO] What a machine has of the changed places: the platform's floor and light, and each of the field's lines with its two sides' middle textures.
async function placesOf(c) {
  const platform = (await c.rpc("world.sectorstate", { first: PLATFORM, count: 1 })).sectors[0];
  const lines = (await c.rpc("world.linestate", { first: FIELD[0], count: FIELD.length })).lines;
  const sides = (await c.rpc("world.sidestate", {})).sides.slice(-2 * FIELD.length);
  return { floor: platform.floor, light: platform.light, blocks: lines.map((l) => l.flags).join(" "), grates: sides.map((s) => s.mid || "-").join(" ") };
}
const holds = async (c) => new RegExp(ITEM, "i").test(await cap.exec(c, "printinv", { quietMs: 200 }));

export async function judgeNetplay(set, label) {
  const sc = set.server.c, eye = set.clients[0], lines = [];
  await cap.waitTics(sc, 70);
  const before = await placesOf(sc);
  // [MGOOOOOO] A middle message is written nowhere but to the log a client is told to keep.
  const dir = tempDir("netstrifeacts-");
  await cap.exec(eye.c, `logfile "${slashed(path.join(dir, "mid.log"))}"`, { quietMs: 60 });
  await cap.exec(sc, "puke 1", { quietMs: 20 });
  await cap.waitTics(sc, 105);
  await cap.exec(eye.c, "logfile", { quietMs: 60 });
  const told = fs.readdirSync(dir).reduce((n, f) => n + fs.readFileSync(path.join(dir, f), "latin1").split(MESSAGE).length - 1, 0);
  lines.push(`${told === 1 ? "PASS" : "FAIL"} ${label} ${who(eye)} is told ${told} times that the crystal blew up (1)`);
  const late = await addClient(set, { role: "late joiner" });
  await cap.waitInLevel(late.c);
  await cap.waitTics(sc, 70);
  const served = await placesOf(sc);
  if (Object.keys(served).some((k) => String(served[k]) === String(before[k]))) lines.push(`FAIL ${label} the server's own map changed only from ${JSON.stringify(before)} to ${JSON.stringify(served)}`);
  for (const m of [eye, late]) {
    const seen = await placesOf(m.c);
    for (const [key, what] of [["floor", "the platform's floor"], ["light", "its light"], ["blocks", "what the field's lines block"], ["grates", "their textures"]])
      lines.push(`${String(seen[key]) === String(served[key]) ? "PASS" : "FAIL"} ${label} ${who(m)} ${what}: ${seen[key]}, the server's ${served[key]}`);
  }
  const has = await holds(eye.c);
  lines.push(`${has ? "PASS" : "FAIL"} ${label} ${who(eye)} ${has ? "holds" : "lacks"} the quest item the crystal gave`);
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 1, observers: 0, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 1, observers: 0, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 1, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netstrifeacts", wad: buildStrifePk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
