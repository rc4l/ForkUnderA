// [Doruk-Aksoy] A 3D floor made of nothing by ACS (features/level-edit), by fixtures/leveledit: exit 0 when a control sector added outside the map is shown in one added in the hall, bears a barrel while the sector moves and the control sector rises, lets another stand under it, a sector added in one with a 3D floor has that too, all of it is there after a save and a load, and it goes again, the map's own as well.
//
// usage:  node scenarios/leveledit3dfloor.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { library, launchJudge } from "./leveledit.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const SOLID = 1, SHELF = 60, SHELF_CONTROL = 61;

export function buildMap() {
  const m = new UdmfMap();
  const hall = m.room(0, 0, 1024, 1024, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(640, 640, 768, 768, { ...ROOM, id: SHELF }, hall, () => ({}));
  m.room(1200, 0, 1264, 64, { ...ROOM, heightfloor: 32, heightceiling: 48, id: SHELF_CONTROL }, (edge) => ({ side: { texturemiddle: "METAL" }, line: edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: SHELF, arg1: SOLID, arg3: 255 } : {} }));
  m.thing({ x: 200, y: 200, angle: 0, type: THING.ExplosiveBarrel, id: 41 });
  m.thing({ x: 320, y: 530, angle: 0, type: THING.ExplosiveBarrel, id: 42 });
  m.thing({ x: 200, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: 43 });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return m;
}

export const buildPk3 = () => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap())) }, ...library()]);

const STATE = [["slab", 400], ["rider", 4000512], ["riderz", 120], ["under", 1], ["in", 0], ["beside", 1], ["shelf", 0], ["inshelf", 0], ["onshelf", 48]];
const BARE = [["slab", 400], ["rider", 4000512], ["riderz", 0], ["under", 1], ["in", 1], ["beside", 1], ["shelf", 1], ["inshelf", 0], ["onshelf", 48]];
// [Doruk-Aksoy] Each script's values in order.
export const WANT = {
  940: [["made", 1], ["home", 1], ["outside", 1], ["void", -1], ["onesided", -1], ["badkind", 0], ["itself", 0], ["shown", 1], ["again", 0], ["in", 0], ["on", 1], ["held", 80], ["stayed", 3200530], ...STATE, ["done", 1]],
  941: [...STATE, ["done", 1]],
  942: [["gone", 1], ["again", 0], ["shelfgone", 1], ...BARE, ["back", 1], ["passes", 1], ["removed", 1], ["shows", 0], ["outside", -1], ["done", 1]],
  943: [...BARE, ["outside", -1], ["done", 1]],
};
export const judgeLaunch = launchJudge([940, "reload", 941, 942, "reload", 943], WANT, "a 3D floor made of nothing carried a barrel across and up over another, was in a sector added inside one, held through two saves and went again");

runScenarioIfMain(import.meta.url, () => ({ name: "leveledit3dfloor", wad: buildPk3(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE } }], judgeLaunch }), compareEachLaunch);
