// [MGOOOOOO] netheldlooks' actors, whose poses are none of their states' and whose holds begin in their first tics.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, DECORATE, EVERY, GAP, HELD, MANY, ROWS, SORTS, buildHeldPk3, marksOf } from "../scenarios/netheldlooks.mjs";

test("one pose is held in a state that keeps its picture, the other in one with its own", () => {
  const kept = DECORATE.slice(0, DECORATE.indexOf("Actor ZxHeldEarly"));
  assert.match(kept, /POSS A 10\n\s+"####" B -1/);
  assert.match(kept, /Pain:\n\s+TROO H/);
  assert.match(kept, /Go:\n\s+POSS C -1/);
  assert.ok(buildHeldPk3().length > 0);
});

test("the frames with the effects outlast the tic they are held on, and the lost snapshots fall on every one of their first tics", () => {
  const early = /ZxHeldEarly[\s\S]*?BAL1 A (\d+)/.exec(DECORATE), eager = /ZxHeldEager[\s\S]*?BAL1 A (\d+) NoDelay/.exec(DECORATE);
  assert.ok(Number(early[1]) > 1 && Number(eager[1]) > 1);
  const { fua_snap_debug_cutevery: every, fua_snap_debug_cut: cut } = CONFIGS.find((c) => c.name === "snap3cuts").serverCvars;
  assert.ok(cut > 0 && cut < every);
  assert.equal(new Set(Array.from({ length: MANY }, (_, i) => (i * EVERY) % every)).size, every);
  assert.equal(ROWS, every, "a row let go on each tic of a cut");
  assert.ok(HELD > 35, "past the tics a client makes up for");
});

test("effects are counted by the actor they stand at, each sort's its own", () => {
  const [early, eager] = SORTS, at = (i, s = early, name = s.name) => ({ c: `ZxHeldMark${name}`, x: 96 + GAP * i, y: s.y });
  const counts = marksOf([at(0), at(2), at(2), at(1, eager), at(3, eager, "Early"), { c: "ZxHeldEarly", x: 96, y: early.y }], early);
  assert.deepEqual(counts.slice(0, 4), [1, 0, 2, 0]);
  assert.equal(counts.length, MANY);
  assert.deepEqual(marksOf([at(1, eager)], eager).slice(0, 2), [0, 1]);
});
