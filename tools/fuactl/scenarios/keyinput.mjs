// [Doruk-Aksoy] fua_ key input (features/acs-keyinput): exit 0 when, offline, a CLIENTSIDE script sees each key going down and up in order, which keys are held,
// key names and bound keys, a key sent on with RequestScriptPuke, captured keys kept from their binding (all keys, then only listed ones), and a menu letting
// go of a held key, while a script that is not CLIENTSIDE reads 0; and online, a client's CLIENTSIDE script reads its own keys, its RequestScriptPuke reaches
// the server's NET script, and the server's own script reads 0.
//
// usage:  node scenarios/keyinput.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, AcsScript, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";

export const FN = { count: 24130, event: 24131, held: 24132, captureKeys: 24133, captureKey: 24134, name: 24135, fromName: 24136, forCommand: 24137 };
export const REQUEST_SCRIPT_PUKE = 122;
// [Doruk-Aksoy] DIK codes (doomdef.h) of keys no default binding takes.
export const KEY = { j: 0x24, k: 0x25, l: 0x26 };
export const EV_KEYDOWN = 1, EV_KEYUP = 2;
export const CAPTURE = { pass: 0, listed: 1, all: 2 };
export const FLAG = "zx_ki_flag";
export const BIND = `toggle ${FLAG}`;
export const SCRIPTS = { watch: 1, held: 2, capture: 3, server: 4, got: 5 };
export const STRINGS = ["kev", " ", "held", "srv", "cap", "got", "j", BIND];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));

export const scriptVar = (i) => [PCD.PUSHSCRIPTVAR, i];
// [Doruk-Aksoy] Field `field` of the event script variable 0 indexes.
export const ev = (field) => callFunc(FN.event, [scriptVar(0), field]);
// [Doruk-Aksoy] A logger over a string table holding the tags and " ": the tag, then each value after a space, a value given as { str } printed as the string it leaves.
export const makeLog = (strings) => (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, strings.indexOf(tag), PCD.PRINTSTRING,
  ...values.flatMap((v) => [PCD.PUSHNUMBER, strings.indexOf(" "), PCD.PRINTSTRING, ...(v.str || v), v.str ? PCD.PRINTSTRING : PCD.PRINTNUMBER]), PCD.ENDLOG];
const log = makeLog(STRINGS);

// [Doruk-Aksoy] OPEN and CLIENTSIDE: every tic, a "kev type key" line for each event, and K going down sent to script 5 with RequestScriptPuke.
export const watchScript = (at) => new AcsScript()
  .label("tic").emit(PCD.PUSHNUMBER, 0, PCD.ASSIGNSCRIPTVAR, 0)
  .label("ev").emit(...scriptVar(0), ...callFunc(FN.count, []), PCD.LT).jump(PCD.IFNOTGOTO, "wait")
  .emit(...log("kev", [ev(0), ev(1)]))
  .emit(...ev(0), PCD.PUSHNUMBER, EV_KEYDOWN, PCD.EQ).jump(PCD.IFNOTGOTO, "next")
  .emit(...ev(1), PCD.PUSHNUMBER, KEY.k, PCD.EQ).jump(PCD.IFNOTGOTO, "next")
  .emit(...callFunc(REQUEST_SCRIPT_PUKE, [SCRIPTS.got, KEY.k]), PCD.DROP)
  .label("next").emit(PCD.INCSCRIPTVAR, 0).jump(PCD.GOTO, "ev")
  .label("wait").emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "tic")
  .words(at);

// [Doruk-Aksoy] CLIENTSIDE: "held J K key-of-j key-bound-to-BIND name-of-J".
export const heldScript = () => [...log("held", [callFunc(FN.held, [KEY.j]), callFunc(FN.held, [KEY.k]), callFunc(FN.fromName, [S.j]),
  callFunc(FN.forCommand, [S[BIND]]), { str: callFunc(FN.name, [KEY.j]) }]), PCD.TERMINATE];

// [Doruk-Aksoy] CLIENTSIDE, arguments mode and key: sets the mode, lists the key when it is not 0, and logs "cap mode-before".
export const captureScript = (at) => new AcsScript()
  .emit(...callFunc(FN.captureKeys, [scriptVar(0)]), PCD.ASSIGNSCRIPTVAR, 2, ...scriptVar(1)).jump(PCD.IFNOTGOTO, "log")
  .emit(...callFunc(FN.captureKey, [scriptVar(1), 1]), PCD.DROP)
  .label("log").emit(...log("cap", [scriptVar(2)]), PCD.TERMINATE)
  .words(at);

// [Doruk-Aksoy] Not CLIENTSIDE: "srv count held-J capture-before", all 0 when such a script may not read keys.
export const serverScript = () => [...log("srv", [callFunc(FN.count, []), callFunc(FN.held, [KEY.j]), callFunc(FN.captureKeys, [CAPTURE.all])]), PCD.TERMINATE];

// [Doruk-Aksoy] NET, so RequestScriptPuke may run it: "got key".
export const gotScript = () => [...log("got", [scriptVar(0)]), PCD.TERMINATE];

export function buildKeyInputPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  const scripts = [
    { code: watchScript, number: SCRIPTS.watch, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE },
    { code: heldScript(), number: SCRIPTS.held, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { code: captureScript, number: SCRIPTS.capture, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 2 },
    { code: serverScript(), number: SCRIPTS.server, type: SCRIPT.CLOSED, flags: SCRIPTF.NET },
    { code: gotScript(), number: SCRIPTS.got, type: SCRIPT.CLOSED, flags: SCRIPTF.NET, args: 1 },
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) },
    { name: "cvarinfo.txt", data: `user bool ${FLAG} = false;\n` }]);
}

// [Doruk-Aksoy] Each logged line with `tag`, its fields after the tag.
export function lines(text, tag) {
  return [...String(text ?? "").matchAll(new RegExp(`(?:^|\\n)${tag}((?: \\S+)+)`, "g"))].map((m) => m[1].trim());
}

const press = (key) => [[EV_KEYDOWN, key], [EV_KEYUP, key]];
const kev = (pairs) => pairs.map(([t, k]) => `${t} ${k}`);
const HELD_J = `1 0 ${KEY.j} ${KEY.l} j`, HELD_NONE = `0 0 ${KEY.j} ${KEY.l} j`;

// [Doruk-Aksoy] The events offline, in order: J, K, J for the other script, L unbound-capture-listed-checks, then J held into the menu and let go by it.
export const OFFLINE_EVENTS = kev([...press(KEY.j), ...press(KEY.k), ...press(KEY.j), ...press(KEY.l), ...press(KEY.l), ...press(KEY.l), [EV_KEYDOWN, KEY.j], [EV_KEYUP, KEY.j]]);
export const OFFLINE_HELD = [HELD_J, HELD_NONE, HELD_J, HELD_NONE];

// [Doruk-Aksoy] What is wrong offline: `text` the console's output, `flags` the binding's cvar after each L press.
export function offlineFaults(text, flags) {
  const faults = [];
  const want = (what, got, expected) => { if (JSON.stringify(got) !== JSON.stringify(expected)) faults.push(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(expected)}`); };
  want("the CLIENTSIDE script's events", lines(text, "kev"), OFFLINE_EVENTS);
  want("held keys, names and the bound key", lines(text, "held"), OFFLINE_HELD);
  want("what RequestScriptPuke sent", lines(text, "got"), [String(KEY.k)]);
  want("a script that is not CLIENTSIDE", lines(text, "srv"), ["0 0 0"]);
  want("the capture mode before each call", lines(text, "cap"), [String(CAPTURE.pass), String(CAPTURE.all), String(CAPTURE.listed)]);
  // [Doruk-Aksoy] Uncaptured L toggles the flag on, captured-all L leaves it, and L unlisted under listed capture toggles it off.
  want("the binding's flag after each L", flags, [true, true, false]);
  if (!/only in CLIENTSIDE scripts/.test(String(text))) faults.push("no warning for the script that is not CLIENTSIDE");
  return faults;
}

const OFFLINE_PASSED = "a CLIENTSIDE script saw each key in order and the held ones, sent K on with RequestScriptPuke, captured L from its binding (all, then listed), and a menu let go of J; a script that is not CLIENTSIDE read 0";

// [Doruk-Aksoy] One event posted on `c`, then `tics` of the game.
export async function post(c, evtype, subtype, data1, data2 = 0, tics = 3) {
  await c.rpc("input.event", { evtype, subtype, data1, data2 });
  await cap.waitTics(c, tics);
}

const key = (c, type, k) => post(c, type, 0, k);

// [Doruk-Aksoy] A key pressed and let go.
export async function tap(c, k) {
  await key(c, EV_KEYDOWN, k);
  await key(c, EV_KEYUP, k);
}

const flagOf = async (c) => /is "true"/.test(await cap.exec(c, FLAG));

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  await cap.exec(c, `bind l "${BIND}"`);
  const heard = cap.listen(c);
  const puke = async (...args) => { await cap.exec(c, `puke ${args.join(" ")}`, { quietMs: 60 }); await cap.waitTics(c, 3); };
  await key(c, EV_KEYDOWN, KEY.j);
  await puke(SCRIPTS.held);
  await key(c, EV_KEYUP, KEY.j);
  await puke(SCRIPTS.held);
  await tap(c, KEY.k);
  await key(c, EV_KEYDOWN, KEY.j);
  await puke(SCRIPTS.server);
  await key(c, EV_KEYUP, KEY.j);
  const flags = [];
  await tap(c, KEY.l);
  flags.push(await flagOf(c));
  await puke(SCRIPTS.capture, CAPTURE.all, 0);
  await tap(c, KEY.l);
  flags.push(await flagOf(c));
  await puke(SCRIPTS.capture, CAPTURE.listed, KEY.k);
  await tap(c, KEY.l);
  flags.push(await flagOf(c));
  await puke(SCRIPTS.capture, CAPTURE.pass, 0);
  // [Doruk-Aksoy] J held as the menu opens; the paused game counts no tics, so the menu stays up for real time.
  await key(c, EV_KEYDOWN, KEY.j);
  await puke(SCRIPTS.held);
  await cap.exec(c, "menu_main", { quietMs: 60 });
  await cap.sleep(400);
  await cap.exec(c, "closemenu", { quietMs: 60 });
  await cap.waitTics(c, 3);
  await puke(SCRIPTS.held);
  await key(c, EV_KEYUP, KEY.j);
  heard.off();
  return result(label, offlineFaults(heard.text(), flags), OFFLINE_PASSED);
}

// [Doruk-Aksoy] What is wrong online: the client's and the server's output.
export function onlineFaults(client, server) {
  const faults = [];
  const want = (what, got, expected) => { if (JSON.stringify(got) !== JSON.stringify(expected)) faults.push(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(expected)}`); };
  want("the client's events", lines(client, "kev"), kev([...press(KEY.k), [EV_KEYDOWN, KEY.j], [EV_KEYUP, KEY.j]]));
  want("the client's held keys", lines(client, "held"), [HELD_J]);
  want("what the server's NET script got", lines(server, "got"), [String(KEY.k)]);
  want("the server's own script", lines(server, "srv"), ["0 0 0"]);
  if (lines(server, "kev").length) faults.push("the server logged key events, which it has none of");
  return faults;
}

const ONLINE_PASSED = "the client's CLIENTSIDE script read its own keys, its RequestScriptPuke reached the server's NET script, and the server's script read 0";

export async function judgeNetplay(set, label) {
  const sc = set.server.c, c = set.clients[0].c;
  await cap.waitTics(sc, 35);
  await cap.exec(c, `bind l "${BIND}"`);
  const fromClient = cap.listen(c), fromServer = cap.listen(sc);
  await tap(c, KEY.k);
  await cap.waitTics(sc, 10);
  await key(c, EV_KEYDOWN, KEY.j);
  await cap.exec(c, `puke ${SCRIPTS.held}`, { quietMs: 60 });
  await cap.waitTics(sc, 3);
  await key(c, EV_KEYUP, KEY.j);
  await cap.exec(sc, `puke ${SCRIPTS.server}`, { quietMs: 60 });
  await cap.waitTics(sc, 10);
  fromClient.off();
  fromServer.off();
  return result(label, onlineFaults(fromClient.text(), fromServer.text()), ONLINE_PASSED);
}

export const CONFIGS = onSnapshots([{ name: "lan", players: 1, observers: 0 }]);
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];

runScenarioIfMain(import.meta.url, () => ({ name: "keyinput", wad: buildKeyInputPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
