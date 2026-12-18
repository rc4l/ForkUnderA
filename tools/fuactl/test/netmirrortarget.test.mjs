// [Kaori-Chani] The mirror-target scenario: its hunter and scripts, its configs, and the judge of
// each machine's target reads against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { HUNTER, HUNTER_ED, HUNTER_TID, SERVER_READ, CLIENT_READ, LOG,
  ACSF_SET_ACTIVATOR_TO_TARGET, LEAD_TICS, READS, READ_GAP, JUDGE_TICS, HUNTER_SPOT, DECORATE,
  STRINGS, SCRIPTS, CONFIGS, buildTargetMap, buildTargetPk3, readsOf, serverFaults, clientFaults,
  readsText, isJudged } from "../scenarios/netmirrortarget.mjs";

// [Kaori-Chani] A machine's reads, none but those given.
const reads = (given) => ({ server: [], client: [], ...given });

test("the dormant hunter stands west of the starts, facing them", () => {
  const things = buildTargetMap().things;
  const hunters = things.filter((t) => t.type === HUNTER_ED);
  assert.deepEqual(hunters.map((h) => [h.x, h.y, h.angle, h.id, h.dormant]),
    [[...HUNTER_SPOT, 0, HUNTER_TID, true]]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > HUNTER_SPOT[0]);
  assert.ok(buildTargetPk3().toString("latin1").includes("decorate.txt"));
});

test("the hunter's See reads once on the server, then once a frame on a client, and holds", () => {
  assert.ok(DECORATE.includes(`Actor ${HUNTER} ${HUNTER_ED}`));
  assert.ok(DECORATE.includes("TROO A 2 A_Look\n    Loop"), "a looping Spawn survives the wake");
  assert.ok(!DECORATE.includes("A_Chase"), "it never chases, so its target stays");
  const lead = `TROO A ${LEAD_TICS} ACS_NamedExecute("${SERVER_READ}", 0)\n`;
  const read = `TROO A ${READ_GAP} A_ClientsideACSExecute("${CLIENT_READ}")\n`;
  assert.equal(DECORATE.split(lead).length - 1, 1);
  assert.equal(DECORATE.split(read).length - 1, READS);
  assert.ok(DECORATE.indexOf(read) > DECORATE.indexOf(lead));
  assert.ok(DECORATE.indexOf("TROO A -1") > DECORATE.lastIndexOf(read));
  assert.equal(JUDGE_TICS, 35 + 35 + 40 + 35);
});

test("script 1 wakes the hunter, and each read logs the target's player number", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type, s.flags ?? 0]),
    [[1, SCRIPT.CLOSED, 0], [SERVER_READ, SCRIPT.CLOSED, 0],
      [CLIENT_READ, SCRIPT.CLOSED, SCRIPTF.CLIENTSIDE]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, HUNTER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, [LOG[SERVER_READ], LOG[CLIENT_READ]]);
  assert.equal(ACSF_SET_ACTIVATOR_TO_TARGET, 13);
  assert.deepEqual(SCRIPTS[2].code, [PCD.PUSHNUMBER, 0, PCD.CALLFUNC, 1,
    ACSF_SET_ACTIVATOR_TO_TARGET, PCD.DROP, PCD.BEGINPRINT, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
    PCD.PLAYERNUMBER, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE]);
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
  const text = `${LOG[SERVER_READ]}0\nnoise\n${LOG[CLIENT_READ]}-1\n${LOG[CLIENT_READ]}2\n`;
  assert.deepEqual(readsOf(text), { server: [0], client: [-1, 2] });
  assert.deepEqual(readsOf(undefined), { server: [], client: [] });
  assert.equal(readsText([0, -1]), "0/-1");
  assert.equal(readsText([]), "none");
});

test("the server passes reading its player once, and faults each thing it shouldn't do", () => {
  assert.deepEqual(serverFaults(reads({ server: [0] }), true), []);
  assert.equal(serverFaults(reads({ server: [0] }), false).length, 1, "no hunter listed");
  assert.match(serverFaults(reads({}), true)[0], /0 times, not once/);
  assert.match(serverFaults(reads({ server: [0, 0] }), true)[0], /2 times, not once/);
  assert.match(serverFaults(reads({ server: [-1] }), true)[0], /woke on nothing/);
  assert.match(serverFaults(reads({ server: [0], client: [0] }), true)[0], /only a client runs/);
});

test("a client passes reading the server's player once a frame, and legacy is only counted", () => {
  const all = (n) => Array(READS).fill(n);
  assert.deepEqual(clientFaults(reads({ client: all(0) }), 0, true), []);
  const none = clientFaults(reads({ client: all(-1) }), 0, true);
  assert.equal(none.length, 1);
  assert.match(none[0], /as -1\/-1\/-1\/-1, not player 0/);
  assert.deepEqual(clientFaults(reads({ client: all(-1) }), 0, false), [], "legacy is recorded");
  assert.match(clientFaults(reads({ client: [0] }), 0, false)[0], /1 times, not once for each/);
  assert.match(clientFaults(reads({ server: [0], client: all(0) }), 0, true)[0],
    /ran the server's/);
});
