// [Doruk-Aksoy] The live-missiles scenario: its launcher and server script, and its judges of the server's missiles and each client's copies.
import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, FIRE_SCRIPT, MISSILES, BALL_TID, LAUNCHER_TID, BALL_SPEED, RF_XFLIP, buildMissilesMap, buildMissilesPk3, judgeServerMissile, judgeClientCopies, judgeNetplay } from "../scenarios/netmissiles.mjs";
import { PCD } from "../src/acs.mjs";

const [BALL, BOLT] = MISSILES;

test("the activated launcher spawns the ball and fires the bolt at the exact speed, and the script changes the ball later", () => {
  assert.ok(DECORATE.includes("actor ZxLauncher : SwitchableDecoration 20390"));
  assert.ok(DECORATE.includes(`A_SpawnItemEx("ZxSlowBall", 16, 0, 32, ${BALL_SPEED}, 0, 0, 0, SXF_NOCHECKPOSITION, 0, ${BALL_TID})`));
  assert.ok(DECORATE.includes('A_CustomMissile("ZxSlowBolt", 48, 0, 0, CMF_AIMDIRECTION)'));
  assert.ok(DECORATE.includes(`\tSpeed ${BALL_SPEED}`));
  assert.ok(FIRE_SCRIPT.includes(PCD.DELAYDIRECT));
  assert.equal(FIRE_SCRIPT.at(-1), PCD.TERMINATE);
  assert.ok(buildMissilesMap().things.some((t) => t.type === 20390 && t.id === LAUNCHER_TID));
  assert.ok(buildMissilesPk3().toString("latin1").includes("decorate.txt"));
});

const SERVER = { c: "ZxSlowBall", netid: 9, vx: 1.375, vy: 0, vz: 0, tr: 1792, rf: RF_XFLIP };
const SERVER_BOLT = { c: "ZxSlowBolt", netid: 10, vx: 1.375, vy: 0, vz: 0, tr: 0, rf: 0 };

test("judgeServerMissile holds the server's ball to the script's changes and the bolt to its speed alone", () => {
  assert.deepEqual(judgeServerMissile(SERVER, BALL), []);
  assert.deepEqual(judgeServerMissile(null, BALL), ["the server holds no ZxSlowBall"]);
  assert.equal(judgeServerMissile({ ...SERVER, vx: 1.5, tr: 0, rf: 0 }, BALL).length, 3);
  assert.deepEqual(judgeServerMissile(SERVER_BOLT, BOLT), []);
  assert.deepEqual(judgeServerMissile({ ...SERVER_BOLT, vx: 1.5 }, BOLT), ["its bolt flies at (1.5, 0, 0)"]);
});

test("judgeClientCopies names a rounded velocity, a missing translation and a missing flip on either copy", () => {
  assert.deepEqual(judgeClientCopies(SERVER, [{ ...SERVER }, { ...SERVER, mirror: 1 }], BALL), []);
  assert.deepEqual(judgeClientCopies(SERVER, [], BALL), ["holds no copy of the server's ball"]);
  const faults = judgeClientCopies(SERVER, [{ ...SERVER, vx: 1.5, tr: 0, rf: 0 }, { ...SERVER, mirror: 1, vx: 1.5 }], BALL);
  assert.equal(faults.length, 4);
  assert.match(faults[0], /^its ball flies at \(1\.5/);
  assert.match(faults[3], /^its mirror of the ball flies/);
  assert.match(judgeClientCopies({ ...SERVER, rf: 0 }, [{ ...SERVER }], BALL)[0], /is flipped as the server's is not/);
  assert.deepEqual(judgeClientCopies(SERVER_BOLT, [{ ...SERVER_BOLT, tr: 5 }], BOLT), []);
});

test("judgeNetplay fires the missiles, joins a late client and judges every client against the server's", async () => {
  const set = { server: { c: "s", role: "server" }, clients: [{ c: "p", role: "player", player: 0 }] };
  const joined = [], puked = [];
  const deps = { waitTics: async () => {}, exec: async (c, text) => puked.push(text),
    join: async (s, o) => { joined.push(o.role); s.clients.push({ c: "j", role: "latejoin", player: 1 }); },
    rows: async (c) => (c === "j" ? [{ ...SERVER, tr: 0 }, SERVER_BOLT] : [SERVER, SERVER_BOLT]) };
  const r = await judgeNetplay(set, "MAP01 legacy", deps);
  assert.deepEqual(puked, ["puke 1"]);
  assert.deepEqual(joined, ["latejoin"]);
  assert.equal(r.failed, 1);
  const none = await judgeNetplay({ ...set, clients: [] }, "MAP01 legacy", { ...deps, join: async () => {}, rows: async () => [] });
  assert.equal(none.failed, 1);
});
