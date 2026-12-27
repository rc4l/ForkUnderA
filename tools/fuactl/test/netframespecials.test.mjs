// [Doruk-Aksoy] The frame specials scenario: where each lane's script call sits, and the judge of each client's marks, casings, scripts and draws.
import test from "node:test";
import assert from "node:assert/strict";
import { LANES, MARK, PRESSES, SHOTS, ROUNDS, STEP, LANE_X, ROOM, ROLL, BRANCH, DONE, LOG, DECORATE, STRINGS, CONFIGS, DRAWN, roll, branchArg, branchesOf, decorateOf, logged, stepsOf,
  countOf, serverFaults, clientFaults, jumpFaults, buildFrameSpecialsPk3 } from "../scenarios/netframespecials.mjs";

const lane = (name) => LANES.find((l) => l.name === name);
const branches = [2, 5];
const marks = (name, steps) => steps.map((n) => ({ c: MARK, x: LANE_X + STEP * n, y: lane(name).y }));
const many = (c, n) => Array.from({ length: n }, () => ({ c, x: 0, y: 0 }));
const good = () => [...LANES.flatMap((l) => marks(l.name, l.want ?? branches)), ...PRESSES.flatMap((p) => many(p.casing, SHOTS))];
const shots = () => PRESSES.flatMap((p) => many(p.shot, SHOTS));
const serverLog = [...LANES.flatMap((l) => [`${LOG[ROLL]}${l.id}`, `${LOG[DONE]}${l.id}`]), ...DRAWN.flatMap((l) => branches.map((b) => `${LOG[BRANCH]}${branchArg(l.id, b - 1)}`))].join("\n");

test("only the refused lanes' spawners call the script themselves", () => {
  for (const l of LANES.filter((x) => !x.parent)) {
    const own = decorateOf(l).split("\n").filter((s) => s.includes(MARK) && s.includes(roll(l.id)));
    assert.equal(own.length, l.want?.length === 0 || ["afterblock", "afterboth"].includes(l.name) ? ROUNDS : 0, l.name);
    assert.ok(decorateOf(l).includes(roll(l.id)), l.name);
  }
  assert.equal(decorateOf(lane("child")), "actor NfsChild : NfsMissile\n{\n}\n");
  assert.ok(decorateOf(lane("label")).includes(`A_Jump(256, 1, ${roll(7)})`));
  assert.ok(DECORATE.includes(`AltFire:\n    PISG A 6 A_SetScale(${roll(20)})`));
  assert.ok(LANES.every((l) => l.y < ROOM[1] - 32) && new Set(LANES.map((l) => l.id)).size === LANES.length - 1);
  assert.equal(STRINGS.length, 3 + LANES.length);
  assert.ok(buildFrameSpecialsPk3().toString("latin1").includes("decorate.txt"));
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap_nolegacy]), [["snap3", 3]]);
});

test("a machine's lines and marks are read by script and lane", () => {
  for (const l of DRAWN) assert.deepEqual(branchesOf(serverLog, l), branches, l.name);
  assert.deepEqual(logged(undefined, ROLL), []);
  assert.deepEqual(stepsOf(marks("block", [3, 1]), lane("block")), [1, 3]);
  assert.deepEqual(stepsOf(undefined, lane("block")), []);
  assert.equal(countOf(undefined, MARK), 0);
});

test("the server passes with every lane run, and each thing missing is a fault", () => {
  assert.deepEqual(serverFaults(serverLog, shots()), []);
  assert.equal(serverFaults("", []).length, 2 * LANES.length + DRAWN.length + PRESSES.length);
  assert.deepEqual(serverFaults(serverLog, [...shots(), ...many(MARK, 1)]), [`it made 1 ${MARK}, which only a client makes`]);
});

test("a client passes with each frame's marks, and a lost, extra or script-run one is a fault", () => {
  assert.deepEqual(clientFaults("", good(), serverLog), []);
  const lost = good().filter((r) => r.y !== lane("missile").y);
  assert.deepEqual(clientFaults("", lost, serverLog), [`its missile lane's marks stand at none, not ${lane("missile").want.join("/")}`]);
  assert.deepEqual(clientFaults("", [...good(), ...marks("gated", [1])], serverLog), ["its gated lane's marks stand at 1, not none"]);
  assert.deepEqual(clientFaults(`${LOG[ROLL]}2`, good().filter((r) => r.c !== "NfsClip"), serverLog),
    [`it ran the server's ${ROLL} for 2`, `it holds 0 NfsClip of ${SHOTS} reload entries`]);
});

test("a client's draws are the drawing lanes' alone and pick as the server's", () => {
  const draw = (id, tic, call, pick) => ({ id, tic, call, pick });
  const mirror = DRAWN.flatMap((_, k) => [draw(4 + k, 10, 1, 0), draw(4 + k, 16, 1, -1)]);
  const server = [...mirror, draw(5, 10, 0, 1), draw(40, 10, 0, 0)];
  assert.deepEqual(jumpFaults(mirror, server), []);
  // [Doruk-Aksoy] One call too low, as a refused frame left uncounted.
  assert.equal(jumpFaults(mirror.map((d) => (d.id === 5 ? { ...d, call: 0 } : d)), server).length, 2);
  assert.equal(jumpFaults([], server).length, 1);
  assert.equal(jumpFaults([...mirror, draw(40, 10, 0, 0)], server).length, 1);
});
