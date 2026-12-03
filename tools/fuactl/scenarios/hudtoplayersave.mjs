// [Doruk-Aksoy] HudMessage's top layer through a savegame (features/hudmsg-layers): exit 0 when a box on HUDMSG_LAYER_FUA_TOP is drawn once, as late among the frame's
// 2D draws, before a save and after loading it, which a status bar that saved only its first three layers loses.
//
// usage:  node scenarios/hudtoplayersave.mjs [port]
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { BOXES, buildTopLayerPk3, drawsAfterBox } from "./hudtoplayer.mjs";

const TOP = BOXES.find((b) => b.layer === "top" && b.by === "client");

// [Doruk-Aksoy] What is wrong with the draws after the box before the save and after the load.
export function judgeSaved(before, after) {
  if (before === null) return ["the top-layer box was not drawn once before the save"];
  if (after === null) return ["the top-layer box was not drawn once after loading the save"];
  return before === after ? [] : [`the box came back with ${after} draws after it, where it had ${before}`];
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  await cap.exec(c, `puke ${TOP.number}`, { quietMs: 100 });
  await cap.waitTics(c, 10);
  const before = drawsAfterBox(await cap.exec(c, "fua_2d_list"));
  await cap.exec(c, "save fuactl_hudtoplayer.zds", { quietMs: 200 });
  await cap.waitTics(c, 10);
  await cap.exec(c, "load fuactl_hudtoplayer.zds", { quietMs: 300 });
  await cap.waitInLevel(c, undefined, { pressThrough: true });
  await cap.waitTics(c, 10);
  const faults = judgeSaved(before, drawsAfterBox(await cap.exec(c, "fua_2d_list")));
  return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: the top-layer box is drawn as late after loading a savegame as before`, failed: faults.length ? 1 : 0 };
}

// [Doruk-Aksoy] No notify lines, which the save and the list's own output would add between the two readings.
export const SIDES = [{ name: "vk", launchCvars: { con_notifytime: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "hudtoplayersave", wad: buildTopLayerPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
