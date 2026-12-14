// [Doruk-Aksoy] The pointer on a Yes/No prompt (features/message-box), on the end game prompt: exit 0 when a pointer put back at the screen's centre, as a grabbed one is, keeps Yes for Enter, and a click there answers nothing, so Enter after it still ends the game.
//
// usage:  node scenarios/msgboxpointer.mjs [port]
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] d_gui.h's GUI event and the subtypes and keys sent: key down, pointer move, left button down and up, Enter.
export const GUI_EVENT = 4, KEY_DOWN = 1, MOUSE_MOVE = 6, LBUTTON_DOWN = 7, LBUTTON_UP = 8, GK_RETURN = 13;
export const GS_LEVEL = 0;

// [Doruk-Aksoy] One lit room, the player in it.
export function buildPromptWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 256, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] Each case: what the pointer does at the screen's centre before Enter; every one keeps Yes, so Enter ends the game.
export const CASES = [
  { name: "recentred", what: "a pointer put back at the screen's centre", events: [MOUSE_MOVE] },
  { name: "clickoff", what: "a click on the message", events: [MOUSE_MOVE, LBUTTON_DOWN, LBUTTON_UP] },
];

// [Doruk-Aksoy] A case's verdict from the game state after Enter and whether the prompt was still up before it.
export function judgeCase(label, c, { promptUp, gamestate }) {
  if (!promptUp) return { line: `FAIL ${label} ${c.name}: ${c.what} answered the prompt`, failed: 1 };
  if (gamestate === GS_LEVEL) return { line: `FAIL ${label} ${c.name}: after ${c.what}, Enter answered No`, failed: 1 };
  return { line: `PASS ${label} ${c.name}: after ${c.what}, Enter answered Yes`, failed: 0 };
}

const gui = (c, subtype, data1 = 0, data2 = 0) => c.rpc("input.event", { evtype: GUI_EVENT, subtype, data1, data2 });
const promptOpen = async (c) => /DEndGameMenu|end the game|are you sure/i.test(await cap.exec(c, "dumphud", { quietMs: 300 }));

async function runCase(c, label, kase) {
  if ((await c.rpc("sim.tic"))?.gamestate !== GS_LEVEL) { await cap.exec(c, "map MAP01"); await cap.waitInLevel(c); }
  await cap.exec(c, "menu_endgame");
  await cap.waitTics(c, 10);
  const { width, height } = await c.rpc("input.windowpoint", { x: 0, y: 0 });
  for (const e of kase.events) { await gui(c, e, Math.floor(width / 2), Math.floor(height / 2)); await cap.waitTics(c, 2); }
  const promptUp = await promptOpen(c);
  await gui(c, KEY_DOWN, GK_RETURN);
  await cap.waitTics(c, 10);
  return judgeCase(label, kase, { promptUp, gamestate: (await c.rpc("sim.tic"))?.gamestate });
}

export async function judgeLaunch(c, inst, label) {
  const lines = [];
  let failed = 0;
  for (const kase of CASES) { const r = await runCase(c, label, kase); lines.push(r.line); failed += r.failed; }
  return { line: lines.join("\n"), failed };
}

runScenarioIfMain(import.meta.url, () => ({ name: "msgboxpointer", wad: buildPromptWad(), maps: ["MAP01"],
  sides: [{ name: "vk", launchCvars: { m_use_mouse: 1, show_messages: 0 } }], judgeLaunch }), compareEachLaunch);
