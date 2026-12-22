// [Doruk-Aksoy] features/gamecopy's frame pose (SetFramePoseSource, PoseRecord): exit 0 when fua_dev_pose draws a column where it poses it, gone from where it stands, and nothing else of the picture changes.
// [Doruk-Aksoy] A build without the pose draws the column where it stands with the cvar set too, so both of its boxes fail.
//
// usage:  node scenarios/framepose.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { THING } from "../src/doomnums.mjs";

// [Doruk-Aksoy] Where the column stands, and the point the posed side draws it at, across the room from the player.
export const STANDS = { x: 128, y: 320 };
export const POSED = { x: 384, y: 320 };
export const POSE = `TallRedColumn ${POSED.x} ${POSED.y}`;

// [Doruk-Aksoy] One lit room, the player looking up it with the column to the left of the view's centre.
export function buildFramePoseWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 40, angle: 90, type: 1 });
  m.thing({ x: STANDS.x, y: STANDS.y, angle: 270, type: THING.TallRedColumn });
  return wad(mapLumps("MAP01", m));
}

export const VANTAGES = [{ name: "room", at: { x: 256, y: 40, z: 0, angle: 90, pitch: 0 } }];

// [Doruk-Aksoy] The column's place left of the centre and the posed one right of it, mirrored, and the wall between them; the column moving reads 3.6 in each box on every renderer, a build without the pose 0.
export const BOXES = { MAP01: {
  left: { box: [0.24, 0.3, 0.38, 0.75], floor: 1.5, pair: ["still", "posed"] },
  right: { box: [0.62, 0.3, 0.76, 0.75], floor: 1.5, pair: ["still", "posed"] },
  between: { box: [0.44, 0.3, 0.56, 0.75], ceiling: 2, pair: ["still", "posed"] },
} };

export const SIDES = [{ name: "still" }, { name: "posed", launchCvars: { fua_dev_pose: POSE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "framepose", wad: buildFramePoseWad(), maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
