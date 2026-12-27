// [Doruk-Aksoy] Monsters sent up slopes and shoved back down them as shots do (features/slope-walk): exit 0 when none is ever below its floor and none is left hanging over the slope, unable to step (ZDCMP2's caverns).
//
// usage:  node scenarios/slopewalk.mjs [port] [--uzdoom]   (--uzdoom prints what UZDoom's own monsters do; it leaves some hanging too)
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { SPECIAL, THING, ENGINE_THING } from "../src/doomnums.mjs";
import { compareEachLaunch, isMain, runScenarioIfMain } from "../src/template.mjs";
import { runUzdoom } from "../src/uzdoom.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const FOOT = 256, TOP = 512, END = 900, WIDTH = 160, PITCH = 192;
const SECTOR = { heightceiling: 1024, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" }, STEP = { texturetop: "STARTAN2", texturebottom: "STARTAN2" };

// [Doruk-Aksoy] A lane each: mostly demons, whose steps are two tics apart and so all fall on the tics a drift has them off the floor.
export const LANES = Array.from({ length: 24 }, (_, i) => ({ rise: [192, 160, 120, 64][i % 4],
  type: i < 16 ? THING.Demon : i < 20 ? THING.Revenant : THING.DoomImp, aligned: i % 8 >= 6 }));

const MONSTER_TID = 100, TARGET_TID = 200;
const SHOVES = { from: 60, every: 40, until: 420, force: 5, west: 128 };
export const TICS = 560;

// [Doruk-Aksoy] A lane running east: a level foot, the slope, a level top with the monster's target at its end; the slope one sector aligned to the top, or two triangles by vertex heights, as terrain is built.
function lane(m, i, { rise, type, aligned }) {
  const y0 = i * PITCH, y1 = y0 + WIDTH, sector = (heightfloor) => m.sector({ ...SECTOR, heightfloor });
  const foot = sector(0), top = sector(rise);
  const north = sector(0), south = aligned ? north : sector(0);
  m.wall(0, y0, 0, y1, foot, WALL);
  m.wall(0, y1, FOOT, y1, foot, WALL);
  m.wall(FOOT, y0, 0, y0, foot, WALL);
  m.wall(FOOT, y1, TOP, y1, north, WALL);
  m.wall(TOP, y0, FOOT, y0, south, WALL);
  m.wall(TOP, y1, END, y1, top, WALL);
  m.wall(END, y1, END, y0, top, WALL);
  m.wall(END, y0, TOP, y0, top, WALL);
  m.opening(FOOT, y1, FOOT, y0, foot, south, STEP, STEP);
  m.opening(TOP, y1, TOP, y0, north, top, STEP, STEP, aligned ? { special: SPECIAL.Plane_Align, arg0: 1 } : {});
  if (!aligned) {
    m.opening(FOOT, y1, TOP, y0, south, north, STEP, STEP);
    for (const [x, y, height] of [[FOOT, y0, 0], [FOOT, y1, 0], [TOP, y0, rise], [TOP, y1, rise]]) m.thing({ x, y, height, type: ENGINE_THING.VertexFloorZ });
  }
  m.thing({ x: 128, y: y0 + WIDTH / 2, angle: 0, type, id: MONSTER_TID + i, ambush: true });
  m.thing({ x: END - 50, y: y0 + WIDTH / 2, angle: 180, type: THING.HateTarget, id: TARGET_TID + i });
}

export function buildMap() {
  const m = new UdmfMap();
  LANES.forEach((l, i) => lane(m, i, l));
  // [Doruk-Aksoy] The player shut away, so the monsters only ever go for their own targets.
  m.room(-1000, 0, -700, 300, { ...SECTOR, heightfloor: 0 }, () => ({ side: WALL }));
  m.thing({ x: -850, y: 150, angle: 0, type: 1 });
  return m;
}

// [Doruk-Aksoy] Script 1: sets each monster on its target, shoves all of them down-slope every SHOVES.every tics and logs each one's x, y and height over its floor each tic.
export function buildScript() {
  const T = 0, I = 1, v = (n) => [PCD.PUSHSCRIPTVAR, n], tid = [...v(I), PCD.PUSHNUMBER, MONSTER_TID, PCD.ADD];
  const print = (words) => [PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, ...words, PCD.PRINTNUMBER];
  const s = new AcsScript().emit(PCD.DELAYDIRECT, 20);
  LANES.forEach((_, i) => s.emit(...callSpecial(SPECIAL.Thing_Hate, [MONSTER_TID + i, TARGET_TID + i, 0])));
  s.emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, T).label("tic");
  for (let t = SHOVES.from; t <= SHOVES.until; t += SHOVES.every) s.emit(...v(T), PCD.PUSHNUMBER, t, PCD.EQ).jump(PCD.IFGOTO, "shove");
  s.jump(PCD.GOTO, "log").label("shove");
  LANES.forEach((_, i) => s.emit(...callSpecial(SPECIAL.ThrustThing, [SHOVES.west, SHOVES.force, 0, MONSTER_TID + i])));
  s.label("log").emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, I).label("one")
    .emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, ...v(T), PCD.PRINTNUMBER, ...print(v(I)), ...print([...tid, PCD.GETACTORX]), ...print([...tid, PCD.GETACTORY]),
      ...print([...tid, PCD.GETACTORZ, ...tid, PCD.GETACTORFLOORZ, PCD.SUBTRACT]), PCD.ENDLOG)
    .emit(PCD.INCSCRIPTVAR, I, ...v(I), PCD.PUSHNUMBER, LANES.length, PCD.LT).jump(PCD.IFGOTO, "one")
    .emit(PCD.DELAYDIRECT, 1, PCD.INCSCRIPTVAR, T, ...v(T), PCD.PUSHNUMBER, TICS, PCD.LT).jump(PCD.IFGOTO, "tic").emit(PCD.TERMINATE);
  return s.words();
}

export function buildSlopeWalkWad() {
  return wad(mapLumps("MAP01", buildMap(), { behavior: acsScripts([{ code: buildScript(), number: 1 }], ["slopewalk ", " "]) }));
}

// [Doruk-Aksoy] Script 1's rows by lane, map units: { t, x, y, gap }.
export function parseRows(log) {
  const lanes = LANES.map(() => []);
  for (const m of String(log).matchAll(/slopewalk (\d+) (\d+) (-?\d+) (-?\d+) (-?\d+)/g)) lanes[+m[2]]?.push({ t: +m[1], x: m[3] / 65536, y: m[4] / 65536, gap: m[5] / 65536 });
  return lanes;
}

// [Doruk-Aksoy] Longer than any pause of UZDoom's own walkers with their feet on the slope (32), where only one off its floor again and again counts.
export const HANG_TICS = 40;

// [Doruk-Aksoy] The longest time a lane's monster stood on its slope moving less than a unit and a half a tic while off its floor a third of it, as { tics, until }.
export function longestHang(rows) {
  let best = { tics: 0, until: 0 }, run = 0, off = 0;
  for (let k = 1; k < rows.length; k++) {
    const a = rows[k - 1], b = rows[k];
    const still = Math.max(Math.abs(b.x - a.x), Math.abs(b.y - a.y)) < 1.5 && b.x > FOOT - 16 && b.x < TOP;
    run = still ? run + 1 : 0;
    off = still ? off + (b.gap > 0) : 0;
    if (off * 3 >= run && run > best.tics) best = { tics: run, until: b.t };
  }
  return best;
}

export function judge(label, lanes) {
  const faults = [];
  const sunk = lanes.map((rows, i) => [i, rows.filter((r) => r.gap < 0).length]).filter(([, n]) => n);
  if (sunk.length) faults.push(`${sunk.length} monsters stood below their floor, lane ${sunk[0][0]}'s for ${sunk[0][1]} tics`);
  lanes.forEach((rows, i) => {
    if (rows.length < TICS) faults.push(`lane ${i} logged ${rows.length} of ${TICS} tics`);
    else if (Math.max(...rows.map((r) => r.x)) < FOOT) faults.push(`lane ${i}'s monster never reached its slope`);
    const h = longestHang(rows);
    if (h.tics >= HANG_TICS) faults.push(`lane ${i}'s monster hung over its slope for ${h.tics} tics, to tic ${h.until}`);
  });
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: ${lanes.length} shoved monsters kept their feet on their slopes and went on climbing`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, TICS + 60);
  return judge(label, parseRows(fs.readFileSync(inst.log, "latin1")));
}

if (process.argv.includes("--uzdoom") && isMain(import.meta.url)) {
  const dir = tempDir("slopewalk-uz-"), file = path.join(dir, "slopewalk.wad");
  fs.writeFileSync(file, buildSlopeWalkWad());
  console.log(judge("uzdoom", parseRows(runUzdoom({ pk3: file, map: "MAP01", chain: `wait ${TICS + 80};quit`, dir: path.join(dir, "run"), backend: "gl" }))).line);
} else {
  runScenarioIfMain(import.meta.url, () => ({ name: "slopewalk", wad: buildSlopeWalkWad(), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { sv_nomonsters: 0 } }], judgeLaunch }), compareEachLaunch);
}
