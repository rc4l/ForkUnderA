// [Doruk-Aksoy] The backend's start-up fallback, with UZDoom (Legacy) gone: exit 0 when a launch whose Vulkan device fails (fua_dev_vulkan_fail) says why and draws Freedoom MAP01 on OpenGL, one whose UZDoom pretends 4.1 (fua_dev_opengl_version) says why and draws on Vulkan, 4.3 and the driver's own stay on OpenGL, and one where neither starts stops with a fatal error naming both.
//
// usage:  node scenarios/devicefallback.mjs [port]
import fs from "node:fs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { withLockedInstance, apiArgs } from "../src/play.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { resolveEngine, slashed, launchInstance, stopInstance, fatalFromLog } from "../src/launch.mjs";
import { decodePNG, px } from "../src/pngcore.mjs";
import * as cap from "../src/capture.mjs";
import * as ui from "../src/ui.mjs";

const VULKAN_FAILS = /Vulkan could not start \(fua_dev_vulkan_fail pretends no Vulkan device can be made\)/;
const GL41_FAILS = /OpenGL could not start \(OpenGL 4\.1 is below the 4\.3 the backend's storage buffers need on [^)]+\)/;

// [Doruk-Aksoy] Each launch: the API it asks for, the settings seeded before video starts, the renderer it must end on and the log line saying why it fell back, or the fatal error it must stop with.
export const CASES = [
  { name: "vulkanfails", api: "vulkan", startCvars: { fua_dev_vulkan_fail: 1 }, want: "opengl", fallback: new RegExp(`${VULKAN_FAILS.source}; drawing with OpenGL instead`) },
  { name: "gl41", api: "opengl", startCvars: { fua_dev_opengl_version: "4.1" }, want: "vulkan", fallback: new RegExp(`${GL41_FAILS.source}; drawing with Vulkan instead`) },
  { name: "gl43", api: "opengl", startCvars: { fua_dev_opengl_version: "4.3" }, want: "opengl", fallback: null },
  { name: "own", api: "opengl", startCvars: {}, want: "opengl", fallback: null },
  { name: "neither", api: "vulkan", startCvars: { fua_dev_vulkan_fail: 1, fua_dev_opengl_version: "4.1" }, want: null, fatal: new RegExp(`^No renderer could start: ${VULKAN_FAILS.source}; ${GL41_FAILS.source}\\.`) },
];

// [Doruk-Aksoy] Distinct colours a frame must hold to count as a drawn level, where a blank or one-colour frame holds a handful.
export const DRAWN_COLOURS = 32;
// [Doruk-Aksoy] How long a launch where no device starts is given to reach its fatal error.
export const FATAL_WAIT_MS = 60000;

// [Doruk-Aksoy] How many distinct colours a decoded frame holds, sampled every fourth pixel each way.
export function frameColours(img) {
  const seen = new Set();
  for (let y = 0; y < img.h; y += 4) for (let x = 0; x < img.w; x += 4) seen.add(px(img, x, y).slice(0, 3).join(","));
  return seen.size;
}

// [Doruk-Aksoy] What is wrong with one launch that drew: the renderer it ended on, its log's word on a fallback, and, after one, whether the level was drawn.
export function judgeFallback(c, { mode, log, colours }) {
  const faults = [];
  if (mode !== c.want) faults.push(`it draws with ${mode || "no renderer"}, not ${c.want}`);
  if (c.fallback && !c.fallback.test(log)) faults.push("its log never says why its first API could not start");
  if (!c.fallback && /could not start/.test(log)) faults.push(`its log says a device could not start: ${(/[^\n]*could not start[^\n]*/.exec(log) || [""])[0].trim()}`);
  if (c.fallback && colours !== null && colours < DRAWN_COLOURS) faults.push(`its frame holds ${colours} colours, not a drawn level`);
  return faults;
}

// [Doruk-Aksoy] What is wrong with a launch where no device may start: no fatal error, or one that does not name each API's failure.
export function judgeFatal(c, fatal) {
  if (!fatal) return ["it never stopped with a fatal error"];
  return c.fatal.test(fatal) ? [] : [`its fatal error does not name both failures: ${fatal.split("\n")[0]}`];
}

// [Doruk-Aksoy] The fatal error a launch's log comes to hold within ms, polled, or null.
async function fatalWithin(inst, ms) {
  const until = Date.now() + ms;
  const read = () => fatalFromLog(fs.existsSync(inst.stdioLog) ? fs.readFileSync(inst.stdioLog, "utf8") : "");
  while (Date.now() < until && !read() && inst.proc.exitCode == null) await cap.sleep(250);
  return read();
}

async function launchesDrawing(c, port, exe) {
  return withLockedInstance({ port, map: "MAP01", iwad: FREEDOOM2, api: c.api, startCvars: c.startCvars, extra: MUTE }, async (cl, inst) => {
    await cap.waitTics(cl, 35);
    const mode = cap.launchModeOf(await cap.exec(cl, cap.RENDERER_PROBE, { quietMs: 300 }));
    const colours = c.fallback && mode === c.want ? frameColours(decodePNG((await ui.screenshot(cl, exe, `sweep/devicefallback_${c.name}`)).path)) : null;
    return judgeFallback(c, { mode, log: readEngineLog(inst), colours });
  });
}

async function launchesFatal(c, port) {
  const inst = await launchInstance({ port, map: "MAP01", iwad: FREEDOOM2, extraArgs: apiArgs(c.api), startCvars: c.startCvars, cvars: MUTE });
  try {
    return judgeFatal(c, await fatalWithin(inst, FATAL_WAIT_MS));
  } finally {
    await stopInstance(inst);
  }
}

export async function compareDeviceFallback({ port = 7796 }) {
  const lines = [];
  let failed = 0;
  const exe = slashed(resolveEngine());
  for (const c of CASES) {
    const label = `MAP01 ${c.name}`;
    try {
      const faults = c.fatal ? await launchesFatal(c, port) : await launchesDrawing(c, port, exe);
      if (faults.length) { lines.push(`FAIL ${label}: ${faults.join("; ")}`); failed++; }
      else if (c.fatal) lines.push(`PASS ${label}: neither device starts, and the fatal error names both`);
      else lines.push(`PASS ${label}: draws with ${c.want}${c.fallback ? ", the log saying why its first API could not start" : ""}`);
    } catch (e) {
      lines.push(`FAIL ${label}: ${e.message}`);
      failed++;
    }
  }
  return { lines, failed };
}

// [Doruk-Aksoy] No sides, so the suite's OpenGL pass leaves it: it chooses each launch's API itself.
runScenarioIfMain(import.meta.url, () => ({ name: "devicefallback", sides: [] }), compareDeviceFallback);
