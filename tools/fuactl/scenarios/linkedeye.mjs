// [Doruk-Aksoy] The eye and the ear through linked portals: exit 0 when the frames drawn while the player falls through a linked floor keep to one room above it and the other below with no jump between,
// a chase camera stands past a linked window or ceiling behind the player, and an actor's and a sector's sound past a window come from where they are seen.
//
// usage:  node scenarios/linkedeye.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { FIX } from "../src/lanelog.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { compareEachLaunch, MUTE, runScenarioIfMain } from "../src/template.mjs";
import { recordViewTrace } from "../src/trace.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { addRooms, FAR_X, GATE_X, laneY, MIDDLE, PLANE_Z } from "./linkedplay.mjs";

const HUMMER = 20001, FLOOR_TAG = 77, WINDOW = 0, PLANE = 1, SOUND = "zx/linkedhum", FLOOR_SOUND = "plats/pt1_mid";
export const DECORATE = `actor FuaHummer ${HUMMER}\n{\n\t+NOGRAVITY\n\tStates\n\t{\n\tSpawn:\n\t\tPLAY A 1\n\t\tPLAY A 1 A_PlaySound("${SOUND}", 0, 1.0, 1)\n\t\tPLAY A -1\n\t\tStop\n\t}\n}\n`;
export const SNDINFO = `${SOUND} dsbspwlk\n`;
const LISTENER = { x: 256, y: laneY(WINDOW) + MIDDLE }, HUM_AT = { x: 200, y: 300 };
// [Doruk-Aksoy] Each sound where the near room has it: the actor as far past the window as it stands past the far one, and the sector's from the nearest edge of its floor, in the window.
export const SOUNDS = [
  { name: SOUND, x: GATE_X + HUM_AT.x, y: laneY(WINDOW) + HUM_AT.y },
  { name: FLOOR_SOUND, x: GATE_X, y: LISTENER.y },
];

export const FALL = { rounds: 10, tics: 40, z: PLANE_Z + 120, x: MIDDLE, y: laneY(PLANE) + MIDDLE };
export function fallScript() {
  const s = new AcsScript();
  for (let i = 0; i < FALL.rounds; i++) {
    s.emit(PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, (FAR_X + FALL.x) * FIX, PCD.PUSHNUMBER, FALL.y * FIX, PCD.PUSHNUMBER, FALL.z * FIX, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP);
    s.emit(PCD.DELAYDIRECT, FALL.tics);
  }
  s.emit(PCD.TERMINATE);
  return s.words();
}

export function buildLinkedEyeWad() {
  const m = new UdmfMap();
  addRooms(m, WINDOW, { join: "line", far: { id: FLOOR_TAG } });
  addRooms(m, PLANE, { join: "plane" });
  m.thing({ ...LISTENER, angle: 0, type: 1 });
  m.thing({ x: FAR_X + HUM_AT.x, y: laneY(WINDOW) + HUM_AT.y, height: 40, angle: 0, type: HUMMER });
  const lower = [...callSpecial(SPECIAL.Floor_LowerByValue, [FLOOR_TAG, 8, 240]), PCD.TERMINATE];
  const behavior = acsScripts([{ code: lower, type: SCRIPT.CLOSED, number: 1 }, { code: fallScript(), type: SCRIPT.CLOSED, number: 2 }]);
  return wad([{ name: "DECORATE", data: DECORATE }, { name: "SNDINFO", data: SNDINFO }, ...mapLumps("MAP01", m, { behavior })]);
}

// [Doruk-Aksoy] What a listsoundchannels log has of each sound, off by more than a unit or missing.
export function judgeSounds(log) {
  return SOUNDS.flatMap(({ name, x, y }) => {
    const line = String(log).split("\n").find((l) => l.startsWith(`${name} at (`)), at = line && [...line.slice(name.length).matchAll(/-?\d+\.\d+/g)].slice(0, 3).map(Number);
    if (!at) return [`${name} isn't playing`];
    return Math.hypot(at[0] - x, at[2] - y) > 1 ? [`${name} is heard from (${at[0]}, ${at[2]}), not (${x}, ${y})`] : [];
  });
}

// [Doruk-Aksoy] Spots a chase camera reaches through a portal from, by where its eye must be drawn.
export const CHASES = [
  { name: "window", at: { x: GATE_X - 30, y: LISTENER.y, z: 0, angle: 180, pitch: 0 }, eye: { x: FAR_X + 60, y: LISTENER.y } },
  { name: "ceiling", at: { x: MIDDLE, y: FALL.y, z: PLANE_Z - 66, angle: 180, pitch: 60 }, eye: { x: FAR_X + MIDDLE + 45, y: FALL.y } },
  { name: "near", at: { x: GATE_X - 30, y: LISTENER.y, z: 0, angle: 0, pitch: 0 }, eye: { x: GATE_X - 120, y: LISTENER.y } },
];
export function judgeChase({ name, eye }, view) {
  return Math.hypot(view.viewx - eye.x, view.viewy - eye.y) > 2 ? [`the chase camera by the ${name} is drawn from (${view.viewx.toFixed(1)}, ${view.viewy.toFixed(1)}), not (${eye.x}, ${eye.y})`] : [];
}

export const NEAR_PLANE = 60, WANTED = 6;
// [Doruk-Aksoy] Every view of the falls stands on the one line, in the upper room over the plane and the lower one under it, and some are drawn close by on both sides.
export function judgeFall(views) {
  const off = (v) => Math.hypot(v.x - FALL.x - (v.z > PLANE_Z ? FAR_X : 0), v.y - FALL.y), close = (side) => views.filter((v) => side * (v.z - PLANE_Z) > 0 && Math.abs(v.z - PLANE_Z) < NEAR_PLANE).length;
  const astray = views.filter((v) => off(v) > 0.1), faults = [];
  if (astray.length) faults.push(`${astray.length} of ${views.length} views of the fall are off it, one at (${astray[0].x.toFixed(1)}, ${astray[0].y.toFixed(1)}, ${astray[0].z.toFixed(1)})`);
  if (close(1) < WANTED || close(-1) < WANTED) faults.push(`${close(1)} views just over the plane and ${close(-1)} just under it, not ${WANTED} of each`);
  return faults;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  await cap.exec(c, "puke 1", { quietMs: 100 });
  await cap.waitTics(c, 15);
  // [Doruk-Aksoy] The floor's sound comes in bursts a busy machine can look between, so a missing one is looked for again.
  let faults = judgeSounds(await cap.exec(c, "listsoundchannels", { quietMs: 300 }));
  for (let look = 0; look < 8 && faults.some((f) => f.endsWith("isn't playing")); look++) {
    await cap.waitTics(c, 3);
    faults = judgeSounds(await cap.exec(c, "listsoundchannels", { quietMs: 300 }));
  }
  for (const command of ["fly", "chase"]) await cap.exec(c, command, { quietMs: 100 });
  for (const spot of CHASES) {
    await c.rpc("player.setpos", spot.at);
    await cap.waitTics(c, 6);
    faults.push(...judgeChase(spot, await c.rpc("view.angle", {})));
  }
  for (const command of ["fly", "chase", "puke 2"]) await cap.exec(c, command, { quietMs: 100 });
  await cap.waitTics(c, 4);
  const views = await recordViewTrace(c, { out: path.join(tempDir("linkedeye-"), "views.csv").replaceAll("\\", "/"), exec: cap.exec, during: () => cap.waitTics(c, (FALL.rounds - 2) * FALL.tics) });
  faults.push(...judgeFall(views));
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `${views.length} views kept to the fall, and the chase camera and the sounds are where they are seen`}`, failed: faults.length ? 1 : 0 };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_cheats: 1, screenblocks: 12, cl_viewbob: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "linkedeye", wad: buildLinkedEyeWad(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
