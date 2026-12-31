// [Kaori-Chani] Effects made once by clients that drop their mirrors or freeze: the actors, what
// happens to the clients, and what counts as made twice.
import test from "node:test";
import assert from "node:assert/strict";
import { SPOTS, spotOf } from "../scenarios/netlastframes.mjs";
import { CASES, CONFIGS, EVERY, FREEZE_MS, KINDS, REST, SHAPES, buildRemakeFramesPk3, framesText,
  gapTo, missedFaults, twiceFaults } from "../scenarios/netremakeframes.mjs";

test("each kind of actor has each shape, a rest before every Stop", () => {
  assert.equal(CASES.length, KINDS.length * SHAPES.length);
  for (const c of CASES) {
    const text = framesText(c), ends = text.match(/    Stop\n/g).length;
    assert.equal(text.match(new RegExp(`TNT1 A ${REST}\\n    Stop\\n`, "g")).length, ends, c.name);
    assert.equal(ends, c.ways.length, c.name);
  }
  assert.ok(buildRemakeFramesPk3().toString("latin1").includes("decorate.txt"));
});

test("a remake falls in the rest, and a freeze outlasts a ring's 16 tics", () => {
  const gaps = Array.from({ length: 7 }, (_, n) => gapTo("remake", n));
  assert.deepEqual([...gaps].sort((a, b) => a - b), [5, 6, 7, 8, 9, 10, 11]);
  assert.ok(Math.max(...gaps) < REST);
  assert.equal(gapTo("freeze", 3), EVERY.freeze);
  assert.ok(FREEZE_MS * 35 / 1000 > 16);
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.lag ?? "", typeof c.meanwhile]),
    [["snap3remake", "200", "function"], ["snap3freeze", "", "function"],
      ["snap3freezethreaded", "", "function"]]);
  assert.deepEqual(CONFIGS.map((c) => [!!c.keeps, !!c.threaded]),
    [[false, false], [true, false], [true, true]]);
});

test("an effect missed after the actor's earlier one is a fault, one missed with it is not", () => {
  const cases = CASES.slice(0, 1), row = (l, k) => ({ c: `ZxLastMark${l}`, z: 0,
    ...spotOf(0, k, cases) });
  const server = { at: [Array.from({ length: SPOTS }, () => [["A", 0], ["B", 0], ["T", 0]])] };
  const made = (skip) => Array.from({ length: SPOTS }, (_, k) => ["T", "A", "B"]
    .filter((l) => !skip.includes(l + k)).map((l) => row(l, k))).flat();
  const fault = (l, on) => `the ${cases[0].name} case missed ${l} after an earlier effect at `
    + `${on.length} of ${SPOTS} (spot ${on.join(", ")})`;
  assert.deepEqual(missedFaults(made([]), server, cases), []);
  assert.deepEqual(missedFaults(made(["T2", "T3", "A3", "T4", "A4", "B4"]), server, cases), []);
  assert.deepEqual(missedFaults(made(["B1", "A5", "B5", "A6"]), server, cases),
    [fault("A", [5, 6]), fault("B", [1, 5])]);
  assert.equal(missedFaults(made(["B1"]), server, cases, true).length, 1);
  assert.deepEqual(missedFaults(made(["B1"]), server, [{ ...cases[0], blind: true }], true), []);
});

test("an effect made twice is a fault, one made once or not at all is not", () => {
  const cases = CASES.slice(0, 1);
  const row = (c, k, z = 0) => ({ c, ...spotOf(0, k, cases), z });
  const said = Array.from({ length: SPOTS }, () => [["A", 0], ["B", 0], ["T", 0]]);
  const lost = { n: 0 };
  const all = Array.from({ length: SPOTS }, (_, k) => ["A", "B", "T"].map((l) =>
    row(`ZxLastMark${l}`, k))).flat();
  assert.deepEqual(twiceFaults(all, { at: [said] }, cases, lost), []);
  assert.equal(lost.n, 0);
  assert.deepEqual(twiceFaults(all.slice(1), { at: [said] }, cases, lost), []);
  assert.equal(lost.n, 1);
  assert.deepEqual(twiceFaults([...all, row("ZxLastMarkB", 3, 9)], { at: [said] }, cases, lost),
    [`the ${cases[0].name} case made B twice at 1 of ${SPOTS} (spot 3)`]);
});
