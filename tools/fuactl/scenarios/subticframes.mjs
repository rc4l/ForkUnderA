// [Doruk-Aksoy] Frames between tics (features/subtic): exit 0 when one held tic, drawn at several fractions, shows a weapon's frames passed
// through in that tic for their own time before the frame it rests on: half-tic pairs half a tic each, by fraction and by Ready speed, quarter
// frames a quarter each, and whole-tic frames (a 0-tic one among them) the same at every fraction, as today. The weapon sprite each draw used is
// read from fua_2d_list, and the picture at the tic's start must differ from the one at its end exactly where the frames do.
// A build without the timeline, or with cl_fua_subtic_frames 0, draws the resting frame throughout.
//
// usage:  node scenarios/subticframes.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import * as cap from "../src/capture.mjs";

const WEAPON = 1, RAISED = 33, RAISE_LIMIT = 60;
// [Doruk-Aksoy] The fractions each held tic is drawn at, in thousandths, and how many tics are judged once the weapon is up and settled.
export const FRACTIONS = [0, 250, 500, 750, 999];
const SETTLE = 4, JUDGED = 3;
// [Doruk-Aksoy] The weapon's part of the screen, and the largest block change that counts as the same picture and as a frame changed.
const WEAPON_BOX = [0.3, 0.55, 0.7, 1], SAME = 2, CHANGED = 12;

const weapon = (name, lines, ready) => `actor ${name} : Weapon\n{\n${lines.map((l) => `\t${l}\n`).join("")}\tStates\n\t{\n\tReady:\n${ready.map((l) => `\t\t${l}\n`).join("")}` +
  "\tDeselect:\n\t\tPISG A 1 A_Lower\n\t\tLoop\n\tSelect:\n\t\tPISG A 1 A_Raise\n\t\tLoop\n\tFire:\n\t\tPISG A 1\n\t\tGoto Ready\n\tSpawn:\n\t\tPIST A -1\n\t\tStop\n\t}\n}\n";

// [Doruk-Aksoy] Each weapon and the sprite frame it must show at each of FRACTIONS: a carry runs ahead, so the frame entered after the one it
// rests on is passed through at the start of the next tic and shows first.
export const WEAPONS = [
  { name: "ZxFramesHalf", why: "a half-tic pair", lines: [], ready: ["PISG A 0.5 A_WeaponReady", "PISG B 0.5", "Loop"], shows: "BBAAA" },
  { name: "ZxFramesSpeed", why: "a 1-tic pair at Ready speed 2", lines: ['fua_AnimSpeed "Ready", 2', 'fua_MinAnimTics "Ready", 0'],
    ready: ["PISG A 1 A_WeaponReady", "PISG B 1", "Loop"], shows: "BBAAA" },
  { name: "ZxFramesQuarter", why: "four quarter-tic frames", lines: [],
    ready: ["PISG A 0.25 A_WeaponReady", "PISG B 0.25", "PISG C 0.25", "PISG D 0.25", "Loop"], shows: "BCDAA" },
  { name: "ZxFramesWhole", why: "whole-tic frames with a 0-tic one", lines: [], ready: ["PISG C 0", "PISG A 1 A_WeaponReady", "PISG B 1", "Loop"], shows: null },
];

export const DECORATE = WEAPONS.map((w) => weapon(w.name, w.lines, w.ready)).join("\n");

export function buildFramesPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }, { name: "decorate.txt", data: Buffer.from(DECORATE, "latin1") }]);
}

// [Doruk-Aksoy] The frame letters of the PISG sprites fua_2d_list names in its last frame.
export function drawnLetters(listing) {
  return [...String(listing).matchAll(/^\s*\d+: \S+ \S+ PISG([A-Z])\d/gm)].map((m) => m[1]);
}

// [Doruk-Aksoy] What is wrong with one held tic: a fraction drawn with other than one weapon sprite, or another frame than wanted ("rest" for the layer's own).
export function tickFaults(w, restLetter, drawn) {
  const want = (i) => (w.shows ? w.shows[i] : restLetter);
  const off = FRACTIONS.flatMap((f, i) => (drawn[i].length === 1 && drawn[i][0] === want(i) ? [] : [`${f / 1000}: ${drawn[i].join("+") || "none"} not ${want(i)}`]));
  return off.length ? [`${w.why}: resting in ${restLetter}, drew ${off.join(", ")}`] : [];
}

// [Doruk-Aksoy] What is wrong with the pictures at the tic's start and end: a change where the frames are the same, or none where they differ.
export function pictureFault(w, diff) {
  const differ = w.shows !== null && w.shows[0] !== w.shows[w.shows.length - 1];
  if (differ && diff < CHANGED) return [`${w.why}: the picture at the tic's start and end differ by ${diff.toFixed(1)}, under ${CHANGED}, though the frames differ`];
  if (!differ && diff > SAME) return [`${w.why}: the picture at the tic's start and end differ by ${diff.toFixed(1)}, over ${SAME}, though the frame is the same`];
  return [];
}

const letterOf = (frame) => String.fromCharCode(65 + frame);

async function weaponNow(c) {
  const w = ((await c.rpc("player.layers", {}))?.layers || []).find((l) => l.layer === WEAPON);
  return { owner: w?.owner ?? null, frame: w?.frame ?? null, sy: w?.sy ?? null };
}

async function drawnAt(c, f) {
  await cap.exec(c, `fua_debug_ticfrac ${f}`, { quietMs: 60 });
  await cap.sleep(150);
  return drawnLetters(await cap.exec(c, "fua_2d_list PISG", { quietMs: 100 }));
}

async function shotAt(c, f, file) {
  await cap.exec(c, `fua_debug_ticfrac ${f}`, { quietMs: 60 });
  await cap.sleep(250);
  if (!(await captureVulkan(c, file))) throw new Error(`no capture ${file}`);
  return decodePNG(file);
}

async function judgeWeapon(c, w, dir) {
  await cap.exec(c, `use ${w.name}`, { quietMs: 60 });
  let up = false;
  for (let t = 0; t < RAISE_LIMIT && !up; t++) {
    await cap.stepTic(c);
    const r = await weaponNow(c);
    up = r.owner === w.name && r.sy < RAISED;
  }
  if (!up) return [`${w.name} never came up`];
  for (let t = 0; t < SETTLE; t++) await cap.stepTic(c);
  const faults = [];
  for (let t = 0; t < JUDGED && !faults.length; t++) {
    await cap.stepTic(c);
    const rest = letterOf((await weaponNow(c)).frame);
    const drawn = [];
    for (const f of FRACTIONS) drawn.push(await drawnAt(c, f));
    faults.push(...tickFaults(w, rest, drawn));
  }
  const start = path.join(dir, `${w.name}-start.png`), end = path.join(dir, `${w.name}-end.png`);
  const diff = boxDiffMax(await shotAt(c, FRACTIONS[0], start), await shotAt(c, FRACTIONS[FRACTIONS.length - 1], end), WEAPON_BOX);
  faults.push(...pictureFault(w, diff));
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  // [Doruk-Aksoy] Given a few tics before any is used, since a weapon given and used in one tic is never raised.
  for (const w of WEAPONS) await cap.exec(c, `give ${w.name}`, { quietMs: 60 });
  await cap.waitTics(c, 5);
  await cap.exec(c, "fua_debug_holdtics 1", { quietMs: 60 });
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "subticframes-"));
  const faults = [];
  try {
    for (const w of WEAPONS) faults.push(...(await judgeWeapon(c, w, dir)));
  } finally {
    await cap.exec(c, "fua_debug_ticfrac -1", { quietMs: 60 });
    await cap.exec(c, "fua_debug_holdtics 0", { quietMs: 60 });
    fs.rmSync(dir, { recursive: true, force: true });
  }
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: frames passed through in a tic drew for their own share of it, half, by speed and quarter, and whole-tic frames drew as today`, failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] The template hides the weapon for its pictures; this one judges it.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE }, commands: ["r_drawplayersprites 1"] }];

runScenarioIfMain(import.meta.url, () => ({ name: "subticframes", wad: buildFramesPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
