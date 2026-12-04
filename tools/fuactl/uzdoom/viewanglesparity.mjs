// [Doruk-Aksoy] A_SetViewAngle, A_SetViewPitch, A_SetViewRoll and ABSVIEWANGLES parity with UZDoom: a camera actor per map makes itself every player's camera and
// [Doruk-Aksoy] turns its view, and a magenta block off to one side is read by how far its middle moves from the unturned map's, which must be UZDoom's on every API asked for.
// usage: node uzdoom/viewanglesparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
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
// [Doruk-Aksoy] Each map: the camera's flags and actions, the first leaving the view alone for the others to move the block from.
export const MAPS = {
  MAP01: { flags: [], actions: [] },
  MAP02: { flags: [], actions: ["A_SetViewAngle(10)"] },
  MAP03: { flags: [], actions: ["A_SetViewPitch(10)"] },
  MAP04: { flags: [], actions: ["A_SetViewRoll(15)"] },
  // [Doruk-Aksoy] The camera faces 90, so an absolute 100 turns it as a relative 10 would, and its own pitch of 0 stays.
  MAP05: { flags: ["ABSVIEWANGLES"], actions: ["A_SetViewAngle(100)", "A_SetViewPitch(-8)"] },
};

// [Doruk-Aksoy] A camera class per map, which turns every player's view to itself a tic in and then sets its view angles.
export const cameraDef = (map, { flags, actions }, num) => [`actor ZxViewCam${map} ${num}`, "{", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tHeight 8",
  ...flags.map((f) => `\t+${f}`), "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 1", `\t\tTNT1 A 0 ChangeCamera(${CAMERA_TID}, 1, 0)`,
  ...actions.map((a) => `\t\tTNT1 A 0 ${a}`), "\t\tTNT1 A -1", "\t\tStop", "\t}", "}"].join("\n");

export const TARGET = ["actor ZxViewTarget 20380", "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tStates", "\t{", "\tSpawn:", "\t\tZXVT A -1", "\t\tStop", "\t}", "}"].join("\n");

// [Doruk-Aksoy] The block stands right of the camera's line of sight, so a roll about the picture's middle moves it too.
export function buildMap(camType) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  m.thing({ x: 512, y: 128, height: 32, angle: 90, type: camType, id: CAMERA_TID });
  m.thing({ x: 672, y: 640, angle: 270, type: 20380 });
  m.thing({ x: 128, y: 900, angle: 0, type: 1 });
  return m;
}

const camNum = (i) => 20381 + i;
export function buildViewAnglesPk3() {
  const maps = Object.entries(MAPS);
  return pk3([
    ...maps.map(([map], i) => ({ name: `maps/${map}.wad`, data: wad(mapLumps(map, buildMap(camNum(i)))) })),
    { name: "decorate.txt", data: [TARGET, ...maps.map(([map, cam], i) => cameraDef(map, cam, camNum(i)))].join("\n") + "\n" },
    { name: "sprites/ZXVTA0.png", data: solid(COLOURS.M) },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] The magenta block's middle as shares of the picture's width and height, or null when none shows.
export function blockMiddle(img) {
  let n = 0, sx = 0, sy = 0;
  for (let y = 0; y < img.h; y++) for (let x = 0; x < img.w; x++) if (hueOf(px(img, x, y)) === "M") { n++; sx += x; sy += y; }
  return n ? { x: sx / n / img.w, y: sy / n / img.h } : null;
}

// [Doruk-Aksoy] What is wrong with one map's block, or null: its move off MAP01's must be within `tol` of UZDoom's, since a camera's eye height differs a little between the engines.
export function moveFault(map, ours, uz, oursStill, uzStill, tol = 0.004) {
  if (!ours || !uz || !oursStill || !uzStill) return `${map}'s block is missing (ours ${JSON.stringify(ours)}, UZDoom ${JSON.stringify(uz)})`;
  const o = { x: ours.x - oursStill.x, y: ours.y - oursStill.y }, u = { x: uz.x - uzStill.x, y: uz.y - uzStill.y };
  if (Math.abs(o.x - u.x) > tol || Math.abs(o.y - u.y) > tol) return `${map}'s block moves ${o.x.toFixed(3)}, ${o.y.toFixed(3)}, UZDoom's ${u.x.toFixed(3)}, ${u.y.toFixed(3)}`;
  if (map !== "MAP01" && Math.hypot(o.x, o.y) < 2 * tol) return `${map}'s view never turned`;
  return null;
}

const show = (p) => (p ? `${p.x.toFixed(3)},${p.y.toFixed(3)}` : "none");

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "viewanglesparity-"));
  const file = path.join(out, "viewanglesparity.pk3");
  fs.writeFileSync(file, buildViewAnglesPk3());
  const maps = Object.keys(MAPS);
  const uz = maps.map((map) => blockMiddle(decodePNG(uzdoomShot(file, map, out, parityUzdoomBackend(args)))));
  console.log(`${"UZDoom".padEnd(8)} ${uz.map(show).join(" | ")}`);
  let failed = 0;
  for (const api of parityApis(args)) {
    const ours = [];
    for (const map of maps) ours.push(blockMiddle(decodePNG(await oursShot(file, map, { port, minTic: 35, tag: "viewangles", api }))));
    const faults = maps.map((map, i) => moveFault(map, ours[i], uz[i], ours[0], uz[0])).filter(Boolean);
    console.log(`${api.padEnd(8)} ${ours.map(show).join(" | ")}`);
    console.log(faults.length ? `FAIL ${api}: ${faults.join("; ")}` : `PASS ${api}: every turned view as UZDoom's`);
    failed += faults.length ? 1 : 0;
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
