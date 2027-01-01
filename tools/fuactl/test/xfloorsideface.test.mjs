// [MGOOOOOO] xfloorsideface's judge: a 3D floor's side follows its control line.
import test from "node:test";
import assert from "node:assert/strict";
import { BAYS, SAME, CHANGED, judgeXFloorSideFace } from "../scenarios/xfloorsideface.mjs";

const rows = (change = {}) => BAYS.map((b, i) => ({ name: b.name, shown: 40, stale: 0.5, ...(i === 0 ? change : {}) }));

test("a face that keeps its look, a change that shows nowhere and a missing capture fail their bay alone", () => {
  assert.equal(judgeXFloorSideFace("x", rows({ stale: SAME, shown: CHANGED })).failed, 0);
  for (const [change, says] of [[{ stale: 39 }, /the slab's face kept its old look, 39\.0 off/], [{ shown: 1 }, /shows nowhere even baked again/], [{ stale: null }, /no capture/]]) {
    const r = judgeXFloorSideFace("x", rows(change));
    assert.equal(r.failed, 1);
    assert.match(r.line, says);
    assert.equal(r.line.split("\n").filter((l) => l.startsWith("PASS")).length, BAYS.length - 1);
  }
});
