// [Doruk-Aksoy] Big map loads: exit 0 when a UDMF vertex past 32768 units is refused by name instead of wrapping, and a 40,000-sector region loads where the recursive zone and map-section walks overflowed the stack.
//
// usage:  node scenarios/bigmaps.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
// [Doruk-Aksoy] Kaori's generated room sat at x 40,176 and loaded at -25,360.
export const FAR_X = 40176;
// [Doruk-Aksoy] Cells per row and rows of the snake; every cell is one more frame deep for a recursive walk.
export const SNAKE = { cells: 250, rows: 160, size: 32, gap: 32 };
export const REFUSAL = /vertex x = 40176 is outside the -32768 to 32767\.99998 units/i;

// [Doruk-Aksoy] A room at the origin and one past what 16.16 holds, joined by nothing.
export function buildFarMap() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, ROOM, () => ({ side: WALL }));
  m.room(FAR_X, 0, FAR_X + 512, 512, ROOM, () => ({ side: WALL }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return m;
}

// [Doruk-Aksoy] One corridor of rows of square cells, each row joined to the next by a connector at alternating ends, so a walk from any cell reaches every other one cell at a time; zoneBoundaries cuts the sound zones at each row's end, leaving only the map-section walk deep.
export function buildSnakeMap({ cells, rows, size, gap } = SNAKE, { zoneBoundaries = false } = {}) {
  const m = new UdmfMap();
  const pitch = size + gap;
  const cell = [];
  for (let r = 0; r < rows; r++) {
    cell.push([]);
    for (let k = 0; k < cells; k++) cell[r].push(m.sector(ROOM));
  }
  const connectorAt = (r) => (r % 2 === 0 ? cells - 1 : 0);
  const connector = [];
  for (let r = 0; r + 1 < rows; r++) connector.push(m.sector(ROOM));
  for (let r = 0; r < rows; r++) {
    for (let k = 0; k < cells; k++) {
      const s = cell[r][k], x0 = k * size, y0 = r * pitch, x1 = x0 + size, y1 = y0 + size;
      if (k === 0) m.wall(x0, y0, x0, y1, s, WALL);
      else m.opening(x0, y0, x0, y1, s, cell[r][k - 1]);
      if (k === cells - 1) m.wall(x1, y1, x1, y0, s, WALL);
      if (r > 0 && connectorAt(r - 1) === k) m.opening(x1, y0, x0, y0, s, connector[r - 1]);
      else m.wall(x1, y0, x0, y0, s, WALL);
      if (r + 1 < rows && connectorAt(r) === k) m.opening(x0, y1, x1, y1, s, connector[r], {}, {}, zoneBoundaries ? { zoneboundary: true } : {});
      else m.wall(x0, y1, x1, y1, s, WALL);
    }
  }
  for (let r = 0; r + 1 < rows; r++) {
    const x0 = connectorAt(r) * size, y0 = r * pitch + size, x1 = x0 + size, y1 = (r + 1) * pitch;
    m.wall(x0, y0, x0, y1, connector[r], WALL);
    m.wall(x1, y1, x1, y0, connector[r], WALL);
  }
  m.thing({ x: size / 2, y: size / 2, angle: 90, type: 1 });
  return m;
}

export function buildBigMapsWad() {
  const small = new UdmfMap();
  small.room(0, 0, 512, 512, ROOM, () => ({ side: WALL }));
  small.thing({ x: 256, y: 64, angle: 90, type: 1 });
  return wad([
    ...mapLumps("MAP01", small),
    ...mapLumps("MAP02", buildFarMap()),
    ...mapLumps("MAP03", buildSnakeMap()),
    ...mapLumps("MAP04", buildSnakeMap(SNAKE, { zoneBoundaries: true })),
  ]);
}

// [Doruk-Aksoy] What is wrong after `map MAP02`: it must be refused with the error naming the vertex, and the game must not be in it.
export function judgeRefusal(out, { map, inlevel }) {
  const faults = [];
  if (!REFUSAL.test(out)) faults.push(`no error named the vertex at x ${FAR_X} (${String(out).trim().slice(0, 120)})`);
  if (inlevel && map === "MAP02") faults.push(`MAP02 loaded with its far room wrapped round`);
  return faults;
}

export const SIDES = [{ name: "vk" }];

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 5);
  if (label.startsWith("MAP01")) {
    const out = await cap.exec(c, "map MAP02", { quietMs: 1500, maxMs: 20000 });
    const faults = judgeRefusal(out, await c.rpc("sim.tic"));
    return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: MAP02 refused, its vertex at x ${FAR_X} named`, failed: faults.length ? 1 : 0 };
  }
  const { map, inlevel } = await c.rpc("sim.tic");
  const want = label.split(" ")[0];
  const ok = inlevel && map === want;
  return { line: ok ? `PASS ${label}: ${SNAKE.cells * SNAKE.rows} connected sectors loaded` : `FAIL ${label}: in ${map} (inlevel ${inlevel}), not ${want}`, failed: ok ? 0 : 1 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "bigmaps", wad: buildBigMapsWad(), maps: ["MAP01", "MAP03", "MAP04"], sides: SIDES, judgeLaunch }), compareEachLaunch);
