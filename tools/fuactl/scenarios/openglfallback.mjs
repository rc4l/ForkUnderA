// [Doruk-Aksoy] The OpenGL backend's start-up check: exit 0 when a -opengl launch whose GL pretends 4.1 (fua_dev_opengl_version, seeded before video starts) says why and draws Freedoom MAP01 with GL (Legacy) instead, and one pretending 4.3 or reporting its own version stays on the OpenGL backend.
//
// usage:  node scenarios/openglfallback.mjs [port]
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { withLockedInstance } from "../src/play.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { resolveEngine, slashed } from "../src/launch.mjs";
import { decodePNG, px } from "../src/pngcore.mjs";
import * as cap from "../src/capture.mjs";
import * as ui from "../src/ui.mjs";

// [Doruk-Aksoy] Each pretended GL_VERSION, the renderer the launch must end on, and whether its log must give the fallback's reason; 4.3 passes here through ARB_clip_control.
export const CASES = [
  { name: "gl41", version: "4.1", want: "gl", fallback: /OpenGL could not start \(OpenGL 4\.1 is below the 4\.3 the backend's storage buffers need on [^)]+\); drawing with GL \(Legacy\) instead/ },
  { name: "gl43", version: "4.3", want: "opengl", fallback: null },
  { name: "own", version: "", want: "opengl", fallback: null },
];

// [Doruk-Aksoy] Distinct colours a frame must hold to count as a drawn level, where a blank or one-colour frame holds a handful.
export const DRAWN_COLOURS = 32;

// [Doruk-Aksoy] How many distinct colours a decoded frame holds, sampled every fourth pixel each way.
export function frameColours(img) {
  const seen = new Set();
  for (let y = 0; y < img.h; y += 4) for (let x = 0; x < img.w; x += 4) seen.add(px(img, x, y).slice(0, 3).join(","));
  return seen.size;
}

// [Doruk-Aksoy] What is wrong with one launch: the renderer it ended on, its log's word on the fallback, and, after a fallback, whether GL drew the level.
export function judgeFallback(c, { mode, log, colours }) {
  const faults = [];
  if (mode !== c.want) faults.push(`it draws with ${mode || "no renderer"}, not ${c.want}`);
  if (c.fallback && !c.fallback.test(log)) faults.push("its log never says why OpenGL could not start");
  if (!c.fallback && /OpenGL could not start/.test(log)) faults.push(`its log says OpenGL could not start: ${(/OpenGL could not start[^\n]*/.exec(log) || [""])[0].trim()}`);
  if (c.fallback && colours !== null && colours < DRAWN_COLOURS) faults.push(`GL (Legacy)'s frame holds ${colours} colours, not a drawn level`);
  return faults;
}

export async function compareOpenGLFallback({ port = 7796 }) {
  const lines = [];
  let failed = 0;
  const exe = slashed(resolveEngine());
  for (const c of CASES) {
    const label = `MAP01 ${c.name}`;
    try {
      const faults = await withLockedInstance({ port, map: "MAP01", iwad: FREEDOOM2, api: "opengl", startCvars: c.version ? { fua_dev_opengl_version: c.version } : {}, extra: MUTE }, async (cl, inst) => {
        await cap.waitTics(cl, 35);
        const mode = cap.launchModeOf(await cap.exec(cl, cap.RENDERER_PROBE, { quietMs: 300 }));
        const colours = c.fallback && mode === "gl" ? frameColours(decodePNG((await ui.screenshot(cl, exe, `sweep/openglfallback_${c.name}`)).path)) : null;
        return judgeFallback(c, { mode, log: readEngineLog(inst), colours });
      });
      if (faults.length) { lines.push(`FAIL ${label}: ${faults.join("; ")}`); failed++; }
      else lines.push(`PASS ${label}: GL ${c.version || "as reported"} draws with ${c.want === "gl" ? "GL (Legacy), the log saying why" : "the OpenGL backend"}`);
    } catch (e) {
      lines.push(`FAIL ${label}: ${e.message}`);
      failed++;
    }
  }
  return { lines, failed };
}

// [Doruk-Aksoy] No sides, so the suite's OpenGL pass leaves it: it chooses each launch's API itself.
runScenarioIfMain(import.meta.url, () => ({ name: "openglfallback", sides: [] }), compareOpenGLFallback);
