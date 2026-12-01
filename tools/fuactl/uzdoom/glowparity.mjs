// [Doruk-Aksoy] Sector glow parity with UZDoom (features/sector-glow): a dim grey room per case, its far wall and a grey post read in bands of colour; exit 0 when every band
// of ours is UZDoom's: a floor's and a ceiling's own glow (UDMF), a GLDEFS-glowing flat alone and turned off, and ACS SetSectorGlow's colour, its black (the flat's glow) and its off.
// usage: node uzdoom/glowparity.mjs [--port 7876] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan]   (FUACTL_ENGINE picks our binary)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";

const SET_SECTOR_GLOW = 400;
const GLDEFS = "glow\n{\n  Texture \"ZXGLOW\", 20ff20, 96\n}\n";
// [Doruk-Aksoy] Each case: the floor's flat, UDMF glow keys on the room, and an OPEN script's SetSectorGlow (tag 1, plane, r, g, b, height).
export const CASES = [
  { name: "a floor's own red glow", floor: "ZXGRAY", keys: { floorglowcolor: 0xff0000, floorglowheight: 96 } },
  { name: "a ceiling's own blue glow", floor: "ZXGRAY", keys: { ceilingglowcolor: 0x0000ff, ceilingglowheight: 64 } },
  { name: "a GLDEFS-glowing floor", floor: "ZXGLOW", keys: {} },
  { name: "a GLDEFS-glowing floor turned off", floor: "ZXGLOW", keys: { floorglowcolor: -1 } },
  { name: "SetSectorGlow's magenta floor", floor: "ZXGRAY", keys: {}, acs: [0, 255, 0, 255, 80] },
  { name: "SetSectorGlow's black, the flat's glow", floor: "ZXGLOW", keys: {}, acs: [0, 0, 0, 0, 80] },
  { name: "SetSectorGlow off over a glowing flat", floor: "ZXGLOW", keys: {}, acs: [0, -1, 0, 0, 80] },
];
export const mapName = (i) => `MAP0${i + 1}`;
// [Doruk-Aksoy] Bands down the frame, read in a column of wall left of the post and a column through the post.
export const COLUMNS = { wall: [0.12, 0.3], post: [0.47, 0.53] };
export const BANDS = Array.from({ length: 10 }, (_, k) => [0.25 + k * 0.05, 0.29 + k * 0.05]);
// [Doruk-Aksoy] A channel agrees within this many levels of 255 or this share of UZDoom's, whichever is more.
export const TOLERANCE = 6, TOLERANCE_SHARE = 0.1;

const grey = (v) => encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, v));

export function buildGlowPk3() {
  const maps = CASES.map((c, i) => {
    const m = new UdmfMap();
    m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 192, texturefloor: c.floor, textureceiling: "ZXGRAY", lightlevel: 96, id: 1, ...c.keys },
      () => ({ side: { texturemiddle: "ZXGRAY" } }));
    m.thing({ x: 256, y: 400, angle: 90, type: 20300 });
    m.thing({ x: 256, y: 32, angle: 90, type: 1 });
    const behavior = c.acs ? acsScripts([{ code: [...callFunc(SET_SECTOR_GLOW, [1, ...c.acs]), PCD.DROP, PCD.TERMINATE], type: SCRIPT.OPEN, number: 1 }]) : undefined;
    return { name: `maps/${mapName(i)}.wad`, data: wad(mapLumps(mapName(i), m, behavior ? { behavior } : {})) };
  });
  return pk3([
    ...maps,
    { name: "textures/ZXGRAY.png", data: grey(128) },
    { name: "textures/ZXGLOW.png", data: grey(128) },
    { name: "sprites/ZXPSA0.png", data: encodePNG(32, 96, Buffer.alloc(32 * 96 * 3, 160)) },
    { name: "decorate.txt", data: "actor ZxGlowPost 20300\n{\n  Radius 16\n  Height 96\n  +SOLID\n  States\n  {\n  Spawn:\n    ZXPS A -1\n    Stop\n  }\n}\n" },
    { name: "gldefs.txt", data: GLDEFS },
  ]);
}

// [Doruk-Aksoy] The mean colour of each band of each column, as [r, g, b].
export function readBands(img) {
  const out = {};
  for (const [col, [x0, x1]] of Object.entries(COLUMNS)) {
    out[col] = BANDS.map(([y0, y1]) => {
      const sum = [0, 0, 0];
      let n = 0;
      for (let y = Math.floor(y0 * img.h); y < y1 * img.h; y++) for (let x = Math.floor(x0 * img.w); x < x1 * img.w; x++) { const p = px(img, x, y); sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2]; n++; }
      return sum.map((v) => (n ? v / n : NaN));
    });
  }
  return out;
}

// [Doruk-Aksoy] Each band of ours whose colour is not UZDoom's within the tolerance.
export function judgeBands(uz, ours) {
  const faults = [];
  for (const col of Object.keys(COLUMNS)) {
    uz[col].forEach((u, k) => {
      const o = ours[col][k];
      if (u.some((v, ch) => !(Math.abs(v - o[ch]) <= Math.max(TOLERANCE, TOLERANCE_SHARE * v))))
        faults.push(`${col} band ${k} ${o.map((v) => v.toFixed(0)).join(",")} against UZDoom's ${u.map((v) => v.toFixed(0)).join(",")}`);
    });
  }
  return faults;
}

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7876;
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "glowparity-"));
  const file = path.join(out, "glowparity.pk3");
  fs.writeFileSync(file, buildGlowPk3());
  const backend = parityUzdoomBackend(args);
  const uz = CASES.map((c, i) => readBands(decodePNG(uzdoomShot(file, mapName(i), out, backend))));
  let failed = 0;
  for (const api of parityApis(args)) {
    for (const [i, c] of CASES.entries()) {
      const shot = await oursShot(file, mapName(i), { port, minTic: 35, tag: "glowparity", api });
      const faults = judgeBands(uz[i], readBands(decodePNG(shot)));
      console.log(faults.length ? `FAIL ${api} ${c.name}: ${faults.join("; ")} (${shot})` : `PASS ${api} ${c.name}`);
      failed += faults.length ? 1 : 0;
    }
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
