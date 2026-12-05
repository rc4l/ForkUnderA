// [Doruk-Aksoy] The backend's start-up fallback: exit 0 when a launch whose Vulkan device fails (fua_dev_fail_apis) says why and draws Freedoom MAP01 on OpenGL, one whose OpenGL pretends 4.1 (fua_dev_opengl_version) says why and draws on Vulkan, 4.3 and the driver's own stay on OpenGL, a Direct3D build falls on through Direct3D 12 and 11 and back from 11 to Vulkan, and one where nothing starts stops with a fatal error naming every API's failure.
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

const GL41_FAILS = /OpenGL could not start \(OpenGL 4\.1 is below the 4\.3 the backend's storage buffers need on [^)]+\)/;
// [Doruk-Aksoy] The order a launch falls through the desktop APIs, after the one it asked for.
export const FALLBACK_ORDER = ["vulkan", "opengl", "d3d12", "d3d11"];

// [Doruk-Aksoy] The log's reason an API could not start: OpenGL's pretended 4.1, any other the fua_dev_fail_apis list.
export function failureSource(api) {
  if (api === "opengl") return GL41_FAILS.source;
  const name = cap.BACKEND_API_NAMES[api];
  return `${name} could not start \\(fua_dev_fail_apis pretends no ${name} device can be made\\)`;
}

// [Doruk-Aksoy] A launch asking for api, with the APIs in failing pretending they cannot start, that must draw with want and say why each before it failed.
function fellBack(name, api, failing, want) {
  const startCvars = {};
  const listed = failing.filter((a) => a !== "opengl");
  if (listed.length) startCvars.fua_dev_fail_apis = listed.join(",");
  if (failing.includes("opengl")) startCvars.fua_dev_opengl_version = "4.1";
  const fallback = failing.length ? new RegExp(`${failing.map(failureSource).join("; ")}; drawing with ${cap.BACKEND_API_NAMES[want]} instead`) : null;
  return { name, api, startCvars, want, fallback };
}

// [Doruk-Aksoy] The APIs a build has, as dumprenderer lists them; Vulkan and OpenGL for a build that predates the list.
export function builtApisOf(text) {
  const m = /backend_apis_built=([^\r\n]*)/.exec(String(text || ""));
  return m ? m[1].split(",").filter(Boolean) : ["vulkan", "opengl"];
}

// [Doruk-Aksoy] Each launch for a build with these APIs: the API it asks for, the settings seeded before video starts, the renderer it must end on and the log line saying why it fell back, or the fatal error naming every API's failure when none may start.
export function casesFor(built) {
  const has = (a) => built.includes(a);
  const cases = [
    fellBack("vulkanfails", "vulkan", ["vulkan"], "opengl"),
    fellBack("gl41", "opengl", ["opengl"], "vulkan"),
    { name: "gl43", api: "opengl", startCvars: { fua_dev_opengl_version: "4.3" }, want: "opengl", fallback: null },
    fellBack("own", "opengl", [], "opengl"),
  ];
  if (has("d3d12")) cases.push(fellBack("tod3d12", "vulkan", ["vulkan", "opengl"], "d3d12"), fellBack("d3d12own", "d3d12", [], "d3d12"));
  if (has("d3d11")) {
    cases.push(fellBack("tod3d11", "vulkan", ["vulkan", "opengl", ...(has("d3d12") ? ["d3d12"] : [])], "d3d11"));
    cases.push(fellBack("d3d11fails", "d3d11", ["d3d11"], "vulkan"), fellBack("d3d11own", "d3d11", [], "d3d11"));
  }
  const order = FALLBACK_ORDER.filter(has);
  const none = fellBack("none", "vulkan", order, null);
  cases.push({ ...none, want: null, fallback: undefined, fatal: new RegExp(`^No renderer could start: ${order.map(failureSource).join("; ")}\\.`) });
  return cases;
}

// [Doruk-Aksoy] A build with Vulkan and OpenGL alone, as Linux has.
export const CASES = casesFor(["vulkan", "opengl"]);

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
  return c.fatal.test(fatal) ? [] : [`its fatal error does not name every API's failure: ${fatal.split("\n")[0]}`];
}

// [Doruk-Aksoy] The fatal error a launch's log comes to hold within ms, polled, or null.
async function fatalWithin(inst, ms) {
  const until = Date.now() + ms;
  const read = () => fatalFromLog(fs.existsSync(inst.stdioLog) ? fs.readFileSync(inst.stdioLog, "utf8") : "");
  while (Date.now() < until && !read() && inst.proc.exitCode == null) await cap.sleep(250);
  return read();
}

// [Doruk-Aksoy] A launch that must draw: its faults, and the APIs its build has.
async function launchesDrawing(c, port, exe) {
  return withLockedInstance({ port, map: "MAP01", iwad: FREEDOOM2, api: c.api, startCvars: c.startCvars, extra: MUTE }, async (cl, inst) => {
    await cap.waitTics(cl, 35);
    const probe = await cap.exec(cl, cap.RENDERER_PROBE, { quietMs: 300 });
    const mode = cap.launchModeOf(probe);
    const colours = c.fallback && mode === c.want ? frameColours(decodePNG((await ui.screenshot(cl, exe, `sweep/devicefallback_${c.name}`)).path)) : null;
    return { faults: judgeFallback(c, { mode, log: readEngineLog(inst), colours }), built: builtApisOf(probe) };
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
  // [Doruk-Aksoy] Vulkan and OpenGL's cases first, since every build has them; the first launch's dumprenderer then names the build's APIs, which decide the rest.
  let cases = CASES;
  let learned = false;
  for (let i = 0; i < cases.length; i++) {
    const c = cases[i];
    const label = `MAP01 ${c.name}`;
    try {
      let faults;
      if (c.fatal) faults = await launchesFatal(c, port);
      else {
        const drew = await launchesDrawing(c, port, exe);
        faults = drew.faults;
        if (!learned) { cases = casesFor(drew.built); learned = true; lines.push(`     the build has ${drew.built.join(", ")}`); }
      }
      if (faults.length) { lines.push(`FAIL ${label}: ${faults.join("; ")}`); failed++; }
      else if (c.fatal) lines.push(`PASS ${label}: no device starts, and the fatal error names each API's failure`);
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
