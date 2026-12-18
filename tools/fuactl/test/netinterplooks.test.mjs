// [Kaori-Chani] The interpolated looks scenario: its two spinners, their states, its configs, and
// the judge of each read's blend from the tic before.
import test from "node:test";
import assert from "node:assert/strict";
import { SPINNER, SPINNER_ED, PLAIN, PLAIN_ED, STEP, VALUES, READS, BAR, DECORATE, CONFIGS,
  JITTER_MS,
  JUDGED, SPINNER_SPOT, PLAIN_SPOT, buildLooksMap, buildLooksPk3, wrap180, blendsFromTicBefore,
  blendCounts, looksFaults, blendDeltas, deltaList, readOrder, countsText }
  from "../scenarios/netinterplooks.mjs";

// [Kaori-Chani] A flagged row one tic's step on from its `from`, in every value.
const stepped = (over = {}) => ({ c: SPINNER, angle: 5, roll: -175, pitch: 30, dsx: 1.1,
  alpha: 0.5, from: { angle: 355, pitch: 27, roll: 175, sx: 1.09, sy: 1.09, alpha: 0.5317 },
  ...over });

test("the two spinners stand north of the starts, which face them", () => {
  const things = buildLooksMap().things;
  const at = (type) => things.filter((t) => t.type === type).map((t) => [t.x, t.y]);
  assert.deepEqual(at(SPINNER_ED), [SPINNER_SPOT]);
  assert.deepEqual(at(PLAIN_ED), [PLAIN_SPOT]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.angle === 90 && s.y < SPINNER_SPOT[1]);
  assert.ok(buildLooksPk3().toString("latin1").includes("decorate.txt"));
});

test("only the spinner carries the blend flags, and both step each look each tic", () => {
  const [flagged, plain] = DECORATE.split(`Actor ${PLAIN}`);
  for (const flag of ["+INTERPOLATEANGLES", "+INTERPOLATESCALE", "+INTERPOLATEALPHA"]) {
    assert.ok(flagged.includes(flag));
    assert.ok(!plain.includes(flag));
  }
  assert.ok(flagged.includes(`Actor ${SPINNER} ${SPINNER_ED}`));
  assert.ok(plain.startsWith(` ${PLAIN_ED}`));
  for (const half of [flagged, plain]) {
    assert.ok(half.includes("+ROLLSPRITE"));
    assert.ok(half.includes(`A_SetAngle(angle + ${STEP.angle})`));
    assert.ok(half.includes(`A_SetRoll(roll + ${STEP.roll})`));
    assert.ok(half.includes(`A_SetTranslucent(alpha - ${STEP.alpha})`));
    assert.ok(half.includes('A_JumpIf(alpha < 0.3, "Up")'));
    assert.ok(half.includes('A_JumpIf(alpha > 0.9, "Down")'));
    assert.equal((half.match(/ELEC A 1 /g) || []).length, 2, "one tic a step, either way");
  }
});

test("the configs are legacy, level 3, and level 3 jittered, legacy judged on what it runs", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3", "snap3jitter"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3, 3]);
  assert.deepEqual(CONFIGS.map((c) => c.jitter), [undefined, undefined, "40"]);
  assert.deepEqual(CONFIGS.map((c) => c.clientCvars?.fua_snap_debug_jumplog),
    [undefined, undefined, 1], "the jittered clients log their looks tic");
  assert.ok(JITTER_MS * 35 > 1000, "more than a tic at 35 a second");
  assert.deepEqual(JUDGED.legacy, ["angle", "pitch"]);
  assert.deepEqual(JUDGED.snap3, VALUES);
  assert.deepEqual(JUDGED.snap3jitter, VALUES);
});

test("each read takes the clients in turn, the first changing each read", () => {
  const clients = ["player", "observer"];
  assert.deepEqual(readOrder(clients, 0), ["player", "observer"]);
  assert.deepEqual(readOrder(clients, 1), ["observer", "player"]);
  assert.deepEqual(readOrder(clients, 2), ["player", "observer"]);
  assert.deepEqual(clients, ["player", "observer"]);
});

test("wrap180 holds a turn within a half turn either way", () => {
  assert.equal(wrap180(10), 10);
  assert.equal(wrap180(-350), 10);
  assert.equal(wrap180(350), -10);
  assert.equal(wrap180(190), -170);
});

test("a read blends from the tic before where each value sits a step past its from", () => {
  assert.deepEqual(blendsFromTicBefore(stepped()),
    { angle: true, roll: true, pitch: true, scale: true, alpha: true });
  // [Kaori-Chani] The pitch, scale and alpha run both ways, so a step back counts too.
  assert.deepEqual(blendsFromTicBefore(stepped({ pitch: 24, dsx: 1.08, alpha: 0.5634 })),
    { angle: true, roll: true, pitch: true, scale: true, alpha: true });
  assert.deepEqual(blendsFromTicBefore(stepped({ angle: 355, roll: 175, pitch: 27, dsx: 1.09,
    alpha: 0.5317 })), { angle: false, roll: false, pitch: false, scale: false, alpha: false });
  assert.equal(blendsFromTicBefore({ c: SPINNER, angle: 5 }), null);
  assert.equal(blendsFromTicBefore(null), null);
});

test("a view alpha is what a read's alpha blends to, where the row lists one", () => {
  assert.equal(blendsFromTicBefore(stepped({ alpha: 0.5317, valpha: 0.5 })).alpha, true);
  assert.equal(blendsFromTicBefore(stepped({ valpha: 0.5317 })).alpha, false);
});

test("a read's deltas are each value less its from, a turn held within a half turn", () => {
  const d = blendDeltas(stepped());
  assert.deepEqual([d.angle, d.roll, d.pitch].map((x) => +x.toFixed(6)), [10, 10, 3]);
  assert.deepEqual([d.scale, d.alpha].map((x) => +x.toFixed(6)), [0.01, -0.0317]);
  assert.equal(blendDeltas(stepped({ valpha: 0.5017 })).alpha.toFixed(4), "-0.0300");
  assert.equal(blendDeltas({ c: SPINNER, angle: 5 }), null);
});

test("deltaList gives one value's delta in each read, a read with no from as -", () => {
  const reads = [stepped(), null, stepped({ angle: 355, alpha: 0.6 })];
  assert.equal(deltaList(reads, "angle"), "10.0 - 0.0");
  assert.equal(deltaList(reads, "alpha"), "-0.032 - 0.068");
});

test("blendCounts counts each value's blends, a missing row counting for none", () => {
  const reads = [stepped(), stepped({ angle: 355 }), null, { c: SPINNER }];
  assert.deepEqual(blendCounts(reads), { angle: 1, pitch: 2, roll: 2, scale: 2, alpha: 2 });
});

test("a client faults a judged value under the bar, with all five counts", () => {
  const plain = [{ c: PLAIN, angle: 0, roll: 0 }, { c: PLAIN, angle: 30, roll: 30 }];
  const good = Array.from({ length: READS }, () => stepped());
  assert.deepEqual(looksFaults(good, plain, VALUES), []);
  const held = good.map((r, i) => (i < READS - BAR + 1 ? stepped({ roll: 175 }) : r));
  assert.deepEqual(looksFaults(held, plain, VALUES), [`${SPINNER} blends from the tic before in `
    + "angle 20/20, pitch 20/20, roll 15/20, scale 20/20, alpha 20/20; under 16 in roll",
  `${SPINNER}'s roll, current - from by read: ${"0.0 ".repeat(5)}${"10.0 ".repeat(14)}10.0`]);
  assert.deepEqual(looksFaults(held, plain, ["angle", "pitch"]), []);
});

test("the unflagged twin must list no from, and must turn and roll", () => {
  const good = Array.from({ length: READS }, () => stepped());
  const still = [{ c: PLAIN, angle: 30, roll: 0 }, { c: PLAIN, angle: 30, roll: 0, from: {} }];
  assert.deepEqual(looksFaults(good, still, VALUES), [`${PLAIN} lists a \`from\`, with no blend `
    + "flag", `${PLAIN}'s angle never turned across the reads`,
  `${PLAIN}'s roll never turned across the reads`]);
});

test("countsText gives a client's five counts in order, as the PASS line shows them", () => {
  const reads = [stepped(), stepped({ angle: 355 }), null];
  assert.equal(countsText(reads), "angle 1/3, pitch 2/3, roll 2/3, scale 2/3, alpha 2/3");
});
