// [Doruk-Aksoy] Platforms with no side textures sinking through the room's floor and rising out of it without end, so their walls start and stop needing GL's missing-texture fill as they move: exit 0 when frames paused with them below the floor and above it, after several trips, match the same frames after fua_mesh_rebuild works every fill out again.
//
// usage:  node scenarios/movingfills.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD, AcsScript } from "../src/acs.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";
import { meanOf, pausedFrames, PICTURE_TOLERANCE } from "./manymovers.mjs";

const ROOM = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const PLATFORM_TAG = 5, GRID = 4, START_SCRIPT = 2;
// [Doruk-Aksoy] The platforms' floor as the map starts, how far they sink, and the tics each way takes with its rest.
export const TOP = 32, TRAVEL = 64, TRIP_TICS = TRAVEL + 16;
// [Doruk-Aksoy] The first platform's sector, after the room's.
export const PLATFORM_SECTOR = 1;
// [Doruk-Aksoy] Standing on a ledge, so the pits the fill covers and the platforms' tops are in view.
export const VANTAGE = { x: 272, y: 576, z: 128, angle: 0, pitch: 20 };

// [Doruk-Aksoy] A room with GRID x GRID platforms whose walls have no texture on either side, which closed script 2 sets sinking and rising through the room's floor, and a ledge west of them for the player.
export function buildMovingFillsWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1152, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < GRID; i++)
    for (let j = 0; j < GRID; j++) {
      const x = 448 + i * 256, y = 128 + j * 256;
      m.block(x, y, x + 128, y + 128, { ...ROOM, heightfloor: TOP, texturefloor: "FLAT14", id: PLATFORM_TAG }, room, () => ({}), () => ({}));
    }
  m.block(32, 448, 288, 704, { ...ROOM, heightfloor: VANTAGE.z }, room, () => ({ texturebottom: "STARTAN2" }));
  m.thing({ x: VANTAGE.x, y: VANTAGE.y, angle: 0, type: 1 });
  const loop = new AcsScript().label("sink")
    .emit(...callSpecial(SPECIAL.Floor_LowerByValue, [PLATFORM_TAG, 8, TRAVEL]), PCD.DELAYDIRECT, TRIP_TICS)
    .emit(...callSpecial(SPECIAL.Floor_RaiseByValue, [PLATFORM_TAG, 8, TRAVEL]), PCD.DELAYDIRECT, TRIP_TICS)
    .jump(PCD.GOTO, "sink");
  return wad(mapLumps("MAP01", m, { behavior: acs0(loop.words(), [], { open: false, number: START_SCRIPT }) }));
}

const between = (s, lo, hi) => Number.isFinite(s?.floor) && s.floor >= lo && s.floor <= hi;
// [Doruk-Aksoy] Below the floor the room's floor covers each pit, above it nothing does, and below again shows a wall that stopped needing the fill needing it once more.
export const PAUSES = [
  { key: "below", name: "below the floor", holds: (s) => between(s, -28, -8) },
  { key: "above", name: "above the floor", holds: (s) => between(s, 8, 28) },
  { key: "again", name: "below the floor again", holds: (s) => between(s, -28, -8) },
];

// [Doruk-Aksoy] The verdict: the fills worked out again as walls crossed the floor and not on every frame, and each paused frame as a full rebuild draws it.
export function judgeMovingFills(label, { kept, changed, pauses }) {
  if (!(kept > 0)) return { line: `FAIL ${label}: the fills were worked out again on every frame the platforms moved`, failed: 1 };
  if (!(changed > 0)) return { line: `FAIL ${label}: no subsector's fill changed as the platforms crossed the floor`, failed: 1 };
  for (const p of pauses) {
    if (!p.held) return { line: `FAIL ${label}: no frame paused ${p.name} (floor ${p.state?.floor})`, failed: 1 };
    if (p.diff === null) return { line: `FAIL ${label}: no capture of the frame paused ${p.name}`, failed: 1 };
    if (!(p.diff <= PICTURE_TOLERANCE)) return { line: `FAIL ${label}: the frame paused ${p.name} (floor ${p.state.floor}) differs from the rebuilt one by ${p.diff.toFixed(1)} in a block`, failed: 1 };
  }
  return { line: `PASS ${label}: ${changed.toFixed(2)} subsectors a frame refilled, the frames paused ${pauses.map((p) => `${p.name} (floor ${p.state.floor}, ${p.diff.toFixed(1)})`).join(", ")} as rebuilt`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("player.setpos", VANTAGE);
  await cap.exec(c, "vid_maxfps 60");
  await cap.exec(c, `puke ${START_SCRIPT}`);
  // [Doruk-Aksoy] Two whole trips, so every wall has started and stopped needing its fill before a frame is judged.
  await cap.waitTics(c, 4 * TRIP_TICS);
  const rows = [];
  for (const name of ["mesh/fills_kept", "mesh/fill_subs_changed"]) rows.push(...parseConsoleJson(await cap.exec(c, `fua_stats json ${name}`, cap.SLOW_COMMAND)));
  const outDir = tempDir("movingfills-");
  await cap.exec(c, "cl_capfps 1");
  const pauses = [];
  for (const pause of PAUSES) pauses.push(await pausedFrames(c, pause, PLATFORM_SECTOR, outDir));
  await cap.exec(c, "cl_capfps 0");
  return judgeMovingFills(label, { kept: meanOf(rows, "mesh/fills_kept"), changed: meanOf(rows, "mesh/fill_subs_changed"), pauses });
}

runScenarioIfMain(import.meta.url, () => ({ name: "movingfills", wad: buildMovingFillsWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
