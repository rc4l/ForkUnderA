// [Doruk-Aksoy] menumoverepeat's reading of the chosen row, its lParam and its verdict.
import { test } from "node:test";
import assert from "node:assert/strict";
import { selectedRow, mouseLParam, judgeMenuMoveRepeat, SIDES, HOVER_ROW } from "../scenarios/menumoverepeat.mjs";

// [Doruk-Aksoy] What dumphud gave for the Options menu with Customize Controls chosen: a separator's blank, the arrow, the rows.
const TEXTS = [
  { x: 0, y: 9, w: 114, text: "hud_scale=false" },
  { x: 502, y: 162, w: 138, text: "Search" },
  { x: 634, y: 258, w: 12, text: " " },
  { x: 226, y: 282, w: 414, text: "Customize Controls" },
  { x: 649, y: 279, w: 8, text: " " },
  { x: 337, y: 306, w: 303, text: "Mouse options" },
];

test("selectedRow takes the row the arrow sits on, not a separator's blank, and null with the arrow blinked off", () => {
  assert.equal(selectedRow(TEXTS), "Customize Controls");
  assert.equal(selectedRow(TEXTS.filter((t) => !(t.w === 8))), null);
});

test("mouseLParam packs x low and y high, as WM_MOUSEMOVE carries them", () => {
  assert.equal(mouseLParam(488, 314), (314 << 16) | 488);
});

test("judgeMenuMoveRepeat passes a kept choice and fails a stolen one or a move that never landed", () => {
  assert.equal(judgeMenuMoveRepeat("vk", { hovered: HOVER_ROW, keyed: "Player Setup", after: "Player Setup" }).failed, 0);
  const stolen = judgeMenuMoveRepeat("vk", { hovered: HOVER_ROW, keyed: "Player Setup", after: HOVER_ROW });
  assert.equal(stolen.failed, 1);
  assert.match(stolen.line, /from Player Setup to Mouse options/);
  assert.equal(judgeMenuMoveRepeat("vk", { hovered: "Search", keyed: "Player Setup", after: "Player Setup" }).failed, 1);
  assert.equal(judgeMenuMoveRepeat("vk", { hovered: HOVER_ROW, keyed: HOVER_ROW, after: HOVER_ROW }).failed, 1);
});

test("menumoverepeat's side takes window messages with the mouse on", () => {
  assert.equal(SIDES[0].windowMessages, true);
  assert.equal(SIDES[0].launchCvars.use_mouse, 1);
});
