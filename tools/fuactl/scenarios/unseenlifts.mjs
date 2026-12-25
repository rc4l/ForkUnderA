// [Doruk-Aksoy] shaftlifts' floors and ceilings moving while the player faces away: exit 0 when their walls and textures, first seen halfway or once stopped, or turned to while they still move, are drawn as after a full re-bake.
//
// usage:  node scenarios/unseenlifts.mjs [port]
import path from "node:path";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { pausedFrames, pausesFault, pausesLine, PICTURE_BOX, START_SCRIPT } from "./manymovers.mjs";
import { buildShaftLiftsWad, SHAFTS, TRAVEL, FIRST_SHAFT, VANTAGE } from "./shaftlifts.mjs";

// [Doruk-Aksoy] Toward the room's bare west wall, no shaft in view.
export const AWAY = { ...VANTAGE, angle: 180 };
// [Doruk-Aksoy] The largest block difference from the picture facing away, which a frame that shows the shafts exceeds.
export const TURNED_DIFF = 20;
const BOTTOM = SHAFTS[0].floor, TOP = BOTTOM + TRAVEL;
// [Doruk-Aksoy] By the first shaft's floor: down, a little way up, well up, and stopped at its top.
export const down = (s) => s?.floor <= BOTTOM + 2;
export const early = (s) => s?.floor >= BOTTOM + 12 && s.floor <= BOTTOM + 26;
export const late = (s) => s?.floor >= BOTTOM + 38 && s.floor <= BOTTOM + 54;
export const stopped = (s) => s?.floor === TOP;

async function waitFor(c, holds) {
  for (let tries = 0; tries < 200; tries++) {
    if (holds((await c.rpc("world.sectorstate", { first: FIRST_SHAFT, count: 1 }))?.sectors?.[0])) return;
    await cap.waitTics(c, 2);
  }
  throw new Error("unseenlifts: the first shaft's floor never got there");
}
const face = (vantage) => (c) => c.rpc("player.setpos", vantage);
// [Doruk-Aksoy] Turned away with the shafts down, so all they do from there on goes unseen.
async function turnAway(c) {
  await waitFor(c, down);
  await face(AWAY)(c);
}

export const PAUSES = [
  { key: "halfway", name: "first seen halfway", before: turnAway, holds: late, once: face(VANTAGE) },
  { key: "stopped", name: "first seen once stopped", before: turnAway, holds: stopped, once: face(VANTAGE) },
  { key: "turned", name: "turned to as they move", before: async (c) => { await turnAway(c); await waitFor(c, early); await face(VANTAGE)(c); }, holds: late },
];

export function judgeUnseen(label, pauses) {
  const unturned = pauses.find((p) => p.held && p.turned !== null && !(p.turned > TURNED_DIFF));
  const fault = pausesFault(pauses) ?? (unturned ? `the frame paused ${unturned.name} shows no shaft` : null);
  return fault ? { line: `FAIL ${label}: ${fault}`, failed: 1 } : { line: `PASS ${label}: ${pausesLine(pauses)}`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  const outDir = tempDir("unseenlifts-");
  await face(AWAY)(c);
  await cap.sleep(500);
  const away = await captureVulkan(c, path.join(outDir, "away.png"));
  await face(VANTAGE)(c);
  await cap.exec(c, `puke ${START_SCRIPT}`);
  // [Doruk-Aksoy] One whole trip in view first, so every wall has been baked and lifted before it moves unseen.
  await cap.waitTics(c, 3 * TRAVEL);
  await cap.exec(c, "cl_capfps 1");
  const pauses = [];
  for (const pause of PAUSES) {
    const p = await pausedFrames(c, pause, FIRST_SHAFT, outDir);
    pauses.push({ ...p, turned: away && p.shot ? boxDiffMax(decodePNG(p.shot), decodePNG(away), PICTURE_BOX) : null });
  }
  await cap.exec(c, "cl_capfps 0");
  return judgeUnseen(label, pauses);
}

runScenarioIfMain(import.meta.url, () => ({ name: "unseenlifts", wad: buildShaftLiftsWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
