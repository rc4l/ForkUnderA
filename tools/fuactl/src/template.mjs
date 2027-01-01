// [rc4l] Template-map regression harness: our backend against UZDoom on a generated wad, at fixed vantages, judged by box -- see the template-maps skill.
import crypto from "node:crypto";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { fileURLToPath, pathToFileURL } from "node:url";
import * as cap from "./capture.mjs";
import * as shot from "./shot.mjs";
import * as ui from "./ui.mjs";
import { withLockedInstance, launchMode, describeMode, apiArgs } from "./play.mjs";
import { resolveEngine, exited, slashed, launchInstance, stopInstance } from "./launch.mjs";
import { attach } from "./session.mjs";
import { crashHeadline } from "./crashes.mjs";
import { scaled } from "./timeouts.mjs";
import { decodePNG, boxDiff } from "./pngcore.mjs";
import { runSoak } from "./telemetry.mjs";
import { uzdoomVantageFrames, OURS_BESIDE_UZDOOM, HOLD_TICS, PINNED_SETTLE_TICS, ComputeUzdoomCvars, ComputeUzdoomCommands } from "./uzdoomvantage.mjs";
import { atLevel3, launchNetplay, closeNetplay, seamViolations, fillMisses, replicationMisses, setCrash, gamePortFor, assertGamePort, readEngineLog } from "./netplay.mjs";

// [rc4l] The repo's own Freedoom 2, found from this file so the harness runs from any checkout.
export const FREEDOOM2 = fileURLToPath(new URL("../../freedoom/freedoom2.wad", import.meta.url));
export const FREEDOOM1 = path.join(path.dirname(FREEDOOM2), "freedoom1.wad");

// [rc4l] The console lines a side runs once its level is up: each cvar, then its own commands (a re-bake, say).
export function sideCommands(side) {
  return [...Object.entries(side.cvars || {}).map(([k, v]) => `${k} ${v}`), ...(side.commands || [])];
}

// [rc4l] The console lines a side runs once it stands at a vantage, for a change the view's own walk has to see first.
export function vantageCommands(side) {
  return side.atVantage || [];
}

// [Doruk-Aksoy] The two sides a template compares by default: UZDoom, the reference, and our launch; a scenario may name its own, each with the cvars it sets.
export const UZDOOM_VS_OURS = [{ name: "uz", uzdoom: true }, { name: "vk" }];

// [Doruk-Aksoy] A side's launchCvars that silence it from the command line, before a map's music can start.
export const MUTE = Object.freeze({ snd_sfxvolume: 0, snd_musicvolume: 0 });

// [rc4l] Vulkan with the scene pinned at full scale against at half (features/dynres), for a pass that must land at half scale where it does at full.
export const FULL_VS_HALF = [{ name: "full", cvars: { fua_dg_dynres_force: 1 } }, { name: "half", cvars: { fua_dg_dynres_force: 0.5 } }];

// [rc4l] Whether a box's difference passes: at most its ceiling, and at least its floor when it must change.
export function boxWithin(d, { ceiling, floor }) {
  return (ceiling === undefined || d <= ceiling) && (floor === undefined || d >= floor);
}

// [rc4l] Mean |d| per box for one map, given each vantage's frame from both sides, as PASS/FAIL lines and a failure count.
export function judge(map, frames, boxes, size = [1280, 720], [a, b] = ["uz", "vk"]) {
  const lines = [];
  let failed = 0;
  for (const [vantage, f] of Object.entries(frames)) {
    const A = f[a], B = f[b];
    if (!A || !B) { lines.push(`FAIL ${map} ${vantage}: capture failed`); failed++; continue; }
    if (A.w !== size[0] || A.h !== size[1] || B.w !== A.w || B.h !== A.h) {
      lines.push(`FAIL ${map} ${vantage}: frame is ${A.w}x${A.h} / ${B.w}x${B.h}, boxes assume ${size[0]}x${size[1]}`);
      failed++;
      continue;
    }
    for (const [name, { box, ceiling, floor, block = 16, vantage: only, pair }] of Object.entries(boxes)) {
      // [rc4l] A box naming a vantage is judged only there, for scenes whose vantages look at different parts of the frame.
      if (only && only !== vantage) continue;
      // [rc4l] A box naming a pair of captures (compareSequence) is judged between those two.
      const [P, Q] = pair ? [f[pair[0]], f[pair[1]]] : [A, B];
      if (!P || !Q) { lines.push(`FAIL ${map} ${vantage} ${name}: no capture ${pair.join(" or ")}`); failed++; continue; }
      const d = boxDiff(P, Q, box, block);
      const ok = boxWithin(d, { ceiling, floor });
      if (!ok) failed++;
      const limit = floor === undefined ? `ceiling ${ceiling}` : `floor ${floor}`;
      lines.push(`${ok ? "PASS" : "FAIL"} ${map} ${vantage.padEnd(8)} ${name.padEnd(8)} mean|d| ${d.toFixed(2).padStart(6)}  ${limit}`);
    }
  }
  return { lines, failed };
}

export { launchRenderer, launchBackendApi } from "./capture.mjs";

// [rc4l] A side really runs the API it asked for: a build without the OpenGL device runs Vulkan on -opengl, and a WebGPU device that failed falls back to Vulkan.
// [Doruk-Aksoy] Shared by every launch a scenario judges, its own or a netgame's client, and a build without the OpenGL device fails here rather than passing on Vulkan.
export async function assertLaunchMode(c, name, want, who = "launch", { exec = cap.exec } = {}) {
  const got = cap.launchModeOf(await exec(c, cap.RENDERER_PROBE, { quietMs: 300 }));
  if (got !== want) throw new Error(`side ${name} asked for ${describeMode(want)} and the ${who} reports ${got ? describeMode(got) : "no renderer"}`);
}

// [Doruk-Aksoy] The API a scenario that launches its own engine runs on: its first side's, as an API pass (apiOptions) gives it, else Vulkan.
export function sideApi(opts = {}) {
  return ((opts.sides || [])[0] || {}).api || "vulkan";
}

// [Doruk-Aksoy] Such a scenario's engine arguments for that API, ahead of its own.
export function sideApiArgs(opts = {}) {
  return apiArgs(sideApi(opts));
}

// [rc4l] One locked launch of the wad with the side's settings applied, handed to `body` and always torn down; its launchCvars go on the command line, for what must hold from the level's upload, where its cvars are set once the level is up.
// [Doruk-Aksoy] `pinned` leaves the side's commands for the first pinned grab to run at UZDoom's tic.
function withEngine({ port, map, iwad, wadPath, side = {}, size, pinned = false }, body) {
  const want = launchMode({ api: side.api });
  // [Doruk-Aksoy] Muted unless the side's own launchCvars say otherwise, so a scenario on the default sides plays nothing aloud.
  // [Doruk-Aksoy] A side's engine, when it names one, runs it in place of the build under test (a reference build beside ours).
  return withLockedInstance({ port, map, iwad, file: wadPath, api: side.api, offline: !!side.offline, windowMessages: !!side.windowMessages, extra: { ...MUTE, ...side.launchCvars }, width: size[0], height: size[1], engine: side.engine }, async (c, inst) => {
    await assertLaunchMode(c, side.name, want);
    await cap.exec(c, "r_drawplayersprites 0");
    for (const line of sideCommands(pinned ? { ...side, commands: [] } : side)) await cap.exec(c, line);
    await cap.waitTics(c, 10);
    return body(c, inst);
  });
}

// [Doruk-Aksoy] A scenario's sides with each of ours pinned to what a UZDoom side draws with (uzdoomvantage.mjs), its own launchCvars over them, UZDoom's first so its tics are known before ours are pictured; unchanged with no UZDoom side.
export function ComputeMatchedSides(sides) {
  if (!sides.some((s) => s.uzdoom)) return sides;
  const ours = sides.filter((s) => !s.uzdoom).map((s) => ({ ...s, launchCvars: { ...OURS_BESIDE_UZDOOM, ...s.launchCvars } }));
  return [...sides.filter((s) => s.uzdoom), ...ours];
}

// [Doruk-Aksoy] A UZDoom side's settings as uzdoomVantageFrames takes them: its name, its cvars and commands under UZDoom's names, what its uzdoom field holds over them, and pinned when the scenario pins tics.
export function ComputeUzdoomSide(side, pinned = false) {
  const own = { cvars: ComputeUzdoomCvars(side.cvars), commands: ComputeUzdoomCommands(side.commands), atVantage: ComputeUzdoomCommands(side.atVantage) };
  return { name: side.name, ...own, ...(side.uzdoom === true ? {} : side.uzdoom), ...(pinned ? { pinned: true } : {}) };
}

// [Doruk-Aksoy] UZDOOM_VS_OURS with the same fields on both, as a scenario that sets a cvar or a command for each writes it.
export function uzdoomVsOurs(fields = {}) {
  return UZDOOM_VS_OURS.map((s) => ({ ...s, ...fields }));
}

// [Doruk-Aksoy] The map's tic, as UZDoom's level.maptime counts it.
async function levelTic(c) {
  return Number((await c.rpc("sim.tic", {})).leveltime);
}

// [rc4l] Stand at a vantage and take one side's frame.
// [Doruk-Aksoy] With `tic`, the sim paused and stepped so the player stands there at that map tic, UZDoom's for the same vantage, and is pictured HOLD_TICS later, when UZDoom's is.
// [Doruk-Aksoy] `atTic` lines run at that tic before the player stands, as UZDoom's chain runs a pinned side's commands beside its first vantage.
export async function grab(c, exe, tag, at, side, tic = null, atTic = []) {
  if (tic === null) {
    await c.rpc("sim.resume", {}).catch(() => {});
    await c.rpc("player.setpos", at);
    await cap.waitTics(c, HOLD_TICS);
  } else {
    await c.rpc("sim.pause", {}).catch(() => {});
    const now = await levelTic(c);
    if (now > tic) throw new Error(`${tag}: the map is at tic ${now}, past the pinned ${tic}`);
    if (tic > now) await shot.stepPausedTics(c, tic - now);
    for (const line of atTic) await cap.exec(c, line);
    await c.rpc("player.setpos", at);
    await shot.stepPausedTics(c, HOLD_TICS);
    await cap.sleep(shot.STEP_SETTLE_MS);
  }
  for (const line of vantageCommands(side)) await cap.exec(c, line);
  // [Doruk-Aksoy] A pinned grab stays paused, as a running sim between pictures could pass the next vantage's tic.
  return (await shot.shotFrozen(c, tag, { engineBin: exe, resume: tic === null })).vk;
}

// [Doruk-Aksoy] The map tic each vantage is pictured at with no UZDoom side to log one: UZDoom's pinned settle, then a vantage every hold and its picture, so every side of ours is pictured at the same tics.
export function ComputeOursPinnedTics(vantages) {
  return Object.fromEntries(vantages.map((v, i) => [v.name, PINNED_SETTLE_TICS + i * (HOLD_TICS + 3)]));
}

// [rc4l] Build the wad, capture every map at every vantage from each side, and judge; returns { lines, failed }.
// [Doruk-Aksoy] Any side plays its own `wad` when it has one; a UZDoom side is pictured by uzdoomVantageFrames, and with pinTics each of ours is pictured at UZDoom's map tic for its vantage.
export async function compareTemplate({ name, wad, maps, vantages, boxes, sides = UZDOOM_VS_OURS, iwad = FREEDOOM2, port = 7796,
  size = [1280, 720], pinTics = false }, { uzdoomFrames = uzdoomVantageFrames, engine = withEngine, take = grab } = {}) {
  const exe = slashed(resolveEngine());
  const wadPath = writeTemplateFile(name, wad);
  const lines = [];
  let failed = 0;
  for (const map of maps) {
    const frames = {};
    let tics = pinTics && !sides.some((s) => s.uzdoom) ? ComputeOursPinnedTics(vantages) : null;
    try {
      for (const side of ComputeMatchedSides(sides)) {
        const filePath = side.wad ? writeTemplateFile(`${name}-${side.name}`, side.wad) : wadPath;
        if (side.uzdoom) {
          const got = uzdoomFrames({ name, filePath, iwad, map, vantages, side: ComputeUzdoomSide(side, pinTics), size });
          for (const v of vantages) (frames[v.name] ||= {})[side.name] = decodePNG(got.files[v.name]);
          if (pinTics) tics = got.tics;
          continue;
        }
        await engine({ port, map, iwad, wadPath: filePath, side, size, pinned: !!tics }, async (c) => {
          for (const [i, v] of vantages.entries()) {
            const tic = tics ? tics[v.name] ?? null : null;
            if (tics && tic === null) throw new Error(`UZDoom logged no tic for ${v.name}`);
            const file = await take(c, exe, `${name}_${map}_${v.name}_${side.name}`, v.at, side, tic, tics && i === 0 ? side.commands || [] : []);
            (frames[v.name] ||= {})[side.name] = file ? decodePNG(file) : null;
          }
        });
      }
    } catch (e) {
      lines.push(`FAIL ${map}: ${e.message}`);
      failed++;
      continue;
    }
    const r = judge(map, frames, boxes[map], size, sides.map((sd) => sd.name));
    lines.push(...r.lines);
    failed += r.failed;
  }
  return { lines, failed };
}

// [rc4l] A scenario's options with cvars added to one named side, for running a regression test under the behaviour it guards against.
export function withSideCvars(opts, sideName, cvars) {
  // [Doruk-Aksoy] A scenario with both runs its offline sides and its netplay configs, so the name says which.
  if (opts.configs && !(opts.sides || []).some((s) => s.name === sideName)) return withConfigCvars(opts, sideName, cvars);
  const sides = opts.sides || UZDOOM_VS_OURS;
  if (!sides.some((s) => s.name === sideName)) throw new Error(`${opts.name} has no side ${sideName} (${sides.map((s) => s.name).join(", ")})`);
  return { ...opts, sides: sides.map((s) => (s.name === sideName ? { ...s, cvars: { ...(s.cvars || {}), ...cvars } } : s)) };
}

// [rc4l] A scenario's options with cvars added to every side, for one setting of a matrix run.
export function withEverySideCvars(opts, cvars) {
  // [Kaori-Chani] A netplay scenario runs its configs, not sides, so the cvars go on each config's server and clients.
  const out = { ...opts };
  if (opts.configs) out.configs = opts.configs.map((c) => configWithCvars(c, cvars));
  // [Doruk-Aksoy] A scenario with both also runs its sides offline, which take the setting as well.
  if (opts.sides || !opts.configs) out.sides = (opts.sides || UZDOOM_VS_OURS).map((s) => ({ ...s, cvars: { ...(s.cvars || {}), ...cvars } }));
  return out;
}

// [rc4l] The cvar sets a --matrix "k=a,b" names, one per value.
export function matrixSets(text) {
  const m = /^([A-Za-z_][\w]*)=(.+)$/.exec(String(text));
  if (!m) throw new Error(`--matrix takes cvar=a,b, not ${text}`);
  return m[2].split(",").map((v) => ({ [m[1]]: v }));
}

// [Doruk-Aksoy] An adjustment that runs each scenario's engine on `port`, and a netgame's server on that port's game port, over whatever the run adjusts, so one session's suite never meets another's.
export function portAdjust(port, adjust = (o) => o) {
  return (opts, compare) => {
    const a = adjust(opts, compare);
    return a && !a.skip ? { ...a, port, gamePort: gamePortFor(port) } : a;
  };
}

// [rc4l] An adjustment with one matrix setting laid over whatever the run adjusts, a skipped or absent scenario left as it is.
// [Doruk-Aksoy] The comparison passed on, which the OpenGL pass needs to play a netgame on OpenGL clients rather than run it again on Vulkan.
export function matrixAdjust(cvars, adjust = (o) => o) {
  return (opts, compare) => {
    const a = adjust(opts, compare);
    return a && !a.skip ? withEverySideCvars(a, cvars) : a;
  };
}

// [Doruk-Aksoy] A netgame's configs cut to the first one each of its maps runs, leaving the others (ping, loss, other modes) to a full run.
export function firstConfigs(maps, configs) {
  const kept = new Set(maps.map((m) => configs.find((c) => !c.maps || c.maps.includes(m))).filter(Boolean));
  return configs.filter((c) => kept.has(c));
}

// [Doruk-Aksoy] An adjustment for a quick run: each netgame on firstConfigs alone, over whatever the run adjusts.
export function quickAdjust(adjust = (o) => o) {
  return (opts, compare) => {
    const a = adjust(opts, compare);
    return a && !a.skip && compare?.netgame && a.configs ? { ...a, configs: firstConfigs(a.maps, a.configs) } : a;
  };
}

// [Kaori-Chani] An adjustment for running a failed scenario again: the map and config pairs of its
// failed netgames alone, or all of it where the run couldn't tell which failed.
export function failedGamesAdjust(games, adjust = (o) => o) {
  return (opts, compare) => {
    const a = adjust(opts, compare);
    if (!a || a.skip || !games?.length) return a;
    const mapsOf = (name) => games.filter(([, config]) => config === name).map(([map]) => map);
    return { ...a, maps: a.maps.filter((m) => games.some(([map]) => map === m)),
      configs: a.configs.filter((c) => mapsOf(c.name).length)
        .map((c) => ({ ...c, maps: mapsOf(c.name) })) };
  };
}

// [Doruk-Aksoy] The map and config names a scenario's options hold, which --map and --config of a suite run are matched against.
function pickNames(opts) {
  return { maps: opts.maps || [], configs: (opts.configs || []).map((c) => c.name) };
}

// [Doruk-Aksoy] An adjustment for a suite run's --map and --config: each scenario cut to the ones it has (directRunPick), and skipped when it has none of them.
export function pickAdjust({ maps = null, configs = null }, adjust = (o) => o) {
  return (opts, compare) => {
    const a = adjust(opts, compare);
    if (!a || a.skip) return a;
    const have = pickNames(a);
    const kept = { maps: maps && maps.filter((m) => have.maps.includes(m)), configs: configs && configs.filter((c) => have.configs.includes(c)) };
    if (kept.maps?.length === 0) return { skip: `it has no map ${maps.join(", ")}` };
    if (kept.configs?.length === 0) return { skip: `it has no config ${configs.join(", ")}` };
    if (!configs && a.configs?.length && !level3Configs(a.configs).length) return { skip: `it has no config at snapshot level 3 (${have.configs.join(", ")})` };
    return directRunPick(a, kept);
  };
}

// [Doruk-Aksoy] The --map and --config names no scenario of a run has, which the run refuses instead of skipping every scenario.
export function pickMissing(optionsList, { maps = null, configs = null }) {
  const all = optionsList.map(pickNames);
  const missing = (asked, key) => (asked || []).filter((n) => !all.some((h) => h[key].includes(n)));
  return { maps: missing(maps, "maps"), configs: missing(configs, "configs") };
}

// [Doruk-Aksoy] The bridge ports one scenario worker owns above its base: a server, its clients, offline instances and continuedisconnect's launch at +9.
export const WORKER_PORT_SPAN = 20;

export function workerPort(base, worker) {
  return base + worker * WORKER_PORT_SPAN;
}

// [Doruk-Aksoy] Workers a suite runs by default: as many as gain anything on a 16-thread machine with the user working beside it, once there is a --port to place them and desktops of their own.
export const DEFAULT_SUITE_JOBS = 4;

// [Doruk-Aksoy] The suite's workers: --jobs as given (NaN for a non-number, which the caller refuses), else DEFAULT_SUITE_JOBS when hidden with a --port, else one.
export function suiteJobs({ jobs, port, hidden }) {
  if (jobs !== undefined) return Number(jobs);
  return hidden && port ? DEFAULT_SUITE_JOBS : 1;
}

// [Doruk-Aksoy] fn(item, worker) for each item, up to jobs at once for those beside(item) allows, the costliest first and never two of one key at once, then the rest one at a time on worker 0; in order, one at a time, for a single job; results in the items' order.
export async function runPool(items, jobs, fn, { beside = () => true, key = () => null, cost = () => 0 } = {}) {
  const results = new Array(items.length);
  const indices = items.map((_, i) => i);
  const together = jobs > 1 ? indices.filter((i) => beside(items[i])) : [];
  // [Doruk-Aksoy] Longest first, so the run does not end waiting on one long item; an unknown cost (Infinity) goes first.
  const queue = [...together].sort((a, b) => cost(items[b]) - cost(items[a]) || a - b);
  const busy = new Set(), waiting = [];
  const work = async (w) => {
    while (queue.length) {
      const at = queue.findIndex((i) => key(items[i]) == null || !busy.has(key(items[i])));
      if (at < 0) { await new Promise((r) => waiting.push(r)); continue; }
      const i = queue.splice(at, 1)[0], k = key(items[i]);
      if (k != null) busy.add(k);
      try { results[i] = await fn(items[i], w); } finally { busy.delete(k); waiting.splice(0).forEach((r) => r()); }
    }
  };
  await Promise.all(Array.from({ length: Math.min(jobs, together.length) }, (_, w) => work(w)));
  for (const i of indices.filter((i) => !together.includes(i))) results[i] = await fn(items[i], 0);
  return results;
}

// [rc4l] withSideCvars for a whole run: a scenario without that side gives null, to be skipped rather than end the run.
export function sideAdjust(sideName, cvars) {
  return (opts) => ((opts.configs || opts.sides || UZDOOM_VS_OURS).some((s) => s.name === sideName) ? withSideCvars(opts, sideName, cvars) : null);
}

// [rc4l] A netplay scenario's options with cvars added to one named configuration, on its server and its clients alike (a fault knob does nothing on the side it does not apply to).
export function withConfigCvars(opts, configName, cvars) {
  if (!opts.configs.some((c) => c.name === configName)) throw new Error(`${opts.name} has no configuration ${configName} (${opts.configs.map((c) => c.name).join(", ")})`);
  return { ...opts, configs: opts.configs.map((c) => (c.name === configName ? configWithCvars(c, cvars) : c)) };
}

// [Kaori-Chani] One netplay configuration with cvars laid over its server's and its clients' own.
function configWithCvars(c, cvars) {
  return { ...c, serverCvars: { ...(c.serverCvars || {}), ...cvars }, clientCvars: { ...(c.clientCvars || {}), ...cvars } };
}

// [rc4l] The mean |d| every box is held to when WebGPU is judged against Vulkan: the same backend over two APIs, so near the same picture.
export const WEBGPU_CEILING = 1.5;

// [Doruk-Aksoy] The mean |d| every box is held to when OpenGL is judged against Vulkan: the same backend laid out row for row as Vulkan's, so all but exact.
export const OPENGL_CEILING = 0.5;

// [Doruk-Aksoy] Each backend API a scenario's Vulkan side is run on against Vulkan: its side's name, how a skip names it, its ceiling, and whether it reads a frame back at once.
export const API_RUNS = Object.freeze({
  webgpu: { side: "wgpu", label: "WebGPU", aLaunch: "a WebGPU launch", ceiling: WEBGPU_CEILING, readsBackAtOnce: false, netgames: false, lacks: ["raytracing"] },
  opengl: { side: "ogl", label: "OpenGL", aLaunch: "an OpenGL launch", ceiling: OPENGL_CEILING, readsBackAtOnce: true, netgames: true, lacks: ["raytracing", "bindless"] },
  // [Doruk-Aksoy] Direct3D draws in Vulkan's rows as OpenGL is laid out to, so it is held as close; neither has ray queries through FXC, and Direct3D 11 has no material array.
  d3d12: { side: "d12", label: "Direct3D 12", aLaunch: "a Direct3D 12 launch", ceiling: OPENGL_CEILING, readsBackAtOnce: true, netgames: true, lacks: ["raytracing"] },
  d3d11: { side: "d11", label: "Direct3D 11", aLaunch: "a Direct3D 11 launch", ceiling: OPENGL_CEILING, readsBackAtOnce: true, netgames: true, lacks: ["raytracing", "bindless"] },
});

// [Doruk-Aksoy] What a scenario's `needs` names, as its skip on an API lacking it says.
export const API_NEEDS = Object.freeze({ raytracing: "ray tracing", bindless: "a bindless texture table" });

// [Doruk-Aksoy] The clock animated textures and warps read, pinned from a twin pair's launch on, since two launches otherwise catch them at different times of day.
export const TWIN_FRAME_CLOCK = 4321;
function clockPinned(side) {
  return { ...side, launchCvars: { fua_debug_frameclock: TWIN_FRAME_CLOCK, ...side.launchCvars } };
}

// [Doruk-Aksoy] A scenario's boxes for an API run: each box between two Vulkan sides judged again between their twins at the scenario's own limits, and each Vulkan side a box reads held to its twin at the API's ceiling.
export function apiBoxes(boxes, sides, vkNames, twinOf, ceiling) {
  // [Doruk-Aksoy] A box without a pair judges the first two sides, of which only the Vulkan ones have twins.
  const firstTwo = sides.slice(0, 2).map((s) => s.name).filter((n) => vkNames.has(n));
  return Object.fromEntries(Object.entries(boxes).map(([map, bs]) => {
    const out = {};
    for (const [n, b] of Object.entries(bs)) {
      const members = b.pair ? b.pair.filter((p) => vkNames.has(p)) : firstTwo;
      if (b.pair && members.length === b.pair.length) out[twinOf(n)] = { ...b, pair: b.pair.map(twinOf) };
      for (const m of members) {
        out[members.length > 1 || b.pair ? `${n}~${m}` : n] = { box: b.box, block: b.block, vantage: b.vantage, pair: [m, twinOf(m)], ceiling };
      }
    }
    return [map, out];
  }));
}

// [rc4l] A scenario on another API, by how it judges: one with a UZDoom side runs each of our sides on the API against UZDoom at its own limits; otherwise every side launched again on the API and judged against its Vulkan launch at the API's ceiling, and the scenario's own checks between its sides judged again between their twins; one launch judged against itself (a counter, a picture over time, or no boxes at all) runs on that API alone with its own limits; skipped, with the reason, when it needs what the API lacks; null with no side of ours.
export function apiOptions(api, { uzdoom = true } = {}) {
  const run = API_RUNS[api];
  if (!run) throw new Error(`no backend API ${api} (${Object.keys(API_RUNS).join(", ")})`);
  return (opts, compare = compareTemplate) => {
    const lacking = (opts.needs || []).find((n) => run.lacks.includes(n));
    if (lacking) return { skip: `it needs ${API_NEEDS[lacking]}, which ${run.label} lacks` };
    // [Doruk-Aksoy] A judge marked worldOnly reads no picture, so another API changes nothing it measures.
    if (compare.worldOnly) return { skip: `it judges only the world, which ${run.label} does not change` };
    // [Doruk-Aksoy] A netgame runs again with every client on the API, where the API can play one.
    if (compare.netgame) return run.netgames ? { ...opts, configs: (opts.configs || []).map((c) => ({ ...c, api })) } : { skip: `it judges a netgame of locked Vulkan clients, which --${api} does not change` };
    if (!run.readsBackAtOnce && (opts.needs || []).includes("readback")) return { skip: `it reads each presented frame back at once, which ${run.label} does only later` };
    // [Doruk-Aksoy] With no UZDoom on the machine (Linux), a picture judged against UZDoom is judged against our Vulkan instead, and a scenario judged by UZDoom's own run is skipped.
    if (!uzdoom && judgedAgainstUzdoom(opts, compare)) {
      if (!picturesAsTemplate(compare)) return { skip: "it is judged by UZDoom's own run, and --no-uzdoom has none" };
      // [Doruk-Aksoy] Ours keep the framing they draw with beside UZDoom, so both pictures are taken as on a machine that has it.
      return apiOptions(api)({ ...opts, sides: ComputeMatchedSides(opts.sides || UZDOOM_VS_OURS).filter((s) => !s.uzdoom) }, compare);
    }
    const sides = opts.sides || UZDOOM_VS_OURS;
    const ours = sides.filter((s) => !s.uzdoom);
    if (!ours.length) return null;
    // [Doruk-Aksoy] A scenario with no boxes judges its launches by its own checks, so it runs on the API alone too.
    if (compare.judgedAlone || !opts.boxes) return { ...opts, sides: [{ ...ours[0], name: run.side, api }] };
    // [Doruk-Aksoy] UZDoom is the reference whichever API ours draws with.
    if (ours.length < sides.length) return { ...opts, sides: sides.map((s) => (s.uzdoom ? s : { ...s, api })) };
    const twinOf = (name) => `${run.side}_${name}`;
    const boxes = apiBoxes(opts.boxes, sides, new Set(ours.map((s) => s.name)), twinOf, run.ceiling);
    const pinned = ours.map(clockPinned);
    return { ...opts, sides: [...pinned, ...pinned.map((s) => ({ ...s, name: twinOf(s.name), api }))], boxes };
  };
}
export const webgpuOptions = apiOptions("webgpu");
export const openglOptions = apiOptions("opengl");

// [Doruk-Aksoy] The pass as written with no UZDoom on the machine: a scenario judged against UZDoom is skipped there, its API pass judging it against Vulkan instead.
export function noUzdoomAdjust(inner) {
  return (opts, compare = compareTemplate) => {
    if (judgedAgainstUzdoom(opts, compare)) return { skip: "it is judged against UZDoom, which --no-uzdoom has none of; its OpenGL pass judges it against Vulkan" };
    return inner ? inner(opts, compare) : opts;
  };
}

// [Doruk-Aksoy] Whether a scenario runs UZDoom: a side that says so, or compareTemplate's default sides.
export function judgedAgainstUzdoom(opts, compare = compareTemplate) {
  return opts.sides ? opts.sides.some((s) => s.uzdoom) : picturesAsTemplate(compare) && !compare.netgame;
}

// [Doruk-Aksoy] compareTemplate, or a compare marked sidesFromOpts that runs it on the sides a pass gives it, so the pass may swap them.
export function picturesAsTemplate(compare) {
  return compare === compareTemplate || compare.sidesFromOpts === true;
}

// [Doruk-Aksoy] The passes a suite runs, null being each scenario as written: that and OpenGL against Vulkan by default, WebGPU alone when asked, else each of OpenGL and the Direct3D APIs asked for, or as written alone.
export function scenarioApiPasses({ webgpu = false, opengl = false, d3d12 = false, d3d11 = false, noOpengl = false } = {}) {
  if (webgpu) return ["webgpu"];
  const asked = [opengl && "opengl", d3d12 && "d3d12", d3d11 && "d3d11"].filter(Boolean);
  if (asked.length) return asked;
  return noOpengl ? [null] : [null, "opengl"];
}

// [rc4l] A quit judged by how the engine ended (launch.mjs's exited, null while it runs): a crash file beside its log, an engine still running, or an exit other than 0 fails it.
export function judgeQuit(label, { gone, crashed }) {
  if (crashed) return { line: `FAIL ${label}: the engine crashed on its way out`, failed: 1 };
  if (!gone) return { line: `FAIL ${label}: the engine did not exit`, failed: 1 };
  if (gone.code !== 0) return { line: `FAIL ${label}: the engine exited with ${gone.code ?? gone.signal}`, failed: 1 };
  return { line: `PASS ${label}: quit cleanly`, failed: 0 };
}

// [rc4l] Runs judgeLaunch(c, inst, label, { wadPath, iwad, side }) in a launch of each side on each map, collecting each { line, failed } verdict, and a launch that throws as a failure.
async function eachLaunch({ name, wad, maps, sides, iwad = FREEDOOM2, port = 7796, size = [1280, 720] }, judgeLaunch) {
  const wadPath = writeTemplateFile(name, wad);
  const lines = [];
  let failed = 0;
  for (const map of maps) {
    for (const side of sides) {
      const label = `${map} ${side.name}`;
      try {
        const r = await withEngine({ port, map, iwad, wadPath, side, size }, (c, inst) => judgeLaunch(c, inst, label, { wadPath, iwad, side }));
        lines.push(r.line);
        failed += r.failed;
      } catch (e) {
        lines.push(`FAIL ${label}: ${e.message}`);
        failed++;
      }
    }
  }
  return { lines, failed };
}

// [rc4l] Each side launched on each map, played a moment and quit from its console as a player quits, then judged by judgeQuit: for a fault on the engine's way out, which no frame shows.
export function compareQuit(opts) {
  return eachLaunch(opts, async (c, inst, label) => {
    await cap.waitTics(c, opts.settleTics ?? 70);
    // [rc4l] Over the scenario's own connection, whose answer never comes since the engine leaves first.
    await c.rpc("console.exec", { text: "quit" }).catch(() => {});
    const gone = await exited(inst.proc, 15000);
    return judgeQuit(label, { gone, crashed: fs.existsSync(`${inst.log}.crash`) });
  });
}

// [rc4l] Each side launched on each map and judged by the scenario's own judgeLaunch(c, inst, label, { wadPath, iwad, side }), for a check one bridge answer settles.
export function compareEachLaunch(opts) {
  return eachLaunch(opts, (c, inst, label, files) => opts.judgeLaunch(c, inst, label, files));
}

// [rc4l] Each map hosted by a server with the scenario's wad and joined by a client of each side playing it, both locked, judged together by judgeHosted(server, client, label): for what a netgame splits between the two, such as what only a client draws.
export async function compareHosted({ name, wad, maps, sides = [{ name: "vk" }], iwad = FREEDOOM2, port = 7796, gamePort = 10790, judgeHosted }) {
  const wadPath = writeTemplateFile(name, wad);
  const lines = [];
  let failed = 0;
  for (const map of maps) for (const side of sides) {
    const label = `${map} ${side.name} hosted`;
    const insts = [], conns = [];
    try {
      // [rc4l] -port on the command line, since a +port cvar is ignored, and cheats set at launch, since a later change never reaches a joined client.
      const server = await launchInstance({ port, iwad, map, extraArgs: ["-file", wadPath, "-host", "-port", String(gamePort), "+sv_broadcast", "0", "+sv_fua_serverregistry_announce", "0", "+sv_cheats", "1"] });
      insts.push(server);
      const sc = await attach(server);
      conns.push(sc);
      await cap.waitInLevel(sc, scaled(60000));
      assertGamePort(readEngineLog(server), gamePort);
      const client = await launchInstance({ port: port + 1, iwad, extraArgs: ["-file", wadPath, ...apiArgs(side.api)], connect: `127.0.0.1:${gamePort}`, cvars: { fua_render_in_background: 1 } });
      insts.push(client);
      const cc = await attach(client);
      conns.push(cc);
      await cap.waitInLevel(cc, scaled(60000));
      await assertLaunchMode(cc, side.name, launchMode({ api: side.api }), "client");
      // [rc4l] A client arrives a spectator, which neither moves nor fires.
      await cap.exec(cc, "join");
      await cap.waitTics(cc, 35);
      const r = await judgeHosted(sc, cc, label);
      lines.push(r.line);
      failed += r.failed;
    } catch (e) {
      const crashed = insts.find((i) => fs.existsSync(`${i.log}.crash`));
      lines.push(`FAIL ${label}: ${crashed ? crashHeadline(`${crashed.log}.crash`, fs.readFileSync(`${crashed.log}.crash`, "utf8")) : e.message}`);
      failed++;
    } finally {
      for (const c of conns) c.close();
      for (const i of insts.reverse()) await stopInstance(i);
    }
  }
  return { lines, failed };
}

// [rc4l] Where the engine put a window pixel (input.windowpoint) against the render pixel under it, failing too on a render size that says the scale never took.
export function judgeWindowPoint(label, got, want) {
  const ok = got.width === want.width && got.height === want.height && Math.abs(got.x - want.x) <= 1 && Math.abs(got.y - want.y) <= 1;
  const text = `window ${want.from.join(",")} at render ${got.x},${got.y} of ${got.width}x${got.height}, want ${want.x},${want.y} of ${want.width}x${want.height}`;
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${text}`, failed: ok ? 0 : 1 };
}

// [rc4l] Menu reads (ui.mjs readMenu) before a row's value changed, after, and after changing back, passing when note sits clear of the row's text in its band only while changed and no absent text shows.
export function judgeNoteBeside(label, { before, changed, back }, { row, note, absent = [] }) {
  const texts = (read) => read.texts || [];
  const find = (read, text) => texts(read).find((t) => t.text.includes(text));
  const problems = [];
  const r = find(changed, row);
  const n = find(changed, note);
  if (!r) problems.push(`no "${row}" row`);
  else if (!n) problems.push("no note after the change");
  else {
    // [rc4l] A row's band runs from its top to the next row's, so a smaller note centred on it is still beside it.
    const next = Math.min(Infinity, ...texts(changed).filter((t) => t !== n && t.y > r.y + 3).map((t) => t.y));
    if (n.y < r.y - 3 || n.y >= next || n.x <= r.x) problems.push("the note is on a line of its own");
    else if (texts(changed).some((t) => t !== n && t.y >= r.y - 3 && t.y < next && t.x < n.x && t.x + t.w > n.x)) problems.push("the note overlaps the row");
  }
  if (find(before, note)) problems.push("the note shows before any change");
  if (find(back, note)) problems.push("the note still shows after changing back");
  for (const text of absent) if ([before, changed, back].some((read) => find(read, text))) problems.push(`"${text}" still shows`);
  return problems.length ? { line: `FAIL ${label}: ${problems.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: "${note}" beside "${row}" only while changed`, failed: 0 };
}

// [rc4l] A soak's verdict (telemetry.mjs runSoak) as a scenario line: what kept growing and by how much a cycle, as the engine says, or how many counters held.
export function judgeSoak(label, { pass, marks, judged, grew = [] }) {
  if (pass) return { line: `PASS ${label}: ${judged} counters held over ${marks} marks`, failed: 0 };
  return { line: `FAIL ${label}: ${grew.length ? `kept growing: ${grew.map((g) => g.text).join("; ")}` : `judged nothing (${marks} marks)`}`, failed: 1 };
}

// [rc4l] Each side launched on each map repeats the scenario's soak action (reload unless it names another, or builds one from the launch's { wadPath, iwad }) and passes when the engine judges that no memory, object, handle or thread count kept growing: for a leak, which no frame shows.
export function compareSoak(opts) {
  return eachLaunch(opts, async (c, inst, label, files) => {
    await cap.waitTics(c, opts.settleTics ?? 35);
    const action = typeof opts.action === "function" ? opts.action(files) : opts.action ?? "reload";
    return judgeSoak(label, await runSoak(c, { action, cycles: opts.cycles ?? 6, warmup: opts.warmup ?? 1, settleMs: opts.settleMs ?? 4000, ignore: opts.ignore ?? [] }));
  });
}

// [rc4l] A scenario's verdict as printed lines and an exit code: 0 all under ceiling, 1 failed, 3 refused.
export function scenarioOutcome(name, r) {
  // [Doruk-Aksoy] A comparison may find it cannot judge here (the platform, a hidden desktop) and skip, counted as the suite counts a skip.
  if (r.skipped) return { lines: r.lines, code: 0, skipped: true };
  const summary = r.failed ? `${r.failed} failed` : `all ${name} checks within their limits`;
  return { lines: [...r.lines, summary], code: r.refused ? 3 : r.failed ? 1 : 0,
    ...(r.failedGames?.length ? { failedGames: r.failedGames } : {}) };
}

// [rc4l] Whether the module at metaUrl is the file node was started with.
export function isMain(metaUrl, argv1 = process.argv[1]) {
  return Boolean(argv1) && metaUrl === pathToFileURL(argv1).href;
}

// [rc4l] Scenarios by module URL, kept when one is imported rather than run, so `fuactl probe` and `fuactl scenarios` can launch it.
const registered = new Map();
export function scenarioOptions(metaUrl) { const e = registered.get(metaUrl); return e ? e.options : null; }
// [Doruk-Aksoy] Whether a registered scenario may run beside others (scenarios --jobs): a netgame judged by state anywhere, and on hidden desktops, where no window covers another and pictures come from each engine alone, any comparison not marked alone.
export function scenarioBeside(metaUrl, hidden = false) {
  const compare = registered.get(metaUrl)?.compare;
  return !!compare && (!!compare.besideOthers || (hidden && !compare.alone));
}

// [rc4l] An imported scenario as one call that runs its comparison (its options passed through adjust, with the comparison) and returns its outcome, or null if the module registered none; an adjust giving null, or { skip: reason }, skips it.
// [Doruk-Aksoy] What a scenario's `needs` asks of the machine, by the platform that has it.
export const PLATFORM_NEEDS = Object.freeze({ windows: { platform: "win32", what: "Windows' own window state" } });

// [Doruk-Aksoy] Why a scenario cannot run on this platform, or null when it can.
export function platformSkip(needs = [], platform = process.platform) {
  const lacking = needs.find((n) => PLATFORM_NEEDS[n] && PLATFORM_NEEDS[n].platform !== platform);
  return lacking ? `it reads ${PLATFORM_NEEDS[lacking].what}, which ${platform} lacks` : null;
}

export function scenarioRun(metaUrl, adjust = (o) => o) {
  const e = registered.get(metaUrl);
  if (!e) return null;
  return async () => {
    const base = e.options();
    const lacking = platformSkip(base.needs);
    const opts = lacking ? { skip: lacking } : adjust(base, e.compare);
    if (!opts || opts.skip) {
      const why = opts ? opts.skip : `no side to run (${(base.sides || UZDOOM_VS_OURS).map((s) => s.name).join(", ")})`;
      return { lines: [`skipped: ${why}`], code: 0, skipped: true };
    }
    return scenarioOutcome(opts.name, await e.compare(opts));
  };
}

// [rc4l] The template scenarios in dir (all, or those named), by file: the folder also holds measurement scripts that run as soon as they are imported.
// [Doruk-Aksoy] A name may hold * for any run of characters, as net* for every netgame scenario named so.
export function templateScenarioFiles(dir, names = []) {
  const patterns = names.map((n) => new RegExp(`^${String(n).split("*").map((p) => p.replace(/[.+?^${}()|[\]\\]/g, "\\$&")).join(".*")}$`));
  return fs.readdirSync(dir).filter((f) => f.endsWith(".mjs")
    && (patterns.length === 0 || patterns.some((p) => p.test(f.slice(0, -4))))
    && fs.readFileSync(path.join(dir, f), "utf8").includes("runScenarioIfMain("));
}

// [rc4l] A direct run's arguments: the port given bare and the engine given as --engine PATH, which a direct run ignored and so drove the staged binary.
// [MGOOOOOO] And --map A,B and --config a,b, the maps and netgame configs a run keeps, so one case can be run again alone.
export function directRunArgs(argv) {
  const out = { port: null, engine: null, maps: null, configs: null };
  const list = (v) => v.split(",").map((s) => s.trim()).filter(Boolean);
  for (let i = 0; i < argv.length; i++) {
    if (argv[i] === "--engine" && i + 1 < argv.length) out.engine = argv[++i];
    else if (argv[i] === "--map" && i + 1 < argv.length) out.maps = [...(out.maps || []), ...list(argv[++i])];
    else if (argv[i] === "--config" && i + 1 < argv.length) out.configs = [...(out.configs || []), ...list(argv[++i])];
    else if (/^\d+$/.test(argv[i])) out.port = Number(argv[i]);
  }
  return out;
}

// [Doruk-Aksoy] The netgame configs a run that names none plays, those at snapshot level 3, an older level or the legacy commands running only when --config names them.
export const level3Configs = (configs) => configs.filter(atLevel3);

// [MGOOOOOO] A scenario's options cut to the maps and configs a direct run names, failing on a name the scenario does not have.
export function directRunPick(opts, { maps = null, configs = null } = {}) {
  const unknown = (asked, have, what) => {
    const missing = asked.filter((n) => !have.includes(n));
    if (missing.length) throw new Error(`no ${what} ${missing.join(", ")}: the scenario has ${have.join(", ")}`);
  };
  const out = { ...opts };
  if (maps) { unknown(maps, opts.maps || [], "map"); out.maps = opts.maps.filter((m) => maps.includes(m)); }
  if (configs) { const names = (opts.configs || []).map((c) => c.name); unknown(configs, names, "config"); out.configs = opts.configs.filter((c) => configs.includes(c.name)); }
  else if (opts.configs?.length) {
    out.configs = level3Configs(opts.configs);
    if (!out.configs.length) throw new Error(`no config at snapshot level 3: name one of ${opts.configs.map((c) => c.name).join(", ")} with --config`);
  }
  return out;
}

// [rc4l] Run a scenario only when its own file is invoked (compareTemplate unless it names another), so importing its wad builder launches nothing; directRunArgs reads its port and engine.
// [Doruk-Aksoy] A scenario's file written to the temp folder and named for what it holds, a pk3 by its zip header and otherwise a wad: its path.
// [Doruk-Aksoy] Its name holds its content's hash and it is written once, through a rename, so suites side by side never rewrite a file an engine is loading.
export function writeTemplateFile(name, data, dir = os.tmpdir(), write = writeFileOnce) {
  const zip = data.length >= 4 && data.readUInt32LE(0) === 0x04034b50;
  const hash = crypto.createHash("sha1").update(data).digest("hex").slice(0, 10);
  const file = path.join(dir, `fua-${name}-${hash}-template.${zip ? "pk3" : "wad"}`);
  write(file, data);
  return file;
}

// [Doruk-Aksoy] Writes file unless it is there already, whole or not at all, a writer beside it having won the rename being as good.
export function writeFileOnce(file, data) {
  if (fs.existsSync(file)) return;
  const part = `${file}.${process.pid}.part`;
  fs.writeFileSync(part, data);
  try { fs.renameSync(part, file); } catch (e) { fs.rmSync(part, { force: true }); if (!fs.existsSync(file)) throw e; }
}

// [Doruk-Aksoy] Each scenario run's last time in seconds by pass and file, which the next suite orders its pool by.
export const SCENARIO_TIMES_FILE = path.join(os.tmpdir(), "fuactl-scenario-times.json");

export function readScenarioTimes(file = SCENARIO_TIMES_FILE) {
  try { return JSON.parse(fs.readFileSync(file, "utf8")); } catch { return {}; }
}

export function writeScenarioTimes(times, file = SCENARIO_TIMES_FILE) {
  try { writeFileAtomically(file, JSON.stringify(times, null, 1)); } catch { /* [Doruk-Aksoy] Only an ordering hint. */ }
}

function writeFileAtomically(file, text) {
  const part = `${file}.${process.pid}.part`;
  fs.writeFileSync(part, text);
  fs.renameSync(part, file);
}

export function runScenarioIfMain(metaUrl, options, compare = compareTemplate) {
  if (!isMain(metaUrl)) { registered.set(metaUrl, { options, compare }); return; }
  const direct = directRunArgs(process.argv.slice(2));
  if (direct.engine) process.env.FUACTL_ENGINE = direct.engine;
  let opts;
  try { opts = directRunPick(options(), direct); } catch (e) { console.error(e.message); process.exit(2); }
  // [rc4l] Named up front, since a scenario run directly takes the staged binary unless FUACTL_ENGINE says otherwise.
  console.log(`engine ${resolveEngine()}`);
  compare({ ...opts, port: direct.port || opts.port || 7796 }).then((r) => {
    const out = scenarioOutcome(opts.name, r);
    for (const l of out.lines) console.log(l);
    process.exit(out.code);
  }, (e) => { console.error(e); process.exit(2); });
}

// [rc4l] The map, vantage and side a probe uses: the named ones, else the first map, the first vantage and the first side of ours.
export function probeChoices({ maps, vantages, sides = UZDOOM_VS_OURS }, { map, vantage, side } = {}) {
  const v = vantage ? vantages.find((x) => x.name === vantage) : vantages[0];
  const sd = side ? sides.find((x) => x.name === side && !x.uzdoom) : sides.find((x) => !x.uzdoom);
  if (map && !maps.includes(map)) throw new Error(`no map ${map}: the scenario has ${maps.join(", ")}`);
  if (!v) throw new Error(`no vantage ${vantage}: the scenario has ${vantages.map((x) => x.name).join(", ")}`);
  if (!sd) throw new Error(`no side ${side}: the scenario has ${sides.map((x) => x.name).join(", ")}`);
  return { map: map || maps[0], vantage: v, side: sd };
}

// [rc4l] One launch of a scenario's map, standing at a vantage, running console commands and returning what each printed: the look before a box is drawn.
export async function probeScenario(opts, choice = {}, commands = []) {
  const { name, wad, iwad = FREEDOOM2, port = 7796, size = [1280, 720] } = opts;
  const { map, vantage, side } = probeChoices(opts, choice);
  const wadPath = path.join(os.tmpdir(), `fua-${name}-probe.wad`);
  fs.writeFileSync(wadPath, wad);
  return withEngine({ port, map, iwad, wadPath, side: ComputeMatchedSides(opts.sides || UZDOOM_VS_OURS).find((s) => s.name === side.name), size }, async (c) => {
    await c.rpc("player.setpos", vantage.at);
    await cap.waitTics(c, 15);
    const out = [];
    for (const command of commands) out.push({ command, output: await cap.exec(c, command, { quietMs: 400 }) });
    return out;
  });
}

// [rc4l] A counter the engine printed, held to its ceiling or its floor: the number pattern's first group captures in text, as a PASS/FAIL line and a failure count.
// [rc4l] `explain(map, value)`, when given, names what a failing value means, such as which checks a bitmask counter failed.
export function judgeCounter(map, text, { label, pattern, ceiling, floor, explain }) {
  const m = new RegExp(pattern).exec(String(text));
  if (!m) return { line: `FAIL ${map}: no ${label} in the engine's answer`, failed: 1 };
  const value = Number(m[1]);
  const ok = (ceiling === undefined || value <= ceiling) && (floor === undefined || value >= floor);
  const limit = ceiling !== undefined ? `ceiling ${ceiling}` : `floor ${floor}`;
  const why = !ok && explain ? `: ${explain(map, value).join("; ")}` : "";
  return { line: `${ok ? "PASS" : "FAIL"} ${map} ${label}: ${value} (${limit})${why}`, failed: ok ? 0 : 1 };
}

// [rc4l] One Vulkan launch of the wad per map, body(c, map) giving that map's { lines, failed }, and a launch that throws one FAIL line: the shape the comparisons below share.
async function eachVulkanLaunch({ name, wad, maps, iwad, port, size, side }, body) {
  const wadPath = writeTemplateFile(name, wad);
  const lines = [];
  let failed = 0;
  for (const map of maps) {
    try {
      const r = await withEngine({ port, map, iwad, wadPath, side, size }, (c) => body(c, map));
      lines.push(...r.lines);
      failed += r.failed;
    } catch (e) {
      lines.push(`FAIL ${map}: ${e.message}`);
      failed++;
    }
  }
  return { lines, failed };
}

// [Doruk-Aksoy] How long compareCounter waits out a hold of `tics`: twice their game time, and never under the 30 s every wait had.
export function holdWaitMs(tics) {
  return Math.max(30000, Math.ceil((2000 * tics) / 35));
}

// [rc4l] One Vulkan launch per map, standing at each vantage with the sim running, then counter.command's number judged by judgeCounter: for a fault no paused frame can show, such as a one-frame flash the engine counts; the launch takes the first side of ours' cvars.
// [Doruk-Aksoy] `holdTics` is how long it stands at each vantage, longer for something that takes the level a while, such as monsters crossing it.
// [rc4l] `counter` may be a list, each judged from its own command's answer.
// [Doruk-Aksoy] It may also be a function giving a map's counter or list, for maps held to different limits.
export async function compareCounter({ name, wad, maps, vantages, counter, sides = [], iwad = FREEDOOM2, port = 7796, size = [1280, 720], holdTics = 35 }) {
  return eachVulkanLaunch({ name, wad, maps, iwad, port, size, side: sides.find((s) => !s.uzdoom) }, async (c, map) => {
    for (const v of vantages) {
      await c.rpc("sim.resume", {}).catch(() => {});
      await c.rpc("player.setpos", v.at);
      // [Doruk-Aksoy] Twice the hold's game time, so a hold past half a minute (monsters crossing a big map) is not cut off.
      await cap.waitTics(c, holdTics, { timeoutMs: scaled(holdWaitMs(holdTics)) });
    }
    const judged = [];
    for (const k of [typeof counter === "function" ? counter(map) : counter].flat()) judged.push(judgeCounter(map, await cap.exec(c, k.command, { quietMs: 400 }), k));
    return { lines: judged.map((r) => r.line), failed: judged.reduce((n, r) => n + r.failed, 0) };
  });
}

// [rc4l] One Vulkan launch per map; at each vantage a capture after each of `steps` (shot.captureSequence), and each box judged between the two captures its `pair` names: for what a command must change (a mark made) and what must survive one (a mode change).
export async function compareSequence({ name, wad, maps, vantages, steps, boxes, iwad = FREEDOOM2, port = 7796, size = [1280, 720], sides = [] }) {
  const exe = slashed(resolveEngine());
  return eachVulkanLaunch({ name, wad, maps, iwad, port, size, side: sides.find((s) => !s.uzdoom) }, async (c, map) => {
    const frames = {};
    for (const v of vantages) {
      const { vk } = await shot.captureSequence(c, { at: v.at, engineBin: exe, tag: `${name}_${map}_${v.name}`, steps });
      frames[v.name] = Object.fromEntries(Object.entries(vk).map(([step, file]) => [step, file ? decodePNG(file) : null]));
    }
    const [first, second] = steps.map((s) => s.name);
    return judge(map, frames, boxes[map], size, [first, second]);
  });
}

// [rc4l] One Vulkan launch per map, each vantage captured twice intervalMs apart, judged before against after: for what must move (a warp) or must not; the launch takes the first side of ours' settings.
// [Doruk-Aksoy] stepTics captures them that many tics apart in a paused sim instead.
export async function compareOverTime({ name, wad, maps, vantages, boxes, intervalMs = 600, stepTics = 0, iwad = FREEDOOM2, port = 7796,
  size = [1280, 720], sides = [] }) {
  const exe = slashed(resolveEngine());
  return eachVulkanLaunch({ name, wad, maps, iwad, port, size, side: sides.find((s) => !s.uzdoom) }, async (c, map) => {
    const frames = {};
    for (const v of vantages) {
      const { vk: [before, after] } = await shot.captureOverTime(c, { at: v.at, engineBin: exe,
        tag: `${name}_${map}_${v.name}`, intervalMs, stepTics });
      frames[v.name] = { before: before ? decodePNG(before) : null, after: after ? decodePNG(after) : null };
    }
    return judge(map, frames, boxes[map], size, ["before", "after"]);
  });
}

// [rc4l] The comparisons that judge a launch against itself rather than UZDoom, which a run on another API runs on that API alone (apiOptions).
// [Doruk-Aksoy] Every netplay client holds each fill to the whole-map compare, late joiners included, which fillMisses reads back.
export const FILL_CHECK = { fua_copy_prescan_check: 1 };

// [rc4l] Each netplay configuration (a name and its players, observers, per-client lag and loss, client cvars) hosted on each map and judged by judgeNetplay(set, label, { wadPath, iwad, map, config }) with the whole set: for what a netgame splits between a server, the players and those watching them.
// [Doruk-Aksoy] The game port follows the bridge port (7840 hosts on 10840), so two sessions' sets on bridge ports of their own never share a game port.
export async function compareNetplay({ name, wad, maps, configs, iwad = FREEDOOM2, port = 7840, gamePort = gamePortFor(port), judgeNetplay }, deps = {}) {
  const { launch = launchNetplay, close = closeNetplay, seams = seamViolations, fills = fillMisses, crash = setCrash, mode = assertLaunchMode,
    replication = async (set) => replicationMisses(await cap.exec(set.server.c, "fua_net_replication")) } = deps;
  const wadPath = writeTemplateFile(name, wad);
  const lines = [], failedGames = [];
  let failed = 0;
  for (const map of maps) for (const config of configs) {
    // [rc4l] A config naming its maps runs on those alone.
    if (config.maps && !config.maps.includes(map)) continue;
    const label = `${map} ${config.name}`, failedBefore = failed;
    // [Doruk-Aksoy] A config may bring its own file in place of the scenario's, such as its map in a pk3.
    const filePath = config.wad ? writeTemplateFile(`${name}-${config.name}`, config.wad) : wadPath;
    let set = null;
    try {
      set = await launch({ iwad, map, files: [filePath], players: config.players ?? 1, observers: config.observers ?? 0, lag: config.lag ?? "", loss: config.loss ?? "", jitter: config.jitter ?? "",
        basePort: port, gamePort, cvars: config.serverCvars || {}, clientCvars: { ...FILL_CHECK, ...(config.clientCvars || {}) }, clientExtraArgs: config.clientExtraArgs || [], broadcast: !!config.broadcast, cheats: config.cheats ?? true, ...(config.api ? { api: config.api } : {}) });
      // [Doruk-Aksoy] A config on another API fails unless each of its clients runs on it.
      if (config.api) for (const cl of set.clients) await mode(cl.c, `${label} ${cl.role}`, config.api, "client");
      const r = await judgeNetplay(set, label, { wadPath: filePath, iwad, map, config });
      lines.push(...(r.lines || [r.line]));
      failed += r.failed;
      // [rc4l] An instance that crashed under the judge fails with its frames, where the checks after it would only time out.
      const died = crash(set);
      if (died) throw died;
      // [rc4l] And the netcode stayed on the threads its seams name, on every instance.
      const crossed = await seams(set);
      if (crossed.length) { lines.push(`FAIL ${label}: ${crossed.join("; ")}`); failed++; }
      // [Doruk-Aksoy] And each client's render copy took every change its map made, which a fill finds from change logs on a client.
      const missed = await fills(set);
      if (missed.length) { lines.push(`FAIL ${label}: ${missed.join("; ")}`); failed++; }
      // [rc4l] And every map change it sent went out the tic it happened.
      const late = await replication(set);
      if (late) { lines.push(`FAIL ${label}: ${late}`); failed++; }
    } catch (e) {
      lines.push(`FAIL ${label}: ${((set && crash(set)) || e).message}`);
      failed++;
    } finally {
      if (set) await close(set);
    }
    if (failed > failedBefore) failedGames.push([map, config.name]);
  }
  return { lines, failed, ...(failed ? { failedGames } : {}) };
}
compareNetplay.netgame = true;
// [Doruk-Aksoy] Netgames are judged by state on their own ports, so scenarios --jobs runs them side by side.
compareNetplay.besideOthers = compareHosted.besideOthers = true;

// [Doruk-Aksoy] Offline first, each side by judgeLaunch, then hosted, each config by judgeNetplay.
// [MGOOOOOO] A map in onlineOnly, such as one a client joins late, is left out of the offline pass.
export async function compareOfflineAndOnline(opts, { offline = compareEachLaunch, online = compareNetplay } = {}) {
  const a = await offline(opts.onlineOnly ? { ...opts, maps: opts.maps.filter((m) => !opts.onlineOnly.includes(m)) } : opts);
  const b = await online(opts);
  return { lines: [...a.lines, ...b.lines], failed: a.failed + b.failed };
}

for (const compare of [compareCounter, compareOverTime, compareSequence, compareQuit, compareSoak, compareEachLaunch, compareHosted, compareNetplay, compareOfflineAndOnline]) compare.judgedAlone = true;
