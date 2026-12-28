import { test } from "node:test";
import assert from "node:assert/strict";
import { FLOOR_TAG, CEIL_TAG, WAGGLE, MAX_MOVE, STRINGS, PREFIX, SLACK_TICS, SLACK_GAP, FLAKE_TICS, SNAP_OFF_TICS, buildNetReverseGravityWad, buildScripts, measureScript, waggleScript, readingIn, judgeReadings, keptPace, STALL_MS, BURST_TICS, CONFIGS, GRAVITY, TAKE, FLOOR_GO, FLIP, CEIL_GO, MEASURE, MEASURE_HERE } from "../scenarios/netreversegravity.mjs";
import { readWad } from "../src/udmf.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { PCD } from "../src/acs.mjs";

test("the map holds the waggling floor's and ceiling's tagged squares, three starts and the scripts", () => {
  const lumps = readWad(buildNetReverseGravityWad());
  assert.deepEqual(lumps.map((l) => l.name).slice(0, 2), ["MAP01", "TEXTMAP"]);
  const textmap = lumps.find((l) => l.name === "TEXTMAP").data.toString("latin1");
  for (const tag of [FLOOR_TAG, CEIL_TAG]) assert.match(textmap, new RegExp(`id = ${tag};`));
  for (const type of [1, 2, 3]) assert.match(textmap, new RegExp(`type = ${type};`));
  const behavior = lumps.find((l) => l.name === "BEHAVIOR").data;
  for (const s of STRINGS) assert.ok(behavior.includes(Buffer.from(s, "latin1")), s);
});

test("the scripts tag, start each waggle, flip and measure on the server and on the client", () => {
  const scripts = buildScripts();
  assert.deepEqual(scripts.map((s) => s.number), [TAKE, FLOOR_GO, FLIP, CEIL_GO, MEASURE, MEASURE_HERE]);
  assert.ok(scripts[2].code.includes(PCD.SETACTORPOSITION));
  assert.deepEqual(scripts[1].code, waggleScript(SPECIAL.Floor_Waggle, FLOOR_TAG));
  assert.deepEqual(scripts[3].code, waggleScript(SPECIAL.Ceiling_Waggle, CEIL_TAG));
  assert.ok(scripts[1].code.includes(WAGGLE.height) && scripts[1].code.includes(WAGGLE.speed));
  // [MGOOOOOO] The waggle's fastest tic stays under PIT_FloorDrop's 9 units, so a still rider follows it.
  assert.ok(MAX_MOVE < 9 && MAX_MOVE > 4, String(MAX_MOVE));
  assert.equal(scripts[4].args, 3);
  assert.notDeepEqual(scripts[4].code, scripts[5].code, "each copy's jumps land in its own code");
  const words = measureScript(0);
  assert.ok(words.includes(PCD.GETACTORCEILINGZ) && words.includes(PCD.GETACTORFLOORZ));
  assert.equal(PREFIX["late ride"], STRINGS.indexOf("late ride"));
});

test("a reading is read out of the log in map units", () => {
  assert.deepEqual(readingIn("x\nplayer ride flag 1 off 3 worst 524288\n", "player ride"), { flag: 1, off: 3, worst: 8 });
  assert.equal(readingIn("server rest flag 1 off 0 worst 0", "player rest"), null);
});

const exact = (flag) => ({ flag, off: 0, worst: 0 });
const allExact = () => ({
  "server upright": exact(0), "player upright": exact(0), "observer upright": exact(0),
  "server rest": exact(1), "player rest": exact(1), "observer rest": exact(1),
  "server ride": exact(1), "player ride": exact(1), "observer ride": exact(1), "late ride": exact(1),
});

test("every machine on its ground passes", () => {
  assert.deepEqual(judgeReadings(allExact()), []);
});

test("the server and the player's client must be exact, and a missing or unflipped reading is named", () => {
  const r = { ...allExact(), "player ride": { flag: 1, off: 4, worst: 7.5 }, "server rest": null, "observer rest": exact(0) };
  assert.deepEqual(judgeReadings(r), ["server rest logged nothing", "observer rest read the player's flag 0, not 1", "player ride held the player off its ground 4 tics, by up to 7.50"]);
});

test("the player's client may stand off a moving ground a tic or two, upright or flipped, but never at rest", () => {
  const off = (flag, ticks) => ({ flag, off: ticks, worst: 12.2 });
  assert.deepEqual(judgeReadings({ ...allExact(), "player upright": off(0, FLAKE_TICS), "player ride": off(1, FLAKE_TICS) }), []);
  assert.equal(judgeReadings({ ...allExact(), "player ride": off(1, FLAKE_TICS + 1) }).length, 1);
  assert.equal(judgeReadings({ ...allExact(), "player upright": off(0, FLAKE_TICS + 1) }).length, 1);
  for (const name of ["player rest", "server ride", "server upright"]) assert.equal(judgeReadings({ ...allExact(), [name]: off(name.endsWith("upright") ? 0 : 1, 1) }).length, 1, name);
});

test("the observer and the late joiner are held to the observer's upright rider", () => {
  // [MGOOOOOO] Exact upright allows a flipped flake of FLAKE_TICS, however far, and no more.
  assert.deepEqual(judgeReadings({ ...allExact(), "observer ride": { flag: 1, off: FLAKE_TICS, worst: 12.44 } }), []);
  assert.deepEqual(judgeReadings({ ...allExact(), "late ride": { flag: 1, off: FLAKE_TICS + 1, worst: 6 } }),
    [`late ride held the player off its ceiling ${FLAKE_TICS + 1} tics by up to 6.00, where the observer held it off the floor 0 tics by up to 0.00`]);
  // [MGOOOOOO] An upright rider a tic behind allows the same, and a little slack, but no further off.
  const lagging = { ...allExact(), "observer upright": { flag: 0, off: 140, worst: 8 } };
  assert.deepEqual(judgeReadings({ ...lagging, "observer ride": { flag: 1, off: 140, worst: 8 }, "late ride": { flag: 1, off: 130 + SLACK_TICS, worst: 8 } }), []);
  assert.deepEqual(judgeReadings({ ...lagging, "observer ride": { flag: 1, off: 140, worst: 8 + SLACK_GAP } }), []);
  assert.equal(judgeReadings({ ...lagging, "observer ride": { flag: 1, off: 140, worst: 8.5 + SLACK_GAP } }).length, 1);
  assert.equal(judgeReadings({ ...lagging, "observer ride": { flag: 1, off: 141 + SLACK_TICS, worst: 8 } }).length, 1);
});

test("at level 3 the observer and the late joiner have a limit of their own", () => {
  const off = (tics) => ({ flag: 1, off: tics, worst: 6 });
  for (const upright of [exact(0), { flag: 0, off: 69, worst: 8 }]) {
    const r = { ...allExact(), "observer upright": upright };
    const held = { ...r, "observer ride": off(SNAP_OFF_TICS), "late ride": off(SNAP_OFF_TICS) };
    assert.deepEqual(judgeReadings(held, true), []);
    assert.deepEqual(judgeReadings({ ...r, "late ride": off(SNAP_OFF_TICS + 1) }, true),
      ["late ride held the player off its ceiling 25 tics, past 24, by up to 6.00"]);
    assert.equal(judgeReadings({ ...r, "observer ride": off(61) }, true).length, 1);
  }
});

test("the snapshot netcode runs at the low gravity a 100 ms replay cannot recover from, legacy at Doom's own", () => {
  const byName = Object.fromEntries(CONFIGS.map((c) => [c.name, c.serverCvars]));
  assert.equal(byName.snap3ping100.sv_gravity, GRAVITY.sv_gravity);
  assert.equal(byName.legacy.sv_gravity, undefined);
  assert.equal(byName.ping100.sv_gravity, undefined);
  assert.ok(GRAVITY.sv_gravity < 800);
});

test("a client that stalled, or runs the burst of tics after a stall, did not keep pace", () => {
  assert.equal(keptPace([]), true);
  assert.equal(keptPace([[1000, 70]]), true);
  assert.equal(keptPace([[1000, 70], [1100, 73], [1100 + STALL_MS, 91]]), true);
  assert.equal(keptPace([[1000, 70], [1001 + STALL_MS, 70]]), false, "no answer for too long");
  assert.equal(keptPace([[1000, 70], [1100, 73 + BURST_TICS]]), true);
  assert.equal(keptPace([[1000, 70], [1100, 74 + BURST_TICS]]), false, "tics run faster than time");
  assert.equal(keptPace([[1000, 70], [1100, 73], [1200, 143], [1300, 146]]), false, "one burst among good samples");
});