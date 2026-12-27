// [Kaori-Chani] netlinkcut's own rules, with no engine: where its cuts fall, and what it faults.
import { test } from "node:test";
import assert from "node:assert/strict";
import { AROUND, buildCutPk3, clientFaults, CONFIGS, cutCvars, droppedIn, FLIGHT, GAP, HIT_X,
  hitsIn, PAST_SLACK, runFaults, SHOTS } from "../scenarios/netlinkcut.mjs";

test("each cut is around its shot's hit, and over long before the next", () => {
  assert.ok(buildCutPk3().length > 0);
  for (const { cut } of CONFIGS) {
    const c = cutCvars(cut, 1000), first = c.fua_snap_debug_cutfrom;
    assert.ok((first > 1000) && (first + AROUND < 1000 + FLIGHT));
    assert.ok(first + cut > 1000 + FLIGHT + AROUND);
    assert.ok(GAP > cut + 105, "a last record's three seconds");
  }
});

test("the server's log gives the hits and the datagrams lost", () => {
  assert.deepEqual(hitsIn("zxcuthit 131\n[snap] x\nzxcuthit 271\n"), [131, 271]);
  assert.equal(droppedIn("chunkdelay 0 ms (0 held, 0 at the next pump), cut 35 (280 dropped)\n"),
    280);
  assert.equal(droppedIn(""), null);
});

test("a run whose cuts missed the hits, or lost too little, is a fault", () => {
  const hits = Array.from({ length: SHOTS }, (_, k) => 1017 + (k * GAP));
  assert.deepEqual(runFaults(hits, 1000, 35, SHOTS * 35 * 2, 2), []);
  assert.equal(runFaults(hits.slice(1), 1000, 35, SHOTS * 35 * 2, 2).length, 1);
  assert.equal(runFaults(hits, 1016, 35, SHOTS * 35 * 2, 2).length, 1, "on a cut's second tic");
  assert.equal(runFaults(hits, 1000, 19, SHOTS * 35 * 2, 2).length, 1, "on its last but one");
  assert.equal(runFaults(hits, 1000, 35, 9, 2).length, 1);
  assert.equal(runFaults(hits, 1000, 35, null, 2).length, 1);
});

test("a client's missing Death, unseen missile and one past its hit are faults", () => {
  const at = (x) => ({ furthest: [0, HIT_X + x, 0, 0] });
  const drawn = Array.from({ length: SHOTS }, () => at(0));
  assert.deepEqual(clientFaults(SHOTS, drawn), []);
  assert.equal(clientFaults(SHOTS - 1, drawn).length, 1);
  assert.equal(clientFaults(SHOTS + 1, drawn).length, 1);
  assert.equal(clientFaults(SHOTS, drawn.slice(1)).length, 1);
  assert.equal(clientFaults(SHOTS, [...drawn.slice(1), at(PAST_SLACK + 1)]).length, 1);
});
