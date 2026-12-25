// [Doruk-Aksoy] copykept's map and its judge of what the render copy keeps from fill to fill.
import test from "node:test";
import assert from "node:assert/strict";
import { buildCopyKeptPk3, copyKeptFaults, DECORATE, GLDEFS, EMITTER_ED, SIDES } from "../scenarios/copykept.mjs";

const fills = (over = {}) => ({ found: true, walked: 90, differed: 0, first: "", ...over });
const good = () => ({ stages: [{ name: "a", fills: fills() }, { name: "b", fills: fills() }], changed: 12.5, boxes: [true, false, true] });

test("the map holds the emitters, the sky picker's room and the check that judges it", () => {
  const { own, data } = buildCopyKeptPk3();
  assert.ok(own > 1);
  assert.ok(data.length > 1000);
  assert.match(DECORATE, new RegExp(`actor ZxLitEmitter ${EMITTER_ED}`));
  assert.match(GLDEFS, /object ZxLitSpark/);
  assert.equal(SIDES[0].launchCvars.fua_copy_prescan_check, 1);
});

test("copyKeptFaults passes a clean run and names each fault", () => {
  assert.deepEqual(copyKeptFaults(good()), []);
  const missed = good();
  missed.stages[1].fills = fills({ differed: 3, first: "sky boxes, count 1" });
  assert.match(copyKeptFaults(missed)[0], /^b: 3 .* sky boxes, count 1/);
  const unchecked = good();
  unchecked.stages[0].fills = fills({ walked: 0 });
  assert.match(copyKeptFaults(unchecked)[0], /^a: no fill was checked/);
  assert.match(copyKeptFaults({ ...good(), changed: null })[0], /printed no copy\/light_lists_changed/);
  assert.match(copyKeptFaults({ ...good(), changed: 0 })[0], /never tested/);
  assert.match(copyKeptFaults({ ...good(), boxes: [false, false, true] })[0], /had not its own sky box at the start/);
  assert.match(copyKeptFaults({ ...good(), boxes: [true, true, true] })[0], /had its own sky box after its viewpoint went/);
  assert.match(copyKeptFaults({ ...good(), boxes: [true, false, false] })[0], /had not its own sky box after the load/);
});
