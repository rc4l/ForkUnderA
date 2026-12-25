// [Kaori-Chani] netpawnfollow's fixture, the faults of its reads, and a whole pass on a scripted
// server and observer, right and as a pawn with no velocity or crouch has it.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { CONFIGS, HEIGHT, VIEW_HEIGHT, RUN_READS, STOP_READS, REST_READS, TAG, JITTER_MS,
  MILD_JITTER_MS, buildPawnFollowPk3, viewOf, pawnsOf, median, stepOf, stepFigures, runFaults,
  stopFaults,
  poseFaults, stepText, judgeNetplay, nameByNumber, numberFaults,
  PLAYER_TID, drawnFigures } from "../scenarios/netpawnfollow.mjs";

const run = (n, speed, { step = speed, v = speed } = {}) => Array.from({ length: n }, (_, i) =>
  ({ tic: 10 + i, x: 0, y: i * step, px: 0, py: Math.max(0, i - 1) * step, hgt: HEIGHT,
    v: [0, v, 0], mirror: false }));
const bad = (f) => [`${f}, so the fixture is invalid`];

test("the fixture builds, and a logged view height is read in units", () => {
  assert.ok(buildPawnFollowPk3().length > 0);
  assert.equal(viewOf(`\n${TAG}1343488\n`), 20.5);
  assert.equal(viewOf("nothing"), null);
});

test("each player has a name of their own, the judged one the first", () => {
  const code = nameByNumber(PLAYER_TID);
  assert.ok(code.includes(PCD.PLAYERNUMBER) && code.includes(PLAYER_TID));
  assert.deepEqual(numberFaults({ player: 0 }), []);
  assert.deepEqual(numberFaults({ player: 1 }),
    bad("the player is number 1, not the 0 the scripts name"));
});

test("the pawn is read, never its mirror, whose place is kept as what is drawn", () => {
  const pawn = { player: 0, x: 1, y: 2, px: 0, py: 1, vx: 3, vy: 4, vz: 5, hgt: 56 };
  const mirror = { player: 0, mirror: 1, y: 6 };
  const reads = [{ tic: 7, replies: [{ actors: [mirror, pawn, { player: 1 }] }] },
    { tic: 8, replies: [{ actors: [pawn] }] }, { tic: 9, replies: [null] }];
  const [a, b, ...rest] = pawnsOf(reads, 0);
  assert.deepEqual(a, { tic: 7, x: 1, y: 2, px: 0, py: 1, hgt: 56, v: [3, 4, 5], mirror: true,
    drawnY: 6 });
  assert.equal(b.mirror, false);
  assert.equal(b.drawnY, 2);
  assert.equal(rest.length, 0);
});

test("steps are counted between tics in a row, uneven, back or broken", () => {
  assert.equal(median([]), 0);
  assert.equal(stepOf(run(5, 8)), 8);
  const p = run(6, 8);
  assert.deepEqual(stepFigures(p, 8), { steps: 5, uneven: 0, back: 0, broken: 0 });
  p[3].y = 10;
  assert.deepEqual(stepFigures(p, 8), { steps: 5, uneven: 2, back: 1, broken: 1 });
  assert.equal(stepFigures(p.filter((_, i) => i !== 3), 8).steps, 3);
  assert.equal(stepText({ steps: 5, uneven: 2, back: 1, broken: 0 }),
    "2/5 uneven, 1 back, 0 broken");
});

test("the screen's steps are the drawn place's, and those that hardly move are counted", () => {
  const p = run(6, 8).map((r) => ({ ...r, drawnY: r.y }));
  assert.deepEqual(drawnFigures(p, 8), { steps: 5, uneven: 0, still: 0 });
  p[3].drawnY = p[2].drawnY;
  assert.deepEqual(drawnFigures(p, 8), { steps: 5, uneven: 2, still: 1 });
  assert.equal(drawnFigures(p.filter((_, i) => i !== 3), 8).steps, 3);
});

test("a run's speed is the server's, near enough, and its steps even where asked", () => {
  const s = run(RUN_READS, 8);
  assert.deepEqual(runFaults(s, run(RUN_READS, 8, { v: 7.25 }), { even: true }), []);
  assert.deepEqual(runFaults(s, run(RUN_READS, 8, { v: 0 })),
    ["running, the pawn's speed is 0.00, the server's 8.00"]);
  const rough = run(RUN_READS, 8).map((p, i) => ({ ...p, y: p.y + (i % 2) * 4 }));
  assert.deepEqual(runFaults(s, rough), []);
  assert.deepEqual(runFaults(s, rough, { even: true }),
    ["running, 39 of 39 drawn steps are uneven"]);
});

test("a run nobody ran or read is the fixture's", () => {
  const s = run(RUN_READS, 8);
  assert.deepEqual(runFaults(s.slice(0, 3), s), bad("the server was read on 3 tics"));
  assert.deepEqual(runFaults(s, []), bad("the observer was read on 0 tics"));
  assert.deepEqual(runFaults(run(RUN_READS, 0), s), bad("the server's player ran at 0.00"));
});

test("a stop leaves no speed and no step", () => {
  const still = run(REST_READS, 0);
  assert.deepEqual(stopFaults(still, still), []);
  assert.deepEqual(stopFaults(still, run(REST_READS, 0, { v: 0.0625 })),
    ["stopped, the pawn still has speed 0.063"]);
  assert.deepEqual(stopFaults(still, run(REST_READS, 0, { step: 1 })),
    ["stopped, the pawn still moves"]);
  assert.deepEqual(stopFaults(run(REST_READS, 1), still), bad("the server's player never stopped"));
  assert.deepEqual(stopFaults(still, []), bad("the stop was read on 10 and 0 tics"));
});

test("a crouch has the server's height and the view height that goes with it", () => {
  const at = (hgt) => [{ hgt }];
  assert.deepEqual(poseFaults("crouched", 0.5, at(28), at(28.5), 20.5), []);
  assert.deepEqual(poseFaults("crouched", 0.5, at(28), at(56), VIEW_HEIGHT),
    ["crouched, the pawn is 56.00 high, the server's 28",
      "crouched, a script reads the view height 41.00, not 20.5"]);
  assert.deepEqual(poseFaults("standing", 1, at(56), at(56), null),
    ["standing, the script logged no view height"]);
  assert.deepEqual(poseFaults("crouched", 0.5, at(56), at(56), 41),
    bad("crouched, the server's player is 56 high"));
  assert.deepEqual(poseFaults("crouched", 0.5, [], at(56), 41),
    bad("crouched, the player wasn't read"));
});

// [Kaori-Chani] A server and an observer whose player does what the keys say; `follows` false gives
// the observer's pawn the place alone, and `rough` steps it by 4 and 12 in turn.
function scripted({ follows = true, spies = true, rough = false, config = CONFIGS[3] } = {}) {
  const st = { forward: false, crouch: false, watched: false };
  const deps = {
    waitTics: async () => {},
    exec: async (c, text) => {
      if (text === "spynext") st.watched = spies;
      if (/^[+-]/.test(text)) st[text.slice(1)] = text[0] === "+";
      const share = follows && st.crouch ? 0.5 : 1;
      return text.startsWith("puke") ? `${TAG}${VIEW_HEIGHT * share * 65536}\n` : "";
    },
    readEachTic: async (c, tics) => run(tics, st.forward ? 8 : 0).map((p) => {
      const own = c === "server" || follows;
      const crouched = st.crouch && (own || !st.watched);
      const off = rough && c === "observer" && st.forward && p.tic % 2 ? 4 : 0;
      const row = { player: 0, x: p.x, y: p.y + off, px: p.px, py: p.py, vx: 0,
        vy: own ? p.v[1] : 0,
        vz: 0, hgt: HEIGHT * (crouched ? 0.5 : 1) };
      const mirror = c === "observer" && !st.watched ? [{ player: 0, mirror: 1, y: p.y }] : [];
      return { tic: p.tic, replies: [{ actors: [...mirror, row] }] };
    }),
  };
  const set = { server: { c: "server" }, clients: [{ role: "player", player: 0, c: "player" },
    { role: "observer", player: 1, c: "observer" }] };
  return judgeNetplay(set, "x", { config }, deps);
}

test("a pawn that follows passes, and its steps are reported", async () => {
  const r = await scripted();
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS x: .*; not watched the pawn's steps ran 0\/39 uneven, 0 back/);
  assert.match(r.line, /not watched the screen's steps ran 0\/39 uneven, 0 still/);
  assert.equal(STOP_READS > REST_READS, true);
});

test("a watched pawn's steps are judged on every link, and no other's", async () => {
  for (const config of CONFIGS.filter((c) => c.serverCvars.fua_snap_nolegacy === 3)) {
    const { line, failed } = await scripted({ rough: true, config });
    assert.equal(failed, 1);
    assert.match(line, / watched: running, 39 of 39 drawn steps are uneven/);
    assert.doesNotMatch(line, /not watched: running/);
  }
});

test("a pawn given its place alone fails on speed, and on height when watched", async () => {
  const { line, failed } = await scripted({ follows: false });
  assert.equal(failed, 1);
  assert.match(line, /not watched: running, the pawn's speed is 0\.00/);
  assert.match(line, / watched: running, the pawn's speed is 0\.00/);
  assert.doesNotMatch(line, /not watched: crouched, the pawn is/);
  assert.match(line, / watched: crouched, the pawn is 56\.00 high/);
  assert.match(line, /not watched: crouched, a script reads the view height 41\.00/);
});

test("an observer that never watches makes the fixture invalid", async () => {
  const { line } = await scripted({ spies: false });
  assert.match(line, /watched: the observer isn't watching the player, so the fixture is invalid/);
});

test("legacy, level 3, and level 3 with the observer's link jittered", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "legacyjitter", "legacymild",
    "snap3", "snap3jitter", "snap3mild"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 0, 0, 3, 3, 3]);
  assert.deepEqual(CONFIGS.map((c) => c.jitter), [undefined, `0,${JITTER_MS}`,
    `0,${MILD_JITTER_MS}`, undefined, `0,${JITTER_MS}`, `0,${MILD_JITTER_MS}`]);
});
