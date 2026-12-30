// [Kaori-Chani] The last instant frames before a Stop: the cases and their actors, the script that
// ends them, and the judge of a client's markers by letter, place and time against the server's.
import test from "node:test";
import assert from "node:assert/strict";
import { ACSF, PCD } from "../src/acs.mjs";
import { CASES, CEILING, CONFIGS, CUT_AT, CUT_LATE, FREEZE, GAP, KINDS, MARK, NAME,
  PLAYER_Y, READ_TICS, SAID, SLOW, SPOTS, STAY, WHEN, buildFramesPk3, clientFaults, decorateOf,
  endCode, endText, lastText, lateText, lateness, marksAt, scriptsOf, serverFaults, spotOf }
  from "../scenarios/netlastframes.mjs";

const RISE = 300;
// [Kaori-Chani] A machine's rows, each letter's marker as high as it has risen since it was made:
// T, a whole timed frame after it the rest, `late` tics more for a client that makes them late.
const rowsOf = (prefix, wayOf, late = 0) => CASES.flatMap((c, i) =>
  Array.from({ length: SPOTS }, (_, k) => {
    const { x, y } = spotOf(i, k), way = wayOf(c, k);
    return [{ c: `${prefix}T`, x, y, z: RISE }, ...[...way].map((l) => ({ c: prefix + l, x, y,
      z: RISE - STAY - late }))];
  }).flat());
const wayOf = (c, k) => c.ways[k % c.ways.length];
const server = marksAt(rowsOf(SAID, wayOf), SAID);
const at = (name) => CASES.findIndex((c) => c.name === name);

test("each kind is there with a jump, without and removed, a frame saying what it makes", () => {
  for (const kind of KINDS) {
    const own = CASES.filter((c) => c.kind === kind);
    assert.ok(own.some((c) => c.name === kind));
    assert.ok(own.some((c) => /jump|if/.test(c.name)) && own.some((c) => c.ways[0] === ""));
  }
  assert.equal(endText(["A", "A_Jump(1, \"Go\")", "Stop", "Go:"]),
    `    TNT1 A 0 A_SpawnItemEx("${SAID}A", 0, 0, 0, 0, 0, 1, 0, SXF_NOCHECKPOSITION)\n`
    + `    TNT1 A 0 A_SpawnItemEx("${MARK}A", 0, 0, 0, 0, 0, 1, 0, SXF_NOCHECKPOSITION | `
    + "SXF_CLIENTSIDE)\n    TNT1 A 0 A_Jump(1, \"Go\")\n    Stop\n  Go:\n");
  const text = decorateOf(CASES, lastText);
  assert.match(text, new RegExp(`${MARK}T\n{\n  \\+CLIENTSIDEONLY`));
  assert.match(text, new RegExp(`${SAID}T\n{\n  \\+SERVERSIDEONLY`));
  assert.equal(text.match(/A_SetTics/g).length, 2);
  assert.ok(text.includes(`Actor ${NAME}${CASES.length - 1} `) && (SLOW > 254));
  assert.ok(buildFramesPk3().toString("latin1").includes("decorate.txt"));
});

test("a script ends one actor of each case a column, and removes those told to", () => {
  const [columns, cut, late, freezes] = scriptsOf(CASES).map((s) => s.code);
  assert.equal(columns.filter((w, i) => (w === PCD.DELAYDIRECT) && (columns[i + 1] === GAP))
    .length, SPOTS);
  assert.deepEqual([cut[1], late[1]], [CUT_AT, CUT_LATE]);
  assert.ok(CUT_LATE < STAY);
  assert.equal(freezes.length - columns.length, 5 + 1 + 5);
  assert.ok(freezes.join(" ").includes([PCD.CALLFUNC, 1, ACSF.SetActivatorToPlayer].join(" ")));
  assert.ok(endCode(at("shot"), 0).includes(PCD.SPAWNPROJECTILE));
  assert.ok(endCode(at("puff"), 0).includes(ACSF.LineAttack));
  assert.equal(new Set(CASES.flatMap((_, c) => [0, SPOTS - 1].map((k) => spotOf(c, k).tid))).size,
    2 * CASES.length);
  assert.ok(READ_TICS > (SPOTS * GAP) + (CEILING / 10) + SLOW);
  assert.ok(spotOf(at("monster far"), 0).y - PLAYER_Y > 4096);
  assert.ok(decorateOf(CASES, lastText).includes(`Actor ${FREEZE} : PowerTimeFreezer`));
});

test("the server's actors end by a way they can, and each way is gone", () => {
  assert.deepEqual(serverFaults(rowsOf(SAID, wayOf)), []);
  const odd = serverFaults(rowsOf(SAID, () => "C"));
  assert.ok(odd.some((f) => /10 of the monster case went by "CT", so the fixture/.test(f)));
  assert.ok(odd.some((f) => /no monster case went by "AB"/.test(f)));
  assert.match(serverFaults([...rowsOf(SAID, wayOf), { c: `${NAME}0`, x: 0, y: 0 }])[0],
    /1 actors are left/);
  assert.deepEqual(serverFaults([...rowsOf(SAID, wayOf), { c: `${NAME}0`, sprite: "TNT1A" }]), [],
    "one hidden for a map's reset");
  assert.match(serverFaults([...rowsOf(SAID, wayOf), { c: `${SAID}A`, x: 0, y: 0, z: 0 }])[0],
    /1 of its markers stand off/);
  assert.match(serverFaults([...rowsOf(SAID, wayOf), { c: `${MARK}A`, x: 0, y: 0 }])[0],
    /which only a client makes/);
});

test("a client must make each actor's own markers once, there and then, and no others", () => {
  assert.deepEqual(clientFaults(rowsOf(MARK, wayOf), server), []);
  const none = clientFaults(rowsOf(MARK, () => ""), server);
  assert.ok(none.includes(`the monster case left "" where the server ran "AB" at 10 of ${SPOTS}`));
  assert.ok(!none.some((f) => /removed/.test(f)));
  assert.ok(clientFaults(rowsOf(MARK, (c, k) => wayOf(c, k) || "AB"), server).every((f) =>
    /removed.* case left "AB" where the server ran ""/.test(f)));
  // [Kaori-Chani] A blind case's first way beside its own, on a lossy link alone.
  const blinds = CASES.map((c) => ({ ...c, blind: c.name === "shot jump" }));
  const jumps = (own) => rowsOf(MARK, (c, k) => ((c.name === "shot jump") && (wayOf(c, k) === "B")
    ? own : wayOf(c, k)));
  assert.equal(clientFaults(jumps("AB"), server, blinds).length, 1);
  assert.deepEqual(clientFaults(jumps("AB"), server, blinds, true), []);
  for (const own of ["", "A", "AAB", "BB", "BC"])
    assert.equal(clientFaults(jumps(own), server, blinds, true).length, 1, own);
  assert.equal(clientFaults(jumps("AB"), server, CASES, true).length, 1, "no other case's");
  const twice = rowsOf(MARK, (c, k) => (c.name === "trail" ? "AABB" : wayOf(c, k)));
  assert.deepEqual(clientFaults(twice, server),
    [`the trail case left "AABB" where the server ran "AB" at 10 of ${SPOTS}`]);
  assert.match(clientFaults(rowsOf(MARK, wayOf).slice(1), server)[0],
    /the monster case left 0 for the timed frame at 1 of 10 \(spot 0\)/);
  assert.deepEqual(clientFaults(rowsOf(MARK, wayOf).filter((r) => (r.c !== `${MARK}T`)
    || (r.y < spotOf(at("monster far"), 0).y)), server), ["monster", "barrel", "shot"].map((k) =>
    `the ${k} far case left 0 for the timed frame at 10 of ${SPOTS}`), "a far one's timed frame");
  assert.match(clientFaults([...rowsOf(MARK, wayOf), { c: `${MARK}A`, x: 120, y: 128 }],
    server)[0], /1 markers stand off/);
});

test("a marker is as late as it is further from T than the server's own", () => {
  assert.deepEqual(clientFaults(rowsOf(MARK, wayOf, WHEN), server), []);
  assert.ok(clientFaults(rowsOf(MARK, wayOf, WHEN + 1), server).some((f) =>
    /the puff case left one over 4 tics early or late at 10/.test(f)));
  assert.ok(clientFaults(rowsOf(MARK, wayOf, -WHEN - 1), server).length > 0);
  assert.deepEqual(lateness([["A", 280], ["T", 300]], [["A", 292], ["T", 300]]), [12]);
  assert.deepEqual(lateness([["A", 280]], [["A", 292], ["T", 300]]), []);
  assert.deepEqual(lateness([["A", 280], ["T", 281]], [["A", 292], ["T", 300]], [["T", 300]],
    [["T", 300]]), [12], "a far one's by its near one");
  assert.match(lateText(rowsOf(MARK, wayOf, 2), server), /^\d+ timed, 2 to 2 tics late$/);
  assert.equal(lateText([], server), "none timed");
});

test("the configs: level 3 clean, threaded, frozen, with a map that resets, over a link", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.lag, c.loss]), [["snap3", undefined, undefined],
    ["snap3threaded", undefined, undefined], ["snap3freeze", undefined, undefined],
    ["snap3reset", undefined, undefined], ["snap3ping100", "100", undefined],
    ["snap3ping100loss", "100", "5"], ["snap3ping100deathloss", "100", undefined]]);
  assert.equal(CONFIGS.at(-1).serverCvars.fua_snap_debug_deathloss, 1);
  for (const c of CONFIGS) assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
  assert.deepEqual(CONFIGS.filter((c) => c.threaded).map((c) => c.name), ["snap3threaded"]);
});
