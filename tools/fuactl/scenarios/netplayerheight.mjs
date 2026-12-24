// [Kaori-Chani] How high an observer draws another player who hovers, stands on a floor between
// two whole units, stands on and climbs a slope, rides a lift, climbs stairs and jumps, against
// where the server has them. It reports, and fails only where the fixture itself went wrong.
//
// usage:  node scenarios/netplayerheight.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result, repliesEachTic } from "../src/netacs.mjs";
import { atLevel3, LEGACY_SERVER_CVARS, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { nameByNumber, numberFaults } from "./netpawnfollow.mjs";

export const PLAYER_TID = 41, LIFT_TAG = 7, APROP_GRAVITY = 15;
export const FLOOR = 8, HOVER = 32.5, HALF_FLOOR = 8.5, RISE = 0.5;
export const STEP_HEIGHT = 8, STEP_DEPTH = 32, STEPS = 24, STAIRS_FROM = 128;
// [Kaori-Chani] The lift's speed in eighths of a unit a tic, so its floor is rarely whole.
export const LIFT_SPEED = 3, LIFT_RISE = 120;
// [Kaori-Chani] Each room's x, all 256 wide and LENGTH long from y 0.
export const LENGTH = 1024, WIDTH = 256;
export const ROOM_X = { flat: 0, half: 512, slope: 1024, lift: 1536, stairs: 2048 };
// [Kaori-Chani] The tics after a stage's start that aren't read, and the tics read.
export const LEAD_TICS = 20, READ_TICS = 60;

const slopeAt = (y) => RISE * y;
// [Kaori-Chani] A body set on a slope is dropped there, as its box reaches the floor uphill of it.
export const DROP = 24;
// [Kaori-Chani] The stages: the room, the y and height they start from, the button held, the way
// the player goes up or down, the floor under a y, the lift's own where it moves, and none on the
// stairs, whose steps a body's box reaches before its centre does.
export const STAGES = [
  { name: "hover", room: "flat", y: 256, z: FLOOR + HOVER, gravity: 0, floor: () => FLOOR + HOVER },
  { name: "half floor", room: "half", y: 256, z: HALF_FLOOR, floor: () => HALF_FLOOR },
  { name: "slope stand", room: "slope", y: 301, z: slopeAt(301) + DROP, floor: slopeAt },
  { name: "slope up", room: "slope", y: 64, z: slopeAt(64) + DROP, floor: slopeAt,
    hold: "forward", way: 1 },
  { name: "slope down", room: "slope", y: 940, z: slopeAt(940) + DROP, floor: slopeAt,
    hold: "back", way: -1 },
  { name: "lift", room: "lift", y: 256, z: 0, lift: true, way: 1 },
  { name: "stairs", room: "stairs", y: 64, z: 0, hold: "forward", way: 1 },
  { name: "jump", room: "flat", y: 256, z: FLOOR, hold: "jump" },
];
export const stageScript = (i) => 10 + i;

const fixed = (v) => Math.round(v * 65536);
export function stageCode(stage) {
  const push = (...v) => v.flatMap((n) => [PCD.PUSHNUMBER, n]);
  return [
    ...push(PLAYER_TID, APROP_GRAVITY, fixed(stage.gravity ?? 1)), PCD.SETACTORPROPERTY,
    ...callFunc(ACSF.SetActorVelocity, [PLAYER_TID, 0, 0, 0, 0, 0]), PCD.DROP,
    ...push(PLAYER_TID, fixed(ROOM_X[stage.room] + WIDTH / 2), fixed(stage.y), fixed(stage.z), 0),
    PCD.SETACTORPOSITION, PCD.DROP,
    ...(stage.lift ? callSpecial(SPECIAL.Floor_RaiseByValue, [LIFT_TAG, LIFT_SPEED, LIFT_RISE])
      : []),
    PCD.TERMINATE];
}

const LOOK = { heightceiling: 1024, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
  lightlevel: 192 };
const wallSide = { side: { texturemiddle: "STARTAN2" } };

// [Kaori-Chani] A flight of steps up a room's length, each its own sector, from a flat start.
function addStairs(m, x0) {
  const x1 = x0 + WIDTH, side = wallSide.side;
  const edges = [0, ...Array.from({ length: STEPS + 1 }, (_, i) => STAIRS_FROM + i * STEP_DEPTH),
    LENGTH];
  const sectors = edges.slice(1).map((_, i) =>
    m.sector({ ...LOOK, heightfloor: Math.min(i, STEPS + 1) * STEP_HEIGHT }));
  sectors.forEach((s, i) => {
    m.wall(x0, edges[i], x0, edges[i + 1], s, side);
    m.wall(x1, edges[i + 1], x1, edges[i], s, side);
    if (i > 0) m.opening(x0, edges[i], x1, edges[i], sectors[i - 1], s,
      { texturebottom: "STARTAN2" });
  });
  m.wall(x1, 0, x0, 0, sectors[0], side);
  m.wall(x0, LENGTH, x1, LENGTH, sectors.at(-1), side);
}

// [Kaori-Chani] The map and the lift's sector.
export function buildHeightMap() {
  const m = new UdmfMap();
  const room = (name, props) => m.room(ROOM_X[name], 0, ROOM_X[name] + WIDTH, LENGTH,
    { ...LOOK, ...props }, () => wallSide);
  room("flat", { heightfloor: FLOOR });
  room("half", { heightfloor: FLOOR, floorplane_a: 0, floorplane_b: 0, floorplane_c: 1,
    floorplane_d: -HALF_FLOOR });
  // [Kaori-Chani] The plane's normal is a unit one, as stackslope's is.
  const k = Math.hypot(RISE, 1);
  room("slope", { heightfloor: 0, floorplane_a: 0, floorplane_b: -RISE / k, floorplane_c: 1 / k,
    floorplane_d: 0 });
  const lift = room("lift", { heightfloor: 0, id: LIFT_TAG });
  addStairs(m, ROOM_X.stairs);
  m.thing({ x: WIDTH / 2, y: 256, angle: 90, type: 1 });
  m.thing({ x: WIDTH / 2, y: 128, angle: 90, type: 2 });
  return { map: m, lift };
}

export function buildPlayerHeightPk3() {
  const enter = { number: 1, type: SCRIPT.ENTER,
    code: nameByNumber(PLAYER_TID) };
  const scripts = STAGES.map((s, i) => ({ number: stageScript(i), type: SCRIPT.CLOSED,
    code: stageCode(s) }));
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", buildHeightMap().map,
      { behavior: acsScripts([enter, ...scripts], []) })) }]);
}

// [Kaori-Chani] What a machine draws a player as: its mirror where it has one, else its pawn.
export function drawnRow(rows, player) {
  const mine = (rows || []).filter((r) => r.player === player);
  return mine.find((r) => r.mirror) ?? mine[0] ?? null;
}

// [Kaori-Chani] A machine's reads as { tic, y, z, floor }, floor null where the stage has none.
export function placesOf(reads, player, stage) {
  return reads.flatMap(({ tic, replies: [actors, sectors] }) => {
    const r = drawnRow(actors?.actors, player);
    if (!r) return [];
    const floor = stage.lift ? sectors?.sectors?.[0]?.floor ?? null : stage.floor?.(r.y) ?? null;
    return [{ tic, y: r.y, z: r.z, floor, mirror: !!r.mirror }];
  });
}

const mean = (v) => (v.length ? v.reduce((a, b) => a + b, 0) / v.length : 0);
export function median(v) {
  const s = [...v].sort((a, b) => a - b);
  return s.length ? s[Math.floor(s.length / 2)] : 0;
}

// [Kaori-Chani] How each step up or down changed from the one before, over three tics in a row.
export function bends(places) {
  const out = [];
  for (let i = 2; i < places.length; i++) {
    if (places[i].tic - places[i - 2].tic !== 2) continue;
    out.push(places[i].z - 2 * places[i - 1].z + places[i - 2].z);
  }
  return out;
}

// [Kaori-Chani] A step is uneven when it changed this much more or less than the server's usual,
// which is none on a floor or a slope and a tic's gravity in the air.
export const UNEVEN_BY = 0.25, BACK_BY = 0.01;

// [Kaori-Chani] A machine's figures: how far off the floor it drew the player, the share of uneven
// steps, and the steps that went against the way the stage goes.
export function heightFigures(places, usual, way = 0) {
  const off = places.filter((p) => p.floor !== null).map((p) => Math.abs(p.z - p.floor));
  const b = bends(places);
  let back = 0;
  for (let i = 1; i < places.length; i++) {
    if (places[i].tic - places[i - 1].tic !== 1) continue;
    if (way && (places[i].z - places[i - 1].z) * way < -BACK_BY) back++;
  }
  return { tics: places.length, floors: off.length, mean: mean(off), max: Math.max(0, ...off),
    steps: b.length, uneven: b.filter((d) => Math.abs(d - usual) > UNEVEN_BY).length, back };
}

// [Kaori-Chani] What makes a stage's figures worthless: too few tics read, a mirror missing at
// level 3, a server that didn't hold the player where the stage says, or one that never moved.
export function stageFaults(stage, server, observer, { level3 = false } = {}) {
  const faults = [];
  const say = (f) => faults.push(`${stage.name}: ${f}, so the fixture is invalid`);
  for (const [name, places] of [["server", server], ["observer", observer]])
    if (places.length < READ_TICS / 2) say(`the ${name} was read on ${places.length} tics`);
  if (faults.length) return faults;
  if (level3 && observer.some((p) => !p.mirror)) say("the observer drew no mirror of the player");
  const stands = !stage.hold;
  const off = Math.max(...server.map((p) => (p.floor === null ? 0 : Math.abs(p.z - p.floor))));
  if (stands && off > 0.01) say(`the server's player stood ${off.toFixed(2)} off the floor`);
  const rose = (server.at(-1).z - server[0].z) * (stage.way || 0);
  if (stage.way && rose < 8) say(`the server's player went ${rose.toFixed(1)} units its way`);
  if (stage.hold === "jump" && Math.max(...server.map((p) => p.z)) < stage.z + 8)
    say("the server's player never jumped");
  return faults;
}

export function figureText(f, way) {
  const off = f.floors ? `off the floor ${f.mean.toFixed(2)} mean, ${f.max.toFixed(2)} most; ` : "";
  return `${off}uneven ${f.uneven}/${f.steps}${way ? `, back ${f.back}` : ""}`;
}

const readHeights = (c, lift) => repliesEachTic(c, READ_TICS, [
  ["world.actors", { players: true, mirrors: true }],
  ["world.sectorstate", { first: lift, count: 1 }]]);

export async function judgeNetplay(set, label, { config }) {
  const sc = set.server.c;
  const mover = set.clients.find((m) => m.role === "player");
  const observer = set.clients.find((m) => m.role === "observer");
  const { lift } = buildHeightMap();
  const faults = numberFaults(mover), lines = [];
  await cap.waitTics(sc, 35);
  for (const [i, stage] of STAGES.entries()) {
    await cap.exec(sc, `puke ${stageScript(i)}`, { quietMs: 60 });
    if (stage.hold) await cap.exec(mover.c, `+${stage.hold}`, { quietMs: 60 });
    await cap.waitTics(sc, LEAD_TICS);
    const [s, o] = (await Promise.all([sc, observer.c].map((c) => readHeights(c, lift))))
      .map((reads) => placesOf(reads, mover.player, stage));
    if (stage.hold) await cap.exec(mover.c, `-${stage.hold}`, { quietMs: 60 });
    faults.push(...stageFaults(stage, s, o,
      { level3: atLevel3(config) }));
    const usual = median(bends(s));
    const [fs, fo] = [s, o].map((p) => heightFigures(p, usual, stage.way));
    lines.push(`${stage.name}: the observer ${figureText(fo, stage.way)}`
      + ` (the server ${figureText(fs, stage.way)})`);
  }
  const r = result(label, faults, "read every stage");
  return { ...r, line: `${r.line}; ${lines.join("; ")}` };
}

// [Kaori-Chani] Legacy, which sends a height with its fraction, is the control; level 3 on a LAN
// and with the observer's link jittered.
export const JITTER_MS = 60;
const seats = { players: 1, observers: 1, clientCvars: { cl_run: 0 } };
const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 };
export const CONFIGS = [
  { name: "legacy", ...seats, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", ...seats, serverCvars: level3 },
  { name: "snap3jitter", ...seats, jitter: `0,${JITTER_MS}`, serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netplayerheight", wad: buildPlayerHeightPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
