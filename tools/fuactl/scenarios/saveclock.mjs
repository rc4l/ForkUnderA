// [Doruk-Aksoy] The game keeps to real time across a save, with the clock held through it (cl_waitforsave 1) and left running (0): exit 0 when the tics since just before the save match the time passed, which a save that unfreezes a clock it never froze makes rush ahead (never frozen before) or stand still (frozen before, and a loop that waits for its tic).
//
// usage:  node scenarios/saveclock.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] Tics played before the save, which is how far a clock frozen before them falls back, and how long after it the tics are counted.
export const BEFORE_TICS = 140;
export const WATCH_MS = 2000;
// [Doruk-Aksoy] The most tics the game may be off real time, half a second, where the fault rushes 33 ahead or falls 70 behind.
export const MOST_OFF = 17;
const TICRATE = 35;

// [Doruk-Aksoy] One lit room with the player in it.
export function buildSaveClockWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 256, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] The verdict on what the save printed and the tics that passed in the ms since just before it.
export function judgeSaveClock(label, { saved, tics, ms }) {
  if (!saved) return { line: `FAIL ${label}: the game was not saved, so nothing was tested`, failed: 1 };
  const off = tics - Math.round((ms * TICRATE) / 1000);
  const said = `${tics} tics in the ${(ms / 1000).toFixed(1)} s from the save on, ${Math.abs(off)} ${off < 0 ? "behind" : "ahead of"} real time`;
  return Math.abs(off) <= MOST_OFF ? { line: `PASS ${label}: ${said}`, failed: 0 } : { line: `FAIL ${label}: ${said}`, failed: 1 };
}

// [Doruk-Aksoy] The game's tic.
const gameTic = async (c) => cap.ticOf(await c.rpc("sim.tic", {}));
const SAVE = 'save fuactl_saveclock.zds "saveclock"';

export async function judgeLaunch(c, inst, label, { side } = {}, { waitTics = cap.waitTics, exec = cap.exec, tic = gameTic, sleep = cap.sleep, now = Date.now } = {}) {
  // [Doruk-Aksoy] A held save first, for a side whose clock has been frozen before.
  if (side.frozenBefore) for (const line of ["cl_waitforsave 1", SAVE, "cl_waitforsave 0"]) await exec(c, line, { quietMs: 400 });
  await waitTics(c, BEFORE_TICS);
  const from = await tic(c), at = now();
  const printed = await exec(c, SAVE, { quietMs: 400 });
  await sleep(WATCH_MS);
  return judgeSaveClock(label, { saved: /game saved/i.test(printed), tics: (await tic(c)) - from, ms: now() - at });
}

// [Doruk-Aksoy] The loop with no game thread, whose tics follow the clock's own count, and by default as players run it.
const side = (name, launchCvars, more = {}) => ({ name, launchCvars: { show_messages: 1, longsavemessages: 1, ...launchCvars }, ...more });
export const SIDES = [
  side("held", { cl_waitforsave: 1, fua_gamethread: 0 }),
  side("running", { cl_waitforsave: 0, fua_gamethread: 0 }),
  side("running-capped", { cl_waitforsave: 0, fua_gamethread: 0, cl_capfps: 1 }, { frozenBefore: true }),
  side("running-threaded", { cl_waitforsave: 0, fua_gamethread: 1 }),
];

runScenarioIfMain(import.meta.url, () => ({ name: "saveclock", wad: buildSaveClockWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
