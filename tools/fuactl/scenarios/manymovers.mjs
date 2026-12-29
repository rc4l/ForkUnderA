// [Doruk-Aksoy] A grid of 64 platforms rising and falling without end: exit 0 when their floors and walls are lifted by the level's vertex shader rather than baked again each frame, as ZDCMP2's boss arena re-baked every moving floor and wall each frame, and frames paused mid-move and with the ceilings back where they were baked, lifted and then settled, match the same frames after fua_mesh_rebuild bakes everything where it stands.
//
// usage:  node scenarios/manymovers.mjs [port]
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, callSpecial, PCD, AcsScript } from "../src/acs.mjs";
import { parseConsoleJson } from "../src/telemetry.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const PLATFORM_TAG = 5, GRID = 8, START_SCRIPT = 2;
// [Doruk-Aksoy] Floors baked again a frame that still pass: a stray re-bake of a subsector first walked is a fraction of one.
export const REBUILT_CEILING = 0.05;
// [Doruk-Aksoy] Walls baked again for each one lifted that still pass: a lower is baked again as it reaches the room's floor and as it leaves it, a few frames of each trip.
export const WALL_REBUILT_SHARE = 0.1;
// [Doruk-Aksoy] The largest 16-pixel block's mean difference between the lifted and the re-baked frame, which a floor or wall off by a unit passes and one off by its travel does not.
export const PICTURE_TOLERANCE = 3;
// [Doruk-Aksoy] The picture below the console's lines and above the status bar.
export const PICTURE_BOX = [0, 0.1, 1, 0.88];
// [Doruk-Aksoy] The first platform's sector, after the room's, and the floors between which it is well away from the height it was baked at.
export const PLATFORM_SECTOR = 1, MID_TRAVEL = [16, 48];
// [Doruk-Aksoy] Standing on a low ledge, its eye under the uppers, so the platforms' red lowers, the uppers and the gaps between are in view.
export const VANTAGE = { x: 272, y: 576, z: 32, angle: 0, pitch: 6 };
// [Doruk-Aksoy] How long the paused frame waits for its lifted walls to settle, past the engine's quarter second.
export const SETTLE_MS = 800;
// [Doruk-Aksoy] The platforms' ceilings, which start moving once the floors have (CEILING_START tics on) and go between these by CEILING_TRAVEL, resting as long at each end, so the uppers take their lift entries in a bake that moved none of their vertices and the ceilings come back to the height they were baked at.
export const CEILING = 128, CEILING_TRAVEL = 32, CEILING_START = 70;

// [Doruk-Aksoy] A room with GRID x GRID platforms 64 high under red uppers, each one tagged PLATFORM_TAG, which closed script 2 sets rising and falling to the room's floor and back and, a little later, their ceilings lowering and rising without end, every other column's lowers pegged, and a ledge west of them for the player.
export function buildManyMoversWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1536, 1152, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < GRID; i++)
    for (let j = 0; j < GRID; j++) {
      const x = 448 + i * 128, y = 64 + j * 128;
      m.block(x, y, x + 96, y + 96, { ...ROOM, heightfloor: 64, heightceiling: CEILING, texturefloor: "FLAT14", id: PLATFORM_TAG }, room,
        () => ({ texturebottom: "REDWALL", texturetop: "REDWALL" }), () => ({}), () => (i % 2 ? { dontpegbottom: true } : {}));
    }
  m.block(32, 448, 288, 704, { ...ROOM, heightfloor: VANTAGE.z }, room, () => ({ texturebottom: "STARTAN2" }));
  m.thing({ x: VANTAGE.x, y: VANTAGE.y, angle: 0, type: 1 });
  const start = new AcsScript().emit(...callSpecial(SPECIAL.Plat_PerpetualRaise, [PLATFORM_TAG, 8, 4]), PCD.DELAYDIRECT, CEILING_START).label("ceilings")
    .emit(...callSpecial(SPECIAL.Ceiling_LowerByValue, [PLATFORM_TAG, 8, CEILING_TRAVEL]), PCD.DELAYDIRECT, 2 * CEILING_TRAVEL)
    .emit(...callSpecial(SPECIAL.Ceiling_RaiseByValue, [PLATFORM_TAG, 8, CEILING_TRAVEL]), PCD.DELAYDIRECT, 2 * CEILING_TRAVEL).jump(PCD.GOTO, "ceilings");
  return wad(mapLumps("MAP01", m, { behavior: acs0(start.words(), [], { open: false, number: START_SCRIPT }) }));
}

// [Doruk-Aksoy] Whether a platform's floor is mid-travel, so a lifted frame shows floors away from where they were baked.
export function midTravel(floor) {
  return Number.isFinite(floor) && floor >= MID_TRAVEL[0] && floor <= MID_TRAVEL[1];
}

// [Doruk-Aksoy] The frames held still, in order: the ceilings back at the height the map baked them at after a trip, which a flat whose entry kept its last lift missed, then the floors mid-travel under moving ceilings.
export const PAUSES = [
  { key: "home", name: "with the ceilings home", holds: (s) => s?.ceiling === CEILING },
  { key: "midtravel", name: "mid-travel", holds: (s) => midTravel(s?.floor) && s.ceiling > CEILING - CEILING_TRAVEL && s.ceiling < CEILING },
];

// [Doruk-Aksoy] One counter's mean per frame from fua_stats json, 0 for one never counted.
export function meanOf(rows, name) {
  const row = rows.find((r) => r.name === name);
  return row ? Number(row.mean) : 0;
}

// [Doruk-Aksoy] What is wrong with the first paused frame that is, null when each, lifted and then settled, is as a full re-bake draws it.
export function pausesFault(pauses) {
  for (const p of pauses) {
    const at = `floor ${p.state?.floor}, ceiling ${p.state?.ceiling}`;
    if (!p.held) return `no frame paused ${p.name} (${at})`;
    if (p.diff === null || p.settledDiff === null) return `no capture of the frame paused ${p.name}`;
    if (!(p.diff <= PICTURE_TOLERANCE)) return `the lifted frame paused ${p.name} (${at}) differs from the re-baked one by ${p.diff.toFixed(1)} in a block`;
    if (!(p.settledDiff <= PICTURE_TOLERANCE)) return `the settled frame paused ${p.name} (${at}) differs from the re-baked one by ${p.settledDiff.toFixed(1)} in a block`;
  }
  return null;
}

// [Doruk-Aksoy] The paused frames that passed, as a verdict lists them.
export function pausesLine(pauses) {
  return pauses.map((p) => `${p.name} (floor ${p.state.floor}, ceiling ${p.state.ceiling}) as re-baked lifted (${p.diff.toFixed(1)}) and settled (${p.settledDiff.toFixed(1)})`).join(", ");
}

// [Doruk-Aksoy] The verdict: floors and walls lifted every frame while they moved, next to none baked again, and each paused frame, lifted and then settled, as a full re-bake draws it; walls false leaves the walls uncounted, for walls along a slope, which still bake again.
export function judgeManyMovers(label, { lifted, rebuilt, wallsLifted, wallsRebuilt, pauses, walls = true, rebuiltCeiling = REBUILT_CEILING }) {
  if (!(lifted >= 1)) return { line: `FAIL ${label}: ${lifted} floors a frame lifted while the platforms moved`, failed: 1 };
  if (!(rebuilt <= rebuiltCeiling)) return { line: `FAIL ${label}: ${rebuilt.toFixed(2)} floors a frame baked again while ${lifted.toFixed(1)} were lifted`, failed: 1 };
  if (walls && !(wallsLifted >= 1)) return { line: `FAIL ${label}: ${wallsLifted} walls a frame lifted while the platforms moved`, failed: 1 };
  if (walls && !(wallsRebuilt <= WALL_REBUILT_SHARE * wallsLifted)) return { line: `FAIL ${label}: ${wallsRebuilt.toFixed(1)} walls a frame baked again while ${wallsLifted.toFixed(1)} were lifted`, failed: 1 };
  const fault = pausesFault(pauses);
  if (fault) return { line: `FAIL ${label}: ${fault}`, failed: 1 };
  return { line: `PASS ${label}: ${lifted.toFixed(1)} floors and ${wallsLifted.toFixed(1)} walls lifted a frame, ${rebuilt.toFixed(2)} and ${wallsRebuilt.toFixed(1)} baked again, the frames paused ${pausesLine(pauses)}`, failed: 0 };
}

// [Doruk-Aksoy] Paused a few tics on, again and again, until pause holds for sector's state, then the frame lifted, settled and baked again where it stands, each against the last; pause.before runs first and pause.once when it holds.
export async function pausedFrames(c, pause, sector, outDir) {
  // [Doruk-Aksoy] Lifted walls kept lifted while paused, so the first picture is the lift's and not the settle's.
  await cap.exec(c, "fua_mesh_settle 0");
  if (pause.before) await pause.before(c);
  let state = null, held = false;
  for (let tries = 0; tries < 80; tries++) {
    await c.rpc("sim.pause", {}).catch(() => {});
    state = (await c.rpc("world.sectorstate", { first: sector, count: 1 }).catch(() => null))?.sectors?.[0] ?? null;
    held = pause.holds(state);
    if (held) break;
    await c.rpc("sim.resume", {}).catch(() => {});
    await cap.waitTics(c, 3);
  }
  if (pause.once) await pause.once(c);
  const shot = async (name) => captureVulkan(c, path.join(outDir, `${name}.png`));
  await cap.sleep(300);
  const liftedShot = await shot(`${pause.key}-lifted`);
  await cap.exec(c, "fua_mesh_settle 1");
  await cap.sleep(SETTLE_MS);
  const settledShot = await shot(`${pause.key}-settled`);
  await cap.exec(c, "fua_mesh_rebuild", cap.SLOW_COMMAND);
  await cap.sleep(300);
  const rebakedShot = await shot(`${pause.key}-rebaked`);
  await c.rpc("sim.resume", {}).catch(() => {});
  const rebaked = rebakedShot ? decodePNG(rebakedShot) : null;
  const diff = liftedShot && rebaked ? boxDiffMax(decodePNG(liftedShot), rebaked, PICTURE_BOX) : null;
  const settledDiff = settledShot && rebaked ? boxDiffMax(decodePNG(settledShot), rebaked, PICTURE_BOX) : null;
  return { name: pause.name, state, held, diff, settledDiff, shot: liftedShot };
}

// [Doruk-Aksoy] A movers map's run from vantage: its counters over 240 frames of moving sectors, then each of pauses held on sector's state and pictured, prefix naming the capture folder and walls whether the walls are judged.
export async function judgeMovers(c, label, { vantage, sector, pauses: list, prefix, walls = true, rebuiltCeiling = REBUILT_CEILING }) {
  await c.rpc("player.setpos", vantage);
  await cap.exec(c, "vid_maxfps 60");
  await cap.exec(c, `puke ${START_SCRIPT}`);
  // [Doruk-Aksoy] Long enough for the stats window's 240 frames to be frames of moving sectors.
  await cap.sleep(5000);
  const rows = [];
  for (const name of ["mesh/flats_lifted", "mesh/flats_rebuilt", "mesh/walls_lifted", "mesh/walls_rebuilt"])
    rows.push(...parseConsoleJson(await cap.exec(c, `fua_stats json ${name}`, cap.SLOW_COMMAND)));
  const outDir = tempDir(prefix);
  // [Doruk-Aksoy] Whole tics from here on, so the last frame before the ceilings got home left their entries a whole step off and not by however far it interpolated.
  await cap.exec(c, "cl_capfps 1");
  await cap.waitTics(c, 2 * CEILING_TRAVEL);
  const pauses = [];
  for (const pause of list) pauses.push(await pausedFrames(c, pause, sector, outDir));
  await cap.exec(c, "cl_capfps 0");
  return judgeManyMovers(label, { lifted: meanOf(rows, "mesh/flats_lifted"), rebuilt: meanOf(rows, "mesh/flats_rebuilt"),
    wallsLifted: meanOf(rows, "mesh/walls_lifted"), wallsRebuilt: meanOf(rows, "mesh/walls_rebuilt"), pauses, walls, rebuiltCeiling });
}

export async function judgeLaunch(c, inst, label) {
  return judgeMovers(c, label, { vantage: VANTAGE, sector: PLATFORM_SECTOR, pauses: PAUSES, prefix: "manymovers-" });
}

runScenarioIfMain(import.meta.url, () => ({ name: "manymovers", wad: buildManyMoversWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
