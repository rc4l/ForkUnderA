import { test } from "node:test";
import assert from "node:assert/strict";
import { FN, KEY, OFFLINE_EVENTS, OFFLINE_HELD, REQUEST_SCRIPT_PUKE, SCRIPTS, buildKeyInputPk3, heldScript, lines, offlineFaults, onlineFaults, serverScript, watchScript } from "../scenarios/keyinput.mjs";
import { PCD } from "../src/acs.mjs";

const OFFLINE_TEXT = [...OFFLINE_EVENTS.map((e) => `kev ${e}`), ...OFFLINE_HELD.map((h) => `held ${h}`), `got ${KEY.k}`, "srv 0 0 0", "cap 0", "cap 2", "cap 1",
  "fua_ key functions read and capture keys only in CLIENTSIDE scripts; this script gets 0."].join("\n");

test("logged lines are read by their tag", () => {
  assert.deepEqual(lines("kev 1 36\nheld 1 0 36 38 j\nkev 2 36\n", "kev"), ["1 36", "2 36"]);
  assert.deepEqual(lines("held 1 0 36 38 j", "held"), ["1 0 36 38 j"]);
  assert.deepEqual(lines(undefined, "kev"), []);
});

test("the offline readings pass only as the feature behaves", () => {
  assert.deepEqual(offlineFaults(OFFLINE_TEXT, [true, true, false]), []);
  // [Doruk-Aksoy] An engine without the functions logs nothing and lets every key through to its binding.
  const old = offlineFaults("held 0 0 0 0 \nsrv 0 0 0\ncap 0\ncap 0\ncap 0", [true, false, true]);
  assert.ok(old.some((f) => f.startsWith("the CLIENTSIDE script's events")));
  assert.ok(old.some((f) => f.startsWith("the binding's flag")));
  assert.ok(old.includes("no warning for the script that is not CLIENTSIDE"));
  assert.deepEqual(offlineFaults(OFFLINE_TEXT.replace("srv 0 0 0", "srv 0 1 0"), [true, true, false]), ['a script that is not CLIENTSIDE: ["0 1 0"], not ["0 0 0"]']);
});

test("the online readings pass only with the client's keys, the server's puke and the server reading 0", () => {
  const client = [`kev 1 ${KEY.k}`, `kev 2 ${KEY.k}`, `kev 1 ${KEY.j}`, `held 1 0 ${KEY.j} ${KEY.l} j`, `kev 2 ${KEY.j}`].join("\n");
  assert.deepEqual(onlineFaults(client, `got ${KEY.k}\nsrv 0 0 0`), []);
  assert.deepEqual(onlineFaults(client, "srv 0 0 0"), ['what the server\'s NET script got: [], not ["37"]']);
  assert.deepEqual(onlineFaults(client, `got ${KEY.k}\nsrv 0 0 0\nkev 1 36`), ["the server logged key events, which it has none of"]);
});

test("the scripts call the key functions and RequestScriptPuke", () => {
  const watch = watchScript(0);
  for (const fn of [FN.count, FN.event, REQUEST_SCRIPT_PUKE]) assert.ok(watch.includes(fn), `watch calls ${fn}`);
  assert.ok(watch.includes(PCD.DELAYDIRECT));
  for (const fn of [FN.held, FN.fromName, FN.forCommand, FN.name]) assert.ok(heldScript().includes(fn));
  assert.ok(serverScript().includes(FN.captureKeys));
  const text = buildKeyInputPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("user bool zx_ki_flag"));
  assert.equal(SCRIPTS.got, 5);
});
