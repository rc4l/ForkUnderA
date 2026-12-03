// [Doruk-Aksoy] The presented picture fills the window after it changes size: exit 0 when the window, captured from the compositor, shows the engine's own frame at its client size, at launch, after vid_setsize grows and shrinks it, and after its frame is dragged.
//
// usage:  node scenarios/windowresize.mjs [port], or fuactl scenarios windowresize [--opengl]
// OpenGL's swapchain kept the size it was made at, so a larger window showed the picture over black and a smaller one cut it off.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, sideApi, assertLaunchMode } from "../src/template.mjs";
import { apiArgs, launchMode } from "../src/play.mjs";
import { worstBlocks } from "./gpusprites.mjs";

// [Doruk-Aksoy] A lit room seen from inside, still, with no weapon or HUD, so two captures of one moment match.
export function buildWindowResizeWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel: 255 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] The window as launched, then vid_setsize's client areas, then its frame dragged to an outer size.
export const STEPS = [
  { name: "launched" },
  { name: "grown", setsize: [1100, 700] },
  { name: "shrunk", setsize: [700, 450] },
  { name: "dragged", drag: [1000, 680] },
];
// [Doruk-Aksoy] The worst 16-pixel block the window and the engine's frame may differ by: the present copies the frame, so this is rounding only.
export const CEILING = 4;
const CVARS = { vid_maxfps: 0, vid_vsync: 0, i_pauseinbackground: 0, fua_render_in_background: 1, snd_sfxvolume: 0, snd_musicvolume: 0,
  show_messages: 0, screenblocks: 12, r_drawplayersprites: 0, crosshair: 0 };

// [Doruk-Aksoy] Whether the window's capture shows what was presented: a hidden desktop's compositor never takes OpenGL's present, leaving the GDI paint from before it, and the engine's own shot has the window's size even when the present does not.
export function windowShowsPresent(api, hidden) {
  return !(hidden && api === "opengl");
}

// [Doruk-Aksoy] What is wrong with one step: no capture of the window or of the engine's frame, the two of other sizes, vid_setsize's size not taken, or the window showing something other than the frame.
export function judgeStep(step, shot, window, frame, ceiling = CEILING) {
  if (!shot || !shot.ok || !window) return `${step.name}: the window could not be captured`;
  if (!frame) return `${step.name}: the engine's frame could not be captured`;
  if (step.setsize && (window.w !== step.setsize[0] || window.h !== step.setsize[1]))
    return `${step.name}: the client area is ${window.w}x${window.h}, not the ${step.setsize.join("x")} asked for`;
  if (window.w !== frame.w || window.h !== frame.h) return `${step.name}: the window is ${window.w}x${window.h} and the engine drew ${frame.w}x${frame.h}`;
  const worst = worstBlocks(window, frame, 1)[0];
  if (!(worst && worst.d <= ceiling)) return `${step.name}: the ${window.w}x${window.h} window shows another picture than the engine's frame, ${worst ? worst.d.toFixed(1) : "?"} apart at ${worst ? `${worst.x},${worst.y}` : "?"}`;
  return null;
}

export async function compareWindowResize({ port = 7874, sides } = {}) {
  if (process.platform !== "win32" && process.platform !== "linux") return { lines: ["skipped: it captures the window through Windows' compositor or an X server"], failed: 0, skipped: true };
  const { launchInstance, stopInstance, enginePid, launchesHidden } = await import("../src/launch.mjs");
  const api = sideApi({ sides });
  if (!windowShowsPresent(api, launchesHidden({ focus: false }))) return { lines: ["skipped: a hidden desktop's compositor never shows OpenGL's present (run it with --visible)"], failed: 0, skipped: true };
  const { attach } = await import("../src/session.mjs");
  const { exec, sleep, waitInLevel } = await import("../src/capture.mjs");
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");
  const { shotEngineWindow, resizeEngineWindow } = await import("../src/window.mjs");
  const outDir = fs.mkdtempSync(path.join(os.tmpdir(), "windowresize-"));
  const wadPath = path.join(outDir, "windowresize.wad");
  fs.writeFileSync(wadPath, buildWindowResizeWad());
  const inst = await launchInstance({ port, engine: process.env.FUACTL_ENGINE, map: "MAP01", iwad: FREEDOOM2, focus: false, cvars: CVARS, extraArgs: [...apiArgs(api), "-file", wadPath] });
  const c = await attach(inst);
  const lines = [];
  let failed = 0;
  try {
    await assertLaunchMode(c, api, launchMode({ api }));
    await waitInLevel(c, 120000);
    for (const step of STEPS) {
      if (step.setsize) await exec(c, `vid_setsize ${step.setsize[0]} ${step.setsize[1]}`, { quietMs: 200 });
      if (step.drag && !resizeEngineWindow(enginePid(inst), step.drag[0], step.drag[1])) throw new Error(`${step.name}: the window could not be sized`);
      await sleep(1500);
      const windowFile = path.join(outDir, `${step.name}-window.png`), frameFile = path.join(outDir, `${step.name}-frame.png`);
      const shot = shotEngineWindow(enginePid(inst), windowFile);
      const frame = await captureVulkan(c, frameFile);
      const fault = judgeStep(step, shot, shot && shot.ok ? decodePNG(windowFile) : null, frame ? decodePNG(frameFile) : null);
      if (fault) failed++;
      lines.push(fault ? `FAIL ${fault}` : `PASS ${step.name}: the ${shot.width}x${shot.height} window shows the engine's frame`);
    }
  } finally {
    c.close();
    await stopInstance(inst);
  }
  return { lines: [...lines, `frames in ${outDir}`], failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "windowresize" }), compareWindowResize);
