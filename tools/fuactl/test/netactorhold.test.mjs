import { test } from "node:test";
import assert from "node:assert/strict";
import { DRAWN, bestLag, drawnFaults, longestRest, offAt, samplesOf, sinceHeld } from "../scenarios/netactorhold.mjs";

const TIC = 1000 / 35;
// [Doruk-Aksoy] A machine's samples of a class that changes picture every five tics, held for `held` tics from tic 20.
const play = ({ ms = 0, held = 30, cls = "ZxHold1", tics = 100, extra = {} } = {}) => Array.from({ length: tics }, (_, t) => {
  const own = t < 20 ? t : Math.max(20, t - held);
  return { ms: ms + t * TIC, sprite: { ZxHold0: `POSS${"ABCD"[Math.floor(t / 5) % 4]}`, [cls]: `POSS${"ABCD"[Math.floor(own / 5) % 4]}`, ...extra }, at: { [cls]: [own, 0] }, balls: 0 };
});

test("samplesOf keeps each class's picture and spot and counts the shots", () => {
  const [s] = samplesOf([{ ms: 5, replies: [{ actors: [{ c: "ZxHold1", sprite: "POSSA", x: 1, y: 2 }, { c: "ZxHoldBall", sprite: "BAL1A", x: 0, y: 0 }] }] }]);
  assert.deepEqual(s, { ms: 5, sprite: { ZxHold1: "POSSA", ZxHoldBall: "BAL1A" }, at: { ZxHold1: [1, 2], ZxHoldBall: [0, 0] }, balls: 1 });
  assert.equal(samplesOf([{ ms: 1, replies: [null] }])[0].balls, 0);
});

test("a client that trails the server by one lag is found at it with nothing off", () => {
  const got = bestLag(play(), play({ ms: 100 }), ["ZxHold0", "ZxHold1"]);
  assert.equal(got.total, 0);
  assert.ok(Math.abs(got.lag - 100) <= TIC);
  assert.deepEqual(drawnFaults(play(), play({ ms: 100 }), ["ruler", "long"], { slack: 0 }).faults, []);
});

test("samples from before the server's first count for nothing", () => {
  assert.deepEqual(offAt(play({ ms: 1e6 }), play(), ["ZxHold1"], 0), { ZxHold1: 0 });
});

test("a client that ran a held actor on is told off for it, the ruler not", () => {
  const { faults } = drawnFaults(play(), play({ ms: 60, held: 0 }), ["ruler", "long"], { slack: 4 });
  assert.equal(faults.length, 1);
  assert.match(faults[0], /the long actor otherwise/);
});

test("an actor a client never drew is named", () => {
  assert.match(drawnFaults(play(), play(), ["ruler", "demon"], { slack: 4 }).faults[0], /never drew the demon/);
});

test("the longest rest is the hold and what was left of its frame", () => {
  assert.equal(longestRest(play({ held: 30 }), "ZxHold1"), 31);
  assert.equal(longestRest([], "ZxHold1"), 0);
});

test("every actor judged is one the map has", () => assert.equal(new Set(DRAWN).size, DRAWN.length));

test("a client whose mirrors lead the server's sample is found at a lag below nought", () => {
  const got = bestLag(play({ ms: 100 }), play({ ms: 40 }), ["ZxHold0", "ZxHold1"]);
  assert.equal(got.total, 0);
  assert.ok(got.lag < 0 && got.lag > -100, String(got.lag));
});

test("a fault names the first samples off and what the server showed", () => {
  assert.match(drawnFaults(play(), play({ held: 0 }), ["ruler", "long"], { slack: 4 }).faults[0], /tics \(\d+: POSSB for POSSA, \d+: /);
});

test("a tic of jitter passes, a hold two tics too long or short does not", () => {
  const off = (by) => drawnFaults(play(), play({ held: 30 + by }), ["ruler", "long"], { slack: 4 }).faults.length;
  assert.deepEqual([-2, -1, 0, 1, 2].map(off), [1, 0, 0, 0, 1]);
});

test("samples count from the tic the holds began on", () => {
  const server = play();
  server.slice(20).forEach((s) => { s.sprite.ZxHoldFaller = "POSSA"; });
  assert.equal(sinceHeld(server, play()).length, 80);
  assert.equal(sinceHeld(play(), play()).length, 100);
});

test("a hold told late passes where loss allows it, not without, and never one still wrong at the end", () => {
  const late = play().map((s, i) => (i >= 25 && i < 40 ? { ...s, sprite: { ...s.sprite, ZxHold1: "POSSD" } } : s));
  const lossy = { slack: 5, late: 28, jitter: 2 };
  assert.equal(drawnFaults(play(), late, ["ruler", "long"], lossy).faults.length, 0);
  assert.equal(drawnFaults(play(), late, ["ruler", "long"], { slack: 5, jitter: 2 }).faults.length, 1);
  const wrong = play().map((s, i) => (i >= 85 ? { ...s, sprite: { ...s.sprite, ZxHold1: "TNT1A" } } : s));
  assert.equal(drawnFaults(play(), wrong, ["ruler", "long"], lossy).faults.length, 1);
});
