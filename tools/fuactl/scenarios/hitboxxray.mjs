// [MGOOOOOO] The hitbox overlay's xray over a pillar in a sealed room behind the player's wall: exit 0 when the pillar's box is drawn through the wall with cl_fua_hitbox_xray on and hidden with it off, which xray never drew since the view's walk never reaches that room.
//
// usage:  node scenarios/hitboxxray.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, grab } from "../src/template.mjs";
import { resolveEngine, slashed } from "../src/launch.mjs";
import { decodePNG } from "../src/pngcore.mjs";
import * as cap from "../src/capture.mjs";
import { OVERLAY, magentaPixels, judgeShownByOption } from "./hitboxonetic.mjs";

export const PILLAR = 20610;

// [MGOOOOOO] A wide still pillar with no sprite, so every magenta pixel is its box.
export const DECORATE = `actor ZXSealedPillar ${PILLAR}
{
  +SOLID
  Radius 48
  Height 96
  States
  {
  Spawn:
    TNT1 A -1
    Stop
  }
}
`;

// [MGOOOOOO] The player's room, and past a gap beyond its north wall a room no line joins to it, holding the pillar.
export function buildHitboxXrayWad() {
  const m = new UdmfMap();
  const props = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
  m.room(0, 0, 512, 384, props, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.room(0, 448, 512, 960, props, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  m.thing({ x: 256, y: 640, angle: 90, type: PILLAR });
  return wad([...mapLumps("MAP01", m), { name: "DECORATE", data: DECORATE }]);
}

export const SIDES = [{ name: "vk" }];
export const AT = { x: 256, y: 64, z: 0, angle: 90, pitch: 0 };

export const judgeHitboxXray = (label, counts) => judgeShownByOption(label, counts, "the sealed room's box", "cl_fua_hitbox_xray");

export async function judgeLaunch(c, inst, label, { side } = {}) {
  const exe = slashed(resolveEngine());
  const tag = `hitboxxray_${label.replace(/\W+/g, "_")}`;
  for (const line of OVERLAY) await cap.exec(c, line);
  await cap.exec(c, "cl_fua_hitbox_xray 1");
  const on = await grab(c, exe, `${tag}_on`, AT, side);
  await cap.exec(c, "cl_fua_hitbox_xray 0");
  const off = await grab(c, exe, `${tag}_off`, AT, side);
  if (!on || !off) return { line: `FAIL ${label}: a capture came back empty`, failed: 1 };
  return judgeHitboxXray(label, { on: magentaPixels(decodePNG(on)), off: magentaPixels(decodePNG(off)) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "hitboxxray", wad: buildHitboxXrayWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }),
  compareEachLaunch);
