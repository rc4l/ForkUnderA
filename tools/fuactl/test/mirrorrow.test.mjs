// [Doruk-Aksoy] mirrorrow's maps and mirrorsharing's judge, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMirrorRowMap, CASES, BOXES, VANTAGES, PANELS, SIZE } from "../scenarios/mirrorrow.mjs";
import { WANT } from "../scenarios/mirrorsharing.mjs";
import { judgeMirrorRooms } from "../scenarios/mirrorrooms.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const mirrors = (m) => m.lines.filter((l) => l.special === SPECIAL.Line_Mirror);

test("the row is mirrors but for its gaps, and each pillar adds one", () => {
  assert.equal(mirrors(buildMirrorRowMap(CASES.MAP01)).length, PANELS);
  assert.equal(mirrors(buildMirrorRowMap(CASES.MAP02)).length, PANELS - Math.floor(PANELS / 3));
  assert.equal(mirrors(buildMirrorRowMap(CASES.MAP03)).length, PANELS - PANELS / 4 + 2);
});

test("every map is judged from inside its room, in front of the pillars", () => {
  for (const map of Object.keys(CASES)) assert.deepEqual(Object.keys(BOXES[map]), VANTAGES.map((v) => v.name));
  for (const { at } of VANTAGES) assert.ok(at.x > 0 && at.x < SIZE && at.y > 0 && at.y < 700);
});

test("a picture a mirror fails and two between them pass", () => {
  const size = [1280, 720], picture = 1280 * 720 * 8;
  assert.equal(judgeMirrorRooms("vk", { passes: PANELS, pictureBytes: 2 * picture }, size, WANT).failed, 0);
  assert.match(judgeMirrorRooms("vk", { passes: PANELS, pictureBytes: PANELS * picture }, size, WANT).line, /^FAIL vk: 16 mirror passes.*more than/);
  assert.equal(judgeMirrorRooms("vk", { passes: PANELS - 1, pictureBytes: 2 * picture }, size, WANT).failed, 1);
});
