import { test } from "node:test";
import assert from "node:assert/strict";
import { KINDS, SPARK, DECO, RANGE, CONFIGS, MIN_SPARKS, decoration, decorate, buildMap, buildRangeGatePk3, sparksOf, decorationsOf, gateFaults } from "../scenarios/netrangegate.mjs";

test("the configs are snapshot level 3, plain and at 100 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, c.lag || ""]), [["snap3", 1, 1, ""], ["snap3ping100", 1, 1, "100,100"]]);
  for (const c of CONFIGS) {
    assert.equal(c.serverCvars.fua_snap, 1);
    assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
  }
});

// [Doruk-Aksoy] The check jumps 2 states, past the spawner to the lit frame, as DnD's torches do; the plain one has no check to skip it.
test("each checked decoration jumps past its spawner, the plain one has no check", () => {
  for (const k of KINDS) {
    const text = decoration(k);
    assert.match(text, new RegExp(`SMRT A 0 A_SpawnItemEx\\("${SPARK}${k.name}"[^\\n]*\\n\\s+SMRT A 2 bright\\s+Goto Spawn\\+1`));
    if (k.check) assert.ok(text.includes(`SMRT A 0 ${k.check}(${RANGE}, 2)`));
    else assert.ok(!/A_Check/.test(text));
  }
  assert.deepEqual(KINDS.map((k) => [k.name, k.check, k.far]), [["SightNear", "A_CheckSightOrRange", false], ["SightFar", "A_CheckSightOrRange", true],
    ["RangeNear", "A_CheckRange", false], ["RangeFar", "A_CheckRange", true], ["PlainFar", null, true]]);
});

test("every spark class derives from the client-side spark", () => {
  const text = decorate();
  assert.match(text, new RegExp(`actor ${SPARK}\\s*\\{[^}]*\\+CLIENTSIDEONLY`));
  for (const k of KINDS) assert.ok(text.includes(`actor ${SPARK}${k.name} : ${SPARK} {}`));
});

// [Doruk-Aksoy] The near row within the range of every start and the far row past it, so the check alone decides.
test("the near row stands within range of the starts and the far row past it", () => {
  const things = buildMap().textmap().split("thing").slice(1).map((t) => ({ x: +/x = (-?\d+)/.exec(t)[1], y: +/y = (-?\d+)/.exec(t)[1], type: +/type = (\d+)/.exec(t)[1] }));
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const k of KINDS) {
    const d = things.find((t) => t.type === k.ednum);
    assert.ok(d, k.name);
    for (const s of starts) {
      const dist = Math.hypot(d.x - s.x, d.y - s.y);
      assert.ok(k.far ? dist > 2 * RANGE : dist < RANGE, `${k.name} at ${dist}`);
    }
  }
  assert.ok(buildRangeGatePk3().length > 0);
});

test("counts are read by decoration name, other classes left out", () => {
  const reply = { thinkers: [{ class: `${SPARK}SightNear`, count: 7 }, { class: "DoomPlayer", count: 2 }] };
  assert.equal(sparksOf(reply).SightNear, 7);
  assert.equal(sparksOf(reply).PlainFar, 0);
  const actors = { actors: [{ c: `${DECO}PlainFar`, mirror: 1 }, { c: `${SPARK}SightNear` }, { c: "DoomPlayer" }] };
  assert.equal(decorationsOf(actors).PlainFar, 1);
  assert.equal(decorationsOf(actors).SightNear, 0, "a spark is not its decoration");
});

test("a checked far decoration must hold no sparks, every other at least MIN_SPARKS", () => {
  const all = (n) => Object.fromEntries(KINDS.map((k) => [k.name, n]));
  const good = { ...all(8), SightFar: 0, RangeFar: 0 };
  assert.deepEqual(gateFaults(all(1), good), []);
  assert.deepEqual(gateFaults(all(1), all(8)), [`8 ${SPARK}SightFar past A_CheckSightOrRange's range`, `8 ${SPARK}RangeFar past A_CheckRange's range`]);
  assert.deepEqual(gateFaults(all(1), { ...good, PlainFar: MIN_SPARKS - 1 }), [`${MIN_SPARKS - 1} ${SPARK}PlainFar`]);
  assert.deepEqual(gateFaults({ ...all(1), RangeFar: 0 }, good), [`no ${DECO}RangeFar`]);
});
