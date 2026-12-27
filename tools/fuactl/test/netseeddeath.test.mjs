// [Kaori-Chani] The seed-death scenario: its imp and markers, the scripts that kill each lane's
// imps, its configs, and the judge of each client's markers against the server's deaths.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, callSpecial } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { IMP, GONE, HEAD, TAIL, HEADS, SPOT_XS, HOLD_TICS, LANES, LANE_BAND, GAP_TICS, DEATH_TICS,
  DEATH_SPRITE, READ_TICS, PCD_SPAWN, STRINGS, DECORATE, spawnAt, killAt, laneScript, SCRIPTS,
  CONFIGS, buildSeedMap, buildSeedPk3, laneOf, classAt, deathCounts, deathsOf,
  serverFaults, clientFaults, countsText, START_Y, CULL_DIST } from "../scenarios/netseeddeath.mjs";

const [SEED, SEEN, GONESEED, GONESEEN, GONEFAR] = LANES;
const section = (from, to) => DECORATE.slice(DECORATE.indexOf(`Actor ${from}`),
  to ? DECORATE.indexOf(`Actor ${to}`) : undefined);
const delaysOf = (code) => code.map((w, i) => (w === PCD.DELAYDIRECT ? code[i + 1] : null))
  .filter((d) => d !== null);
const spawnsIn = (code) => code.filter((w, i) => (w === PCD_SPAWN) && (code[i + 1] === PCD.DROP))
  .length;

test("the starts are off the lanes, each lane's spots apart, the far one's past the cull", () => {
  const things = buildSeedMap().things;
  assert.equal(things.length, 4);
  for (const s of things) {
    assert.deepEqual([s.angle, s.y], [90, START_Y]);
    assert.equal(laneOf(s), null);
    for (const lane of LANES)
      for (const x of SPOT_XS) {
        const away = Math.hypot(x - s.x, lane.y - s.y);
        assert.ok(lane === GONEFAR ? away > CULL_DIST + 256 : away < 1024, lane.name);
      }
  }
  for (let k = 1; k < SPOT_XS.length; k++) assert.ok(SPOT_XS[k] - SPOT_XS[k - 1] > 2 * 16);
  const ys = LANES.map((l) => l.y).sort((a, b) => a - b);
  for (let k = 1; k < ys.length; k++) assert.ok(ys[k] - ys[k - 1] >= 2 * LANE_BAND);
  assert.deepEqual(LANES.map((l) => [l.name, l.script, l.hold]), [["seed", 1, 0],
    ["seen", 2, HOLD_TICS], ["goneseed", 3, 0], ["goneseen", 4, HOLD_TICS],
    ["gonefar", 5, HOLD_TICS]]);
  for (let k = 1; k < LANES.length; k++)
    assert.ok(LANES[k].tid - LANES[k - 1].tid >= SPOT_XS.length, "the lanes' tids apart");
  assert.ok(buildSeedPk3().toString("latin1").includes("decorate.txt"));
});

test("the imp stands still, and its Death starts with the zero-tic head markers", () => {
  const imp = section(IMP, GONE[0]);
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

test("a monster and a decoration die in the head markers' states alone", () => {
  for (const [cls, next] of [[GONE[0], GONE[1]], [GONE[1], HEAD]]) {
    const death = section(cls, next).split("Death:\n")[1].split("\n").map((l) => l.trim());
    assert.ok(death.slice(0, HEADS).every((l) => l.startsWith(`TNT1 A 0 A_SpawnItemEx("${HEAD}"`)));
    assert.equal(death[HEADS], "Stop");
    assert.match(section(cls, next), /Health 10/);
  }
  assert.match(section(GONE[0], GONE[1]), /Monster/);
  assert.match(section(GONE[1], HEAD), /\+SHOOTABLE[\s\S]*BAR1 A -1\n  Death:/);
  assert.deepEqual(SPOT_XS.map((_, k) => classAt(GONESEED, k)), [...GONE, ...GONE]);
  assert.deepEqual(SPOT_XS.map((_, k) => classAt(SEEN, k)), SPOT_XS.map(() => IMP));
  assert.equal(spawnAt(GONESEEN, 1)[1], STRINGS.indexOf(GONE[1]));
});

test("an imp is spawned at its lane's spot, and killed by its health", () => {
  assert.deepEqual(spawnAt(SEEN, 1), [PCD.PUSHNUMBER, STRINGS.indexOf(IMP), PCD.PUSHNUMBER,
    SPOT_XS[1] * 65536, PCD.PUSHNUMBER, SEEN.y * 65536, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER,
    SEEN.tid + 1, PCD.PUSHNUMBER, 64, PCD_SPAWN, PCD.DROP]);
  assert.deepEqual(killAt(SEEN, 1), callSpecial(SPECIAL.Thing_Destroy, [SEEN.tid + 1, 0]));
  assert.deepEqual(STRINGS, [IMP, ...GONE]);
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
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), LANES.map((l) => [l.script,
    SCRIPT.CLOSED]));
  assert.deepEqual(SCRIPTS.map((s) => s.code), LANES.map(laneScript));
  assert.ok(READ_TICS > HOLD_TICS + (SPOT_XS.length - 1) * GAP_TICS + 35);
  assert.ok(DEATH_TICS > READ_TICS + 35, "the last death stands past the read");
});

// [Kaori-Chani] Every lane's counts, those of a machine that has it all but for `some`.
const lanesOf = (all, some = {}) => Object.fromEntries(LANES.map((l) => [l.name,
  { deaths: 0, head: 0, tail: 0, left: 0, ...all(l), ...some[l.name] }]));
const N = SPOT_XS.length;
const serverHas = (some, off = 0) => ({ off,
  lanes: lanesOf((l) => ({ deaths: l.gone ? 0 : N }), some) });
const clientHas = (some, off = 0) => ({ off,
  lanes: lanesOf((l) => ({ head: HEADS * N, tail: l.gone ? 0 : N }), some) });

test("a machine's counts are its dead imps, its markers and what a gone lane has left", () => {
  const at = (c, y, sprite) => ({ c, y, sprite });
  const rows = [at(IMP, SEED.y, DEATH_SPRITE), at(IMP, SEEN.y + 10, "TROOA"), at(HEAD, SEED.y),
    at(HEAD, SEEN.y - 10), at(TAIL, SEEN.y), at(TAIL, 0), at("Other", SEED.y), at(GONE[0], 0),
    at(GONE[1], GONESEEN.y), at(HEAD, GONESEED.y)];
  assert.deepEqual(deathCounts(rows), { off: 1, lanes: lanesOf(() => ({}), {
    seed: { deaths: 1, head: 1 }, seen: { head: 1, tail: 1 }, goneseed: { head: 1 },
    goneseen: { left: 1 } }) });
  assert.deepEqual(deathCounts(undefined).lanes, lanesOf(() => ({})));
});

test("the server must kill every actor in each lane, keep the imps and make no marker", () => {
  assert.deepEqual(serverFaults(serverHas()), []);
  assert.match(serverFaults(serverHas({ seen: { deaths: N - 1 } }))[0], /seen lane holds 3 dead/);
  assert.match(serverFaults(serverHas({ goneseed: { left: 1 } }))[0], /goneseed lane still holds/);
  assert.match(serverFaults(serverHas({}, 2))[0], /made 2 markers/);
  assert.deepEqual(deathsOf(serverHas({ goneseen: { left: 1 } })),
    { seed: N, seen: N, goneseed: N, goneseen: N - 1, gonefar: N });
});

test("a client must show HEADS head markers a death and one tail marker a body, by lane", () => {
  const deaths = deathsOf(serverHas());
  assert.deepEqual(clientFaults(clientHas(), deaths), []);
  assert.deepEqual(clientFaults(clientHas({ seed: { head: 0 } }), deaths),
    [`the seed lane shows 0 ${HEAD}, not the 8 the zero-tic states of its 4 deaths spawn`]);
  assert.match(clientFaults(clientHas({ goneseen: { head: 0 } }), deaths)[0],
    /goneseen lane shows 0 ZxSeedHead, not the 8/);
  assert.match(clientFaults(clientHas({ goneseen: { tail: 1 } }), deaths)[0], /not the 0/);
  assert.match(clientFaults(clientHas({ goneseen: { left: 2 } }), deaths)[0], /still holds 2/);
  assert.match(clientFaults(clientHas({ seen: { tail: 3 } }), deaths)[0],
    /the seen lane shows 3 ZxSeedTail, not the 4/);
  assert.match(clientFaults(clientHas({}, 1), deaths)[0], /1 markers stand off the lanes/);
  assert.equal(countsText(deaths, [["c", clientHas({ seed: { head: 0 } })]]),
    "the server's deaths: seed 4, seen 4, goneseed 4, goneseen 4, gonefar 4; "
    + "head/tail markers: c seed 0/4, seen 8/4, goneseed 8/0, goneseen 8/0, gonefar 8/0");
});

test("the config is level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap3"]);
  assert.deepEqual(CONFIGS[0].serverCvars, { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 });
  for (const c of CONFIGS) assert.deepEqual([c.players, c.observers], [1, 1]);
});
