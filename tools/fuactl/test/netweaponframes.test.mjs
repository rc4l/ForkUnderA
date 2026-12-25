// [Kaori-Chani] netweaponframes' weapon, the holds read from its layer, and its fixture's faults.
import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, WEAPON, FRAMES, MIN_HOLDS, MAX_OFF, MAX_FAR, CONFIGS, JITTER_MS,
  buildWeaponFramesPk3,
  framesOf, holdsOf, sortHolds, sortText, meanOff,
  frameFaults } from "../scenarios/netweaponframes.mjs";

// [Kaori-Chani] Frames by letter, A for Ready's and . for none, a tic each, from tic 10.
const seen = (text, from = 10) => [...text].map((ch, i) => ({ tic: from + i,
  frame: ch === "." ? null : ch.charCodeAt(0) - 65 }));
const CYCLE = "BCCDDDDEEEEEEE";

test("the weapon fires a 1, 2, 4 and 7 tic state and fires again while held", () => {
  assert.match(DECORATE, new RegExp(`^actor ${WEAPON} : Weapon\\n`));
  assert.match(DECORATE,
    /PISG B 1\n\t\tPISG C 2\n\t\tPISG D 4\n\t\tPISG E 7\n\t\tPISG A 0 A_ReFire/);
  assert.ok(buildWeaponFramesPk3().length > 0);
});

test("a read gives the weapon layer's frame, not the flash's", () => {
  const reply = { layers: [{ layer: 1000, frame: 5 }, { layer: 1, frame: 2 }] };
  assert.deepEqual(framesOf([{ tic: 3, replies: [reply] }, { tic: 4, replies: [{ layers: [] }] }]),
    [{ tic: 3, frame: 2 }, { tic: 4, frame: null }]);
});

test("the holds are each frame's tics, the first and last of the read cut", () => {
  assert.deepEqual(holdsOf(seen(CYCLE + CYCLE)), [[1], [2, 2], [4, 4], [7]]);
});

test("a frame passed without showing is a hold of none", () => {
  assert.deepEqual(holdsOf(seen("EECCDDDD")), [[0], [2], [], []]);
  assert.deepEqual(holdsOf(seen("CCDEB")), [[], [], [1], [1]]);
});

test("a missed tic cuts the holds either side of it", () => {
  assert.deepEqual(holdsOf([...seen("BCCD"), ...seen("DDEEEEEEEB", 20)]), [[], [2], [], [7]]);
});

test("Ready and an empty layer pass no frames", () => {
  assert.deepEqual(holdsOf(seen("AABCCAA")), [[1], [2], [], []]);
  assert.deepEqual(holdsOf(seen("D..B")), [[], [], [], []]);
});

test("holds sort into exact, never shown and off by 2 or more", () => {
  assert.deepEqual(sortHolds([2, 2, 1, 0, 4], 2),
    { holds: 5, exact: 2, never: 1, far: 1, off: 5 });
  assert.match(sortText(FRAMES.map((t) => sortHolds([t], t))),
    /^1-tic 1\/1 exact, 0 never shown, 0 off by 2 or more; 2-tic /);
});

test("the figures count only with a sound server and a watching observer", () => {
  const good = FRAMES.map((t) => sortHolds(Array(MIN_HOLDS).fill(t), t));
  const late = FRAMES.map((t) => sortHolds(Array(MIN_HOLDS).fill(t + 1), t));
  assert.deepEqual(frameFaults(good, good, false),
    ["the observer isn't watching the player, so the fixture is invalid"]);
  assert.equal(frameFaults(late, good, true).length, FRAMES.length);
  assert.match(frameFaults(late, good, true)[0], /^the server held 15 1-tic frames another length/);
  const none = FRAMES.map((t) => sortHolds([], t));
  assert.equal(frameFaults(none, none, true).length, 2 * FRAMES.length);
});

test("holds off by MAX_OFF of a tic on average fail, or more than MAX_FAR by 2 or more", () => {
  const good = FRAMES.map((t) => sortHolds(Array(20).fill(t), t));
  const off = (n, by = 1) => FRAMES.map((t) => sortHolds([...Array(n).fill(t + by),
    ...Array(20 - n).fill(t)], t));
  assert.equal(meanOff([]), 0);
  assert.equal(meanOff(good), 0);
  assert.equal(meanOff(off(10)), MAX_OFF);
  assert.deepEqual(frameFaults(good, off(9), true), []);
  assert.deepEqual(frameFaults(good, off(10), true),
    ["the weapon's frames are off by 0.50 tics a hold, 0 of them by 2 or more"]);
  const far = (n) => [off(n, 2)[0], ...good.slice(1)];
  assert.deepEqual(frameFaults(good, far(MAX_FAR), true), []);
  assert.deepEqual(frameFaults(good, far(MAX_FAR + 1), true),
    ["the weapon's frames are off by 0.05 tics a hold, 2 of them by 2 or more"]);
});

test("legacy and level 3, each with the observer's link clean and jittered", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.jitter ?? ""]), [["legacy", ""],
    ["legacyjitter", `0,${JITTER_MS}`], ["snap3", ""], ["snap3jitter", `0,${JITTER_MS}`]]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 0, 3, 3]);
});
