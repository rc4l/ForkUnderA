// [Doruk-Aksoy] skyboxwall's copied wall through a save and load: exit 0 when the wall shows its skybox, not the plain sky r_noskyboxes leaves, and draws the same once the save loads back.
//
// usage:  node scenarios/skyboxwallsave.mjs [port]
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { decodePNG, boxDiff } from "../src/pngcore.mjs";
import { moveTo, captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { buildSkyboxWallWad, VANTAGES, WALL_BOX } from "./skyboxwall.mjs";

// [Doruk-Aksoy] On the 0-255 scale boxDiff reads: the least the skybox and the plain sky differ by on the wall, and the most one still wall may differ by.
export const DREW = 5;
export const SAME = 0.5;

// [Doruk-Aksoy] The verdict from the wall's two diffs: skybox against plain sky, and before the save against after the load.
export function judgeWall(label, { sky, kept }) {
  if (sky === null || kept === null) return { line: `FAIL ${label}: a picture of the wall was not taken`, failed: 1 };
  if (!(sky > DREW)) return { line: `FAIL ${label}: the wall draws the same with skyboxes off (${sky.toFixed(3)}), so it shows no skybox`, failed: 1 };
  if (!(kept < SAME)) return { line: `FAIL ${label}: the wall draws differently after the save loads (${kept.toFixed(3)})`, failed: 1 };
  return { line: `PASS ${label}: the wall shows its skybox (${sky.toFixed(3)} from the plain sky) and keeps it through a save (${kept.toFixed(3)})`, failed: 0 };
}

const exec = (c, text) => cap.exec(c, text, { quietMs: 300 });

export async function judgeLaunch(c, inst, label) {
  const dir = path.join(os.tmpdir(), "fuactl-skyboxwallsave");
  fs.mkdirSync(dir, { recursive: true });
  const shot = async (name) => {
    await moveTo(c, VANTAGES[0].at);
    const f = await captureVulkan(c, path.join(dir, `${label.replace(/\W+/g, "_")}_${name}.png`).split(path.sep).join("/"));
    return f ? decodePNG(f) : null;
  };
  const diff = (a, b) => (a && b ? boxDiff(a, b, WALL_BOX, 1) : null);
  const before = await shot("before");
  await exec(c, "r_noskyboxes 1");
  const plain = await shot("plain");
  await exec(c, "r_noskyboxes 0");
  await exec(c, "save fuactl_skyboxwall.zds");
  await exec(c, "load fuactl_skyboxwall.zds");
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 5);
  const after = await shot("after");
  return judgeWall(label, { sky: diff(before, plain), kept: diff(before, after) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxwallsave", wad: buildSkyboxWallWad(), maps: ["MAP01"],
  sides: [{ name: "vk", launchCvars: { show_messages: 0 } }], judgeLaunch }), compareEachLaunch);
