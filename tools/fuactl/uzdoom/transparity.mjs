// [Doruk-Aksoy] Classic transparency parity with UZDoom: a mod's ZDOOMTRANS actor, a stock PlasmaBall at rest, a plain translucent actor and a Lost Soul, each drawn
// with the four-colour picture and read by its opacity over the grey room, under each r_vanillatrans mode and with and without what its auto modes detect
// (uzdoom@01f88cfb, 89b372cb, 68b6f922, 1b452194, 72791b33, a245e4fa).
// usage: node uzdoom/transparity.mjs [--port 7873] [--api vulkan|opengl|both] [--uzdoom-backend gl|vulkan] [--ours-cvar k=v,...] [--no-flags]   (FUACTL_ENGINE picks our binary; --no-flags for a build without ZDOOMTRANS)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG, px } from "../src/pngcore.mjs";
import { quadPicture, spriteSpans, colourOf } from "./flipparity.mjs";

// [Doruk-Aksoy] Left to right: the mod's flagged actor, the engine's own additive PlasmaBall, a control without the flag, and the style a Lost Soul inherits (opaque since uzdoom@a245e4fa).
export const ACTORS = [
  { name: "ZxTransMod", x: 400 },
  { name: "PlasmaBall", x: 576 },
  { name: "ZxTransPlain", x: 752 },
  { name: "ZxStillSoul", x: 928 },
];

// [Doruk-Aksoy] Each run's r_vanillatrans and the pk3 it loads: `deh` patches the Lost Soul without translucency, `modFlag: false` leaves the mod's actor unflagged.
export const RUNS = [
  { name: "0 ZDoom forced", mode: 0, pk3: {} },
  { name: "1 vanilla forced", mode: 1, pk3: {} },
  { name: "-1 auto", mode: -1, pk3: {} },
  { name: "2 auto ZDoom, no patch", mode: 2, pk3: {} },
  { name: "2 auto ZDoom, patched", mode: 2, pk3: { deh: true } },
  { name: "3 auto vanilla, mod relies", mode: 3, pk3: {} },
  { name: "3 auto vanilla, no mod", mode: 3, pk3: { modFlag: false } },
];

// [Doruk-Aksoy] A patch changing the Lost Soul's pain chance and nothing of its look, which UZDoom reads as a DEHACKED actor relying on being opaque.
export const DEHACKED = "Patch File for DeHackEd v3.0\n\nDoom version = 19\nPatch format = 6\n\nThing 19 (Lost Soul)\nPain chance = 255\n";

export function buildTransPk3({ modFlag = true, deh = false } = {}) {
  const actor = (name, num, flagged) => [`actor ${name} ${num}`, "{", "\tRadius 16", "\tHeight 64", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tRenderStyle Translucent", "\tAlpha 0.5",
    ...(flagged ? ["\t+ZDOOMTRANS"] : []), "\tStates", "\t{", "\tSpawn:", "\t\tZXQD A -1", "\t\tStop", "\t}", "}"].join("\n");
  // [Doruk-Aksoy] Spawns a PlasmaBall at rest on its second state, since a map thing's first state runs no action.
  const spawner = ["actor ZxPlasmaSpot 20322", "{", "\t+NOGRAVITY", "\t+NOINTERACTION", "\tStates", "\t{", "\tSpawn:", "\t\tTNT1 A 1",
    '\t\tTNT1 A -1 A_SpawnItemEx("PlasmaBall", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)', "\t\tStop", "\t}", "}"].join("\n");
  // [Doruk-Aksoy] A Lost Soul held still and unflagged, so the auto modes see no mod actor in it.
  const soul = ["actor ZxStillSoul : LostSoul 20323", "{", "\t-COUNTKILL", "\t-ISMONSTER", "\t-SOLID", "\t-ZDOOMTRANS", "\t+NOINTERACTION", "\tStates", "\t{", "\tSpawn:",
    "\t\tZXQD A -1", "\t\tStop", "\t}", "}"].join("\n");
  const decorate = [actor("ZxTransMod", 20320, modFlag), actor("ZxTransPlain", 20321, false), spawner, soul].join("\n") + "\n";
  const m = new UdmfMap();
  m.room(0, 0, 1152, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  const types = { ZxTransMod: 20320, PlasmaBall: 20322, ZxTransPlain: 20321, ZxStillSoul: 20323 };
  ACTORS.forEach((a) => m.thing({ x: a.x, y: 640, angle: 270, type: types[a.name], height: 80 }));
  m.thing({ x: 576, y: 128, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: decorate },
    ...(deh ? [{ name: "dehacked.txt", data: DEHACKED }] : []),
    { name: "sprites/ZXQDA0.png", data: quadPicture() },
    // [Doruk-Aksoy] The PlasmaBall's own frames as the same picture, so its opacity reads as the others' do.
    { name: "sprites/PLSSA0.png", data: quadPicture() },
    { name: "sprites/PLSSB0.png", data: quadPicture() },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [Doruk-Aksoy] Each sprite's opacity from its red quarter's green against the room's beside it (0 for an additive one, which leaves the room's green), or why the picture cannot be read.
export function readAlphas(img) {
  const spans = spriteSpans(img, 4);
  if (spans.length !== ACTORS.length) return { fault: `${spans.length} sprites, not ${ACTORS.length}: ${JSON.stringify(spans)}` };
  const alphas = spans.map(([x0, x1]) => {
    let top = Infinity, bottom = -Infinity;
    for (let y = Math.floor(img.h * 0.125); y < img.h * 0.8; y++)
      for (let x = x0; x < x1; x++) if (colourOf(px(img, x, y)) !== null) { top = Math.min(top, y); bottom = Math.max(bottom, y); }
    const y = Math.round(top + (bottom - top) * 0.25), x = Math.round(x0 + (x1 - 1 - x0) * 0.25);
    const room = px(img, Math.max(0, x0 - 6), y)[1];
    return room > 0 ? 1 - px(img, x, y)[1] / room : 1;
  });
  return { alphas };
}

// [Doruk-Aksoy] Each sprite whose alpha is more than `tol` from UZDoom's.
export function judgeAlphas(uz, ours, tol = 0.08) {
  return ACTORS.flatMap((a, i) => (Math.abs(uz[i] - ours[i]) > tol ? [`${a.name} ${ours[i].toFixed(2)}, UZDoom ${uz[i].toFixed(2)}`] : []));
}

// [Doruk-Aksoy] The file each engine execs for a run's mode, since a command line reads "-1" as the next parameter and sets nothing.
export const modeConfig = (mode) => `r_vanillatrans ${mode}\n`;

const show = (w) => w.map((x) => x.toFixed(2)).join(" ");

async function main(args) {
  const { uzdoomShot, oursShot } = await import("./shots.mjs");
  const { parityApis, parityUzdoomBackend } = await import("../src/uzdoom.mjs");
  const { parseCvarFlag } = await import("../src/shot.mjs");
  const flag = (name) => (args.includes(name) ? args[args.indexOf(name) + 1] : null);
  const port = Number(flag("--port")) || 7873;
  const oursExtra = parseCvarFlag(flag("--ours-cvar")) || {};
  const noFlags = args.includes("--no-flags");
  const out = fs.mkdtempSync(path.join(os.tmpdir(), "transparity-"));
  let failed = 0;
  for (const [n, run] of RUNS.entries()) {
    const file = path.join(out, `run${n}.pk3`);
    // [Doruk-Aksoy] UZDoom always gets the flag; a build without it gets the actor unflagged, and fails wherever UZDoom's look depends on it.
    fs.writeFileSync(path.join(out, `uz${n}.pk3`), buildTransPk3(run.pk3));
    fs.writeFileSync(file, buildTransPk3(noFlags ? { ...run.pk3, modFlag: false } : run.pk3));
    const cfg = path.join(out, `mode${n}.cfg`);
    fs.writeFileSync(cfg, modeConfig(run.mode));
    let uz = null, uzShot = null;
    for (let i = 1; i <= 3 && !(uz && !uz.fault); i++) {
      uzShot = uzdoomShot(path.join(out, `uz${n}.pk3`), "MAP01", path.join(out, `run${n}-try${i}`), parityUzdoomBackend(args), { exec: cfg });
      uz = readAlphas(decodePNG(uzShot));
    }
    if (uz.fault) { console.log(`UZDoom, ${run.name}: ${uz.fault} (${uzShot})`); return 2; }
    console.log(`${run.name}\n  ${"UZDoom".padEnd(8)} ${show(uz.alphas)}`);
    for (const api of parityApis(args)) {
      const shot = await oursShot(file, "MAP01", { port, minTic: 35, tag: `transparity${n}`, api, cvars: oursExtra, args: ["+exec", cfg] });
      const ours = readAlphas(decodePNG(shot));
      const faults = ours.fault ? [ours.fault] : judgeAlphas(uz.alphas, ours.alphas);
      if (!ours.fault) console.log(`  ${api.padEnd(8)} ${show(ours.alphas)}`);
      console.log(faults.length ? `  FAIL ${api}: ${faults.join("; ")} (${shot})` : `  PASS ${api}: every sprite as opaque as UZDoom's`);
      failed += faults.length ? 1 : 0;
    }
  }
  console.log(`shots in ${out}`);
  return failed ? 1 : 0;
}

if (process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) process.exit(await main(process.argv.slice(2)));
