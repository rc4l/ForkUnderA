// [Doruk-Aksoy] fua_ UI mode (features/acs-keyinput): exit 0 when, offline, a CLIENTSIDE script in a UI mode gets GUI keys as their key codes, typed characters,
// repeats, the cursor as screen fractions on every event and from fua_UiCursor, mouse buttons and the wheel as keys, Escape and the console's key still opening
// the menu and console (each letting go of a held key), and turning the mode off letting go too, while GUI events outside a UI mode reach no script and a
// script that is not CLIENTSIDE neither sets a mode nor reads the cursor; on Windows, with FUA_UI_MODKEYS, Shift, Ctrl and Alt key messages posted to the window
// reach the script on their own, left and right apart, and Alt held when the window loses focus lets go, while without the flag they reach nothing; and online,
// a client's typed character reaches the server's NET script.
//
// usage:  node scenarios/keyui.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { postEngineMessages, WM_ACTIVATEAPP } from "../src/window.mjs";
import { enginePid } from "../src/launch.mjs";
import { FN as KEYFN, KEY, REQUEST_SCRIPT_PUKE, scriptVar, ev, makeLog, lines, post } from "./keyinput.mjs";

export const FN = { ...KEYFN, setUiMode: 24138, uiCursor: 24139 };
export const UI = { off: 0, keys: 1, mouse: 2, modKeys: 4 };
export const KEV = { down: 1, up: 2, repeat: 3, char: 4, move: 5 };
// [Doruk-Aksoy] d_gui.h's EV_GUI_ subtypes, GK_ codes and the engine's mouse keys.
export const EV_GUI = 4;
export const GUI = { keyDown: 1, keyRepeat: 2, keyUp: 3, char: 4, move: 6, lDown: 7, lUp: 8, wheelUp: 16 };
export const GK_ESCAPE = 27;
export const MOUSE1 = 0x100, MWHEELUP = 0x198, GRAVE = 0x29, ESCAPE = 0x01;
// [Doruk-Aksoy] The modifier keys' codes, GKM_ bits, and the Windows messages and virtual keys that carry them.
export const LALT = 0x38, RCTRL = 0x9d, RSHIFT = 0x36;
export const GKM = { shift: 1, ctrl: 2, alt: 4 };
export const WM = { keyDown: 0x100, keyUp: 0x101, sysKeyDown: 0x104, sysKeyUp: 0x105 };
export const VK = { shift: 0x10, control: 0x11, menu: 0x12, clear: 0x0c, insert: 0x2d, numpad5: 0x65 };
// [Doruk-Aksoy] Keys a UI mode takes by their own codes: the numpad's 5 (not the digit row's, 0x06) and Insert, which has no GUI key.
export const KP5 = 0x4c, INSERT = 0xd2, CHAR_5 = 0x35;
// [Doruk-Aksoy] A coordinate past any screen, which reads as the far edge.
export const FAR = 30000;
export const ONE = 65536;
export const SCRIPTS = { watch: 1, ui: 2, cursor: 3, server: 4, got: 5 };
export const STRINGS = ["kev", " ", "ui", "cur", "srv", "got"];
const log = makeLog(STRINGS);

// [Doruk-Aksoy] OPEN and CLIENTSIDE: every tic, a "kev type key x y mods" line for each event, and each typed character sent to script 5 with RequestScriptPuke.
export const watchScript = (at) => new AcsScript()
  .label("tic").emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0)
  .label("ev").emit(...scriptVar(0), ...callFunc(FN.count, []), PCD.LT).jump(PCD.IFNOTGOTO, "wait")
  .emit(...log("kev", [ev(0), ev(1), ev(2), ev(3), ev(4)]))
  .emit(...ev(0), PCD.PUSHNUMBER, KEV.char, PCD.EQ).jump(PCD.IFNOTGOTO, "next")
  .emit(...callFunc(REQUEST_SCRIPT_PUKE, [SCRIPTS.got, ev(1)]), PCD.DROP)
  .label("next").emit(PCD.INCSCRIPTVAR, 0).jump(PCD.GOTO, "ev")
  .label("wait").emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "tic")
  .words(at);

// [Doruk-Aksoy] CLIENTSIDE, argument flags: sets the UI mode and logs "ui mode-before".
export const uiScript = () => [...log("ui", [callFunc(FN.setUiMode, [scriptVar(0)])]), PCD.TERMINATE];

// [Doruk-Aksoy] CLIENTSIDE: "cur x y held-J".
export const cursorScript = () => [...log("cur", [callFunc(FN.uiCursor, [0]), callFunc(FN.uiCursor, [1]), callFunc(FN.held, [KEY.j])]), PCD.TERMINATE];

// [Doruk-Aksoy] Not CLIENTSIDE: "srv mode-before cursor-x", both 0 when such a script may not use a UI mode.
export const serverScript = () => [...log("srv", [callFunc(FN.setUiMode, [UI.keys]), callFunc(FN.uiCursor, [0])]), PCD.TERMINATE];

// [Doruk-Aksoy] NET, so RequestScriptPuke may run it: "got character".
export const gotScript = () => [...log("got", [scriptVar(0)]), PCD.TERMINATE];

export function buildKeyUiPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  const scripts = [
    { code: watchScript, number: SCRIPTS.watch, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE },
    { code: uiScript(), number: SCRIPTS.ui, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1 },
    { code: cursorScript(), number: SCRIPTS.cursor, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { code: serverScript(), number: SCRIPTS.server, type: SCRIPT.CLOSED, flags: SCRIPTF.NET },
    { code: gotScript(), number: SCRIPTS.got, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, args: 1 },
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) }]);
}

const J = KEY.j, CHAR_J = "j".charCodeAt(0), CHAR_K = "k".charCodeAt(0);
const kev = (type, key, x, y, mods = 0) => `${type} ${key} ${x} ${y} ${mods}`;

// [Doruk-Aksoy] The events offline, in order (see judgeLaunch); none from the GUI keys sent outside a UI mode.
export const OFFLINE_EVENTS = [
  kev(KEV.move, 0, 0, ONE), kev(KEV.down, J, 0, ONE), kev(KEV.char, CHAR_J, 0, ONE), kev(KEV.repeat, J, 0, ONE), kev(KEV.up, J, 0, ONE),
  kev(KEV.move, 0, ONE, 0), kev(KEV.down, MOUSE1, ONE, 0, GKM.ctrl), kev(KEV.up, MOUSE1, ONE, 0), kev(KEV.down, MWHEELUP, ONE, 0), kev(KEV.up, MWHEELUP, ONE, 0),
  // [Doruk-Aksoy] The menu and console taking the keyboard let go of every held key, their own included, lowest code first.
  kev(KEV.down, J, ONE, 0), kev(KEV.down, ESCAPE, ONE, 0), kev(KEV.up, ESCAPE, ONE, 0), kev(KEV.up, J, ONE, 0),
  kev(KEV.down, J, ONE, 0), kev(KEV.down, GRAVE, ONE, 0), kev(KEV.up, J, ONE, 0), kev(KEV.up, GRAVE, ONE, 0),
  kev(KEV.down, J, ONE, 0), kev(KEV.up, J, ONE, 0),
];

// [Doruk-Aksoy] The events from the modifier keys posted to the window (see modifierKeys): with the flag only, the bit set on each down and clear on its up, and Alt let go as focus leaves.
export const MODKEY_EVENTS = [
  kev(KEV.down, LALT, ONE, 0, GKM.alt), kev(KEV.up, LALT, ONE, 0),
  kev(KEV.down, RCTRL, ONE, 0, GKM.ctrl), kev(KEV.up, RCTRL, ONE, 0),
  kev(KEV.down, RSHIFT, ONE, 0, GKM.shift), kev(KEV.up, RSHIFT, ONE, 0),
  // [Doruk-Aksoy] Num Lock on types its 5 as well; as VK_CLEAR, with Num Lock off, it types nothing.
  kev(KEV.down, KP5, ONE, 0), kev(KEV.char, CHAR_5, ONE, 0), kev(KEV.up, KP5, ONE, 0),
  kev(KEV.down, KP5, ONE, 0), kev(KEV.up, KP5, ONE, 0),
  kev(KEV.down, INSERT, ONE, 0), kev(KEV.up, INSERT, ONE, 0),
  kev(KEV.down, LALT, ONE, 0, GKM.alt), kev(KEV.up, LALT, ONE, 0),
];
// [Doruk-Aksoy] The mode before each of modifierKeys' calls: a second call with the flag reads it back, as a script tells a build that has it.
export const MODKEY_MODES = [UI.off, UI.keys, UI.keys | UI.modKeys, UI.keys | UI.modKeys].map(String);

// [Doruk-Aksoy] What is wrong offline, from the console's output; osKeys when the modifier keys were posted to the window, on Windows.
export function offlineFaults(text, osKeys = false) {
  const faults = [];
  const want = (what, got, expected) => { if (JSON.stringify(got) !== JSON.stringify(expected)) faults.push(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(expected)}`); };
  want("the CLIENTSIDE script's events", lines(text, "kev"), osKeys ? [...OFFLINE_EVENTS, ...MODKEY_EVENTS] : OFFLINE_EVENTS);
  want("the UI mode before each call", lines(text, "ui"), [String(UI.off), String(UI.keys | UI.mouse), ...(osKeys ? MODKEY_MODES : [])]);
  want("the cursor and held J", lines(text, "cur"), [`0 ${ONE} 1`]);
  want("a script that is not CLIENTSIDE", lines(text, "srv"), ["0 0"]);
  want("what RequestScriptPuke sent", lines(text, "got"), osKeys ? [String(CHAR_J), String(CHAR_5)] : [String(CHAR_J)]);
  return faults;
}

const OFFLINE_PASSED = "a CLIENTSIDE script in a UI mode got GUI keys as key codes, typing, repeats, the cursor, mouse buttons and the wheel with their modifiers; Escape and the console's key still opened the menu and console; GUI keys outside the mode and a script that is not CLIENTSIDE got nothing";
const MODKEYS_PASSED = "; with FUA_UI_MODKEYS, Shift, Ctrl and Alt posted to the window reached it on their own, left and right apart, the numpad's 5 (Num Lock on and off) and Insert came by their own codes, and losing focus let go of Alt";

const gui = (c, subtype, data1, data2 = 0) => post(c, EV_GUI, subtype, data1, data2);

// [Doruk-Aksoy] A key message as Windows sends it ([message, virtual key, lParam]): one press, the scan code, the extended bit, Alt's context bit with a system key, and an up's previous-state and transition bits.
export function keyMessage(vk, scan, { up = false, extended = false, sys = false } = {}) {
  const message = sys ? (up ? WM.sysKeyUp : WM.sysKeyDown) : (up ? WM.keyUp : WM.keyDown);
  return [message, vk, 1 + scan * 0x10000 + (extended ? 0x1000000 : 0) + (sys ? 0x20000000 : 0) + (up ? 0xc0000000 : 0)];
}

const press = (vk, scan, opts = {}) => [keyMessage(vk, scan, opts), keyMessage(vk, scan, { ...opts, up: true })];

// [Doruk-Aksoy] Windows only: Alt pressed with UI mode's keys alone, then with FUA_UI_MODKEYS Alt, right Ctrl and right Shift pressed, and Alt held as the window loses focus; the faults where the window took no message.
export async function modifierKeys(c, inst, puke) {
  const pid = enginePid(inst);
  const posted = [];
  const send = async (messages, opts) => { posted.push(postEngineMessages(pid, messages, opts) === messages.length); await cap.waitTics(c, 5); };
  await cap.exec(c, "i_pauseinbackground 0");
  await puke(SCRIPTS.ui, UI.keys);
  await send(press(VK.menu, LALT, { sys: true }), { gameOnly: true });
  await puke(SCRIPTS.ui, UI.keys | UI.modKeys);
  await puke(SCRIPTS.ui, UI.keys | UI.modKeys);
  await send(press(VK.menu, LALT, { sys: true }), { gameOnly: true });
  await send(press(VK.control, 0x1d, { extended: true }), { gameOnly: true });
  await send(press(VK.shift, RSHIFT), { gameOnly: true });
  await send(press(VK.numpad5, KP5), { gameOnly: true });
  await send(press(VK.clear, KP5), { gameOnly: true });
  await send(press(VK.insert, 0x52, { extended: true }), { gameOnly: true });
  await send([keyMessage(VK.menu, LALT, { sys: true })], { gameOnly: true });
  await send([[WM_ACTIVATEAPP, 0, 0]], { gameOnly: true });
  await send([[WM_ACTIVATEAPP, 1, 0]], { gameOnly: true });
  await puke(SCRIPTS.ui, UI.off);
  return posted.every(Boolean) ? [] : ["the game window did not take every message posted to it"];
}

// [Doruk-Aksoy] A menu or the console holds the game still, so it stays up for real time before `close` runs.
async function opensAndCloses(c, close) {
  await cap.sleep(400);
  await cap.exec(c, close, { quietMs: 60 });
  await cap.waitTics(c, 3);
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  await cap.exec(c, "bind grave toggleconsole");
  const heard = cap.listen(c);
  const puke = async (...args) => { await cap.exec(c, `puke ${args.join(" ")}`, { quietMs: 60 }); await cap.waitTics(c, 3); };
  await puke(SCRIPTS.server);
  await gui(c, GUI.keyDown, "J".charCodeAt(0));
  await gui(c, GUI.keyUp, "J".charCodeAt(0));
  await puke(SCRIPTS.ui, UI.keys | UI.mouse);
  await gui(c, GUI.move, 0, FAR);
  await gui(c, GUI.keyDown, "J".charCodeAt(0));
  await gui(c, GUI.char, CHAR_J);
  await gui(c, GUI.keyRepeat, "J".charCodeAt(0));
  await puke(SCRIPTS.cursor);
  await gui(c, GUI.keyUp, "J".charCodeAt(0));
  await gui(c, GUI.move, FAR, 0);
  // [Doruk-Aksoy] With Ctrl down, as the bridge's data3 carries it.
  await c.rpc("input.event", { evtype: EV_GUI, subtype: GUI.lDown, data1: FAR, data2: 0, data3: GKM.ctrl });
  await cap.waitTics(c, 3);
  await gui(c, GUI.lUp, FAR, 0);
  await gui(c, GUI.wheelUp, 0);
  await gui(c, GUI.keyDown, "J".charCodeAt(0));
  await gui(c, GUI.keyDown, GK_ESCAPE);
  await opensAndCloses(c, "closemenu");
  await gui(c, GUI.keyDown, "J".charCodeAt(0));
  await gui(c, GUI.keyDown, "`".charCodeAt(0));
  await opensAndCloses(c, "toggleconsole");
  await gui(c, GUI.keyDown, "J".charCodeAt(0));
  await puke(SCRIPTS.ui, UI.off);
  await gui(c, GUI.keyDown, "K".charCodeAt(0));
  await gui(c, GUI.char, CHAR_K);
  const osKeys = process.platform === "win32";
  const posting = osKeys ? await modifierKeys(c, inst, puke) : [];
  heard.off();
  return result(label, [...posting, ...offlineFaults(heard.text(), osKeys)], osKeys ? OFFLINE_PASSED + MODKEYS_PASSED : OFFLINE_PASSED);
}

// [Doruk-Aksoy] What is wrong online: the client's and the server's output.
export function onlineFaults(client, server) {
  const faults = [];
  const want = (what, got, expected) => { if (JSON.stringify(got) !== JSON.stringify(expected)) faults.push(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(expected)}`); };
  want("the client's events", lines(client, "kev").map((l) => l.split(" ").slice(0, 2).join(" ")), [`${KEV.char} ${CHAR_K}`]);
  want("what the server's NET script got", lines(server, "got"), [String(CHAR_K)]);
  if (lines(server, "kev").length) faults.push("the server logged key events, which it has none of");
  return faults;
}

const ONLINE_PASSED = "a client's CLIENTSIDE script in a UI mode got a typed character and sent it to the server's NET script";

export async function judgeNetplay(set, label) {
  const sc = set.server.c, c = set.clients[0].c;
  await cap.waitTics(sc, 35);
  const fromClient = cap.listen(c), fromServer = cap.listen(sc);
  await cap.exec(c, `puke ${SCRIPTS.ui} ${UI.keys}`, { quietMs: 60 });
  await cap.waitTics(sc, 3);
  await gui(c, GUI.char, CHAR_K);
  await cap.waitTics(sc, 10);
  await cap.exec(c, `puke ${SCRIPTS.ui} ${UI.off}`, { quietMs: 60 });
  await cap.waitTics(sc, 3);
  fromClient.off();
  fromServer.off();
  return result(label, onlineFaults(fromClient.text(), fromServer.text()), ONLINE_PASSED);
}

export const CONFIGS = onSnapshots([{ name: "lan", players: 1, observers: 0 }]);
// [Doruk-Aksoy] The window takes the key messages modifierKeys posts, still hidden and never focused.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE }, windowMessages: true }];

runScenarioIfMain(import.meta.url, () => ({ name: "keyui", wad: buildKeyUiPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
