// [Doruk-Aksoy] CameraFOV parity with UZDoom: a camera actor of CameraFOV 45 makes itself every player's camera and looks at a magenta block, whose width is read
// [Doruk-Aksoy] off the picture as a share of its width; ours must match UZDoom's, and a camera of the default 90 draws the block about 2.4 times narrower.
// usage: node uzdoom/camerafovparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { COLOURS } from "./flipparity.mjs";
import { hueOf } from "./althudiconparity.mjs";

const W = 64, H = 64;
const solid = (rgb) => { const b = Buffer.alloc(W * H * 3); for (let i = 0; i < W * H; i++) b.set(rgb, i * 3); return encodePNG(W, H, b, { grab: [W / 2, H] }); };

export const CAMERA_TID = 7;
// [Doruk-Aksoy] Each map: the camera's FOV, or null for the default 90.
export const MAPS = { MAP01: 45, MAP02: null };

// [Doruk-Aksoy] A camera class per map, which turns every player's view to itself a tic in.
export const cameraDef = (map, fov, num) => [`actor ZxFovCam${map} ${num}`, "{", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tHeight 8",
  ...(fov === null ? [] : [`\tCameraFOV ${fov}`]), "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 1", `\t\tTNT1 A 0 ChangeCamera(${CAMERA_TID}, 1, 0)`, "\t\tTNT1 A -1", "\t\tStop", "\t}", "}"].join("\n");

export const TARGET = ["actor ZxFovTarget 20311", "{", "\tRadius 32", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tStates", "\t{", "\tSpawn:", "\t\tZXFT A -1", "\t\tStop", "\t}", "}"].join("\n");

export function buildMap(camType) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  m.thing({ x: 512, y: 128, height: 32, angle: 90, type: camType, id: CAMERA_TID });
  m.thing({ x: 512, y: 640, angle: 270, type: 20311 });
  m.thing({ x: 128, y: 900, angle: 0, type: 1 });
  return m;
}

const camNum = (i) => 20312 + i;
export function buildCameraFovPk3() {
  const maps = Object.entries(MAPS);
  return pk3([
    ...maps.map(([map], i) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(camNum(i)))) })),
    { name: "decorate.txt", data: [TARGET, ...maps.map(([map, fov], i) => cameraDef(map, fov, camNum(i)))].join("\n") + "\n" },
    { name: "sprites/ZXFTA0.png", data: solid(COLOURS.M) },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] The magenta block's widest row as a share of the picture's width, or 0 when none shows.
export function blockWidth(img) {
  let widest = 0;
  for (let y = 0; y < img.h; y++) {
    let n = 0;
    for (let x = 0; x < img.w; x++) if (hueOf(px(img, x, y)) === "M") n++;
    widest = Math.max(widest, n);
  }
  return widest / img.w;
}

// [Doruk-Aksoy] How much wider a 45-degree camera draws a thing than a 90-degree one: tan 45 over tan 22.5.
export const NARROW_RATIO = Math.tan(Math.PI / 4) / Math.tan(Math.PI / 8);

// [Doruk-Aksoy] What is wrong with one engine's two widths, or null: the narrow camera must draw the block NARROW_RATIO times wider, within 10%.
export function widthFault(narrow, wide) {
  if (!narrow || !wide) return `the block is missing (${narrow}, ${wide})`;
  const ratio = narrow / wide;
  return Math.abs(ratio / NARROW_RATIO - 1) <= 0.1 ? null : `CameraFOV 45 draws the block ${ratio.toFixed(2)} times as wide as 90, not ${NARROW_RATIO.toFixed(2)}`;
}

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "camerafovparity-"));
  const file = path.join(out, "camerafovparity.pk3");
  fs.writeFileSync(file, buildCameraFovPk3());
  let failed = 0;
  const judge = (who, [narrow, wide], uz) => {
    const fault = widthFault(narrow, wide) || (uz && Math.abs(narrow / uz[0] - 1) > 0.1 ? `the narrow camera's block is ${narrow.toFixed(3)} wide, UZDoom's ${uz[0].toFixed(3)}` : null);
    console.log(`  ${who.padEnd(8)} CameraFOV 45 ${narrow.toFixed(3)}, 90 ${wide.toFixed(3)}  ${fault ? `WRONG: ${fault}` : "ok"}`);
    failed += fault ? 1 : 0;
  };
  console.log("CameraFOV sets the FOV a player sees a camera actor with");
  const uz = Object.keys(MAPS).map((map) => blockWidth(decodePNG(uzdoomShot(file, map, out, parityUzdoomBackend(args)))));
  judge("UZDoom", uz, null);
  for (const api of parityApis(args)) {
    const ours = [];
    for (const map of Object.keys(MAPS)) ours.push(blockWidth(decodePNG(await oursShot(file, map, { port, minTic: 35, tag: "camerafov", api }))));
    judge(api, ours, uz);
  }
  console.log(`${failed ? "FAIL" : "PASS"}: ${failed} wrong; shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
