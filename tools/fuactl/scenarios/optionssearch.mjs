// [Doruk-Aksoy] The Options menu's search across option menus (features/controls-search): exit 0 when the Options menu has a search row, a cvar's name finds its row
// in a submenu under that menu's title, the row found changes the cvar, Escape restores the menu, a submenu opened from the results returns to them, and Customize Controls
// still searches only its own rows.
//
// usage:  node scenarios/optionssearch.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { menuNav, typeText, readMenu } from "../src/ui.mjs";
import * as cap from "../src/capture.mjs";

export function buildOptionsSearchWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad(mapLumps("MAP01", m));
}

const sleep = (ms) => new Promise((r) => setTimeout(r, ms));
// [Doruk-Aksoy] Whether a line starts with `start`, spaces aside, since a row's label and value are read as one line however far apart they are drawn.
const squeezed = (s) => s.toLowerCase().replace(/\s+/g, "");
const has = (lines, start) => lines.some((l) => squeezed(l).startsWith(squeezed(start)));
// [Doruk-Aksoy] A cvar's value from what the console prints for it.
export const cvarValue = (text) => { const m = /is "([^"]*)"/.exec(String(text)); return m ? m[1] : null; };

// [Doruk-Aksoy] The verdict from the menu lines read at each step and the cvar's value before and after the found row was changed.
export function judgeOptionsSearchFrom(label, s) {
  const faults = [];
  if (!has(s.opened, "Search")) faults.push("the Options menu has no search row");
  if (!has(s.found, "AUTOMAP OPTIONS") || !has(s.found, "Rotate automap")) faults.push(`am_rotate did not find Rotate automap under AUTOMAP OPTIONS (${s.found.join(" | ")})`);
  if (!s.found.some((l) => /\b1 found\b/.test(l))) faults.push("the search row did not count 1 found");
  if (has(s.found, "Customize Controls")) faults.push("the Options menu's own rows stayed beside the results");
  if (s.before === null || s.after === null || s.before === s.after) faults.push(`the found row left am_rotate at ${s.after} (was ${s.before})`);
  if (!has(s.cleared, "Customize Controls") || has(s.cleared, "Rotate automap")) faults.push("Escape on the search row did not bring the Options menu back");
  if (!has(s.submenu, "Field of View") || has(s.submenu, "Search")) faults.push("Enter on a found submenu did not open it");
  if (!has(s.back, "Search field of view") || !has(s.back, "FIELD OF VIEW")) faults.push(`leaving the submenu did not return to the results (${s.back.join(" | ")})`);
  if (!has(s.controls, "Next weapon") || has(s.controls, "Rotate automap") || has(s.controls, "AUTOMAP OPTIONS")) faults.push("Customize Controls did not keep to its own rows");
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : "found am_rotate under its menu, changed it, came back from a submenu, controls stayed local"}`, failed: faults.length ? 1 : 0 };
}

export async function judgeOptionsSearch(c, inst, label) {
  const read = async () => (await readMenu(c)).lines.map((l) => l.text);
  const s = {};
  await cap.exec(c, "openmenu OptionsMenu", { quietMs: 400 });
  s.opened = await read();
  await typeText(c, "am_rotate");
  await sleep(200);
  s.found = await read();
  s.before = cvarValue(await cap.exec(c, "am_rotate"));
  await menuNav(c, ["enter", "right"], { delay: 200 });
  s.after = cvarValue(await cap.exec(c, "am_rotate"));
  await menuNav(c, ["up", "back"], { delay: 200 });
  s.cleared = await read();
  await typeText(c, "field of view");
  await menuNav(c, ["enter", "enter"], { delay: 300 });
  s.submenu = await read();
  await menuNav(c, ["back"], { delay: 300 });
  s.back = await read();
  await cap.exec(c, "closemenu");
  await cap.exec(c, `am_rotate ${s.before ?? 0}`);
  await cap.exec(c, "openmenu CustomizeControls", { quietMs: 400 });
  await typeText(c, "weapnext");
  await sleep(200);
  s.controls = await read();
  await cap.exec(c, "closemenu");
  return judgeOptionsSearchFrom(label, s);
}

runScenarioIfMain(import.meta.url, () => ({ name: "optionssearch", wad: buildOptionsSearchWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeOptionsSearch }), compareEachLaunch);
