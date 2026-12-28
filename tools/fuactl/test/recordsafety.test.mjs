// [Kaori-Chani] recordsafety's own judgement, with no engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildRecordSafetyWad, judgeRecorder, RECORDERS } from "../scenarios/recordsafety.mjs";

const ok = { byScript: false, typed: true, survivedStop: true, stopped: true, device: true };

test("a recorder only the console works passes", () => {
  for (const r of RECORDERS) assert.deepEqual(judgeRecorder(r, ok), []);
});

test("each fault names its command", () => {
  const r = RECORDERS[0];
  assert.deepEqual(judgeRecorder(r, { ...ok, byScript: true, device: false }), ["a script's fua_snap_record wrote a file", "fua_snap_record took a device's name"]);
  assert.deepEqual(judgeRecorder(r, { ...ok, typed: false }), ["fua_snap_record typed at the console wrote none"]);
  assert.deepEqual(judgeRecorder(r, { ...ok, survivedStop: false }), ["a script's fua_snap_stoprecord ended the typed recording"]);
  assert.deepEqual(judgeRecorder(r, { ...ok, stopped: false }), ["fua_snap_stoprecord typed at the console did not end it"]);
});

test("the map holds a script for each start and stop", () => {
  assert.equal(new Set(RECORDERS.flatMap((r) => [r.startScript, r.stopScript])).size, 4);
  assert.ok(buildRecordSafetyWad().length > 0);
});
