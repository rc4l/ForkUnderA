// [Kaori-Chani] The mirror user-variable scenario: its lanes' monsters and scripts, its configs,
// and the judge of each machine's logged values against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { LANES, LOG, LEAD_TICS, STEPS, STEP, STEP_GAP, JUDGE_TICS, WIDE_WORDS, WIDE_AT,
  steppedOf, stepFrames, decorateOf, DECORATE, STRINGS, SCRIPTS, CONFIGS, buildUserVarMap,
  TIGHT_BYTES,
  buildUserVarPk3, readsOf, readsText, serverFaults, clientFaults,
  isJudged, writeLogLines, writesLineOf } from "../scenarios/netmirroruservar.mjs";

const [STEPLANE, WIDE] = LANES;
// [Kaori-Chani] A lane's reads on one machine, none but those given.
const reads = (given) => ({ server: [], client: [], ...given });

test("the lanes are the one-word stepper, then the wide one past 8 words", () => {
  assert.deepEqual(LANES.map((l) => [l.name, l.actor, l.ed, l.tid]),
    [["step", "ZxUvStepper", 20481, 27], ["wide", "ZxUvWide", 20482, 28]]);
  assert.equal(new Set(LANES.map((l) => l.line)).size, LANES.length, "a line of its own each");
  assert.ok(WIDE_WORDS > 8);
  assert.equal(WIDE_AT, WIDE_WORDS - 1);
  assert.deepEqual(steppedOf(STEPLANE), [3, 6, 9, 12]);
  assert.deepEqual(steppedOf(WIDE), [15, 18, 21, 24]);
});

test("each dormant monster stands west of the starts, facing them", () => {
  const things = buildUserVarMap().things;
  for (const l of LANES) {
    const found = things.filter((t) => t.type === l.ed);
    assert.deepEqual(found.map((s) => [s.x, s.y, s.angle, s.id, s.dormant]),
      [[...l.spot, 0, l.tid, true]]);
  }
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) for (const l of LANES) assert.ok(s.x > l.spot[0]);
  assert.ok(buildUserVarPk3().toString("latin1").includes("decorate.txt"));
});

test("each step sets the variable, logs it on the server, then on a client, and it holds", () => {
  for (const l of LANES) {
    const d = decorateOf(l);
    assert.ok(DECORATE.includes(d));
    assert.ok(d.includes(`Actor ${l.actor} ${l.ed}`));
    assert.ok(d.includes("TROO A 2 A_Look\n    Loop"), "a looping Spawn survives the wake");
    assert.ok(!d.includes("A_Chase"), "it never chases");
    const step = `    TROO A 0 ${l.set}\n`
      + `    TROO A 0 ACS_NamedExecute("${l.server}", 0, ${l.read})\n`
      + `    TROO A ${STEP_GAP} A_ClientsideACSExecute("${l.client}", ${l.read})\n`;
    assert.equal(stepFrames(l), step);
    assert.equal(d.split(step).length - 1, STEPS);
    assert.ok(d.indexOf(step) > d.indexOf(`TROO A ${LEAD_TICS}\n`));
    assert.ok(d.indexOf("TROO A -1") > d.lastIndexOf(step));
  }
  assert.ok(DECORATE.includes("  var int user_n;\n"));
  assert.ok(STEPLANE.set.includes(`user_n + ${STEP}`));
  assert.equal(JUDGE_TICS, 35 + 35 + 40 + 35);
});

test("the wide monster sets every word off its default, at zero tics, before the lead", () => {
  const d = decorateOf(WIDE);
  assert.ok(d.includes(`  var int user_w[${WIDE_WORDS}];\n`));
  assert.equal(WIDE.preset.length, WIDE_WORDS);
  for (let i = 0; i < WIDE_WORDS; ++i) {
    const at = d.indexOf(`    TROO A 0 A_SetUserArray("user_w", ${i}, ${i + 1})\n`);
    assert.ok(at > d.indexOf("See:") && at < d.indexOf(`TROO A ${LEAD_TICS}\n`), `word ${i}`);
  }
  assert.equal(WIDE.base, WIDE_AT + 1, "the stepped word starts where its preset left it");
  assert.equal(WIDE.read, `user_w[${WIDE_AT}]`);
});

test("script 1 wakes both monsters, and each read logs its first argument", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type, s.flags ?? 0, s.args ?? 0]),
    [[1, SCRIPT.CLOSED, 0, 0],
      ...LANES.flatMap((l) => [[l.server, SCRIPT.CLOSED, 0, 1],
        [l.client, SCRIPT.CLOSED, SCRIPTF.CLIENTSIDE, 1]])]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, STEPLANE.tid, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.PUSHNUMBER, WIDE.tid, PCD.LSPEC1, SPECIAL.Thing_Activate,
    PCD.TERMINATE]);
  assert.deepEqual(STRINGS, ["zxuservar server ", "zxuservar client ", "zxuserwide server ",
    "zxuserwide client "]);
  assert.deepEqual(STRINGS, LANES.flatMap((l) => [LOG[l.server], LOG[l.client]]));
  assert.deepEqual(SCRIPTS[4].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 3, PCD.PRINTSTRING,
    PCD.PUSHSCRIPTVAR, 0, PCD.PRINTNUMBER, PCD.ENDLOG, PCD.TERMINATE]);
});

test("the configs are legacy, recorded, then level 3, under loss and tight, judged", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3", "snap3loss", "snap3tight"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3, 3, 3]);
  assert.deepEqual(CONFIGS.map(isJudged), [false, true, true, true]);
  assert.deepEqual(CONFIGS.map((c) => c.loss ?? ""), ["", "", "20", ""]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_maxbytes),
    [undefined, undefined, undefined, TIGHT_BYTES]);
  assert.ok(TIGHT_BYTES < 700, "under the widest props set and its header");
  assert.ok(TIGHT_BYTES > 2 + 6 * WIDE_WORDS + 64, "over the wide lane's set");
  assert.equal(isJudged(undefined), false);
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: "3" } }), true, "--matrix's string");
  assert.equal(isJudged({ serverCvars: { fua_snap: 0, fua_snap_nolegacy: "3" } }), false,
    "--matrix's level over the legacy config");
});

test("a console's reads come back by lane and script, in order, negatives included", () => {
  const text = `${LOG.ZxUvServer}3\nnoise\n${LOG.ZxUvClient}-1\n${LOG.ZxUvWideClient}15\n`
    + `${LOG.ZxUvClient}0\n`;
  assert.deepEqual(readsOf(text), { step: { server: [3], client: [-1, 0] },
    wide: { server: [], client: [15] } });
  assert.deepEqual(readsOf(undefined), { step: { server: [], client: [] },
    wide: { server: [], client: [] } });
  assert.equal(readsText([3, 6]), "3/6");
  assert.equal(readsText([]), "none");
});

test("the server passes logging each step, and faults each thing it shouldn't do", () => {
  for (const l of LANES) {
    const stepped = steppedOf(l);
    assert.deepEqual(serverFaults(l, reads({ server: stepped }), true), []);
    assert.match(serverFaults(l, reads({ server: stepped }), false)[0],
      new RegExp(`lists no ${l.actor}`));
    assert.match(serverFaults(l, reads({}), true)[0],
      new RegExp(`${l.name} logged none, not ${stepped.join("/")}`));
    assert.match(serverFaults(l, reads({ server: stepped, client: [3] }), true)[0],
      /only a client runs/);
  }
});

test("a client passes logging the server's values, and legacy is only counted", () => {
  const stepped = steppedOf(WIDE);
  assert.deepEqual(clientFaults(WIDE, reads({ client: stepped }), stepped, true), []);
  const capped = clientFaults(WIDE, reads({ client: [0, 0, 0, 0] }), stepped, true);
  assert.equal(capped.length, 1);
  assert.match(capped[0], /wide's mirror variable as 0\/0\/0\/0, not 15\/18\/21\/24/);
  const behind = clientFaults(STEPLANE, reads({ client: [0, 3, 6, 9] }), [3, 6, 9, 12], true);
  assert.match(behind[0], /step's mirror variable as 0\/3\/6\/9, not 3\/6\/9\/12/);
  assert.deepEqual(clientFaults(WIDE, reads({ client: [0, 0, 0, 0] }), stepped, false), [],
    "legacy is recorded");
  assert.match(clientFaults(WIDE, reads({ client: [15] }), stepped, false)[0],
    /1 times, not once for each/);
  assert.match(clientFaults(STEPLANE, reads({ server: [3], client: [3, 6, 9, 12] }),
    [3, 6, 9, 12], true)[0], /ran the server's ZxUvServer/);
});

test("a log's writes line is its last, and its write-log lines are kept for FUA_JUMPLOG", () => {
  const first = "[snap] mirror user writes: 1 run, 0 left to the told words";
  const last = "[snap] mirror user writes: 4 run, 2 left to the told words";
  const text = `${first}\r\n[jumpdraw] mirror id 5 gametic 9 user write state 3\nnoise\n${last}\n`;
  assert.equal(writesLineOf(text), last);
  assert.equal(writesLineOf("noise"), "");
  assert.equal(writesLineOf(undefined), "");
  assert.deepEqual(writeLogLines(text), [first,
    "[jumpdraw] mirror id 5 gametic 9 user write state 3", last]);
});
