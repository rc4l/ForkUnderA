// [Doruk-Aksoy] A script UI mode's own pointer (features/acs-keyinput): exit 0 when, offline, a CLIENTSIDE script's two frames are built at a fraction of the
// screen's height and animate on their tics, the engine's pointer comes back while the console is over the mode and (on Windows) while the window has no
// focus, a missing texture leaves the engine's pointer with a warning, turning the mode off frees the frames, and a script that is not CLIENTSIDE sets nothing.
//
// usage:  node scenarios/uicursor.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import { result } from "../src/netacs.mjs";
import { encodePNG, solidRGB } from "../src/pngcore.mjs";
import * as cap from "../src/capture.mjs";
import { activateEngineWindows } from "../src/window.mjs";
import { enginePid } from "../src/launch.mjs";
import { scriptVar, makeLog, lines } from "./keyinput.mjs";
import { FN as UIFN, UI } from "./keyui.mjs";

export const FN = { ...UIFN, setUiCursorFrame: 24140, setUiCursor: 24141 };
export const SCRIPTS = { ui: 1, set: 2, missing: 3, server: 4 };
export const STRINGS = ["cset", " ", "ui", "srv", "FUACUR1", "FUACUR2", "NOSUCHPIC"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const log = makeLog(STRINGS);
// [Doruk-Aksoy] An eighth of the screen's height.
export const HEIGHT = 65536 / 8;
// [Doruk-Aksoy] The 8x8 frames' side on a screen screenH high, rounded as the engine rounds.
export const sidePixels = (screenH) => Math.max(1, Math.floor((screenH * HEIGHT + 32768) / 65536));
export const FRAME_TICS = 4;

// [Doruk-Aksoy] CLIENTSIDE, argument flags: sets the UI mode.
export const uiScript = () => [...callFunc(FN.setUiMode, [scriptVar(0)]), PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] CLIENTSIDE: two 8x8 frames of FRAME_TICS each, applied at HEIGHT with the hot spot in the middle; logs "cset applied".
export const setScript = () => [
  ...callFunc(FN.setUiCursorFrame, [0, S.FUACUR1, FRAME_TICS]), PCD.DROP,
  ...callFunc(FN.setUiCursorFrame, [1, S.FUACUR2, FRAME_TICS]), PCD.DROP,
  ...log("cset", [callFunc(FN.setUiCursor, [2, HEIGHT, 4, 4])]), PCD.TERMINATE];

// [Doruk-Aksoy] CLIENTSIDE: one frame whose texture no wad has.
export const missingScript = () => [...callFunc(FN.setUiCursorFrame, [0, S.NOSUCHPIC, FRAME_TICS]), PCD.DROP,
  ...callFunc(FN.setUiCursor, [1, HEIGHT, 0, 0]), PCD.DROP, PCD.TERMINATE];

// [Doruk-Aksoy] Not CLIENTSIDE: "srv frame-stored applied", both 0 for a script that may not.
export const serverScript = () => [...log("srv", [callFunc(FN.setUiCursorFrame, [0, S.FUACUR1, FRAME_TICS]), callFunc(FN.setUiCursor, [1, HEIGHT, 0, 0])]), PCD.TERMINATE];

export function buildUiCursorPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  const scripts = [
    { code: uiScript(), number: SCRIPTS.ui, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1 },
    { code: setScript(), number: SCRIPTS.set, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { code: missingScript(), number: SCRIPTS.missing, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { code: serverScript(), number: SCRIPTS.server, type: SCRIPT.CLOSED, flags: SCRIPTF.NET },
  ];
  return pk3([
    { name: "graphics/FUACUR1.png", data: encodePNG(8, 8, solidRGB(8, 8, [255, 0, 0])) },
    { name: "graphics/FUACUR2.png", data: encodePNG(8, 8, solidRGB(8, 8, [0, 255, 0])) },
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
  ]);
}

// [Doruk-Aksoy] fua_uicursor's "shown frame frames width height", or null.
export function parseUiCursor(text) {
  const m = /uicursor (-?\d+) (-?\d+) (\d+) (\d+) (\d+)/.exec(String(text ?? ""));
  return m ? { shown: Number(m[1]), frame: Number(m[2]), frames: Number(m[3]), width: Number(m[4]), height: Number(m[5]) } : null;
}

const NONE = { shown: 0, frame: -1, frames: 0, width: 0, height: 0 };

// [Doruk-Aksoy] What is wrong, from the steps' readings (see judgeLaunch) on a screen steps.screenH high; `focus` when the window was told it lost focus, on Windows.
export function uiCursorFaults(steps, focus = false) {
  const faults = [];
  const side = sidePixels(steps.screenH || 0);
  const HIDDEN_BUILT = { shown: 0, frame: -1, frames: 2, width: side, height: side };
  const same = (what, got, want) => { if (JSON.stringify(got) !== JSON.stringify(want)) faults.push(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(want)}`); };
  same("the frames applied", lines(steps.text, "cset"), ["2"]);
  same("a script that is not CLIENTSIDE", lines(steps.text, "srv"), ["0 0"]);
  const frames = new Set((steps.animation || []).filter((r) => r && r.shown === 1).map((r) => r.frame));
  if (!(steps.animation || []).length || !(steps.animation || []).every((r) => r && r.shown === 1 && r.frames === 2 && r.width === side && r.height === side))
    faults.push(`the pointer over the mode: ${JSON.stringify(steps.animation)}, not frames of ${side} pixels shown`);
  if (!frames.has(0) || !frames.has(1)) faults.push(`the frames seen over ${steps.animation?.length ?? 0} readings: ${JSON.stringify([...frames])}, not both`);
  same("under the console", steps.console, HIDDEN_BUILT);
  if (!steps.back || steps.back.shown !== 1) faults.push(`after the console: ${JSON.stringify(steps.back)}, not shown`);
  if (focus) {
    same("without focus", steps.unfocused, HIDDEN_BUILT);
    if (!steps.refocused || steps.refocused.shown !== 1) faults.push(`with focus again: ${JSON.stringify(steps.refocused)}, not shown`);
  }
  same("after the mode ended", steps.off, NONE);
  same("with a missing texture", steps.missing, NONE);
  if (!/fua_SetUiCursor: no texture "NOSUCHPIC"/.test(steps.text)) faults.push("no warning for the missing texture");
  return faults;
}

const PASSED = "a CLIENTSIDE script's two frames were built at an eighth of the screen's height and animated, the engine's pointer came back under the console";
const FOCUS_PASSED = " and without focus";
const REST_PASSED = ", a missing texture warned and kept the engine's pointer, ending the mode freed the frames, and a script that is not CLIENTSIDE set nothing";

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const heard = cap.listen(c);
  const puke = async (...args) => { await cap.exec(c, `puke ${args.join(" ")}`, { quietMs: 60 }); await cap.waitTics(c, 3); };
  const read = async () => parseUiCursor(await cap.exec(c, "fua_uicursor", { quietMs: 60 }));
  const steps = { screenH: (await c.rpc("input.windowpoint", { x: 0, y: 0 })).height };
  await puke(SCRIPTS.server);
  await puke(SCRIPTS.ui, UI.keys | UI.mouse);
  await puke(SCRIPTS.set);
  // [Doruk-Aksoy] Two frames of 4 tics loop every 8; readings 2 tics apart over two loops see both.
  steps.animation = [];
  for (let i = 0; i < 8; i++) { steps.animation.push(await read()); await cap.sleep(60); }
  await cap.exec(c, "toggleconsole", { quietMs: 60 });
  await cap.waitTics(c, 3);
  steps.console = await read();
  await cap.exec(c, "toggleconsole", { quietMs: 60 });
  await cap.waitTics(c, 3);
  steps.back = await read();
  const focus = process.platform === "win32";
  if (focus) {
    await cap.exec(c, "i_pauseinbackground 0");
    activateEngineWindows(enginePid(inst), false);
    await cap.waitTics(c, 5);
    steps.unfocused = await read();
    activateEngineWindows(enginePid(inst), true);
    await cap.waitTics(c, 5);
    steps.refocused = await read();
  }
  await puke(SCRIPTS.ui, UI.off);
  steps.off = await read();
  await puke(SCRIPTS.ui, UI.keys | UI.mouse);
  await puke(SCRIPTS.missing);
  steps.missing = await read();
  await puke(SCRIPTS.ui, UI.off);
  heard.off();
  steps.text = heard.text();
  return result(label, uiCursorFaults(steps, focus), PASSED + (focus ? FOCUS_PASSED : "") + REST_PASSED);
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "uicursor", wad: buildUiCursorPk3(), maps: ["MAP01"], sides: SIDES, judgeLaunch }), compareEachLaunch);
