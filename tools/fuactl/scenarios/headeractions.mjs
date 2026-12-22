// [Doruk-Aksoy] A mod that hides the menu tab bar (features/global-header): exit 0 when `visible false` draws no bar, the bar's tabs join the stock main menu with
// Continue and Disconnect only in their state, a mod's own menu closes the rows of its hidden fua_ items, and fua_PlayOnline opens the server browser.
//
// usage:  node scenarios/headeractions.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readMenu } from "../src/ui.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The Play Online tab gets a label of its own, which the added main menu item carries.
export const ONLINE_LABEL = "Net Play";
export const STYLE = `visible false\ntab online { label "${ONLINE_LABEL}" }\n`;

// [Doruk-Aksoy] Doom 2's main menu: rows 16 apart from y 72 of the stock 320x200 space.
export const MAIN_Y = 72;
export const ROW = 16;

// [Doruk-Aksoy] A mod's own menu with the tabs among its rows, its first row at y 50.
export const MOD_Y = 50;
export const MENUDEF = [
  "ListMenu \"SampleMenu\"",
  "{",
  `  Position 100, ${MOD_Y}`,
  `  LineSpacing ${ROW}`,
  "  TextItem \"Play Online\", \"p\", \"fua_PlayOnline\"",
  "  TextItem \"Resume Game\", \"r\", \"fua_Continue\"",
  "  TextItem \"Leave Server\", \"l\", \"fua_Disconnect\"",
  "  TextItem \"Options\", \"o\", \"OptionsMenu\"",
  "}",
].join("\n");

// [Doruk-Aksoy] The frame the scenario runs at, the template's default.
export const SIZE = [1280, 720];

export function buildHeaderActionsWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  return wad([...mapLumps("MAP01", m), { name: "FUAHEADR", data: STYLE }, { name: "MENUDEF", data: MENUDEF }]);
}

// [Doruk-Aksoy] Where a stock-space y lands on the frame, list menus stretching their 320x200 space over its height.
export const frameY = (y, height) => Math.round((y * height) / 200);

// [Doruk-Aksoy] The verdict from the main menu's and the mod menu's texts, Continue's state, the browser's texts after fua_PlayOnline, and the frame's height.
export function judgeHeaderActionsFrom(label, { main, mod, continueShown, browser, height }) {
  const faults = [];
  const at = (texts, t) => texts.find((x) => x.text.trim() === t);
  const place = (texts, t, y, where) => {
    const got = at(texts, t);
    if (!got) faults.push(`no "${t}" in ${where}`);
    else if (Math.abs(got.y - frameY(y, height)) > 4) faults.push(`"${t}" in ${where} is at y ${got.y}, not ${frameY(y, height)}`);
  };

  if (at(main, "Main Menu")) faults.push('the hidden bar drew "Main Menu"');

  // [Doruk-Aksoy] Offline in a game Continue is not there, so Play Online sits right after New Game; with Continue shown it moves a row down.
  const shown = continueShown ? 1 : 0;
  place(main, ONLINE_LABEL, MAIN_Y + ROW * (1 + shown), "the main menu");
  if (!!at(main, "Continue") !== continueShown) faults.push(`the main menu's "Continue" ${continueShown ? "is missing while" : "is drawn though"} Continue is ${continueShown ? "" : "not "}there`);
  if (at(main, "Disconnect")) faults.push('the main menu\'s "Disconnect" is drawn though no server is joined');

  place(mod, "Play Online", MOD_Y, "the mod menu");
  place(mod, "Options", MOD_Y + ROW * (1 + shown), "the mod menu");
  if (!!at(mod, "Resume Game") !== continueShown) faults.push(`the mod menu's "Resume Game" does not follow Continue`);
  if (at(mod, "Leave Server")) faults.push('the mod menu\'s "Leave Server" is drawn though no server is joined');

  if (!browser.some((t) => /server/i.test(t.text))) faults.push(`fua_PlayOnline did not open the browser (${browser.slice(0, 6).map((t) => `"${t.text.trim()}"`).join(", ")})`);

  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `no bar, "${ONLINE_LABEL}" joined the main menu, hidden items closed their rows, fua_PlayOnline opened the browser`}`, failed: faults.length ? 1 : 0 };
}

async function textsOf(c, menu, quietMs = 400) {
  await cap.exec(c, `openmenu ${menu}`, { quietMs });
  const { texts } = await readMenu(c);
  await cap.exec(c, "closemenu");
  return texts;
}

export async function judgeHeaderActions(c, inst, label) {
  const main = await textsOf(c, "MainMenu");
  const mod = await textsOf(c, "SampleMenu");
  const state = await c.rpc("ui.continue", {});
  const browser = await textsOf(c, "fua_PlayOnline", 600);
  return judgeHeaderActionsFrom(label, { main, mod, continueShown: !!state?.shown, browser, height: SIZE[1] });
}

runScenarioIfMain(import.meta.url, () => ({ name: "headeractions", wad: buildHeaderActionsWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], size: SIZE, judgeLaunch: judgeHeaderActions }), compareEachLaunch);
