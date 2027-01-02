import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { PCD } from "../src/acs.mjs";
import { parseExpectFail, classifyOutcome } from "../src/expectfail.mjs";
import { VIEWPOINTS, CONFIGS, SAMPLE_TICS, MAX_STALL_TICS, UNIT_TICS, buildMap, buildPk3, moverWords, loggerWords, poseStats, partStats, partFaults, describe, parseUzdoomLog, keysOf, statsFaults, judgeMachine, compareWithUzdoom } from "../scenarios/netskyfar.mjs";

const run = (n, every = 1) => Array.from({ length: n }, (_, i) => ({ tic: 100 + i, key: String(Math.floor(i / every)) }));

test("the viewpoints sit inside the snapshot cull, past it and past the far cull", () => {
  const far = VIEWPOINTS.map((v) => v.baseX);
  assert.ok(far[0] < 4096 && far[1] > 4096 && far[2] > 2 * 6000);
  assert.equal(new Set(VIEWPOINTS.map((v) => v.y)).size, VIEWPOINTS.length);
  const text = buildMap().textmap();
  for (const v of VIEWPOINTS) assert.match(text, new RegExp(`id = ${v.tid};`));
  assert.ok(buildPk3().length > 0);
});

test("the configs run the snapshot at level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [3, 3]);
  assert.ok(CONFIGS.every((c) => c.serverCvars.fua_snap === 1));
});

test("the mover sets each viewpoint's angle and position every tic; the logger logs each", () => {
  const mover = moverWords();
  assert.equal(mover.filter((w) => w === PCD.SETACTORANGLE).length, VIEWPOINTS.length);
  assert.equal(mover.filter((w) => w === PCD.SETACTORPOSITION).length, VIEWPOINTS.length);
  assert.equal(loggerWords().filter((w) => w === PCD.ENDLOG).length, VIEWPOINTS.length);
});

test("a pose changing every tic changes on every step and holds one tic", () => {
  assert.deepEqual(poseStats(run(10)), { share: 1, stall: 1, steps: 9, span: 9 });
});

test("a pose changing every fourth tic holds four tics", () => {
  const s = poseStats(run(16, 4));
  assert.equal(s.stall, 4);
  assert.equal(s.share, 3 / 15);
});

test("a step over a skipped tic counts for no share, and a frozen pose holds the whole run", () => {
  assert.equal(poseStats([{ tic: 1, key: "a" }, { tic: 3, key: "b" }]).steps, 0);
  assert.deepEqual(poseStats(run(5, 100)), { share: 0, stall: 5, steps: 4, span: 4 });
  assert.deepEqual(poseStats([]), { share: 0, stall: 0, steps: 0, span: 0 });
});

test("UZDoom's skypose lines become samples by tid", () => {
  const byTid = parseUzdoomLog("junk\nskypose 0 11 0 8519680\r\nskypose 1 11 256 8585216\nskypose 0 13 0 1\n");
  assert.deepEqual(byTid.get(11), [{ tic: 0, angle: "0", x: "8519680" }, { tic: 1, angle: "256", x: "8585216" }]);
  assert.equal(byTid.get(13).length, 1);
});

// [Doruk-Aksoy] A wire that rounds the angle but not the position shows in the angle's numbers alone.
test("the angle and the position are judged apart", () => {
  const samples = Array.from({ length: 12 }, (_, i) => ({ tic: i, angle: String(Math.floor(i / 6)), x: String(i) }));
  const s = partStats(samples);
  assert.equal(s.x.stall, 1);
  assert.equal(s.angle.stall, 6);
  assert.deepEqual(partFaults("far", s, null), ["far angle: only 11 tic-to-tic steps sampled", `far angle: held one pose 6 tics, over ${MAX_STALL_TICS}`, "far x: only 11 tic-to-tic steps sampled"]);
  assert.match(describe("far", s), /^far angle 3\.2\/s hold 6, x 35\.0\/s hold 1$/);
});

test("rows are keyed by the viewpoint whose y they stand on, a mirror taken over a copy", () => {
  const v = VIEWPOINTS[1];
  const { keys, counts } = keysOf([{ c: "SkyViewpoint", y: v.y, x: 1, angle: 2 }, { c: "SkyViewpoint", y: v.y, x: 3, angle: 4, mirror: 1 }, { c: "DoomImp", y: v.y, x: 0, angle: 0 }, { c: "SkyViewpoint", y: -5, x: 0, angle: 0 }]);
  assert.deepEqual(keys.get(v.tid), { angle: "4.0000", x: "3.0000" });
  assert.equal(counts.get(v.tid), 2);
  assert.equal(keys.size, 1);
});

test("a machine under half UZDoom's share or holding a pose too long fails", () => {
  const good = { share: 1, stall: 1, steps: SAMPLE_TICS, span: SAMPLE_TICS };
  assert.deepEqual(statsFaults("far", good, good), []);
  assert.match(statsFaults("far", { ...good, share: 0.3 }, good)[0], /under 50% of UZDoom's 100%/);
  assert.match(statsFaults("far", { ...good, stall: MAX_STALL_TICS + 1 }, good)[0], /held one pose/);
  assert.match(statsFaults("far", { ...good, steps: 3 }, null)[0], /only 3/);
  const coarse = { ...good, share: 1 / UNIT_TICS, stall: UNIT_TICS + MAX_STALL_TICS };
  assert.equal(statsFaults("far", coarse, good).length, 1, "a step of a whole unit and what the smoothing bridges");
  assert.match(statsFaults("far", { ...coarse, stall: coarse.stall + 1 }, good)[1], /held one pose 9 tics, over 8/);
});

test("a machine missing a viewpoint or holding two rows of it fails", () => {
  const byTid = new Map(VIEWPOINTS.map((v) => [v.tid, run(SAMPLE_TICS + 1).map(({ tic, key }) => ({ tic, angle: key, x: key }))]));
  assert.equal(judgeMachine("m", { byTid, extra: new Map() }, null).failed, 0);
  byTid.set(VIEWPOINTS[0].tid, []);
  const r = judgeMachine("m", { byTid, extra: new Map([[VIEWPOINTS[1].tid, 2]]) }, null);
  assert.deepEqual(r, { lines: ["FAIL m: near: no SkyViewpoint row", "FAIL m: mid: 2 rows"], failed: 1 });
});

// [MGOOOOOO] The known fault beside each kind of new one: the list takes the first alone and lets none of the others pass for it.
test("a new fault on a machine with a known one is not taken for it", () => {
  const entries = parseExpectFail(fs.readFileSync(new URL("../expect-fail.txt", import.meta.url), "utf8"));
  const pose = (a, x) => Array.from({ length: SAMPLE_TICS + 1 }, (_, i) => ({ tic: 100 + i, angle: String(Math.floor(i / a)), x: String(Math.floor(i / x)) }));
  const reference = new Map(VIEWPOINTS.map((v) => [v.tid, partStats(pose(1, 1))]));
  const kind = (near, mid = [1, 1], far = [1, 1], extra = []) => {
    const byTid = new Map(VIEWPOINTS.map((v, i) => [v.tid, [near, mid, far][i] ? pose(...[near, mid, far][i]) : []]));
    return classifyOutcome("netskyfar", { code: 1, lines: judgeMachine("MAP01 snap3 player player 0", { byTid, extra: new Map(extra) }, reference).lines }, entries).kind;
  };
  const known = [1, 4];
  assert.equal(kind(known), "expected");
  assert.equal(kind(known, known, known), "expected", "every sky moves in whole units");
  assert.equal(kind(known, [1, 1], [1000, 1]), "unexpected", "the far sky's angle stands still");
  assert.equal(kind(known, null), "unexpected", "the mid sky is missing");
  assert.equal(kind([1, 40]), "unexpected", "the near sky stands still for 40 tics");
  assert.equal(kind(known, [1, 1], [1, 1], [[VIEWPOINTS[2].tid, 2]]), "unexpected", "the far sky is there twice");
});

test("UZDoom's numbers reach every netgame's judge, and both sides' lines are kept", async () => {
  const reference = new Map();
  let seen = null;
  const out = await compareWithUzdoom({ name: "x" }, {
    uzdoom: () => ({ line: "PASS UZDoom", failed: 0, reference }),
    online: async (opts) => { seen = opts.judgeNetplay; return { lines: ["FAIL net"], failed: 1 }; },
  });
  assert.equal(typeof seen, "function");
  assert.deepEqual(out, { lines: ["PASS UZDoom", "FAIL net"], failed: 1 });
});
