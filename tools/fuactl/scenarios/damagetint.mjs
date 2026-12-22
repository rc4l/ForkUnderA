// [Doruk-Aksoy] A player on a damaging floor (features/damage-tint), ours alone since UZDoom has no such tint: exit 0 when the tint changes the status bar face, the player's own reflection and the first-person weapon, each judged in one paused frame with the tint on and then off.
//
// usage:  node scenarios/damagetint.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareSequence } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

// [rc4l] ZDoom's dDamage_Nukage, 5 a cycle, which the tint reads off the floor's own texture.
const NUKAGE = 71;

// [rc4l] A nukage room whose north wall is a mirror, so the player sees their own tinted sprite in it.
export function buildDamageTintWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "NUKAGE1", textureceiling: "CEIL3_5",
    lightlevel: 192, special: NUKAGE }, (edge) => edge === "north"
    ? { side: { texturemiddle: "STARTAN2" }, line: { special: SPECIAL.Line_Mirror } }
    : { side: { texturemiddle: "BRICK1" } });
  m.thing({ x: 256, y: 320, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

export const VANTAGES = [{ name: "facing", at: { x: 256, y: 320, z: 0, angle: 90, pitch: 0 } }];

// [rc4l] The launch turns god mode on (play's CHEATS) and the tint leaves a protected player alone, so `god` turns it off again; the status bar face is drawn.
export const COMMANDS = ["god", "screenblocks 10"];

// [Doruk-Aksoy] The fullscreen HUD, which leaves the weapon's tinted bottom on screen.
export const WEAPON_COMMANDS = ["r_drawplayersprites 1", "screenblocks 11"];

// [Doruk-Aksoy] Every part of the tint at its default, and off.
export const TINT_ON = ["cl_damagetint 100", "cl_damagetint_face 65", "cl_damagetint_weapon 100"];
export const TINT_OFF = ["cl_damagetint 0", "cl_damagetint_face 0", "cl_damagetint_weapon 0"];

// [Doruk-Aksoy] The tint on, the player standing in the nukage for a second, then off in the same paused frame; again under the fullscreen HUD for the weapon.
export function tintSteps(commands, weaponCommands) {
  return [{ name: "tinted", commands, stepTics: 35 }, { name: "plain", commands: TINT_OFF },
    { name: "weapon", commands: [...TINT_ON, ...weaponCommands], stepTics: 35 }, { name: "weaponplain", commands: TINT_OFF }];
}

// [rc4l] The face's chin and the reflection's legs, where the gradient is strongest, each 6-8 apart with the tint and without.
// [Doruk-Aksoy] And the hand at the weapon's bottom edge, where the tint is full.
export const BOXES = { MAP01: {
  face: { box: [0.47, 0.93, 0.53, 0.99], floor: 2, pair: ["tinted", "plain"] },
  reflection: { box: [0.483, 0.44, 0.517, 0.5], floor: 2, pair: ["tinted", "plain"] },
  hand: { box: [0.45, 0.88, 0.56, 1.0], floor: 1, pair: ["weapon", "weaponplain"] },
} };

runScenarioIfMain(import.meta.url, () => ({ name: "damagetint", wad: buildDamageTintWad(), maps: ["MAP01"],
  vantages: VANTAGES, boxes: BOXES, steps: tintSteps(COMMANDS, WEAPON_COMMANDS) }), compareSequence);
