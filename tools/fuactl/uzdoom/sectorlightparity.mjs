// [Doruk-Aksoy] Sector light parity with UZDoom at every light mode: uniform rooms at light 64, 128, 192 and 255, a grey wall ~1000 units ahead, each read at the wall and three floor distances,
// in one UZDoom launch and one launch of ours per API, each switching fog mode and light mode live (gl_fogmode with gl_maplightmode / gl_lightmode, r_fogmode with r_lightmode); exit 0 when every shared pair reads the same.
// usage: node uzdoom/sectorlightparity.mjs [--port 7875] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan] [--modes 0,1,2,3,4,8] [--fogs 1,2] [--ours-cvar k=v,...]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { runUzdoom, uzdoomEntered, parityApis, parityUzdoomBackend, pictureSizeFault, PARITY_SIZE, matchedCvars } from "../src/uzdoom.mjs";
import { uzdoomExtra } from "./shots.mjs";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { withLockedInstance } from "../src/play.mjs";
import { FREEDOOM2, MUTE } from "../src/template.mjs";
import { resolveEngine, slashed } from "../src/launch.mjs";
import * as shot from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { parseCvarFlag } from "../src/shot.mjs";

export const LEVELS = [64, 128, 192, 255];
// [Doruk-Aksoy] The light modes both engines have, by GZDoom's ELightMode number; UZDoom's Build (5) and Doom software (16) have no r_lightmode of ours.
export const SHARED_MODES = [0, 1, 2, 3, 4, 8];
export const UZDOOM_ONLY_MODES = [5, 16];
// [Doruk-Aksoy] The fog modes, which set how far a fragment is for fog and for the software ramp (1 depth, 2 radial), and which the engines default differently (ours 1, UZDoom's 2).
export const FOG_MODES = [1, 2];
// [Doruk-Aksoy] Every (fog mode, light mode) pair, in the order both engines are put through them.
export const settingsOf = (modes, fogs) => fogs.flatMap((fog) => modes.map((mode) => ({ fog, mode })));
export const settingName = (s) => `fog ${s.fog} mode ${s.mode}`;
// [Doruk-Aksoy] Where each reading is taken, as fractions of the frame: the far wall, then the floor far, midway and near.
export const REGIONS = { wall: [0.45, 0.55, 0.47, 0.53], far: [0.4, 0.6, 0.56, 0.60], mid: [0.4, 0.6, 0.68, 0.72], near: [0.4, 0.6, 0.90, 0.95] };
// [Doruk-Aksoy] Two readings agree within this many levels of 255 or this share of UZDoom's, whichever is more.
export const TOLERANCE = 4, TOLERANCE_SHARE = 0.1;
// [Doruk-Aksoy] Ticks each engine is given after a light mode changes before its picture is taken.
export const SETTLE_TICS = 4;

export const mapName = (i) => `MAP0${i + 1}`;

// [Doruk-Aksoy] The commands that put UZDoom in a light mode: gl_maplightmode for 0 to 4, gl_lightmode with it reset for its two software modes (resetcvar, as a "-1" on the command line starts a new switch and ends the chain).
export function uzdoomModeCommands(mode) {
  if (mode >= 0 && mode <= 4) return [`gl_maplightmode ${mode}`];
  if (mode === 8) return ["resetcvar gl_maplightmode", "gl_lightmode 1"];
  if (mode === 16) return ["resetcvar gl_maplightmode", "gl_lightmode 2"];
  throw new Error(`UZDoom sets no light mode ${mode} from the console`);
}

// [Doruk-Aksoy] UZDoom's whole run as one chain: each map in turn (the first already loaded), settled, then a screenshot per setting; its pictures come out in this order.
export function uzdoomChain(maps, settings, { settle = 70 } = {}) {
  const parts = [];
  maps.forEach((m, i) => {
    if (i > 0) parts.push(`map ${m}`);
    parts.push(`wait ${settle}`);
    for (const s of settings) parts.push(`gl_fogmode ${s.fog}`, ...uzdoomModeCommands(s.mode), `wait ${SETTLE_TICS}`, "screenshot");
  });
  parts.push("wait 35", "quit");
  return parts.join(";");
}

// [Doruk-Aksoy] The mean brightness of each region of a decoded frame.
export function readRegions(img, regions = REGIONS) {
  const out = {};
  for (const [name, [x0, x1, y0, y1]] of Object.entries(regions)) {
    let sum = 0, n = 0;
    for (let y = Math.floor(y0 * img.h); y < y1 * img.h; y++) for (let x = Math.floor(x0 * img.w); x < x1 * img.w; x++) { const [r, g, b] = px(img, x, y); sum += (r + g + b) / 3; n++; }
    out[name] = n ? sum / n : NaN;
  }
  return out;
}

// [Doruk-Aksoy] What differs between UZDoom's readings and ours for one mode and level, region by region.
export function judgeReadings(uz, ours) {
  const faults = [];
  for (const region of Object.keys(REGIONS)) {
    const a = uz[region], b = ours[region];
    if (!(Math.abs(a - b) <= Math.max(TOLERANCE, TOLERANCE_SHARE * a))) faults.push(`${region} ${b.toFixed(0)} against UZDoom's ${a.toFixed(0)}`);
  }
  return faults;
}

export function buildPk3(file) {
  const maps = LEVELS.map((level, i) => {
    const m = new UdmfMap();
    m.room(0, 0, 512, 1152, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: level }, () => ({ side: { texturemiddle: "ZXGRAY" } }));
    m.thing({ x: 256, y: 96, angle: 90, type: 1 });
    return { name: mapName(i), level, data: wad(mapLumps(mapName(i), m)) };
  });
  fs.writeFileSync(file, pk3([
    ...maps.map((m) => ({ name: `maps/${m.name}.wad`, data: m.data })),
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
    { name: "mapinfo.txt", data: maps.map((m) => `map ${m.name} "light ${m.level}"\n{\n}\n`).join("") },
  ]));
}

// [Doruk-Aksoy] UZDoom's readings by setting and map from one launch, its pictures taken in the chain's order and each read by `read(img, map)`, with `cvars` pinned besides.
export function uzdoomReadings(pk3File, maps, settings, backend, out, { read = (img) => readRegions(img), cvars = {} } = {}) {
  const dir = path.join(out, `uzdoom-${backend}`);
  const log = runUzdoom({ pk3: pk3File, map: maps[0], chain: uzdoomChain(maps, settings), dir, backend, tries: 1, timeoutMs: 60000 + maps.length * settings.length * 1500,
    extra: [...uzdoomExtra({ ...matchedCvars("uzdoom", { lighting: false }), ...cvars }), "+sv_cheats", 1] });
  for (const m of maps) if (!uzdoomEntered(log, m)) throw new Error(`UZDoom never entered ${m}:\n${log.split("\n").slice(-8).join("\n")}`);
  const pngs = fs.readdirSync(dir).filter((f) => f.endsWith(".png")).sort().map((f) => path.join(dir, f));
  if (pngs.length !== maps.length * settings.length) throw new Error(`UZDoom took ${pngs.length} pictures, not ${maps.length * settings.length}, in ${dir}`);
  for (const png of pngs) { const wrong = pictureSizeFault(png, "UZDoom's"); if (wrong) throw new Error(wrong); }
  const got = {};
  maps.forEach((m, i) => settings.forEach((s, j) => { (got[settingName(s)] ||= {})[m] = read(decodePNG(pngs[i * settings.length + j]), m); }));
  return got;
}

// [Doruk-Aksoy] Our readings by setting and map on one API from one launch, the map changed and r_fogmode and r_lightmode set live, each read by `read(img, map)`.
export async function oursReadings(pk3File, maps, settings, api, port, cvars = {}, { read = (img) => readRegions(img), tag = "sectorlight" } = {}) {
  const exe = slashed(resolveEngine());
  return withLockedInstance({ port, map: maps[0], iwad: FREEDOOM2, file: pk3File, api, width: PARITY_SIZE.width, height: PARITY_SIZE.height, extra: { ...MUTE, crosshair: 0, ...matchedCvars("ours", { lighting: false }), ...cvars } }, async (c) => {
    await cap.exec(c, "r_drawplayersprites 0");
    const got = {};
    for (const m of maps) {
      if (m !== maps[0]) await cap.exec(c, `map ${m}`, cap.SLOW_COMMAND);
      for (let i = 0; i < 300; i++) { const t = (await c.rpc("sim.tic").catch(() => ({}))) || {}; const r = t.result || t; if (r.inlevel && r.map === m && r.leveltime >= 35) break; await cap.sleep(100); }
      await c.rpc("sim.resume", {}).catch(() => {});
      for (const s of settings) {
        await cap.exec(c, `r_fogmode ${s.fog}`);
        await cap.exec(c, `r_lightmode ${s.mode}`);
        await cap.waitTics(c, SETTLE_TICS);
        const pair = await shot.shotFrozen(c, `${tag}_${api}_${m}_f${s.fog}_${s.mode}`, { engineBin: exe });
        const wrong = pictureSizeFault(pair.vk, `our ${api}`);
        if (wrong) throw new Error(wrong);
        (got[settingName(s)] ||= {})[m] = read(decodePNG(pair.vk), m);
      }
    }
    return got;
  });
}

async function main(args) {
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7875;
  const apis = parityApis(args), uzBackend = parityUzdoomBackend(args);
  const modes = flag("--modes") ? flag("--modes").split(",").map(Number) : SHARED_MODES;
  const fogs = flag("--fogs") ? flag("--fogs").split(",").map(Number) : FOG_MODES;
  const settings = settingsOf(modes, fogs);
  // [Doruk-Aksoy] Settings pinned on ours, such as fua_dg_spirv_optimize 0, which every shader change is run with as well as 1.
  const oursCvars = parseCvarFlag(flag("--ours-cvar")) || {};
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "sectorlightparity-"));
  const pk3File = path.join(out, "sectorlight.pk3");
  buildPk3(pk3File);
  const maps = LEVELS.map((_, i) => mapName(i));
  const uz = uzdoomReadings(pk3File, maps, settings, uzBackend, out);
  let ok = true;
  for (const api of apis) {
    const ours = await oursReadings(pk3File, maps, settings, api, port, oursCvars);
    console.log(`\n${api} against UZDoom ${uzBackend} (wall / far / mid / near floor, ours over UZDoom's)`);
    for (const s of settings) {
      const key = settingName(s);
      const cells = maps.map((m, i) => {
        const faults = judgeReadings(uz[key][m], ours[key][m]);
        ok &&= faults.length === 0;
        return `L${LEVELS[i]} ${Object.keys(REGIONS).map((r) => `${ours[key][m][r].toFixed(0)}/${uz[key][m][r].toFixed(0)}`).join(" ")}${faults.length ? " MISMATCH" : ""}`;
      });
      console.log(`${key.padEnd(12)}  ${cells.join(" | ")}`);
    }
  }
  console.log(`\nUZDoom's modes ${UZDOOM_ONLY_MODES.join(" and ")} have no r_lightmode of ours. Shots in ${out}`);
  return ok;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  main(process.argv.slice(2)).then((ok) => process.exit(ok ? 0 : 1), (e) => { console.error(e); process.exit(2); });
}
