// [Doruk-Aksoy] The frame specials scenario: where each lane's script call sits, and the judge of each client's marks, casings, scripts and draws.
import test from "node:test";
import assert from "node:assert/strict";
import { LANES, MARK, PRESSES, SHOTS, ROUNDS, STEP, LANE_X, ROLL, BRANCH, DONE, LOG, DECORATE, STRINGS, CONFIGS, roll, decorateOf, logged, stepsOf,
  countOf, serverFaults, clientFaults, jumpFaults, buildFrameSpecialsPk3 } from "../scenarios/netframespecials.mjs";

const lane = (name) => LANES.find((l) => l.name === name);
const branches = [2, 5];
const marks = (name, steps) => steps.map((n) => ({ c: MARK, x: LANE_X + STEP * n, y: lane(name).y }));
const many = (c, n) => Array.from({ length: n }, () => ({ c, x: 0, y: 0 }));
const good = () => [...LANES.flatMap((l) => marks(l.name, l.want ?? branches)), ...PRESSES.flatMap((p) => many(p.casing, SHOTS))];
const shots = () => PRESSES.flatMap((p) => many(p.shot, SHOTS));
const serverLog = [...LANES.flatMap((l) => [`${LOG[ROLL]}${l.id}`, `${LOG[DONE]}${l.id}`]), ...branches.map((b) => `${LOG[BRANCH]}${b}`)].join("\n");

test("only the refused lanes' spawners call the script themselves", () => {
  for (const l of LANES.filter((x) => !x.parent)) {
    const own = decorateOf(l).split("\n").filter((s) => s.includes(MARK) && s.includes(roll(l.id)));
    assert.equal(own.length, l.want?.length === 0 ? ROUNDS : 0, l.name);
    assert.ok(decorateOf(l).includes(roll(l.id)), l.name);
  }
  assert.equal(decorateOf(lane("child")), "actor NfsChild : NfsMissile\n{\n}\n");
  assert.ok(decorateOf(lane("label")).includes(`A_Jump(256, 1, ${roll(7)})`));
  assert.ok(DECORATE.includes(`AltFire:\n    PISG A 6 A_SetScale(${roll(10)})`));
  assert.equal(STRINGS.length, 3 + LANES.length);
  assert.ok(buildFrameSpecialsPk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap_nolegacy]), [["snap3", 3]]);
});

test("a machine's lines and marks are read by script and lane", () => {
  assert.deepEqual(logged(serverLog, BRANCH), branches);
  assert.deepEqual(logged(undefined, ROLL), []);
  assert.deepEqual(stepsOf(marks("block", [3, 1]), lane("block")), [1, 3]);
  assert.deepEqual(stepsOf(undefined, lane("block")), []);
  assert.equal(countOf(undefined, MARK), 0);
});

test("the server passes with every lane run, and each thing missing is a fault", () => {
  assert.deepEqual(serverFaults(serverLog, shots()), []);
  assert.equal(serverFaults("", []).length, 2 * LANES.length + 1 + PRESSES.length);
  assert.deepEqual(serverFaults(serverLog, [...shots(), ...many(MARK, 1)]), [`it made 1 ${MARK}, which only a client makes`]);
});

test("a client passes with each frame's marks, and a lost, extra or script-run one is a fault", () => {
  assert.deepEqual(clientFaults("", good(), branches), []);
  const lost = good().filter((r) => r.y !== lane("missile").y);
  assert.deepEqual(clientFaults("", lost, branches), ["its missile lane's marks stand at none, not 1/2/3/4/5/6/7/8"]);
  assert.deepEqual(clientFaults("", [...good(), ...marks("gated", [1])], branches), ["its gated lane's marks stand at 1, not none"]);
  assert.deepEqual(clientFaults(`${LOG[ROLL]}2`, good().filter((r) => r.c !== "NfsClip"), branches),
    [`it ran the server's ${ROLL} for 2`, `it holds 0 NfsClip of ${SHOTS} reload entries`]);
});

test("a client's draws are the jump lane's alone and pick as the server's", () => {
  const draw = (id, tic, pick) => ({ id, tic, call: 0, pick });
  const server = [draw(4, 10, 0), draw(4, 16, -1), draw(5, 10, 0)];
  assert.deepEqual(jumpFaults([draw(4, 10, 0), draw(4, 16, -1)], server), []);
  assert.equal(jumpFaults([draw(4, 10, 1)], server).length, 1);
  assert.equal(jumpFaults([], server).length, 1);
  assert.equal(jumpFaults([draw(4, 10, 0), draw(5, 10, 0)], server).length, 1);
});
