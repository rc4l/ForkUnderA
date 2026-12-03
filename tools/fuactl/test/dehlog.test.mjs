import { test } from "node:test";
import assert from "node:assert/strict";
import { buildWad, judge, DEHACKED, JUMPER, STAYER } from "../scenarios/dehlog.mjs";

test("the wad carries the patch, whose jumper uses the RandomJump alias with a sure chance", () => {
  const bytes = buildWad().toString("latin1");
  assert.ok(bytes.includes("DEHACKED") && bytes.includes("FRAME 1100 = RandomJump"));
  assert.match(DEHACKED, /Unknown 2 = 256/);
  assert.ok(bytes.includes(`type = ${JUMPER.ednum}`) && bytes.includes(`type = ${STAYER.ednum}`));
});

test("a clean log with the jumper gone and the stayer kept passes", () => {
  assert.equal(judge("x", "Patch installed\n", [{ c: STAYER.cls }]).failed, 0);
});

test("an alias line, a jumper left behind or a stayer gone fails", () => {
  const r = judge("x", "A_RandomJump --> A_Jump\nA_RandomJump --> A_Jump\n", [{ c: JUMPER.cls }]);
  assert.equal(r.failed, 1);
  assert.equal(r.line, `FAIL x: the log has 2 alias line(s), first "A_RandomJump --> A_Jump"; the RandomJump thing never jumped; the looping thing is gone too`);
});
