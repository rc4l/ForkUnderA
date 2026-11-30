// [Doruk-Aksoy] Roll pivot parity with UZDoom: a four-colour sprite floating unrolled, rolled a quarter turn about its origin (UZDoom's default) and about its middle (+ROLLCENTER),
// each rolled one read by its quarters' colours and by how far its middle sits below the unrolled one's, in the unrolled one's heights.
// usage: node uzdoom/rollparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { quadPicture, colourOf, spriteSpans, quarters } from "./flipparity.mjs";

// [Doruk-Aksoy] The actors left to right, the first unrolled for the others to be measured against.
export const ACTORS = [
  { cls: "ZxRollNone", flags: [], roll: 0 },
  { cls: "ZxRollOrigin", flags: ["ROLLSPRITE"], roll: 90 },
  { cls: "ZxRollCentre", flags: ["ROLLSPRITE", "ROLLCENTER"], roll: 90 },
];
const XS = [352, 576, 800];

export function buildRollPk3() {
  // [Doruk-Aksoy] A one-tic first state, since a spawned actor skips its first state's action.
  const decorate = ACTORS.map((a, i) => [`actor ${a.cls} ${20290 + i}`, "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION",
    ...a.flags.map((f) => `\t+${f}`), "\tStates", "\t{", "\tSpawn:", "\t\tZXQD A 1", `\t\tZXQD A -1 A_SetRoll(${a.roll})`, "\t\tStop", "\t}", "}"].join("\n")).join("\n") + "\n";
  const m = new UdmfMap();
  m.room(0, 0, 1152, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  ACTORS.forEach((a, i) => m.thing({ x: XS[i], y: 640, angle: 90, type: 20290 + i, height: 80 }));
  m.thing({ x: 576, y: 128, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: decorate },
    { name: "sprites/ZXQDA0.png", data: quadPicture() },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] The rows a sprite over columns x0..x1 covers between the top eighth (our PAUSE banner) and the status bar, its top and bottom.
export function rows(img, [x0, x1]) {
  let top = Infinity, bottom = -Infinity;
  for (let y = Math.floor(img.h * 0.125); y < img.h * 0.8; y++) for (let x = x0; x < x1; x++) if (colourOf(px(img, x, y)) !== null) { top = Math.min(top, y); bottom = Math.max(bottom, y); }
  return { top, bottom, mid: (top + bottom) / 2, h: bottom - top + 1 };
}

// [Doruk-Aksoy] Each rolled sprite's quarters and its middle's drop below the unrolled one's, in the unrolled one's heights, or why the picture cannot be read.
export function readRolls(img) {
  const spans = spriteSpans(img);
  if (spans.length !== ACTORS.length) return { fault: `${spans.length} sprites, not ${ACTORS.length}: ${JSON.stringify(spans)}` };
  const ref = rows(img, spans[0]);
  return { rolls: spans.slice(1).map((s) => ({ quarters: quarters(img, s), drop: (rows(img, s).mid - ref.mid) / ref.h })) };
}

// [Doruk-Aksoy] Each rolled actor whose quarters differ from UZDoom's or whose drop is more than `tol` from it.
export function judgeRolls(uz, ours, tol = 0.08) {
  return ACTORS.slice(1).flatMap((a, i) => {
    const u = uz[i], o = ours[i];
    const faults = [];
    if (u.quarters !== o.quarters) faults.push(`${a.cls} reads ${o.quarters}, UZDoom ${u.quarters}`);
    if (Math.abs(u.drop - o.drop) > tol) faults.push(`${a.cls} drops ${o.drop.toFixed(2)}, UZDoom ${u.drop.toFixed(2)}`);
    return faults;
  });
}

const show = (r) => r.rolls.map((x) => `${x.quarters} ${x.drop.toFixed(2)}`).join(" | ");

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "rollparity-"));
  const file = path.join(out, "rollparity.pk3");
  fs.writeFileSync(file, buildRollPk3());
  // [Doruk-Aksoy] UZDoom's OpenGL now and then shows the room without its sprites, so a picture it cannot read is taken again.
  let uz = null, uzShot = null;
  for (let i = 1; i <= 3 && !(uz && !uz.fault); i++) {
    uzShot = uzdoomShot(file, "MAP01", path.join(out, `try${i}`), parityUzdoomBackend(args));
    uz = readRolls(decodePNG(uzShot));
  }
  if (uz.fault) { console.log(`UZDoom: ${uz.fault} (${uzShot})`); return 2; }
  console.log(`${"UZDoom".padEnd(8)} ${show(uz)}`);
  let failed = 0;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: "rollparity", api });
    const ours = readRolls(decodePNG(shot));
    const faults = ours.fault ? [ours.fault] : judgeRolls(uz.rolls, ours.rolls);
    if (!ours.fault) console.log(`${api.padEnd(8)} ${show(ours)}`);
    console.log(faults.length ? `FAIL ${api}: ${faults.join("; ")} (${shot})` : `PASS ${api}: both rolls as UZDoom's`);
    failed += faults.length ? 1 : 0;
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
