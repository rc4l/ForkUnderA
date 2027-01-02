// [Doruk-Aksoy] Linked portals on polyobjects, UZDoom against ours: exit 0 when things rolled into one that slid come out as far along as it slid, tic by tic as UZDoom's do, one told to turn stays as it was, and a save keeps the links.
//
// usage:  node scenarios/linkedpoly.mjs [port]
import fs from "node:fs";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { AcsScript, ACSF, acsScripts, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { compareLanes, emitLaneRows, FIX, readLanes } from "../src/lanelog.mjs";
import { ENGINE_THING, SPECIAL } from "../src/doomnums.mjs";
import { compareEachLaunch, runScenarioIfMain } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { judgeReload, linkedGate, linkLine, readLinks, uzdoomLog } from "./linkedplay.mjs";

export const FAR_X = 4096, LANE_STEP = 1024, ROOM = 768, TICS = 40, START_DELAY = 5, MOVE_TICS = 10, SLIDE = 128;
const ROLLER = 20001, AREA = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, SIDE = { texturemiddle: "STARTAN2" };
// [Doruk-Aksoy] Where a polyobject's west face stands once spawned, its south end and its length.
const FACE = { x: 480, y: 156, length: 256 }, ROLL_Y = 348, DOOR_Y = [256, 512], NORTH = 64, FAST = 255;

// [Doruk-Aksoy] Each lane's polyobject is a solid box or an open one, and slides north or is told to turn.
export const LANES = [
  { name: "still", through: true, slid: 0 },
  { name: "slid", move: "slide", through: true, slid: SLIDE },
  { name: "slidopen", open: true, move: "slide", through: true, slid: SLIDE },
  { name: "turned", move: "turn", through: true, slid: 0 },
];
export const DECORATE = `actor FuaRoller ${ROLLER}\n{\n\tRadius 16\n\tHeight 32\n\t+SOLID\n\t+NOGRAVITY\n\t+NOFRICTION\n\tStates\n\t{\n\tSpawn:\n\t\tPLAY A -1\n\t\tStop\n\t}\n}\n`;
const laneY = (i) => i * LANE_STEP, tidOf = (i) => 100 + i;
// [Doruk-Aksoy] Where a roller comes out: as far from the far door's north end as it went in from the face's.
export const outY = (i) => laneY(i) + ROLL_Y + DOOR_Y[1] - (FACE.y + FACE.length + LANES[i].slid);

function addLane(m, i) {
  const y = laneY(i), ids = [1000 + 2 * i, 1001 + 2 * i], lane = LANES[i], poly = i + 1;
  const near = m.sector(AREA), away = m.sector(AREA);
  for (const e of [[ROOM, y, 0, y], [0, y, 0, y + ROOM], [0, y + ROOM, ROOM, y + ROOM], [ROOM, y + ROOM, ROOM, y]]) m.wall(...e, near, SIDE);
  // [Doruk-Aksoy] The polyobject is drawn in a room of its own that is the near room's sector, or its lines would belong to a group of their own.
  const tx = 2048, face = [tx + 128, y + FACE.y], e = [face[0] + 32, face[1] + FACE.length];
  for (const w of [[tx + 512, y, tx, y], [tx, y, tx, y + ROOM], [tx, y + ROOM, tx + 512, y + ROOM], [tx + 512, y + ROOM, tx + 512, y]]) m.wall(...w, near, SIDE);
  const edges = [[face[0], face[1], e[0], face[1], { special: SPECIAL.Polyobj_StartLine, arg0: poly }], [e[0], face[1], e[0], e[1], {}], [e[0], e[1], face[0], e[1], {}], [face[0], e[1], face[0], face[1], linkLine(ids[0], ids[1])]];
  for (const [x1, y1, x2, y2, line] of edges) {
    if (lane.open) m.opening(x1, y1, x2, y2, near, near, SIDE, SIDE, line);
    else m.wall(x1, y1, x2, y2, near, SIDE, line);
  }
  m.thing({ x: face[0], y: face[1], angle: poly, type: ENGINE_THING.PolyAnchor });
  m.thing({ x: FACE.x, y: y + FACE.y, angle: poly, type: ENGINE_THING.PolySpawn });
  for (const w of [[FAR_X + ROOM, y, FAR_X, y], [FAR_X, y, FAR_X, y + DOOR_Y[0]], [FAR_X, y + DOOR_Y[1], FAR_X, y + ROOM], [FAR_X, y + ROOM, FAR_X + ROOM, y + ROOM], [FAR_X + ROOM, y + ROOM, FAR_X + ROOM, y]]) m.wall(...w, away, SIDE);
  linkedGate(m, FAR_X, y + DOOR_Y[0], y + DOOR_Y[1], away, SIDE, linkLine(ids[1], ids[0]), AREA);
  m.thing({ x: 256, y: y + ROLL_Y, height: 40, angle: 0, type: ROLLER, id: tidOf(i) });
}

export function buildScript() {
  const s = new AcsScript();
  s.emit(PCD.DELAYDIRECT, START_DELAY);
  LANES.forEach((lane, i) => {
    if (lane.move === "slide") s.emit(...callSpecial(SPECIAL.Polyobj_Move, [i + 1, FAST, NORTH, SLIDE]));
    if (lane.move === "turn") s.emit(...callSpecial(SPECIAL.Polyobj_RotateLeft, [i + 1, 64, 32]));
  });
  s.emit(PCD.DELAYDIRECT, MOVE_TICS);
  LANES.forEach((_, i) => s.emit(...callFunc(ACSF.SetActorVelocity, [tidOf(i), 12 * FIX, 0, 0, 0, 0]), PCD.DROP));
  emitLaneRows(s, { tids: LANES.map((_, i) => tidOf(i)), tics: TICS });
  s.emit(PCD.TERMINATE);
  return s.words();
}

export function buildLinkedPolyWad() {
  const m = new UdmfMap();
  LANES.forEach((_, i) => addLane(m, i));
  m.thing({ x: 64, y: 64, angle: 0, type: 1 });
  return wad([{ name: "DECORATE", data: DECORATE }, ...mapLumps("MAP01", m, { behavior: acsScripts([{ code: buildScript(), type: SCRIPT.OPEN, number: 1 }], ["linkedpoly ", " "]) })]);
}

export const readLog = (log) => readLanes(log, "linkedpoly", LANES.length);
export function judgeOurs(lanes) {
  return LANES.flatMap((lane, i) => {
    const rows = lanes[i].filter(Boolean), last = rows.at(-1);
    if (rows.length !== TICS) return [`${lane.name}: ${rows.length} of ${TICS} tics logged`];
    if (last.x < FAR_X) return [`${lane.name}: never came out`];
    return Math.abs(last.y - outY(i)) > 0.05 ? [`${lane.name}: came out at y ${last.y.toFixed(1)}, not ${outY(i)}`] : [];
  });
}

const ALL_TICS = START_DELAY + MOVE_TICS + TICS + 20;
export async function judgeLaunch(c, inst, label, files = {}, { theirs = () => readLog(uzdoomLog("linkedpoly", buildLinkedPolyWad(), ALL_TICS)), read = (f) => fs.readFileSync(f, "latin1"), waitTics = cap.waitTics, ...deps } = {}) {
  await waitTics(c, ALL_TICS);
  const ours = readLog(read(inst.log)), before = await readLinks(c), faults = [...judgeOurs(ours), ...compareLanes(LANES, ours, theirs(), TICS)];
  if (before.length !== 2 * LANES.length) faults.push(`${before.length} links between groups, not ${2 * LANES.length}`);
  faults.push(...await judgeReload(c, before, { waitTics, ...deps }));
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.join("; ") || `${LANES.length} things went through polyobjects' linked portals as UZDoom's do`}`, failed: faults.length ? 1 : 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "linkedpoly", wad: buildLinkedPolyWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
