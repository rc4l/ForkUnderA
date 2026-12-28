// [Kaori-Chani] netslotmemory's own judgement, with no engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildSlotMemoryWad, slotCounts, judgeSlots, CONFIGS } from "../scenarios/netslotmemory.mjs";

test("the counts are read from the report's lines in order", () => {
  assert.deepEqual(slotCounts("[snap] client tables: 0 slots hold them\nx\n[snap] client tables: 12 slots hold them\n"), [0, 12]);
  assert.deepEqual(slotCounts(undefined), []);
});

test("a step names itself only when its count is wrong", () => {
  assert.deepEqual(judgeSlots([{ step: "after the join", held: 1, want: 1 }]), []);
  assert.deepEqual(judgeSlots([{ step: "after the leave", held: 1, want: 0 }, { step: "after the join", held: null, want: 1 }]),
    ["after the leave: 1 slots hold tables, not 0", "after the join: the server reported no count, not 1"]);
});

test("the refused server asks for a password and the map builds", () => {
  assert.equal(CONFIGS.find((c) => c.name === "refused").serverCvars.sv_forcepassword, 1);
  assert.ok(buildSlotMemoryWad().length > 0);
});
