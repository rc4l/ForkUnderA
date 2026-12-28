// [Doruk-Aksoy] A low-walled sky yard over a skybox room in its own map section with a tech pillar before the viewpoint, UZDoom against ours: exit 0 when the sky shows the pillar as UZDoom's does, built from the skybox's own walk (fua-skybox-bugtest MAP02's Cacodemon).
//
// usage:  node scenarios/skyboxactor.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";

// [Doruk-Aksoy] The skybox room's corner, far from the yard and joined to nothing, so the player's walk never marks its map section.
export const SKYBOX = { x: 4000, y: 0 };
// [Doruk-Aksoy] The pillar, 128 units east of the viewpoint, which stands at the floor and faces east as the player does.
export const PILLAR = { x: SKYBOX.x + 256 + 128, y: SKYBOX.y + 256, type: 48 };

export function buildSkyboxActorMap() {
  const m = new UdmfMap();
  // [Doruk-Aksoy] Walls 64 high, so the sky starts just over the eye and the pillar, above the viewpoint, fills it.
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 64, texturefloor: "FLOOR4_8", textureceiling: "F_SKY1", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.skyboxRoom(SKYBOX.x, SKYBOX.y, 0, 0);
  m.thing({ x: PILLAR.x, y: PILLAR.y, angle: 0, type: PILLAR.type });
  m.thing({ x: 512, y: 512, angle: 0, type: 1 });
  return m;
}

export function buildSkyboxActorWad() {
  return wad(mapLumps("MAP01", buildSkyboxActorMap()));
}

export const VANTAGES = [{ name: "east", at: { x: 512, y: 512, z: 0, angle: 0, pitch: 0 } }];

// [Doruk-Aksoy] The sky over the yard's east wall where the pillar stands, the skybox room's brick wall behind it on a build that leaves it out.
export const BOXES = { MAP01: { pillar: { box: [0.42, 0.08, 0.58, 0.45], ceiling: 3, vantage: "east" } } };

export const SIDES = [{ name: "uz", uzdoom: true }, { name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxactor", wad: buildSkyboxActorWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
