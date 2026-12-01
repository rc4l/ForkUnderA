// [Doruk-Aksoy] Sector fog density parity with UZDoom (features/fog-density): a long grey room per case in coloured or black fog, read at its far wall and three floor distances (a fuzzy
// sprite's case at the sprite, a skybox's in the sky), in every shared (fog mode, light mode) pair; exit 0 when every reading of ours is UZDoom's in colour.
// usage: node uzdoom/fogdensityparity.mjs [--port 7876] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan] [--modes 0,1,2,3,4,8] [--fogs 1,2] [--only MAP03] [--ours-cvar k=v,...]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, px } from "../src/pngcore.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { REGIONS, SHARED_MODES, FOG_MODES, settingsOf, settingName } from "./sectorlightparity.mjs";

const SET_FOG_DENSITY = 401;
const FOG = 0x406080;
// [Doruk-Aksoy] Where a fuzzy sprite 500 units ahead stands in the frame, and where a skybox shows above a low sky ceiling: its room's far wall and ceiling, and our own floor.
export const SPRITE_REGIONS = { sprite: [0.47, 0.53, 0.38, 0.5], wall: REGIONS.wall, near: REGIONS.near };
export const SKY_REGIONS = { skywall: [0.45, 0.55, 0.38, 0.44], skyceiling: [0.4, 0.6, 0.08, 0.16], near: REGIONS.near };
// [Doruk-Aksoy] Each case: the room's light and UDMF keys, an OPEN script's SetFogDensity, and a fuzzy sprite or a skybox room in its fog.
export const CASES = [
  { name: "coloured fog at the level's density", light: 160, keys: { fadecolor: FOG } },
  { name: "coloured fog, UDMF fogdensity 40", light: 160, keys: { fadecolor: FOG, fogdensity: 40 } },
  { name: "coloured fog, UDMF fogdensity 400", light: 160, keys: { fadecolor: FOG, fogdensity: 400 } },
  { name: "a bright room's coloured fog, UDMF fogdensity 200", light: 255, keys: { fadecolor: FOG, fogdensity: 200 } },
  { name: "black fog, UDMF fogdensity 300", light: 192, keys: { fogdensity: 300 } },
  { name: "ACS SetFogDensity 40 over coloured fog", light: 160, keys: { fadecolor: FOG }, acs: 40 },
  { name: "ACS SetFogDensity 0, back to the level's", light: 160, keys: { fadecolor: FOG, fogdensity: 400 }, acs: 0 },
  { name: "a fuzzy sprite in fogdensity 40", light: 160, keys: { fadecolor: FOG, fogdensity: 40 }, fuzzy: true, regions: SPRITE_REGIONS },
  { name: "a skybox's fogdensity 100, half as dense again", light: 160, keys: { fadecolor: FOG, fogdensity: 100 }, skybox: true, regions: SKY_REGIONS },
];
export const mapName = (i) => `MAP0${i + 1}`;
export const regionsOf = (c) => c.regions || REGIONS;
// [Doruk-Aksoy] A channel agrees within this many levels of 255 or this share of UZDoom's, whichever is more.
export const TOLERANCE = 5, TOLERANCE_SHARE = 0.1;
// [Doruk-Aksoy] gl_fuzztype 0 draws fuzz as GL's shadow, the 0.44-alpha grey whose fog thinning is under test, in both engines.
export const FUZZ_CVARS = { ours: { r_fuzztype: 0 }, uzdoom: { gl_fuzztype: 0 } };

const ROOM = (c) => ({ heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: c.light, id: 1, ...c.keys });

function buildMap(c) {
  const m = new UdmfMap();
  const wall = () => ({ side: { texturemiddle: "ZXGRAY" } });
  if (c.skybox) {
    // [Doruk-Aksoy] A plain room under a sky 64 high, and the case's foggy room far off with the level's skybox viewpoint where our start is in ours.
    m.room(0, 0, 512, 1152, { heightfloor: 0, heightceiling: 64, texturefloor: "ZXGRAY", textureceiling: "F_SKY1", lightlevel: c.light }, wall);
    m.room(4096, 0, 512, 1152, ROOM(c), wall);
    m.thing({ x: 4352, y: 96, angle: 90, type: 9080, height: 41 });
  } else m.room(0, 0, 512, 1152, ROOM(c), wall);
  m.thing({ x: 256, y: 96, angle: 90, type: 1 });
  if (c.fuzzy) m.thing({ x: 256, y: 600, angle: 270, type: 20310 });
  return m;
}

export function buildFogPk3() {
  const maps = CASES.map((c, i) => {
    const behavior = c.acs !== undefined ? acsScripts([{ code: [...callFunc(SET_FOG_DENSITY, [1, c.acs]), PCD.DROP, PCD.TERMINATE], type: SCRIPT.OPEN, number: 1 }]) : undefined;
    return { name: `maps/${mapName(i)}.wad`, data: wad(mapLumps(mapName(i), buildMap(c), behavior ? { behavior } : {})) };
  });
  return pk3([
    ...maps,
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
    { name: "sprites/ZXFZA0.png", data: encodePNG(128, 160, Buffer.alloc(128 * 160 * 3, 200), { grab: [64, 160] }) },
    { name: "decorate.txt", data: "actor ZxFogFuzz 20310\n{\n  Radius 16\n  Height 160\n  RenderStyle Fuzzy\n  States\n  {\n  Spawn:\n    ZXFZ A -1\n    Stop\n  }\n}\n" },
  ]);
}

// [Doruk-Aksoy] The mean [r, g, b] of each of a case's regions of a decoded frame.
export function readColours(img, regions = REGIONS) {
  const out = {};
  for (const [name, [x0, x1, y0, y1]] of Object.entries(regions)) {
    const sum = [0, 0, 0];
    let n = 0;
    for (let y = Math.floor(y0 * img.h); y < y1 * img.h; y++) for (let x = Math.floor(x0 * img.w); x < x1 * img.w; x++) { const p = px(img, x, y); sum[0] += p[0]; sum[1] += p[1]; sum[2] += p[2]; n++; }
    out[name] = sum.map((v) => (n ? v / n : NaN));
  }
  return out;
}

// [Doruk-Aksoy] Each region of ours whose colour is not UZDoom's within the tolerance.
export function judgeColours(uz, ours) {
  return Object.keys(uz).flatMap((region) => {
    const u = uz[region], o = ours[region];
    return u.some((v, ch) => !(Math.abs(v - o[ch]) <= Math.max(TOLERANCE, TOLERANCE_SHARE * v)))
      ? [`${region} ${o.map((v) => v.toFixed(0)).join(",")} against UZDoom's ${u.map((v) => v.toFixed(0)).join(",")}`] : [];
  });
}

async function main(args) {
  const { uzdoomReadings, oursReadings } = await import("./sectorlightparity.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const { parseCvarFlag } = await import("../src/shot.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7876;
  const modes = flag("--modes") ? flag("--modes").split(",").map(Number) : SHARED_MODES;
  const fogs = flag("--fogs") ? flag("--fogs").split(",").map(Number) : FOG_MODES;
  const settings = settingsOf(modes, fogs);
  const only = flag("--only") ? flag("--only").split(",") : null;
  const picked = CASES.map((c, i) => ({ c, map: mapName(i) })).filter((p) => !only || only.includes(p.map));
  const maps = picked.map((p) => p.map);
  const caseOf = new Map(picked.map((p) => [p.map, p.c]));
  const read = (img, map) => readColours(img, regionsOf(caseOf.get(map)));
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "fogdensityparity-"));
  const file = path.join(out, "fogdensityparity.pk3");
  fs.writeFileSync(file, buildFogPk3());
  const backend = parityUzdoomBackend(args);
  const uz = uzdoomReadings(file, maps, settings, backend, out, { read, cvars: FUZZ_CVARS.uzdoom });
  let failed = 0;
  for (const api of parityApis(args)) {
    const ours = await oursReadings(file, maps, settings, api, port, { ...FUZZ_CVARS.ours, ...(parseCvarFlag(flag("--ours-cvar")) || {}) }, { read, tag: "fogdensity" });
    for (const s of settings) for (const p of picked) {
      const key = settingName(s);
      const faults = judgeColours(uz[key][p.map], ours[key][p.map]);
      if (faults.length) { failed++; console.log(`FAIL ${api} ${key} ${p.c.name}: ${faults.join("; ")}`); }
    }
    console.log(`${api}: ${settings.length * picked.length} readings against UZDoom ${backend}`);
  }
  console.log(`${failed ? `${failed} mismatched` : "every reading matched"}; shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
