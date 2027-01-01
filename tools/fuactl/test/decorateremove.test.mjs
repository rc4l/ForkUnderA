// [MGOOOOOO] decorateremove's reading of what each remove action left standing.
import test from "node:test";
import assert from "node:assert/strict";
import { CASES, judgeLog } from "../scenarios/decorateremove.mjs";

const logOf = (change = {}) => CASES.flatMap((c) => Object.entries(c.left).map(([what, n]) => `zxleft ${c.id} ${what} ${change[`${c.id} ${what}`] ?? n}`)).join("\n");

test("what the actions should leave passes, and a wrong or missing count is named", () => {
  assert.ok(judgeLog(logOf()).every((r) => r.ok));
  const off = judgeLog(logOf({ "children deco": 1 })).filter((r) => !r.ok);
  assert.deepEqual(off.map((r) => r.says), ["A_RemoveChildren(TRUE): 1 of the deco left, not 0"]);
  assert.match(judgeLog("").find((r) => !r.ok).says, /no count of the host left, not 1/);
});

test("an engine without the filter flags is asked for neither them nor its monsters", () => {
  const old = judgeLog(logOf({ "children monster": 1 }), { old: true });
  assert.equal(old.length, CASES.filter((c) => !c.flags).length);
  assert.ok(old.every((r) => r.ok));
});
