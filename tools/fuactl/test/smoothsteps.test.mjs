import { test } from "node:test";
import assert from "node:assert/strict";
import { buildStepsMap, buildStepsWad, drawnRows, glides, judgeFollower, judgeMoved, judgeWalker, FOLLOWS, HOST, MOVED, SPOT, TELEPORT_SPOT, judgeLaunch, LANE, TICS, WALKERS } from "../scenarios/smoothsteps.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const WALKER = { name: "W", speed: 8, gap: 4 };

// [Doruk-Aksoy] A walker's tics, stepping 8 units every fourth: drawn evenly over them, or in the step's first and still for the rest.
const walk = (smooth, n = 40) => Array.from({ length: n }, (_, i) => {
  const k = Math.floor(i / 4), at = [8 * (k + 1), 0, 0];
  const from = smooth ? 2 * i : i % 4 ? at[0] : 8 * k, to = smooth ? 2 * i + 2 : at[0];
  return { W: { at, from: [from, 0, 0], to: [to, 0, 0] } };
});

test("the map is closed and every walker has a lane of its own", () => {
  const u = parseUdmf(buildStepsMap().textmap()), ends = new Map();
  for (const l of u.linedef) for (const v of [l.v1, l.v2]) ends.set(v, (ends.get(v) || 0) + 1);
  assert.deepEqual([...ends.values()].filter((n) => n < 2), []);
  assert.equal(new Set(u.thing.filter((t) => t.type !== 1).map((t) => Math.floor(t.y / LANE))).size, WALKERS.length);
  for (const { name } of WALKERS) assert.ok(buildStepsWad().toString("latin1").includes(`actor ${name} `));
});

test("the command's lines are read as places, whatever else was printed", () => {
  const rows = drawnRows("copied tic 12\ncopied 7 W at 8.000 -1.500 0.000 from 0.000 -1.500 0.000 to 2.000 -1.500 0.000\nother\n");
  assert.deepEqual(rows, { W: { at: [8, -1.5, 0], from: [0, -1.5, 0], to: [2, -1.5, 0] } });
});

test("an even walk passes with the setting and a stepping one without, and neither the other way round", () => {
  assert.deepEqual(judgeWalker(WALKER, walk(true), true), []);
  assert.deepEqual(judgeWalker(WALKER, walk(false), false), []);
  assert.match(judgeWalker(WALKER, walk(false), true).join(), /drawn still/);
  assert.match(judgeWalker(WALKER, walk(true), false).join(), /units behind/);
});

test("a jump, a walker too far behind, one that stood and one not listed are faults", () => {
  const jump = walk(true); jump[9].W.from = [50, 0, 0];
  assert.match(judgeWalker(WALKER, jump, true).join(), /jumping 1 times/);
  const behind = walk(true); behind[9].W.at = [80, 0, 0];
  assert.match(judgeWalker(WALKER, behind, true).join(), /units behind/);
  assert.match(judgeWalker(WALKER, walk(true, 4), true).join(), /walked only/);
  assert.match(judgeWalker(WALKER, [{}], true).join(), /not listed/);
});

// [Doruk-Aksoy] A launch faked at its console: each `map` starts a level over, whose walkers shift aside by shift[level], and `stuck` keeps gliding once the flag is taken.
function fakeLaunch({ shift = [0, 0, 0], stuck = false, start = 40, copy = [50, 0] } = {}) {
  const smooth = walk(true, TICS), plain = walk(false, TICS), at = (r, by) => r.map((v) => (v + by).toFixed(3)).join(" ");
  let setting = 0, i = 0, asked = false, place = null, taken = false;
  const line = (w) => {
    const r = (glides(w, setting) && !(taken && !stuck && w.name === MOVED) ? smooth : plain)[i % TICS].W;
    const [a, f, t] = [r.at, r.from, r.to].map((p) => at(p.map((v) => v * w.speed / 8), shift[setting]));
    return [w.name, ...(w.name === HOST ? [FOLLOWS] : [])].map((n) => `copied 1 ${n} at ${a} from ${f} to ${t}`).join("\n");
  };
  const exec = async (_, cmd) => {
    if (/^cl_fua_smoothsteps/.test(cmd)) setting = Number(cmd.split(" ")[1]);
    if (/^map/.test(cmd)) { i = 0; asked = false; place = null; taken = false; }
    if (cmd === "fua_copy_report") return `copy before views: ${copy[0]} compared, ${copy[1]} differed`;
    if (cmd === "puke 1") place = SPOT;
    if (cmd === "puke 3") place = TELEPORT_SPOT;
    if (cmd === "puke 2") { place = null; taken = true; i = 0; }
    if (cmd !== "fua_copy_monsters") return "";
    if (!asked) { asked = true; return `copied tic ${start}`; }
    if (place) return `copied 1 ${MOVED} at ${place.join(" ")} from ${place.join(" ")} to ${place.join(" ")}`;
    const text = WALKERS.map(line).join("\n"); i++;
    return text;
  };
  return judgeLaunch({ rpc: async () => {} }, null, "MAP01 vk", {}, { step: async () => {}, settle: async () => {}, exec });
}

test("a launch passes when every level smooths whom it should and stands the walkers in the same places", async () => {
  assert.equal((await fakeLaunch()).line, "PASS MAP01 vk: 4 walkers over 90 tics at each of 3 levels");
  assert.match((await fakeLaunch({ shift: [0, 0, 1] })).line, /^FAIL MAP01 vk: at 2: the walkers stood elsewhere than without the setting$/);
  assert.match((await fakeLaunch({ stuck: true })).line, /at 1: its flag taken/);
  assert.match((await fakeLaunch({ copy: [50, 3] })).line, /3 of 50 drawn records differed/);
  assert.match((await fakeLaunch({ copy: [0, 0] })).line, /was not checked/);
  assert.match((await fakeLaunch({ start: 900 })).line, /at 0: paused at tic 900/);
});

test("each setting smooths the walkers its flags pick, and the four have every flag between them", () => {
  const names = (level) => WALKERS.filter((w) => glides(w, level)).map((w) => w.name);
  assert.deepEqual([names(0), names(1), names(2)], [[], ["ZxStepTwo", "ZxStepBetween"], ["ZxStepTwo", "ZxStepThree", "ZxStepBetween"]]);
});

test("a follower drawn off its host and a moved walker drawn off its spot are faults", () => {
  const row = (at, from = at, to = at) => ({ at, from, to });
  assert.deepEqual(judgeFollower([{ [HOST]: row([8, 0, 0], [0, 0, 0], [2, 0, 0]), [FOLLOWS]: row([8, 0, 40], [0, 0, 40], [2, 0, 40]) }]), []);
  assert.match(judgeFollower([{ [HOST]: row([8, 0, 0], [0, 0, 0], [2, 0, 0]), [FOLLOWS]: row([8, 0, 40]) }]).join(), /1 of 1 tics/);
  assert.deepEqual(judgeMoved([{ [MOVED]: row([0, 0, 0]) }, { [MOVED]: row(SPOT) }]), []);
  assert.match(judgeMoved([{ [MOVED]: row(SPOT, [SPOT[0] - 9, SPOT[1], 0]) }]).join(), /9.0 units off/);
  assert.match(judgeMoved([{}]).join(), /never seen/);
});
