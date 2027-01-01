// [Doruk-Aksoy] Craters that meet (features/level-edit, fua_DigSector), by fixtures/leveledit/dig: exit 0 when the same three blasts are as deep as each rule says, one sector or several, stop at the walls and at the next room when clipped, let a barrel fall in and lift it again, hold through a save and a load, and are filled in and dug anew.
//
// usage:  node scenarios/leveleditdig.mjs [port]
import fs from "node:fs";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { launchJudge } from "./leveledit.mjs";

const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const side = { texturemiddle: "STARTAN2" };

export const library = () => [{ name: "acs/dig.o", data: fs.readFileSync(fileURLToPath(new URL("../fixtures/leveledit/dig.o", import.meta.url))) }, { name: "LOADACS.txt", data: "dig\n" }];

// [Doruk-Aksoy] A hall and a room east of it with nothing but a line between them.
export function buildMap() {
  const m = new UdmfMap();
  const hall = m.sector(ROOM), room = m.sector({ ...ROOM, texturefloor: "FLAT5_1" });
  m.wall(0, 0, 0, 1280, hall, side);
  m.wall(0, 1280, 1024, 1280, hall, side);
  m.wall(1024, 1280, 1024, 700, hall, side);
  m.wall(1024, 320, 1024, 0, hall, side);
  m.wall(1024, 0, 0, 0, hall, side);
  m.wall(1024, 700, 1280, 700, room, side);
  m.wall(1280, 700, 1280, 320, room, side);
  m.wall(1280, 320, 1024, 320, room, side);
  m.opening(1024, 700, 1024, 320, hall, room, {}, {});
  m.thing({ x: 200, y: 128, angle: 0, type: THING.ExplosiveBarrel, id: 71 });
  m.thing({ x: 200, y: 512, angle: 0, type: THING.ExplosiveBarrel, id: 72 });
  m.thing({ x: 512, y: 64, angle: 90, type: 1 });
  return m;
}

export const buildPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) }, ...library()]);

// [Doruk-Aksoy] Each row's depths in the first blast, where the first two meet, in the second alone and in the third alone.
const RULES = { deepest: [48, 48, 48, 48], sum: [96, 96, 96, 96], piecesSum: [32, 80, 48, 16], onlyNew: [32, 32, 48, 16], average: [32, 32, 32, 32] };
const STATE = [...Object.values(RULES).flat().map((depth) => ["depth", depth]), ["pits", 15], ["one", 1], ["apart", 1], ["clipped", 24], ["room", 0], ["byroom", 56], ["fell", -48], ["other", -32]];
const ROUGH = [["deeper", 1], ["less", 1], ["alike", 1]];
// [Doruk-Aksoy] What each script says, in order.
export const WANT = {
  960: [["badflags", -1], ["nodepth", -1], ["wall", -1], ["clip", 1], ["clip", 1], ["again", 1], ["tagged", 1], ...STATE, ["done", 1]],
  961: [...STATE, ["done", 1]],
  962: [["same", 1], ["raised", 8], ["standing", -8], ["filled", 1], ["ground", 0], ["ontop", 0], ["piece", 1], ["clipped", 1], ["byroom", 0], ["beside", 32], ["again", 1], ["depth", 40], ["done", 1]],
  963: [["badjagged", -1], ["baduneven", -1], ["badlumps", -1], ["own", 1], ["shape", 1], ...ROUGH, ["done", 1]],
  964: [...ROUGH, ["over", 1], ["parts", 1], ["depth", 48], ["done", 1]],
};
export const judgeLaunch = launchJudge([960, "reload", 961, 962, 963, "reload", 964], WANT, "three blasts under five rules, two at walls, a barrel that fell and was lifted, a save, pits filled in and dug again, and uneven ones over a save");

runScenarioIfMain(import.meta.url, () => ({ name: "leveleditdig", wad: buildPk3(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE } }], judgeLaunch }), compareEachLaunch);
