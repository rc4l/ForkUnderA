import { test } from "node:test";
import assert from "node:assert/strict";
import { END, END_MARK, END_TID, END_SPOT, SCRIPTS, endDecoration, endFaults, KINDS, SPARK, TICK, DECO, RANGE, CONFIGS, MIN_SPARKS, WALK_START, BY_SPOT, decoration, decorate, buildMap, buildRangeGatePk3, sparksOf, decorationsOf, gateFaults, reachedBy } from "../scenarios/netrangegate.mjs";

test("the configs are two players on snapshot level 3, plain and at 100 ms", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, c.lag || ""]), [["snap3", 2, 0, ""], ["snap3ping100", 2, 0, "100,100"]]);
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
    if (k.block) assert.ok(text.includes(`SMRT A 0 { A_SpawnItemEx("${TICK}"); return ${k.check}(${RANGE}, 2); }`));
    else if (k.check) assert.ok(text.includes(`SMRT A 0 ${k.check}(${RANGE}, 2)`));
    else assert.ok(!/A_Check/.test(text));
  }
  assert.deepEqual(KINDS.map((k) => [k.name, k.check, k.far]), [["SightNear", "A_CheckSightOrRange", false], ["SightFar", "A_CheckSightOrRange", true],
    ["RangeNear", "A_CheckRange", false], ["RangeFar", "A_CheckRange", true], ["PlainFar", null, true], ["RangeBy", "A_CheckRange", true], ["BlockFar", "A_CheckRange", true]]);
});

test("every spark class derives from the client-side spark", () => {
  const text = decorate();
  assert.match(text, new RegExp(`actor ${SPARK}\\s*\\{[^}]*\\+CLIENTSIDEONLY`));
  assert.match(text, new RegExp(`actor ${TICK}\\s*\\{[^}]*\\+CLIENTSIDEONLY`));
  for (const k of KINDS) assert.ok(text.includes(`actor ${SPARK}${k.name} : ${SPARK} {}`));
});

// [Doruk-Aksoy] The near row within the range of the first start, the far row past every start, and the walked-to one past the second start's range until the walk.
test("the near row stands within range of the first start, the others past every start", () => {
  const things = buildMap().textmap().split("thing").slice(1).map((t) => ({ x: +/x = (-?\d+)/.exec(t)[1], y: +/y = (-?\d+)/.exec(t)[1], type: +/type = (\d+)/.exec(t)[1] }));
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  assert.deepEqual([starts[1].x, starts[1].y], WALK_START, "the second start is the walker's");
  for (const k of KINDS) {
    const d = things.find((t) => t.type === k.ednum);
    assert.ok(d, k.name);
    for (const s of starts) {
      const dist = Math.hypot(d.x - s.x, d.y - s.y);
      if (k.by) assert.ok(dist > RANGE, `${k.name} at ${dist}`);
      else if (k.far || s === starts[1]) assert.ok(dist > 2 * RANGE, `${k.name} at ${dist}`);
      else assert.ok(dist < RANGE, `${k.name} at ${dist}`);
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
  const good = { ...all(8), SightFar: 0, RangeFar: 0, BlockFar: 0 };
  assert.deepEqual(gateFaults(all(1), good), []);
  assert.deepEqual(gateFaults(all(1), all(8)), [`8 ${SPARK}SightFar past A_CheckSightOrRange's range`, `8 ${SPARK}RangeFar past A_CheckRange's range`, `8 ${SPARK}BlockFar past A_CheckRange's range`]);
  assert.deepEqual(gateFaults(all(1), { ...good, PlainFar: MIN_SPARKS - 1 }), [`${MIN_SPARKS - 1} ${SPARK}PlainFar`]);
  assert.deepEqual(gateFaults({ ...all(1), RangeFar: 0 }, good), [`no ${DECO}RangeFar`]);
  assert.deepEqual(gateFaults(all(1), { ...good, RangeBy: 0 }), [`0 ${SPARK}RangeBy by the second player`]);
});

test("the walk reaches the decoration's range only near it", () => {
  assert.equal(reachedBy({ x: BY_SPOT[0], y: BY_SPOT[1] - RANGE + 1 }), true);
  assert.equal(reachedBy({ x: WALK_START[0], y: WALK_START[1] }), false);
  assert.equal(reachedBy(null), false);
});

// [Doruk-Aksoy] Activated, its loop checks first, the ending chain past the jump and the mark behind the check, where a mirror going on past a refused jump lands.
test("the ending decoration's check jumps to a chain that ends, its mark right behind", () => {
  const text = endDecoration();
  assert.match(text, new RegExp(`actor ${END} : SwitchableDecoration`));
  assert.match(text, new RegExp(`Active:\\s+SMRT A 1\\s+SMRT A 0 A_CheckRange\\(${RANGE}, "Gone"\\)\\s+SMRT A 0 A_SpawnItemEx\\("${END_MARK}"`));
  assert.match(text, /Gone:\s+TNT1 A 0\s+Stop/);
  assert.match(text, new RegExp(`actor ${END_MARK}\\s*\\{[^}]*\\+CLIENTSIDEONLY[\\s\\S]*TNT1 A -1`));
  assert.equal(SCRIPTS.length, 1);
  assert.ok(decorate().includes(`actor ${END} :`));
  const things = buildMap().textmap().split("thing").slice(1);
  const end = things.find((t) => new RegExp(`type = 30118`).test(t));
  assert.ok(end && end.includes(`id = ${END_TID}`));
  assert.ok(Math.hypot(END_SPOT[0] - BY_SPOT[0], END_SPOT[1] - BY_SPOT[1]) > 2 * RANGE, "past the walker's range");
});

test("after the end a machine holds neither the decoration nor a mark", () => {
  assert.deepEqual(endFaults({ actors: [{ c: "DoomPlayer" }] }, { thinkers: [] }), []);
  assert.deepEqual(endFaults({ actors: [{ c: END, mirror: 1 }] }, { thinkers: [{ class: END_MARK, count: 3 }] }), [`1 ${END} left`, `3 ${END_MARK} from a mirror going on past its check`]);
  assert.deepEqual(endFaults(null, null), []);
});
