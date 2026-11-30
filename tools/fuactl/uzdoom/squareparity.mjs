// [Doruk-Aksoy] Square pixel parity with UZDoom: flipparity's four-colour sprite plain, +SQUAREPIXELS, rolled level and a quarter turn, each with and without +STRETCHPIXELS,
// each read by its quarters' colours and by its width and height on screen over the plain one's, which UZDoom changes by the map's pixel stretch (uzdoom@7ef6fa97, 586e8995, 5895f9b1, fa467073).
// usage: node uzdoom/squareparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { quadPicture, spriteSpans, quarters } from "./flipparity.mjs";
import { rows } from "./rollparity.mjs";

// [Doruk-Aksoy] The actors left to right, the first plain for the others to be measured against; a roll turns about the middle so every sprite stays at one height.
export const ACTORS = [
  { cls: "ZxSqPlain", flags: [], roll: 0 },
  { cls: "ZxSqSquare", flags: ["SQUAREPIXELS"], roll: 0 },
  { cls: "ZxSqSquareStretch", flags: ["SQUAREPIXELS", "STRETCHPIXELS"], roll: 0 },
  { cls: "ZxSqRoll", flags: ["ROLLSPRITE", "ROLLCENTER"], roll: 0 },
  { cls: "ZxSqRollStretch", flags: ["ROLLSPRITE", "ROLLCENTER", "STRETCHPIXELS"], roll: 0 },
  { cls: "ZxSqRollQuarter", flags: ["ROLLSPRITE", "ROLLCENTER"], roll: 90 },
];
const XS = [176, 336, 496, 656, 816, 976];

export function buildSquarePk3() {
  // [Doruk-Aksoy] A one-tic first state, since a spawned actor skips its first state's action.
  const decorate = ACTORS.map((a, i) => [`actor ${a.cls} ${20300 + i}`, "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION",
    ...a.flags.map((f) => `\t+${f}`), "\tStates", "\t{", "\tSpawn:", "\t\tZXQD A 1", `\t\tZXQD A -1 A_SetRoll(${a.roll})`, "\t\tStop", "\t}", "}"].join("\n")).join("\n") + "\n";
  const m = new UdmfMap();
  m.room(0, 0, 1152, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  ACTORS.forEach((a, i) => m.thing({ x: XS[i], y: 640, angle: 90, type: 20300 + i, height: 80 }));
  m.thing({ x: 576, y: 128, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: decorate },
    { name: "sprites/ZXQDA0.png", data: quadPicture() },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] Each sprite after the plain one, its quarters and its width and height over the plain one's, or why the picture cannot be read.
export function readSquares(img) {
  const spans = spriteSpans(img);
  if (spans.length !== ACTORS.length) return { fault: `${spans.length} sprites, not ${ACTORS.length}: ${JSON.stringify(spans)}` };
  const ref = rows(img, spans[0]), refW = spans[0][1] - spans[0][0];
  return { sprites: spans.slice(1).map((s) => ({ quarters: quarters(img, s), w: (s[1] - s[0]) / refW, h: rows(img, s).h / ref.h })) };
}

// [Doruk-Aksoy] Each actor whose quarters differ from UZDoom's or whose width or height over the plain one's is more than `tol` from it.
export function judgeSquares(uz, ours, tol = 0.04) {
  return ACTORS.slice(1).flatMap((a, i) => {
    const u = uz[i], o = ours[i];
    const faults = [];
    if (u.quarters !== o.quarters) faults.push(`${a.cls} reads ${o.quarters}, UZDoom ${u.quarters}`);
    for (const k of ["w", "h"]) if (Math.abs(u[k] - o[k]) > tol) faults.push(`${a.cls} ${k} ${o[k].toFixed(3)}, UZDoom ${u[k].toFixed(3)}`);
    return faults;
  });
}

const show = (r) => r.sprites.map((x) => `${x.quarters} ${x.w.toFixed(3)}x${x.h.toFixed(3)}`).join(" | ");

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "squareparity-"));
  const file = path.join(out, "squareparity.pk3");
  fs.writeFileSync(file, buildSquarePk3());
  // [Doruk-Aksoy] UZDoom's OpenGL now and then shows the room without its sprites, so a picture it cannot read is taken again.
  let uz = null, uzShot = null;
  for (let i = 1; i <= 3 && !(uz && !uz.fault); i++) {
    uzShot = uzdoomShot(file, "MAP01", path.join(out, `try${i}`), parityUzdoomBackend(args));
    uz = readSquares(decodePNG(uzShot));
  }
  if (uz.fault) { console.log(`UZDoom: ${uz.fault} (${uzShot})`); return 2; }
  console.log(`${"UZDoom".padEnd(8)} ${show(uz)}`);
  let failed = 0;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: "squareparity", api });
    const ours = readSquares(decodePNG(shot));
    const faults = ours.fault ? [ours.fault] : judgeSquares(uz.sprites, ours.sprites);
    if (!ours.fault) console.log(`${api.padEnd(8)} ${show(ours)}`);
    console.log(faults.length ? `FAIL ${api}: ${faults.join("; ")} (${shot})` : `PASS ${api}: every sprite's shape as UZDoom's`);
    failed += faults.length ? 1 : 0;
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
