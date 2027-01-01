// [Kaori-Chani] netfastplayer's fixture and scripts, a stage's faults, and a whole pass on a
// scripted server and observer whose screen slides the player's steps or jumps them.
import test from "node:test";
import assert from "node:assert/strict";
import { ACSF, PCD } from "../src/acs.mjs";
import { MILD_JITTER_MS, PLAYER_TID, TIC_MS } from "../scenarios/netpawnfollow.mjs";
import { CONFIGS, CEILING, DROP_Z, DROP_SCRIPT, FALL_Y, FAR_STEP, LENGTH, RATE, READS, RUN_SCRIPT,
  RUN_TICS, SPEED, STAGES, START_Y, WALL_FROM, WALL_LEAD, WALL_ROUNDS, WALL_RUNS, WALL_SCRIPT,
  WALL_SLACK, WALL_Y, buildFastPlayerPk3, dropCode, judgeNetplay, placesOf, runCode, stageFaults,
  wallCode, wallFaults } from "../scenarios/netfastplayer.mjs";

const row = (y, extra = {}) => ({ player: 0, y, z: -y, ...extra });

test("the fixture builds, with room for the run and the fall", () => {
  assert.ok(buildFastPlayerPk3().length > 0);
  // [Kaori-Chani] A run's last glide is its speed over the friction, a tenth of it a tic.
  assert.ok(START_Y + SPEED * (RUN_TICS + 11) < LENGTH);
  assert.ok(DROP_Z + 56 < CEILING && FALL_Y < LENGTH);
  const [run, fall] = STAGES;
  assert.ok(run.lead + READS < RUN_TICS && SPEED > FAR_STEP && fall.lead > FAR_STEP);
  assert.ok((fall.lead + READS) ** 2 / 2 < DROP_Z);
});

test("the scripts name the player, one a speed each tic and one a height", () => {
  const run = runCode(), drop = dropCode();
  assert.ok([...run, ...drop].every(Number.isInteger));
  assert.equal(run.filter((w) => w === ACSF.SetActorVelocity).length, RUN_TICS);
  assert.ok(run.includes(SPEED * 65536) && run.includes(PLAYER_TID));
  assert.ok(drop.includes(DROP_Z * 65536) && drop.includes(PCD.SETACTORPOSITION));
});

test("the wall's run meets it partway through a step, for as long as it is read", () => {
  const [[toward, there], [away, back]] = WALL_RUNS;
  assert.ok((WALL_FROM - 16) % toward !== 0 && toward * there > -away * back);
  assert.ok(WALL_ROUNDS * (there + back) > WALL_LEAD + READS);
  const code = wallCode();
  assert.ok(code.every(Number.isInteger) && code.includes((LENGTH - WALL_FROM) * 65536));
  assert.equal(code.filter((w) => w === away * 65536).length, back * WALL_ROUNDS);
});

test("a player drawn in the wall fails, and one never there is the fixture's", () => {
  const server = [{ y: WALL_Y - 200 }, { y: WALL_Y - 0.5 }];
  const frames = (y) => Array.from({ length: READS * 4 }, () => ({ y }));
  assert.deepEqual(wallFaults(server, frames(WALL_Y + WALL_SLACK)), []);
  assert.match(wallFaults(server, frames(WALL_Y + 24))[0], /140 of 140 frames .* up to 24.0 units/);
  assert.match(wallFaults(server.slice(0, 1), frames(0))[0], /from 4904.0 to 4904.0, so the fix/);
  assert.match(wallFaults(server.slice(1), frames(0))[0], /from 5103.5 to 5103.5, so the fixture/);
  assert.match(wallFaults(server, [])[0], /drew 0 frames, so the fixture/);
});

test("a place is the pawn's, along the stage's way", () => {
  const reads = [{ tic: 5, ms: 1, replies: [{ actors: [row(9, { mirror: 1 }), row(3)] }] },
    { tic: 6, ms: 2, replies: [null] }];
  for (const { along } of STAGES)
    assert.deepEqual(placesOf(reads, 0, along), [{ tic: 5, ms: 1, y: 3 }]);
});

test("a stage too slow, unread or drawn too seldom is the fixture's", () => {
  const at = (speed) => Array.from({ length: READS }, (_, i) => ({ tic: i, ms: i, y: i * speed }));
  const frames = (rate) => Array.from({ length: 41 }, (_, i) => ({ t: i / rate, y: 0 }));
  const f = { steps: 40, still: 10 };
  assert.deepEqual(stageFaults(at(40), at(40), frames(4), f), []);
  assert.deepEqual(stageFaults(at(40), at(40), frames(4), { ...f, still: 11 }),
    ["the screen stood still for 11 of 40 quarter tics"]);
  assert.match(stageFaults(at(40), [], frames(4), f)[0], /read on 35 and 0 tics, so the fixture/);
  assert.match(stageFaults(at(32), at(32), frames(4), f)[0], /only 0 of the server's 34 steps/);
  assert.match(stageFaults(at(40), at(40), frames(2), f)[0], /drew 2.0 frames a tic, not 3, so/);
  assert.match(stageFaults(at(40), at(40), [], f)[0], /drew NaN frames a tic/);
});

// [Kaori-Chani] A player at SPEED a tic, whose screen at four frames a tic shows them two tics
// behind, slid over each tic or, with `jumps`, put at its end at once; and at the wall stopped
// there on the server and, but for `past` units, on the screen.
function scripted({ jumps = false, past = 0 } = {}) {
  const sent = [];
  const atWall = () => sent.at(-1) === `puke ${WALL_SCRIPT}`;
  const stop = (y, most) => (atWall() ? Math.min(y + WALL_Y - 300, most) : y);
  const place = (t) => stop((jumps ? Math.ceil(t) : t) * SPEED, WALL_Y + past);
  const deps = {
    waitTics: async () => {}, exec: async (_c, text) => { sent.push(text); },
    takeShown: async () => ({ lost: 0, frames: Array.from({ length: READS * 4 }, (_, i) =>
      ({ t: i / 4, ...row(place(i / 4 - 2)) })) }),
    readEachTic: async (_c, tics) => Array.from({ length: tics }, (_, i) =>
      ({ tic: i, ms: i * TIC_MS, replies: [{ actors: [row(stop(i * SPEED, WALL_Y))] }] })),
  };
  const set = { server: { c: "server" }, clients: [{ role: "player", player: 0 },
    { role: "observer", player: 1, c: "observer" }] };
  return judgeNetplay(set, "x", {}, deps).then((r) => ({ ...r, sent }));
}

test("a player slid over each tic passes, running and falling", async () => {
  const { line, failed, sent } = await scripted();
  assert.equal(failed, 0, line);
  assert.match(line, /; running the screen's steps ran 0[/]138 uneven, 0 still, .*; falling the/);
  assert.deepEqual(sent, [RUN_SCRIPT, DROP_SCRIPT, WALL_SCRIPT].map((n) => `puke ${n}`));
  assert.match(line, /; at the wall 0.00 units past where the server can have them at most$/);
  assert.match((await scripted({ past: 24 })).line, /^FAIL x: at the wall, \d+ of 140 frames drew/);
});

test("a player drawn at each step's end at once fails both", async () => {
  const { line, failed } = await scripted({ jumps: true });
  assert.equal(failed, 1);
  assert.match(line, /: running, the screen stood still for \d+ of 138 quarter tics; falling, the/);
});

test("legacy, level 2 and level 3, clean and with a little jitter, at a rate that tells a slide", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap_nolegacy, c.jitter]), [
    ["legacy", 0, undefined], ["legacymild", 0, `0,${MILD_JITTER_MS}`],
    ["level2", 2, undefined], ["level2mild", 2, `0,${MILD_JITTER_MS}`],
    ["snap3", 3, undefined], ["snap3mild", 3, `0,${MILD_JITTER_MS}`]]);
  assert.ok(CONFIGS.every((c) => c.clientCvars.vid_maxfps === RATE && RATE / 35 > 4));
});
