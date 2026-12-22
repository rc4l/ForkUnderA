// [Doruk-Aksoy] A mod that hides the menu tab bar and puts its tabs in its own MENUDEF (features/global-header): exit 0 when `visible false` draws no bar and moves
// no menu down, a fua_Continue item shows only while Continue is there, a fua_Disconnect item only while connected, and fua_PlayOnline opens the server browser.
//
// usage:  node scenarios/headeractions.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu } from "../src/ui.mjs";
import * as cap from "../src/capture.mjs";

export const STYLE = "visible false\n";

// [Doruk-Aksoy] The mod's own main menu, its first row at y 50 of the stock 320x200 space.
export const ITEM_Y = 50;
export const MENUDEF = [
  "ListMenu \"MainMenu\"",
  "{",
  `  Position 100, ${ITEM_Y}`,
  "  LineSpacing 16",
  "  TextItem \"Play Online\", \"p\", \"fua_PlayOnline\"",
  "  TextItem \"Options\", \"o\", \"OptionsMenu\"",
  "  TextItem \"Resume Game\", \"r\", \"fua_Continue\"",
  "  TextItem \"Leave Server\", \"l\", \"fua_Disconnect\"",
  "}",
].join("\n");

// [Doruk-Aksoy] The frame the scenario runs at, the template's default.
export const SIZE = [1280, 720];

export const BAR_LABELS = ["Main Menu", "Play Online!"];

export function buildHeaderActionsWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "FUAHEADR", data: STYLE }, { name: "MENUDEF", data: MENUDEF }]);
}

// [Doruk-Aksoy] Where a stock-space y lands on the frame, list menus stretching their 320x200 space over its height.
export const frameY = (y, height) => Math.round((y * height) / 200);

// [Doruk-Aksoy] The verdict from the main menu's texts, Continue's state, the browser's texts after fua_PlayOnline, and the frame's height.
export function judgeHeaderActionsFrom(label, { menu, continueShown, browser, height }) {
  const faults = [];
  const at = (texts, t) => texts.find((x) => x.text.trim() === t);

  for (const l of BAR_LABELS) if (at(menu, l)) faults.push(`the hidden bar drew "${l}"`);

  const first = at(menu, "Play Online");
  if (!first) faults.push('no "Play Online" row');
  else if (Math.abs(first.y - frameY(ITEM_Y, height)) > 4) faults.push(`"Play Online" is at y ${first.y}, not ${frameY(ITEM_Y, height)} where MENUDEF put it`);
  if (!at(menu, "Options")) faults.push('no "Options" row');

  if (!!at(menu, "Resume Game") !== continueShown) faults.push(`"Resume Game" ${continueShown ? "is missing while" : "is drawn though"} Continue is ${continueShown ? "" : "not "}there`);
  if (at(menu, "Leave Server")) faults.push('"Leave Server" is drawn though no server is joined');

  if (!browser.some((t) => /server/i.test(t.text))) faults.push(`fua_PlayOnline did not open the browser (${browser.slice(0, 6).map((t) => `"${t.text.trim()}"`).join(", ")})`);

  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : "no bar, menu where MENUDEF put it, Continue and Disconnect items follow their state, fua_PlayOnline opened the browser"}`, failed: faults.length ? 1 : 0 };
}

export async function judgeHeaderActions(c, inst, label) {
  await cap.exec(c, "openmenu MainMenu", { quietMs: 400 });
  const { texts: menu } = await readMenu(c);
  const state = await c.rpc("ui.continue", {});
  await cap.exec(c, "closemenu");

  await cap.exec(c, "openmenu fua_PlayOnline", { quietMs: 600 });
  const { texts: browser } = await readMenu(c);
  await cap.exec(c, "closemenu");

  return judgeHeaderActionsFrom(label, { menu, continueShown: !!state?.shown, browser, height: SIZE[1] });
}

runScenarioIfMain(import.meta.url, () => ({ name: "headeractions", wad: buildHeaderActionsWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], size: SIZE, judgeLaunch: judgeHeaderActions }), compareEachLaunch);
