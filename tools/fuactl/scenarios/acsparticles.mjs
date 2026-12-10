// [Doruk-Aksoy] UZDoom's ACS SpawnParticle (features/acs-parity): exit 0 when script 1's particles hold UZDoom's alpha, fade, size and size step, the end size
// UZDoom hands over as the fade step ends one at its first tic, a lifetime of 0 spawns nothing, script 2's burst of 100 all spawn, and the picture shows the
// fullbright ones in their colours where the ended one shows nothing.
//
// usage:  node scenarios/acsparticles.mjs              ours: world.particles, then the picture
//         node scenarios/acsparticles.mjs --uzdoom     UZDoom (FUACTL_UZDOOM): the same pk3's picture
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, ACSF, PCD, SCRIPT, callFunc, AcsScript } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { resolveEngine } from "../src/launch.mjs";
import { runUzdoom, newestPng } from "../src/uzdoom.mjs";
import { decodePNG } from "../src/pngcore.mjs";
import { patchColour, PICTURE_TOLERANCE } from "./acsranges.mjs";
import * as cap from "../src/capture.mjs";
import * as ui from "../src/ui.mjs";

export const STRINGS = ["particles", "burst", "far"];
const fixed = (v) => Math.round(v * 65536);

// [Doruk-Aksoy] The player looks north from START at particles DISTANCE ahead, each at eye height.
export const START = [256, 64], DISTANCE = 256, EYE = 41;
const at = (dx) => [fixed(START[0] + dx), fixed(START[1] + DISTANCE), fixed(EYE)];

// [Doruk-Aksoy] SpawnParticle's 16 arguments: colour, fullbright, lifetime, size, x, y, z, velocity, acceleration, start alpha, fade step, end size.
const spawnArgs = ({ color, bright = 1, lifetime = 255, size = 64, pos, alpha = 255, fadestep = 0, endsize = 0 }) =>
  [color, bright, lifetime, size, ...pos, 0, 0, 0, 0, 0, 0, alpha, fadestep, endsize];

// [Doruk-Aksoy] Script 1's particles, each by its colour, and what each tic leaves of it.
export const PARTICLES = [
  // [Doruk-Aksoy] Fullbright red, never fading or growing: an end size of 0 is a fade step of 0, a fade step of 0 a size step of 0.
  { name: "red", color: 0xff0000, args: spawnArgs({ color: 0xff0000, pos: at(-96) }), picture: -96, want: { alpha: 1, fadestep: 0, size: 64, sizestep: 0, bright: 1 } },
  // [Doruk-Aksoy] A fade step of 255 is a size step of 1, so it grows a unit a tic.
  { name: "blue", color: 0x0000ff, args: spawnArgs({ color: 0x0000ff, pos: at(0), fadestep: 255 }), picture: 0, want: { alpha: 1, fadestep: 0, size: 64, sizestep: 1, bright: 1 } },
  // [Doruk-Aksoy] An end size of 3 is a fade step of 3, which ends it at its first tic: gone from the list and the picture.
  { name: "green", color: 0x00ff00, args: spawnArgs({ color: 0x00ff00, pos: at(96), endsize: 3 }), picture: 96, gone: true },
  // [Doruk-Aksoy] Only a colour: UZDoom's defaults, at the map's origin, fading over 35 tics and shrinking by 1/255.
  { name: "yellow", color: 0xffff00, args: [0xffff00], want: { alpha: 1, fadestep: 1 / 35, size: 1, sizestep: -1 / 255, bright: 0, lifetime: 35, x: 0, y: 0, z: 0 } },
  // [Doruk-Aksoy] A lifetime of 0 spawns nothing.
  { name: "magenta", color: 0xff00ff, args: spawnArgs({ color: 0xff00ff, lifetime: 0, pos: at(48) }), gone: true },
];
export const BURST = { color: 0x8000ff, count: 100 };

export function buildScript() {
  return [...PARTICLES.flatMap((p) => [...callFunc(ACSF.SpawnParticle, p.args), PCD.DROP]),
    PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];
}

// [Doruk-Aksoy] Script 2: BURST.count particles in one tic, out of the picture's way below the floor's middle.
export function burstScript(start = 0) {
  const s = new AcsScript();
  s.emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0).label("next")
    .emit(...callFunc(ACSF.SpawnParticle, spawnArgs({ color: BURST.color, size: 2, pos: [fixed(START[0]), fixed(START[1] + 64), fixed(2)] })), PCD.DROP,
      PCD.INCSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 0, PCD.PUSHNUMBER, BURST.count, PCD.LT).jump(PCD.IFGOTO, "next")
    .emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE);
  return s.words(start);
}

export function buildParticlesPk3({ withScripts = (s) => s, extraScripts = [] } = {}) {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: START[0], y: START[1], angle: 90, type: 1 });
  // [Doruk-Aksoy] The script with jump labels goes first, its offsets counted from the module's start.
  const scripts = [{ code: burstScript(0), type: SCRIPT.CLOSED, number: 2 }, { code: buildScript(), type: SCRIPT.CLOSED, number: 1 }, ...extraScripts];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(withScripts(scripts), STRINGS) })) }]);
}

const rgbOf = (c) => c & 0xffffff;

// [Doruk-Aksoy] What is wrong with a machine's particle list a few tics after script 1: each live one's state, the ended ones gone; `scale` whether the server
// spawned them (a client's list), false for none at all (a server's).
export function judgeParticles(rows, { burst = BURST.count, present = true } = {}) {
  const faults = [];
  const of = (color) => (rows || []).filter((r) => rgbOf(r.color) === color);
  if (!present) return (rows || []).length ? [`it holds ${rows.length} particles, where a server draws none`] : [];
  const near = (a, b, eps = 1e-4) => Math.abs(a - b) <= eps;
  for (const p of PARTICLES) {
    const got = of(p.color);
    if (p.gone) { if (got.length) faults.push(`the ${p.name} particle is still there`); continue; }
    if (got.length !== 1) { faults.push(`${got.length} ${p.name} particles, not 1`); continue; }
    const r = got[0], w = p.want;
    // [Doruk-Aksoy] Tics it has thought, from its lifetime and what it has left.
    const k = (w.lifetime ?? 255) - r.ttl;
    const alpha = Math.min(1, w.alpha - k * w.fadestep), size = w.size + k * w.sizestep;
    if (!near(r.fadestep, w.fadestep) || !near(r.sizestep, w.sizestep)) faults.push(`the ${p.name} particle steps by fade ${r.fadestep} and size ${r.sizestep}, not ${w.fadestep} and ${w.sizestep}`);
    if (!near(r.alpha, alpha, 1e-3) || !near(r.size, size, 1e-3)) faults.push(`the ${p.name} particle is at alpha ${r.alpha} and size ${r.size} after ${k} tics, not ${alpha} and ${size}`);
    if (r.bright !== w.bright) faults.push(`the ${p.name} particle's fullbright is ${r.bright}`);
    if ("x" in w && (r.x !== w.x || r.y !== w.y || r.z !== w.z)) faults.push(`the ${p.name} particle is at ${r.x},${r.y},${r.z}`);
  }
  if (of(BURST.color).length !== burst) faults.push(`${of(BURST.color).length} burst particles, not ${burst}`);
  return faults;
}

// [Doruk-Aksoy] The column a particle `dx` across from the view's middle falls in, in a picture w wide and h high, as acsranges' squares.
export function particleColumn(dx, w, h) {
  const tanHalf = Math.max(1, (w / h) / (4 / 3));
  return Math.round(w / 2 + (dx * (w / 2)) / (DISTANCE * tanHalf));
}

// [Doruk-Aksoy] The first row down column x where a 5x5 patch holds `want`, or -1: each engine places a particle's height its own way.
export function rowShowing(img, x, want) {
  for (let y = 2; y < img.h - 2; y += 2)
    if (patchColour(img, [x, y]).every((v, k) => Math.abs(v - want[k]) <= PICTURE_TOLERANCE)) return y;
  return -1;
}

// [Doruk-Aksoy] What is wrong with a picture: each shown particle's colour somewhere down its column, the ended one's nowhere.
export function judgeParticlePicture(img) {
  return PARTICLES.filter((p) => "picture" in p).flatMap((p) => {
    const x = particleColumn(p.picture, img.w, img.h);
    const y = rowShowing(img, x, [(p.color >> 16) & 0xff, (p.color >> 8) & 0xff, p.color & 0xff]);
    if (p.gone) return y >= 0 ? [`the ${p.name} particle shows at ${x},${y}`] : [];
    return y >= 0 ? [] : [`the ${p.name} particle shows nowhere down column ${x}`];
  });
}

// [Doruk-Aksoy] Round particles, which both engines draw textured, and no weapon or crosshair over the middle.
export const VIEW = ["r_drawplayersprites 0", "crosshair 0"];

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  for (const line of [...VIEW, "r_particles_style 1"]) await cap.exec(c, line);
  const log = await cap.exec(c, "puke 1", { quietMs: 300 }) + await cap.exec(c, "puke 2", { quietMs: 300 });
  const faults = /particles/.test(log) && /burst/.test(log) ? [] : [`scripts 1 and 2 never both logged (${String(log).trim().slice(0, 160)})`];
  await cap.waitTics(c, 5);
  faults.push(...judgeParticles((await c.rpc("world.particles", {}).catch(() => null))?.particles));
  const shot = await ui.screenshot(c, resolveEngine(), ui.shotName("acsparticles", label));
  faults.push(...judgeParticlePicture(decodePNG(shot.path)));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: every particle holds UZDoom's alpha, fade, size and size step, the end size ends one at its first tic, a lifetime of 0 spawns none, a burst of ${BURST.count} all spawn, and the picture shows each`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk" }];

export const UZDOOM_CHAIN = `wait 35;${VIEW.join(";")};gl_particles_style 1;puke 1;wait 5;screenshot;wait 35;quit`;

if (process.argv.includes("--uzdoom") && process.argv[1] && path.resolve(process.argv[1]) === fileURLToPath(import.meta.url)) {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "acsparticles-uzdoom-"));
  const pk3File = path.join(dir, "acsparticles.pk3");
  fs.writeFileSync(pk3File, buildParticlesPk3());
  const log = runUzdoom({ pk3: pk3File, map: "MAP01", chain: UZDOOM_CHAIN, dir });
  const png = newestPng(dir);
  const faults = [...(/particles/.test(log) ? [] : ["script 1 never logged"]), ...(png ? judgeParticlePicture(decodePNG(png)) : ["UZDoom took no picture"])];
  console.log(faults.length ? `FAIL UZDoom: ${faults.join("; ")}` : `PASS UZDoom: each particle shows in its colour and the ended one nowhere (${dir})`);
  process.exit(faults.length ? 1 : 0);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "acsparticles", wad: buildParticlesPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
}
