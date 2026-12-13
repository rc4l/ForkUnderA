// [Kaori-Chani] The mirror user-variable scenario: its stepper and scripts, its configs, and the
// judge of each machine's logged values against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { STEPPER, STEPPER_ED, STEPPER_TID, SERVER_READ, CLIENT_READ, LOG, LEAD_TICS, STEPS, STEP,
  STEP_GAP, JUDGE_TICS, STEPPED, STEPPER_SPOT, DECORATE, STRINGS, SCRIPTS, CONFIGS,
  buildUserVarMap, buildUserVarPk3, readsOf, readsText, serverFaults, clientFaults,
  isJudged } from "../scenarios/netmirroruservar.mjs";

// [Kaori-Chani] A machine's reads, none but those given.
const reads = (given) => ({ server: [], client: [], ...given });

test("the dormant stepper stands west of the starts, facing them", () => {
  const things = buildUserVarMap().things;
  const steppers = things.filter((t) => t.type === STEPPER_ED);
  assert.deepEqual(steppers.map((s) => [s.x, s.y, s.angle, s.id, s.dormant]),
    [[...STEPPER_SPOT, 0, STEPPER_TID, true]]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > STEPPER_SPOT[0]);
  assert.ok(buildUserVarPk3().toString("latin1").includes("decorate.txt"));
});

test("each step sets the variable, logs it on the server, then on a client, and it holds", () => {
  assert.ok(DECORATE.includes(`Actor ${STEPPER} ${STEPPER_ED}`));
  assert.ok(DECORATE.includes("  var int user_n;\n"));
  assert.ok(DECORATE.includes("TROO A 2 A_Look\n    Loop"), "a looping Spawn survives the wake");
  assert.ok(!DECORATE.includes("A_Chase"), "it never chases");
  const step = `    TROO A 0 A_SetUserVar("user_n", user_n + ${STEP})\n`
    + `    TROO A 0 ACS_NamedExecute("${SERVER_READ}", 0, user_n)\n`
    + `    TROO A ${STEP_GAP} A_ClientsideACSExecute("${CLIENT_READ}", user_n)\n`;
  assert.equal(DECORATE.split(step).length - 1, STEPS);
  assert.ok(DECORATE.indexOf(step) > DECORATE.indexOf(`TROO A ${LEAD_TICS}\n`));
  assert.ok(DECORATE.indexOf("TROO A -1") > DECORATE.lastIndexOf(step));
  assert.equal(JUDGE_TICS, 35 + 35 + 40 + 35);
  assert.deepEqual(STEPPED, [3, 6, 9, 12]);
});

test("script 1 wakes the stepper, and each read logs its first argument", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type, s.flags ?? 0, s.args ?? 0]),
    [[1, SCRIPT.CLOSED, 0, 0], [SERVER_READ, SCRIPT.CLOSED, 0, 1],
      [CLIENT_READ, SCRIPT.CLOSED, SCRIPTF.CLIENTSIDE, 1]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, STEPPER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, [LOG[SERVER_READ], LOG[CLIENT_READ]]);
  assert.deepEqual(SCRIPTS[2].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
    PCD.PUSHSCRIPTVAR, 0, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE]);
});

test("the configs are legacy, recorded, then level 3, judged", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  assert.deepEqual(CONFIGS.map(isJudged), [false, true]);
  assert.equal(isJudged(undefined), false);
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: "3" } }), true, "--matrix's string");
  assert.equal(isJudged({ serverCvars: { fua_snap: 0, fua_snap_nolegacy: "3" } }), false,
    "--matrix's level over the legacy config");
});

test("a console's reads come back by script, in order, none and negatives included", () => {
  const text = `${LOG[SERVER_READ]}3\nnoise\n${LOG[CLIENT_READ]}-1\n${LOG[CLIENT_READ]}0\n`;
  assert.deepEqual(readsOf(text), { server: [3], client: [-1, 0] });
  assert.deepEqual(readsOf(undefined), { server: [], client: [] });
  assert.equal(readsText([3, 6]), "3/6");
  assert.equal(readsText([]), "none");
});

test("the server passes logging each step, and faults each thing it shouldn't do", () => {
  assert.deepEqual(serverFaults(reads({ server: STEPPED }), true), []);
  assert.equal(serverFaults(reads({ server: STEPPED }), false).length, 1, "no stepper listed");
  assert.match(serverFaults(reads({}), true)[0], /logged none, not 3\/6\/9\/12/);
  assert.match(serverFaults(reads({ server: [3, 6] }), true)[0], /logged 3\/6, not/);
  assert.match(serverFaults(reads({ server: STEPPED, client: [3] }), true)[0],
    /only a client runs/);
});

test("a client passes logging the server's values, and legacy is only counted", () => {
  assert.deepEqual(clientFaults(reads({ client: STEPPED }), STEPPED, true), []);
  const plain = clientFaults(reads({ client: [0, 0, 0, 0] }), STEPPED, true);
  assert.equal(plain.length, 1);
  assert.match(plain[0], /as 0\/0\/0\/0, not 3\/6\/9\/12/);
  assert.deepEqual(clientFaults(reads({ client: [0, 0, 0, 0] }), STEPPED, false), [],
    "legacy is recorded");
  assert.match(clientFaults(reads({ client: [3] }), STEPPED, false)[0],
    /1 times, not once for each/);
  assert.match(clientFaults(reads({ server: [3], client: STEPPED }), STEPPED, true)[0],
    /ran the server's/);
});
