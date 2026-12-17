// [Kaori-Chani] The tracer smoke scenario: its lanes, smoke and script, its configs, and the judge
// of each client's own smoke by lane against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { TRACER, SMOKE, SMOKE_LIFE, MAP_SPOT, SPOT_TID, SPOT_X, LANES, WALL_X, SPEED, PATH_SLACK,
  MIN_PHASE, POS_SLACK, DECORATE, STRINGS, SCRIPTS, CONFIGS, laneY,
  buildTracerMap, buildTracerPk3, laneOf, tracerIds, laneSmoke, puffOffset, serverFaults,
  clientFaults, lanesText, clientNames, isJudged, JUMPLOG, jumpLines, tracerGates, usualStep,
  tracerClockText, tracerRowsText, STALL_MS, READ_TICS, recordVerdicts, onceRuns, stampFaults,
  stampText, DEATH_SLACK, drawSteps, walkFaults, OFF_SHOWN, offText,
  faultsText, deathSets, floorFaults, replayFaults, headFaults }
  from "../scenarios/nettracersmoke.mjs";

// [Kaori-Chani] A machine's smoke with the given puffs' x by lane, the rest empty.
const smokeOf = (byLane, extra = {}) => ({ xs: Array.from({ length: LANES },
  (_, i) => byLane[i] || []), off: 0, mirrors: 0, ...extra });
// [Kaori-Chani] The puffs a lane's tracer makes from x0, one call in two, a call's travel apart.
const puffs = (n, x0 = 100) => Array.from({ length: n }, (_, k) => x0 + (k * 4 * SPEED));
const ids = Array.from({ length: LANES }, (_, i) => 200 + i);

test("a spot per lane stands at the west wall, facing east, its own tid", () => {
  const spots = buildTracerMap().things.filter((t) => t.type === MAP_SPOT);
  assert.deepEqual(spots.map((s) => [s.x, s.y, s.angle, s.id]),
    Array.from({ length: LANES }, (_, i) => [SPOT_X, laneY(i), 0, SPOT_TID + i]));
  const starts = buildTracerMap().things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.y > laneY(LANES - 1) + PATH_SLACK, "off every lane");
  assert.ok(buildTracerPk3().toString("latin1").includes("decorate.txt"));
});

test("the smoke replaces the tracer's own and stands, still, past the volley's flight", () => {
  assert.ok(DECORATE.includes(`Actor ${SMOKE} replaces RevenantTracerSmoke`));
  assert.ok(DECORATE.includes(`PUFF A ${SMOKE_LIFE} A_Stop`));
  assert.ok(SMOKE_LIFE > (WALL_X - SPOT_X) / SPEED + LANES);
  assert.ok(SMOKE_LIFE > 4 * READ_TICS, "past the reads on a clock twice the server's");
});

test("the script fires each lane's tracer a tic apart, then ends", () => {
  assert.deepEqual(STRINGS, [TRACER]);
  const [s] = SCRIPTS;
  assert.equal(s.type, SCRIPT.CLOSED);
  const fires = s.code.filter((w) => w === PCD.SPAWNPROJECTILE).length;
  assert.equal(fires, LANES);
  const one = [PCD.PUSHNUMBER, SPOT_TID, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
    PCD.PUSHNUMBER, SPEED * 8, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0,
    PCD.SPAWNPROJECTILE, PCD.DELAYDIRECT, 1];
  assert.deepEqual(s.code.slice(0, one.length), one);
  assert.equal(s.code.at(-1), PCD.TERMINATE);
});

test("a row's lane is the line it stands on, within the slack and the room, else -1", () => {
  assert.equal(laneOf({ x: 500, y: laneY(3) }), 3);
  assert.equal(laneOf({ x: 500, y: laneY(3) + PATH_SLACK }), 3);
  assert.equal(laneOf({ x: 500, y: laneY(3) + PATH_SLACK + 1 }), -1);
  assert.equal(laneOf({ x: SPOT_X - PATH_SLACK - 1, y: laneY(0) }), -1);
  assert.equal(laneOf({ x: WALL_X + PATH_SLACK + 1, y: laneY(0) }), -1);
  assert.equal(laneOf({ x: 500, y: laneY(LANES) }), -1);
});

test("the server's tracers are taken by lane with their net ids", () => {
  const rows = [{ c: TRACER, netid: 9, x: 300, y: laneY(2) }, { c: TRACER, netid: 0, x: 300,
    y: laneY(4) }, { c: SMOKE, netid: 5, x: 300, y: laneY(5) }];
  const got = tracerIds(rows);
  assert.equal(got[2], 9);
  assert.equal(got[4], 0, "a row without a net id is no tracer of the server's");
  assert.equal(got[5], 0);
});

test("a machine's smoke is its own puffs by lane, mirrors and strays apart", () => {
  const s = laneSmoke([{ c: SMOKE, x: 300, y: laneY(1) }, { c: SMOKE, x: 340, y: laneY(1) },
    { c: SMOKE, x: 300, y: laneY(1), mirror: true }, { c: SMOKE, x: 300, y: 700 },
    { c: "BulletPuff", x: 300, y: laneY(2) }]);
  assert.deepEqual(s.xs[1], [300, 340]);
  assert.equal(s.mirrors, 1);
  assert.equal(s.off, 1);
  assert.deepEqual(s.offAt, ["300,700"]);
  assert.equal(s.xs[2].length, 0);
  const past = laneSmoke([{ c: SMOKE, x: WALL_X + PATH_SLACK + 0.6, y: laneY(3) + 0.4 }]);
  assert.deepEqual(past.offAt, [`${WALL_X + PATH_SLACK + 1},${laneY(3)}`], "past the wall's slack");
});

test("smoke off every lane reads where it stands, the first OFF_SHOWN of it", () => {
  assert.equal(offText(smokeOf({})), "", "none off");
  assert.equal(offText({ off: 1 }), "", "a count with no places");
  assert.equal(offText(smokeOf({}, { off: 2, offAt: ["2070,480", "40,96"] })),
    " (at 2070,480; 40,96)");
  const many = Array.from({ length: OFF_SHOWN + 1 }, (_, k) => `${k},0`);
  assert.equal(offText(smokeOf({}, { off: many.length, offAt: many })),
    ` (at ${many.slice(0, OFF_SHOWN).join("; ")}; ...)`);
});

test("a puff offset is the median distance to the server's nearest, 0 with either empty", () => {
  assert.equal(puffOffset(puffs(5), puffs(5)), 0);
  assert.equal(puffOffset(puffs(5, 120), puffs(5)), 2 * SPEED);
  assert.equal(puffOffset([], puffs(3)), 0);
  assert.equal(puffOffset(puffs(3), []), 0);
});

test("the server fails a stray puff, and a volley of one phase among the lanes it flew", () => {
  const mixed = smokeOf({ 0: puffs(40), 2: puffs(40) });
  assert.deepEqual(serverFaults(ids, mixed), []);
  assert.deepEqual(serverFaults([...ids.slice(1), 0], mixed), [], "a lane unflown is left out");
  assert.match(serverFaults(Array(LANES).fill(0), mixed, [{ c: TRACER, netid: 4, x: 300, y: 0 }])
    .join(), /flew 0 and smoked 0 of 8 lanes, short of 1 of each phase \(1 RevenantTracer rows/);
  const twoFlown = [ids[0], ids[1], 0, 0, 0, 0, 0, 0];
  assert.match(serverFaults(twoFlown, smokeOf({ 0: puffs(40), 1: puffs(40) })).join(),
    /flew 2 and smoked 2 of 8 lanes/, "no plain lane among those flown");
  assert.match(serverFaults(ids, { ...mixed, off: 2 }).join(), /2 ZxTracerSmoke stand off/);
  assert.match(serverFaults(ids, { ...mixed, off: 1, offAt: ["2070,288"] }).join(),
    /1 ZxTracerSmoke stand off every lane \(at 2070,288\)/);
  assert.match(serverFaults(ids, smokeOf({})).join(), /flew 8 and smoked 0 of 8 lanes/);
  const all = smokeOf(Object.fromEntries(Array.from({ length: LANES - MIN_PHASE + 1 },
    (_, i) => [i, puffs(40)])));
  assert.match(serverFaults(ids, all).join(), new RegExp(`short of ${MIN_PHASE} of each phase`));
  const plain = smokeOf({ 0: puffs(40) });
  assert.equal(MIN_PHASE, 1);
  assert.deepEqual(serverFaults(ids, plain), [], "one smoked lane among plain ones is enough");
});

test("a client fails a lane smoked on one side, a count unlike the server's, a phase off", () => {
  const server = smokeOf({ 0: puffs(40), 2: puffs(40) });
  assert.deepEqual(clientFaults(smokeOf({ 0: puffs(40), 2: puffs(40) }), server, ids), []);
  const swapped = clientFaults(smokeOf({ 0: puffs(40), 1: puffs(38) }), server, ids);
  assert.match(swapped[0], /^lane 1 \(RevenantTracer 201\) smoked 0 on the server and 38 here$/);
  assert.match(swapped[1], /^lane 2 \(RevenantTracer 202\) smoked 40 on the server and 0 here$/);
  assert.deepEqual(clientFaults(smokeOf({ 0: puffs(39), 2: puffs(41) }), server, ids),
    ["lane 0 (RevenantTracer 200) smoked 39 here to the server's 40",
      "lane 2 (RevenantTracer 202) smoked 41 here to the server's 40"]);
  assert.match(clientFaults(smokeOf({ 0: puffs(40, 120), 2: puffs(40) }), server, ids).join(),
    new RegExp(`lane 0 .*'s puffs sit ${2 * SPEED} from the server's, past ${POS_SLACK}`));
  assert.deepEqual(clientFaults(smokeOf({ 0: puffs(40, 100 + POS_SLACK), 2: puffs(40) }), server,
    ids), [], "an offset at the slack passes");
  assert.match(clientFaults(smokeOf({ 0: puffs(40), 2: puffs(40) }, { off: 3 }), server, ids)
    .join(), /3 of its own ZxTracerSmoke stand off/);
  assert.match(clientFaults(smokeOf({ 0: puffs(40), 2: puffs(40) }, { off: 1, offAt: ["2071,96"] }),
    server, ids).join(), /1 of its own ZxTracerSmoke stand off every lane \(at 2071,96\)/);
  assert.deepEqual(clientFaults(smokeOf({ 0: puffs(9), 2: puffs(40) }), server,
    [0, ...ids.slice(1)]), [], "a lane the server flew no tracer in is left out");
});

test("a machine's lanes read as counts, with the offset where both smoked, and its mirrors", () => {
  const server = smokeOf({ 0: puffs(3), 1: puffs(2) });
  assert.equal(lanesText(server), "3/2/0/0/0/0/0/0");
  assert.equal(lanesText(smokeOf({ 0: puffs(3, 120), 2: puffs(1) }, { mirrors: 2 }), server),
    `3~${2 * SPEED}/0/1/0/0/0/0/0, 2 ZxTracerSmoke mirror(s)`);
});

test("the read's tracer rows are counted, with net ids and on lanes", () => {
  const rows = [{ c: TRACER, netid: 9, x: 300, y: laneY(2) }, { c: TRACER, netid: 0, x: 300,
    y: laneY(4) }, { c: TRACER, netid: 7, x: 300, y: 5000 }, { c: SMOKE, netid: 5, x: 1, y: 1 }];
  assert.equal(tracerRowsText(rows),
    `3 ${TRACER} rows read, 2 with a net id, 2 on a lane`);
  assert.equal(tracerRowsText(undefined), `0 ${TRACER} rows read, 0 with a net id, 0 on a lane`);
  assert.equal(tracerRowsText(rows, { puke: 400, tic: 462 }), `3 ${TRACER} rows read, 2 with a `
    + "net id, 2 on a lane, read at tic 462, 62 after the puke");
  assert.match(serverFaults(Array(LANES).fill(0), smokeOf({}), rows, { puke: 1, tic: 61 }).join(),
    /\(3 RevenantTracer rows read, .*, read at tic 61, 60 after the puke\)/);
});

test("only level 3 with the snapshot on is judged, legacy recorded", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, isJudged(c), c.players, c.observers]),
    [["legacy", false, 1, 2], ["snap3", true, 1, 2], ["snap3stall", true, 1, 2]]);
  assert.equal(CONFIGS[2].serverCvars.fua_debug_server_stall_ms, STALL_MS);
  assert.ok(STALL_MS > 8 * 1000 / 35, "the stall passes the catch-up cap");
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: "3" } }), true);
  assert.equal(isJudged({ serverCvars: { fua_snap: 0, fua_snap_nolegacy: "3" } }), false);
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: 2 } }), false);
});

test("each client is named for the lines, a role's several numbered", () => {
  assert.deepEqual(clientNames([{ role: "player" }, { role: "observer" }, { role: "observer" }]),
    ["the player's client", "the observer's client 1", "the observer's client 2"]);
  assert.deepEqual(clientNames([{ role: "player" }, { role: "observer" }]),
    ["the player's client", "the observer's client"]);
});

test("a log's tracer gates come back by clock", () => {
  const text = "[jumpdraw] tracer server id 9 tic 400 smoke 1 gametic 400\n"
    + "[jumpdraw] tracer mirror id 9 tic 402 smoke 0 gametic 431\r\n"
    + "[jumpdraw] tracer level id 0 tic 77 smoke 0 gametic 432\n"
    + "[jumpdraw] mirror id 9 gametic 433 record clock 401\n";
  assert.deepEqual(tracerGates(text, "server"), [{ id: 9, tic: 400, smoke: 1, gametic: 400 }]);
  assert.deepEqual(tracerGates(text, "mirror"), [{ id: 9, tic: 402, smoke: 0, gametic: 431 }]);
  assert.deepEqual(tracerGates(text, "level"), [{ id: 0, tic: 77, smoke: 0, gametic: 432 }]);
  assert.deepEqual(tracerGates(undefined, "server"), []);
  assert.equal(jumpLines(text).length, 4);
  assert.equal(JUMPLOG, process.env.FUA_JUMPLOG === "1");
});

const gatesAt = (id, tics) => tics.map((tic) => ({ id, tic, smoke: Number((tic & 3) === 0),
  gametic: tic + 30 }));

test("a tracer's usual step is its gates' most common one", () => {
  assert.equal(usualStep(gatesAt(9, [400, 402, 404, 406, 410])), 2);
  assert.equal(usualStep(gatesAt(9, [400, 401, 403, 405, 407])), 2);
  assert.equal(usualStep(gatesAt(9, [400, 403])), 3);
  assert.equal(usualStep(gatesAt(9, [400, 402, 405])), 2, "a tie takes the shorter");
  assert.equal(usualStep(gatesAt(9, [400])), 0);
});

test("a client's tracer gates show their smokes and the first step unlike the server's", () => {
  const server = gatesAt(9, [400, 402, 404, 406, 408, 410]);
  assert.equal(tracerClockText(gatesAt(9, [402, 404, 406, 408]), server), "9 2/4 vs 3/6");
  assert.equal(tracerClockText(gatesAt(9, [402, 404, 404, 406]), server),
    "9 2/4 vs 3/6, stepped 0 not 2 to tic 404 (gametic 434)");
  assert.equal(tracerClockText([], [...server, ...gatesAt(5, [401, 403])],
    gatesAt(0, [7, 9])), "9 0/0 vs 3/6; 5 0/0 vs 0/2; 2 on level.time");
});

test("a log's record verdicts and action runs come back by id", () => {
  const text = ["[jumpdraw] mirror id 100 gametic 585 verdict behind state 1 age 3 newest 615",
    "[jumpdraw] mirror id 100 gametic 585 once state 0 clock 609 runs 0",
    "[jumpdraw] mirror id 101 gametic 585 once state 0 clock 613 runs 1", "noise"].join("\n");
  assert.deepEqual(recordVerdicts(text),
    [{ id: 100, verdict: "behind", state: 1, age: 3, newest: 615 }]);
  assert.deepEqual(onceRuns(text), [{ id: 101, state: 0, clock: 613 }]);
});

test("a record is judged by its dated entry against the server's gate or last gate", () => {
  const gates = [600, 602, 604, 606, 608, 610, 612, 614].map((tic) => ({ id: 9, tic }));
  const runs = [{ id: 9, state: 0, clock: 600 }, { id: 9, state: 1, clock: 602 },
    { id: 9, state: 0, clock: 604 }, { id: 9, state: 0, clock: 999 }];
  const v = (state, age, newest, id = 9) => ({ id, verdict: "jump", state, age, newest });
  assert.deepEqual(stampFaults([v(1, 0, 615), v(0, 1, 614), v(2, 0, 616), v(1, 3, 615, 5)], runs,
    gates), [], "on the gate, the death just past the last, an id never gated");
  assert.deepEqual(stampFaults([v(1, 3, 615)], runs, gates),
    ["id 9 jump state 1 age 3 newest 615 dates 611, the server's gate 614"]);
  assert.deepEqual(stampFaults([v(2, 0, 621), v(2, 4, 616)], runs, gates), [
    "id 9 jump state 2 age 0 newest 621 dates its death 620, the server's last gate 614",
    "id 9 jump state 2 age 4 newest 616 dates its death 611, the server's last gate 614"]);
  assert.deepEqual(stampFaults([v(1, 3, 615)], [], gates), [], "no phase, no flight judged");
  assert.equal(DEATH_SLACK, 2);
});

test("a log's draw steps come back in order, each a gate, verdict or run", () => {
  const text = ["[jumpdraw] tracer mirror id 104 tic 549 smoke 0 gametic 520",
    "[jumpdraw] mirror id 104 gametic 520 verdict jump state 3 age 0 newest 551",
    "[jumpdraw] mirror id 104 gametic 520 once state 2 clock 542 runs 1", "noise",
    "[jumpdraw] mirror id 107 gametic 440 spawn replay 6",
    "[jumpdraw] mirror id 107 gametic 440 spawn replay unplaced 6",
    "[jumpdraw] tracer server id 104 tic 541 smoke 0 gametic 541"].join("\r\n");
  assert.deepEqual(drawSteps(text), [{ kind: "gate", id: 104, tic: 549, gametic: 520 },
    { kind: "verdict", id: 104, gametic: 520, verdict: "jump", state: 3, age: 0, newest: 551 },
    { kind: "once", id: 104, gametic: 520, state: 2, clock: 542 },
    { kind: "replay", id: 107, gametic: 440, tics: 6 }]);
  assert.deepEqual(drawSteps(undefined), []);
});

test("a flight gate run past the death's head its frame's verdict sets is a fault", () => {
  const g = (tic, gametic = 520, id = 104) => ({ kind: "gate", id, tic, gametic });
  const v = (state, gametic = 520, id = 104) => ({ kind: "verdict", id, gametic, verdict: "jump",
    state, age: 0, newest: 551 });
  const set = (clock, gametic = 520, id = 104) => ({ kind: "once", id, gametic, state: 2, clock });
  assert.deepEqual(walkFaults([g(539), g(549), v(3), set(542)]),
    ["id 104 gate 549 past its head at 542 (gametic 520)"], "stall run 1's id 104");
  assert.deepEqual(walkFaults([g(546), v(0), v(3), set(544)]),
    [], "a gate before an earlier verdict in the frame");
  assert.deepEqual(walkFaults([g(549, 519), v(3), set(542)]), [], "another frame's gate");
  assert.deepEqual(walkFaults([g(549, 520, 105), v(3), set(542)]), [], "another id's gate");
  assert.deepEqual(walkFaults([g(549), v(1), set(542)]), [], "a flight verdict");
  assert.deepEqual(walkFaults([g(549), v(3), v(3), set(542)]), [], "a later verdict's set");
  assert.deepEqual(walkFaults([g(541), v(3), set(542)]), [], "a gate before the head");
});

test("a death's set is its verdict's head run, in its frame, before the id's next verdict", () => {
  const v = (state, gametic = 650) => ({ kind: "verdict", id: 106, gametic, verdict: "jump",
    state, age: 0, newest: 652 });
  const run = (state, clock, gametic = 650) => ({ kind: "once", id: 106, gametic, state, clock });
  const steps = [v(1), run(2, 645), v(3), run(3, 650), run(2, 645), v(4, 651), run(2, 646, 651)];
  assert.deepEqual(deathSets(steps), [{ k: 2, s: steps[2], set: steps[4] },
    { k: 5, s: steps[5], set: steps[6] }]);
  assert.deepEqual(deathSets([v(3), run(2, 645, 651)]), [], "another frame's run");
  assert.deepEqual(deathSets([v(3), v(3), run(2, 645)]).map((d) => d.k), [1]);
});

test("a death's head set before its newest flight record's tic is under the floor", () => {
  const v = (state, newest, gametic = 650) => ({ kind: "verdict", id: 106, gametic,
    verdict: state < 2 ? "walked" : "jump", state, age: 0, newest });
  const set = (clock) => ({ kind: "once", id: 106, gametic: 650, state: 2, clock });
  assert.deepEqual(floorFaults([v(0, 639), v(1, 647), v(3, 654), set(645)]),
    ["id 106 head at 645 under its flight record at 647"], "snap3 run 3's id 106");
  assert.deepEqual(floorFaults([v(1, 647), v(3, 654), set(647)]), [], "on the floor");
  assert.deepEqual(floorFaults([v(3, 654), set(640)]), [], "no flight record");
  assert.deepEqual(floorFaults([{ ...v(1, 647), id: 107 }, v(3, 654), set(640)]), [],
    "another id's flight");
});

test("a spawn replay's flight runs off the server's gates or states are faults", () => {
  const gates = [351, 353, 355, 357].map((tic) => ({ id: 106, tic }));
  const rep = (id = 106) => ({ kind: "replay", id, gametic: 440, tics: 7 });
  const run = (state, clock, gametic = 440) => ({ kind: "once", id: 106, gametic, state, clock });
  const verdict = { kind: "verdict", id: 106, gametic: 440, verdict: "walked", state: 0, age: 0,
    newest: 358 };
  assert.deepEqual(replayFaults([rep(), run(1, 351), run(0, 353), verdict], gates), []);
  assert.deepEqual(replayFaults([rep(), run(1, 353), run(0, 355)], gates),
    ["id 106 replayed state 1 at 353, the server's first gate 351"], "stall run 1's id 106");
  assert.deepEqual(replayFaults([rep(), run(1, 352)], gates),
    ["id 106 replayed state 1 at 352, the server's first gate 351"], "lane 7's tic off");
  assert.deepEqual(replayFaults([rep(), verdict, run(1, 352)], gates), [], "past its verdict");
  assert.deepEqual(replayFaults([rep(), run(1, 352, 441)], gates), [], "another frame's run");
  assert.deepEqual(replayFaults([rep(), run(2, 352)], gates), [], "a death's run");
  assert.deepEqual(replayFaults([rep(105), run(1, 352)], gates), [], "an id never gated");
});

test("a death's head set off the tics past its server's last gate is a fault", () => {
  const gates = [541, 543, 545].map((tic) => ({ id: 106, tic }));
  const v = (id = 106) => ({ kind: "verdict", id, gametic: 560, verdict: "jump", state: 3, age: 2,
    newest: 552 });
  const set = (clock, id = 106) => ({ kind: "once", id, gametic: 560, state: 2, clock });
  assert.deepEqual(headFaults([v(), set(543)], gates),
    ["id 106 head at 543, the server's last gate 545"], "stall run 1's id 106");
  assert.deepEqual(headFaults([v(), set(545)], gates),
    ["id 106 head at 545, the server's last gate 545"], "on the gate");
  assert.deepEqual(headFaults([v(), set(546)], gates), [], "a tic past");
  assert.deepEqual(headFaults([v(), set(545 + DEATH_SLACK)], gates), [], "at the slack");
  assert.deepEqual(headFaults([v(), set(546 + DEATH_SLACK)], gates),
    [`id 106 head at ${546 + DEATH_SLACK}, the server's last gate 545`], "past it");
  assert.deepEqual(headFaults([v(105), set(540, 105)], gates), [], "an id never gated");
});

test("a client's faults of a kind read as one line, its first three named", () => {
  assert.deepEqual(faultsText([], "x"), []);
  assert.deepEqual(faultsText(["a", "b", "c", "d"], "gates"), ["4 gates: a; b; c; ..."]);
});

test("a client's stamp faults read as one line, its first three named", () => {
  assert.deepEqual(stampText([]), []);
  assert.deepEqual(stampText(["a", "b"]), ["2 records dated off the server's entries: a; b"]);
  assert.deepEqual(stampText(["a", "b", "c", "d"]),
    ["4 records dated off the server's entries: a; b; c; ..."]);
});
