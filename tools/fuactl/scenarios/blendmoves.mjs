// [Doruk-Aksoy] A translucent pane hanging from a ceiling that lowers, then made solid and translucent again: exit 0 when the pane moves down with it and the scene is never rebuilt for it, as ZDCMP2's lowering boss arena rebuilt the whole level every frame (5 fps) and its fogged door one frame of 200 ms.
//
// usage:  node scenarios/blendmoves.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { acsScripts, callSpecial, PCD } from "../src/acs.mjs";
import { execSlow } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
export const BLOCK_TAG = 7, PANE_ID = 3, DROP = 96, LOWER_SCRIPT = 2, SOLID_SCRIPT = 3, CLEAR_SCRIPT = 4;
// [Doruk-Aksoy] The room's four walls come first, so the block's west line, the pane, is the fifth.
export const PANE_LINE = 4;

// [Doruk-Aksoy] A room with a block standing in it whose west line is a half-alpha middle texture, script 2 lowering the block's ceiling, which the pane hangs from, and scripts 3 and 4 making the pane solid and half alpha.
export function buildBlendMovesWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.block(512, 128, 640, 384, { ...ROOM, id: BLOCK_TAG }, room, (edge) => (edge === "west" ? { texturemiddle: "BRICK1" } : {}), () => ({}),
    (edge) => (edge === "west" ? { alpha: 0.5, id: PANE_ID } : {}));
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  const lower = [...callSpecial(SPECIAL.Ceiling_LowerByValue, [BLOCK_TAG, 8, DROP]), PCD.TERMINATE];
  const alpha = (amount) => [...callSpecial(SPECIAL.TranslucentLine, [PANE_ID, amount, 0]), PCD.TERMINATE];
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: lower, open: false, number: LOWER_SCRIPT },
    { code: alpha(255), open: false, number: SOLID_SCRIPT }, { code: alpha(128), open: false, number: CLEAR_SCRIPT }]) }));
}

// [Doruk-Aksoy] fua_dg_dynstats' rebuilds since load, or null when it printed none.
export function rebuildsOf(text) {
  const m = /(\d+) scene rebuilds since load/.exec(text || "");
  return m ? Number(m[1]) : null;
}

// [Doruk-Aksoy] The lowest top of the pieces fua_line_mesh lists, the pane's, since the upper wall the lowered ceiling opens stands above it; null when it lists none.
export function paneTopOf(text) {
  const tops = [...(text || "").matchAll(/z (-?[\d.]+)\.\.(-?[\d.]+)/g)].map((t) => Number(t[2]));
  return tops.length ? Math.min(...tops) : null;
}

// [Doruk-Aksoy] The verdict: the pane came down by the drop, and no scene rebuild happened while it moved or changed pass.
export function judgeBlendMoves(label, { topBefore, topAfter, rebuildsBefore, rebuildsAfter, rebuildsToggled }) {
  if (topBefore === null || topAfter === null) return { line: `FAIL ${label}: fua_line_mesh listed no pane`, failed: 1 };
  if (rebuildsBefore === null || rebuildsAfter === null) return { line: `FAIL ${label}: fua_dg_dynstats printed no rebuild count`, failed: 1 };
  if (Math.abs(topBefore - topAfter - DROP) > 1) return { line: `FAIL ${label}: the pane's top went from ${topBefore} to ${topAfter}, not down by ${DROP}`, failed: 1 };
  const rebuilt = rebuildsAfter - rebuildsBefore;
  if (rebuilt > 0) return { line: `FAIL ${label}: the scene was rebuilt ${rebuilt} times while the pane moved`, failed: 1 };
  if (rebuildsToggled === null) return { line: `FAIL ${label}: fua_dg_dynstats printed no rebuild count after the pane changed pass`, failed: 1 };
  const toggled = rebuildsToggled - rebuildsAfter;
  if (toggled > 0) return { line: `FAIL ${label}: the scene was rebuilt ${toggled} times while the pane turned solid and back`, failed: 1 };
  return { line: `PASS ${label}: the pane came down ${DROP} and changed pass with no scene rebuild`, failed: 0 };
}

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] Facing the pane, so the player's pass draws it as it moves.
  await c.rpc("player.setpos", { x: 128, y: 256, z: 0, angle: 0, pitch: 0 });
  await cap.sleep(700);
  const topBefore = paneTopOf(await execSlow(c, `fua_line_mesh ${PANE_LINE}`));
  const rebuildsBefore = rebuildsOf(await execSlow(c, "fua_dg_dynstats"));
  await cap.exec(c, `puke ${LOWER_SCRIPT}`);
  // [Doruk-Aksoy] 96 units at 1 a tic, with room to spare.
  await cap.sleep(4000);
  const rebuildsAfter = rebuildsOf(await execSlow(c, "fua_dg_dynstats"));
  const topAfter = paneTopOf(await execSlow(c, `fua_line_mesh ${PANE_LINE}`));
  for (const script of [SOLID_SCRIPT, CLEAR_SCRIPT]) {
    await cap.exec(c, `puke ${script}`);
    await cap.sleep(700);
  }
  const rebuildsToggled = rebuildsOf(await execSlow(c, "fua_dg_dynstats"));
  return judgeBlendMoves(label, { topBefore, topAfter, rebuildsBefore, rebuildsAfter, rebuildsToggled });
}

runScenarioIfMain(import.meta.url, () => ({ name: "blendmoves", wad: buildBlendMovesWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
