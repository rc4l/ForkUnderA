// [Doruk-Aksoy] A crowd summoned mid-level grows the level's buffers after every material it draws has its binding: exit 0 when the growth replaced buffers,
// made no material's layer row again (each one is made with its material's binding, so a row made again means every binding was), and left no binding holding a stale level buffer;
// and when the materials' bindings share a few layer rows, since materials with the same row share it.
//
// usage:  node scenarios/levelbuffergrow.mjs [port], or fuactl scenarios levelbuffergrow [--opengl]
// Before the fix, OpenGL dropped and remade every material's binding and row at each growth, hundreds a time in Complex Doom.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { runScenarioIfMain, FREEDOOM2, assertLaunchMode, sideApi, sideApiArgs } from "../src/template.mjs";
import { launchMode } from "../src/play.mjs";
import { buildHubReturnPk3, crowdSteps, CVARS, LOOK, CROWD_LOOK } from "./hubreturn.mjs";

// [Doruk-Aksoy] The name the layer-row buffers are made under (dgpipelines.cpp's LayerRowBuffer).
export const LAYER_ROW = "fua material layer row";

// [Doruk-Aksoy] How many objects of `kind` named `name` fua_dg_made's report lists, 0 where it lists none.
export function madeCount(report, kind, name) {
  for (const line of String(report || "").split(/\r?\n/)) {
    const m = /^\s+(\S+)\s+(\d+)\s+frame\s+\d+\s+(.*?)\s*$/.exec(line);
    if (m && m[1] === kind && m[3] === name) return Number(m[2]);
  }
  return 0;
}

// [Doruk-Aksoy] The most layer rows the first map's materials hold between them: the bare row, and its red shader's should that differ, since materials with the same row share it.
export const ROW_CEILING = 2;

// [Doruk-Aksoy] fua_dg_srbcost's material bindings and layer rows live, NaN for one it does not print.
export function srbCounts(text) {
  const t = String(text || "");
  const bindings = /material SRBs live: \d+ cached \+ \d+ batch = (\d+)/.exec(t), rows = /material layer rows live: (\d+)/.exec(t);
  return { bindings: bindings ? Number(bindings[1]) : NaN, rows: rows ? Number(rows[1]) : NaN };
}

// [Doruk-Aksoy] The verdict: buffers replaced by the crowd, no layer row made by it, the materials' bindings sharing a few rows, no stale binding committed.
export function judgeLevelBufferGrow({ replaced, rowsMade, live, stale }) {
  const lines = [];
  let failed = 0;
  const say = (ok, line) => { lines.push(`${ok ? "PASS" : "FAIL"} ${line}`); if (!ok) failed++; };
  say(replaced > 0, `the summoned crowd replaced level buffers ${replaced} times mid-level`);
  say(rowsMade === 0, `${rowsMade} material layer rows made again by that growth`);
  say(live.rows <= ROW_CEILING, `${live.bindings} material bindings share ${live.rows} layer rows, at most ${ROW_CEILING}`);
  say(stale === 0, `${stale} bindings committed holding a stale level buffer`);
  return { lines, failed };
}

export async function runLevelBufferGrow({ port, engine, outDir, api = "vulkan", apiArgs = [] }) {
  const { launchInstance, stopInstance } = await import("../src/launch.mjs");
  const { attach } = await import("../src/session.mjs");
  const cap = await import("../src/capture.mjs");
  const { parseConsoleJson } = await import("../src/telemetry.mjs");
  const pk3Path = path.join(outDir, "levelbuffergrow.pk3");
  fs.writeFileSync(pk3Path, buildHubReturnPk3());
  const inst = await launchInstance({ port, engine, map: "MAP01", iwad: FREEDOOM2, focus: false, cvars: CVARS, extraArgs: [...apiArgs, "-file", pk3Path] });
  const c = await attach(inst);
  const gauge = async (name) => (parseConsoleJson(await cap.exec(c, `fua_stats json ${name}`, cap.SLOW_COMMAND)).find((r) => r.name === name) || {}).last ?? NaN;
  const rows = async () => madeCount(await cap.exec(c, "fua_dg_made", { quietMs: 300 }), "buffer", LAYER_ROW);
  const view = async (at) => { await c.rpc("player.setpos", at); await cap.waitTics(c, 35); };
  try {
    await cap.waitInLevel(c);
    await assertLaunchMode(c, api, launchMode({ api }));
    await cap.exec(c, "god", { quietMs: 100 });
    // [Doruk-Aksoy] Every material the crowd's frames draw seen first: both rooms, and one bonus in the far room.
    await view(LOOK);
    await c.rpc("player.setpos", crowdSteps(1, 1)[0].at);
    await cap.exec(c, "summon HealthBonus", { quietMs: 100 });
    await view(CROWD_LOOK);
    const rowsBefore = await rows(), replacedBefore = await gauge("gpu/level_buffers_replaced");
    for (const step of crowdSteps()) { await c.rpc("player.setpos", step.at); await cap.exec(c, step.line, { quietMs: 100 }); }
    await view(CROWD_LOOK);
    return judgeLevelBufferGrow({
      replaced: (await gauge("gpu/level_buffers_replaced")) - replacedBefore,
      rowsMade: (await rows()) - rowsBefore,
      live: srbCounts(await cap.exec(c, "fua_dg_srbcost", { quietMs: 300 })),
      stale: await gauge("gpu/stale_level_bindings"),
    });
  } finally {
    c.close();
    await stopInstance(inst);
  }
}

// [Doruk-Aksoy] Run by `fuactl scenarios levelbuffergrow` on the API its side asks for, or directly.
export async function compareLevelBufferGrow(opts = {}) {
  const outDir = fs.mkdtempSync(path.join(os.tmpdir(), "levelbuffergrow-"));
  return runLevelBufferGrow({ port: opts.port ?? 7797, engine: process.env.FUACTL_ENGINE, outDir, api: sideApi(opts), apiArgs: sideApiArgs(opts) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "levelbuffergrow" }), compareLevelBufferGrow);
