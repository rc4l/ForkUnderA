// [Kaori-Chani] Trails told once and drawn by the client's own walk: their frames, and what counts
// as off the server's way.
import test from "node:test";
import assert from "node:assert/strict";
import { SPOTS, WHEN, spotOf } from "../scenarios/netlastframes.mjs";
import { CASES, CONFIGS, FIRST, ROWS, SECOND, buildFirstRecordPk3, framesText, offFaults }
  from "../scenarios/netfirstrecordframes.mjs";

test("a trail lives fewer tics than a new mirror walks, with a jump it draws itself", () => {
  assert.equal(CASES.length, ROWS);
  assert.ok(FIRST + SECOND + 1 < 16);
  for (const c of CASES) {
    assert.equal(c.start, `    BAL1 A ${FIRST}\n`);
    assert.match(framesText(c), new RegExp(`BAL1 C ${SECOND} .*\\n`));
    assert.equal(framesText(c).match(/A_Jump\(128, "Go"\)/g).length, 1);
  }
  const pk3 = buildFirstRecordPk3().toString("latin1");
  assert.ok(pk3.includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => [c.name, typeof c.meanwhile]), [["snap3remake", "function"]]);
});

test("another branch, a second one and a late one are faults, a lost one is counted", () => {
  const cases = CASES.slice(0, 1), lost = { n: 0 };
  const said = Array.from({ length: SPOTS }, () => [["A", 0], ["B", 0], ["T", 9]]);
  const row = (l, k, z = (l === "T") ? 9 : 0) => ({ c: `ZxLastMark${l}`, ...spotOf(0, k, cases),
    z });
  const good = Array.from({ length: SPOTS }, (_, k) => ["A", "B", "T"].map((l) => row(l, k)))
    .flat();
  const faults = (rows) => offFaults(rows, { at: [said] }, cases, lost);
  assert.deepEqual(faults(good), []);
  assert.equal(lost.n, 0);
  assert.deepEqual(faults(good.slice(3)), []);
  assert.equal(lost.n, 3);
  assert.deepEqual(faults([...good, row("C", 2)]),
    [`trail 0 made C, which the server's didn't, at 1 of ${SPOTS} (spot 2)`]);
  assert.deepEqual(faults([...good, row("T", 4)]),
    [`trail 0 made T twice at 1 of ${SPOTS} (spot 4)`]);
  assert.deepEqual(faults([row("A", 0, WHEN + 1), ...good.slice(1)]),
    [`trail 0 made one over ${WHEN} tics early or late at 1 of ${SPOTS} (spot 0)`]);
});
