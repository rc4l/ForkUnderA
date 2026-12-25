import { test } from "node:test";
import assert from "node:assert/strict";
import { buildHitboxPk3, judgeHitboxes, magentaRows } from "../scenarios/reversegravityhitbox.mjs";
import { fileText, readPk3 } from "../src/udmf.mjs";

// [MGOOOOOO] A black picture with magenta rows in its left and right halves.
function picture(left, right, w = 40, h = 100) {
  const data = Buffer.alloc(w * h * 3);
  const fill = (rows, x) => { if (rows) for (let y = rows[0]; y <= rows[1]; y++) data.set([255, 0, 255], (y * w + x) * 3); };
  fill(left, 10);
  fill(right, 30);
  return { w, h, data, channels: 3, colorType: 2 };
}

test("the pk3 holds a standing and a reversed body of one size", () => {
  const decorate = fileText(readPk3(buildHitboxPk3()), "decorate.txt");
  assert.equal(decorate.match(/HitHeight 40/g).length, 2);
  assert.equal(decorate.match(/\+REVERSEGRAVITY/g).length, 1);
});

test("the rows a half's magenta takes are read, and none is null", () => {
  assert.deepEqual(magentaRows(picture([60, 80], null), [0, 20]), { top: 60, bottom: 80 });
  assert.equal(magentaRows(picture([60, 80], null), [20, 40]), null);
});

test("a hung box turned over about the middle passes, within a line's width", () => {
  assert.deepEqual(judgeHitboxes(picture([60, 80], [19, 39])), []);
  assert.deepEqual(judgeHitboxes(picture([60, 80], [21, 41])), []);
});

test("a box hung from the head, a missing one and one past the middle are named", () => {
  assert.match(judgeHitboxes(picture([60, 80], [28, 48]))[0], /^the reversed body's box takes rows 28-48, not 19-39/);
  assert.match(judgeHitboxes(picture([60, 80], null))[0], /^no attack box over the reversed body/);
  assert.match(judgeHitboxes(picture(null, [19, 39]))[0], /^no attack box over the standing body/);
  assert.match(judgeHitboxes(picture([40, 60], [39, 59]))[0], /^the standing body's box takes rows 40-60, past the picture's middle/);
});
