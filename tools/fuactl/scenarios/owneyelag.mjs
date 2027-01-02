// [Doruk-Aksoy] The local player's own motion beside their aim with tics on the game thread (features/own-eye): a player runs over a flat floor with the aim swept to and fro and actors warped and stuck to them, exit 0 when the
// motion trails the aim no more than with tics inline, and each actor is drawn as steadily by the eye as there.
//
// usage:  node scenarios/owneyelag.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { parseViewTrace } from "../src/trace.mjs";
import { aheadError, besideError, motionLagMs, orbitError, shake, spread } from "../src/vieweye.mjs";
import * as cap from "../src/capture.mjs";
import { threadedOf } from "./unlaggedhit.mjs";

// [Doruk-Aksoy] The sweep of the aim, in degrees each way and seconds a swing.
export const SWEEP = 40, PERIOD = 1.5;
// [Doruk-Aksoy] How much later than inline the motion may come, where a view from the whole tic comes 28.6 ms later.
export const MOST_LATER_MS = 6;
// [Doruk-Aksoy] How much further off its place, on average and at worst, an actor may be drawn than with tics inline.
export const MOST_FURTHER = 0.5, MOST_WORSE = 2;
// [Doruk-Aksoy] And for a mirror of one the server warps, a tic of travel: how far behind it is drawn goes by how the client's tics fall between the server's, which differs from launch to launch.
export const MIRROR_FURTHER = 12, MIRRORED = ["ahead", "slow", "orbit", "light"];
export const AHEAD = 48, TURN = 8, BESIDE = 16;
const RUN_MS = 1200, TRACE_MS = 6000;

const W = "WARPF_NOCHECKPOSITION | WARPF_INTERPOLATE";
const LOOK = "+NOINTERACTION +NOGRAVITY Radius 4 Height 4";
const actor = (name, ed, body, vars = "") => `Actor ${name} ${ed}\n{\n  ${vars}\n  ${LOOK}\n  States\n  {\n  Spawn:\n${body}\n  }\n}\n`;
// [Doruk-Aksoy] The actors, in the order the trace follows them.
export const CARRIED = ["ZXEyeAhead", "ZXEyeSlow", "ZXEyeOrbit", "ZXEyeBeside", "ZXEyeStuck"];
// [Doruk-Aksoy] Followed beside them: the light the warped one carries, and the player's own body, which mirrors draw.
export const LIGHT = "ZXEyeAhead.light", BODY = "DoomPlayer";
export const GLDEFS = "pointlight ZXEYELIGHT\n{\n  color 1.0 0.5 0.2\n  size 64\n}\n\nobject ZXEyeAhead\n{\n  frame PLSS { light ZXEYELIGHT }\n}\n";
const ACTORS = [
  actor("ZXEyeAhead", 20701, `    PLSS A 1 A_Warp(AAPTR_PLAYER1, ${AHEAD}, 0, 32, 0, ${W})\n    Loop`),
  // [Doruk-Aksoy] Warps every second tic alone, as some mods' auras do.
  actor("ZXEyeSlow", 20702, `    PLSS A 2 A_Warp(AAPTR_PLAYER1, ${AHEAD}, 0, 32, 0, ${W})\n    Loop`),
  actor("ZXEyeOrbit", 20703, `    PLSS A 0 NoDelay A_SpawnItemEx("ZXEyeBeside", 0, 0, 0, 0, 0, 0, 0, SXF_SETMASTER | SXF_NOCHECKPOSITION)\n  Round:\n    PLSS A 1 A_Warp(AAPTR_PLAYER1, ${AHEAD}, 0, 32, user_turn, WARPF_ABSOLUTEANGLE | ${W})\n    PLSS A 0 A_SetUserVar("user_turn", user_turn + ${TURN})\n    Loop`, "var int user_turn;"),
  actor("ZXEyeBeside", 20704, `    PLSS A 1 A_Warp(AAPTR_MASTER, ${BESIDE}, 0, 0, 0, WARPF_ABSOLUTEOFFSET | ${W})\n    Loop`),
  // [Doruk-Aksoy] Asked for until it takes, as a server runs it before its player is in.
  actor("ZXEyeStuck", 20705, `    PLSS A 5 A_fua_Stick(AAPTR_PLAYER1, FUA_STICK_OFFSET | FUA_STICK_RELATIVE | FUA_STICK_TURNS, ${AHEAD}, 0, 32)\n    Loop`),
];
// [Doruk-Aksoy] Run by the server unless `clientside`, which an offline game pays no heed to; a stick is the server's to make, so that one always is.
export const decorate = (clientside) => ACTORS.map((a) => (clientside && !a.includes("A_fua_Stick") ? a.replace(LOOK, `${LOOK} +CLIENTSIDEONLY`) : a)).join("\n");

export function buildOwnEyeMap(things = []) {
  const m = new UdmfMap();
  m.room(0, 0, 30000, 30000, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 15000, y: 15000, angle: 0, type: 1 });
  for (const t of things) m.thing(t);
  return m;
}
export const buildOwnEyePk3 = ({ clientside = true } = {}) => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildOwnEyeMap([20701, 20702, 20703, 20705].map((type, i) => ({ x: 15100, y: 14900 + 50 * i, angle: 0, type }))))) },
  { name: "decorate.txt", data: decorate(clientside) },
  { name: "gldefs.txt", data: GLDEFS },
]);

// [Doruk-Aksoy] One run measured: the lag, and each actor's distance from its place by the eye and how it shakes there.
export function measure(rows) {
  const errors = { ahead: aheadError(rows, 0, AHEAD), slow: aheadError(rows, 1, AHEAD), orbit: orbitError(rows, 2, AHEAD, TURN), stuck: aheadError(rows, 4, AHEAD) };
  if (rows.some((r) => Number.isFinite(r.a3x))) errors.beside = besideError(rows, 3, 2, BESIDE, 0);
  // [Doruk-Aksoy] A light is drawn at its tic's end and not between, so inline too it is up to a tic's travel off.
  if (rows.some((r) => Number.isFinite(r.a5x))) errors.light = aheadError(rows, 5, AHEAD);
  if (rows.some((r) => "a6x" in r)) errors.body = aheadError(rows, 6, 0);
  const index = { ahead: 0, slow: 1, orbit: 2, beside: 3, stuck: 4, light: 5, body: 6 };
  const actors = {};
  for (const [name, list] of Object.entries(errors)) actors[name] = { ...spread(list), shake: spread(shake(rows, index[name])).worst };
  return { lag: motionLagMs(rows, PERIOD), frames: rows.length, actors };
}

const u = (n) => Number(n).toFixed(2);
export const told = (m) => `${m.lag.ms.toFixed(1)} ms, ${m.frames} frames; ` + Object.entries(m.actors).map(([n, a]) => `${n} ${u(a.mean)}/${u(a.worst)} shakes ${u(a.shake)}`).join(", ");

// [Doruk-Aksoy] A run's faults against the same run with its tics inline.
export function runFaults(name, got, inline, { mirrored = false } = {}) {
  const faults = [];
  if (!(got.lag.aimed > SWEEP / 2 && got.lag.moved > SWEEP / 4)) faults.push(`${name}: the aim swept ${u(got.lag.aimed)} degrees and the motion ${u(got.lag.moved)}, so it measured nothing`);
  const later = got.lag.ms - inline.lag.ms;
  if (!(Math.abs(later) <= MOST_LATER_MS)) faults.push(`${name}: the motion came ${later.toFixed(1)} ms later than inline, over ${MOST_LATER_MS}`);
  for (const [n, a] of Object.entries(got.actors)) {
    const was = inline.actors[n];
    if (!a.n) { faults.push(`${name}: ${n} was never drawn`); continue; }
    if (!was) continue;
    const loose = mirrored && MIRRORED.includes(n) ? MIRROR_FURTHER : 0;
    if (!(a.mean <= was.mean + Math.max(loose, MOST_FURTHER))) faults.push(`${name}: ${n} drawn ${u(a.mean)} units off its place, ${u(was.mean)} inline`);
    if (!(a.worst <= was.worst + Math.max(loose, MOST_WORSE))) faults.push(`${name}: ${n} drawn ${u(a.worst)} units off at worst, ${u(was.worst)} inline`);
  }
  return faults;
}

// [Doruk-Aksoy] One run recorded: the cvars set, the player running with the aim swept, each frame's eye and actors read back.
export async function traceRun(c, tag, cvars, followed = [...CARRIED, LIGHT]) {
  for (const [k, v] of Object.entries(cvars)) await cap.exec(c, `${k} ${v}`, { quietMs: 60 });
  const csv = path.join(tempDir("fua-owneye-"), `${tag}.csv`).replaceAll("\\", "/");
  await cap.exec(c, `fua_debug_orbit_period ${PERIOD}`, { quietMs: 60 });
  await cap.exec(c, `fua_debug_orbit ${SWEEP}`, { quietMs: 60 });
  await cap.exec(c, "+speed; +forward", { quietMs: 60 });
  await cap.sleep(RUN_MS);
  const before = await threadedOf(c);
  await cap.exec(c, `fua_viewtrace 200000 "${csv}" ${followed.join(" ")}`, { quietMs: 60 });
  await cap.sleep(TRACE_MS);
  await cap.exec(c, "fua_viewtrace end", cap.SLOW_COMMAND);
  const threaded = (await threadedOf(c)) - before;
  await cap.exec(c, "-forward; -speed; fua_debug_orbit 0", { quietMs: 60 });
  await cap.sleep(800);
  return { rows: parseViewTrace(fs.readFileSync(csv, "utf8")), threaded };
}

// [Doruk-Aksoy] The runs: inline at each frame rate to hold the rest to, and beside the game thread with light tics, heavy ones and few frames; `against` names the run each is held to, none for those.
const THREADED = { fua_gamethread: 1, fua_client_gamethread: 1 }, INLINE = { fua_gamethread: 0, fua_client_gamethread: 0 };
export const RUNS = [
  { name: "inline", cvars: { ...INLINE, fua_debug_playsim_us: 0, vid_maxfps: 200 } },
  { name: "threaded", against: "inline", cvars: { ...THREADED, vid_maxfps: 200 } },
  { name: "heavy tics", against: "inline", cvars: { ...THREADED, vid_maxfps: 200, fua_debug_playsim_us: 18000 } },
  { name: "60 fps inline", cvars: { ...INLINE, vid_maxfps: 60, fua_debug_playsim_us: 0 } },
  { name: "60 fps", against: "60 fps inline", cvars: { ...THREADED, vid_maxfps: 60 } },
];

export async function judgeRuns(c, label, { early = null, tag = "sp", mirrored = false, body = false } = {}) {
  const lines = [], took = {};
  let failed = 0;
  await cap.waitTics(c, 50);
  if (early !== null) await cap.exec(c, `fua_own_eye_early ${early}`, { quietMs: 60 });
  for (const run of RUNS) {
    const { rows, threaded } = await traceRun(c, `${tag}-${run.name.replaceAll(" ", "")}`, run.cvars, [...CARRIED, LIGHT, ...(body ? [BODY] : [])]);
    const m = took[run.name] = measure(rows);
    const faults = runFaults(run.name, m, took[run.against ?? run.name], { mirrored });
    if (!run.against !== (threaded === 0)) faults.push(`${run.name}: ${threaded} tics ran on the game thread`);
    lines.push(`${faults.length ? "FAIL" : "PASS"} ${label} ${run.name}: ${faults.length ? `${faults.join("; ")} | ` : ""}${told(m)}`);
    failed += faults.length ? 1 : 0;
  }
  return { line: lines.join("\n"), failed };
}

export const judgeLaunch = (c, inst, label) => judgeRuns(c, label, { early: process.env.OWNEYE_EARLY ?? null, body: true });

runScenarioIfMain(import.meta.url, () => ({ name: "owneyelag", wad: buildOwnEyePk3(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
