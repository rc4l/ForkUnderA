import { test } from "node:test";
import assert from "node:assert/strict";
import { FN, FI, CHECKS, RUNNER_HEALTH, HIT_DAMAGE, solve, acsAngle, logged, judgeAnswers, buildInterceptPk3 } from "../scenarios/acsintercept.mjs";
import { CONFIGS, SCRIPTS, SHOT_DAMAGE, judgeCopy, judgeNetplay, buildNetInterceptPk3 } from "../scenarios/netacsintercept.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

const GOOD = CHECKS.map(([, , want]) => want);

test("the intercept functions sit at 24013-24014 with zt-bcc's FI_ flags", () => {
  assert.deepEqual([FN.InterceptTime, FN.SpawnIntercept], [24013, 24014]);
  assert.deepEqual(FI, { FIXEDSPEED: 1, SETANGLE: 2, TARGETZVEL: 4, SETTRACER: 8, FLATSOLVE: 16 });
});

test("the closed form takes the earliest meeting and none when the target outruns the shot", () => {
  assert.equal(solve([448, 0, 0], [0, 0, 0], 16), 28);
  assert.ok(Math.abs(solve([448, 0, 0], [0, 8, 0], 16) - 448 / Math.sqrt(192)) < 1e-12);
  assert.ok(Math.abs(solve([100, 0, 0], [-20, 0, 0], 10) - 100 / 30) < 1e-12);
  assert.equal(solve([100, 0, 0], [20, 0, 0], 10), null);
  assert.equal(solve([-100, 100, 0], [20, 0, 0], 10), null);
});

test("GetActorAngle's answer is the angle's top 16 bits, a full turn wrapping to 0", () => {
  assert.equal(acsAngle(1, 0), 0);
  assert.equal(acsAngle(0, 1), 16384);
  assert.equal(acsAngle(0, -1), 49152);
  assert.equal(acsAngle(1, Math.tan(Math.PI / 6)), 5461);
});

test("a log's numbers read after their tag, negative ones too", () => {
  assert.deepEqual(logged("x\nic 1 -2 3\n", "ic"), [1, -2, 3]);
  assert.equal(logged("ich 1", "ic"), null);
  assert.equal(logged(undefined, "ic"), null);
});

test("each answer is judged within a raw step, and the runner must lose exactly the led shot's damage", () => {
  const hit = [RUNNER_HEALTH - HIT_DAMAGE];
  assert.deepEqual(judgeAnswers(GOOD, hit), []);
  assert.deepEqual(judgeAnswers(GOOD.map((v, i) => (i === 4 ? v + 1 : v)), hit), []);
  assert.match(judgeAnswers(GOOD.map((v, i) => (i === 4 ? v + 2 : v)), hit).join(), /probe's x velocity gave/);
  assert.match(judgeAnswers(GOOD.slice(0, 3), hit).join(), /fua_SpawnIntercept aimed for gave undefined/);
  assert.match(judgeAnswers(GOOD, [RUNNER_HEALTH]).join(), /led shot missed/);
  assert.match(judgeAnswers(GOOD, [RUNNER_HEALTH - HIT_DAMAGE - 1000]).join(), /turned shot hit too/);
  assert.match(judgeAnswers(GOOD, null).join(), /script 3 logged nothing/);
  assert.deepEqual(judgeAnswers(null, hit), ["script 1 logged nothing"]);
});

const shot = (vx, vy = 2, vz = 0) => ({ c: "ZxIcNetShot", vx, vy, vz });
const turret = (angle) => ({ c: "ZxIcTurret", angle });

test("a copy is judged by its projectile's velocity and its turret's angle", () => {
  const server = [shot(10), turret(26.6)];
  assert.deepEqual(judgeCopy("c", [shot(10.005), turret(26.9)], server), []);
  assert.match(judgeCopy("c", [turret(26.6)], server).join(), /holds no projectile/);
  assert.match(judgeCopy("c", [shot(9), turret(26.6)], server).join(), /flies at \(9, 2, 0\)/);
  assert.match(judgeCopy("c", [shot(10), turret(90)], server).join(), /faces 90, not the server's 26.6/);
  assert.match(judgeCopy("c", [shot(10)], server).join(), /faces undefined/);
});

async function play({ log = "icn 2118885", server = null, copies = {}, health = {} } = {}) {
  const set = { server: { c: "server", role: "server" }, clients: [{ c: "shooter", role: "player" }, { c: "target", role: "player" }, { c: "watcher", role: "observer" }] };
  const sent = [];
  let waited = 0;
  const base = server ?? [shot(10), turret(26.6)];
  const rows = async (c) => {
    const left = waited > 70 ? { server: health.server ?? 90, target: health.target ?? 90 }[c] : 100;
    return [...(c === "server" ? base : copies[c] ?? base), { c: "DoomPlayer", player: 1, health: left ?? 100 }];
  };
  const deps = {
    exec: async (c, text) => sent.push(`${c}:${text}`),
    listen: () => ({ text: () => log, off: () => {} }),
    waitTics: async (c, n) => { waited += n; },
    rows,
  };
  return { r: await judgeNetplay(set, "MAP01 x", {}, deps), sent };
}

test("the net judge passes machines that agree and a hit for the shot's damage", async () => {
  const { r, sent } = await play();
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(sent, ["shooter:puke 1"]);
  assert.match(r.line, /aimed for 32.33 tics/);
});

test("the net judge fails no time, no projectile, an unturned turret, a copy that disagrees and a miss", async () => {
  assert.match((await play({ log: "" })).r.line, /gave undefined, not a time/);
  assert.match((await play({ server: [turret(26.6)] })).r.line, /the server: no projectile/);
  assert.match((await play({ server: [shot(10), turret(90)] })).r.line, /the turret still faces 90/);
  assert.match((await play({ copies: { watcher: [shot(10), turret(90)] } })).r.line, /observer's client's turret faces 90/);
  assert.match((await play({ health: { server: 100 } })).r.line, /the server: the second player has 100 health, not 90/);
  assert.match((await play({ health: { target: 100 } })).r.line, /its player has 100 health/);
});

test("both configs run their server on snapshots with an observer, and the script is NET", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers, c.lag]), [["lan", 2, 1, undefined], ["ping200", 2, 1, "200"]]);
  for (const c of CONFIGS) assert.deepEqual(c.serverCvars, SNAP_SERVER_CVARS);
  assert.ok(SCRIPTS.every((s) => s.flags === 1));
  assert.equal(SHOT_DAMAGE, 10);
});

test("both pk3s build", () => {
  assert.ok(buildInterceptPk3().length > 0 && buildNetInterceptPk3().length > 0);
});
