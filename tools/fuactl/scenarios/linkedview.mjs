// [Doruk-Aksoy] Linked portals seen, UZDoom against ours: exit 0 when a linked ceiling, floor and wall window show the rooms past them, a thing standing in one shows on both its sides (MAP01), a light shines on through both (MAP02) and a mirror in the lower room is seen from above (MAP03), as UZDoom draws them.
//
// usage:  node scenarios/linkedview.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain } from "../src/template.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { linkedGate, linkLine, linkPlanes } from "./linkedplay.mjs";

export const DX = 4096, SIDE_Y = 2048, PLANE_Z = 128, HANGING = 20001;
const WINDOW = [128, 384], IDS = [1, 2], TAGS = [11, 12];
const LOWER = { heightfloor: 0, heightceiling: PLANE_Z, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", id: TAGS[0] };
// [Doruk-Aksoy] No gravity, or the player would be gone through the open floor before the picture is taken.
const UPPER = { gravity: 0, heightfloor: PLANE_Z, heightceiling: 384, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", id: TAGS[1] };
const BESIDE = { heightfloor: 0, heightceiling: PLANE_Z, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1" };

// [Doruk-Aksoy] A tall pillar that stays where it hangs.
export const DECORATE = `actor FuaHanging : TechPillar ${HANGING}\n{\n\t+NOGRAVITY\n}\n`;

// [Doruk-Aksoy] A lower room, one on its ceiling and one past its east wall's window; each wall a texture of its own.
export function buildLinkedViewMap({ lightlevel, dark, mirror }) {
  const m = new UdmfMap(), links = linkPlanes(...TAGS);
  const walled = (texturemiddle, lines, split, [x, y]) => (sector) => {
    const [a, b] = WINDOW.map((v) => y + v), side = { texturemiddle };
    for (const [name, ...e] of [["west", x, y, x, y + 512], ["north", x, y + 512, x + 512, y + 512], ["east", x + 512, y + 512, x + 512, y], ["south", x + 512, y, x, y]]) {
      if (name !== split?.edge) { m.wall(...e, sector, side, lines[name] ?? {}); continue; }
      const px = e[0], ends = name === "east" ? [y + 512, b, a, y] : [y, a, b, y + 512];
      for (const i of [0, 2]) m.wall(px, ends[i], px, ends[i + 1], sector, side, lines[name] ?? {});
      linkedGate(m, px, ends[1], ends[2], sector, side, split.line, { ...BESIDE, lightlevel });
    }
  };
  walled("STARTAN2", { ...links.lower, ...(mirror ? { north: { special: SPECIAL.Line_Mirror } } : {}) }, { edge: "east", line: linkLine(...IDS) }, [0, 0])(m.sector({ ...LOWER, lightlevel }));
  walled("BRICK1", links.upper, null, [DX, 0])(m.sector({ ...UPPER, lightlevel }));
  walled("COMPBLUE", {}, { edge: "west", line: linkLine(IDS[1], IDS[0]) }, [DX, SIDE_Y])(m.sector({ ...BESIDE, lightlevel }));
  m.thing({ x: 64, y: 256, angle: 0, type: 1 });
  const light = (x, y, height, color) => m.thing({ x, y, height, angle: 0, type: THING.PointLight, arg0: color[0], arg1: color[1], arg2: color[2], arg3: 200 });
  if (dark) {
    light(DX + 256, 320, 24, [255, 64, 0]);
    light(DX + 48, SIDE_Y + 200, 48, [0, 96, 255]);
  } else {
    m.thing({ x: 256, y: 320, height: 64, angle: 0, type: HANGING });
    m.thing({ x: 508, y: 200, angle: 0, type: THING.TechPillar });
  }
  return m;
}

export function buildLinkedViewWad() {
  return wad([{ name: "DECORATE", data: DECORATE }, ...mapLumps("MAP01", buildLinkedViewMap({ lightlevel: 192 })), ...mapLumps("MAP02", buildLinkedViewMap({ lightlevel: 96, dark: true })), ...mapLumps("MAP03", buildLinkedViewMap({ lightlevel: 192, mirror: true }))]);
}

// [Doruk-Aksoy] From the lower room up through its ceiling and out of its window, and back from each of the others.
export const VANTAGES = [
  { name: "up", at: { x: 96, y: 128, z: 0, angle: 50, pitch: -35 } },
  { name: "window", at: { x: 128, y: 256, z: 0, angle: 0, pitch: 0 } },
  { name: "down", at: { x: DX + 96, y: 128, z: PLANE_Z, angle: 50, pitch: 40 } },
  { name: "back", at: { x: DX + 320, y: SIDE_Y + 300, z: 0, angle: 190, pitch: 0 } },
];
const SCENE = { scene: { box: [0.05, 0.05, 0.95, 0.65], ceiling: 3 } };
export const BOXES = { MAP01: SCENE, MAP02: SCENE, MAP03: SCENE };

runScenarioIfMain(import.meta.url, () => ({ name: "linkedview", wad: buildLinkedViewWad(), maps: ["MAP01", "MAP02", "MAP03"], vantages: VANTAGES, boxes: BOXES }));
