// [Kaori-Chani] The frames run once: the stall outlasts what a client makes up and every chain, and
// the judge tells a frame lost, one made twice and a script that read too early.
import test from "node:test";
import assert from "node:assert/strict";
import { CHAIN_TICS, CONFIGS, STALL_MS, THINGS, buildLeftOncePk3, onceFaults, runsOf }
  from "../scenarios/netleftonce.mjs";

const log = (k, runs) => runs
  .map((r) => `zxonce ${k} ${r === "mark" ? r : `read ${r}`}.\n`).join("");
const all = (runs) => [...Array(THINGS).keys()].map((k) => log(k, runs)).join("");

test("the stall is past 64 tics and every thing's chain", () => {
  const tics = STALL_MS * 35 / 1000;
  assert.ok((tics > 64) && (tics > CHAIN_TICS + 5));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3", "snap3threaded"]);
  assert.ok(buildLeftOncePk3().length > 1000);
});

test("each thing's value read and then its effect pass", () => {
  assert.deepEqual(onceFaults("it", runsOf(all([7, "mark"]))), []);
});

test("a frame lost, made twice or read too early is told", () => {
  assert.match(onceFaults("it", runsOf(""))[0], /8 of 8 things/);
  assert.match(onceFaults("it", runsOf(all([7, "mark", "mark"])))[0], /"7,mark,mark"/);
  assert.match(onceFaults("it", runsOf(all([0, "mark"])))[0], /"0,mark"/);
  assert.match(onceFaults("it", runsOf(all(["mark", 7])))[0], /"mark,7"/);
});
