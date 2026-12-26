// [Doruk-Aksoy] forwardfall's map and its judge of who fell which way.
import { test } from "node:test";
import assert from "node:assert/strict";
import { buildForwardFallWad, judge, EACH } from "../scenarios/forwardfall.mjs";
import { readWad, parseUdmf } from "../src/udmf.mjs";

const said = (n, what) => `forwardfall ${what}\n`.repeat(n);

test("the map holds as many flagged victims as plain ones and a shooter for each", () => {
  const u = parseUdmf(readWad(buildForwardFallWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
  const count = (type) => u.thing.filter((t) => t.type === type).length;
  assert.deepEqual([count(20001), count(20002), count(20003)], [EACH, EACH, 2 * EACH]);
});

test("with the rule on plain victims may fall forward, flagged ones may not, and every one must die", () => {
  const plain = said(EACH - 9, "plain back") + said(9, "plain forward");
  assert.equal(judge("ok", plain + said(EACH, "flagged back"), true).failed, 0);
  assert.match(judge("x", plain + said(EACH - 2, "flagged back") + said(2, "flagged forward"), true).line, /2 victims with NOFORWARDFALL/);
  assert.match(judge("x", said(EACH, "plain back") + said(EACH, "flagged back"), true).line, /Doom's rule/);
  assert.match(judge("x", plain, true).line, /0 flagged of/);
});

test("with the rule off no victim may fall forward", () => {
  assert.equal(judge("ok", said(EACH, "plain back") + said(EACH, "flagged back"), false).failed, 0);
  assert.match(judge("x", said(EACH - 9, "plain back") + said(9, "plain forward") + said(EACH, "flagged back"), false).line, /9 plain victims fell toward the shooter with the rule off/);
});
