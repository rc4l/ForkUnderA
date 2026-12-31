import { test } from "node:test";
import assert from "node:assert/strict";
import { CELLS, SHOTS } from "../scenarios/actorhold.mjs";
import { CUT_HOLDS, DRAWN, begin, bestLag, crumbFaults, cutMissed, deathsOff, drawnFaults, longestRest, offAt, referenceFaults, restFaults, samplesOf, shownPast, sinceHeld } from "../scenarios/netactorhold.mjs";

const TIC = 1000 / 35;
// [Doruk-Aksoy] A machine's samples of a class that changes picture every five tics, held for `held` tics from tic 20.
const play = ({ ms = 0, held = 30, cls = "ZxHold1", tics = 100, extra = {} } = {}) => Array.from({ length: tics }, (_, t) => {
  const own = t < 20 ? t : Math.max(20, t - held);
  return { tic: t, ms: ms + t * TIC, sprite: { ZxHold0: `POSS${"ABCD"[Math.floor(t / 5) % 4]}`, [cls]: `POSS${"ABCD"[Math.floor(own / 5) % 4]}`, ...extra }, at: { [cls]: [own, 0] }, balls: 0 };
});

test("samplesOf keeps each class's picture and spot and counts the shots", () => {
  const [s] = samplesOf([{ tic: 7, ms: 5, replies: [{ actors: [{ c: "ZxHold1", sprite: "POSSA", x: 1, y: 2 }, { c: "ZxHoldBall", sprite: "BAL1A", x: 0, y: 0 }] }] }]);
  assert.deepEqual(s, { tic: 7, ms: 5, sprite: { ZxHold1: "POSSA", ZxHoldBall: "BAL1A" }, at: { ZxHold1: [1, 2], ZxHoldBall: [0, 0] }, balls: 1 });
  assert.equal(samplesOf([{ tic: 7, ms: 1, replies: [null] }])[0].balls, 0);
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
  const { tics, ms } = longestRest(play({ held: 30 }), "ZxHold1");
  assert.deepEqual([tics, Math.round(ms / TIC)], [30, 30]);
  assert.equal(longestRest(play({ held: 30 }).filter((s) => s.tic % 3 === 0 || s.tic === 20), "ZxHold1").tics >= 28, true);
  assert.deepEqual(longestRest([], "ZxHold1"), { tics: 0, ms: 0 });
});

test("a held shot whose Death stands is off its free twin's", () => {
  const cls = (name) => `ZxHold${CELLS.find((c) => c.name === name).k}`;
  const world = (over = {}) => Array.from({ length: 30 }, (_, t) => {
    const look = (from) => (t < 10 ? "BAL1A" : t < from + 15 ? `BAL1${"CDE"[Math.max(Math.floor((t - from) / 5), 0)]}` : undefined);
    return { sprite: Object.fromEntries(Object.entries(SHOTS).flat().map((n) => [cls(n), look(over[n] ?? 10)])) };
  });
  assert.deepEqual(deathsOff(world()), { bolt: 0, boltever: 0, dartever: 0, bouncer: 0 });
  assert.equal(deathsOff(world({ freebouncer: 99 })).bouncer, 15);
  assert.equal(deathsOff(world().slice(0, 9)).bolt, 9);
  assert.deepEqual(deathsOff(world({ bolt: 14 })), { bolt: 12, boltever: 0, dartever: 0, bouncer: 0 });
});

test("a request a lossy link took is made again, and one never heard gives up", async () => {
  const run = async (heardAt) => {
    let asked = 0, tics = 0;
    const ok = await begin({}, {}, { text: () => (asked >= heardAt ? "zxbegan" : "") }, { exec: async () => { asked++; }, waitTics: async (_, n) => { tics += n; }, asks: 3, patience: 10 });
    return [ok, asked, tics];
  };
  assert.deepEqual(await run(1), [true, 1, 0]);
  assert.deepEqual(await run(2), [true, 2, 10]);
  assert.deepEqual(await run(9), [false, 3, 30]);
});

test("a server's rest is judged by its own tics and a client's by the server's clock", () => {
  const rest = (tics, clock = tics) => ({ tics, ms: clock * TIC }), names = ["the server", "the player"];
  assert.deepEqual(restFaults([rest(70), rest(72)], names, 5), []);
  assert.deepEqual(restFaults([rest(70, 63), rest(66, 63)], names, 5), []);
  assert.match(restFaults([rest(63), rest(63)], names, 5).join(), /^the server: the walker rested 63 tics, not 70$/);
  assert.match(restFaults([rest(70), rest(50)], names, 5).join(), /^the player: the walker rested 50 tics by the clock, not the server's 70$/);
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

test("a link cut that doesn't cover the whole shortest hold is a fault", () => {
  const server = play();
  server.slice(20).forEach((s) => { s.sprite.ZxHoldFaller = "POSSA"; });
  assert.deepEqual(cutMissed(server, 10, 32), []);
  assert.deepEqual(cutMissed(server, 20, 16), []);
  for (const [from, tics] of [[21, 32], [10, 25]]) assert.match(cutMissed(server, from, tics)[0], /missed the hold begun at 20/);
  assert.equal(cutMissed(play(), 10, 32).length, 1);
});

test("wherever in the clock's round the cuts begin to end, one ends in each of its states", () => {
  for (let at = 0; at < 20; at++) {
    const states = CUT_HOLDS.map((tics) => Math.floor(((at + tics) % 20) / 5));
    assert.equal(new Set(states).size, 4, `from ${at}`);
  }
});

test("the shorter actor's picture is read on the first tic past the cut", () => {
  const server = play({ cls: "ZxHold2", held: 15 });
  assert.equal(shownPast(server, 38), server[38].sprite.ZxHold2);
  assert.equal(shownPast(server.filter((s) => s.tic !== 38), 38), server[39].sprite.ZxHold2);
  assert.equal(shownPast(server, 1000), "nothing");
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

test("a change told late passes on a machine that skipped half its samples, and one wrong to the end does not", () => {
  const lossy = { slack: 5, late: 28, jitter: 2 }, half = (list) => list.filter((_, i) => i % 2 === 0);
  const wrongFrom = (from, to) => half(play().map((s, i) => (i >= from && i < to ? { ...s, sprite: { ...s.sprite, ZxHold1: "TNT1A" } } : s)));
  assert.equal(drawnFaults(play(), wrongFrom(42, 62), ["ruler", "long"], lossy).faults.length, 0);
  assert.equal(drawnFaults(play(), wrongFrom(80, 100), ["ruler", "long"], lossy).faults.length, 1);
});

test("an actor removed while held leaves none of its last frame's effects, the others one each", () => {
  const rows = (...n) => n.flatMap((k, i) => Array.from({ length: k }, () => ({ c: `ZxHoldMark${i}` })));
  assert.deepEqual(crumbFaults(rows(0, 1, 1)), []);
  assert.deepEqual(crumbFaults(rows(1, 1, 2)), ["the actor held until it was removed left 1 of its last frame's effects, not 0", "the actor never held left 2 of its last frame's effects, not 1"]);
  assert.equal(crumbFaults(null).length, 2);
});

test("a server that takes a client to hold what it was never told is named, over every report, and one that never checked is too", () => {
  const line = (a, b, c, d) => `[snap] reference check: ${a} in flight, ${b} DIFFER | ${c} at rest, ${d} DIFFER | 64 psprites, 0 DIFFER\n`;
  assert.deepEqual(referenceFaults(line(9, 0, 40, 0) + line(5, 0, 20, 0)), []);
  assert.deepEqual(referenceFaults(line(9, 0, 40, 3) + line(5, 2, 20, 0)), ["it took a client to hold otherwise than told for 2 of 14 records in flight and 3 of 60 at rest"]);
  for (const log of [undefined, "", line(0, 0, 0, 0)]) assert.deepEqual(referenceFaults(log), ["its reference check never ran"]);
});
