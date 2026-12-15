import { test } from "node:test";
import assert from "node:assert/strict";
import { FN, ONE, OFFLINE_EVENTS, SCRIPTS, UI, buildKeyUiPk3, cursorScript, offlineFaults, onlineFaults, serverScript, uiScript, watchScript } from "../scenarios/keyui.mjs";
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
  const clickLost = OFFLINE_TEXT.replace(`kev 1 256 ${ONE} 0\n`, "");
  assert.ok(offlineFaults(clickLost).some((f) => f.startsWith("the CLIENTSIDE script's events")));
  assert.deepEqual(offlineFaults(OFFLINE_TEXT.replace("srv 0 0", "srv 0 32768")), ['a script that is not CLIENTSIDE: ["0 32768"], not ["0 0"]']);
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
});
