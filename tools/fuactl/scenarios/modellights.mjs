// [Doruk-Aksoy] Per-pixel model lights (uzdoom@62afe5f0 hw_GetDynModelLight): a grey OBJ cube with a red light off its east face, seen from the west in MAP01 and the east in MAP02, and a wide cube (radius 32) facing a light past a solid wall in MAP03 and the same light on its side in MAP04, on Vulkan and OpenGL: exit 0 when lit faces are red and the far face and the walled-off one take none of it, as UZDoom draws them.
//
// usage:  node scenarios/modellights.mjs              ours (fuactl scenarios runs it on Vulkan, then OpenGL)
//         node scenarios/modellights.mjs --uzdoom     UZDoom (FUACTL_UZDOOM, --uzdoom-backend gl or vulkan): the same pk3's pictures
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { runUzdoom, newestPng, parityUzdoomBackend, matchedCvars, PARITY_SIZE } from "../src/uzdoom.mjs";
import { THING } from "../src/doomnums.mjs";
import { captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { tempDir } from "../src/tempdir.mjs";

const HALF = 32, HEIGHT = 64, AT = { x: 512, y: 256 };

// [Doruk-Aksoy] A cube `half` wide each way and `height` tall, Y up as OBJ has it, each face wound counter-clockwise from outside with its own `vn`.
export function cubeObj(half = HALF, height = HEIGHT) {
  const faces = [
    { n: [1, 0, 0], c: [[half, 0, -half], [half, height, -half], [half, height, half], [half, 0, half]] },
    { n: [-1, 0, 0], c: [[-half, 0, half], [-half, height, half], [-half, height, -half], [-half, 0, -half]] },
    { n: [0, 1, 0], c: [[-half, height, -half], [-half, height, half], [half, height, half], [half, height, -half]] },
    { n: [0, -1, 0], c: [[-half, 0, half], [-half, 0, -half], [half, 0, -half], [half, 0, half]] },
    { n: [0, 0, 1], c: [[half, 0, half], [half, height, half], [-half, height, half], [-half, 0, half]] },
    { n: [0, 0, -1], c: [[-half, 0, -half], [-half, height, -half], [half, height, -half], [half, 0, -half]] },
  ];
  const lines = ["o cube", "vt 0 0", "vt 1 0", "vt 1 1", "vt 0 1", "usemtl ZXGREY"];
  faces.forEach((f, i) => {
    for (const c of f.c) lines.push(`v ${c.join(" ")}`);
    lines.push(`vn ${f.n.join(" ")}`);
    const v = i * 4;
    lines.push(`f ${[1, 2, 3, 4].map((k, j) => `${v + k}/${[1, 4, 3, 2][j]}/${i + 1}`).join(" ")}`);
  });
  return lines.join("\n") + "\n";
}

// [Doruk-Aksoy] Each face's winding against its normal: positive when counter-clockwise from outside.
export function faceFacing(obj) {
  const v = [], n = [], out = [];
  for (const line of obj.split("\n")) {
    const w = line.trim().split(/\s+/);
    if (w[0] === "v") v.push(w.slice(1).map(Number));
    else if (w[0] === "vn") n.push(w.slice(1).map(Number));
    else if (w[0] === "f") {
      const idx = w.slice(1).map((s) => s.split("/").map(Number));
      const [a, b, c] = idx.slice(0, 3).map((i) => v[i[0] - 1]);
      const e1 = b.map((x, k) => x - a[k]), e2 = c.map((x, k) => x - a[k]);
      const cross = [e1[1] * e2[2] - e1[2] * e2[1], e1[2] * e2[0] - e1[0] * e2[2], e1[0] * e2[1] - e1[1] * e2[0]];
      const fn = n[idx[0][2] - 1];
      out.push(cross[0] * fn[0] + cross[1] * fn[1] + cross[2] * fn[2]);
    }
  }
  return out;
}

const grey = () => { const px = Buffer.alloc(16 * 16 * 3, 160); return encodePNG(16, 16, px); };

// [Doruk-Aksoy] A room at light 128 with the cube in its middle and a red light 56 units off its east face; the player looks at its west face in MAP01 and its east face in MAP02.
function room(map, eastView) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 128 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ ...AT, angle: 0, type: 20300 });
  m.thing({ x: AT.x + HALF + 56, y: AT.y, height: HEIGHT / 2, type: THING.PointLight, arg0: 255, arg1: 0, arg2: 0, arg3: 160 });
  m.thing(eastView ? { x: 800, y: AT.y, angle: 180, type: 1 } : { x: 224, y: AT.y, angle: 0, type: 1 });
  return wad(mapLumps(map, m));
}

// [Doruk-Aksoy] A wide cube (radius 32, which UZDoom lights from the subsectors its circle walks) 80 units west of a solid wall, the player between them looking at its east face; the red light 128 from that face, past the wall in a sealed room (MAP03), or on this side (MAP04).
export const WIDE = { x: 400, y: 256 };
function wideRoom(map, behindWall) {
  const m = new UdmfMap();
  const floor = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 128 };
  m.room(0, 0, 512, 512, floor, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.room(528, 0, 1040, 512, floor, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ ...WIDE, angle: 0, type: 20301 });
  m.thing({ x: behindWall ? 560 : 472, y: WIDE.y, height: HEIGHT / 2, type: THING.PointLight, arg0: 255, arg1: 0, arg2: 0, arg3: 160 });
  m.thing({ x: 490, y: WIDE.y, angle: 180, type: 1 });
  return wad(mapLumps(map, m));
}

const cubeActor = (name, num, radius) => `Actor ${name} ${num}\n{\n  Radius ${radius}\n  Height 64\n  +NOGRAVITY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    ELEC A -1\n    Stop\n  }\n}\n`;
const cubeModel = (name) => `Model ${name}\n{\n  Path "models/"\n  Model 0 "zxcube.obj"\n  Scale 1.0 1.0 1.0\n  FrameIndex ELEC A 0 0\n}\n`;

export function buildModelLightsPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: room("MAP01", false) },
    { name: "maps/MAP02.wad", data: room("MAP02", true) },
    { name: "maps/MAP03.wad", data: wideRoom("MAP03", true) },
    { name: "maps/MAP04.wad", data: wideRoom("MAP04", false) },
    { name: "decorate.txt", data: cubeActor("ZXLitCube", 20300, 16) + cubeActor("ZXWideCube", 20301, 32) },
    { name: "modeldef.txt", data: cubeModel("ZXLitCube") + cubeModel("ZXWideCube") },
    { name: "models/zxcube.obj", data: cubeObj() },
    { name: "textures/ZXGREY.png", data: grey() },
  ]);
}

// [Doruk-Aksoy] The middle of the face the player looks at, and how much redder than green it reads there.
export const FACE_BOX = [0.47, 0.46, 0.53, 0.54];
export const LIT_RED = 25, DARK_RED = 8;

export function redExcess(p, box = FACE_BOX) {
  let sum = 0, n = 0;
  for (let y = Math.floor(p.h * box[1]); y < Math.ceil(p.h * box[3]); y++)
    for (let x = Math.floor(p.w * box[0]); x < Math.ceil(p.w * box[2]); x++) {
      const i = (y * p.w + x) * p.channels;
      sum += p.data[i] - p.data[i + 1];
      n++;
    }
  return n ? sum / n : 0;
}

// [Doruk-Aksoy] What each map's face must show: MAP01 the far face and MAP03 the face toward a light past a wall take none of it; MAP02 and MAP04 are lit, or nothing was lit at all.
export const DARK_MAPS = { MAP01: "far face", MAP03: "face toward the light past the wall" };
export const MAPS = ["MAP01", "MAP02", "MAP03", "MAP04"];

export function judgeFace(label, map, excess) {
  const dark = DARK_MAPS[map];
  const ok = dark ? excess < DARK_RED : excess > LIT_RED;
  const what = dark ? `${dark} ${excess.toFixed(1)} redder than green, under ${DARK_RED} wanted` : `lit face ${excess.toFixed(1)} redder than green, over ${LIT_RED} wanted`;
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${what}`, failed: ok ? 0 : 1 };
}

export const VIEW = ["r_drawplayersprites 0", "crosshair 0"];

// [Doruk-Aksoy] Each side's settings as cvar lines, both engines pinned to the same light and fog modes, filtering and framing (matchedCvars), so a lit face reads alike.
export const matchedLines = (side) => Object.entries(matchedCvars(side)).map(([k, v]) => `${k} ${v}`);

export async function judgeLaunch(c, inst, label) {
  const map = String(label).split(" ")[0];
  for (const line of [...VIEW, ...matchedLines("ours")]) await cap.exec(c, line);
  await cap.waitTics(c, 35);
  const shot = await captureVulkan(c, path.join(os.tmpdir(), `fua-modellights-${String(label).replace(/\s+/g, "-")}.png`));
  if (!shot) return { line: `FAIL ${label}: no picture was taken`, failed: 1 };
  return judgeFace(label, map, redExcess(decodePNG(shot)));
}

export const SIDES = [{ name: "vk" }];

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = tempDir("modellights-uzdoom-");
  const pk3File = path.join(dir, "modellights.pk3");
  fs.writeFileSync(pk3File, buildModelLightsPk3());
  const backend = parityUzdoomBackend(process.argv);
  let failed = 0;
  for (const map of MAPS) {
    const at = path.join(dir, map);
    fs.mkdirSync(at);
    runUzdoom({ pk3: pk3File, map, chain: `wait 35;${[...VIEW, ...matchedLines("uzdoom")].join(";")};wait 5;screenshot;wait 35;quit`, dir: at, backend });
    const png = newestPng(at);
    const r = png ? judgeFace(`${map} UZDoom ${backend}`, map, redExcess(decodePNG(png))) : { line: `FAIL ${map} UZDoom ${backend}: no picture`, failed: 1 };
    console.log(r.line);
    failed += r.failed;
  }
  console.log(dir);
  process.exit(failed ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "modellights", wad: buildModelLightsPk3(), maps: MAPS, sides: SIDES, judgeLaunch,
    size: [PARITY_SIZE.width, PARITY_SIZE.height] }), compareEachLaunch);
}
