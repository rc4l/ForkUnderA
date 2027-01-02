// [Doruk-Aksoy] The local player's early view (features/own-eye) where something other than their own legs moves them: on a lift, through a teleport line, teleported, pinned and pushed by scripts, into a wall, by a polyobject, through a turned line portal with things
// carried, and as tics go on and off the game thread: exit 0 when each view stays where the game puts it, as with tics inline.
//
// usage:  node scenarios/owneyeplaces.mjs [port]
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING, ENGINE_THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { parseViewTrace } from "../src/trace.mjs";
import { aheadError, spread } from "../src/vieweye.mjs";
import * as cap from "../src/capture.mjs";
import { AHEAD, decorate } from "./owneyelag.mjs";
import { threadedOf } from "./unlaggedhit.mjs";

const ONE = 65536;
export const LIFT_STEP = 4;
const LIFT_TAG = 7, DEST_TID = 31, POLY = 1;
export const MARK = "ZXEyeMark", MARK_ED = 20711;
// [Doruk-Aksoy] The near rooms end at the teleport line, the far one is where it and the script lead.
export const LINE_X = 3000, END_X = 3600, FAR = [20000, 23000], DEST = [20500, 512], PIN = [1500, 512], RADIUS = 16;
// [Doruk-Aksoy] The portal's line, met going east, and where its other side leads north.
export const PORTAL_X = 8500, PORTAL_OUT = [13250, 200];
const PORTAL_IN_ID = 41, PORTAL_OUT_ID = 42;
// [Doruk-Aksoy] Just over a tic's run: in the tic that crosses, what is carried waits on the far side for the eye; an item warped with tics inline streaks across the map there, which is not held against it.
const TIC_RUN = 18;
// [Doruk-Aksoy] Carried by the player: one warped ahead of them each tic and one stuck there.
export const WARPED = "ZXEyeAhead", STUCK = "ZXEyeStuck";
const ROOM = { heightfloor: 0, heightceiling: 512, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };

const DECORATE = `Actor ${MARK} ${MARK_ED}\n{\n  Radius 8\n  Height 16\n  States\n  {\n  Spawn:\n    PLSS A -1\n    Stop\n  }\n}\n`;

const loopEach = (times, body) => Array.from({ length: times }, () => body).flat();
const put = ([x, y]) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, x * ONE, PCD.PUSHNUMBER, y * ONE, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.SETACTORPOSITION, PCD.DROP];
// [Doruk-Aksoy] Each puked by its step: the lift up and down, one teleport, the player pinned every tic and every other tic, the polyobject's push.
export const SCRIPTS = { lift: 1, teleport: 2, pin: 3, pinSecond: 4, push: 5 };
const code = {
  lift: loopEach(2, [...callSpecial(SPECIAL.Floor_RaiseByValue, [LIFT_TAG, 32, 96]), PCD.DELAYDIRECT, 34, ...callSpecial(SPECIAL.Floor_LowerByValue, [LIFT_TAG, 32, 96]), PCD.DELAYDIRECT, 34]),
  teleport: [PCD.DELAYDIRECT, 20, ...callSpecial(SPECIAL.Teleport, [DEST_TID, 0, 0])],
  pin: loopEach(100, [...put(PIN), PCD.DELAYDIRECT, 1]),
  pinSecond: loopEach(50, [...put(PIN), PCD.DELAYDIRECT, 2]),
  // [Doruk-Aksoy] And back for the next run, 128 the way west in a polyobject's bytes of a turn.
  push: [...callSpecial(SPECIAL.Polyobj_Move, [POLY, 32, 0, 192]), PCD.DELAYDIRECT, 80, ...callSpecial(SPECIAL.Polyobj_Move, [POLY, 255, 128, 192])],
};

export function buildPlacesMap() {
  const m = new UdmfMap();
  // [Doruk-Aksoy] Walled by hand, as a room has all four walls and the line between these two must be open.
  const near = m.sector(ROOM), past = m.sector(ROOM);
  m.wall(0, 0, 0, 1024, near, WALL);
  m.wall(0, 1024, LINE_X, 1024, near, WALL);
  m.wall(LINE_X, 0, 0, 0, near, WALL);
  m.wall(LINE_X, 1024, END_X, 1024, past, WALL);
  m.wall(END_X, 1024, END_X, 0, past, WALL);
  m.wall(END_X, 0, LINE_X, 0, past, WALL);
  // [Doruk-Aksoy] Its front faces west, as a teleport line works from its front alone.
  m.opening(LINE_X, 1024, LINE_X, 0, near, past, {}, {}, { special: SPECIAL.Teleport, arg0: DEST_TID, playercross: true, repeatspecial: true });
  m.block(200, 384, 456, 640, { ...ROOM, id: LIFT_TAG }, near, () => ({ texturebottom: "STEP1" }), () => ({ texturebottom: "STEP1" }));
  m.room(FAR[0], 0, FAR[1], 1024, ROOM, () => ({ side: WALL }));
  const before = m.room(6000, 0, 9000, 1024, ROOM, () => ({ side: WALL })), after = m.room(12000, 0, 15000, 3000, ROOM, () => ({ side: WALL }));
  m.opening(PORTAL_X, 768, PORTAL_X, 256, before, before, {}, {}, { special: SPECIAL.Line_SetPortal, id: PORTAL_IN_ID, arg0: PORTAL_OUT_ID, arg1: PORTAL_IN_ID, arg2: 1, arg3: 0 });
  m.opening(PORTAL_OUT[0] + 256, PORTAL_OUT[1], PORTAL_OUT[0] - 256, PORTAL_OUT[1], after, after, {}, {}, { id: PORTAL_OUT_ID });
  const tpl = m.room(5000, 0, 5256, 256, ROOM, () => ({ side: WALL }));
  const side = { texturemiddle: "BIGDOOR1" };
  m.wall(5064, 64, 5192, 64, tpl, side, { special: SPECIAL.Polyobj_StartLine, arg0: POLY });
  m.wall(5192, 64, 5192, 192, tpl, side);
  m.wall(5192, 192, 5064, 192, tpl, side);
  m.wall(5064, 192, 5064, 64, tpl, side);
  m.thing({ x: 5128, y: 128, angle: POLY, type: ENGINE_THING.PolyAnchor });
  m.thing({ x: 2200, y: 800, angle: POLY, type: ENGINE_THING.PolySpawn });
  m.thing({ x: DEST[0], y: DEST[1], angle: 0, type: THING.TeleportDest, id: DEST_TID });
  m.thing({ x: 420, y: 512, angle: 0, type: MARK_ED });
  m.thing({ x: 320, y: 512, angle: 0, type: 1 });
  for (const type of [20701, 20705]) m.thing({ x: 400, y: 200, angle: 0, type });
  return m;
}

export const buildPlacesPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildPlacesMap(), { behavior: acsScripts(Object.entries(SCRIPTS).map(([name, number]) => ({ number, type: SCRIPT.CLOSED, code: [...code[name], PCD.TERMINATE] }))) })) },
  { name: "decorate.txt", data: DECORATE + decorate(false) },
]);

const u = (n) => Number(n).toFixed(2);
const among = (rows, lo, hi) => rows.filter((r) => r.x > lo && r.x < hi);
const travel = (rows) => Math.max(...rows.map((r) => Math.hypot(r.x - rows[0].x, r.y - rows[0].y, r.z - rows[0].z)));

// [Doruk-Aksoy] Frames that went back against a run east, and how far the worst did.
export function backward(rows, least = 0.25) {
  const back = rows.slice(1).map((r, i) => rows[i].x - r.x).filter((d) => d > least);
  return { n: back.length, worst: back.length ? Math.max(...back) : 0 };
}

const offPin = (r) => Math.hypot(r.x - PIN[0], r.y - PIN[1]);
// [Doruk-Aksoy] A frame past the portal told as if the floor went straight on there, and the same for each thing carried, which crosses on its own.
export function unfolded(r) {
  const at = (x, y) => (x < (PORTAL_X + PORTAL_OUT[0]) / 2 ? [x, y] : [PORTAL_X + y - PORTAL_OUT[1], PIN[1] + PORTAL_OUT[0] - x]);
  const out = { ...r, yaw: r.x < (PORTAL_X + PORTAL_OUT[0]) / 2 ? r.yaw : r.yaw - 90 };
  for (const p of ["", "a1", "a2"]) [out[`${p}x`], out[`${p}y`]] = at(r[`${p}x`], r[`${p}y`]);
  return out;
}

// [Doruk-Aksoy] How far the eye's height over the thing on the lift strays from its mean.
export function liftSway(rows) {
  const over = rows.map((r) => r.z - r.a0z), mid = spread(over).mean;
  return spread(over.map((h) => Math.abs(h - mid))).worst;
}

// [Doruk-Aksoy] What each place's frames must show, its faults and figures.
export const JUDGES = {
  // [Doruk-Aksoy] The eye's height over a thing on the same lift, a tic of its travel apart inline too as a player's eye is set before the floor moves.
  lift(rows, { slack = LIFT_STEP + 0.5 } = {}) {
    const off = liftSway(rows);
    const rode = Math.max(...rows.map((r) => r.z)) - Math.min(...rows.map((r) => r.z));
    return { faults: [...(rode > 80 ? [] : [`the lift took the eye ${u(rode)} units, not 96`]), ...(off <= slack ? [] : [`the eye swayed ${u(off)} units over the lift`])], figure: `rode ${u(rode)}, swayed ${u(off)}` };
  },
  // [Doruk-Aksoy] No frame between the two sides.
  jump(rows) {
    const between = among(rows, END_X - RADIUS, FAR[0] + RADIUS).length, past = among(rows, LINE_X + 20, END_X).length, far = among(rows, FAR[0] + RADIUS, FAR[1]).length;
    return { faults: [...(far ? [] : ["nobody arrived"]), ...(between ? [`${between} frames drawn between the two sides`] : []), ...(past ? [`${past} frames drawn past the line`] : [])], figure: `${far} frames on the far side` };
  },
  // [Doruk-Aksoy] Once pinned a moment, the eye stays at the pin.
  pin(rows, { slack = 0.5 } = {}) {
    const from = rows[0].us + 600e3, held = rows.filter((r) => r.us > from && r.us < from + 1500e3);
    const off = spread(held.map(offPin));
    return { faults: off.n && off.worst <= slack ? [] : [`the pinned eye was drawn ${u(off.worst)} units off`], figure: `${u(off.worst)} off the pin at worst` };
  },
  // [Doruk-Aksoy] Never into the wall.
  wall(rows) {
    const most = Math.max(...rows.map((r) => r.x));
    return { faults: most > END_X - RADIUS - 4 && most <= END_X - RADIUS + 0.01 ? [] : [`the eye came to ${u(most)}, the wall holding it at ${END_X - RADIUS}`], figure: `came to ${u(most)}` };
  },
  push(rows) {
    const went = travel(rows), back = backward(rows);
    return { faults: [...(went > 60 ? [] : [`the polyobject pushed the eye ${u(went)} units`]), ...(back.n ? [`${back.n} frames went back, ${u(back.worst)} at worst`] : [])], figure: `pushed ${u(went)}` };
  },
  // [Doruk-Aksoy] Never drawn past the line or behind the far one, nor going back, and what is carried kept ahead on both sides.
  portal(rows, { slack = TIC_RUN } = {}) {
    const near = among(rows, 6000, 9000), far = among(rows, 12000, 15000);
    const past = near.filter((r) => r.x > PORTAL_X + 1).length, behind = far.filter((r) => r.y < PORTAL_OUT[1] - 1).length, back = backward(near).n + backward(far.map((r) => ({ x: r.y }))).n;
    const flat = rows.map(unfolded), off = Math.max(...[1, 2].map((n) => Math.max(...aheadError(flat, n, AHEAD))));
    return { off, faults: [...(near.length && far.length ? [] : [`${near.length} and ${far.length} frames on the two sides`]), ...(past + behind ? [`${past} frames past the line and ${behind} behind the far one`] : []),
      ...(back ? [`${back} frames went back`] : []), ...(off <= slack ? [] : [`what is carried was drawn ${u(off)} units off`])], figure: `${near.length} and ${far.length} frames, carried ${u(off)} off at worst` };
  },
  // [Doruk-Aksoy] A run east, never back.
  onward(rows) {
    const back = backward(rows), went = travel(rows);
    return { faults: [...(went > 400 ? [] : [`ran ${u(went)} units`]), ...(back.n ? [`${back.n} frames went back, ${u(back.worst)} at worst`] : [])], figure: `ran ${u(went)}` };
  },
};

// [Doruk-Aksoy] Each place: where the player starts, what they hold, the script run, how long it is traced and its judge; `switches` the commands run in turn meanwhile.
export const PLACES = [
  { name: "lift", at: [320, 512], script: SCRIPTS.lift, ms: 3600, judge: "lift", against: (rows) => ({ slack: Math.max(LIFT_STEP, liftSway(rows)) + 0.5 }) },
  { name: "teleport line", at: [LINE_X - 250, 512], hold: "+forward", ms: 1600, judge: "jump" },
  { name: "script teleport", at: [1000, 512], hold: "+forward", script: SCRIPTS.teleport, ms: 1600, judge: "jump" },
  { name: "pinned", at: PIN, hold: "+forward", script: SCRIPTS.pin, ms: 2600, judge: "pin" },
  // [Doruk-Aksoy] Pinned every other tic the game itself lets the player go a tic's move.
  { name: "pinned every other tic", at: PIN, hold: "+forward", script: SCRIPTS.pinSecond, ms: 2600, judge: "pin", against: (rows) => ({ slack: spread(rows.map(offPin)).worst + 0.5 }) },
  { name: "wall", at: [END_X - 300, 512], hold: "+forward", ms: 1500, judge: "wall" },
  { name: "polyobject", at: [2200 + 64 + RADIUS + 2, 800], script: SCRIPTS.push, ms: 2500, judge: "push" },
  { name: "portal", at: [PORTAL_X - 300, 512], hold: "+forward", ms: 1800, judge: "portal", against: () => ({ slack: TIC_RUN }) },
  { name: "switched", at: [500, 200], hold: "+forward", ms: 2600, judge: "onward", switches: true },
];

async function tracePlace(c, place, threaded) {
  await cap.exec(c, `fua_gamethread ${threaded ? 1 : 0}`, { quietMs: 60 });
  await c.rpc("player.setpos", { x: place.at[0], y: place.at[1], angle: 0, pitch: 0 });
  await cap.waitTics(c, 20);
  const csv = path.join(tempDir("fua-owneyeplaces-"), "view.csv").replaceAll("\\", "/"), before = await threadedOf(c);
  await cap.exec(c, `fua_viewtrace 200000 "${csv}" ${MARK} ${WARPED} ${STUCK}`, { quietMs: 60 });
  if (place.hold) await cap.exec(c, place.hold, { quietMs: 30 });
  if (place.script) await cap.exec(c, `puke ${place.script}`, { quietMs: 30 });
  const until = Date.now() + place.ms, from = await cap.tic(c);
  for (let on = threaded ? 0 : 1; place.switches && Date.now() < until; on ^= 1) { await cap.exec(c, `fua_gamethread ${threaded ? on : 0}`, { quietMs: 30 }); await cap.sleep(250); }
  await cap.sleep(Math.max(0, until - Date.now()));
  // [Doruk-Aksoy] And as many tics as that time holds, or a machine that stalled would end the trace before the player gets there.
  const short = Math.floor((place.ms * 35) / 1000) - 3 - ((await cap.tic(c)) - from);
  if (short > 0) await cap.waitTics(c, short);
  await cap.exec(c, "fua_viewtrace end", cap.SLOW_COMMAND);
  if (place.hold) await cap.exec(c, place.hold.replace("+", "-"), { quietMs: 30 });
  const ran = (await threadedOf(c)) - before;
  await cap.waitTics(c, 40);
  return { rows: parseViewTrace(fs.readFileSync(csv, "utf8")), ran };
}

// [Doruk-Aksoy] A place's verdict from its frames beside the game thread, one marked `against` held to what it is inline.
export function judgePlace(place, inline, threaded) {
  const was = JUDGES[place.judge](inline);
  const got = JUDGES[place.judge](threaded, place.against ? place.against(inline) : {});
  return { faults: [...(place.against ? [] : was.faults.map((f) => `inline, ${f}`)), ...got.faults], figure: `${got.figure}; inline ${was.figure}` };
}

const chosen = () => PLACES.filter((p) => !process.env.OWNEYE_PLACE || p.name === process.env.OWNEYE_PLACE);

export async function judgeLaunch(c, inst, label) {
  const lines = [];
  let failed = 0;
  for (const text of ["movebob 0", "vid_maxfps 200", "notarget", ...(process.env.OWNEYE_EARLY ? [`fua_own_eye_early ${process.env.OWNEYE_EARLY}`] : [])]) await cap.exec(c, text, { quietMs: 60 });
  await cap.waitTics(c, 50);
  for (const place of chosen()) {
    const inline = await tracePlace(c, place, false), beside = await tracePlace(c, place, true);
    const { faults, figure } = judgePlace(place, inline.rows, beside.rows);
    if (inline.ran !== 0 || !(beside.ran > 0)) faults.push(`${inline.ran} and ${beside.ran} tics ran on the game thread, not none and some`);
    lines.push(`${faults.length ? "FAIL" : "PASS"} ${label} ${place.name}: ${faults.length ? `${faults.join("; ")} | ` : ""}${figure}`);
    failed += faults.length ? 1 : 0;
  }
  return { line: lines.join("\n"), failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "owneyeplaces", wad: buildPlacesPk3(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
