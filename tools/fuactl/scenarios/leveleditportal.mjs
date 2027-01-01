// [Doruk-Aksoy] A visual line portal on a map a script changed (features/level-edit), beside a map built in that shape: exit 0 when the portal's wall and its destination show the far room where they were moved to and are never split, an added sector's walls are plain ones, and the wall still follows the far room's floor after the level round it was parted anew.
//
// usage:  node scenarios/leveleditportal.mjs [port]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { library } from "./leveledit.mjs";
import { PORTAL_ID, DEST_ID } from "./lineportal.mjs";

const YARD = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const FAR = { ...YARD, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255, id: 3 };
const WALL = { texturemiddle: "STARTAN2", texturetop: "STARTAN2", texturebottom: "STARTAN2" };
const PORTAL = { special: SPECIAL.Line_SetPortal, id: PORTAL_ID, arg0: DEST_ID, arg1: PORTAL_ID, arg2: 0, arg3: 0 };
// [Doruk-Aksoy] Corner i of the regular hexagon fua_AddSector makes, rounded as it does.
const corner = (x, y, radius, i) => [x + radius * Math.cos(i * Math.PI / 3), y + radius * Math.sin(i * Math.PI / 3)].map((v) => Math.floor(v * 65536 + 0.5) / 65536);

function pillar(m, outer, room, x, y, radius, heightfloor, texture) {
  const s = m.sector({ ...room, heightfloor });
  const look = { texturebottom: texture, texturetop: texture };
  for (let i = 0; i < 6; i++) m.opening(...corner(x, y, radius, i), ...corner(x, y, radius, (i + 1) % 6), outer, s, look, look);
}

export function buildMap(built) {
  const m = new UdmfMap();
  const yard = m.room(0, 0, 1024, built ? 896 : 1024, YARD, (edge) => ({ side: WALL, line: edge === "north" ? PORTAL : {} }));
  const far = m.room(4000, built ? 64 : 0, 5024, 1024, built ? { ...FAR, heightfloor: 24 } : FAR, (edge) => ({ side: { ...WALL, texturemiddle: "BRICK1" }, line: edge === "south" ? { id: DEST_ID } : {} }));
  if (built) {
    pillar(m, yard, YARD, 200, 780, 48, 64, "STARTAN2");
    pillar(m, far, { ...FAR, id: 19 }, 4700, 500, 64, 72, "BRICK1");
  }
  m.thing({ x: 4250, y: 760, angle: 0, type: THING.TechPillar });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return m;
}

export const buildPk3 = (built) => pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(built))) }, ...library()]);

const vantage = (name, x, y, angle) => ({ name, at: { x, y, z: 0, angle, pitch: 0 } });
const VANTAGES = [vantage("through", 490, 121, 86), vantage("aside", 820, 400, 125), vantage("pillar", 300, 500, 110), vantage("inside", 4512, 300, 60)];
const commands = ["puke 932"];
export const SIDES = [
  { name: "built", wad: buildPk3(true) },
  { name: "edited", wad: buildPk3(false), commands },
  { name: "plain", wad: buildPk3(false) },
];
// [Doruk-Aksoy] Below the console's lines, which name each side's own file.
const box = [0, 0.06, 1, 1];
export const BOXES = { MAP01: { frame: { box, ceiling: 0.05 }, changed: { box, floor: 0.3, pair: ["edited", "plain"] } } };

runScenarioIfMain(import.meta.url, () => ({ name: "leveleditportal", wad: buildPk3(true), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES, sides: SIDES, pinTics: true }));
