import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { addPairs, topPairs, trialNames, countTrial, flagValue } from "../scenarios/zscriptpairs.mjs";

test("a print's pairs add into the totals and the top ones come most first with their share", () => {
  const totals = addPairs(new Map(), "zspairs total 30\nzspair LI ADD_RR 10\nzspair MOVE RET 5\n");
  addPairs(totals, "zspair LI ADD_RR 15\n");
  assert.equal(totals.get("LI ADD_RR"), 25);
  assert.deepEqual(topPairs(totals, 1), ["LI ADD_RR 25 83.3%"]);
  assert.deepEqual(topPairs(addPairs(new Map(), "zspair B X 1\nzspair A X 1\n"), 5), ["A X 1 50.0%", "B X 1 50.0%"]);
});

test("the trials are the trial folders in name order", () => {
  const entries = [{ name: "trial_b", isDirectory: () => true }, { name: "trial_a", isDirectory: () => true }, { name: "README.md", isDirectory: () => false }, { name: "other", isDirectory: () => true }];
  assert.deepEqual(trialNames("d", () => entries), ["trial_a", "trial_b"]);
});

test("a trial runs with counting on and its pairs are read after its judge", async () => {
  const order = [];
  const totals = new Map();
  const compare = async (opts) => {
    assert.deepEqual(opts.sides, [{ name: "vk", launchCvars: { fua_zs_countpairs: 1 } }]);
    assert.equal(opts.port, 31400);
    return { lines: [(await opts.judgeLaunch("c", {}, "MAP01 vk")).line], failed: 0 };
  };
  const judge = () => async () => { order.push("judge"); return { line: "PASS t", failed: 0 }; };
  const exec = async (c, text) => { order.push(text); return "zspair LI RET 3\n"; };
  const r = await countTrial({ name: "t", map: "MAP01", dir: fs.mkdtempSync(path.join(os.tmpdir(), "zspairs-")), steps: [] }, totals, { port: 31400, compare, judge, exec });
  assert.deepEqual(r.lines, ["PASS t"]);
  assert.deepEqual(order, ["judge", "fua_zs_pairs 0"]);
  assert.equal(totals.get("LI RET"), 3);
});

test("a flag's value is the word after it, else the fallback", () => {
  assert.equal(flagValue(["--top", "5"], "--top", 30), "5");
  assert.equal(flagValue(["--top"], "--top", 30), 30);
  assert.equal(flagValue([], "--json", null), null);
});
