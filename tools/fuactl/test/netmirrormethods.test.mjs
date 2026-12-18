// [Kaori-Chani] The method scenario: its lanes and rounds, its scripts and configs, and the judge
// of each client's markers, tokens and branches against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { LANES, TOKEN, CALL_TOKEN, TOKENS, KEY, WRONG, TICK_OFF, METH_TID, ROUNDS, LEAD_TICS,
  startScript, doneScript, HAS_SCRIPT, TICK_SCRIPT, startLog, doneLog, HAS_LOG, TICK_LOG,
  TICK_TEST, ROUND_TICS, LANE_X, STEP, ROUND, DECORATE, STRINGS, SCRIPTS, CONFIGS,
  buildMethodsMap, buildMethodsPk3, lineCount, roundOf, tally, offRounds, serverFaults,
  clientFaults, clientCounts, laneIds } from "../scenarios/netmirrormethods.mjs";

const [give, find, call, tick] = LANES;

test("the four dormant lanes stand west of the starts on one tid", () => {
  const things = buildMethodsMap().things;
  const lanes = things.filter((t) => LANES.some((l) => l.ed === t.type));
  assert.deepEqual(lanes.map((c) => [c.x, c.y, c.id, c.dormant]),
    LANES.map((l) => [LANE_X, l.y, METH_TID, true]));
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > LANE_X + STEP * ROUNDS);
  const ys = LANES.map((l) => l.y).sort((a, b) => a - b);
  assert.ok(ys.every((y, k) => k === 0 || y - ys[k - 1] > STEP * ROUNDS / 2));
  assert.ok(buildMethodsPk3().toString("latin1").includes("decorate.txt"));
});

test("the give and call lanes' spawning blocks give a token, by method and by code pointer", () => {
  assert.equal(ROUND.give(3), "  R3:\n    TROO A 6\n    TROO B 4 { A_SpawnItemEx("
    + `"${give.mark}", ${3 * STEP}, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE); `
    + `GiveInventory("${TOKEN}", 1); }\n    TROO C 8\n`);
  assert.equal(ROUND.call(3), "  R3:\n    TROO A 6\n    TROO B 4 { A_SpawnItemEx("
    + `"${call.mark}", ${3 * STEP}, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE); `
    + `A_GiveInventory("${CALL_TOKEN}", 1); }\n    TROO C 8\n`);
  assert.deepEqual(LANES.map((l) => l.token), [TOKEN, undefined, CALL_TOKEN, undefined]);
  assert.deepEqual(TOKENS, [TOKEN, CALL_TOKEN]);
  assert.equal(ROUND_TICS, 6 + 4 + 8);
});

test("the find and tick lanes' blocks jump behind their tests, the H branch logging", () => {
  for (const [lane, test, script, off] of [[find, `FindInventory("${KEY}")`, HAS_SCRIPT, WRONG],
    [tick, TICK_TEST, TICK_SCRIPT, TICK_OFF]]) {
    const r = ROUND[lane.name](0);
    assert.ok(r.startsWith(`  R0:\n    TROO A 6\n    TROO A 0 { if (${test}) `
      + '{ return A_Jump(256, "H0"); } return A_Jump(256, "N0"); }\n    TROO A 12\n    Goto R1\n'),
    lane.name);
    assert.ok(r.includes(`  H0:\n    TROO B 0 ACS_NamedExecute("${script}", 0)\n`
      + `    TROO B 4 A_SpawnItemEx("${lane.mark}", 0, `), lane.name);
    assert.ok(r.includes(`  N0:\n    TROO D 4 A_SpawnItemEx("${off}", 0, `), lane.name);
    assert.equal(r.split("Goto R1").length - 1, 3, lane.name);
    assert.ok(ROUND[lane.name](ROUNDS - 1).includes("Goto Done"), lane.name);
    assert.ok(!ROUND[lane.name](ROUNDS - 1).includes(`Goto R${ROUNDS}`), lane.name);
  }
  assert.equal(TICK_TEST, "gametic % 7 < 3");
  assert.deepEqual([find.off, tick.off], [undefined, TICK_OFF]);
});

test("each lane wakes, waits out the lead-in and runs its rounds once", () => {
  for (const lane of LANES) {
    const body = DECORATE.slice(DECORATE.indexOf(`Actor ${lane.actor} ${lane.ed}`));
    const key = lane === find ? `    TROO A 0 A_GiveInventory("${KEY}", 1)\n` : "";
    assert.ok(body.includes(`See:\n${key}    TROO A ${LEAD_TICS}\n`
      + `    TROO A 0 ACS_NamedExecute("${startScript(lane)}", 0)\n  R0:`), lane.name);
    assert.ok(body.includes(`  Done:\n    TROO A 0 ACS_NamedExecute("${doneScript(lane)}", 0)\n`
      + "    TROO A -1\n"), lane.name);
  }
  for (const name of [give.mark, find.mark, call.mark, tick.mark, WRONG, TICK_OFF])
    assert.equal(DECORATE.split(`A_SpawnItemEx("${name}"`).length - 1, ROUNDS, name);
});

test("the tokens and key are inventory, the markers client-side", () => {
  for (const name of [TOKEN, CALL_TOKEN, KEY])
    assert.ok(DECORATE.includes(`Actor ${name} : Inventory\n{\n  Inventory.MaxAmount ${ROUNDS}\n`),
      name);
  for (const name of [give.mark, find.mark, call.mark, tick.mark, WRONG, TICK_OFF]) {
    const body = DECORATE.slice(DECORATE.indexOf(`Actor ${name}\n`));
    for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
      assert.ok(body.includes(line), `${name} ${line}`);
  }
});

test("each lane starts and ends its own scripts, which log on the server alone", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type]),
    [[1, SCRIPT.CLOSED], ["ZxMethStart_give", SCRIPT.CLOSED], ["ZxMethDone_give", SCRIPT.CLOSED],
      ["ZxMethStart_find", SCRIPT.CLOSED], ["ZxMethDone_find", SCRIPT.CLOSED],
      ["ZxMethStart_call", SCRIPT.CLOSED], ["ZxMethDone_call", SCRIPT.CLOSED],
      ["ZxMethStart_tick", SCRIPT.CLOSED], ["ZxMethDone_tick", SCRIPT.CLOSED],
      [HAS_SCRIPT, SCRIPT.CLOSED], [TICK_SCRIPT, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, METH_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, ["zxmeth give start", "zxmeth give done", "zxmeth find start",
    "zxmeth find done", "zxmeth call start", "zxmeth call done", "zxmeth tick start",
    "zxmeth tick done", HAS_LOG, TICK_LOG]);
  SCRIPTS.slice(1).forEach((s, k) => assert.deepEqual(s.code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, k,
    PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE]));
});

const at = (lane, i, c = lane.mark, d = 0) => ({ c, x: LANE_X + STEP * i + d, y: lane.y });
const full = (lane, skip = []) => Array.from({ length: ROUNDS }, (_, i) => i)
  .filter((i) => !skip.includes(i)).map((i) => at(lane, i));
// [Kaori-Chani] The tick lane's markers, its tic's branch in the rounds named and its off
// marker in the rest.
const ticks = (on) => Array.from({ length: ROUNDS }, (_, i) => at(tick, i,
  on.includes(i) ? tick.mark : TICK_OFF));
const ON = [0, 2, 5, 7, 9, 12, 14, 16, 19];

test("a marker's round comes from its distance to its lane's monster", () => {
  assert.equal(roundOf(at(give, 0), give), 0);
  assert.equal(roundOf(at(find, 7, find.mark, 1), find), 7);
  assert.equal(roundOf({ x: LANE_X, y: find.y - STEP * 5 }, find), 5, "any direction");
  assert.equal(roundOf(at(give, 3, give.mark, STEP / 2), give), -1, "between rounds");
  assert.equal(roundOf(at(give, ROUNDS), give), -1, "past the last");
});

test("a machine's rows are tallied by lane, branch and token", () => {
  const t = tally([at(give, 0), at(call, 1), at(find, 4), at(find, 4),
    at(find, 5, find.mark, STEP / 2), at(find, 2, WRONG), at(tick, 3), at(tick, 4, TICK_OFF),
    at(tick, 4), { c: TOKEN, netid: 0 }, { c: TOKEN, netid: 51 },
    { c: TOKEN, netid: 0, mirror: 1 }, { c: CALL_TOKEN, netid: 0 }, { c: KEY, netid: 52 },
    { c: "DoomImp" }]);
  assert.equal(t.rounds.give.rounds[0], 1);
  assert.equal(t.rounds.call.rounds[1], 1);
  assert.equal(t.rounds.find.rounds[4], 2);
  assert.equal(t.rounds.find.stray, 1);
  const tk = t.rounds.tick;
  assert.deepEqual([tk.rounds[3], tk.rounds[4], tk.off], [1, 2, 1]);
  assert.deepEqual([t.wrong, t.keys, t.rounds.find.off], [1, 1, 0]);
  assert.deepEqual(t.held, { [TOKEN]: 3, [CALL_TOKEN]: 1 });
  assert.deepEqual(t.made, { [TOKEN]: 1, [CALL_TOKEN]: 1 });
  assert.deepEqual(tally(undefined).rounds.give.rounds, Array(ROUNDS).fill(0));
  assert.deepEqual(offRounds(tally([...full(give, [0]), at(give, 2, give.mark, 3)]).rounds.give),
    ["r0 x0", "1 in no round"]);
  assert.deepEqual(offRounds(tally(ticks(ON)).rounds.tick), []);
  assert.equal(lineCount(`${HAS_LOG}\n${HAS_LOG}\n`, HAS_LOG), 2);
});

const ran = (on = ON.length) => LANES.map((l) => `${startLog(l)}\n${doneLog(l)}\n`).join("")
  + `${HAS_LOG}\n`.repeat(ROUNDS) + `${TICK_LOG}\n`.repeat(on);
const held = [{ c: TOKEN, netid: 51 }, { c: CALL_TOKEN, netid: 53 }];

test("the server runs each lane once, takes the key's branch each round and holds the tokens",
  () => {
    assert.deepEqual(serverFaults(ran(), tally(held)), []);
    assert.deepEqual(serverFaults(ran().replace(doneLog(find), ""), tally(held)),
      ["its find lane logged 1 starts and 0 ends of the rounds, not one each"]);
    assert.deepEqual(serverFaults(ran().replace(`${HAS_LOG}\n`, ""), tally(held)),
      [`its find lane took the key's branch ${ROUNDS - 1} times in ${ROUNDS} rounds`]);
    assert.deepEqual(serverFaults(ran(0), tally(held)),
      [`its tick lane took the tic's branch 0 times in ${ROUNDS} rounds, not both`]);
    assert.deepEqual(serverFaults(ran(ROUNDS), tally(held)),
      [`its tick lane took the tic's branch ${ROUNDS} times in ${ROUNDS} rounds, not both`]);
    assert.deepEqual(serverFaults(ran(), tally([held[0]])),
      [`its call lane's monster holds no ${CALL_TOKEN}`]);
    assert.deepEqual(serverFaults(ran(), tally([])), [`its give lane's monster holds no ${TOKEN}`,
      `its call lane's monster holds no ${CALL_TOKEN}`]);
    assert.deepEqual(serverFaults(ran(), tally([...held, at(give, 0), at(find, 1, WRONG),
      at(tick, 2, TICK_OFF)])), ["it made 3 markers, which only a client makes"]);
  });

test("a client fails a token it made, a wrong branch, the tic's branch off the server's, and a "
  + "lane off one a round", () => {
  const good = [...full(give), ...full(find), ...full(call), ...ticks(ON), ...held];
  assert.deepEqual(clientFaults(tally(good), ON.length), []);
  assert.equal(clientCounts(tally(good)), `${ROUNDS} give, ${ROUNDS} call, ${ROUNDS} has, `
    + `0 hasnt, ${ROUNDS} tick (${ON.length} on), 0 tokens made, 0 keys`);
  assert.deepEqual(clientFaults(tally([...good, { c: TOKEN, netid: 0 },
    { c: CALL_TOKEN, netid: 0 }, at(find, 3, WRONG)]), ON.length), [
    `it made 1 ${TOKEN}, which the server's monster alone holds`,
    `it made 1 ${CALL_TOKEN}, which the server's monster alone holds`,
    `it made 1 ${WRONG}, the branch the server's key never takes`]);
  assert.match(clientCounts(tally([...good, { c: CALL_TOKEN, netid: 0 }])), /, 1 tokens made, /);
  assert.deepEqual(clientFaults(tally([...full(give), ...full(call), ...ticks(ON),
    ...full(find, [0, 5])]), ON.length),
    [`it made ${ROUNDS - 2} ${find.mark} for the find lane's ${ROUNDS} rounds (r0 x0, r5 x0)`]);
  assert.deepEqual(clientFaults(tally([...full(give), ...full(call), ...full(find),
    ...ticks(ON.slice(1))]), ON.length),
    [`it made ${ON.length - 1} ${tick.mark} where the server took the tic's branch `
      + `${ON.length} times`]);
  assert.deepEqual(clientFaults(tally([...full(give), ...full(call), ...full(find), ...ticks(ON),
    at(tick, 1)]), ON.length), [
    `it made ${ON.length + 1} ${tick.mark} where the server took the tic's branch `
      + `${ON.length} times`,
    `it made ${ROUNDS + 1} ${tick.mark} for the tick lane's ${ROUNDS} rounds (r1 x2)`]);
});

test("legacy is the control and level 3 the judged config", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players, c.observers]),
    [["legacy", 1, 1], ["snap3", 1, 1]]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
});

test("each lane's monster is found by class with its server net id", () => {
  const rows = [{ c: "ZxMethFind", netid: 41 }, { c: "ZxMethGive", netid: 0 },
    { c: "ZxMethGive", netid: 42 }, { c: "ZxMethCall", netid: 43 }, { c: "ZxMethTick", netid: 44 },
    { c: TOKEN, netid: 7 }];
  assert.deepEqual(laneIds(rows), { give: 42, find: 41, call: 43, tick: 44 });
  assert.deepEqual(laneIds(undefined), { give: 0, find: 0, call: 0, tick: 0 });
});
