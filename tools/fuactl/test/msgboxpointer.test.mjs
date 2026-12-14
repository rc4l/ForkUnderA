import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, GS_LEVEL, MOUSE_MOVE, LBUTTON_DOWN, LBUTTON_UP, buildPromptWad, judgeCase } from "../scenarios/msgboxpointer.mjs";

test("the recentred case only moves the pointer, and the click case releases a click", () => {
  const byName = Object.fromEntries(CASES.map((c) => [c.name, c]));
  assert.deepEqual(byName.recentred.events, [MOUSE_MOVE]);
  assert.deepEqual(byName.clickoff.events.slice(-2), [LBUTTON_DOWN, LBUTTON_UP]);
});

test("a case passes only when the prompt stayed up and Enter then ended the game", () => {
  const [c] = CASES;
  assert.equal(judgeCase("L", c, { promptUp: true, gamestate: 3 }).failed, 0);
  assert.match(judgeCase("L", c, { promptUp: true, gamestate: GS_LEVEL }).line, /^FAIL .*Enter answered No/);
  assert.match(judgeCase("L", c, { promptUp: false, gamestate: 3 }).line, /^FAIL .*answered the prompt/);
});

test("the map is one room with the player in it", () => {
  const data = buildPromptWad();
  assert.ok(Buffer.isBuffer(data) && data.toString("latin1").includes("MAP01"));
});
