import { test } from "node:test";
import assert from "node:assert/strict";
import { CHAR_5, FN, GKM, INSERT, KP5, MODKEY_EVENTS, VK, MODKEY_MODES, ONE, OFFLINE_EVENTS, SCRIPTS, SIDES, UI, WM, buildKeyUiPk3, keyMessage, cursorScript, offlineFaults, onlineFaults, serverScript, uiScript, watchScript } from "../scenarios/keyui.mjs";
import { REQUEST_SCRIPT_PUKE } from "../scenarios/keyinput.mjs";
import { PCD } from "../src/acs.mjs";

const CHAR_J = "j".charCodeAt(0), CHAR_K = "k".charCodeAt(0);
const OFFLINE_TEXT = [...OFFLINE_EVENTS.map((e) => `kev ${e}`), "ui 0", "ui 3", `cur 0 ${ONE} 1`, "srv 0 0", `got ${CHAR_J}`].join("\n");

test("the offline readings pass only as UI mode behaves", () => {
  assert.deepEqual(offlineFaults(OFFLINE_TEXT), []);
  // [Doruk-Aksoy] An engine without UI mode logs no events and reads 0 from the new functions.
  const old = offlineFaults("ui 0\nui 0\ncur 0 0 0\nsrv 0 0");
  assert.ok(old.some((f) => f.startsWith("the CLIENTSIDE script's events")));
  assert.ok(old.some((f) => f.startsWith("the UI mode before each call")));
  assert.ok(old.some((f) => f.startsWith("the cursor and held J")));
  assert.ok(old.some((f) => f.startsWith("what RequestScriptPuke sent")));
  // [Doruk-Aksoy] A left click the menu takes never reaches the script.
  const clickLost = OFFLINE_TEXT.replace(`kev 1 256 ${ONE} 0 ${GKM.ctrl}\n`, "");
  assert.ok(offlineFaults(clickLost).some((f) => f.startsWith("the CLIENTSIDE script's events")));
  assert.deepEqual(offlineFaults(OFFLINE_TEXT.replace("srv 0 0", "srv 0 32768")), ['a script that is not CLIENTSIDE: ["0 32768"], not ["0 0"]']);
});

test("the modifier keys pass only with the flag's events and the mode read back", () => {
  const text = [...OFFLINE_EVENTS, ...MODKEY_EVENTS].map((e) => `kev ${e}`).join("\n") + "\n" + ["0", "3", ...MODKEY_MODES].map((m) => `ui ${m}`).join("\n")
    + `\ncur 0 ${ONE} 1\nsrv 0 0\ngot ${"j".charCodeAt(0)}\ngot ${CHAR_5}`;
  assert.deepEqual(offlineFaults(text, true), []);
  assert.deepEqual(MODKEY_MODES, ["0", "1", "5", "5"]);
  // [Doruk-Aksoy] A build without the flag sends no modifier on its own and reads the mode back without it.
  const old = offlineFaults(text.replace(/kev 1 56 .*\n|kev 2 56 .*\n/g, "").replace(/ui 5/g, "ui 1"), true);
  assert.ok(old.some((f) => f.startsWith("the CLIENTSIDE script's events")));
  assert.ok(old.some((f) => f.startsWith("the UI mode before each call")));
  // [Doruk-Aksoy] Alt's up as focus leaves must come, or a script holds a comparison open.
  const stuck = text.replace(new RegExp(`kev 2 56 ${ONE} 0 0(?![\\s\\S]*kev 2 56)`), "");
  assert.ok(offlineFaults(stuck, true).some((f) => f.startsWith("the CLIENTSIDE script's events")));
  assert.equal(SIDES[0].windowMessages, true);
});

test("a key message carries its scan code, extended bit, Alt's context and an up's state bits", () => {
  assert.deepEqual(keyMessage(0x12, 0x38, { sys: true }), [WM.sysKeyDown, 0x12, 0x20380001]);
  assert.deepEqual(keyMessage(0x12, 0x38, { sys: true, up: true }), [WM.sysKeyUp, 0x12, 0xe0380001]);
  assert.deepEqual(keyMessage(0x11, 0x1d, { extended: true }), [WM.keyDown, 0x11, 0x11d0001]);
  assert.deepEqual(keyMessage(0x10, 0x36, { up: true }), [WM.keyUp, 0x10, 0xc0360001]);
});

test("the online readings pass only with the typed character reaching the server", () => {
  const client = `kev 4 ${CHAR_K} 32768 32768`;
  assert.deepEqual(onlineFaults(client, `got ${CHAR_K}`), []);
  assert.deepEqual(onlineFaults(client, ""), [`what the server's NET script got: [], not ["${CHAR_K}"]`]);
  assert.deepEqual(onlineFaults("", `got ${CHAR_K}`), [`the client's events: [], not ["4 ${CHAR_K}"]`]);
  assert.deepEqual(onlineFaults(client, `got ${CHAR_K}\nkev 1 36 0 0`), ["the server logged key events, which it has none of"]);
});

test("the scripts call the UI functions and RequestScriptPuke", () => {
  const watch = watchScript(0);
  for (const fn of [FN.count, FN.event, REQUEST_SCRIPT_PUKE]) assert.ok(watch.includes(fn), `watch calls ${fn}`);
  assert.ok(watch.includes(PCD.DELAYDIRECT));
  assert.ok(uiScript().includes(FN.setUiMode));
  for (const fn of [FN.uiCursor, FN.held]) assert.ok(cursorScript().includes(fn));
  for (const fn of [FN.setUiMode, FN.uiCursor]) assert.ok(serverScript().includes(fn));
  assert.ok(buildKeyUiPk3().toString("latin1").includes("maps/MAP01.wad"));
  assert.equal(SCRIPTS.got, 5);
  assert.equal(UI.keys | UI.mouse, 3);
  assert.equal(UI.modKeys, 4);
});

test("the numpad's 5 and Insert come by their own codes, not the digit row's", () => {
  const keys = MODKEY_EVENTS.map((e) => Number(e.split(" ")[1]));
  assert.ok(keys.includes(KP5) && keys.includes(INSERT));
  assert.ok(!keys.includes(0x06));
  assert.deepEqual(keyMessage(VK.numpad5, KP5), [WM.keyDown, 0x65, 0x4c0001]);
});
