// [Doruk-Aksoy] Windows' repeated mouse moves over a still pointer in the Options menu: exit 0 when the row the arrow keys chose stays chosen, as each repeat used to pick the row under the pointer again.
// [Doruk-Aksoy] Covered: one real move picks the row under the pointer, the arrow keys move off it, and five moves posted at the same spot (what Windows sends as other windows change) leave the arrow where the keys put it.
//
// usage:  node scenarios/menumoverepeat.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { menuNav, readMenu } from "../src/ui.mjs";
import { postEngineMessages } from "../src/window.mjs";
import { enginePid } from "../src/launch.mjs";
import * as cap from "../src/capture.mjs";

export const WM_MOUSEMOVE = 0x200;
export const HOVER_ROW = "Mouse options";
export const REPEATS = 5;

export function buildMenuMoveRepeatWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] The label of the row the option menu's arrow points at, the arrow a blank 8-pixel glyph drawn just above its row's text, or null.
export function selectedRow(texts) {
  const arrow = texts.find((t) => t.w === 8 && t.text.trim() === "" && t.y > 40);
  if (!arrow) return null;
  const row = texts.find((t) => t !== arrow && t.text.trim() && Math.abs(t.y - (arrow.y + 3)) <= 3 && t.x < arrow.x);
  return row ? row.text : null;
}

// [Doruk-Aksoy] A WM_MOUSEMOVE's lParam for window pixel (x, y).
export const mouseLParam = (x, y) => ((y & 0xffff) << 16) | (x & 0xffff);

// [Doruk-Aksoy] The verdict from the row chosen after the real move, after the arrow keys, and after the repeats.
export function judgeMenuMoveRepeat(label, { hovered, keyed, after }) {
  if (hovered !== HOVER_ROW) return { line: `FAIL ${label}: the real move chose ${hovered}, not ${HOVER_ROW}, so the repeats cannot be judged`, failed: 1 };
  if (!keyed || keyed === hovered) return { line: `FAIL ${label}: the arrow keys left ${keyed} chosen`, failed: 1 };
  if (after !== keyed) return { line: `FAIL ${label}: ${REPEATS} moves in place over ${hovered} took the choice from ${keyed} to ${after}`, failed: 1 };
  return { line: `PASS ${label}: ${keyed} stayed chosen through ${REPEATS} moves in place over ${hovered}`, failed: 0 };
}

// [Doruk-Aksoy] The chosen row read until the arrow shows, since it blinks off for a quarter of each beat; null when it never does.
async function chosen(c) {
  for (let i = 0; i < 6; i++) {
    const row = selectedRow((await readMenu(c, { settle: 150 })).texts);
    if (row) return row;
  }
  return null;
}

export async function judgeLaunch(c, inst, label) {
  const pid = enginePid(inst);
  await cap.exec(c, "openmenu OptionsMenu");
  await cap.waitTics(c, 10);
  const row = (await readMenu(c)).texts.find((t) => t.text === HOVER_ROW);
  if (!row) return { line: `FAIL ${label}: no ${HOVER_ROW} row in the Options menu`, failed: 1 };
  const lParam = mouseLParam(row.x + (row.w >> 1), row.y + 8);
  postEngineMessages(pid, [[WM_MOUSEMOVE, 0, lParam]], { gameOnly: true });
  await cap.waitTics(c, 5);
  const hovered = await chosen(c);
  await menuNav(c, ["down", "down"]);
  const keyed = await chosen(c);
  postEngineMessages(pid, Array.from({ length: REPEATS }, () => [WM_MOUSEMOVE, 0, lParam]), { gameOnly: true });
  await cap.waitTics(c, 5);
  const after = await chosen(c);
  return judgeMenuMoveRepeat(label, { hovered, keyed, after });
}

// [Doruk-Aksoy] The window takes the posted messages, with use_mouse on as a player has it, since a driven launch turns it off and that drops every mouse message.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, use_mouse: 1 }, windowMessages: true }];

runScenarioIfMain(import.meta.url, () => ({ name: "menumoverepeat", wad: buildMenuMoveRepeatWad(), maps: ["MAP01"], sides: SIDES, needs: ["windows"], judgeLaunch }),
  compareEachLaunch);
