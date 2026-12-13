// [Kaori-Chani] The jump-draw scenario: its jumper, marker and scripts, its configs, and the judge
// of each client's markers and mirror records against the server's branches.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { JUMPER, JUMPER_ED, JUMPER_TID, MARK, START, BRANCH, DONE, LOG, ROUNDS, ROUND_TICS,
  LEAD_TICS, CHANCE, JUMPER_SPOT, DECORATE, STRINGS, SCRIPTS, CONFIGS, buildJumpMap,
  buildJumpPk3, lineCount, markCount, mirrorRecords, serverFaults, clientFaults,
  recordFaults, isSnap3, jumpLines, drawsOf, drawKey, serverDrawFaults,
  drawFaults } from "../scenarios/netjumpdraw.mjs";

test("the dormant jumper stands west of the starts, facing them", () => {
  const things = buildJumpMap().things;
  const jumpers = things.filter((t) => t.type === JUMPER_ED);
  assert.deepEqual(jumpers.map((c) => [c.x, c.y, c.angle, c.id, c.dormant]),
    [[...JUMPER_SPOT, 0, JUMPER_TID, true]]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > JUMPER_SPOT[0]);
  assert.ok(buildJumpPk3().toString("latin1").includes("decorate.txt"));
});

test("each round draws A_Jump to a branch of the same length that spawns a marker", () => {
  const jumper = DECORATE.slice(DECORATE.indexOf(`Actor ${JUMPER}`),
    DECORATE.indexOf(`Actor ${MARK}`));
  assert.ok(jumper.includes(`Actor ${JUMPER} ${JUMPER_ED}`));
  assert.ok(jumper.includes(`See:\n    TROO A ${LEAD_TICS}\n`
    + `    TROO A 0 ACS_NamedExecute("${START}", 0)\n  R0:`));
  for (let i = 0; i < ROUNDS; ++i) {
    assert.ok(jumper.includes(`  R${i}:\n    TROO A 3 A_Jump(${CHANCE}, "B${i}")\n`
      + "    TROO B 3\n"), `R${i}`);
    const next = i + 1 < ROUNDS ? `R${i + 1}` : "Done";
    assert.ok(jumper.includes(`  B${i}:\n    TROO C 0 ACS_NamedExecute("${BRANCH}", 0)\n`
      + `    TROO C 1 A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, `
      + `SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)\n    TROO D 5\n    Goto ${next}\n`), `B${i}`);
  }
  assert.equal(3 + 3, ROUND_TICS);
  assert.equal(0 + 1 + 5, ROUND_TICS);
  assert.ok(jumper.includes(`  Done:\n    TROO A 0 ACS_NamedExecute("${DONE}", 0)\n`
    + "    TROO A -1\n"));
  const mark = DECORATE.slice(DECORATE.indexOf(`Actor ${MARK}`));
  for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
    assert.ok(mark.includes(line), line);
});

test("script 1 wakes the jumper, and the named scripts log on the server alone", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type, s.flags ?? 0]),
    [[1, SCRIPT.CLOSED, 0], [START, SCRIPT.CLOSED, 0], [BRANCH, SCRIPT.CLOSED, 0],
      [DONE, SCRIPT.CLOSED, 0]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, JUMPER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, [LOG[START], LOG[BRANCH], LOG[DONE]]);
  assert.deepEqual(SCRIPTS[2].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
    PCD.ENDLOG, PCD.TERMINATE]);
});

test("lines and markers are counted", () => {
  assert.equal(lineCount("zxjump branch\nx\nzxjump branch\n", LOG[BRANCH]), 2);
  assert.equal(lineCount(undefined, LOG[BRANCH]), 0);
  assert.equal(markCount([{ c: MARK }, { c: "Other" }, { c: MARK }]), 2);
  assert.equal(markCount(undefined), 0);
});

test("the mirror spawns lines' jump and resync records are summed", () => {
  const line = (j, r) => `[snap] mirror spawns: 9 actions, 3 spawned, 0 tics owed | records: ${j}`
    + ` jump, ${r} resync, 0 held, 0 seed`;
  assert.deepEqual(mirrorRecords(`${line(2, 1)}\nother\n${line(0, 4)}\n`),
    { lines: 2, jump: 2, resync: 5 });
  assert.deepEqual(mirrorRecords(""), { lines: 0, jump: 0, resync: 0 });
});

test("the server must run the rounds once, branch at least once and make no marker", () => {
  const ran = `${LOG[START]}\n${LOG[BRANCH]}\n${LOG[BRANCH]}\n${LOG[DONE]}\n`;
  assert.deepEqual(serverFaults(ran, 0), []);
  assert.match(serverFaults(`${LOG[START]}\n${LOG[BRANCH]}\n`, 0)[0], /1 starts and 0 ends/);
  assert.match(serverFaults(`${LOG[START]}\n${LOG[DONE]}\n`, 0)[0], /took no branch/);
  assert.match(serverFaults(ran, 2)[0], /made 2 ZxJumpMark/);
});

test("a client must make one marker for each branch", () => {
  assert.deepEqual(clientFaults(3, 3), []);
  assert.match(clientFaults(2, 3)[0], /made 2 ZxJumpMark for the server's 3 branches/);
  assert.match(clientFaults(4, 3)[0], /made 4/);
});

test("a level-3 client fails on no line, a jump record arriving first being none", () => {
  assert.deepEqual(recordFaults({ lines: 1, jump: 0, resync: 3 }), []);
  assert.deepEqual(recordFaults({ lines: 1, jump: 2, resync: 1 }), []);
  assert.match(recordFaults({ lines: 0, jump: 0, resync: 0 })[0], /no \[snap\] mirror spawns/);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  assert.deepEqual(CONFIGS.map(isSnap3), [false, true]);
});

test("level 3 is read as a number, as --matrix gives the level as a string", () => {
  assert.equal(isSnap3({ serverCvars: { fua_snap_nolegacy: "3" } }), true);
  assert.equal(isSnap3({ serverCvars: { fua_snap_nolegacy: "2" } }), false);
  assert.equal(isSnap3(undefined), false);
  assert.equal(isSnap3({ serverCvars: { fua_snap: 0, fua_snap_nolegacy: "3" } }), false,
    "--matrix's level over the legacy config");
});

test("a draw log keeps its [jumpdraw] lines alone, in order", () => {
  const text = "a\r\n[jumpdraw] server id 3 tic 9 call 0 pick 2 gametic 9\nb\n"
    + "[jumpdraw] mirror id 3 gametic 12 record clock 7\n";
  assert.deepEqual(jumpLines(text), ["[jumpdraw] server id 3 tic 9 call 0 pick 2 gametic 9",
    "[jumpdraw] mirror id 3 gametic 12 record clock 7"]);
  assert.deepEqual(jumpLines(undefined), []);
});

test("a log's synced draws come back by side, the clock lines left out", () => {
  const text = "[jumpdraw] server id 3 tic 9 call 0 pick 2 gametic 9\n"
    + "[jumpdraw] mirror id 3 tic 9 call 1 pick 0 gametic 12\n"
    + "[jumpdraw] mirror id 3 gametic 12 record clock 7\n";
  assert.deepEqual(drawsOf(text, "server"), [{ id: 3, tic: 9, call: 0, pick: 2 }]);
  assert.deepEqual(drawsOf(text, "mirror"), [{ id: 3, tic: 9, call: 1, pick: 0 }]);
  assert.deepEqual(drawsOf(undefined, "server"), []);
  assert.equal(drawKey({ id: 3, tic: 9, call: 1 }), "3/9/1");
});

test("the server must log one draw a round", () => {
  const draws = Array.from({ length: ROUNDS }, (_, i) => ({ id: 3, tic: i, call: 0, pick: 0 }));
  assert.deepEqual(serverDrawFaults(draws), []);
  assert.match(serverDrawFaults([])[0], /0 synced draws for its 24 rounds/);
});

test("a mirror's draw fails picking unlike the server's or where the server drew nothing", () => {
  const server = [{ id: 3, tic: 9, call: 0, pick: 2 }, { id: 3, tic: 15, call: 0, pick: 0 }];
  assert.deepEqual(drawFaults([{ id: 3, tic: 9, call: 0, pick: 2 }], server), [],
    "a tic the mirror never drew is no fault");
  assert.match(drawFaults([{ id: 3, tic: 15, call: 0, pick: 2 }], server)[0],
    /1 of its 1 draws picked unlike the server's, first 3\/15\/0/);
  assert.match(drawFaults([{ id: 3, tic: 10, call: 0, pick: 0 }], server)[0],
    /1 of its draws fell on a tic the server drew nothing, first 3\/10\/0/);
  assert.match(drawFaults([{ id: 3, tic: 9, call: 1, pick: 2 }], server)[0], /first 3\/9\/1/);
});
