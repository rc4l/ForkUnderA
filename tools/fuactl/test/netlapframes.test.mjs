// [Kaori-Chani] A looping Death or trail: its frames, and a lap lost, doubled or off its tic.
import test from "node:test";
import assert from "node:assert/strict";
import { MARK, SAID, SPOTS, marksAt, spotOf } from "../scenarios/netlastframes.mjs";
import { CASES, CONFIGS, LAPS, STAYS, WHEN, buildLapFramesPk3, framesText, lapFaults }
  from "../scenarios/netlapframes.mjs";

const rowsOf = (prefix, change = (marks) => marks) => CASES.flatMap((c, i) =>
  Array.from({ length: SPOTS }, (_, k) => {
    const laps = Array.from({ length: LAPS }, (_v, n) => [["B", 170 - n * c.stay],
      ["C", 170 - (n + 1) * c.stay]]).flat();
    const { x, y } = spotOf(i, k, CASES);
    return change([["T", 200], ["A", 170], ...laps], i, k)
      .map(([l, z]) => ({ c: prefix + l, x, y, z }));
  })).flat();
const server = marksAt(rowsOf(SAID), SAID, CASES);
const at00 = (change) => lapFaults(rowsOf(MARK, (m, i, k) => (i || k ? m : change(m))), server);

test("each case goes round a loop an A_Jump(256) closes, for a count only a server keeps", () => {
  assert.equal(CASES.length, 3 * STAYS.length);
  for (const c of CASES) {
    const text = framesText(c);
    assert.match(text, /Lap:[^]*A_JumpIfInventory\([^]*A_Jump\(256, "Lap"\)[^]*Out:/);
    assert.ok(text.includes(`    BAL1 E ${c.stay}\n`));
    assert.deepEqual(c.ways, ["ABBBBBCCCCC"]);
  }
  assert.ok(buildLapFramesPk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap3", "snap3threaded"]);
});

test("a client that made every lap's effects on their tics has no faults", () => {
  assert.deepEqual(lapFaults(rowsOf(MARK), server), []);
  assert.deepEqual(at00((m) => m.map(([l, z]) => [l, z - 9])), [], "all as late as its T");
  assert.deepEqual(at00((m) => m.map(([l, z]) => [l, l === "A" ? z - WHEN : z])), []);
});

test("a lap lost, an effect made twice, one off its tic and a missing T are each told", () => {
  const one = (change, key) => assert.deepEqual(at00(change),
    [`the ${CASES[0].name} case left ${key} at 1 of ${SPOTS} (spot 0)`]);
  one((m) => m.filter(([l], n) => !(l === "B" && n === 4)), `${LAPS - 1} of ${LAPS} "B"`);
  one((m) => [...m, ["A", 168]], "2 of 1 \"A\"");
  one((m) => m.map(([l, z]) => [l, l === "A" ? z - WHEN - 1 : z]),
    `a "A" over ${WHEN} tic early or late`);
  assert.ok(at00((m) => m.filter(([l]) => l !== "T"))[0].includes("no timed frame"));
  const off = [...rowsOf(MARK), { c: `${MARK}A`, x: 8, y: 8, z: 0 }];
  assert.deepEqual(lapFaults(off, server), ["1 markers stand off the spots"]);
});
