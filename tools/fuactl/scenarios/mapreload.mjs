// [rc4l] A level loaded a second time in one launch, UZDoom against ours: exit 0 when ours still draws the world after the level change, as UZDoom does.
//
// usage:  node scenarios/mapreload.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

// [rc4l] Queue #41: a level change rebuilt the wall mesh's buffers, so every world draw failed and the window kept the last frame (AoW's intermission).
export function buildMapReloadWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    (edge) => ({ side: { texturemiddle: edge === "north" ? "REDWALL" : "STARTAN2" } }));
  // [rc4l] Spawned facing away from the red wall, so a frame left over from before the reload cannot pass for the vantage.
  m.thing({ x: 256, y: 128, angle: 270, type: 1 });
  return wad(mapLumps("MAP01", m));
}

export const VANTAGES = [{ name: "red", at: { x: 256, y: 200, z: 0, angle: 90, pitch: 0 } }];

export const BOXES = { MAP01: { red: { box: [0.2, 0.2, 0.8, 0.8], ceiling: 4 } } };

// [Doruk-Aksoy] Ours after the level loads again and the backend rebuilds its mesh.
export const SIDES = [{ name: "uz", uzdoom: true }, { name: "reload", commands: ["map MAP01"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "mapreload", wad: buildMapReloadWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
