// [Doruk-Aksoy] A script UI mode's system pointer (features/acs-keyinput): exit 0 when, offline, fua_uicursor_speed 2 takes the pointer twice as far as 1 in a FUA_UI_MOUSE mode while an
// engine menu over it and 1 again take it as far as the desktop does, and when, offline and on a client, FUA_UI_POINTER starts the pointer in the middle and moves it while the player keeps
// walking and firing and the view keeps its angle, a mouse button held across the switch comes up once, a captured button reaches the script and not the weapon, the menu and the console over
// the mode give the pointer back and return it, and ending the mode puts the desktop's pointer where it was and lets the mouse turn the view again.
// [Doruk-Aksoy] fua_uipointer's stand-in is the system's pointer here, since a hidden desktop has none and a test must not move the user's; the devices themselves are checked by hand.
//
// usage:  node scenarios/uipointer.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { onSnapshots, result } from "../src/netacs.mjs";
import * as cap from "../src/capture.mjs";
import { postEngineMessages } from "../src/window.mjs";
import { enginePid } from "../src/launch.mjs";
import { scriptVar, makeLog, lines, captureScript, CAPTURE, EV_KEYDOWN, EV_KEYUP } from "./keyinput.mjs";
import { FN, UI as KEYUI, KEV, MOUSE1, watchScript } from "./keyui.mjs";
import { mouseLParam, WM_MOUSEMOVE } from "./menumoverepeat.mjs";

export const UI = { ...KEYUI, pointer: 8 };
export const EV_MOUSE = 3;
export const KEY_W = 0x11, MOUSE2 = 0x101, MOUSE3 = 0x102;
export const HALF = 32768, ONE = 65536;
export const SCRIPTS = { watch: 1, ui: 2, state: 3, capture: 4, got: 5 };
// [Doruk-Aksoy] The first five are the ones watchScript and captureScript log by, in their own tables' order.
export const STRINGS = ["kev", " ", "ui", "st", "cap", "Clip"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const log = makeLog(STRINGS);

// [Doruk-Aksoy] CLIENTSIDE, argument flags: sets the mode and logs "ui mode-before mode-now x y" in that very tic.
export const uiScript = () => [...log("ui", [callFunc(FN.setUiMode, [scriptVar(0)]), callFunc(FN.setUiMode, [scriptVar(0)]),
  callFunc(FN.uiCursor, [0]), callFunc(FN.uiCursor, [1])]), PCD.TERMINATE];

// [Doruk-Aksoy] CLIENTSIDE: "st x y player-y angle clip".
export const stateScript = () => [...log("st", [callFunc(FN.uiCursor, [0]), callFunc(FN.uiCursor, [1]), [PCD.PUSHNUMBER, 0, PCD.GETACTORY],
  [PCD.PUSHNUMBER, 0, PCD.GETACTORANGLE], [PCD.PUSHNUMBER, S.Clip, PCD.CHECKINVENTORY]]), PCD.TERMINATE];

export function buildUiPointerPk3() {
  const m = new UdmfMap();
  // [Doruk-Aksoy] A long hall, so walking all through the test never meets its end.
  m.room(0, 0, 512, 20000, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 128, angle: 90, type: 1 });
  const scripts = [
    { code: watchScript, number: SCRIPTS.watch, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE },
    { code: uiScript(), number: SCRIPTS.ui, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 1 },
    { code: stateScript(), number: SCRIPTS.state, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { code: captureScript, number: SCRIPTS.capture, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE, args: 2 },
  ];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, STRINGS) })) }]);
}

// [Doruk-Aksoy] fua_uipointer's "held x y width height faked", or null.
export function parsePointer(text) {
  const m = /uipointer (\d) (-?\d+) (-?\d+) (\d+) (\d+) (\d)/.exec(String(text ?? ""));
  return m ? { held: Number(m[1]), x: Number(m[2]), y: Number(m[3]), w: Number(m[4]), h: Number(m[5]) } : null;
}

// [Doruk-Aksoy] A logged "st" line's numbers, or null.
export function parseState(line) {
  const n = String(line ?? "").split(" ").map(Number);
  return n.length === 5 && n.every(Number.isFinite) ? { cx: n[0], cy: n[1], y: n[2], angle: n[3], clip: n[4] } : null;
}

// [Doruk-Aksoy] Whether the script's cursor fraction is the window's pixel `at` of `size`, to the pixel the render's own size rounds to.
export const cursorIs = (fraction, at, size) => Math.abs(fraction - (at * ONE) / size) <= (2 * ONE) / size;

const same = (faults, what, got, want) => { if (JSON.stringify(got) !== JSON.stringify(want)) faults.push(`${what}: ${JSON.stringify(got)}, not ${JSON.stringify(want)}`); };
const delta = (a, b) => (a && b ? [b.x - a.x, b.y - a.y] : null);

// [Doruk-Aksoy] The one movement every speed step makes, and the speed steps in order: how far the pointer must go for it.
export const MOVE = [40, 20];
export const SPEED_WANT = { one: [40, 20], two: [80, 40], again: [80, 40], menu: [40, 20], back: [40, 20] };

// [Doruk-Aksoy] What is wrong with the pointer's speed: each step's pointer before and after the same movement, and the script's cursor after it.
export function speedFaults(steps) {
  const faults = [];
  for (const [name, want] of Object.entries(SPEED_WANT)) {
    const s = steps[name] || {};
    same(faults, `the pointer's way, step ${name}`, delta(s.from, s.to), want);
    if (name !== "menu" && s.to && !(s.state && cursorIs(s.state.cx, s.to.x, s.to.w) && cursorIs(s.state.cy, s.to.y, s.to.h)))
      faults.push(`the script's cursor, step ${name}: ${JSON.stringify(s.state)}, not at ${s.to.x},${s.to.y} of ${s.to.w}x${s.to.h}`);
  }
  return faults;
}

// [Doruk-Aksoy] What is wrong with FUA_UI_POINTER, from holdSteps' readings.
export function holdFaults(r) {
  const faults = [];
  const st = (name) => r[name]?.state || {}, pt = (name) => r[name]?.pointer || {};
  const middle = (p) => [p.held, p.x, p.y], want = (p) => [1, p.w >> 1, p.h >> 1];
  same(faults, "the mode turned on, read back and started", r.modeOn, `0 ${UI.pointer} ${HALF} ${HALF}`);
  same(faults, "the pointer as the mode starts", middle(pt("on")), want(pt("on")));
  same(faults, "the pointer's way in the mode", delta(pt("on"), pt("moved")), [100, -50]);
  if (!cursorIs(st("moved").cx, pt("moved").x, pt("moved").w) || !cursorIs(st("moved").cy, pt("moved").y, pt("moved").h))
    faults.push(`the script's cursor in the mode: ${JSON.stringify(st("moved"))}, not at ${pt("moved").x},${pt("moved").y}`);
  same(faults, "the pointer past the window's corner", [pt("corner").x, pt("corner").y], [pt("corner").w - 1, 0]);
  if (!(st("moved").y > st("on").y && st("on").y > st("before").y)) faults.push(`the player's walk: ${[st("before").y, st("on").y, st("moved").y]}, not onward`);
  if (!(st("moved").clip < st("on").clip)) faults.push(`the player's fire in the mode: ${st("on").clip} to ${st("moved").clip} bullets, not fewer`);
  same(faults, "the view's angle through the mode", [st("on").angle, st("moved").angle, st("corner").angle, st("off").angle], Array(4).fill(st("before").angle));
  same(faults, "the bullets once fire was let go", st("quiet").clip, st("released").clip);
  same(faults, "the bullets after a captured click", st("captured").clip, st("quiet").clip);
  same(faults, "the mouse buttons' events", r.buttons, [`${KEV.down} ${MOUSE1}`, `${KEV.down} ${MOUSE2}`, `${KEV.up} ${MOUSE1}`, `${KEV.down} ${MOUSE1}`, `${KEV.up} ${MOUSE1}`, `${KEV.up} ${MOUSE2}`]);
  for (const over of ["menu", "console"]) {
    same(faults, `the pointer under the ${over}`, [pt(over).held, pt(over).x, pt(over).y], [0, r.desk.x, r.desk.y]);
    same(faults, `the pointer after the ${over}`, [pt(`${over}After`).held, pt(`${over}After`).x, pt(`${over}After`).y], [1, pt("corner").x, pt("corner").y]);
  }
  same(faults, "the pointer once the mode ended", [pt("off").held, pt("off").x, pt("off").y], [0, r.desk.x, r.desk.y]);
  if (st("turned").angle === st("off").angle) faults.push("the mouse turned no view after the mode");
  same(faults, "the view's angle in a keys only mode", st("typing").angle, st("turned").angle);
  same(faults, "the pointer of a second mode", middle(pt("second")), want(pt("second")));
  same(faults, "the mode with use_mouse 0", r.mouseless?.split(" ").slice(0, 2).join(" "), "0 0");
  same(faults, "the mode asked for with the keys", r.withKeys, `${UI.keys | UI.mouse}`);
  return faults;
}

const SPEED_PASSED = "at fua_uicursor_speed 2 the pointer and the script's cursor went twice as far as at 1, and as far as the desktop's in an engine menu and at 1 again; ";
const HOLD_PASSED = "FUA_UI_POINTER started the pointer in the middle and kept it in the window while the player walked and fired on and the view held still, a button held across the switch came up once, a captured click fired nothing, the menu and console gave the pointer back and returned it, ending the mode put it where it was, and a keys only mode held the view too";

// [Doruk-Aksoy] The tools both passes drive a machine with.
function hands(c) {
  const heard = cap.listen(c);
  const command = (text) => cap.exec(c, text, { quietMs: 60 });
  const event = (args, tics = 3) => c.rpc("input.event", args).then(() => cap.waitTics(c, tics));
  const puke = async (...args) => { await command(`puke ${args.join(" ")}`); await cap.waitTics(c, 3); };
  const pointer = async () => parsePointer(await command("fua_uipointer"));
  const state = async () => { await puke(SCRIPTS.state); return parseState(lines(heard.text(), "st").at(-1)); };
  return { heard, command, event, puke, pointer, state, key: (k, up = false) => event({ evtype: up ? EV_KEYUP : EV_KEYDOWN, data1: k }),
    read: async () => ({ pointer: await pointer(), state: await state() }),
    move: async (x, y) => { await command(`fua_uipointer move ${x} ${y}`); await cap.waitTics(c, 3); },
    // [Doruk-Aksoy] What a mouse posts while the game holds it, which turns the view.
    turn: () => event({ evtype: EV_MOUSE, x: 200, y: 0 }) };
}

// [Doruk-Aksoy] A menu or the console holds a lone game still, so it is judged in real time.
async function under(h, open, close) {
  await h.command(open);
  await cap.sleep(400);
  const pointer = await h.pointer();
  await h.command(close);
  await cap.sleep(400);
  return { pointer };
}

// [Doruk-Aksoy] FUA_UI_POINTER from a walking, firing player's hands: every reading holdFaults judges.
export async function holdSteps(c) {
  const h = hands(c), r = {};
  for (const text of ["bind w +forward", "bind mouse1 +attack", "unbind mouse2", "unbind mouse3", "give Clip 200", "fua_uipointer fake 1"]) await h.command(text);
  await h.move(30, 40);
  r.desk = await h.pointer();
  await h.key(KEY_W);
  await h.key(MOUSE1);
  await h.key(MOUSE2);
  await cap.waitTics(c, 20);
  r.before = { state: await h.state() };
  await h.puke(SCRIPTS.ui, UI.pointer);
  r.modeOn = lines(h.heard.text(), "ui").at(-1);
  r.on = await h.read();
  await h.turn();
  await h.move(100, -50);
  await cap.waitTics(c, 20);
  r.moved = await h.read();
  await h.move(30000, -30000);
  await h.turn();
  r.corner = await h.read();
  await h.key(MOUSE1, true);
  // [Doruk-Aksoy] The pistol finishes the shot it was in.
  await cap.waitTics(c, 25);
  r.released = { state: await h.state() };
  await cap.waitTics(c, 25);
  r.quiet = { state: await h.state() };
  await h.puke(SCRIPTS.capture, CAPTURE.listed, MOUSE1);
  await h.key(MOUSE1);
  await cap.waitTics(c, 20);
  await h.key(MOUSE1, true);
  r.captured = { state: await h.state() };
  await h.puke(SCRIPTS.capture, CAPTURE.pass, 0);
  await h.key(MOUSE2, true);
  r.menu = await under(h, "openmenu OptionsMenu", "closemenu");
  r.menuAfter = { pointer: await h.pointer() };
  r.console = await under(h, "toggleconsole", "toggleconsole");
  r.consoleAfter = { pointer: await h.pointer() };
  await h.puke(SCRIPTS.ui, UI.off);
  r.off = await h.read();
  await h.turn();
  r.turned = { state: await h.state() };
  // [Doruk-Aksoy] A mode of the keys alone holds the view as well, though it shows no pointer.
  await h.puke(SCRIPTS.ui, UI.keys);
  await h.turn();
  r.typing = { state: await h.state() };
  await h.puke(SCRIPTS.ui, UI.off);
  await h.puke(SCRIPTS.ui, UI.pointer);
  r.second = await h.read();
  await h.puke(SCRIPTS.ui, UI.pointer | UI.mouse);
  await h.puke(SCRIPTS.ui, UI.off);
  r.withKeys = lines(h.heard.text(), "ui").at(-1)?.split(" ")[0];
  await h.key(KEY_W, true);
  await h.command("fua_uipointer fake 0");
  // [Doruk-Aksoy] A player without the mouse has no pointer to move, so the script must hear that the mode was not taken.
  await h.command("use_mouse 0");
  await cap.waitTics(c, 5);
  await h.puke(SCRIPTS.ui, UI.pointer);
  r.mouseless = lines(h.heard.text(), "ui").at(-1);
  await h.puke(SCRIPTS.ui, UI.off);
  await h.command("use_mouse 1");
  h.heard.off();
  r.buttons = lines(h.heard.text(), "kev").map((l) => l.split(" ").slice(0, 2).join(" ")).filter((l) => [MOUSE1, MOUSE2].includes(Number(l.split(" ")[1])));
  return r;
}

// [Doruk-Aksoy] Windows only: the same movement of the pointer, told to the window as Windows tells it, at each speed and under an engine menu.
export async function speedSteps(c, inst) {
  const h = hands(c), steps = {}, pid = enginePid(inst);
  // [Doruk-Aksoy] A real move reaches the window as a message at the pointer's new place.
  const told = async () => { const p = await h.pointer(); postEngineMessages(pid, [[WM_MOUSEMOVE, 0, mouseLParam(p.x, p.y)]], { gameOnly: true }); await cap.sleep(200); };
  const step = async (name, inMenu = false) => {
    await told();
    const from = await h.pointer();
    await h.command(`fua_uipointer move ${MOVE.join(" ")}`);
    await told();
    steps[name] = { from, to: await h.pointer(), state: inMenu ? null : await h.state() };
  };
  await h.command("fua_uipointer fake 1");
  await h.command("fua_uipointer move 100 100");
  await h.puke(SCRIPTS.ui, UI.mouse);
  await step("one");
  await h.command("fua_uicursor_speed 2");
  await step("two");
  // [Doruk-Aksoy] Again from there, with the pointer's own placing told to the window in between, which is no movement.
  await step("again");
  await h.command("openmenu OptionsMenu");
  await cap.sleep(400);
  await step("menu", true);
  await h.command("closemenu");
  await cap.sleep(400);
  await h.command("fua_uicursor_speed 1");
  await step("back");
  await h.puke(SCRIPTS.ui, UI.off);
  await h.command("fua_uipointer move -1000 -1000");
  await h.command("fua_uipointer fake 0");
  h.heard.off();
  return steps;
}

export async function judgeLaunch(c, inst, label) {
  await cap.waitTics(c, 10);
  const windows = process.platform === "win32";
  const faults = windows ? speedFaults(await speedSteps(c, inst)) : [];
  return result(label, [...faults, ...holdFaults(await holdSteps(c))], (windows ? SPEED_PASSED : "") + HOLD_PASSED);
}

export async function judgeNetplay(set, label) {
  await cap.waitTics(set.server.c, 35);
  await cap.exec(set.server.c, "sv_cheats 1");
  return result(label, holdFaults(await holdSteps(set.clients[0].c)), `on a client, ${HOLD_PASSED}`);
}

export const CONFIGS = onSnapshots([{ name: "lan", players: 1, observers: 0 }]);
// [Doruk-Aksoy] The window takes the moves speedSteps posts, still hidden and never focused, with use_mouse on as a player has it.
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, use_mouse: 1 }, windowMessages: true }];

runScenarioIfMain(import.meta.url, () => ({ name: "uipointer", wad: buildUiPointerPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
