// [Kaori-Chani] The missile lane's map, missiles and weapons, the rule its strafing shots are
// judged by, and what it makes of a viewer's drawn missiles, trails and sounds.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SPEEDS, FAST, MISSILE_RADIUS, NEAR, LONG, ROWS, PASSES, ROW_GAP, SHOOTER_X, LINE_Y, FAR,
  RUN, LEG, SHOT_GAP, CYCLES, ROOM, CEILING, HEIGHT, ROW_SCRIPT, MARGIN, SLIDE_TICS, MARK, TRAIL,
  SMOKE, DEATH_MARK, DECORATE, SNDINFO, SCRIPTS, CONFIGS, shotDecorate, shotName, soundOf,
  passStates, rowY, rowOf, buildMissileMap, buildMissilePk3, speedOf, placesOf, meeting,
  strafeFaults, strafeVoid, shownFaults, mirrorOf, pathOf, drawnFaults, openIn, rowFaults,
  rowHitFaults, deathFaults, splitFaults, soundsIn, verdict,
  cutOf, PACKET, SPIN_SCRIPT, SPINNERS, lostFaults, waitFaults, waitsAt, WAIT_TICS,
  pastFaults, twiceFaults, listsItem, PAST_SLACK, END_PUFFS, STEP_SCRIPT, FLIGHTS,
  EARSHOT, SLIDE_PUFFS, CROSS, CROSS_TICS, SECOND, ASIDE, PLAYER_RADIUS,
  SETTLE, AFTER, STRAFE_SCRIPT }
  from "../scenarios/unlaggedmissile.mjs";

// [Kaori-Chani] A shot east along y 0 from x 0 at `v`, its shooter drawing player 1 `back` behind.
const shot = (v, tic = 100, back = 5, extra = {}) => ({ shooter: 0, id: 70,
  name: shotName("Fly", v), command: tic + 1000, tic, radius: MISSILE_RADIUS,
  start: [0, 0, 36], vel: [v, 0, 0],
  drawn: { 1: tic - back }, places: [[tic + 1, v, 0, 36]], end: null, hit: -1, ...extra });
// [Kaori-Chani] The target at x `at`, `y` a function of the tic.
const target = (y, at = 200, from = 0, to = 2000) => (tic) =>
  ((tic >= from) && (tic <= to) ? [at, y(tic), 0] : null);

test("a speed is a missile of its own, fast from 80 up, each row with its sound", () => {
  assert.deepEqual(SPEEDS, [20, 40, 50, 60, 80, 100, 180]);
  for (const s of SPEEDS) {
    const fly = shotDecorate("Fly", s);
    assert.equal(/ : FastProjectile/.test(fly), s >= FAST);
    assert.ok(fly.includes(`Speed ${s}\n`) && fly.includes("Damage 0\n"));
    assert.ok(!fly.includes(MARK) && !fly.includes(TRAIL), "the strafing line's leave nothing");
    const row = shotDecorate("Near", s);
    assert.ok(row.includes(MARK) && row.includes(soundOf("Near", s)));
    assert.ok(row.includes((s >= FAST) ? `MissileType "${TRAIL}"` : "+ROCKETTRAIL"));
  }
  assert.ok(DECORATE.includes(`${SMOKE} replaces RocketSmokeTrail`));
  const lumps = [...SNDINFO.matchAll(/^zx\/\S+ (\S+)$/gm)].map((m) => m[1]);
  assert.equal(new Set(lumps).size, ROWS.length, "a lump for each row's sound");
  assert.ok(lumps.every((l) => l.length <= 8));
});

test("a pass puts the players on each row and shoots it, near ones and long ones", () => {
  assert.deepEqual(ROWS.filter((r) => r.kind === "Near").map((r) => r.speed), SPEEDS);
  const long = ["Long", "Gone"];
  assert.ok(ROWS.filter((r) => r.kind !== CROSS)
    .every((r) => r.tics === (long.includes(r.kind) ? LONG : NEAR)));
  assert.equal(rowOf(0).speed * rowOf(0).tics, 60, "60 units suit a speed of 20");
  const second = passStates(1);
  for (const [k, r] of ROWS.entries()) {
    assert.ok(second.includes(`ACS_ExecuteAlways(${ROW_SCRIPT + ROWS.length + k}, 0)`));
    assert.ok(second.includes(`A_FireCustomMissile("${shotName(r.kind, r.speed)}"`));
  }
  const numbers = SCRIPTS.map((s) => s.number);
  assert.equal(new Set(numbers).size, numbers.length);
  assert.equal(numbers.filter((n) => (n >= ROW_SCRIPT) && (n < STEP_SCRIPT)).length,
    ROWS.length * PASSES);
});

test("a target steps onto the line once the missile has passed, with flight left to draw", () => {
  const crosses = ROWS.filter((r) => r.kind === CROSS), reach = MISSILE_RADIUS + PLAYER_RADIUS;
  assert.deepEqual(crosses.map((r) => r.speed), [40, 180]);
  assert.ok((ASIDE > reach + MARGIN) && (CROSS_TICS < AFTER));
  for (const { speed, tics } of crosses) {
    // [Kaori-Chani] Three extra tics at the least, as the near rows ask.
    assert.ok((CROSS_TICS + NEAR) * speed > (tics * speed) + reach, `speed ${speed} has passed`);
    assert.ok((tics * speed) - reach > (8 + SECOND) * speed, "ahead of a viewer's records");
    assert.ok(SHOOTER_X + (speed * (CROSS_TICS + 4 + 8 + 2)) < ROOM[0], "flight left after it");
  }
  const row = ROWS.indexOf(crosses[0]), code = (n) => SCRIPTS.find((s) => s.number === n).code;
  assert.ok(!code(ROW_SCRIPT + row).includes(PCD.DELAYDIRECT));
  assert.deepEqual(code(STEP_SCRIPT + row).slice(0, 2), [PCD.DELAYDIRECT, CROSS_TICS]);
  assert.match(passStates(0), new RegExp(`ExecuteAlways\\(${STEP_SCRIPT + row}, 0\\)\\n.*Cross40`),
    "the step is timed from the shot");
  assert.equal(new Set(SCRIPTS.map((s) => s.number)).size, SCRIPTS.length);
});

test("a row's missile dies in a timed state, a zero-tic one with a marker, or none", () => {
  const timed = /Death:\n    MISL B 8 Bright\n    Stop/;
  const zero = new RegExp(`Death:\\n    TNT1 A 0 A_SpawnItemEx\\("${DEATH_MARK}".*\\n    Stop`);
  for (const kind of ["Fly", "Near", "Long"]) assert.match(shotDecorate(kind, 40), timed);
  for (const kind of ["Vanish", "Gone"]) assert.match(shotDecorate(kind, 40), zero);
  assert.ok(!shotDecorate("Bare", 40).includes("Death:"));
  for (const kind of ["Vanish", "Bare"]) {
    const speeds = ROWS.filter((r) => r.kind === kind).map((r) => r.speed);
    assert.ok(speeds.some((s) => s < FAST) && speeds.some((s) => s >= FAST), "both sorts");
  }
  assert.match(DECORATE, new RegExp(`Actor ${DEATH_MARK}\\n{\\n  \\+CLIENTSIDEONLY`));
});

test("the map has room for every row, the strafing line and the target hung over it", () => {
  const { things } = buildMissileMap();
  assert.equal(things.length, 4);
  const last = rowY((ROWS.length * PASSES) - 1);
  assert.ok(last + ROW_GAP < LINE_Y - (RUN * LEG), "the rows end short of the target's run");
  assert.ok(LINE_Y + (RUN * LEG) < ROOM[1] - 16);
  const most = Math.max(FAR, ...ROWS.map((r) => r.speed * r.tics));
  assert.ok(SHOOTER_X + most + 64 < ROOM[0]);
  for (const [k, t] of things.slice(2).entries()) {
    assert.ok(t.x + 16 < SHOOTER_X - 16, "behind the shooter");
    for (let row = k * ROWS.length; row < ROWS.length * PASSES; row++) {
      assert.ok(Math.hypot(SHOOTER_X - t.x, rowY(row) - t.y) < EARSHOT, "within earshot");
    }
  }
  assert.ok(CEILING - HEIGHT < 36, "one hung is on the missiles' height");
  assert.ok(FAR / Math.max(...SPEEDS) > 10, "flight left after the extra tics at every speed");
  assert.ok(buildMissilePk3().toString("latin1").includes("sndinfo.txt"));
});

test("the shots take every point of the target's run", () => {
  const period = 2 * LEG, cycle = SPEEDS.length * SHOT_GAP;
  const phases = new Set(Array.from({ length: CYCLES }, (_, c) => (c * cycle) % period));
  assert.equal(phases.size, period);
  assert.ok((CYCLES * cycle) + (FAR / Math.min(...SPEEDS)) < 1400, "within the report's tics");
});

test("the run gives each speed hits, misses and hits the present would miss", () => {
  const period = 2 * LEG, cycle = SPEEDS.length * SHOT_GAP;
  const place = target((t) => {
    const p = t % period;
    return RUN * ((p < LEG ? p : period - p) - (LEG / 2));
  }, FAR, 0, 5000);
  for (const back of [3, 4, 5, 6, 7, 8]) {
    for (const [k, v] of SPEEDS.entries()) {
      const wants = Array.from({ length: CYCLES }, (_, c) => 100 + (c * cycle) + (k * SHOT_GAP))
        .map((tic) => [meeting(shot(v), place, tic - back), meeting(shot(v), place, tic)]);
      const n = (w) => wants.filter(([shown]) => shown === w).length;
      assert.ok(n("hit") && n("miss"), `speed ${v}, ${back} behind: ${n("hit")}, ${n("miss")}`);
      assert.ok(wants.some(([shown, now]) => (shown === "hit") && (now === "miss")),
        `speed ${v}, ${back} behind: no hit the present would miss`);
    }
  }
});

test("the line is shot again only where a speed had nothing to judge", () => {
  const none = strafeFaults([], () => null, 1).faults;
  assert.equal(none.length, SPEEDS.length);
  assert.ok(strafeVoid(none));
  assert.ok(!strafeVoid([]), "nothing wrong");
  assert.ok(!strafeVoid([...none, "1 of 2 of speed 20 hit one it had them miss"]));
});

// [Kaori-Chani] The target's places from the strafing script, `moves` the moves it runs on a tic.
function strafeRun(tics, moves) {
  const start = 5, words = SCRIPTS.find((s) => s.number === STRAFE_SCRIPT).code(start);
  const at = (offset) => ((offset - 8) / 4) - start, stack = [], ys = [];
  let y = 0, speed = 0, pc = 0;
  const next = () => words[pc++], pop = () => stack.pop();
  const ops = {
    [PCD.PUSHNUMBER]: () => stack.push(next()), [PCD.DROP]: pop,
    [PCD.SETACTORPOSITION]: () => { const [, , to] = stack.splice(-5); y = to; stack.push(1); },
    [PCD.CALLFUNC]: () => { speed = stack.splice(-next())[2]; next(); stack.push(1); },
    [PCD.GETACTORY]: () => { pop(); stack.push(y); },
    [PCD.GE]: () => { const than = pop(); stack.push(Number(pop() >= than)); },
    [PCD.LE]: () => { const than = pop(); stack.push(Number(pop() <= than)); },
    [PCD.IFNOTGOTO]: () => { const to = next(); if (!pop()) pc = at(to); },
    [PCD.GOTO]: () => { pc = at(words[pc]); },
    [PCD.DELAYDIRECT]: () => {
      if (next() === 1) { y += speed * moves(ys.length); ys.push((y / 65536) - LINE_Y); }
    } };
  while (ys.length < tics) ops[next()]();
  return ys;
}

test("the target runs LEG tics each way, with no drift where a tic runs none or two", () => {
  const even = strafeRun(4 * LEG, () => 1), half = RUN * LEG / 2;
  assert.deepEqual([even[LEG - 1], even[(2 * LEG) - 1], even[(3 * LEG) - 1]], [half, -half, half]);
  assert.equal(Math.max(...even.map(Math.abs)), half);
  for (const moves of [(k) => Number(k % 29 !== 0), (k) => 1 + Number(k % 31 === 0)]) {
    const run = strafeRun(100 * LEG, moves).slice(-20 * LEG);
    assert.ok(run.every((y) => Math.abs(y) <= half + RUN), "no drift");
    assert.ok((Math.max(...run) > half - RUN) && (Math.min(...run) < RUN - half), "both ends");
  }
});

test("a shot meets the target where it stood as many tics on from the one drawn", () => {
  // [Kaori-Chani] On the line until tic 100, then off it: a shot of 100 drawn 5 behind is there by
  // its fourth tic at 60, and by its tenth at 20.
  const at = target((t) => (t <= 100 ? 0 : 100));
  assert.equal(meeting(shot(60), at, 95), "hit");
  assert.equal(meeting(shot(60), at, 100), "miss");
  assert.equal(meeting(shot(20), at, 95), "miss");
  assert.equal(meeting(shot(60), target(() => 24), 95), "close", "on the edge");
  assert.equal(meeting(shot(60), target(() => 24 + MARGIN), 95), "miss");
  assert.equal(meeting(shot(60), target(() => 0, 200, 0, 96), 95), null, "past the record");
});

test("a report's places are told between its tics", () => {
  const at = placesOf({ tics: [[10, { 1: [0, 0, 0] }], [11, { 1: [10, 4, 0] }], [12, {}]] }, 1);
  assert.deepEqual(at(10.5), [5, 2, 0]);
  assert.deepEqual(at(11), [10, 4, 0]);
  assert.equal(at(11.5), null);
  assert.equal(at(9), null);
});

test("a hit on the shooter's screen must be one on the server, and a miss one", () => {
  const stand = target((t) => (t % 200 < 100 ? 0 : 100));
  // [Kaori-Chani] Shot so as to come to the target on tic 100, as it leaves the line, by the
  // present, and five tics before by the shooter's screen.
  const each = (hit, miss) => SPEEDS.flatMap((v) => [
    shot(v, 99 - Math.floor((200 - 32) / v), 5, { hit }), shot(v, 150, 5, { hit: miss })]);
  assert.deepEqual(strafeFaults(each(1, -1), stand, 1).faults, []);
  const lost = strafeFaults(each(-1, -1), stand, 1).faults;
  assert.equal(lost.length, SPEEDS.length);
  assert.match(lost[0], /1 of 1 missiles of speed 20 missed a target the shooter's screen had/);
  assert.match(strafeFaults(each(1, 1), stand, 1).faults[0], /hit one it had them miss/);
  assert.match(strafeFaults([], stand, 1).faults[0], /speed 20 tested nothing: 0 clear hits/);
  const still = target(() => 0);
  assert.match(strafeFaults(each(1, 1), still, 1).faults[0], /0 of which the present would miss/);
});

test("the tic told is held against the frame it was told of", () => {
  const at = target((t) => 10 * t), shots = [shot(60), shot(60, 107), shot(60, 114)];
  const commands = (by) => ({ commands: shots.map((s) =>
    [s.command, 0.5, { 1: [200, (10 * s.drawn[1]) + by, 0] }]) });
  assert.deepEqual(shownFaults(shots, commands(1), at, 1).faults, []);
  assert.match(shownFaults(shots, commands(10), at, 1).faults[0], /isn't what the shooter's frame/);
  assert.match(shownFaults(shots, { commands: [] }, at, 1).faults[0], /only 0 of 3 shots/);
});

// [Kaori-Chani] A mirror sliding from the muzzle to the server's path, `lag(k)` tics behind it.
const mirror = (s, lag, extra = {}) => {
  const v = s.vel[0], tics = Array.from({ length: 12 }, (_, k) => s.tic + 3 + k);
  return { id: s.id, name: s.name, first: 900, last: 912, from: [s.start[0], 0, 36],
    places: tics.map((t, k) => [t, pathOf(s)(t) - (lag(k) * v), 0, 36]),
    furthest: [tics[0], s.start[0], 0, 36], alive: [0, 0, 0, 0], dead: null, ...extra };
};

test("a drawn missile is the server's by its id, name and tic", () => {
  const s = shot(20), other = { ...mirror(s, () => 0), id: 71 };
  const before = mirror({ ...s, tic: 50, places: [[51, 20, 0, 36]] }, () => 0);
  const own = mirror(s, () => 0);
  assert.equal(mirrorOf(s, [other, before, own]), own);
  assert.equal(mirrorOf(s, [other, before]), null);
  const dead = { ...own, places: [], alive: null, dead: [103, 5, 0, 36] };
  assert.equal(mirrorOf(s, [dead]), dead);
  assert.equal(pathOf({ ...s, places: [] }), null);
  assert.equal(speedOf(s), 20);
});

test("a viewer's missile starts at its muzzle and comes to the server's path", () => {
  const s = shot(180), good = mirror(s, (k) => 6 / (2 ** k));
  assert.deepEqual(drawnFaults([s], [good]).faults, []);
  assert.match(drawnFaults([s], []).faults[0], /never drew 1 of 1/);
  assert.match(drawnFaults([s], [{ ...good, from: [720, 0, 36] }]).faults[0],
    /first drew 1 of 1 away from the muzzle, 4.0 tics/);
  const gone = { ...good, places: [], dead: [112, 2160, 0, 36], from: [720, 0, 36] };
  assert.deepEqual(drawnFaults([s], [gone]).faults, [], "at its hit in its first tic");
  const late = drawnFaults([s], [mirror(s, () => 2)]);
  assert.match(late.faults[0], /off the server's path, by 2.0 tics/);
  assert.equal(drawnFaults([s], [mirror(s, (k) => (k < SLIDE_TICS ? 2 : 0))]).faults.length, 0);
  const ended = shot(180, 100, 5, { end: [103, 540, 0, 36] });
  assert.deepEqual(drawnFaults([ended], [mirror(ended, () => 2)]).faults, [], "past its end");
  const held = mirror(s, (k) => Math.max(0, k - 7));
  assert.equal(drawnFaults([s], [held]).faults.length, 1, "held at an actor it had passed");
});

test("a missile drawn past its hit is a fault, one within a radius of it none", () => {
  const s = shot(40, 100, 5, { end: [103, 120, 0, 36] }), at = (...xs) => [{ ...mirror(s, () => 0),
    places: xs.map((x, k) => [103 + k, x, 0, 36]) }];
  assert.deepEqual(pastFaults([s], at(80, 120, 120 + PAST_SLACK)), []);
  assert.match(pastFaults([s], at(80, 160, 121))[0], /1 of 1 past their hit, by 40 units at most/);
  const [held] = at(80, 120);
  assert.match(pastFaults([s], [{ ...held, furthest: [104, 600, 0, 36] }])[0], /by 480 units/,
    "a frame's own place, whatever the tics' ends");
  assert.deepEqual(pastFaults([s], []), [], "never drawn, which is another fault");
  assert.deepEqual(pastFaults([{ ...s, end: null }], at(500)), []);
});

test("a shot's second mirror is a fault, the next shot's of its id none", () => {
  const s = shot(40, 100), next = shot(40, 300);
  const one = mirror(s, () => 0), two = mirror(next, () => 0);
  assert.deepEqual(twiceFaults([s, next], [one, two]), []);
  assert.deepEqual(twiceFaults([s], [one, { ...one, name: "ZxFly20" }, { ...one, id: 9 }]), []);
  const back = { ...one, places: [], dead: [112, 480, 0, 36] };
  assert.match(twiceFaults([s, next], [one, back, two])[0], /drew 1 of 2 with a second mirror/);
});

test("a gun is there once the client's own list names it", () => {
  assert.ok(listsItem("Fist #1 (1/1)\r\nZxFlights #7 (1/1)\r\n", FLIGHTS));
  assert.ok(!listsItem("Fist #1 (1/1)\nZxFlightsToo #7 (1/1)", FLIGHTS));
  assert.ok(!listsItem(undefined, FLIGHTS));
});

test("a trail covers the way from the muzzle to the hit", () => {
  const way = { from: 0, to: 100, step: 10, slack: 2 };
  const all = Array.from({ length: 10 }, (_, k) => 10 * (k + 1));
  assert.equal(openIn(all, way), null);
  assert.equal(openIn([], way), "there is none");
  assert.equal(openIn(all.slice(3), way), "it starts 40 units from the muzzle");
  assert.equal(openIn(all.slice(0, 6), way), "it ends 40 units short of the hit");
  assert.equal(openIn(all.filter((x) => (x < 40) || (x > 60)), way), "it has a gap of 40 units");
  assert.equal(openIn(all.filter((x) => x !== 50), { ...way, gap: 20 }), null);
});

test("a viewer's row has its marks, its trail and its sound, on its own line", () => {
  const row = { ...rowOf(4), row: 4 }, v = row.speed, heard = new Set([soundOf("Near", v)]);
  const s = { ...shot(v), end: [100, (3 * v) - 24, row.y, 36] };
  const line = (c, step, n, y = row.y) =>
    Array.from({ length: n }, (_, k) => ({ c, x: step * (k + 1), y }));
  const rows = [...line(MARK, v, 2), ...line(TRAIL, v / 8, 21)];
  assert.equal(v, FAST);
  assert.deepEqual(rowFaults(s, row, rows, heard), []);
  assert.match(rowFaults(s, row, rows, new Set())[0], /near row of speed 80 made no spawn sound/);
  assert.match(rowFaults(s, row, line(MARK, v, 2), heard)[0], /'s trail: there is none/);
  assert.match(rowFaults(s, row, line(MARK, v, 2, row.y + ROW_GAP), heard)[0], /marks: there is/);
  assert.deepEqual(rowFaults(s, row, rows, new Set(), EARSHOT), [], "out of earshot");
  assert.equal(rowFaults(s, row, rows, new Set(), EARSHOT - 1).length, 1);
  // [Kaori-Chani] A rocket's puff is a fourth tic's, so a flight of three owes none.
  const slow = rowOf(0), short = { ...shot(20), end: [100, 36, slow.y, 36] };
  assert.deepEqual(rowFaults(short, slow, line(MARK, 20, 1, slow.y),
    new Set([soundOf("Near", 20)])), []);
});

test("a sliding missile's puffs may stand 6.45 tics of flight apart, not eight", () => {
  const row = { ...ROWS.at(-1), row: 0, y: rowY(0) }, v = row.speed;
  const s = { ...shot(v), end: [114, 14 * v, row.y, 36] };
  const heard = new Set([soundOf(row.kind, v)]);
  const own = [...Array.from({ length: 14 }, (_, k) => ({ c: MARK, x: v * k, y: row.y })),
    { c: DEATH_MARK, x: 14 * v, y: row.y }];
  const puffs = (...at) => [...own, ...at.map((t) => ({ c: SMOKE, x: t * v, y: row.y }))];
  assert.deepEqual(rowFaults(s, row, puffs(3, 3 + SLIDE_PUFFS, 12), heard), []);
  assert.match(rowFaults(s, row, puffs(3, 11), heard)[0], /smoke: it has a gap of 320 units/);
  assert.deepEqual(rowFaults(s, row, puffs(3, 14 - END_PUFFS), heard), [], "a Death's tic's");
  assert.match(rowFaults(s, row, puffs(3, 7.5), heard)[0], /it ends 260 units short of the hit/);
});

test("a zero-tic Death's marker stands once, by the hit, on every viewer", () => {
  const k = ROWS.findIndex((r) => r.kind === "Vanish"), row = rowOf(k), v = row.speed;
  const s = { ...shot(v), end: [100, 96, row.y, 36] }, heard = new Set([soundOf("Vanish", v)]);
  const flown = [40, 80].map((x) => ({ c: MARK, x, y: row.y }));
  const marker = (x) => ({ c: DEATH_MARK, x, y: row.y });
  assert.deepEqual(rowFaults(s, row, [...flown, marker(96)], heard), []);
  assert.match(rowFaults(s, row, flown, heard)[0], /vanish row of speed 40's Death left 0 markers/);
  assert.match(rowFaults(s, row, [...flown, marker(96), marker(96)], heard)[0], /left 2 markers/);
  assert.match(rowFaults(s, row, [...flown, marker(0)], heard)[0], /marker 96 units from the hit/);
  const bare = new Set([soundOf("Bare", v)]);
  assert.deepEqual(rowFaults(s, { ...row, kind: "Bare" }, flown, bare), []);
  assert.deepEqual(deathFaults(s, row, [marker(96)]), [], "without its marks, trail or sound");
  assert.equal(deathFaults(s, row, []).length, 1);
  assert.deepEqual(deathFaults(s, { ...row, kind: "Near" }, []), []);
});

test("a link that loses datagrams is judged on what no loss excuses alone", () => {
  assert.deepEqual(splitFaults(["a", "b"], ["b"], undefined), { faults: ["a", "b"], told: [] });
  assert.deepEqual(splitFaults(["a", "b"], ["b"], true), { faults: ["b"], told: ["a"] });
  const lossy = CONFIGS.filter((c) => c.lossy);
  assert.deepEqual(lossy.map((c) => [c.name, c.lag, c.loss, c.rows, c.deathloss]),
    [["snap3ping100loss", "100", "5", true, undefined],
      ["snap3ping100deathloss", "100", undefined, true, 1],
      ["snap3ping100splitloss", "100", undefined, true, 2]]);
  assert.deepEqual(lossy.filter((c) => c.split).map((c) => c.serverCvars.sv_maxpacketsize),
    [PACKET]);
  assert.ok(CONFIGS.every((c) => Boolean(c.loss || c.deathloss) === Boolean(c.lossy)));
});

test("a split lane's frames are cut by its actors, and its report says in how many", () => {
  const spin = SCRIPTS.find((s) => s.number === SPIN_SCRIPT).code;
  assert.equal(spin.filter((v) => v === PCD.DROP).length, SPINNERS);
  const line = (n) => `[snap] chunking: ${n} chunks/frame, 70 chunks vs 70 launched\n`;
  assert.equal(cutOf(`x\n${line("1.00")}${line("2.06")}`), 2.06);
  assert.equal(cutOf("[snap] refresh: 35.0 Hz"), null);
});

test("a lane that loses snapshots lets only a few flights leave the path", () => {
  assert.deepEqual(lostFaults(5, 189), []);
  assert.match(lostFaults(6, 189)[0], /drew 6 of 189 off the server's path, more than the 5/);
  assert.deepEqual(CONFIGS.filter((c) => c.snaploss).map((c) => [c.name, c.rows, c.lossy]),
    [["snap3ping100snaploss", undefined, undefined]]);
});

test("a jittered lane tells a missile waiting at the target it just missed from one astray", () => {
  // [Kaori-Chani] The gate's own: speed 100, the target 24.6 aside as the late tic began, 24 a hit.
  const s = shot(100, 100, 5, { places: [[101, 100, 0, 36]] }), at = 1888;
  const place = (y) => target((tic) => y + (10 * (120 - tic)), at);
  const drawn = (held) => [{ id: 70, name: s.name, from: [0, 0, 36], alive: [125, 2500, 0, 36],
    places: Array.from({ length: 24 }, (_, k) => {
      const tic = 101.7 + k, x = 100 * (tic - 100);
      return [tic, held(k, x), 0, 36];
    }) }];
  const wait = drawn((k, x) => ((k === 18) ? 1900 : x));
  assert.equal(drawnFaults([s], wait).faults.length, 1, "no other lane allows it");
  const told = drawnFaults([s], wait, place(24.6));
  assert.deepEqual([told.faults, told.off, told.waited], [[], 0, 1]);
  assert.match(told.figures, /1 of them waiting at the target they missed/);
  assert.equal(drawnFaults([s], wait, place(60)).off, 1, "a target well clear explains none");
  assert.equal(drawnFaults([s], drawn((k, x) => ((k === 12) ? 1300 : x)), place(24.6)).off, 1,
    "away from the target");
  assert.equal(drawnFaults([s], drawn((k, x) => ((k === 18) ? 2060 : x)), place(24.6)).off, 1,
    "ahead of its path, or past them");
  const long = drawn((k, x) => (((k >= 18) && (k <= 18 + WAIT_TICS)) ? 1900 : x));
  assert.equal(drawnFaults([s], long, place(24.6)).off, 1, "longer than a late tic");
  assert.equal(waitsAt([119.7, 1900], 1970, s, () => null), false);
  assert.deepEqual(waitFaults(5, 189), []);
  assert.match(waitFaults(6, 189)[0], /had 6 of 189 wait at a target they missed, more than the 5/);
});

test("a near row is hit within its extra tics and a long one after them", () => {
  const near = rowOf(0), long = rowOf(SPEEDS.length);
  const end = (tic, hit = 1) => shot(20, 100, 5, { end: [tic, 36, 0, 36], hit });
  assert.deepEqual(rowHitFaults(end(100), near, 1), []);
  assert.match(rowHitFaults(end(103), near, 1)[0], /came 3 tics after its shot's/);
  assert.deepEqual(rowHitFaults(end(103), long, 1), []);
  assert.match(rowHitFaults(end(100), long, 1)[0], /came in its extra tics/);
  const vanish = ROWS.find((r) => r.kind === "Vanish");
  assert.match(rowHitFaults(end(103), vanish, 1)[0], /vanish row of speed 40's hit came 3 tics/);
  assert.match(rowHitFaults(end(100, -1), near, 1)[0], /didn't hit the target/);
  assert.match(rowHitFaults(undefined, near, 1)[0], /never shot/);
  const cross = ROWS.find((r) => r.kind === CROSS);
  assert.deepEqual(rowHitFaults(end(103, -1), cross, 1), []);
  assert.match(rowHitFaults(end(103), cross, 1)[0], /hit the target it should have passed/);
});

test("the sounds playing are named, and the verdict told", () => {
  assert.deepEqual(soundsIn("zx/near20 at (1,2)\nzx/near200 at (1,2)\nx zx/near40 at (1"),
    ["zx/near20"]);
  assert.equal(verdict("a", { faults: [], figures: ["f", ""] }, false).line, "PASS a: f");
  assert.deepEqual(verdict("a", { faults: ["b"], figures: ["f"] }, false),
    { line: "FAIL a: b (f)", failed: 1 });
  assert.deepEqual(verdict("a", { faults: ["b"], figures: ["f"] }, true),
    { line: "PASS a, reported only (b): f", failed: 0 });
});

test("level 3 is judged on a ping, a jittered, a threaded and a hung link, legacy told", () => {
  assert.deepEqual(CONFIGS.filter((c) => c.reported).map((c) => c.name), ["legacyping100"]);
  for (const c of CONFIGS.filter((x) => !x.reported)) {
    assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
    assert.ok(c.lag, "far enough behind for the present to miss");
  }
  assert.deepEqual(CONFIGS.filter((c) => c.lateJoin).map((c) => c.name), ["snap3ping100"]);
});
