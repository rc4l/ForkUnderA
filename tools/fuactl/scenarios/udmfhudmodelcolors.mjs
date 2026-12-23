// [Doruk-Aksoy] UDMF color_sprites and coloradd_sprites on a HUD model weapon (hudmodel's voxel box), UZDoom against ours: exit 0 when the box in each coloured bay matches UZDoom's.
//
// usage:  node scenarios/udmfhudmodelcolors.mjs [port]
import { runScenarioIfMain } from "../src/template.mjs";
import { buildHudModelPk3 } from "./hudmodel.mjs";
import { buildWeaponMap, weaponBoxes, SIDES, VANTAGES } from "./udmfweaponcolors.mjs";

// [Doruk-Aksoy] hudmodel's box, where the pistol's model is drawn.
export const BOXES = weaponBoxes([0.42, 0.55, 0.58, 0.82], 1);

runScenarioIfMain(import.meta.url, () => ({ name: "udmfhudmodelcolors", wad: buildHudModelPk3({ map: buildWeaponMap() }), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, sides: SIDES }));
