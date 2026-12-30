import { test } from "node:test";
import assert from "node:assert/strict";
import { ANSWERS, CELLS, DECORATE, FACES, HOLD, SHOTS, SIDES, buildMap, buildPk3, cornerOf, historyFaults, readHistory, readSaid, saidFaults } from "../scenarios/actorhold.mjs";

const LAST = HOLD + 70;
const clock = (t) => `POSS${"ABCD"[Math.floor((t + 20) / 5) % 4]}`;
const heldClock = (n) => (t) => ({ sprite: clock(t <= 0 ? t : Math.max(t - n, 0)) });
const attack = (t) => { const own = Math.max(t - HOLD, 0) + 1; return own < 4 ? "TROOF" : own < 8 ? "TROOG" : "POSSA"; };
const walk = (t) => (t <= 0 ? t : Math.max(t - HOLD, 0));
const chase = (t) => `TROO${"ABCD"[Math.floor((walk(t) + 80) / 2) % 4]}`;

const shot = (t) => (t < 25 ? { sprite: "BAL1A" } : t < 40 ? { sprite: `BAL1${"CDE"[Math.floor((t - 25) / 5)]}` } : null);

// [Doruk-Aksoy] A clock of frames of three and a half tics, 25 in as the holds begin.
const halves = (t) => ({ sprite: `POSS${"ABCD"[Math.floor((((t + 25) % 14 + 14) % 14) / 3.5)]}` });

// [Doruk-Aksoy] Every actor as it should be `t` tics into its hold.
const IDEAL = {
  ruler: (t) => ({ sprite: clock(t) }),
  long: heldClock(HOLD), shorter: heldClock(15), forever: heldClock(40), nopain: heldClock(HOLD), painless: heldClock(HOLD),
  wound: (t) => ({ ...heldClock(HOLD)(t), health: 40 }),
  walker: (t) => ({ sprite: chase(t), y: 4 * walk(t) }),
  caco: (t) => ({ sprite: "HEADA", z: 40 + walk(t) }),
  sleeper: (t) => ({ sprite: t <= HOLD ? "POSSA" : "TROOA" }),
  shooter: (t) => ({ sprite: attack(t) }),
  posed: (t) => ({ sprite: t <= HOLD ? "POSSG" : attack(t) }),
  faller: (t) => ({ z: Math.max(180 - t * t, 0) }),
  slider: (t) => ({ ...heldClock(HOLD)(t), x: Math.min(8 * t, 90), vx: t < 12 ? 8 : 0 }),
  riser: (t) => ({ ...heldClock(HOLD)(t), z: Math.max(10 * t - t * t / 2, 0) }),
  pain: (t) => ({ sprite: t <= HOLD ? "POSSA" : t > 110 ? "POSSG" : "TROOA", health: t < 5 ? 1000 : 995 }),
  killed: (t) => ({ sprite: t < 5 ? "POSSA" : t < 40 ? "TROOL" : "TROOA", y: Math.max(t - 44, 0) }),
  demon: (t) => ({ sprite: t <= HOLD ? "SARGH" : "SARGA" }),
  latepain: (t) => ({ sprite: t <= HOLD ? "SARGC" : clock(t - HOLD) }),
  keeps: (t) => ({ sprite: t <= HOLD ? "POSSH" : clock(t - HOLD) }),
  state: (t) => ({ sprite: t < 10 ? "POSSG" : "TROOA" }),
  reheld: (t) => ({ sprite: t < 10 ? "POSSG" : clock(0) }),
  soul: (t) => ({ sprite: t <= HOLD ? "SKULD" : "SKULA", y: Math.min(t, 0) }),
  dart: (t) => ({ sprite: `BAL1${"AB"[Math.floor((walk(t) + 40) / 2) % 2]}` }),
  ...Object.fromEntries(Object.entries(SHOTS).flat().map((name) => [name, shot])),
  morph: (t) => ({ sprite: `SPOS${"AB"[Math.floor((t + 40) / 4) % 2]}` }),
  half: (t) => halves(t > 0 ? Math.max(t - HOLD, 0) : t),
  freehalf: (t) => halves(t),
};
const BALLS = { shooter: (t) => (t > HOLD + 2 ? 1 : 0), posed: (t) => (t > HOLD + 2 ? 1 : 0), state: (t) => (t > HOLD + 8 ? 2 : t >= 10 ? 1 : 0) };
const faultsWith = (world = {}, balls = {}) => {
  const all = { ...IDEAL, ...world }, shots = { ...BALLS, ...balls };
  return historyFaults((name, t) => all[name](t) && { x: 0, y: 0, z: 0, angle: 0, health: 1000, vx: 0, ...all[name](t) }, (name, t) => shots[name](t), LAST);
};

test("every cell is where a server tells its actor's death at once", () => {
  for (const { k, name } of CELLS) {
    const [x, y] = cornerOf(k), far = Math.max(...[y, y + 512].map((edge) => Math.hypot(x + 192 - 128, edge - 256)));
    assert.ok(far < 4096, `${name} is ${far} units away`);
  }
});

test("a world where every hold is as it should be has no fault", () => assert.deepEqual(faultsWith(), []));

// [Doruk-Aksoy] One thing wrong at a time, and what the judge must say of it.
const WRONG = [
  ["a hold a tic short", { long: heldClock(HOLD - 1) }, /the long actor shows/],
  ["a walker that walks on", { walker: (t) => ({ sprite: "TROOA", y: 4 * t }) }, /the walker went from/],
  ["a walker that never walks again", { walker: (t) => ({ sprite: "TROOA", y: Math.min(t, 0) }) }, /did not walk on tic 71/],
  ["a walker that never walked", { walker: (t) => ({ sprite: "TROOA", y: Math.max(t - HOLD, 0) }) }, /was not walking before/],
  ["a cacodemon that rises", { caco: (t) => ({ sprite: "HEADA", z: 40 + t }) }, /the caco went from/],
  ["a cacodemon that never rises", { caco: () => ({ sprite: "HEADA", z: 40 }) }, /did not rise/],
  ["a sleeper that sleeps on", { sleeper: () => ({ sprite: "POSSA" }) }, /the sleeper shot while held/],
  ["a pose left on", { posed: () => ({ sprite: "POSSG" }) }, /released shooter with a pose/],
  ["no pose", { posed: (t) => ({ sprite: attack(t) }) }, /not its pain/],
  ["a faller that hangs", { faller: () => ({ z: 180 }) }, /not falling/],
  ["a slider that stays", { slider: (t) => heldClock(HOLD)(t) }, /not sliding/],
  ["a riser that stays", { riser: (t) => heldClock(HOLD)(t) }, /not up and down/],
  ["pain while held", { pain: (t) => ({ sprite: "POSSG", health: 995 }) }, /the hit actor shows POSSG/],
  ["no pain after", { pain: () => ({ sprite: "POSSA", health: 995 }) }, /never showed pain after/],
  ["no damage", { pain: (t) => ({ ...IDEAL.pain(t), health: 1000 }) }, /1000 health, not 995/],
  ["a killed actor that stands", { killed: (t) => ({ sprite: "TROOA", y: t }) }, /not its death/],
  ["a raised actor that stands", { killed: (t) => ({ ...IDEAL.killed(t), y: 0 }) }, /did not walk at once/],
  ["the wrong pain picture", { demon: (t) => ({ sprite: t <= HOLD ? "SARGF" : "SARGA" }) }, /not SARGH/],
  ["a pose of a skipped frame", { latepain: () => ({ sprite: "TNT1A" }) }, /not SARGC/],
  ["a pose that outlives a new state", { state: () => ({ sprite: "POSSG" }) }, /sent to another state shows/],
  ["a pose that outlives a new hold", { reheld: () => ({ sprite: "POSSG" }) }, /held again without a pose/],
  ["a charge that goes on", { soul: (t) => ({ sprite: "SKULD", y: t }) }, /the held charge went on/],
  ["a charge that loops after", { soul: (t) => ({ sprite: "SKULD", y: Math.min(t, 0) }) }, /not its See state/],
  ["a dart that animates", { dart: (t) => ({ sprite: `BAL1${"AB"[(t + 40) % 2]}` }) }, /held fast projectile shows/],
  ["a dart that never animates", { dart: () => ({ sprite: "BAL1A" }) }, /does not animate/],
  ["a shot that stands on its Death", { boltever: (t) => (t < 25 ? shot(t) : { sprite: "BAL1C" }) }, /the boltever held as it hit/],
  ["a shot that plays its Death once let go", { bolt: (t) => (t < 25 || t > HOLD + 20 ? shot(t) : { sprite: "BAL1C" }) }, /the bolt held as it hit/],
  ["a shot that never hits", { dartever: () => ({ sprite: "BAL1A" }) }, /the dartever held as it hit/],
  ["a Death a tic short", { bouncer: (t) => (t === 39 ? null : shot(t)) }, /the bouncer held as it hit/],
  ["a free shot that never hits", { freebolt: () => ({ sprite: "BAL1A" }) }, /freebolt never held .* prove nothing/],
  ["a half tic hold that animates", { half: (t) => halves(t) }, /held actor of half tics shows/],
  ["a half tic hold a tic short", { half: (t) => halves(t > 0 ? Math.max(t - HOLD + 1, 0) : t) }, /released actor of half tics shows/],
  ["a morph held too", { morph: () => ({ sprite: "SPOSA" }) }, /not its new class moving/],
];
for (const [what, world, want] of WRONG) test(`${what} is a fault`, () => assert.ok(faultsWith(world).some((f) => want.test(f)), faultsWith(world).join("; ")));

test("a shot fired while held, twice or never is a fault", () => {
  assert.ok(faultsWith({}, { shooter: () => 1 }).some((f) => /fired 1 while held/.test(f)));
  assert.ok(faultsWith({}, { posed: (t) => (t > HOLD ? 2 : 0) }).some((f) => /had fired 2/.test(f)));
  assert.ok(faultsWith({}, { state: () => 0 }).some((f) => /acted 0, 0, 0 times/.test(f)));
});

const good = () => ({
  said: { ...Object.fromEntries(Object.entries(ANSWERS).map(([k, v]) => [k, [v]])), posed: [1, 1, 1, 1, 1, 1] }, faces: { ...FACES }, held: 100,
  left: Array.from({ length: 80 }, (_, t) => [100 + t, Math.max(HOLD - t, 0), t < 5 ? 30 - t : Math.max(15 - t, 0), t < 40 ? -1 : 0]),
});
test("the right answers have no fault, each wrong one its own", () => {
  assert.deepEqual(saidFaults(good()), []);
  assert.match(saidFaults({ ...good(), said: { ...good().said, corpse: [1] } })[0], /corpse read 1, not 0/);
  assert.match(saidFaults({ ...good(), said: { ...good().said, posed: [1] } })[0], /not six 1s/);
  assert.match(saidFaults({ ...good(), faces: { ...FACES, demon: "SARG F" } })[0], /demon picture is SARG F, not SARG H/);
  assert.match(saidFaults({ ...good(), left: good().left.slice(1) })[0], /79 tics/);
  assert.match(saidFaults({ ...good(), left: good().left.map((l, i) => (i === 9 ? [l[0], 60, l[2], l[3]] : l)) })[0], /9 tics in, the long hold read 60 left, not 61/);
});

test("readSaid reads what the fixture logs", () => {
  const got = readSaid("zxheld 25\nzxsaid long 1\nzxsaid posed 1\nzxsaid posed 0\nzxface demon SARG H\nzxface none #### #\nzxleft 25 70 30 -1\nzxsaved 34\n");
  assert.deepEqual(got, { said: { long: [1], posed: [1, 0] }, faces: { demon: "SARG H", none: "#### #" }, held: 25, left: [[25, 70, 30, -1]], saved: [34] });
  assert.ok(Number.isNaN(readSaid("").held));
});

test("readHistory finds an actor by its cell's tid and counts the shots in its cell", () => {
  const shooter = CELLS.find((c) => c.name === "shooter"), [x, y] = cornerOf(shooter.k);
  const { at, balls } = readHistory(new Map([[26, [{ tid: shooter.tid, c: shooter.cls, sprite: "TROOF" }, { c: "ZxHoldBall", x: x + 9, y: y + 9 }, { c: "ZxHoldBall", x: x - 9, y }]]]), 25);
  assert.equal(at("shooter", 0).sprite, "TROOF");
  assert.equal(at("shooter", 1), undefined);
  assert.equal(balls("shooter", 0), 1);
});

test("the map has a cell and a class for each actor, and monsters are let in", () => {
  assert.equal(new Set(CELLS.map((c) => c.tid)).size, CELLS.length);
  for (const c of CELLS.filter((x) => x.states)) assert.ok(DECORATE.includes(`actor ${c.cls}`), c.name);
  assert.equal(buildMap([[1, 1], [2, 2]]).things.filter((t) => t.type <= 2).length, 2);
  assert.ok(buildPk3().length > 1000);
  assert.equal(SIDES[0].launchCvars.sv_nomonsters, 0);
});
