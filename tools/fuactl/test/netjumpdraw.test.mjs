// [Kaori-Chani] The jump-draw scenario: its five lanes' jumpers, markers and scripts, its configs,
// and the judge of each client's markers and mirror draws against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { JUMPER_TID, LANES, laneSpot, START, DONE, LOG, branchScript, branchLog, ROUNDS,
  ROUND_TICS, LEAD_TICS, CHANCE, DECORATE, STRINGS, SCRIPTS, CONFIGS, buildJumpMap,
  buildJumpPk3, lineCount, markCount, branchesOf, mirrorRecords, serverFaults, clientFaults,
  recordFaults, isSnap3, jumpLines, drawsOf, drawKey, serverDrawFaults, drawFaults,
  marksSeen } from "../scenarios/netjumpdraw.mjs";

const actorText = (name) => {
  const from = DECORATE.indexOf(`\nActor ${name}`);
  const next = DECORATE.indexOf("\nActor ", from + 1);
  return DECORATE.slice(from, next < 0 ? undefined : next);
};

test("the lanes: a plain jump, a chance, a block's return, a quiet class, a condition", () => {
  assert.deepEqual(LANES.map((l) => [l.id, l.cls, l.ed, l.mark]),
    [["plain", "ZxJumper", 20481, "ZxJumpMark"],
      ["chance", "ZxJumpChance", 20482, "ZxJumpChanceMark"],
      ["block", "ZxJumpBlock", 20483, "ZxJumpBlockMark"], ["quiet", "ZxJumpQuiet", 20484, null],
      ["cond", "ZxJumpCond", 20485, "ZxJumpCondMark"]]);
  assert.deepEqual(LANES.map((l) => l.jump(3)), [`A_Jump(${CHANCE}, "B3")`,
    'A_Jump(random(64, 192), "B3")', `{ return A_Jump(${CHANCE}, "B3"); }`,
    `A_Jump(${CHANCE}, "B3")`,
    '{ if (random(0, 1)) { return A_Jump(256, "B3"); } return A_Jump(0, "B3"); }']);
});

test("the dormant jumpers stand in a column west of the starts, facing them", () => {
  const things = buildJumpMap().things;
  const jumpers = things.filter((t) => LANES.some((l) => l.ed === t.type));
  assert.deepEqual(jumpers.map((c) => [c.type, c.x, c.y, c.angle, c.id, c.dormant]),
    LANES.map((l, k) => [l.ed, ...laneSpot(k), 0, JUMPER_TID, true]));
  assert.deepEqual(laneSpot(0), [256, 320]);
  assert.deepEqual(laneSpot(3), [256, 704]);
  assert.deepEqual(laneSpot(4), [256, 832]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > laneSpot(0)[0]);
  assert.ok(buildJumpPk3().toString("latin1").includes("decorate.txt"));
});

test("each lane's round draws its jump to a branch of the same length", () => {
  for (const l of LANES) {
    const a = actorText(l.cls);
    assert.ok(a.includes(`Actor ${l.cls} ${l.ed}\n`), l.id);
    for (let i = 0; i < ROUNDS; ++i) {
      assert.ok(a.includes(`  R${i}:\n    TROO A 3 ${l.jump(i)}\n    TROO B 3\n`), `${l.id} R${i}`);
      const next = i + 1 < ROUNDS ? `R${i + 1}` : "Done";
      const spawn = l.mark ? ` A_SpawnItemEx("${l.mark}", 0, 0, 0, 0, 0, 0, 0, `
        + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)" : "";
      assert.ok(a.includes(`  B${i}:\n    TROO C 0 ACS_NamedExecute("${branchScript(l)}", 0)\n`
        + `    TROO C 1${spawn}\n    TROO D 5\n    Goto ${next}\n`), `${l.id} B${i}`);
    }
  }
  assert.equal(3 + 3, ROUND_TICS);
  assert.equal(0 + 1 + 5, ROUND_TICS);
});

test("the quiet lane spawns nothing, so its class is no spawner", () => {
  const quiet = actorText("ZxJumpQuiet");
  assert.ok(!quiet.includes("A_Spawn"));
  assert.ok(quiet.includes("    TROO C 1\n    TROO D 5\n"));
});

test("only the plain jumper logs the rounds' start and end", () => {
  for (const l of LANES) {
    const a = actorText(l.cls);
    const plain = l.id === "plain";
    assert.equal(a.includes(`See:\n    TROO A ${LEAD_TICS}\n    TROO A 0`
      + ` ACS_NamedExecute("${START}", 0)\n  R0:`), plain, l.id);
    assert.equal(a.includes(`  Done:\n    TROO A 0 ACS_NamedExecute("${DONE}", 0)\n`
      + "    TROO A -1\n"), plain, l.id);
    if (!plain) {
      assert.ok(a.includes(`See:\n    TROO A ${LEAD_TICS}\n    TROO A 0\n  R0:`), l.id);
      assert.ok(a.includes("  Done:\n    TROO A 0\n    TROO A -1\n"), l.id);
    }
  }
});

test("each marker is client-side and outlasts the read", () => {
  for (const l of LANES.filter((x) => x.mark)) {
    const mark = actorText(l.mark);
    for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
      assert.ok(mark.includes(line), `${l.mark} ${line}`);
  }
  assert.equal(DECORATE.split("\nActor ").length - 1, LANES.length + 4);
});

test("script 1 wakes the jumpers, and the named scripts log on the server alone", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type, s.flags ?? 0]),
    [[1, SCRIPT.CLOSED, 0], [START, SCRIPT.CLOSED, 0], [DONE, SCRIPT.CLOSED, 0],
      ...LANES.map((l) => [`ZxJumpBranch_${l.id}`, SCRIPT.CLOSED, 0])]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, JUMPER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, ["zxjump start", "zxjump done", "zxjump plain branch",
    "zxjump chance branch", "zxjump block branch", "zxjump quiet branch", "zxjump cond branch"]);
  assert.deepEqual(SCRIPTS[3].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 2, PCD.PRINTSTRING,
    PCD.ENDLOG, PCD.TERMINATE]);
  assert.deepEqual(SCRIPTS[6].code.slice(1, 3), [PCD.PUSHNUMBER, 5]);
});

test("lines, markers and each lane's branches are counted", () => {
  assert.equal(lineCount("zxjump plain branch\nx\nzxjump plain branch\n", branchLog(LANES[0])), 2);
  assert.equal(lineCount(undefined, LOG[START]), 0);
  const rows = [{ c: "ZxJumpMark" }, { c: "Other" }, { c: "ZxJumpMark" }, { c: "ZxJumpBlockMark" }];
  assert.equal(markCount(rows, "ZxJumpMark"), 2);
  assert.equal(markCount(undefined, "ZxJumpMark"), 0);
  assert.equal(marksSeen(rows), "2 plain/0 chance/1 block/0 cond");
  assert.deepEqual(branchesOf("zxjump quiet branch\nzxjump plain branch\nzxjump quiet branch\n"),
    { plain: 1, chance: 0, block: 0, quiet: 2, cond: 0 });
});

test("the mirror spawns lines' jump and resync records are summed", () => {
  const line = (j, r) => `[snap] mirror spawns: 9 actions, 3 spawned, 0 tics owed | records: ${j}`
    + ` jump, ${r} resync, 0 held, 0 seed`;
  assert.deepEqual(mirrorRecords(`${line(2, 1)}\nother\n${line(0, 4)}\n`),
    { lines: 2, jump: 2, resync: 5 });
  assert.deepEqual(mirrorRecords(""), { lines: 0, jump: 0, resync: 0 });
});

const ran = `${LOG[START]}\n${LANES.map(branchLog).join("\n")}\n${LOG[DONE]}\n`;

test("the server must run the rounds once, branch in each lane and make no marker", () => {
  assert.deepEqual(serverFaults(ran, []), []);
  assert.match(serverFaults(ran.replace(LOG[DONE], ""), [])[0], /1 starts and 0 ends/);
  assert.match(serverFaults(ran.replace(branchLog(LANES[3]), ""), [])[0],
    /its quiet lane's 24 rounds took no branch/);
  assert.match(serverFaults(ran, [{ c: "ZxJumpChanceMark" }])[0], /made 1 ZxJumpChanceMark/);
});

test("a client must make one marker for each branch of a marking lane", () => {
  const branches = { plain: 2, chance: 1, block: 1, quiet: 5, cond: 1 };
  const rows = [{ c: "ZxJumpMark" }, { c: "ZxJumpMark" }, { c: "ZxJumpChanceMark" },
    { c: "ZxJumpBlockMark" }, { c: "ZxJumpCondMark" }];
  assert.deepEqual(clientFaults(rows, branches), []);
  assert.deepEqual(clientFaults(rows.slice(1), branches),
    ["it made 1 ZxJumpMark for the server's 2 plain branches"]);
  assert.match(clientFaults(rows, { ...branches, block: 0 })[0],
    /made 1 ZxJumpBlockMark for the server's 0 block branches/);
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

const roundsOf = (ids) => ids.flatMap((id) =>
  Array.from({ length: ROUNDS }, (_, i) => ({ id, tic: 6 * i, call: 0, pick: 0 })));

test("the server must log one draw a round from each lane's jumper", () => {
  assert.deepEqual(serverDrawFaults(roundsOf([3, 4, 5, 6, 7])), []);
  assert.deepEqual(serverDrawFaults(roundsOf([3, 4, 5, 6])),
    ["it logged 96 synced draws for its 5 lanes' 24 rounds, not 120",
      "its draws came from 4 jumpers, not 5"]);
  assert.match(serverDrawFaults([])[0], /0 synced draws/);
  const doubled = [...roundsOf([3, 4, 5, 6]), ...roundsOf([3])];
  assert.deepEqual(serverDrawFaults(doubled), ["its draws came from 4 jumpers, not 5"]);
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

test("a mirror fails a jumper the server drew for and it never did", () => {
  const server = [{ id: 3, tic: 9, call: 0, pick: 2 }, { id: 5, tic: 9, call: 0, pick: 1 },
    { id: 7, tic: 9, call: 0, pick: 0 }];
  assert.deepEqual(drawFaults([server[0], server[1], server[2]], server), []);
  assert.deepEqual(drawFaults([server[1]], server),
    ["it never drew for 2 of the server's 3 jumpers, ids 3, 7"]);
  assert.deepEqual(drawFaults([], server), ["it never drew for 3 of the server's 3 jumpers, "
    + "ids 3, 5, 7"]);
});
