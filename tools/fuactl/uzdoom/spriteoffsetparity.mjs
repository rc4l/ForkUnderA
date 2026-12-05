// [Doruk-Aksoy] A_SpriteOffset parity with UZDoom: a four-colour sprite floating plain, shifted by A_SpriteOffset(24, 16), and shifted with FLIPSPRITEOFFSETX and with
// [Doruk-Aksoy] FLIPSPRITEOFFSETY, each read by where its middle sits in the picture, which must be UZDoom's on every API asked for.
// usage: node uzdoom/spriteoffsetparity.mjs [--port 7874] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { quadPicture, spriteSpans, quarters } from "./flipparity.mjs";
import { rows } from "./rollparity.mjs";

// [Doruk-Aksoy] The shift every shifted actor asks for: UZDoom moves +X right and +Y down, each flag turning its own axis round.
export const OFFSET = { x: 24, y: 16 };
// [Doruk-Aksoy] The actors left to right, the first unshifted.
export const ACTORS = [
  { cls: "ZxOffsetNone", flags: [], shifted: false },
  { cls: "ZxOffsetPlain", flags: [], shifted: true },
  { cls: "ZxOffsetFlipX", flags: ["FLIPSPRITEOFFSETX"], shifted: true },
  { cls: "ZxOffsetFlipY", flags: ["FLIPSPRITEOFFSETY"], shifted: true },
];
const XS = [288, 480, 672, 864];

export function buildSpriteOffsetPk3() {
  // [Doruk-Aksoy] A one-tic first state, since a spawned actor skips its first state's action.
  const decorate = ACTORS.map((a, i) => [`actor ${a.cls} ${20370 + i}`, "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION",
    ...a.flags.map((f) => `\t+${f}`), "\tStates", "\t{", "\tSpawn:", "\t\tZXQD A 1", `\t\tZXQD A -1${a.shifted ? ` A_SpriteOffset(${OFFSET.x}, ${OFFSET.y})` : ""}`, "\t\tStop", "\t}", "}"].join("\n")).join("\n") + "\n";
  const m = new UdmfMap();
  m.room(0, 0, 1152, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  ACTORS.forEach((a, i) => m.thing({ x: XS[i], y: 640, angle: 90, type: 20370 + i, height: 80 }));
  m.thing({ x: 576, y: 128, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: decorate },
    { name: "sprites/ZXQDA0.png", data: quadPicture() },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] Each sprite's quarters and middle, as shares of the picture's width and height, or why the picture cannot be read.
export function readOffsets(img) {
  const spans = spriteSpans(img);
  if (spans.length !== ACTORS.length) return { fault: `${spans.length} sprites, not ${ACTORS.length}: ${JSON.stringify(spans)}` };
  return { sprites: spans.map((s) => ({ quarters: quarters(img, s), x: (s[0] + s[1]) / 2 / img.w, y: rows(img, s).mid / img.h })) };
}

// [Doruk-Aksoy] Each actor whose quarters differ from UZDoom's or whose middle sits more than `tol` of the picture from it.
export function judgeOffsets(uz, ours, tol = 0.006) {
  return ACTORS.flatMap((a, i) => {
    const u = uz[i], o = ours[i];
    const faults = [];
    if (u.quarters !== o.quarters) faults.push(`${a.cls} reads ${o.quarters}, UZDoom ${u.quarters}`);
    if (Math.abs(u.x - o.x) > tol || Math.abs(u.y - o.y) > tol) faults.push(`${a.cls} sits at ${o.x.toFixed(3)}, ${o.y.toFixed(3)}, UZDoom ${u.x.toFixed(3)}, ${u.y.toFixed(3)}`);
    return faults;
  });
}

const show = (r) => r.sprites.map((s) => `${s.quarters} ${s.x.toFixed(3)},${s.y.toFixed(3)}`).join(" | ");

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7874;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "spriteoffsetparity-"));
  const file = path.join(out, "spriteoffsetparity.pk3");
  fs.writeFileSync(file, buildSpriteOffsetPk3());
  // [Doruk-Aksoy] UZDoom's OpenGL now and then shows the room without its sprites, so a picture it cannot read is taken again.
  let uz = null, uzShot = null;
  for (let i = 1; i <= 3 && !(uz && !uz.fault); i++) {
    uzShot = uzdoomShot(file, "MAP01", path.join(out, `try${i}`), parityUzdoomBackend(args));
    uz = readOffsets(decodePNG(uzShot));
  }
  if (uz.fault) { console.log(`UZDoom: ${uz.fault} (${uzShot})`); return 2; }
  console.log(`${"UZDoom".padEnd(8)} ${show(uz)}`);
  let failed = 0;
  for (const api of parityApis(args)) {
    const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: "spriteoffsetparity", api });
    const ours = readOffsets(decodePNG(shot));
    const faults = ours.fault ? [ours.fault] : judgeOffsets(uz.sprites, ours.sprites);
    if (!ours.fault) console.log(`${api.padEnd(8)} ${show(ours)}`);
    console.log(faults.length ? `FAIL ${api}: ${faults.join("; ")} (${shot})` : `PASS ${api}: every sprite where UZDoom draws it`);
    failed += faults.length ? 1 : 0;
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
