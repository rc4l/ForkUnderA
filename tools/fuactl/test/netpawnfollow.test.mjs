// [Kaori-Chani] netpawnfollow's fixture, the faults of its reads, and a whole pass on a scripted
// server and observer, right and as a pawn with no velocity or crouch has it.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { playsPlayers } from "../src/netplay.mjs";
import { CONFIGS, HEIGHT, VIEW_HEIGHT, RUN_READS, STOP_READS, REST_READS, TAG, JITTER_MS,
  MILD_JITTER_MS, buildPawnFollowPk3, viewOf, pawnsOf, median, stepOf, stepFigures, runFaults,
  stopFaults,
  poseFaults, stepText, judgeNetplay, nameByNumber, numberFaults,
  PLAYER_TID, VIEW_SCRIPT, SAMPLES_A_TIC, TIC_MS, placeAt, ticsAhead, ticOfPlace, drawnFigures,
  drawnFaults, drawnText, MAX_JITTERED, SEE_TAG, SEE_TICS, lateFigures, seeCode, stillFaults,
  MAX_STILL, GAP_READS, LEAD_TICS, LENGTH,
  seenOff, leadFaults, MOST_LATE, MOST_SEEN_OFF, SEE_SCRIPT } from "../scenarios/netpawnfollow.mjs";

const run = (n, speed, { step = speed, v = speed } = {}) => Array.from({ length: n }, (_, i) =>
  ({ tic: 10 + i, ms: i * TIC_MS, x: 0, y: i * step, px: 0, py: Math.max(0, i - 1) * step,
    hgt: HEIGHT,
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

test("the pawn is read, never its mirror", () => {
  const pawn = { player: 0, x: 1, y: 2, px: 0, py: 1, vx: 3, vy: 4, vz: 5, hgt: 56 };
  const mirror = { player: 0, mirror: 1, y: 6 };
  const reads = [{ tic: 7, ms: 3, replies: [{ actors: [mirror, pawn, { player: 1 }] },
    { leveltime: 90 }] }, { tic: 8, replies: [{ actors: [pawn] }] }, { tic: 9, replies: [null] }];
  const [a, b, ...rest] = pawnsOf(reads, 0);
  assert.deepEqual(a, { tic: 7, ms: 3, time: 90, x: 1, y: 2, px: 0, py: 1, hgt: 56, v: [3, 4, 5],
    mirror: true });
  assert.equal(b.mirror, false);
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

// [Kaori-Chani] The frames of a run at 8 a tic, `rate` a tic, drawn `behind` tics after the server
// on a client whose count is 100 ahead of its.
const frames = (tics, rate, behind) => Array.from({ length: tics * rate + 1 }, (_, i) =>
  ({ t: 110 + i / rate, y: (i / rate - behind) * 8 }));
const ahead = (pawns) => pawns.map((p) => ({ ...p, tic: p.tic + 100 }));

test("a place is found between the frames, tics or steps either side", () => {
  const rows = [{ t: 1, y: 0 }, { t: 1.5, y: 4 }, { t: 3, y: 16 }];
  assert.equal(placeAt(rows, 1), 0);
  assert.equal(placeAt(rows, 1.25), 2);
  assert.deepEqual([0.5, 2, 3].map((t) => placeAt(rows, t)), [null, null, null]);
  const s = run(6, 8);
  assert.equal(ticOfPlace(s, 12), 11.5);
  assert.deepEqual([-1, 40].map((y) => ticOfPlace(s, y)), [null, null]);
  assert.ok(Math.abs(ticsAhead(s, ahead(s)) - 100) < 1e-6);
});

test("the screen's figures are the same at any frame rate", () => {
  const s = run(RUN_READS, 8);
  for (const rate of [1, 3, 20]) {
    const f = drawnFigures(frames(20, rate, 2.5), s, ahead(s));
    assert.deepEqual({ ...f, behind: f.behind.toFixed(2) }, { frames: 20 * rate + 1,
      steps: 20 * SAMPLES_A_TIC - 1, uneven: 0, still: 0, back: 0, behind: "2.50", told: null });
  }
});

test("a stand, the hop after it and a frame that goes back are counted", () => {
  const s = run(RUN_READS, 8), f = frames(20, 4, 2);
  for (const i of [40, 41, 42, 43]) f[i].y = f[39].y;
  const held = drawnFigures(f, s, ahead(s));
  assert.deepEqual([held.uneven, held.still, held.back], [5, 4, 0]);
  assert.deepEqual(drawnFaults(held), []);
  assert.deepEqual(drawnFaults({ ...held, uneven: 20 }),
    ["running, 20 of 79 steps on the screen are uneven"]);
  assert.deepEqual(drawnFaults({ ...held, uneven: 20 }, MAX_JITTERED), []);
  const g = frames(20, 4, 2);
  g[40].y = g[38].y;
  assert.equal(drawnFigures(g, s, ahead(s)).back, 1);
  // [Kaori-Chani] Two frames at one time, as with cl_capfps.
  g.splice(41, 0, { ...g[40] });
  assert.equal(drawnFigures(g, s, ahead(s)).steps, 20 * SAMPLES_A_TIC - 1);
});

test("a player who stands still over a gap fails level 3, over both runs together", async () => {
  assert.deepEqual(stillFaults({ still: 6, steps: 320 }, MAX_STILL), []);
  assert.deepEqual(stillFaults({ still: 7, steps: 320 }, MAX_STILL),
    ["running, they stood still on 7 of 320 steps on the screen"]);
  assert.match((await scripted({ still: 1, config: CONFIGS[4] })).line,
    /^FAIL x: running, they stood still on 8 of 158 steps .*; over both runs 8 of 158 steps/);
  for (const config of [CONFIGS[1], CONFIGS[3]]) {
    const { line, failed } = await scripted({ still: 1, config });
    assert.equal(failed, 0, line);
    assert.match(line, /over both runs 8 of 158 steps on the screen stood still$/);
  }
});

test("a screen that drew nothing, or nowhere the server was read, says so", () => {
  const s = run(RUN_READS, 8);
  const none = drawnFigures([], s, ahead(s));
  assert.deepEqual(none, { frames: 0, steps: 0, uneven: 0, still: 0, back: 0, behind: null,
    told: null });
  assert.equal(drawnText(none), "the screen's steps went unread, 0 frames");
  assert.deepEqual(drawnFaults(none), bad("the screen's steps went unread, 0 frames"));
  assert.match(drawnText(drawnFigures(frames(5, 2, 90), s, ahead(s))), /, [?] tics behind/);
});

// [Kaori-Chani] A record at 8 a tic slid into over the tic it is played on, one waiting: half a tic
// and one behind at its middle, and half a tic less than the one where drawn a tic on.
test("a run's delay behind the newest snapshot is the same at any frame rate", () => {
  const at = (rate, on) => Array.from({ length: 20 * rate }, (_, i) => ({ t: 50 + (i + 0.5) / rate,
    y: 8 * ((i + 0.5) / rate + on), ny: 8 * (Math.floor(i / rate) + 2), waits: 1 }));
  for (const rate of [1, 4]) {
    for (const [on, late] of [[0, 1.5], [1, 0.5]]) {
      const f = lateFigures([...at(rate, on), { t: 80, y: 0 }], 8);
      assert.ok(Math.abs(f.late - late) < 1e-9 && f.waits === 1, `${rate} ${on} ${f.late}`);
    }
  }
  assert.equal(lateFigures([{ t: 1, y: 2 }], 8), null, "one whose records aren't played");
  assert.equal(lateFigures(at(1, 0), 0), null);
  const s = run(RUN_READS, 8);
  assert.match(drawnText(drawnFigures(at(4, 0), s, ahead(s))),
    /tics behind the server, 1\.50 behind the newest snapshot with 1\.00 waiting, over 80 frames$/);
});

test("a script's read is held to where its own tic left the player", () => {
  const code = seeCode(7);
  assert.ok(code.every(Number.isInteger) && code.includes(SEE_TICS) && code.includes(PLAYER_TID));
  assert.deepEqual(code.slice(-3), [PCD.IFGOTO, 8 + 4 * 7, PCD.TERMINATE]);
  assert.ok(SEE_TICS > GAP_READS && GAP_READS > RUN_READS);
  // [Kaori-Chani] Two long runs, their reading's own tics and the glides fit the room at a walk.
  assert.ok(2 * (LEAD_TICS + GAP_READS + 60) * 8.34 < LENGTH - 128);
  const pawns = run(6, 8).map((p, i) => ({ ...p, time: 101 + i }));
  const log = (late) => pawns.map((p, i) =>
    `${SEE_TAG}${100 + i} ${(p.y - late) * 65536}\n`).join("");
  assert.equal(seenOff(log(0), pawns), 0);
  assert.equal(seenOff(log(8), pawns), 8);
  assert.equal(seenOff("nothing", pawns), null);
});

test("a run drawn on its record, or read by a script a step late, fails level 3", () => {
  const told = (late) => ({ late, waits: 1 });
  assert.deepEqual(leadFaults(told(1 + MOST_LATE), -MOST_SEEN_OFF), []);
  assert.deepEqual(leadFaults(told(1.5), 8), [
    "running, they are drawn 1.50 tics behind the newest snapshot with 1.00 waiting",
    "running, a script reads them 8.00 units behind where its tic leaves them"]);
  assert.deepEqual(leadFaults(null, null), [...bad("no frame told the newest snapshot's place"),
    ...bad("no script read the player on a tic of the run")]);
});

test("a run's speed is the server's, near enough, and its steps even", () => {
  const s = run(RUN_READS, 8);
  assert.deepEqual(runFaults(s, run(RUN_READS, 8, { v: 7.25 })), []);
  assert.deepEqual(runFaults(s, run(RUN_READS, 8, { v: 0 })),
    ["running, the pawn's speed is 0.00, the server's 8.00"]);
  const rough = run(RUN_READS, 8).map((p, i) => ({ ...p, y: p.y + (i % 2) * 4 }));
  assert.deepEqual(runFaults(s, rough),
    ["running, 39 of 39 drawn steps are uneven"]);
  const some = run(RUN_READS, 8).map((p, i) => ({ ...p, y: p.y + (i % 6 === 1 ? 4 : 0) }));
  assert.deepEqual(runFaults(s, some), ["running, 14 of 39 drawn steps are uneven"]);
  assert.deepEqual(runFaults(s, some, MAX_JITTERED), []);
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
// Their frames tell the newest snapshot's place `late` tics on, and their script reads what a tic
// left.
// Their screen stands still for `still` tics of a run.
function scripted({ follows = true, spies = true, rough = false, lost = 0, late = 0, still = 0,
  config = CONFIGS[3] } = {}) {
  let log = "";
  const st = { forward: false, crouch: false, watched: false };
  const deps = {
    waitTics: async () => {},
    // [Kaori-Chani] The script that prints each tic, which an exec would wait out.
    send: async (c, text) => {
      assert.equal(text, `puke ${SEE_SCRIPT}`);
      for (const p of run(RUN_READS, 8)) log += `${SEE_TAG}${p.tic - 1} ${p.y * 65536}\n`;
    },
    exec: async (c, text) => {
      if (text === "spynext") st.watched = spies;
      if (/^[+-]/.test(text)) st[text.slice(1)] = text[0] === "+";
      const share = follows && st.crouch ? 0.5 : 1;
      return text === `puke ${VIEW_SCRIPT}` ? `${TAG}${VIEW_HEIGHT * share * 65536}\n` : "";
    },
    readLog: () => log,
    takeShown: async () => ({ lost,
      frames: frames(20, 2, 2).map((f, i, all) => ({ ...f, t: f.t - 100, waits: 0,
        y: all[(i > 9 && i <= 9 + 2 * still) ? 9 : i].y,
        ny: f.y + 8 * (0.5 + late - (f.t - Math.floor(f.t))) })) }),
    readEachTic: async (c, tics) => run(tics, st.forward ? 8 : 0).map((p) => {
      const own = c === "server" || follows;
      const crouched = st.crouch && (own || !st.watched);
      const off = rough && c === "observer" && st.forward && p.tic % 2 ? 4 : 0;
      const row = { player: 0, x: p.x, y: p.y + off, px: p.px, py: p.py, vx: 0,
        vy: own ? p.v[1] : 0,
        vz: 0, hgt: HEIGHT * (crouched ? 0.5 : 1) };
      const mirror = c === "observer" && !st.watched ? [{ player: 0, mirror: 1, y: p.y }] : [];
      return { tic: p.tic, ms: p.ms,
        replies: [{ actors: [...mirror, row] }, { leveltime: p.tic }] };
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
  const drawn = "the screen's steps ran 0/79 uneven, 0 still, 0 back, 2.00 tics behind the server, "
    + "0.00 behind the newest snapshot with 0.00 waiting, over 41 frames";
  const read = "a script read the pawn 0.00 units behind where its tic left it";
  assert.ok(r.line.includes(`; not watched ${drawn}; not watched ${read}; `)
    && r.line.endsWith(`; watched ${drawn}; watched ${read}; over both runs 0 of 158 steps on `
      + "the screen stood still"));
  assert.match((await scripted({ lost: 3 })).line, /frames, 3 more not kept; watched a script/);
  assert.equal(STOP_READS > REST_READS, true);
});

test("a run drawn on its record fails at level 3, and is only told on legacy", async () => {
  const { line } = await scripted({ late: 0.5 });
  assert.match(line, /; watched: running, they are drawn 0.50 tics behind /);
  const legacy = await scripted({ late: 0.5, config: CONFIGS[0] });
  assert.doesNotMatch(legacy.line, /they are drawn/);
});

test("a pawn's steps are judged on every link, watched or not", async () => {
  for (const config of CONFIGS.filter(playsPlayers)) {
    const { line, failed } = await scripted({ rough: true, config });
    assert.equal(failed, 1);
    const all = (config.runReads ?? RUN_READS) - 1;
    for (const who of ["x: not watched", "; watched"]) {
      assert.ok(line.includes(`${who}: running, ${all} of ${all} drawn steps are uneven`), line);
    }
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

test("legacy, level 2 and level 3, each with the observer's link jittered too", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "legacyjitter", "legacymild",
    "level2", "level2jitter", "level2mild", "snap3", "snap3jitter", "snap3mild"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 0, 0, 2, 2, 2, 3, 3, 3]);
  assert.deepEqual(CONFIGS.filter((c) => c.mostUneven).map((c) => c.name),
    ["legacyjitter", "level2jitter", "snap3jitter"]);
  assert.ok(CONFIGS.every((c) => (c.mostUneven !== undefined) === (c.mostStill === MAX_STILL)
    && (c.mostStill !== undefined) === (c.runReads === GAP_READS)));
  const links = [undefined, `0,${JITTER_MS}`, `0,${MILD_JITTER_MS}`];
  assert.deepEqual(CONFIGS.map((c) => c.jitter), [...links, ...links, ...links]);
});
