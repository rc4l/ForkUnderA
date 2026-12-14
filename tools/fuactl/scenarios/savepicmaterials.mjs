// [Doruk-Aksoy] Save pictures made, drawn and destroyed by walking the save list a row at a time (a mouse moving over it does the same), then things never drawn before summoned and keys given: exit 0 when the destroyed pictures' textures were let go, and the frame drawn then is the one drawn once the backend's material caches are made again, so no new material wore a destroyed one's picture from its address.
//
// usage:  node scenarios/savepicmaterials.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { decodePNG, boxDiff } from "../src/pngcore.mjs";
import { moveTo, captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";

// [Doruk-Aksoy] Decorations the map does not place, so the level's precache never makes their materials and each is made when first drawn, after the walk.
export const NEW_THINGS = ["Column", "TechPillar", "HeadOnAStick", "ShortRedColumn", "TallGreenColumn", "Candelabra"];
export const KEYS = ["BlueCard", "YellowCard", "RedSkull"];
// [Doruk-Aksoy] Steps between the two saves, each a tic apart so each picture is drawn, and so given a texture, before the next destroys it.
export const STEPS = 480;
// [Doruk-Aksoy] The GUI event of a key press and the keys a step presses (d_gui.h's EV_GUI_KeyDown, GK_DOWN and GK_UP).
export const GUI_EVENT = 4, KEY_DOWN = 1, GK_DOWN = 10, GK_UP = 11;

// [Doruk-Aksoy] One lit room, the player at its south end facing north.
export function buildSavePicWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 96, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

export const VANTAGE = { x: 512, y: 96, z: 0, angle: 90, pitch: 0 };
// [Doruk-Aksoy] Where each new thing is summoned from: a row across the room, each 64 units ahead of the spot.
export const summonSpot = (i) => ({ x: 192 + i * 128, y: 480, z: 0, angle: 90, pitch: 0 });

// [Doruk-Aksoy] The keys of the walk: down to the second save and back up, so every step changes the row and its picture.
export function walkKeys(count = STEPS) {
  return Array.from({ length: count }, (_, i) => (i % 2 === 0 ? GK_DOWN : GK_UP));
}

// [Doruk-Aksoy] Below the console's notice line, which the flush and the captures print into.
export const SCENE = [0, 0.03, 1, 1];
// [Doruk-Aksoy] The most two frames of one still scene may differ by and count as one.
export const SAME = 0.01;
// [Doruk-Aksoy] The least the summons and keys must change the frame by, or nothing new was drawn and nothing was tested.
export const DREW = 0.05;

// [Doruk-Aksoy] The most the material textures may grow by over the walk, a few pictures' worth, where keeping every destroyed one grows them by one picture a step.
export const KEPT_BYTES = 256 * 1024;
export const MATERIAL_TAG = "gpu/mem/tag/fua material";

// [Doruk-Aksoy] The bytes the material textures hold in a fua_stats json reading, null when it has no such row.
export function materialBytes(rows) {
  const row = (rows || []).find((r) => r.name === MATERIAL_TAG);
  return row && Number.isFinite(row.last) ? row.last : null;
}

// [Doruk-Aksoy] The verdict: the walk's pictures were let go, the new things and keys drew, and the frame drawn first equals the one drawn after the caches are made again.
export function judgeSavePic(label, { drew, stale, kept = 0 }) {
  if (kept === null) return { line: `FAIL ${label}: fua_stats printed no ${MATERIAL_TAG} reading`, failed: 1 };
  if (!(kept <= KEPT_BYTES)) return { line: `FAIL ${label}: the material textures grew by ${(kept / 1048576).toFixed(1)} MB over the walk, so destroyed save pictures stayed on the GPU`, failed: 1 };
  if (drew === null || stale === null) return { line: `FAIL ${label}: a capture came back empty`, failed: 1 };
  if (!(drew >= DREW)) return { line: `FAIL ${label}: the summons and keys changed the frame by only ${drew.toFixed(4)}, so nothing new was drawn`, failed: 1 };
  if (!(stale <= SAME)) return { line: `FAIL ${label}: after the save list's pictures came and went, the new things drew ${stale.toFixed(4)} apart from what they draw once the caches are made again`, failed: 1 };
  return { line: `PASS ${label}: the walk's pictures were let go (${(kept / 1048576).toFixed(1)} MB kept) and the new things drew as they do once the caches are made again (${stale.toFixed(4)} apart; they changed the frame by ${drew.toFixed(4)})`, failed: 0 };
}

const exec = (c, text) => cap.exec(c, text, { quietMs: 300 });
const heldBytes = async (c) => materialBytes(parseConsoleJson(await cap.exec(c, `fua_stats json ${MATERIAL_TAG}`, { quietMs: 400 })));

export async function judgeLaunch(c, inst, label) {
  const dir = path.join(os.tmpdir(), "fuactl-savepicmaterials");
  fs.mkdirSync(dir, { recursive: true });
  const shot = (name) => captureVulkan(c, path.join(dir, `${label.replace(/\W+/g, "_")}_${name}.png`).split(path.sep).join("/"));
  await moveTo(c, VANTAGE);
  for (const n of ["one", "two"]) { await exec(c, `save ${n} "${n}"`); await cap.waitTics(c, 20); }
  const before = await shot("before");
  if (!before) return judgeSavePic(label, { drew: null, stale: null });
  await exec(c, "menu_save");
  await cap.waitTics(c, 35);
  const open = await heldBytes(c);
  for (const key of walkKeys()) { await c.rpc("input.event", { evtype: GUI_EVENT, subtype: KEY_DOWN, data1: key }); await cap.waitTics(c, 1); }
  await cap.waitTics(c, 35);
  const swept = await heldBytes(c);
  await exec(c, "closemenu");
  await cap.waitTics(c, 5);
  for (const [i, thing] of NEW_THINGS.entries()) { await moveTo(c, summonSpot(i)); await exec(c, `summon ${thing}`); }
  for (const key of KEYS) await exec(c, `give ${key}`);
  await moveTo(c, VANTAGE);
  const first = await shot("first");
  await exec(c, "fua_dg_flushtextures");
  await cap.waitTics(c, 10);
  const remade = await shot("remade");
  const diff = (a, b) => (a && b ? boxDiff(decodePNG(a), decodePNG(b), SCENE, 1) : null);
  const kept = open === null || swept === null ? null : swept - open;
  return judgeSavePic(label, { drew: diff(before, remade), stale: diff(first, remade), kept });
}

runScenarioIfMain(import.meta.url, () => ({ name: "savepicmaterials", wad: buildSavePicWad(), maps: ["MAP01"],
  sides: [{ name: "vk", launchCvars: { show_messages: 0 } }], judgeLaunch }), compareEachLaunch);
