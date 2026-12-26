import { test } from "node:test";
import assert from "node:assert/strict";
import zlib from "node:zlib";
import { judgeTempRefs, buildTempRefsPk3, liveSlots, SCRIPTS, LASTING, FN, NEWREF, TEMPREF, STREAM, DATA, DECORATE } from "../scenarios/temprefs.mjs";
import { refOf, isRef, slotOf } from "../scenarios/acshandles.mjs";

const dump = (i) => ({ rngs: [{ c: zlib.crc32(STREAM), i, u: 0 }] });
const good = () => ({
  steps: { t1: `t1 ${refOf(1)} 1 1 0 0`, t2: `t2 ${refOf(2)} 1 0 0 ${refOf(3)} ${refOf(4)} 1 1 3`, t3: `t3 1 1 1 1 1 ${DATA}`, t4: "t4 1", t5: `t5 ${refOf(9)}`,
    temp: [dump(1), dump(1)], kept: [dump(1), dump(5)] },
  effects: { rows: [{ cls: "ZxTempFx", kind: "record", x: 200, y: 384, z: 32, frame: "BAL1C" }] }, live: [8, 8],
});
const faults = (change) => { const run = good(); change(run); return judgeTempRefs(run).join("; "); };

test("the run passes with every answer right and names each wrong one", () => {
  assert.equal(faults(() => {}), "");
  assert.match(faults((r) => { r.steps.t1 = "t1 1 0 0 0 0"; }), /with FUA_TEMPREF gave 1 \(valid 0, its class 0\)/);
  assert.match(faults((r) => { r.steps.t1 = `t1 ${refOf(1)} 1 1 1 1`; }), /a tic later the effect's reference read valid 1 and its class 1/);
  assert.match(faults((r) => { r.effects.rows[0].kind = "actor"; }), /the effect is actor, not one record/);
  assert.match(faults((r) => { r.effects.rows = []; }), /the effect is gone/);
  assert.match(faults((r) => { r.effects.rows[0].frame = "BAL1B"; }), /shows BAL1B/);
  assert.match(faults((r) => { r.effects.rows[0].x = 128; }), /at x 128/);
  assert.match(faults((r) => { r.steps.t2 = `t2 ${refOf(2)} 1 1 1 ${refOf(3)} ${refOf(4)} 1 1 3`; }), /read valid 1, then 1 and 1/);
  assert.match(faults((r) => { r.steps.t2 = `t2 ${refOf(2)} 1 0 0 ${refOf(3)} ${refOf(4)} 1 1 2`; }), /2 barrels stand/);
  assert.match(faults((r) => { r.steps.t2 = `t2 ${refOf(2)} 1 0 0 ${refOf(2)} ${refOf(4)} 1 1 3`; }), /not references of their own/);
  Object.keys(LASTING).forEach((name, i) => {
    const row = [1, 1, 1, 1, 1, DATA]; row[i] = 0;
    assert.match(faults((r) => { r.steps.t3 = `t3 ${row.join(" ")}`; }), new RegExp(`a reference ${name} asked for again read valid 0`));
  });
  assert.match(faults((r) => { r.steps.t3 = "t3 1 1 1 1 1 -1"; }), /read -1, not 42/);
  assert.match(faults((r) => { r.steps.t5 = "t5 0"; }), /FUA_NEWREF gave no reference/);
  assert.match(faults((r) => { r.steps.temp = [dump(1), dump(2)]; }), /with FUA_TEMPREF ZxTempRef moved/);
  assert.match(faults((r) => { r.steps.kept = [dump(1), dump(1)]; }), /with FUA_NEWREF ZxTempRef never moved/);
  assert.match(faults((r) => { r.live = [8, 28]; }), /from 8 live slots to 28/);
  assert.match(faults((r) => { r.live = [NaN, NaN]; }), /from NaN live slots/);
  assert.match(faults((r) => { r.steps.t4 = "Spawn: a TID at or below -1073741824 is an actor reference in FUA, so it was not given."; }), /step t4 printed a refusal/);
});

test("FUA_TEMPREF lies in the reference range with slot 0, and the scripts use it, FUA_NEWREF and each way of asking again", () => {
  assert.ok(isRef(TEMPREF) && slotOf(TEMPREF) === 0 && TEMPREF !== NEWREF);
  const words = Object.values(SCRIPTS).flat();
  for (const v of [TEMPREF, NEWREF, ...Object.values(FN)]) assert.ok(words.includes(v), `uses ${v}`);
  assert.ok(DECORATE.includes("FUA_EFFECT") && DECORATE.includes(STREAM));
  assert.ok(buildTempRefsPk3().toString("latin1").includes("maps/MAP01.wad"));
  assert.equal(liveSlots("fua_handles: live 12 parked 0 free 3 retired 0"), 12);
});
