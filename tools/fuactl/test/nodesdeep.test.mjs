import { test } from "node:test";
import assert from "node:assert/strict";
import { deepParts, judgeDeep } from "../scenarios/nodesdeep.mjs";

test("only a run whose tree got too deep proves the builder stops", () => {
  assert.equal(deepParts('[{"name":"nodes/too_deep","n":4,"last":0,"max":12}]'), 12);
  assert.equal(deepParts("[]"), 0);
  assert.equal(judgeDeep("MAP01", 12).failed, 0);
  assert.match(judgeDeep("MAP01", 0).line, /nothing was tried/);
});
