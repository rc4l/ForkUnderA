// [MGOOOOOO] Reverse gravity's drawing (features/reverse-gravity, features/sprites): pawns on the floor and reversed on the ceiling, a four-colour picture, an eight-rotation one and a two-colour voxel, each read by the colours in its quarters: exit 0 when a reversed one is turned half over (its rotation picked from the other side) and hangs from the ceiling, and +REVERSEGRAVITYKEEPSPRITE draws it as it is.
//
// usage:  node scenarios/reversegravitysprite.mjs [port]   (fuactl scenarios reversegravitysprite --d3d11 --d3d12 for the other APIs)
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { encodePNG, decodePNG } from "../src/pngcore.mjs";
import { kvxBox } from "../src/kvx.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { quadPicture, rotationPicture, ROTATION_COLOURS, spriteSpans, quarters, rowsOf } from "../uzdoom/flipparity.mjs";
import * as cap from "../src/capture.mjs";

const CEILING = 192;
// [MGOOOOOO] Taller than the pictures and the voxel, so one hung from its top sits apart from one drawn up from its feet.
const PAWN_HEIGHT = 96;
// [MGOOOOOO] Red over green, 6-bit as KVX's palette holds them.
const VOXEL = kvxBox(24, 16, 32, { color: [63, 0, 0], bottomColor: [0, 63, 0] });

// [MGOOOOOO] The pawns left to right as the player sees them, each with the quarters it must read (top left, top right, bottom left, bottom right) and where it must hang: the rotating ones face east, seen side on from rotation 7, the half-turn's from rotation 3 mirrored.
export const PAWNS = [
  { cls: "ZxRgQuadPlain", sprite: "ZXQD", flags: [], reads: "RGBY", place: "floor" },
  { cls: "ZxRgQuadRev", sprite: "ZXQD", flags: ["REVERSEGRAVITY"], reads: "YBGR", place: "hung" },
  { cls: "ZxRgQuadKeep", sprite: "ZXQD", flags: ["REVERSEGRAVITY", "REVERSEGRAVITYKEEPSPRITE"], reads: "RGBY", place: "kept" },
  { cls: "ZxRgRotPlain", sprite: "ZXRT", flags: [], reads: `${ROTATION_COLOURS[6]}W${ROTATION_COLOURS[6]}W`, place: "floor" },
  { cls: "ZxRgRotRev", sprite: "ZXRT", flags: ["REVERSEGRAVITY"], reads: `W${ROTATION_COLOURS[2]}W${ROTATION_COLOURS[2]}`, place: "hung" },
  { cls: "ZxRgVoxPlain", sprite: "ZXVX", flags: [], reads: "RRGG", place: "floor" },
  { cls: "ZxRgVoxRev", sprite: "ZXVX", flags: ["REVERSEGRAVITY"], reads: "GGRR", place: "hung" },
  { cls: "ZxRgVoxKeep", sprite: "ZXVX", flags: ["REVERSEGRAVITY", "REVERSEGRAVITYKEEPSPRITE"], reads: "RRGG", place: "kept" },
];
// [MGOOOOOO] The player at (PLAYER_X, 64) looks north at them 636 units off, the rotating two within 50 units of its line of sight.
const PLAYER_X = 576, ROW_Y = 700;
const XS = [226, 326, 426, 526, 626, 726, 826, 926];
const EDNUM = 20290;

export function buildSpritePk3() {
  const decorate = PAWNS.map((a, i) => [`actor ${a.cls} : PlayerPawn ${EDNUM + i}`, "{", "\tRadius 16", `\tHeight ${PAWN_HEIGHT}`,
    ...a.flags.map((f) => `\t+${f}`), "\tStates", "\t{", "\tSpawn:", `\t\t${a.sprite} A -1`, "\t\tStop", "\t}", "}"].join("\n")).join("\n") + "\n";
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: CEILING, texturefloor: "ZXGRAY", textureceiling: "ZXGRAY", lightlevel: 255 },
    () => ({ side: { texturemiddle: "ZXGRAY" } }));
  PAWNS.forEach((a, i) => m.thing({ x: XS[i], y: ROW_Y, angle: 0, type: EDNUM + i }));
  m.thing({ x: PLAYER_X, y: 64, angle: 90, type: 1 });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: decorate },
    { name: "sprites/ZXQDA0.png", data: quadPicture() },
    ...ROTATION_COLOURS.map((_, i) => ({ name: `sprites/ZXRTA${i + 1}.png`, data: rotationPicture(i) })),
    { name: "sprites/ZXVXA0.png", data: quadPicture() },
    // [MGOOOOOO] The voxel namespace's lump named for the sprite draws every one of its frames; the picture under it is what shows if it does not.
    { name: "voxels/ZXVX.kvx", data: VOXEL },
    { name: "textures/ZXGRAY.png", data: encodePNG(64, 64, Buffer.alloc(64 * 64 * 3, 128)) },
  ]);
}

// [MGOOOOOO] What is wrong with the picture: each pawn's quarters against its own, a hung one not above its kept twin by the gap its height leaves, a floor one off the floor.
export function judgeSprites(img) {
  const spans = spriteSpans(img);
  if (spans.length !== PAWNS.length) return [`${spans.length} sprites, not ${PAWNS.length}: ${JSON.stringify(spans)}`];
  const read = spans.map((s) => ({ quarters: quarters(img, s), ...rowsOf(img, s) }));
  const faults = PAWNS.flatMap((a, i) => (read[i].quarters === a.reads ? [] : [`${a.cls} reads ${read[i].quarters}, not ${a.reads}`]));
  const middle = img.h / 2;
  PAWNS.forEach((a, i) => {
    const r = read[i];
    if (a.place === "floor" && !(r.bottom > middle)) faults.push(`${a.cls} is not on the floor (rows ${r.top}-${r.bottom})`);
    if (a.place !== "floor" && !(r.bottom < middle)) faults.push(`${a.cls} is not on the ceiling (rows ${r.top}-${r.bottom})`);
  });
  // [MGOOOOOO] A hung one's top meets the ceiling, a kept one's sits the pawn's height less the picture's below it.
  for (const [hung, kept] of [["ZxRgQuadRev", "ZxRgQuadKeep"], ["ZxRgVoxRev", "ZxRgVoxKeep"]]) {
    const h = read[PAWNS.findIndex((a) => a.cls === hung)], k = read[PAWNS.findIndex((a) => a.cls === kept)];
    if (!(h.top < k.top - 8 && h.bottom < k.bottom - 8)) faults.push(`${hung} (rows ${h.top}-${h.bottom}) does not hang above ${kept} (rows ${k.top}-${k.bottom})`);
  }
  return faults;
}

// [MGOOOOOO] Once the reversed pawns have risen to the ceiling, one paused frame read.
export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 50);
  await c.rpc("sim.pause", {});
  const file = path.join(os.tmpdir(), `fuactl-reversegravitysprite-${label.replace(/\W+/g, "_")}.png`).replace(/\\/g, "/");
  try {
    if (!(await captureVulkan(c, file))) return { line: `FAIL ${label}: no picture`, failed: 1 };
    const faults = judgeSprites(decodePNG(file));
    return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")} (${file})`, failed: 1 }
      : { line: `PASS ${label}: ${PAWNS.length} pawns read turned over and hung where they should`, failed: 0 };
  } finally {
    await c.rpc("sim.resume", {}).catch(() => {});
  }
}

export const SIDES = [{ name: "rgsprite", launchCvars: { ...MUTE, crosshair: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "reversegravitysprite", wad: buildSpritePk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
