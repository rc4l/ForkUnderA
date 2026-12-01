// [Doruk-Aksoy] Face-camera parity with UZDoom: five four-colour sprites in a row 512 ahead, read by each one's width over the middle one's, which a sprite
// turned to face the camera at bearing b draws 1 / cos b wider than one square to the view; with the setting off, on, and on with actors' flags ignored
// (uzdoom@b3207871, 3caa6247, b4d5c7d6, 102c467d, 2b56800d).
// usage: node uzdoom/faceparity.mjs [--port 7873] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan] [--ours-cvar k=v,...] [--no-flags]   (FUACTL_ENGINE picks our binary; --no-flags for a build without them)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { quadPicture, spriteSpans } from "./flipparity.mjs";

// [Doruk-Aksoy] Left to right; the middle one, dead ahead, is what the others are measured against.
export const ACTORS = [
  { cls: "ZxFaceFlag", flags: ["BILLBOARDFACECAMERA"], x: 176 },
  { cls: "ZxFaceNoFlag", flags: ["BILLBOARDNOFACECAMERA"], x: 256 },
  { cls: "ZxFaceMiddle", flags: [], x: 576 },
  { cls: "ZxFacePlain", flags: [], x: 896 },
  { cls: "ZxFaceFlag2", flags: ["BILLBOARDFACECAMERA"], x: 976 },
];
export const REFERENCE = 2;

// [Doruk-Aksoy] Each run's settings, named as each engine names them.
export const RUNS = [
  { name: "setting off", ours: {}, uzdoom: {} },
  { name: "setting on", ours: { r_billboard_faces_camera: 1 }, uzdoom: { gl_billboard_faces_camera: 1 } },
  { name: "on, flags ignored", ours: { r_billboard_faces_camera: 1, r_force_cambbpref: 1 }, uzdoom: { gl_billboard_faces_camera: 1, hw_force_cambbpref: 1 } },
];

// [Doruk-Aksoy] The pk3; `flags: false` leaves the face-camera flags out, for a build that predates them.
export function buildFacePk3({ flags = true } = {}) {
  const decorate = ACTORS.map((a, i) => [`actor ${a.cls} ${20310 + i}`, "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION",
    ...(flags ? a.flags.map((f) => `\t+${f}`) : []), "\tStates", "\t{", "\tSpawn:", "\t\tZXQD A -1", "\t\tStop", "\t}", "}"].join("\n")).join("\n") + "\n";
  const m = new UdmfMap();
  m.room(0, 0, 1152, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  ACTORS.forEach((a, i) => m.thing({ x: a.x, y: 640, angle: 90, type: 20310 + i, height: 80 }));
  m.thing({ x: 576, y: 128, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: decorate },
    { name: "sprites/ZXQDA0.png", data: quadPicture() },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] Each sprite's width over the middle one's, or why the picture cannot be read.
export function readFaces(img) {
  const spans = spriteSpans(img, 4);
  if (spans.length !== ACTORS.length) return { fault: `${spans.length} sprites, not ${ACTORS.length}: ${JSON.stringify(spans)}` };
  const ref = spans[REFERENCE][1] - spans[REFERENCE][0];
  return { widths: spans.map((s) => (s[1] - s[0]) / ref) };
}

// [Doruk-Aksoy] Each sprite whose width over the middle one's is more than `tol` from UZDoom's.
export function judgeFaces(uz, ours, tol = 0.04) {
  return ACTORS.flatMap((a, i) => (Math.abs(uz[i] - ours[i]) > tol ? [`${a.cls} ${ours[i].toFixed(3)}, UZDoom ${uz[i].toFixed(3)}`] : []));
}

const show = (w) => w.map((x) => x.toFixed(3)).join(" ");

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const { parseCvarFlag } = await import("../src/shot.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7873;
  // [Doruk-Aksoy] Settings of ours on every run, such as fua_dg_gpuview to draw only the GPU's sprites or only the CPU's.
  const oursExtra = parseCvarFlag(flag("--ours-cvar")) || {};
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "faceparity-"));
  const file = path.join(out, "faceparity.pk3");
  fs.writeFileSync(file, buildFacePk3({ flags: !args.includes("--no-flags") }));
  let failed = 0;
  for (const [n, run] of RUNS.entries()) {
    // [Doruk-Aksoy] UZDoom's OpenGL now and then shows the room without its sprites, so a picture it cannot read is taken again.
    let uz = null, uzShot = null;
    for (let i = 1; i <= 3 && !(uz && !uz.fault); i++) {
      uzShot = uzdoomShot(file, "MAP01", path.join(out, `run${n}-try${i}`), parityUzdoomBackend(args), run.uzdoom);
      uz = readFaces(decodePNG(uzShot));
    }
    if (uz.fault) { console.log(`UZDoom, ${run.name}: ${uz.fault} (${uzShot})`); return 2; }
    console.log(`${run.name}\n  ${"UZDoom".padEnd(8)} ${show(uz.widths)}`);
    for (const api of parityApis(args)) {
      const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: `faceparity${n}`, api, cvars: { ...run.ours, ...oursExtra } });
      const ours = readFaces(decodePNG(shot));
      const faults = ours.fault ? [ours.fault] : judgeFaces(uz.widths, ours.widths);
      if (!ours.fault) console.log(`  ${api.padEnd(8)} ${show(ours.widths)}`);
      console.log(faults.length ? `  FAIL ${api}: ${faults.join("; ")} (${shot})` : `  PASS ${api}: every sprite as wide as UZDoom's`);
      failed += faults.length ? 1 : 0;
    }
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
