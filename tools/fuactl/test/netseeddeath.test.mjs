// [Kaori-Chani] The seed-death scenario: its imp and markers, the scripts that kill each lane's
// imps, its configs, and the judge of each client's markers against the server's deaths.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, callSpecial } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { IMP, HEAD, TAIL, HEADS, SPOT_XS, HOLD_TICS, LANES, LANE_BAND, GAP_TICS, DEATH_TICS,
  DEATH_SPRITE, READ_TICS, PCD_SPAWN, STRINGS, DECORATE, spawnAt, killAt, laneScript, SCRIPTS,
  CONFIGS, buildSeedMap, buildSeedPk3, laneOf, deathCounts, serverFaults, clientFaults,
  countsText } from "../scenarios/netseeddeath.mjs";

const [SEED, SEEN] = LANES;
const section = (from, to) => DECORATE.slice(DECORATE.indexOf(`Actor ${from}`),
  to ? DECORATE.indexOf(`Actor ${to}`) : undefined);
const delaysOf = (code) => code.map((w, i) => (w === PCD.DELAYDIRECT ? code[i + 1] : null))
  .filter((d) => d !== null);
const spawnsIn = (code) => code.filter((w, i) => (w === PCD_SPAWN) && (code[i + 1] === PCD.DROP))
  .length;

test("the map holds the starts alone, off both lanes, each lane's spots apart and near", () => {
  const things = buildSeedMap().things;
  assert.equal(things.length, 4);
  for (const s of things) {
    assert.equal(s.angle, 90);
    assert.equal(laneOf(s), null);
    for (const lane of LANES)
      for (const x of SPOT_XS) assert.ok(Math.hypot(x - s.x, lane.y - s.y) < 1024, "near");
  }
  for (let k = 1; k < SPOT_XS.length; k++) assert.ok(SPOT_XS[k] - SPOT_XS[k - 1] > 2 * 16);
  assert.ok(Math.abs(SEED.y - SEEN.y) >= 2 * LANE_BAND);
  assert.deepEqual(LANES.map((l) => [l.name, l.script, l.hold]), [["seed", 1, 0],
    ["seen", 2, HOLD_TICS]]);
  assert.ok(SEEN.tid - SEED.tid >= SPOT_XS.length, "the lanes' tids apart");
  assert.ok(buildSeedPk3().toString("latin1").includes("decorate.txt"));
});

test("the imp stands still, and its Death starts with the zero-tic head markers", () => {
  const imp = section(IMP, HEAD);
  for (const line of ["Monster", "Health 10", "TROO A -1\n    Stop"])
    assert.ok(imp.includes(line), line);
  const death = imp.slice(imp.indexOf("Death:")).split("\n").map((l) => l.trim())
    .filter((l) => l && l !== "Death:" && l !== "}");
  const spawn = (cls) => `A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, `
    + "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)";
  assert.deepEqual(death, [...Array(HEADS).fill(`TNT1 A 0 ${spawn(HEAD)}`),
    `TROO I ${DEATH_TICS} ${spawn(TAIL)}`, "Stop"]);
  assert.equal(DEATH_SPRITE, "TROOI");
  for (const m of [HEAD, TAIL]) assert.match(section(m), /\+CLIENTSIDEONLY/);
});

test("an imp is spawned at its lane's spot, and killed by its health", () => {
  assert.deepEqual(spawnAt(SEEN, 1), [PCD.PUSHNUMBER, STRINGS.indexOf(IMP), PCD.PUSHNUMBER,
    SPOT_XS[1] * 65536, PCD.PUSHNUMBER, SEEN.y * 65536, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER,
    SEEN.tid + 1, PCD.PUSHNUMBER, 64, PCD_SPAWN, PCD.DROP]);
  assert.deepEqual(killAt(SEEN, 1), callSpecial(SPECIAL.Thing_Destroy, [SEEN.tid + 1, 0]));
  assert.deepEqual(STRINGS, [IMP]);
});

test("the seed lane kills each imp on its spawn tic, GAP_TICS apart", () => {
  const code = laneScript(SEED);
  const one = [...spawnAt(SEED, 0), ...killAt(SEED, 0), PCD.DELAYDIRECT, GAP_TICS];
  assert.deepEqual(code.slice(0, one.length), one, "no delay between the spawn and the kill");
  assert.equal(spawnsIn(code), SPOT_XS.length);
  assert.deepEqual(delaysOf(code), SPOT_XS.map(() => GAP_TICS));
  assert.equal(code[code.length - 1], PCD.TERMINATE);
});

test("the seen lane spawns every imp, holds, then kills each GAP_TICS apart", () => {
  const code = laneScript(SEEN);
  const lead = [...SPOT_XS.flatMap((_, k) => spawnAt(SEEN, k)), PCD.DELAYDIRECT, HOLD_TICS];
  assert.deepEqual(code.slice(0, lead.length), lead);
  assert.equal(spawnsIn(code), SPOT_XS.length);
  assert.deepEqual(delaysOf(code), [HOLD_TICS, ...SPOT_XS.map(() => GAP_TICS)]);
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED],
    [2, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS.map((s) => s.code), LANES.map(laneScript));
  assert.ok(READ_TICS > HOLD_TICS + (SPOT_XS.length - 1) * GAP_TICS + 35);
  assert.ok(DEATH_TICS > READ_TICS + 35, "the last death stands past the read");
});

test("a machine's counts are its dead imps and its markers, by lane", () => {
  const at = (c, y, sprite) => ({ c, y, sprite });
  const rows = [at(IMP, SEED.y, DEATH_SPRITE), at(IMP, SEEN.y + 10, "TROOA"), at(HEAD, SEED.y),
    at(HEAD, SEEN.y - 10), at(TAIL, SEEN.y), at(TAIL, 0), at("Other", SEED.y)];
  assert.deepEqual(deathCounts(rows), { lanes: { seed: { deaths: 1, head: 1, tail: 0 },
    seen: { deaths: 0, head: 1, tail: 1 } }, off: 1 });
  assert.deepEqual(deathCounts(undefined).lanes.seed, { deaths: 0, head: 0, tail: 0 });
});

test("the server must kill every imp in each lane and make no marker", () => {
  const n = SPOT_XS.length;
  const of = (seed, seen, extra = 0) => ({ lanes: { seed: { deaths: seed, head: 0, tail: 0 },
    seen: { deaths: seen, head: 0, tail: 0 } }, off: extra });
  assert.deepEqual(serverFaults(of(n, n)), []);
  assert.match(serverFaults(of(n, n - 1))[0], /the seen lane holds 3 dead/);
  assert.match(serverFaults(of(n, n, 2))[0], /made 2 markers/);
});

test("a client must show HEADS head markers and one tail marker a death, in each lane", () => {
  const of = (seed, seen) => ({ lanes: { seed, seen }, off: 0 });
  const deaths = { seed: 4, seen: 4 };
  assert.deepEqual(clientFaults(of({ head: 8, tail: 4 }, { head: 8, tail: 4 }), deaths), []);
  assert.deepEqual(clientFaults(of({ head: 0, tail: 4 }, { head: 8, tail: 4 }), deaths),
    [`the seed lane shows 0 ${HEAD}, not the 8 the zero-tic states of its 4 deaths spawn`]);
  assert.match(clientFaults(of({ head: 8, tail: 4 }, { head: 8, tail: 3 }), deaths)[0],
    /the seen lane shows 3 ZxSeedTail, not the 4/);
  assert.match(clientFaults({ ...of({ head: 8, tail: 4 }, { head: 8, tail: 4 }), off: 1 },
    deaths)[0], /1 markers stand off both lanes/);
  assert.equal(countsText(deaths, [["c", of({ head: 0, tail: 4 }, { head: 8, tail: 4 })]]),
    "the server's deaths: seed 4, seen 4; head/tail markers: c seed 0/4, seen 8/4");
});

test("the configs are legacy, the control, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS[0].serverCvars, LEGACY_SERVER_CVARS);
  assert.deepEqual(CONFIGS[1].serverCvars, { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 });
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers], [1, 1]);
});
