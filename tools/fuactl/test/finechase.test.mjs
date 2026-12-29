import { test } from "node:test";
import assert from "node:assert/strict";
import { apart, buildMap, buildWad, inStep, judgeLaunch, judgeTics, JUDGES, KEEP, KINDS, LANE, PLAYER, rowsOf, STEP_TICS, TICS, tracksOf, WAKE_TIC } from "../scenarios/finechase.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const toPlayer = (x, y) => (Math.atan2(PLAYER[1] - y, PLAYER[0] - x) * 180) / Math.PI;
const row = (x, y, facing, from = facing, to = facing, frame = 0) => ({ x, y, facing, from, to, frame });
const rad = Math.PI / 180;

// [Doruk-Aksoy] Walks as the function promises, one maker a kind; a step every STEP_TICS tics.
const GOOD = {
  FzTurn: () => {
    let x = 1500, y = 200, facing = 180, drawn = 180, last = 180;
    return Array.from({ length: TICS }, (_, i) => {
      if (i % STEP_TICS === 0) { last = facing; const want = toPlayer(x, y), d = apart(want, facing); facing += Math.sign(d) * Math.min(48, Math.abs(d)); if (Math.abs(d) < 48) { x += 8 * Math.cos(facing * rad); y += 8 * Math.sin(facing * rad); } }
      const from = drawn; drawn = last + (apart(facing, last) * ((i % STEP_TICS) + 1)) / STEP_TICS;
      return row(x, y, facing, from, drawn);
    });
  },
  FzSpeed: () => Array.from({ length: TICS }, (_, i) => row(1500 + 3 * Math.floor(i / STEP_TICS), 500, 0)),
  FzAim: (step = 96, off = 0) => Array.from({ length: TICS }, (_, i) => { const want = toPlayer(1500, 900), k = Math.floor(i / STEP_TICS); return row(1500, 900, k >= 3 ? want + off : want + 180 - step * Math.min(k, 1), 0, 0, k >= 3 ? 5 : 0); })
    .map((r, i) => (Math.floor(i / STEP_TICS) === 2 ? { ...r, facing: toPlayer(1500, 900) } : r)),
  FzSnap: () => Array.from({ length: TICS }, (_, i) => row(1500, 1300, 170, 0, 0, i > 4 ? 5 : 0)),
  FzKeep: (d = KEEP) => Array.from({ length: TICS }, () => row(PLAYER[0] - d, PLAYER[1], 0)),
  FzSide: (flip = 30) => { let y = PLAYER[1]; return Array.from({ length: TICS }, (_, i) => { if (i % STEP_TICS === 0) y += Math.floor(i / STEP_TICS / flip) % 2 ? -8 : 8; return row(PLAYER[0] - 600, y, toPlayer(PLAYER[0] - 600, y)); }); },
  FzGroup: (n) => Array.from({ length: TICS }, (_, i) => row(1200, 0, 0, 0, 0, (Math.floor(i / 8) + n) % 4)),
  FzMarch: () => Array.from({ length: TICS }, (_, i) => row(1200, 0, 0, 0, 0, Math.floor(i / 8) % 4)),
};
function goodTics(change = {}) {
  const tracks = Object.fromEntries(KINDS.flatMap(({ name, at }) => at.map((_, k) => [`${name}#${k + 1}`, (change[name] ?? GOOD[name])(...(name === "FzGroup" || change[name] ? [k] : []))])));
  return Array.from({ length: TICS }, (_, i) => Object.fromEntries(Object.entries(tracks).map(([k, t]) => [k, t[i]])));
}

test("every walker stands in its own lane of a closed map", () => {
  const u = parseUdmf(buildMap().textmap());
  for (const [k, { num, at }] of KINDS.entries()) assert.deepEqual(u.thing.filter((t) => t.type === num).map((t) => Math.floor(t.y / LANE)), at.map(() => k));
  for (const { name } of KINDS) assert.ok(buildWad().toString("latin1").includes(`actor ${name} `));
});

test("the command's lines are read by actor", () => {
  assert.deepEqual(rowsOf("copied tic 9\ncopied 7 FzTurn at 1.000 -2.000 0.000 from 0.000 0.000 0.000 to 1.000 -2.000 0.000 facing 90.00 from 180.00 to 168.00 frame 2\n"),
    { "FzTurn#7": { x: 1, y: -2, facing: 90, from: 180, to: 168, frame: 2 } });
});

test("walks as promised pass", () => assert.deepEqual(judgeTics(goodTics()), []));

test("each promise broken is a fault", () => {
  const faults = (name, track) => JUDGES[name](track).join("; ");
  const quick = GOOD.FzTurn(); quick[0].facing = 180; quick[1].facing = 90;
  assert.match(faults("FzTurn", quick), /turned 90.0 degrees in one step/);
  const jumpy = GOOD.FzTurn(); jumpy[2] = { ...jumpy[2], from: 40, to: 0 };
  assert.match(faults("FzTurn", jumpy), /drawn turning 40.0 degrees in one tic; was drawn turning in jumps/);
  assert.match(faults("FzTurn", GOOD.FzTurn().map((r) => ({ ...r, facing: 45, x: 0, y: 0 }))), /turned only 0.0.*never faced.*came no nearer/);
  assert.match(faults("FzSpeed", GOOD.FzSpeed().map((r) => ({ ...r, x: r.x * 4 }))), /walked 12.0 units a step/);
  assert.match(faults("FzAim", GOOD.FzAim(48, 30)), /fired 30 degrees off/);
  assert.match(faults("FzAim", GOOD.FzAim(20)), /lined up by 1\d\d/);
  assert.match(faults("FzAim", GOOD.FzKeep()), /never fired/);
  assert.match(faults("FzSnap", GOOD.FzKeep()), /never fired/);
  assert.match(faults("FzSnap", GOOD.FzAim()), /before it fired/);
  assert.match(faults("FzKeep", GOOD.FzKeep(200)), /stood 200/);
  assert.match(faults("FzKeep", GOOD.FzKeep().map((r) => ({ ...r, facing: 180 }))), /faced 180/);
  assert.match(faults("FzSide", GOOD.FzSpeed()), /sidestepped only/);
  assert.match(faults("FzSide", GOOD.FzSide(1000)), /kept to one side/);
  assert.match(faults("FzSide", GOOD.FzSide(1).map((r) => ({ ...r, facing: 180 }))), /changed sides.*faced/);
});

test("a group in step, a march out of step and a walker not listed are faults", () => {
  assert.match(judgeTics(goodTics({ FzGroup: GOOD.FzMarch })).join(), /FzGroup walked in step on 100%/);
  assert.match(judgeTics(goodTics({ FzMarch: GOOD.FzGroup })).join(), /FzMarch walked in step on only 0%/);
  const tics = goodTics(); delete tics[5]["FzSnap#1"];
  assert.match(judgeTics(tics).join(), /FzSnap: 1 of 1 were listed/);
  assert.equal(inStep(tracksOf(goodTics(), "FzMarch")), 1);
});

test("a launch steps to the tic the walkers wake and judges from there", async () => {
  const tics = goodTics(), line = (k, r) => { const [name, id] = k.split("#"); return `copied ${id} ${name} at ${r.x} ${r.y} 0 from 0 0 0 to 0 0 0 facing ${r.facing} from ${r.from} to ${r.to} frame ${r.frame}`; };
  const launch = (start, skip = 0) => {
    let now = start;
    return judgeLaunch({ rpc: async () => ({}) }, null, "vk", {}, { settle: async () => {}, step: async (_, n) => { now += n; },
      exec: async (_, cmd) => (cmd === "fua_copy_monsters" ? [`copied tic ${now}`, ...Object.entries(tics[now - WAKE_TIC - 1 + skip] ?? {}).map(([k, r]) => line(k, r))].join("\n") : "") });
  };
  assert.deepEqual(await launch(40), { line: `PASS vk: ${KINDS.length} kinds of walker over ${TICS} tics`, failed: 0 });
  assert.match((await launch(40, 1)).line, /FAIL vk/);
  assert.match((await launch(WAKE_TIC + 5)).line, /after the walkers woke/);
});
