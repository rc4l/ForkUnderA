// [Kaori-Chani] Deaths that jump in their first tic: each case's states and the ways it can go, the
// kills, and the judge of a client's markers against the way each of the server's went.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { CASES, LETTERS, MARK, SAID, SPOTS, DECORATE, className, deathText, spotOf, killCode,
  spawnAt, killAt, HOLD_TICS, GAP_TICS, READ_TICS, PCD_SPAWN, buildGoneTurnsPk3, lettersAt,
  serverFaults, clientFaults, waysText, CONFIGS } from "../scenarios/netgoneturns.mjs";

test("each case's Death is all zero-tic states, each marker beside the server's own word", () => {
  assert.equal(deathText(["A", "A_Jump(1, \"Go\")", "Nothing", "Stop", "Go:"]),
    `    TNT1 A 0 A_SpawnItemEx("${SAID}A", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION)\n`
    + `    TNT1 A 0 A_SpawnItemEx("${MARK}A", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | `
    + "SXF_CLIENTSIDE)\n    TNT1 A 0 A_Jump(1, \"Go\")\n    TNT1 A 0\n    Stop\n  Go:\n");
  for (const c of CASES) {
    assert.ok(DECORATE.includes(`Actor ${className(c)}\n`));
    assert.equal(c.death.at(-1), "Stop");
    for (const word of c.death.join(" ").match(/"(\w+)"/g))
      assert.ok(c.death.includes(`${word.slice(1, -1)}:`), `${c.name} has no ${word}`);
  }
  for (const l of LETTERS)
    assert.match(DECORATE, new RegExp(`${MARK}${l}\n{\n  \\+CLIENTSIDEONLY`));
  assert.ok(buildGoneTurnsPk3().toString("latin1").includes("decorate.txt"));
});

test("every actor is spawned once and killed once, half of them on their spawn tic", () => {
  const code = killCode(), n = CASES.length * SPOTS;
  assert.equal(code.filter((w, i) => (w === PCD_SPAWN) && (code[i + 1] === PCD.DROP)).length, n);
  const tids = CASES.flatMap((_, c) => Array.from({ length: SPOTS }, (_x, k) => spotOf(c, k).tid));
  assert.equal(new Set(tids).size, n);
  const text = code.join(" ");
  assert.ok(text.includes([...spawnAt(1, 0), ...killAt(1, 0)].join(" ")), "no delay between");
  assert.ok(!text.includes([...spawnAt(1, SPOTS - 1), ...killAt(1, SPOTS - 1)].join(" ")));
  const waits = code.flatMap((w, i) => (w === PCD.DELAYDIRECT ? [code[i + 1]] : []));
  assert.deepEqual(waits, [HOLD_TICS, ...Array(SPOTS).fill(GAP_TICS)]);
  assert.ok(READ_TICS > waits.reduce((a, b) => a + b, 0) + 70);
});

const rowsOf = (prefix, wayOf) => CASES.flatMap((c, i) => Array.from({ length: SPOTS }, (_, k) => {
  const { x, y } = spotOf(i, k);
  return [...wayOf(c, k)].map((l) => ({ c: prefix + l, x, y }));
}).flat());
const wayOf = (c, k) => c.ways[k % c.ways.length];

test("the server's Deaths go by a way they can, and by the one a case is for", () => {
  assert.deepEqual(serverFaults(rowsOf(SAID, wayOf)), []);
  assert.match(serverFaults([...rowsOf(SAID, wayOf), { c: className(CASES[0]), x: 0, y: 0 }])[0],
    /1 actors are left/);
  assert.match(serverFaults(rowsOf(SAID, () => "ABC"))[0], /the jump case went by "ABC"/);
  assert.ok(serverFaults(rowsOf(SAID, (c) => c.ways[0])).some((f) =>
    /no first case went by "AB"/.test(f)));
  assert.match(serverFaults([...rowsOf(SAID, wayOf), { c: `${MARK}A`, x: 0, y: 0 }])[0], /marker/);
});

test("a client must leave each Death's own markers, once, and no others", () => {
  const said = lettersAt(rowsOf(SAID, wayOf), SAID);
  assert.deepEqual(clientFaults(rowsOf(MARK, wayOf), said), []);
  assert.deepEqual(clientFaults(rowsOf(MARK, (c, k) => (c.name === "jump" ? "C" : wayOf(c, k))),
    said), [`the jump case left "C" where the server's went by "AC" at ${SPOTS} of ${SPOTS}`]);
  assert.match(clientFaults([...rowsOf(MARK, wayOf), rowsOf(MARK, wayOf)[0]], said)[0],
    /left "AAC" where the server's went by "AC" at 1 of/);
  assert.match(clientFaults([...rowsOf(MARK, wayOf), { c: `${MARK}B`, x: 0, y: -900 }], said)[0],
    /1 markers stand off/);
  assert.match(waysText(said), /^jump 24 "AC"; first 8 "", 8 "AB", 8 "AC"; quiet 24 "A"/);
  assert.deepEqual(lettersAt(undefined, MARK).off, 0);
});

test("the configs are level 3, on a LAN and over a lossy link", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.lag, c.loss]), [["snap3", undefined, undefined],
    ["snap3ping100loss", "100", "5"]]);
  for (const c of CONFIGS)
    assert.deepEqual(c.serverCvars, { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 });
});
