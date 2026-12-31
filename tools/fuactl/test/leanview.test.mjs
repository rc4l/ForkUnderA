import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMap, buildWad, DECORATE, judgeViews, KINDS, SAME, SHOTS } from "../scenarios/leanview.mjs";
import { parseUdmf } from "../src/udmf.mjs";

test("the camera looks due west at the flyer, and only one of the two leans", () => {
  for (const { num } of KINDS) {
    const { thing } = parseUdmf(buildMap(num).textmap()), flyer = thing.find((t) => t.type === num), eye = thing.find((t) => t.type === 1);
    assert.ok(eye.y === flyer.y && eye.x > flyer.x && eye.angle === 180);
  }
  assert.equal(DECORATE.match(/fua_BankAngle/g).length, 1);
  assert.ok(buildWad().length > 0);
});

test("a lean that changes the sprite fails, and so does a missing picture", () => {
  const same = Array(SHOTS).fill(SAME / 2);
  assert.match(judgeViews("vk", same).line, /^PASS vk/);
  assert.match(judgeViews("vk", same.with(3, SAME + 5)).line, /^FAIL vk: .* picture 3 \(8\.0\)$/);
  assert.match(judgeViews("vk", same.with(3, null)).line, new RegExp(`${SHOTS - 1} of ${SHOTS} pictures`));
  assert.match(judgeViews("vk", []).line, /FAIL/);
});
