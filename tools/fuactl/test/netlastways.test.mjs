// [MGOOOOOO] netlastways' cases, which each leave a client nothing to work its last frames out from.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { CASES, CONFIGS, CUT_EVERY, FALLS, FLOWN, FRAMES, LAPS, LAPS_TO, RESENT, RISE, ROUNDS, SENDS, SIDE, SPEED, STEPS, buildWaysPk3 } from "../scenarios/netlastways.mjs";
import { decorateOf, endText, GAP, LAPS_ON, lossyOf, lastText, MARK, MORE_SCRIPT, NAME, scriptsOf, spotOf, clientFaults, marksAt, WHERE, WHEN } from "../scenarios/netlastframes.mjs";

const textOf = (c) => (c.text ?? lastText)(c);

test("each case has the frames that a client can't work out", () => {
  const [long, moved, sent, round] = ["long", "moved", "sent", "round"].map((name) => CASES.find((c) => c.name === name));
  assert.equal(endText(long.end).split("TNT1 A 0 \n").length - 1, FRAMES);
  assert.ok(FRAMES > 64, "a client walks 64");
  assert.ok(Number(/A_Warp\(AAPTR_DEFAULT, 12, 0, (\d+)/.exec(textOf(moved))[1]) > WHEN);
  assert.ok(SIDE === 12 && moved.side.A === SIDE);
  assert.ok(textOf(sent).includes(`ACS_ExecuteAlways(${MORE_SCRIPT}, 0)`) && !scriptsOf(CASES).some((s) => s.number === MORE_SCRIPT));
  assert.equal(round.ways[0].length, LAPS);
  assert.ok(LAPS > 16, "a record tells 16 turns");
  assert.notEqual(CASES[0].kind, "puff");
  const [back, climbs, gone] = ["back", "climbs", "gone"].map((name) => CASES.find((c) => c.name === name));
  // [MGOOOOOO] Under a tic's rise off its place and more than a client takes for a tic's flight.
  const down = Number(/A_Warp\(AAPTR_DEFAULT, 0, 0, -(\d+)/.exec(textOf(back))[1]);
  assert.ok(down < 2 * RISE && down + RISE > 8 + WHEN);
  assert.equal(climbs.ways[0].length, STEPS);
  assert.ok(gone.end.indexOf("Thing_Remove(0)") > gone.end.indexOf("A"));
});

test("one goes round in a timed frame past what a client is told of it, one makes an effect a round, and a missile flies on", () => {
  const [laps, trails, flier] = ["laps", "trails", "flier"].map((name) => CASES.find((c) => c.name === name));
  assert.ok(LAPS_TO - 64 > 70, "a state is told again after 70 tics");
  assert.match(textOf(laps), /CVF_REPLACE\)\n  Lap:\n    BAL1 D 2 A_JumpIf\(z >= 160, "Go"\)\n    Loop\n  Go:\n[^\n]*SaidA/);
  assert.match(textOf(trails), /  Lap:\n    BAL1 D 1 \{ A_SpawnItemEx\("ZxLastSaidB"[^;]*; A_SpawnItemEx\("ZxLastMarkB"[^;]*; return A_JumpIf\(z >= 72, "Go"\); \}\n    Loop\n/);
  assert.deepEqual([trails.ways, trails.side], [["ABBBBBBBBB"], { A: SIDE }]);
  assert.equal(trails.ways[0].length, ROUNDS + 1);
  const [waits, glider, lobbed] = ["waits", "glider", "lobbed"].map((name) => CASES.find((c) => c.name === name));
  assert.match(textOf(waits), /\n    Loop\n  Go:\n    TNT1 A 1\n[^\n]*SaidA/);
  assert.equal(waits.ways[0], trails.ways[0]);
  for (const c of [glider, lobbed]) assert.match(textOf(c), /BAL1 D 9 A_ChangeVelocity\(12, 0, (0|10), CVF_REPLACE\)\n[^\n]*SaidA/);
  assert.deepEqual([glider.side, lobbed.side], [{ A: 108, B: 108, C: 132 }, { A: 108, C: 144 }]);
  assert.match(textOf(glider), /BAL1 D 9 A_ChangeVelocity\(12, 0, 0, CVF_REPLACE\)/);
  assert.equal(textOf(lobbed).match(/TNT1 A 1\n/g).length, 2 * FALLS);
  assert.equal(FLOWN * SPEED, 108);
  assert.ok(textOf(lobbed).includes('A_ChangeFlag("NOGRAVITY", 0)') && !textOf(glider).includes("NOGRAVITY"));
  assert.ok(flier.own.includes("+MISSILE") && textOf(flier).includes(`A_ChangeVelocity(${SIDE}, 0, 0`));
});

test("one goes aside a tic after its jump, on either way", () => {
  const asked = CASES.find((c) => c.name === "asked"), text = textOf(asked);
  assert.deepEqual([asked.side, asked.ways, asked.blind], [{ C: SIDE }, ["ABC", "AC"], true]);
  assert.match(text, /MarkA[^\n]*\n    TNT1 A 0 A_JumpIf\(random\(0, 1\) == 0, "Go"\)\n/);
  assert.equal(text.match(/TNT1 A 1\n    TNT1 A 0 A_Warp\([^\n]*\n[^\n]*SaidC[^\n]*\n[^\n]*MarkC[^\n]*\n    Stop\n/g).length, 2);
  assert.ok(!text.includes("Rest"));
});

test("a case's own variable is in its actor alone, and the script sends to a label the case has", () => {
  const actors = decorateOf(CASES, textOf).split(/^Actor /m);
  const own = actors.filter((a) => a.includes("var int user_lap;"));
  assert.deepEqual(own.map((a) => a.split(" ")[0]), ["climbs", "round"].map((name) => `${NAME}${CASES.findIndex((c) => c.name === name)}`));
  const strings = ["one"], code = SENDS[0](strings);
  assert.deepEqual(strings, ["one", "Quiet"]);
  assert.equal(code[code.indexOf(PCD.SETACTORSTATE) - 3], 1);
  assert.ok(actors.some((a) => a.includes("  Quiet:\n")));
  assert.ok(buildWaysPk3().toString("latin1").includes(`${MARK}A`));
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.when]), [["snap3", undefined], ["snap3ping100", undefined], ["snap3ping100loss", RESENT], ["snap3slow", undefined], ["snap3cuts", undefined]]);
});

test("laps that climb are timed one by one, and a resent one may come late", () => {
  const cases = [{ name: "climbs", kind: "barrel", end: ["A", "Stop"], ways: ["AA"] }], { x, y } = spotOf(0, 0, cases);
  const rows = (cls, off) => [["T", 200], ["A", 104 - off], ["A", 80 - off]].map(([l, z]) => ({ c: cls + l, x, y, z }));
  const server = marksAt(rows("ZxLastSaid", 0), "ZxLastSaid", cases), spot0 = (f) => f.filter((s) => s.includes("early or late"));
  assert.deepEqual(spot0(clientFaults(rows(MARK, 0), server, cases)), []);
  assert.equal(spot0(clientFaults(rows(MARK, WHEN + 1), server, cases)).length, 1);
  assert.deepEqual(spot0(clientFaults(rows(MARK, WHEN + 1), server, cases, false, RESENT)), []);
});

test("a link that loses each fifth tic loses every tic of an end at some spot, and excuses no lap", () => {
  const cuts = CONFIGS.find((c) => c.name === "snap3cuts");
  assert.ok(lossyOf(cuts) && !cuts.loss && !lossyOf(CONFIGS[0]));
  assert.equal(new Set([...Array(CUT_EVERY).keys()].map((k) => (k * GAP) % CUT_EVERY)).size, CUT_EVERY);
});

test("a lossy link alone excuses a few laps more of a loop, and an effect on the way of the tic it flew", () => {
  const cases = [{ name: "both", kind: "trail", side: { C: SIDE }, flies: SIDE, runsOn: "B", end: ["B", "Stop"], ways: ["BB"] }], { x, y } = spotOf(0, 0, cases);
  const rows = (cls, laps, dx = 0) => ["T", ..."B".repeat(laps)].map((l) => ({ c: cls + l, x: x + (l === "T" ? 0 : dx), y, z: 100 }));
  const server = marksAt(rows("ZxLastSaid", 2), "ZxLastSaid", cases);
  const right = (laps, dx, lossy) => clientFaults(rows(MARK, laps, dx), server, cases, lossy).filter((f) => f.includes("(spot 0)") ? f.includes("where the server ran") : f.includes("stand off")).length === 0;
  const all = (dx, lossy) => marksAt(rows(MARK, 2, dx), MARK, cases, lossy).off === 0;
  assert.ok(right(2, 0, false) && right(2 + LAPS_ON, 0, true));
  assert.ok(clientFaults(rows(MARK, 3), server, cases, true, WHEN, 0).some((f) => f.includes("where the server ran")));
  assert.ok(!right(3, 0, false) && !right(1, 0, true) && !right(3 + LAPS_ON, 0, true));
  assert.ok(all(SIDE / 2, true) && all(SIDE, true) && !all(SIDE / 2, false));
  assert.ok(!all(SIDE + WHERE + 1, true) && !all(-WHERE - 1, true));
  const [trails, flier] = ["trails", "flier"].map((name) => CASES.find((c) => c.name === name));
  assert.deepEqual([trails.runsOn, trails.flies, flier.runsOn, flier.flies], ["B", undefined, undefined, SIDE]);
});

test("one made a side off is at its place there alone, whenever it came", () => {
  const cases = [{ name: "moved", kind: "puff", side: { A: SIDE }, end: ["A", "Stop"], ways: ["A"] }], { x, y } = spotOf(0, 0, cases);
  const rows = (side) => [["T", 0], ["A", side]].map(([l, dx]) => ({ c: MARK + l, x: x + dx, y, z: 100 }));
  assert.equal(marksAt(rows(SIDE), MARK, cases).off, 0);
  assert.equal(marksAt(rows(0), MARK, cases).off, 1);
});
