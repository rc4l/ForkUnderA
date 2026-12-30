// [rc4l] The upmenu command and prevmenu, its UZDoom name: exit 0 when they go back one menu from an option, a confirmed and a freeform item, a script and the console, leave a menu waiting for a key alone, and on the last menu close it so the game goes on.
//
// usage:  node scenarios/upmenu.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acs0, consoleCommand, PCD } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { EV_KEYDOWN, EV_KEYUP, menuNav, padButton, readMenu } from "../src/ui.mjs";
import * as cap from "../src/capture.mjs";

const KEY_ESCAPE = 0x01;

// [rc4l] The menus by the title each draws, which is how the screen tells which one is open.
export const TITLES = { FuaUpRoot: "UP ROOT", FuaUpOption: "UP OPTION", FuaUpSafe: "UP SAFE", FuaUpFree: "UP FREE", FuaUpKeys: "UP KEYS" };

const optionMenu = (name, item) => `OptionMenu "${name}"\n{\n\tTitle "${TITLES[name]}"\n\t${item}\n}\n`;

export const MENUDEF = [
  optionMenu("FuaUpRoot", 'Submenu "Next", "FuaUpOption"'),
  optionMenu("FuaUpOption", 'Command "Back", "upmenu"'),
  optionMenu("FuaUpSafe", 'SafeCommand "Back", "prevmenu"'),
  optionMenu("FuaUpKeys", 'Control "Probe", "fua-up-probe"'),
  `FreeformMenu "FuaUpFree"\n{\n\tLabel\n\t{\n\t\tText "${TITLES.FuaUpFree}"\n\t\tPos 100, 50\n\t}\n\tCommand\n\t{\n\t\tText "Back"\n\t\tPos 100, 100\n\t\tCommand "upmenu"\n\t}\n}\n`,
].join("");

// [rc4l] Script 1 opens two menus and goes back from the second, all in one tic.
const SCRIPTED = ["openmenu FuaUpRoot", "openmenu FuaUpKeys", "upmenu"];

export function buildUpMenuWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5",
    lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 64, y: 128, angle: 0, type: 1 });
  const behavior = acs0([...SCRIPTED.flatMap((_, i) => consoleCommand(i)), PCD.TERMINATE], SCRIPTED, { open: false });
  return wad([...mapLumps("MAP01", m, { behavior }), { name: "MENUDEF", data: MENUDEF }]);
}

// [rc4l] The open menu's title, a line of its own on screen, or "none"; an older reading echoed at the top has more on its line.
export const openMenu = (lines) => Object.values(TITLES).filter((t) => lines.some((l) => l.text === t)).join("+") || "none";

const run = (...commands) => async (c) => { for (const text of commands) await cap.exec(c, text); };
const press = (...keys) => (c) => menuNav(c, keys, { delay: 200 });
const escape = async (c) => { for (const evtype of [EV_KEYDOWN, EV_KEYUP]) await c.rpc("input.event", { evtype, subtype: 0, data1: KEY_ESCAPE, data2: 0 }); };

// [rc4l] What is done in turn and the title that must then be on screen.
export const STEPS = [
  ["a submenu item", [run("openmenu FuaUpRoot"), press("down", "enter")], TITLES.FuaUpOption],
  ["an option item's upmenu", [press("down", "enter")], TITLES.FuaUpRoot],
  ["a confirmed item's prevmenu", [run("openmenu FuaUpSafe"), press("down", "enter", "enter")], TITLES.FuaUpRoot],
  ["a freeform item's upmenu", [run("openmenu FuaUpFree"), press("down", "enter")], TITLES.FuaUpRoot],
  ["upmenu while waiting for a key", [run("openmenu FuaUpKeys"), press("down", "enter"), run("upmenu"), escape], TITLES.FuaUpKeys],
  ["a controller's back button after that wait", [(c) => padButton(c, 2)], TITLES.FuaUpRoot],
  ["the console's upmenu", [run("openmenu FuaUpKeys", "upmenu")], TITLES.FuaUpRoot],
  ["upmenu on the last menu", [run("upmenu")], "none"],
  ["the console's prevmenu", [run("openmenu FuaUpRoot", "openmenu FuaUpKeys", "prevmenu")], TITLES.FuaUpRoot],
  ["prevmenu on the last menu", [run("prevmenu")], "none"],
  ["a script's upmenu", [run("puke 1")], TITLES.FuaUpRoot],
  ["upmenu after the script", [run("upmenu")], "none"],
  ["either with no menu open", [run("upmenu", "prevmenu")], "none"],
];

// [rc4l] The verdict from the title seen after each step and whether the game ran once no menu was left.
export function judgeUpMenuFrom(label, seen, ran) {
  const problems = STEPS.flatMap(([what, , want], i) => (seen[i] === want ? [] : [`${what} left ${seen[i]}, not ${want}`]));
  if (!ran) problems.push("the game stayed paused with no menu open");
  return { line: `${problems.length ? "FAIL" : "PASS"} ${label}: ${problems.length ? problems.join("; ") : `${STEPS.length} steps each left the right menu`}`, failed: problems.length ? 1 : 0 };
}

export async function judgeUpMenu(c, inst, label) {
  const seen = [];
  for (const [, actions] of STEPS) {
    for (const act of actions) { await act(c); await cap.sleep(250); }
    seen.push(openMenu((await readMenu(c)).lines));
  }
  const ran = await cap.waitTics(c, 10, { timeoutMs: 5000 }).then(() => true, () => false);
  return judgeUpMenuFrom(label, seen, ran);
}

runScenarioIfMain(import.meta.url, () => ({ name: "upmenu", wad: buildUpMenuWad(), maps: ["MAP01"],
  sides: [{ name: "vk" }], judgeLaunch: judgeUpMenu }), compareEachLaunch);
