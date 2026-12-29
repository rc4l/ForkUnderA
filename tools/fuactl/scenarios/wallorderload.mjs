// [Doruk-Aksoy] Halls crowded with translucent walls and sprites, each a way to make the walls' order costly: exit 0 when ordering them leaves the pass about as few pipeline switches as sorting by distance alone, which is what a draw moved for nothing costs.
//
// usage:  node scenarios/wallorderload.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import * as cap from "../src/capture.mjs";
import { moveTo } from "../src/shot.mjs";
import { counterStat } from "./xfloorfollow.mjs";

export const SIZE = 4000, POOL_TAG = 9;
const PILLARS = [30, 48];
const ROOM = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" }, GLASS = { texturemiddle: "COMPBLUE" }, PANE = { alpha: 0.5, wrapmidtex: true };

// [Doruk-Aksoy] The same numbers every run, from 0 up to 1.
export function steadyRandom(seed = 1) {
  let s = seed;
  return () => (s = (s * 16807) % 2147483647) / 2147483647;
}

const hall = (m) => m.room(0, 0, SIZE, SIZE, ROOM, () => ({ side: WALL }));
const start = (m) => m.thing({ x: 40, y: 40, angle: 45, type: 1 });
const pillar = (m, x, y, i) => m.thing({ x: Math.round(x), y: Math.round(y), angle: 0, type: PILLARS[i % 2] });

function water(m) {
  m.room(SIZE + 2000, 0, SIZE + 2064, 64, { ...ROOM, heightceiling: 300 }, (edge) => ({ side: GLASS,
    ...(edge === "south" ? { line: { special: SPECIAL.Sector_Set3DFloor, arg0: POOL_TAG, arg1: 2, arg3: 155 } } : {}) }));
}

// [Doruk-Aksoy] A hundred pools seen from outside and in, with six pillars in and around each.
export function pools() {
  const m = new UdmfMap(), room = hall(m);
  start(m);
  for (let i = 0; i < 10; i++)
    for (let j = 0; j < 10; j++) {
      const x = i * 400 + 100, y = j * 400 + 100;
      m.block(x, y, x + 200, y + 200, { ...ROOM, id: POOL_TAG }, room);
      for (const [dx, dy] of [[60, 60], [140, 140], [-40, 60], [60, -40], [240, 140], [140, 240]]) pillar(m, x + dx, y + dy, i + j);
    }
  water(m);
  return m;
}

// [Doruk-Aksoy] Thirty-nine panes the width of the hall, one behind another, with forty pillars between each two.
export function panes() {
  const m = new UdmfMap(), random = steadyRandom(), rows = 40, deep = SIZE / rows;
  const rooms = Array.from({ length: rows }, () => m.sector(ROOM));
  start(m);
  rooms.forEach((s, i) => {
    m.wall(0, i * deep, 0, (i + 1) * deep, s, WALL);
    m.wall(SIZE, (i + 1) * deep, SIZE, i * deep, s, WALL);
    if (i > 0) m.opening(0, i * deep, SIZE, i * deep, rooms[i - 1], s, GLASS, GLASS, PANE);
    for (let k = 0; k < 40; k++) pillar(m, 90 + k * 97 + random() * 40, (i + 0.25 + random() * 0.5) * deep, k);
  });
  m.wall(SIZE, 0, 0, 0, rooms[0], WALL);
  m.wall(0, SIZE, SIZE, SIZE, rooms[rows - 1], WALL);
  return m;
}

// [Doruk-Aksoy] Nine hundred short panes standing free at every angle, with a pillar beside each.
export function grates() {
  const m = new UdmfMap(), room = hall(m), random = steadyRandom(), cells = 30, cell = SIZE / cells;
  start(m);
  for (let i = 0; i < cells; i++)
    for (let j = 0; j < cells; j++) {
      const x = (i + 0.5) * cell, y = (j + 0.5) * cell, a = random() * 2 * Math.PI, dx = Math.round(32 * Math.cos(a)), dy = Math.round(32 * Math.sin(a));
      if (i + j === 0) continue;
      const [cx, cy] = [Math.round(x), Math.round(y)];
      m.opening(cx - dx, cy - dy, cx + dx, cy + dy, room, room, GLASS, GLASS, PANE);
      pillar(m, x - dy * 1.4, y + dx * 1.4, i + j);
    }
  return m;
}

// [Doruk-Aksoy] One long body of water through a crowd of two and a half thousand pillars.
export function crowd() {
  const m = new UdmfMap(), room = hall(m), random = steadyRandom(), cells = 50, cell = SIZE / cells;
  start(m);
  m.block(200, 1800, 3800, 2200, { ...ROOM, id: POOL_TAG }, room);
  for (let i = 0; i < cells; i++)
    for (let j = 0; j < cells; j++) if (i + j > 1) pillar(m, (i + 0.3 + random() * 0.4) * cell, (j + 0.3 + random() * 0.4) * cell, i + j);
  water(m);
  return m;
}

export const MAPS = { MAP01: pools, MAP02: panes, MAP03: grates, MAP04: crowd };

export function buildWallOrderLoadWad() {
  return wad(Object.entries(MAPS).flatMap(([name, build]) => mapLumps(name, build())));
}

export const VANTAGES = [
  { name: "corner", at: { x: 40, y: 40, z: 0, angle: 45, pitch: 0 } },
  { name: "middle", at: { x: 2000, y: 2050, z: 0, angle: 30, pitch: 0, force: 1 } },
];

// [Doruk-Aksoy] The most switches ordering may leave: a share of the distance sort's, regrouping every draw by the walls having left 2.3 times as many, and a few for the draws rightly moved, which count where the sort leaves almost none; then the draws a view must sort to be a load at all.
export const SWITCH_SHARE = 1.2, SWITCHES_MOVED = 40, LEAST_DRAWS = 200;

// [Doruk-Aksoy] The verdict on one view's counters with the walls' order off and on.
export function judgeLoad(label, { off, on, draws, ms }) {
  if (off === null || on === null || draws === null) return { line: `FAIL ${label}: fua_stats printed no switches or ordered draws`, failed: 1 };
  if (draws < LEAST_DRAWS) return { line: `FAIL ${label}: only ${draws} draws ordered`, failed: 1 };
  const failed = on > off * SWITCH_SHARE + SWITCHES_MOVED ? 1 : 0;
  return { line: `${failed ? "FAIL" : "PASS"} ${label}: ${draws} draws ordered in ${Number(ms).toFixed(3)} ms, ${on} pipeline switches a frame against ${off} by distance alone`, failed };
}

export async function judgeLaunch(c, inst, label) {
  const lines = [];
  let failed = 0;
  for (const v of VANTAGES) {
    await moveTo(c, v.at);
    const read = {};
    for (const [key, value] of [["off", 0], ["on", 1]]) {
      await cap.exec(c, `fua_dg_blendsides ${value}`);
      // [Doruk-Aksoy] Past the frames the stats keep, so every one of them was drawn this way.
      await cap.capturePerf(c, { frames: 260, warmup: 20 });
      read[key] = await cap.exec(c, "fua_stats json", cap.SLOW_COMMAND);
    }
    const verdict = judgeLoad(`${label} ${v.name}`, { off: counterStat(read.off, "gpu/pipeline_switches", "mean"), on: counterStat(read.on, "gpu/pipeline_switches", "mean"),
      draws: counterStat(read.on, "scene/wall_ordered", "mean"), ms: counterStat(read.on, "scene/wall_order", "mean") });
    lines.push(verdict.line);
    failed += verdict.failed;
  }
  return { line: lines.join("\n"), failed: failed ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "wallorderload", wad: buildWallOrderLoadWad(), maps: Object.keys(MAPS), sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
