// [Doruk-Aksoy] ticpain's cases and verdicts: each post's hits and its expected pains follow the rule, and a client that draws a post otherwise than the server fails.
import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, CHECK_SCRIPTS, DECORATE, PELLETS, THRESHOLD, APROP_FUA_PainThreshold, buildPk3, hitScript, judgeDrawn, verdict } from "../scenarios/ticpain.mjs";

const total = (hits) => hits.reduce((n, h) => n + h.damage, 0);

test("the waiting posts' pains are what each tic's whole damage says", () => {
  for (const c of CASES.filter((c) => c.cls === "ZXPainPost" && c.set !== 0 && !c.dies && !c.shot)) {
    const owed = [c.first, c.second].filter((hits) => hits.some((h) => h.by !== "soft") && total(hits) >= (c.set ?? THRESHOLD)).length;
    assert.equal(c.pains + c.fire, owed, c.what);
  }
  assert.ok(PELLETS.damage < THRESHOLD && PELLETS.count * PELLETS.damage > THRESHOLD);
});

test("every post has a tid of its own and no counter overflows", () => {
  assert.equal(new Set(CASES.map((c) => c.tid)).size, CASES.length);
  for (const [, checks] of CHECK_SCRIPTS) assert.ok(checks.length <= 30);
  assert.equal(APROP_FUA_PainThreshold, 65);
});

test("the map, its scripts and its DECORATE build", () => {
  assert.ok(buildPk3().length > 0);
  assert.ok(hitScript().every(Number.isFinite));
  assert.match(DECORATE, /PainThreshold 40/);
});

test("a client must draw each post as the server holds it", () => {
  const post = (netid, frame) => ({ c: "ZXPainPost", netid, sprite: "POSS", frame });
  assert.deepEqual(judgeDrawn([post(1, 6), { c: "Other", netid: 9 }], [post(1, 6)]), []);
  assert.deepEqual(judgeDrawn([post(1, 6)], [post(1, 0)]), ["post 1 shows POSS 0, not the server's POSS 6"]);
  assert.deepEqual(judgeDrawn([post(1, 6)], []), ["post 1 is not there"]);
});

test("any fault fails", () => {
  assert.equal(verdict("x", []).failed, 0);
  assert.match(verdict("x", ["a", "b"]).line, /^FAIL x: a; b$/);
});
