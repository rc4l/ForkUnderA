// [Kaori-Chani] A Death's effects before a jump in its first tic: the cases and their Deaths.
import test from "node:test";
import assert from "node:assert/strict";
import { CASES, CONFIGS, DEATHS, KINDS, buildFirstFramesPk3, deathText }
  from "../scenarios/netfirstframes.mjs";
import { DIES, MARK, SAID, SPOTS, clientFaults, decorateOf, marksAt, serverFaults, spotOf }
  from "../scenarios/netlastframes.mjs";

test("each Death's first tic ends in a timed frame, every jump to a label it has", () => {
  for (const { death } of DEATHS) {
    const text = deathText({ death });
    for (const [, to] of death.join(" ").matchAll(/"(\w+)"|Goto (\w+)/g))
      if (to) assert.ok(text.includes(`  ${to}:\n`), to);
    assert.equal(text.match(new RegExp(`${MARK}T`, "g")).length,
      death.filter((w) => /^(Rest|Only) /.test(w)).length);
  }
  assert.ok(deathText(DEATHS.find((d) => d.name === "meeting")).includes("    Goto Big\n  Go:\n"));
  assert.equal(CASES.length, KINDS.length * DEATHS.length);
  assert.ok(KINDS.every((k) => DIES[k] || (k === "shot")));
  assert.match(decorateOf(CASES, deathText), /Loop\n {2}Death:\n/);
  assert.ok(buildFirstFramesPk3().length > 0);
});

test("a way one kind never drew is a fault only where no kind drew it", () => {
  const rows = (kinds) => CASES.flatMap((c, i) => Array.from({ length: SPOTS }, (_, k) => {
    const { x, y } = spotOf(i, k, CASES), one = kinds.includes(c.kind);
    return ["T", ...c.ways[one ? 0 : k % c.ways.length]]
      .map((l) => ({ c: SAID + l, x, y, z: 100 }));
  }).flat());
  assert.deepEqual(serverFaults(rows(["monster"]), CASES), []);
  const none = serverFaults(rows(KINDS), CASES), two = CASES.filter((c) => c.ways.length > 1);
  assert.equal(none.length, two.length);
  assert.ok(none.every((f) => /case went by "AC", nor any like it/.test(f)));
});

test("a client makes what each Death's own way does, and no other's", () => {
  const rows = (prefix, way) => CASES.flatMap((c, i) => Array.from({ length: SPOTS }, (_, k) => {
    const { x, y } = spotOf(i, k, CASES);
    return ["T", ...way(c, k)].map((l) => ({ c: prefix + l, x, y, z: 100 }));
  }).flat());
  const went = (c, k) => c.ways[k % c.ways.length];
  const saids = rows(SAID, went), server = marksAt(saids, SAID, CASES);
  assert.deepEqual(serverFaults(saids, CASES), []);
  assert.deepEqual(clientFaults(rows(MARK, went), server, CASES), []);
  const other = (c, k) => (/alike/.test(c.name) ? "A" : went(c, k));
  const faults = clientFaults(rows(MARK, other), server, CASES);
  assert.ok((faults.length > 0) && faults.every((f) => /alike case/.test(f)));
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap3", "snap3threaded", "snap3ping100",
    "snap3ping100loss", "snap3ping100deathloss", "snap3jitter", "snap3jitterthreaded",
    "snap3lateacks"]);
});
