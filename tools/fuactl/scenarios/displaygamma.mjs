// [Doruk-Aksoy] Gamma, contrast and brightness reach the window and nothing else: exit 0 when each setting's presented picture, and the window itself captured from the compositor, is the engine's frame through the curve the monitor's gamma ramp used to hold, the frame a screenshot reads staying as drawn.
//
// usage:  node scenarios/displaygamma.mjs [port], or fuactl scenarios displaygamma [--opengl --d3d11 --d3d12]
// An engine from before the present shader's curve leaves both pictures as the frame, since it set the monitor's ramp instead.
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, sideApi, assertLaunchMode } from "../src/template.mjs";
import { apiArgs, launchMode } from "../src/play.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { windowShowsPresent } from "./windowresize.mjs";

// [Doruk-Aksoy] A still room with a dark, a middle and a bright part, so every stretch of the curve has pixels on it.
export function buildDisplayGammaWad() {
  const m = new UdmfMap();
  const lights = [64, 144, 255];
  lights.forEach((lightlevel, i) => m.room(i * 320, 0, 256, 512, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel },
    () => ({ side: { texturemiddle: "STARTAN2" } })));
  m.thing({ x: 128, y: 64, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] Where the picture is taken from: each room in turn.
export const ROOMS = [{ x: 128, y: 64, z: 0, angle: 90 }, { x: 448, y: 64, z: 0, angle: 90 }, { x: 768, y: 64, z: 0, angle: 90 }];

export const SETTINGS = [
  { name: "default", gamma: 1, contrast: 1, brightness: 0 },
  { name: "gamma 2", gamma: 2, contrast: 1, brightness: 0 },
  { name: "gamma 0.75", gamma: 0.75, contrast: 1, brightness: 0 },
  { name: "contrast 1.8", gamma: 1, contrast: 1.8, brightness: 0 },
  { name: "brightness -0.3", gamma: 1, contrast: 1, brightness: -0.3 },
  { name: "all three", gamma: 1.5, contrast: 1.3, brightness: 0.2, window: true },
  { name: "default again", gamma: 1, contrast: 1, brightness: 0, window: true },
];

const CVARS = { vid_maxfps: 0, vid_vsync: 0, i_pauseinbackground: 0, fua_render_in_background: 1, snd_sfxvolume: 0, snd_musicvolume: 0,
  show_messages: 0, screenblocks: 12, r_drawplayersprites: 0, crosshair: 0, vid_fua_dynres: 0 };

// [Doruk-Aksoy] The level the monitor's ramp showed for one, by the ramp's own formula.
export function rampLevel({ gamma, contrast, brightness }, level) {
  let v = level * contrast - (contrast - 1) * 127;
  if (gamma !== 1) v = Math.pow(Math.max(v, 0), 1 / gamma) / Math.pow(255, 1 / gamma - 1);
  return Math.min(Math.max(v + brightness * 128, 0), 255);
}

// [Doruk-Aksoy] The levels a shown pixel may have for each frame level: the frame is 16 bits and its capture rounded to 8, so the curve is taken half a level either side, and one level more for the shown picture's own rounding.
export function shownBounds(setting) {
  return Array.from({ length: 256 }, (_, l) => [rampLevel(setting, l - 0.51) - 1, rampLevel(setting, l + 0.51) + 1]);
}

// [Doruk-Aksoy] What is wrong with a shown picture against its frame, or null: a missing one, another size, or pixels off the curve.
export function judgeShown(label, setting, frame, shown) {
  if (!frame || !shown) return `${label}: ${frame ? "the shown picture" : "the frame"} could not be captured`;
  if (frame.w !== shown.w || frame.h !== shown.h) return `${label}: the shown picture is ${shown.w}x${shown.h} and the frame ${frame.w}x${frame.h}`;
  const bounds = shownBounds(setting);
  let off = 0, first = null;
  for (let i = 0; i < frame.w * frame.h; i++) for (let ch = 0; ch < 3; ch++) {
    const l = frame.data[i * frame.channels + ch], s = shown.data[i * shown.channels + ch];
    if (s >= bounds[l][0] && s <= bounds[l][1]) continue;
    off++;
    first = first || `level ${l} shown as ${s}, not ${rampLevel(setting, l).toFixed(1)}`;
  }
  const share = off / (frame.w * frame.h * 3);
  return share > 0.0005 ? `${label}: ${(share * 100).toFixed(1)}% of the picture is off the curve (${first})` : null;
}

// [Doruk-Aksoy] What is wrong with the frame under a setting against the one under the default, or null: a screenshot must not change with gamma.
export function judgeFrameKept(label, before, after) {
  if (!before || !after) return `${label}: the frame could not be captured`;
  if (before.data.length !== after.data.length) return `${label}: the frame changed size`;
  let worst = 0;
  for (let i = 0; i < before.data.length; i++) worst = Math.max(worst, Math.abs(before.data[i] - after.data[i]));
  return worst > 1 ? `${label}: the frame a screenshot reads changed by up to ${worst} levels` : null;
}

// [Doruk-Aksoy] How many levels a frame uses, since a picture of one flat colour would test one point of the curve.
export function levelsIn(image) {
  const seen = new Set();
  for (let i = 0; i < image.w * image.h; i++) seen.add(image.data[i * image.channels]);
  return seen.size;
}

export async function compareDisplayGamma({ port = 7874, sides } = {}) {
  const { launchInstance, stopInstance, enginePid, launchesHidden } = await import("../src/launch.mjs");
  const { attach } = await import("../src/session.mjs");
  const { exec, sleep, waitInLevel } = await import("../src/capture.mjs");
  const { captureVulkan, moveTo } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");
  const { shotEngineWindow } = await import("../src/window.mjs");
  const api = sideApi({ sides });
  const capturesWindow = (process.platform === "win32" || process.platform === "linux") && windowShowsPresent(api, launchesHidden({ focus: false }));
  const outDir = tempDir("displaygamma-");
  const wadPath = path.join(outDir, "displaygamma.wad");
  fs.writeFileSync(wadPath, buildDisplayGammaWad());
  const inst = await launchInstance({ port, engine: process.env.FUACTL_ENGINE, map: "MAP01", iwad: FREEDOOM2, focus: false, cvars: { ...CVARS, ...((sides && sides[0].cvars) || {}) }, extraArgs: [...apiArgs(api), "-file", wadPath] });
  const c = await attach(inst);
  const lines = [];
  let failed = 0;
  const say = (fault, pass) => { if (fault) failed++; lines.push(fault ? `FAIL ${fault}` : `PASS ${pass}`); };
  const picture = async (name, presented) => {
    const file = path.join(outDir, `${name.replace(/[^a-z0-9.-]+/gi, "_")}.png`);
    const got = await captureVulkan(c, file, { presented });
    return got ? decodePNG(file) : null;
  };
  try {
    await assertLaunchMode(c, api, launchMode({ api }));
    await waitInLevel(c, 120000);
    const levels = [];
    for (const [r, at] of ROOMS.entries()) {
      await moveTo(c, at);
      await c.rpc("sim.pause", {});
      let plain = null;
      for (const s of SETTINGS) {
        await exec(c, `gamma ${s.gamma}; vid_contrast ${s.contrast}; vid_brightness ${s.brightness}`);
        const label = `room ${r + 1}, ${s.name}`;
        const frame = await picture(`${r}-${s.name}-frame`, false);
        plain = plain || frame;
        say(judgeShown(label, s, frame, await picture(`${r}-${s.name}-shown`, true)), `${label}: presented on the curve`);
        const kept = judgeFrameKept(label, plain, frame);
        if (kept) say(kept);
        if (!s.window || !capturesWindow) continue;
        await sleep(500);
        const file = path.join(outDir, `${r}-${s.name.replace(/ /g, "_")}-window.png`);
        const shot = shotEngineWindow(enginePid(inst), file);
        say(judgeShown(`${label}, the window`, s, frame, shot && shot.ok ? decodePNG(file) : null), `${label}: the window shows it`);
      }
      if (plain) levels.push(levelsIn(plain));
      await c.rpc("sim.resume", {});
    }
    say(Math.max(0, ...levels) >= 32 ? null : `the pictures use too few levels to judge a curve (${levels.join(", ")})`, `the rooms' pictures use ${levels.join(", ")} levels`);
    if (!capturesWindow) lines.push("the window itself was not captured: a hidden desktop's compositor never shows OpenGL's present");
  } finally {
    c.close();
    await stopInstance(inst);
  }
  return { lines: [...lines, `frames in ${outDir}`], failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "displaygamma", sides: [{ name: "vk" }] }), compareDisplayGamma);
