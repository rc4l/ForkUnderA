import { test } from "node:test";
import assert from "node:assert/strict";
import { FN, buildUiCursorPk3, sidePixels, missingScript, parseUiCursor, serverScript, setScript, uiCursorFaults, uiScript } from "../scenarios/uicursor.mjs";

const SIDE = 90;
const shown = (frame) => ({ shown: 1, frame, frames: 2, width: SIDE, height: SIDE });
const built = { shown: 0, frame: -1, frames: 2, width: SIDE, height: SIDE };
const none = { shown: 0, frame: -1, frames: 0, width: 0, height: 0 };
const GOOD = {
  screenH: 720,
  text: 'cset 2\nsrv 0 0\nfua_SetUiCursor: no texture "NOSUCHPIC"; the engine\'s pointer stays.',
  animation: [shown(0), shown(1), shown(0), shown(1)], console: built, back: shown(0), unfocused: built, refocused: shown(1), off: none, missing: none,
};

test("fua_uicursor's line reads as its five numbers", () => {
  assert.deepEqual(parseUiCursor("x\nuicursor 1 -1 2 80 80\n"), { shown: 1, frame: -1, frames: 2, width: 80, height: 80 });
  assert.equal(parseUiCursor("Unknown command"), null);
  assert.equal(parseUiCursor(undefined), null);
});

test("the frames' side is an eighth of the screen's height, rounded as the engine rounds", () => {
  assert.equal(sidePixels(720), 90);
  assert.equal(sidePixels(640), 80);
  assert.equal(sidePixels(1083), 135);
  assert.equal(sidePixels(0), 1);
});

test("the readings pass only as the pointer behaves", () => {
  assert.deepEqual(uiCursorFaults(GOOD, true), []);
  assert.deepEqual(uiCursorFaults({ ...GOOD, unfocused: undefined, refocused: undefined }, false), []);
  // [Doruk-Aksoy] An engine without the pointer: nothing applied, no command, and every reading null.
  const old = uiCursorFaults({ text: "cset 0\nsrv 0 0", animation: [null], console: null, back: null, unfocused: null, refocused: null, off: null, missing: null }, true);
  for (const start of ["the frames applied", "the pointer over the mode", "the frames seen", "under the console", "after the console", "without focus", "with focus again", "after the mode ended", "with a missing texture", "no warning"])
    assert.ok(old.some((f) => f.startsWith(start)), start);
  assert.ok(uiCursorFaults({ ...GOOD, animation: [shown(0), shown(0)] }, true).some((f) => f.startsWith("the frames seen")));
  assert.ok(uiCursorFaults({ ...GOOD, console: shown(0) }, true).some((f) => f.startsWith("under the console")));
  assert.ok(uiCursorFaults({ ...GOOD, text: GOOD.text.replace("srv 0 0", "srv 1 1") }, true).some((f) => f.startsWith("a script that is not CLIENTSIDE")));
  assert.ok(uiCursorFaults({ ...GOOD, screenH: 640 }, true).some((f) => f.startsWith("the pointer over the mode")));
  assert.ok(uiCursorFaults({ ...GOOD, animation: undefined }, true).some((f) => f.startsWith("the pointer over the mode")));
});

test("the scripts call the pointer functions and the pk3 carries both frames", () => {
  for (const fn of [FN.setUiCursorFrame, FN.setUiCursor]) {
    assert.ok(setScript().includes(fn));
    assert.ok(missingScript().includes(fn));
    assert.ok(serverScript().includes(fn));
  }
  assert.ok(uiScript().includes(FN.setUiMode));
  const text = buildUiCursorPk3().toString("latin1");
  for (const name of ["graphics/FUACUR1.png", "graphics/FUACUR2.png", "maps/MAP01.wad"]) assert.ok(text.includes(name), name);
});
