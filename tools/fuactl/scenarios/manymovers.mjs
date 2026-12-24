// [Doruk-Aksoy] A grid of 64 platforms rising and falling without end: exit 0 when their floors and walls are lifted by the level's vertex shader rather than baked again each frame, as ZDCMP2's boss arena re-baked every moving floor and wall each frame, and a paused frame mid-move, lifted and then settled, matches the same frame after fua_mesh_rebuild bakes everything where it stands.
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
// [Doruk-Aksoy] The platforms' ceilings, which start moving once the floors have (CEILING_START tics on) and go between these by CEILING_TRAVEL, so the uppers take their lift entries in a bake that moved none of their vertices.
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
    .emit(...callSpecial(SPECIAL.Ceiling_LowerByValue, [PLATFORM_TAG, 8, CEILING_TRAVEL]), PCD.DELAYDIRECT, CEILING_TRAVEL)
    .emit(...callSpecial(SPECIAL.Ceiling_RaiseByValue, [PLATFORM_TAG, 8, CEILING_TRAVEL]), PCD.DELAYDIRECT, CEILING_TRAVEL).jump(PCD.GOTO, "ceilings");
  return wad(mapLumps("MAP01", m, { behavior: acs0(start.words(), [], { open: false, number: START_SCRIPT }) }));
}

// [Doruk-Aksoy] Whether a platform's floor is mid-travel, so a lifted frame shows floors away from where they were baked.
export function midTravel(floor) {
  return Number.isFinite(floor) && floor >= MID_TRAVEL[0] && floor <= MID_TRAVEL[1];
}

// [Doruk-Aksoy] One counter's mean per frame from fua_stats json, 0 for one never counted.
export function meanOf(rows, name) {
  const row = rows.find((r) => r.name === name);
  return row ? Number(row.mean) : 0;
}

// [Doruk-Aksoy] The verdict: floors and walls lifted every frame while they moved, next to none baked again, and the paused frame, lifted and then settled, as a full re-bake draws it.
export function judgeManyMovers(label, { lifted, rebuilt, wallsLifted, wallsRebuilt, floor, diff, settledDiff }) {
  if (!(lifted >= 1)) return { line: `FAIL ${label}: ${lifted} floors a frame lifted while the platforms moved`, failed: 1 };
  if (!(rebuilt <= REBUILT_CEILING)) return { line: `FAIL ${label}: ${rebuilt.toFixed(2)} floors a frame baked again while ${lifted.toFixed(1)} were lifted`, failed: 1 };
  if (!(wallsLifted >= 1)) return { line: `FAIL ${label}: ${wallsLifted} walls a frame lifted while the platforms moved`, failed: 1 };
  if (!(wallsRebuilt <= WALL_REBUILT_SHARE * wallsLifted)) return { line: `FAIL ${label}: ${wallsRebuilt.toFixed(1)} walls a frame baked again while ${wallsLifted.toFixed(1)} were lifted`, failed: 1 };
  if (!midTravel(floor)) return { line: `FAIL ${label}: no paused frame caught the platforms mid-travel (floor ${floor})`, failed: 1 };
  if (diff === null || settledDiff === null) return { line: `FAIL ${label}: no capture of the paused frame`, failed: 1 };
  if (!(diff <= PICTURE_TOLERANCE)) return { line: `FAIL ${label}: the lifted frame differs from the re-baked one by ${diff.toFixed(1)} in a block`, failed: 1 };
  if (!(settledDiff <= PICTURE_TOLERANCE)) return { line: `FAIL ${label}: the settled frame differs from the re-baked one by ${settledDiff.toFixed(1)} in a block`, failed: 1 };
  return { line: `PASS ${label}: ${lifted.toFixed(1)} floors and ${wallsLifted.toFixed(1)} walls lifted a frame, ${rebuilt.toFixed(2)} and ${wallsRebuilt.toFixed(1)} baked again, the frame paused at ${floor} as re-baked lifted (${diff.toFixed(1)}) and settled (${settledDiff.toFixed(1)})`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("player.setpos", VANTAGE);
  await cap.exec(c, "vid_maxfps 60");
  await cap.exec(c, `puke ${START_SCRIPT}`);
  // [Doruk-Aksoy] Long enough for the stats window's 240 frames to be frames of moving platforms.
  await cap.sleep(5000);
  const rows = [];
  for (const name of ["mesh/flats_lifted", "mesh/flats_rebuilt", "mesh/walls_lifted", "mesh/walls_rebuilt"])
    rows.push(...parseConsoleJson(await cap.exec(c, `fua_stats json ${name}`, cap.SLOW_COMMAND)));
  const outDir = tempDir("manymovers-");
  // [Doruk-Aksoy] Lifted walls kept lifted while paused, so the first picture is the lift's and not the settle's.
  await cap.exec(c, "fua_mesh_settle 0");
  // [Doruk-Aksoy] Paused again a few tics on until the platforms are mid-travel.
  let floor = null;
  for (let tries = 0; tries < 40; tries++) {
    await c.rpc("sim.pause", {}).catch(() => {});
    floor = (await c.rpc("world.sectorstate", { first: PLATFORM_SECTOR, count: 1 }).catch(() => null))?.sectors?.[0]?.floor ?? null;
    if (midTravel(floor)) break;
    await c.rpc("sim.resume", {}).catch(() => {});
    await cap.waitTics(c, 3);
  }
  await cap.sleep(300);
  const liftedShot = await captureVulkan(c, path.join(outDir, "lifted.png"));
  await cap.exec(c, "fua_mesh_settle 1");
  await cap.sleep(SETTLE_MS);
  const settledShot = await captureVulkan(c, path.join(outDir, "settled.png"));
  await cap.exec(c, "fua_mesh_rebuild", cap.SLOW_COMMAND);
  await cap.sleep(300);
  const rebakedShot = await captureVulkan(c, path.join(outDir, "rebaked.png"));
  await c.rpc("sim.resume", {}).catch(() => {});
  const rebaked = rebakedShot ? decodePNG(rebakedShot) : null;
  const diff = liftedShot && rebaked ? boxDiffMax(decodePNG(liftedShot), rebaked, PICTURE_BOX) : null;
  const settledDiff = settledShot && rebaked ? boxDiffMax(decodePNG(settledShot), rebaked, PICTURE_BOX) : null;
  return judgeManyMovers(label, { lifted: meanOf(rows, "mesh/flats_lifted"), rebuilt: meanOf(rows, "mesh/flats_rebuilt"),
    wallsLifted: meanOf(rows, "mesh/walls_lifted"), wallsRebuilt: meanOf(rows, "mesh/walls_rebuilt"), floor, diff, settledDiff });
}

runScenarioIfMain(import.meta.url, () => ({ name: "manymovers", wad: buildManyMoversWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
