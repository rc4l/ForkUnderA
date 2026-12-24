// [Doruk-Aksoy] One moving 3D floor among still ones: exit 0 when the copy's 3D floor planes stay where the live game's interpolation puts them, and the frames blend and the fills copy only the 3D floors whose control sector moved, as ZDCMP2 blended and copied all 1,858 of them.
//
// usage:  node scenarios/xfloorfollow.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acs0, PCD } from "../src/acs.mjs";
import { parseConsoleJson, execSlow } from "../src/telemetry.mjs";
import { parseCopyReport, parsePrescanReport } from "../src/fixtures.mjs";
import * as cap from "../src/capture.mjs";

export const STILL = 8;
const TARGET_BASE = 10, CONTROL_BASE = 30;
const HALL = { heightfloor: 0, heightceiling: 384, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const CONTROL = { heightfloor: 64, heightceiling: 96, texturefloor: "FLAT14", textureceiling: "FLAT14", lightlevel: 192 };

// [Doruk-Aksoy] A hall of 3D floor platforms; the first one's control sector sits in a room of its own so Plat_PerpetualRaise moves it between that room's floor and its own.
export function buildXFloorFollowWad() {
  const m = new UdmfMap();
  const hall = m.room(0, 0, 2048, 1024, HALL, () => ({ side: { texturemiddle: "BROWN1" } }));
  const setLine = (i) => (edge) => (edge === "west" ? { special: SPECIAL.Sector_Set3DFloor, arg0: TARGET_BASE + i, arg1: 1, arg2: 0, arg3: 255 } : {});
  for (let i = 0; i <= STILL; i++) {
    const x = 96 + i * 208;
    m.block(x, 384, x + 128, 640, { ...HALL, id: TARGET_BASE + i }, hall);
  }
  const pit = m.room(4000, 3000, 4256, 3256, { ...CONTROL, heightfloor: 0, heightceiling: 128 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(4064, 3064, 4192, 3192, { ...CONTROL, id: CONTROL_BASE }, pit, () => ({ texturemiddle: "STARTAN2" }), () => ({}), setLine(0));
  for (let i = 1; i <= STILL; i++) {
    const x = 4000 + i * 200;
    m.room(x, 4000, x + 64, 4064, { ...CONTROL, id: CONTROL_BASE + i },
      (edge) => ({ side: { texturemiddle: "STARTAN2" }, line: setLine(i)(edge) }));
  }
  m.thing({ x: 1024, y: 128, angle: 90, type: 1 });
  const behavior = acs0([PCD.LSPEC3DIRECT, SPECIAL.Plat_PerpetualRaise, CONTROL_BASE, 16, 35, PCD.TERMINATE]);
  return wad(mapLumps("MAP01", m, { behavior }));
}

// [Doruk-Aksoy] One field of a counter over the last frames (its max by default), from fua_stats json, or null when it is missing.
export function counterStat(text, name, field = "max") {
  let rows = null;
  try { rows = parseConsoleJson(text); } catch { return null; }
  const row = Array.isArray(rows) ? rows.find((r) => r && r.name === name) : null;
  return row && row.available !== false && Number.isFinite(row[field]) ? row[field] : null;
}

// [Doruk-Aksoy] The 3D floor sectors a fill copied on average over the last frames, null without both counters or a fill, since a frame can hold more than one tic's fill.
export function filledPerFill(text) {
  const filled = counterStat(text, "copy/xfloors_filled", "mean"), fills = counterStat(text, "copy/xfloor_fills", "mean");
  return filled === null || !(fills > 0) ? null : filled / fills;
}

// [Doruk-Aksoy] The verdict: the copy held to the live game, fills that copied only what moved missing no change, and neither a frame's blend nor a fill on average taking more than the one moving 3D floor.
export function judgeXFloorFollow(label, { report, fills, most, perFill }) {
  const fail = (why) => ({ line: `FAIL ${label}: ${why}`, failed: 1 });
  if (!report.found || report.blends === 0) return fail("fua_copy_report compared no blends");
  if (report.differed > 0) return fail(`${report.differed} of the copy's planes were off the live game's\n${report.text}`);
  if (!fills.found || fills.walked === 0) return fail("fua_copy_prescan_report checked no fills");
  if (fills.differed > 0) return fail(`the fills missed ${fills.differed} changes, the first ${fills.first}`);
  if (most === null) return fail("fua_stats printed no copy/xfloors_blended");
  if (most === 0) return fail("no frame blended the moving 3D floor, so its motion was never seen");
  if (most > 1) return fail(`a frame blended ${most} 3D floor sectors where one moves`);
  if (perFill === null) return fail("fua_stats printed no copy/xfloors_filled and copy/xfloor_fills");
  if (perFill === 0) return fail("no fill copied the moving 3D floor, so its motion was never seen");
  if (perFill > 1) return fail(`a fill copied ${perFill.toFixed(2)} 3D floor sectors on average where one moves`);
  return { line: `PASS ${label}: ${report.blends} blended planes held to the live game, ${fills.walked} fills missed nothing, at most ${most} 3D floor sector blended a frame and ${perFill.toFixed(2)} filled a fill`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  await c.rpc("player.setpos", { x: 1024, y: 128, z: 0, angle: 90, pitch: 0 });
  await cap.sleep(1500);
  // [Doruk-Aksoy] Read before the checks over more than one rise and wait of the platform, since the counters keep only the last frames and a check switched on or off makes a fill compare the whole map.
  let most = null, perFill = null;
  const higher = (a, b) => (b === null ? a : Math.max(a ?? 0, b));
  for (let i = 0; i < 6; i++) {
    const text = await execSlow(c, "fua_stats json copy/xfloor");
    most = higher(most, counterStat(text, "copy/xfloors_blended"));
    perFill = higher(perFill, filledPerFill(text));
    await cap.sleep(700);
  }
  await cap.exec(c, "fua_copy_check 1");
  await execSlow(c, "fua_copy_report");
  await cap.sleep(4000);
  const report = parseCopyReport(await execSlow(c, "fua_copy_report"));
  await cap.exec(c, "fua_copy_check 0");
  await cap.exec(c, "fua_copy_prescan_check 1");
  await cap.sleep(4000);
  const fills = parsePrescanReport(await execSlow(c, "fua_copy_prescan_report"));
  await cap.exec(c, "fua_copy_prescan_check 0");
  return judgeXFloorFollow(label, { report, fills, most, perFill });
}

runScenarioIfMain(import.meta.url, () => ({ name: "xfloorfollow", wad: buildXFloorFollowWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
