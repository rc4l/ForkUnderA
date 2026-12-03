import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeHeights, buildNetStepHeightPk3, WANT, DEFAULT, PROPS } from "../scenarios/netacsstepheight.mjs";
import { setScript } from "../src/netaprop.mjs";

test("every machine must hold both new heights", () => {
  assert.deepEqual(judgeHeights({ server: WANT, client: WANT }), []);
  assert.deepEqual(judgeHeights({ client: { step: DEFAULT, drop: WANT.drop } }), ["client holds a step height of 24, not 40"]);
  assert.deepEqual(judgeHeights({ joiner: { step: WANT.step, drop: DEFAULT } }), ["joiner holds a drop-off height of 24, not 100"]);
});

test("the server sets both heights", () => {
  const words = setScript(PROPS);
  assert.ok(words.includes(WANT.step) && words.includes(WANT.drop));
});

test("the pk3 declares the user and server cvars", () => {
  const text = buildNetStepHeightPk3().toString("latin1");
  assert.ok(text.includes("user int zx_step") && text.includes("server int zx_drop_server"));
});
