// [Doruk-Aksoy] A sealed room with no sky in a map with a skybox, translucent panes far from the skybox room: exit 0 when the skybox pass adds no translucent draws, as ZDCMP2's indoor views sorted every translucent surface of the level a second time.
//
// usage:  node scenarios/skyboxblends.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { parseConsoleJson, execSlow } from "../src/telemetry.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const PANES = 8;

// [Doruk-Aksoy] The player's room with a row of half-alpha panes across it, and the skybox room far off, which no sky in the map shows.
export function buildSkyboxBlendsWad() {
  const m = new UdmfMap();
  const room = m.room(0, 0, 2048, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (let i = 0; i < PANES; i++) {
    const x = 384 + i * 192;
    m.block(x, 64, x + 64, 448, ROOM, room, (edge) => (edge === "west" ? { texturemiddle: "BRICK1" } : {}), () => ({}),
      (edge) => (edge === "west" ? { alpha: 0.5 } : {}));
  }
  m.thing({ x: 128, y: 256, angle: 0, type: 1 });
  m.skyboxRoom(12288, 0);
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] The last frame's sorted translucent draws from fua_stats json, or null when the counter is missing.
export function blendsSorted(text) {
  let rows = null;
  try { rows = parseConsoleJson(text); } catch { return null; }
  const row = Array.isArray(rows) ? rows.find((r) => r && r.name === "scene/blends_sorted") : null;
  return row && row.available !== false && Number.isFinite(row.last) ? row.last : null;
}

// [Doruk-Aksoy] The verdict: the frame sorts as many translucent draws with the skybox pass as without it.
export function judgeSkyboxBlends(label, { withPass, withoutPass }) {
  if (withPass === null || withoutPass === null) return { line: `FAIL ${label}: fua_stats printed no scene/blends_sorted`, failed: 1 };
  if (withoutPass === 0) return { line: `FAIL ${label}: no translucent pane was drawn, so the test shows nothing`, failed: 1 };
  const added = withPass - withoutPass;
  if (added > 0) return { line: `FAIL ${label}: the skybox pass sorted ${added} translucent draws beyond its reach (${withPass} with it, ${withoutPass} without)`, failed: 1 };
  return { line: `PASS ${label}: the skybox pass added no translucent draws (${withPass} with it, ${withoutPass} without)`, failed: 0 };
}

async function readBlends(c, skyportal) {
  await cap.exec(c, `fua_dg_skyportal ${skyportal}`);
  await cap.sleep(700);
  return blendsSorted(await execSlow(c, "fua_stats json scene/blends_sorted"));
}

export async function judgeLaunch(c, inst, label) {
  // [Doruk-Aksoy] Facing the panes, so the player's own pass draws them.
  await c.rpc("player.setpos", { x: 128, y: 256, z: 0, angle: 0, pitch: 0 });
  await cap.sleep(700);
  const withoutPass = await readBlends(c, 0);
  const withPass = await readBlends(c, 1);
  return judgeSkyboxBlends(label, { withPass, withoutPass });
}

runScenarioIfMain(import.meta.url, () => ({ name: "skyboxblends", wad: buildSkyboxBlendsWad(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
