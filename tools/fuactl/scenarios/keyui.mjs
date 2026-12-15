// [Doruk-Aksoy] fua_ UI mode (features/acs-keyinput): exit 0 when, offline, a CLIENTSIDE script in a UI mode gets GUI keys as their key codes, typed characters,
// repeats, the cursor as screen fractions on every event and from fua_UiCursor, mouse buttons and the wheel as keys, Escape and the console's key still opening
// the menu and console (each letting go of a held key), and turning the mode off letting go too, while GUI events outside a UI mode reach no script and a
// script that is not CLIENTSIDE neither sets a mode nor reads the cursor; and online, a client's typed character reaches the server's NET script.
//
// usage:  node scenarios/keyui.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { FN as KEYFN, KEY, REQUEST_SCRIPT_PUKE, scriptVar, ev, makeLog, lines, post } from "./keyinput.mjs";

export const FN = { ...KEYFN, setUiMode: 24138, uiCursor: 24139 };
export const UI = { off: 0, keys: 1, mouse: 2 };
export const KEV = { down: 1, up: 2, repeat: 3, char: 4, move: 5 };
// [Doruk-Aksoy] d_gui.h's EV_GUI_ subtypes, GK_ codes and the engine's mouse keys.
export const EV_GUI = 4;
export const GUI = { keyDown: 1, keyRepeat: 2, keyUp: 3, char: 4, move: 6, lDown: 7, lUp: 8, wheelUp: 16 };
export const GK_ESCAPE = 27;
export const MOUSE1 = 0x100, MWHEELUP = 0x198, GRAVE = 0x29, ESCAPE = 0x01;
// [Doruk-Aksoy] A coordinate past any screen, which reads as the far edge.
export const FAR = 30000;
export const ONE = 65536;
export const SCRIPTS = { watch: 1, ui: 2, cursor: 3, server: 4, got: 5 };
export const STRINGS = ["kev", " ", "ui", "cur", "srv", "got"];
const log = makeLog(STRINGS);

// [Doruk-Aksoy] OPEN and CLIENTSIDE: every tic, a "kev type key x y" line for each event, and each typed character sent to script 5 with RequestScriptPuke.
export const watchScript = (at) => new AcsScript()
  .label("tic").emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0)
  .label("ev").emit(...scriptVar(0), ...callFunc(FN.count, []), PCD.LT).jump(PCD.IFNOTGOTO, "wait")
  .emit(...log("kev", [ev(0), ev(1), ev(2), ev(3)]))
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
const kev = (type, key, x, y) => `${type} ${key} ${x} ${y}`;

// [Doruk-Aksoy] The events offline, in order (see judgeLaunch); none from the GUI keys sent outside a UI mode.
export const OFFLINE_EVENTS = [
  kev(KEV.move, 0, 0, ONE), kev(KEV.down, J, 0, ONE), kev(KEV.char, CHAR_J, 0, ONE), kev(KEV.repeat, J, 0, ONE), kev(KEV.up, J, 0, ONE),
  kev(KEV.move, 0, ONE, 0), kev(KEV.down, MOUSE1, ONE, 0), kev(KEV.up, MOUSE1, ONE, 0), kev(KEV.down, MWHEELUP, ONE, 0), kev(KEV.up, MWHEELUP, ONE, 0),
  // [Doruk-Aksoy] The menu and console taking the keyboard let go of every held key, their own included, lowest code first.
  kev(KEV.down, J, ONE, 0), kev(KEV.down, ESCAPE, ONE, 0), kev(KEV.up, ESCAPE, ONE, 0), kev(KEV.up, J, ONE, 0),
  kev(KEV.down, J, ONE, 0), kev(KEV.down, GRAVE, ONE, 0), kev(KEV.up, J, ONE, 0), kev(KEV.up, GRAVE, ONE, 0),
  kev(KEV.down, J, ONE, 0), kev(KEV.up, J, ONE, 0),
];

// [Doruk-Aksoy] What is wrong offline, from the console's output.
export function offlineFaults(text) {
  const faults = [];
  const want = (what, got, expected) => { if (JSON.stringify(got) !== JSON.stringify(expected)) faults.push(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(expected)}`); };
  want("the CLIENTSIDE script's events", lines(text, "kev"), OFFLINE_EVENTS);
  want("the UI mode before each call", lines(text, "ui"), [String(UI.off), String(UI.keys | UI.mouse)]);
  want("the cursor and held J", lines(text, "cur"), [`0 ${ONE} 1`]);
  want("a script that is not CLIENTSIDE", lines(text, "srv"), ["0 0"]);
  want("what RequestScriptPuke sent", lines(text, "got"), [String(CHAR_J)]);
  return faults;
}

const OFFLINE_PASSED = "a CLIENTSIDE script in a UI mode got GUI keys as key codes, typing, repeats, the cursor, mouse buttons and the wheel; Escape and the console's key still opened the menu and console; GUI keys outside the mode and a script that is not CLIENTSIDE got nothing";

const gui = (c, subtype, data1, data2 = 0) => post(c, EV_GUI, subtype, data1, data2);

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
  await gui(c, GUI.lDown, FAR, 0);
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
  heard.off();
  return result(label, offlineFaults(heard.text()), OFFLINE_PASSED);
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
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "keyui", wad: buildKeyUiPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
