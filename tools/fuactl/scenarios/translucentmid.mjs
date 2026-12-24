// [rc4l] A pane across a room, a two-sided middle texture at half alpha, UZDoom against ours: exit 0 when Vulkan shows the wall behind it through the pane as UZDoom does.
// [Doruk-Aksoy] MAP02's pane is at alpha 0 and MAP03's is faded to 0 by a script after load, as ZDCMP2's forcefields are, and neither draws in UZDoom.
// [Doruk-Aksoy] MAP04's starts solid and a script makes it half alpha, a surface changing pass after the scene is built.
//
// usage:  node scenarios/translucentmid.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { acs0, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

// [Doruk-Aksoy] The pane's line id, which MAP03's script fades.
const PANE = 1;

// [rc4l] WDI01's windows are this: the map bake took the middle texture and drew it solid, ignoring the linedef's alpha.
function translucentMidMap(alpha) {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, (edge) => ({ side: { texturemiddle: edge === "east" ? "COMPBLUE" : "STARTAN2" } }));
  m.block(480, 64, 544, 448, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, room, (edge) => (edge === "west" ? { texturemiddle: "BRICK1" } : {}), () => ({}),
    (edge) => (edge === "west" ? { alpha, id: PANE } : {}));
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  return m;
}

// [Doruk-Aksoy] Ten tics in, after the level's walls are baked, TranslucentLine takes the pane to the alpha given (0 to 255).
const fadeTo = (amount) => acs0([PCD.DELAYDIRECT, 10, PCD.LSPEC3DIRECT, SPECIAL.TranslucentLine, PANE, amount, 0, PCD.TERMINATE]);

export function buildTranslucentMidWad() {
  return wad([...mapLumps("MAP01", translucentMidMap(0.5)), ...mapLumps("MAP02", translucentMidMap(0)),
    ...mapLumps("MAP03", translucentMidMap(0.5), { behavior: fadeTo(0) }), ...mapLumps("MAP04", translucentMidMap(1), { behavior: fadeTo(128) })]);
}

// [rc4l] Facing the pane square on, and across it at an angle.
export const VANTAGES = [
  { name: "square", at: { x: 128, y: 256, z: 0, angle: 0, pitch: 0 } },
  { name: "angled", at: { x: 160, y: 96, z: 0, angle: 30, pitch: 0 } },
];

// [rc4l] The middle of the frame, where the pane hangs in front of the blue wall.
const PANE_BOX = { pane: { box: [0.3, 0.2, 0.7, 0.6], ceiling: 2 } };
export const BOXES = { MAP01: PANE_BOX, MAP02: PANE_BOX, MAP03: PANE_BOX, MAP04: PANE_BOX };

runScenarioIfMain(import.meta.url, () => ({ name: "translucentmid", wad: buildTranslucentMidWad(), maps: ["MAP01", "MAP02", "MAP03", "MAP04"],
  vantages: VANTAGES, boxes: BOXES }));
