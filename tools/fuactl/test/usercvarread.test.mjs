import { test } from "node:test";
import assert from "node:assert/strict";
import { buildUserCVarReadPk3, DECORATE, COUNTER, SIDES, STRINGS, BITS, MINE_VALUE } from "../scenarios/usercvarread.mjs";

test("the counter's floor is every bit, so a read that sees 0 fails", () => {
  assert.equal(COUNTER.floor, BITS.acs + BITS.decorate + BITS.ran);
  assert.equal(COUNTER.command, STRINGS[1]);
  assert.match(`"${STRINGS[1]}" is "7"`, new RegExp(COUNTER.pattern));
});

test("the launch sets the user cvar to the value both reads look for", () => {
  assert.equal(SIDES[0].launchCvars[STRINGS[0]], MINE_VALUE);
  assert.notEqual(MINE_VALUE, 0);
  assert.match(DECORATE, new RegExp(`GetCVar\\("${STRINGS[0]}"\\) == ${MINE_VALUE}`));
});

test("the pk3 declares the user cvar as user and the counter as server", () => {
  const text = buildUserCVarReadPk3().toString("latin1");
  assert.ok(text.includes(`user int ${STRINGS[0]} = 0;`));
  assert.ok(text.includes(`server int ${STRINGS[1]} = 0;`));
  assert.ok(text.includes("ZxUserCVarReader"));
});
