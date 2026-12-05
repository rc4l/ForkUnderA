// [Doruk-Aksoy] The backend's GPU pass timers: exit 0 when, a second into Freedoom MAP01, gpu/frame_ms, gpu/world_ms and gpu/2d_ms each read a finished time above 0 and under MAX_MS, the world a real share of the frame, on Vulkan and, in the suite's OpenGL pass, on OpenGL.
//
// usage:  node scenarios/gputimers.mjs [port]
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { wad } from "../src/udmf.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";

export const TIMERS = ["gpu/frame_ms", "gpu/world_ms", "gpu/2d_ms"];
// [Doruk-Aksoy] A pass of a small map taking this long has read a stale or garbage query, not a time.
export const MAX_MS = 250;
// [Doruk-Aksoy] Slack on the world fitting in its frame, as each gauge holds its own newest finished query.
export const FRAME_SLACK = 1.5;
// [Doruk-Aksoy] The least share of its frame the world can take, as GL read 0.000 ms of a 0.471 ms frame when its nested query never recorded.
export const WORLD_SHARE = 0.1;

// [Doruk-Aksoy] What is wrong with the timers' last readings: missing, not above 0, past MAX_MS, or a world longer than its frame.
export function judgeTimers(read) {
  const faults = [];
  for (const name of TIMERS) {
    const v = read[name];
    if (typeof v !== "number" || Number.isNaN(v)) faults.push(`${name} has no reading`);
    else if (v <= 0) faults.push(`${name} reads ${v}, no finished time`);
    else if (v > MAX_MS) faults.push(`${name} reads ${v.toFixed(2)} ms, past ${MAX_MS}`);
  }
  const frame = read["gpu/frame_ms"], world = read["gpu/world_ms"];
  if (frame > 0 && world > frame * FRAME_SLACK) faults.push(`the world took ${world.toFixed(3)} ms of a ${frame.toFixed(3)} ms frame`);
  if (frame > 0 && world >= 0 && world < frame * WORLD_SHARE) faults.push(`the world took ${world.toFixed(3)} ms of a ${frame.toFixed(3)} ms frame, under ${WORLD_SHARE * 100}% of it`);
  return faults;
}

// [Doruk-Aksoy] Each timer's last reading from one fua_stats json listing, so all three come from the same moment.
export function timerReadings(rows) {
  return Object.fromEntries(TIMERS.map((name) => [name, (rows.find((r) => r.name === name) || {}).last]));
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("sim.resume", {}).catch(() => {});
  await cap.waitTics(c, 35);
  const read = timerReadings(parseConsoleJson(await cap.exec(c, "fua_stats json gpu/", cap.SLOW_COMMAND)));
  const faults = judgeTimers(read);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: GPU frame ${read["gpu/frame_ms"].toFixed(3)} ms, world ${read["gpu/world_ms"].toFixed(3)} ms, 2D ${read["gpu/2d_ms"].toFixed(3)} ms`, failed: 0 };
}

export const SIDES = [{ name: "vk" }];

runScenarioIfMain(import.meta.url, () => ({ name: "gputimers", wad: wad([]), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
