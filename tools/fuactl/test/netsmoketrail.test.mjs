// [Kaori-Chani] The smoke trail scenario: its three lanes' gunners and rockets, the standing spots,
// the replacement smoke, its configs, and the judges of a lane's flights, a machine's smoke, the
// flipped spots and the saving.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, ACSF, callFunc } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER_TID, VOLLEY, SMOKE, STOCK_SMOKE, MF_MISSILE, RF_INVISIBLE, SMOKE_LIFE, CUT_TICS,
  LANES, SPOTS, GUNNER_X, WALL_X, PATH_SLACK, CUT_X, CUT_SLACK, WAIT_TICS, CHIMNEY_SMOKE,
  DECORATE, SCRIPTS, CONFIGS, CLIENT_CVARS, buildSmokeMap, buildSmokePk3, laneOf, spotOf, flights,
  expectedSmoke, netIdSmoke, smokeCounts, serverFaults, clientSmokeFaults, marginsText, savingText,
  judgedPlaces, flightTics, FLIPPED, FLAG, STRINGS, READ_TICS, WOKEN_SMOKE, HUSHED_SMOKE,
  flipFaults, flipText } from "../scenarios/netsmoketrail.mjs";

const lane = (name) => LANES.find((l) => l.name === name);
const spot = (name) => SPOTS.find((s) => s.name === name);
const zero = () => ({ own: 0, child: 0, cut: 0, chimney: 0, woken: 0, hushed: 0 });

test("each lane's gunner stands dormant at the west end facing the wall, the starts off the lines",
  () => {
    const things = buildSmokeMap().things;
    for (const l of LANES) {
      const [gunner] = things.filter((t) => t.type === l.ed);
      assert.deepEqual([gunner.x, gunner.y, gunner.angle, gunner.id, gunner.dormant],
        [GUNNER_X, l.y, 0, GUNNER_TID, true]);
    }
    const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
    assert.equal(starts.length, 4);
    for (const s of starts)
      for (const l of LANES) assert.ok(Math.abs(s.y - l.y) > 64, "a start stands off a line");
    assert.ok(buildSmokePk3().toString("latin1").includes("decorate.txt"));
  });

test("the standing actors stand at their spots, off every lane, the flipped ones tagged", () => {
  const things = buildSmokeMap().things;
  for (const s of SPOTS) {
    const [thing] = things.filter((t) => t.type === s.ed);
    assert.deepEqual([thing.x, thing.y, thing.id], [...s.at, s.tid]);
    assert.equal(laneOf({ x: s.at[0], y: s.at[1] }), undefined);
    assert.ok(DECORATE.includes(`Actor ${s.cls} ${s.ed}`));
  }
  assert.ok(/Actor ZxChimney 20474\s*\{[^}]*\+ROCKETTRAIL/.test(DECORATE));
  assert.ok(!/Actor ZxChimney 20474\s*\{[^}]*(NOINTERACTION|Projectile|MISSILE)/.test(DECORATE));
  assert.ok(/Actor ZxQuiet 20475\s*\{[^}]*\+NOINTERACTION\s*\+ROCKETTRAIL/.test(DECORATE));
  assert.ok(/Actor ZxWoken 20476\s*\{[^}]*\+NOINTERACTION\s*\+ROCKETTRAIL/.test(DECORATE));
  assert.ok(/Actor ZxHushed 20477\s*\{[^}]*\+ROCKETTRAIL/.test(DECORATE));
  assert.ok(!/Actor ZxHushed 20477\s*\{[^}]*NOINTERACTION/.test(DECORATE));
  assert.deepEqual(FLIPPED.map((s) => [s.name, s.flip]), [["woken", 0], ["hushed", 1]]);
  for (const a of SPOTS) for (const b of SPOTS)
    if (a !== b) assert.ok(Math.hypot(a.at[0] - b.at[0], a.at[1] - b.at[1]) > 2 * PATH_SLACK);
});

test("each gunner fires its own rocket's volley, and the three rockets are the lanes'", () => {
  for (const l of LANES) {
    assert.ok(DECORATE.includes(`Actor ${l.gunner} ${l.ed}`));
    const shot = `A_SpawnProjectile("${l.rocket}", 32, 0, 0, CMF_AIMDIRECTION)`;
    assert.equal(DECORATE.split(shot).length - 1, VOLLEY);
  }
  assert.ok(/Actor ZxSmokeRocket\s*\{[^}]*\+ROCKETTRAIL/.test(DECORATE));
  assert.ok(DECORATE.includes("Actor ZxChildRocket : Rocket {}"));
  assert.ok(DECORATE.includes("Actor ZxCutRocket : ZxSmokeRocket"));
  const cut = `TNT1 A ${CUT_TICS}\n    TNT1 A 0 A_ChangeFlag("ROCKETTRAIL", false)`;
  assert.ok(DECORATE.includes(cut));
  assert.equal(lane("cut").cut, CUT_TICS);
  assert.ok(!lane("own").cut && !lane("child").cut);
});

test("the smoke is a standing replacement of stock's, and the wait is one puff's life", () => {
  assert.ok(DECORATE.includes(`Actor ${SMOKE} replaces ${STOCK_SMOKE}`));
  assert.ok(DECORATE.includes(`RSMK A ${SMOKE_LIFE}`));
  assert.equal(WAIT_TICS, SMOKE_LIFE);
  assert.equal(CHIMNEY_SMOKE, 43);
});

test("a puked script wakes every gunner, clears the woken's NOINTERACTION and sets the hushed's",
  () => {
    assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
    assert.deepEqual(STRINGS, [FLAG]);
    assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1,
      SPECIAL.Thing_Activate, ...callFunc(ACSF.SetActorFlag, [25, 0, 0]), PCD.DROP,
      ...callFunc(ACSF.SetActorFlag, [26, 0, 1]), PCD.DROP, PCD.TERMINATE]);
  });

test("the configs are legacy, then level 3, the clients at cl_rockettrails 2", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
  for (const c of CONFIGS) assert.deepEqual(c.clientCvars, CLIENT_CVARS);
  assert.deepEqual(CLIENT_CVARS, { cl_rockettrails: 2 });
});

test("laneOf and spotOf take the lines and the spots, with the slack", () => {
  assert.equal(laneOf({ x: GUNNER_X + 40, y: lane("child").y }), lane("child"));
  assert.equal(laneOf({ x: WALL_X + PATH_SLACK, y: lane("cut").y - PATH_SLACK }), lane("cut"));
  assert.equal(laneOf({ x: WALL_X + PATH_SLACK + 1, y: lane("own").y }), undefined);
  assert.equal(laneOf({ x: 600, y: lane("own").y + PATH_SLACK + 1 }), undefined);
  const [cx, cy] = spot("chimney").at;
  assert.equal(spotOf({ x: cx + PATH_SLACK, y: cy - PATH_SLACK }), spot("chimney"));
  assert.equal(spotOf({ x: cx + PATH_SLACK + 1, y: cy }), undefined);
});

test("flights keep each lane's missiles by net id, first and last tic read as one", () => {
  const own = lane("own").rocket, cut = lane("cut").rocket;
  const reads = [
    { tic: 10, rows: [{ c: own, netid: 5, fl: MF_MISSILE }, { c: cut, netid: 6, fl: MF_MISSILE }] },
    { tic: 11, rows: [{ c: own, netid: 5, fl: MF_MISSILE | 1 }, { c: cut, netid: 6, fl: 0 }] },
    { tic: 13, rows: [{ c: own, netid: 5, fl: MF_MISSILE }, { c: own, netid: 0, fl: MF_MISSILE },
      { c: SMOKE, netid: 9, fl: MF_MISSILE }] },
  ];
  const byLane = flights(reads);
  assert.deepEqual([...byLane.own.entries()], [[5, { first: 10, last: 13 }]]);
  assert.deepEqual([...byLane.cut.entries()], [[6, { first: 10, last: 10 }]]);
  assert.equal(byLane.child.size, 0);
});

test("expectedSmoke runs stock's cadence over the map's flight, a cut lane only to its cut", () => {
  // [Kaori-Chani] Spawned 10 past the gunner, 82 moves to the wall and the 83rd hits it.
  assert.equal(flightTics(), 83);
  assert.equal(expectedSmoke(lane("own")), VOLLEY * 20);
  assert.equal(expectedSmoke(lane("child")), VOLLEY * 20);
  assert.equal(expectedSmoke(lane("cut")), VOLLEY * Math.floor(CUT_TICS / 4));
});

test("netIdSmoke gives the peak and each coming of a net id'd puff, by the pick", () => {
  const reads = [
    { rows: [{ c: SMOKE, netid: 1 }, { c: SMOKE, netid: 2, mirror: 1 }, { c: SMOKE, netid: 0 }] },
    { rows: [{ c: SMOKE, netid: 1 }, { c: SMOKE, netid: 3 }, { c: "ZxSmokeRocket", netid: 4 }] },
    { rows: [{ c: SMOKE, netid: 3 }] },
    { rows: [{ c: SMOKE, netid: 1 }, { c: SMOKE, netid: 3 }] },
  ];
  assert.deepEqual(netIdSmoke(reads, (r) => !r.mirror), { peak: 2, total: 3 });
  assert.deepEqual(netIdSmoke(reads, (r) => r.mirror), { peak: 1, total: 1 });
  assert.deepEqual(netIdSmoke([], () => true), { peak: 0, total: 0 });
});

test("smokeCounts sorts own smoke by place, and counts quiet, hidden, off, stock, past the cut and "
  + "mirrors", () => {
  const y = (name) => lane(name).y;
  const [cx, cy] = spot("chimney").at, [qx, qy] = spot("quiet").at;
  const [wx, wy] = spot("woken").at, [hx, hy] = spot("hushed").at;
  const rows = [
    { c: SMOKE, x: 300, y: y("own"), rf: 0 }, { c: SMOKE, x: 900, y: y("child"), rf: 0 },
    { c: SMOKE, x: 400, y: y("cut"), rf: 0 },
    { c: SMOKE, x: CUT_X + CUT_SLACK + 1, y: y("cut"), rf: 0 },
    { c: SMOKE, x: cx, y: cy, rf: 0 }, { c: SMOKE, x: cx + 2, y: cy, rf: 0 },
    { c: SMOKE, x: qx, y: qy, rf: 0 }, { c: SMOKE, x: qx, y: qy, rf: 0, mirror: 1 },
    { c: SMOKE, x: wx, y: wy, rf: 0 }, { c: SMOKE, x: hx + 3, y: hy, rf: 0 },
    { c: SMOKE, x: hx, y: hy, rf: 0 }, { c: SMOKE, x: wx, y: wy, rf: RF_INVISIBLE },
    { c: SMOKE, x: 500, y: y("own"), rf: RF_INVISIBLE },
    { c: SMOKE, x: 500, y: 64, rf: 0 },
    { c: SMOKE, x: 600, y: y("own"), rf: RF_INVISIBLE, mirror: 1 },
    { c: STOCK_SMOKE, x: 300, y: y("own"), rf: 0 },
    { c: lane("own").rocket, x: 300, y: y("own"), rf: 0 },
  ];
  assert.deepEqual(smokeCounts(rows), { shown: { own: 1, child: 1, cut: 2, chimney: 2, woken: 1,
    hushed: 2 }, quiet: 2, pastCut: 1, hidden: 2, off: 1, stock: 1, mirrors: 2, hiddenMirrors: 1 });
  assert.deepEqual(smokeCounts(undefined), { shown: zero(), quiet: 0, pastCut: 0, hidden: 0,
    off: 0, stock: 0, mirrors: 0, hiddenMirrors: 0 });
});

test("serverFaults names a volley not flown whole, and smoke at the quiet actor", () => {
  const whole = () => new Map(Array.from({ length: VOLLEY }, (_, i) => [i + 1, {}]));
  const quiet = (n) => ({ quiet: n });
  assert.deepEqual(serverFaults({ own: whole(), child: whole(), cut: whole() }, quiet(0)), []);
  const faults = serverFaults({ own: whole(), child: new Map(), cut: whole() }, quiet(3));
  assert.equal(faults.length, 2);
  assert.match(faults[0], /flew 0 ZxChildRocket, not the volley's 6/);
  assert.match(faults[1], /shows 3 ZxSmoke at the quiet actor/);
});

test("clientSmokeFaults passes the band and fails each fault, a place unjudged left alone", () => {
  const expected = { own: 100, child: 100, cut: 60, chimney: 43 };
  const counts = (over = {}) => ({ shown: { own: 100, child: 86, cut: 68, chimney: 49 }, quiet: 0,
    pastCut: 0, hidden: 0, off: 0, stock: 0, mirrors: 0, hiddenMirrors: 0, ...over });
  assert.deepEqual(clientSmokeFaults(counts(), expected), []);
  const bad = clientSmokeFaults(counts({ shown: { own: 0, child: 84, cut: 70, chimney: 0 },
    quiet: 2, pastCut: 3, hidden: 2, off: 1, stock: 4, mirrors: 90, hiddenMirrors: 90 }),
  expected);
  assert.equal(bad.length, 10);
  assert.match(bad[0], /holds 90 ZxSmoke mirror\(s\), 90 carrying the server's RF_INVISIBLE/);
  assert.match(bad[1], /shows 4 RocketSmokeTrail, not the replacement/);
  assert.match(bad[2], /2 of its own ZxSmoke are hidden/);
  assert.match(bad[3], /1 of its own ZxSmoke stand off every lane and spot/);
  assert.match(bad[4], /shows 2 ZxSmoke at the quiet actor/);
  assert.match(bad[5], /the own lane shows 0 .* within 15% of 100/);
  assert.match(bad[6], /the child lane shows 84/);
  assert.match(bad[7], /the cut lane shows 70/);
  assert.match(bad[8], /the cut lane shows 3 of its own ZxSmoke past the cut/);
  assert.match(bad[9], /the chimney spot shows 0 of its own ZxSmoke, not within 15% of 43/);
  const legacy = clientSmokeFaults(counts({ shown: { own: 100, child: 100, cut: 400, chimney: 43 },
    pastCut: 50 }), expected, judgedPlaces(false));
  assert.deepEqual(legacy, []);
});

test("the woken's smoke is from the wake, and the hushed's what is left from a life before",
  () => {
    assert.equal(READ_TICS, 140);
    assert.equal(WOKEN_SMOKE, 35);
    assert.equal(HUSHED_SMOKE, 9);
  });

test("flipFaults passes the woken from half and the hushed to twice, and fails past each", () => {
  assert.deepEqual(flipFaults({ woken: 18, hushed: 18 }), []);
  assert.deepEqual(flipFaults({ woken: 40, hushed: 0 }), []);
  const bad = flipFaults({ woken: 17, hushed: 19 });
  assert.equal(bad.length, 2);
  assert.match(bad[0], /the woken spot shows 17 of its own ZxSmoke, under half the 35 .* clear of/);
  assert.match(bad[1], /the hushed spot shows 19 of its own ZxSmoke, over twice the 9 .* set of/);
});

test("flipText gives each client's smoke at the flipped spots", () => {
  assert.equal(flipText([["a", { shown: { woken: 33, hushed: 8 } }],
    ["b", { shown: { woken: 34, hushed: 7 } }]]),
  "the flipped spots against woken 35, hushed 9: a woken 33, hushed 8; b woken 34, hushed 7");
});

test("judgedPlaces leaves the cut lane to the snapshot, the chimney judged in both", () => {
  assert.deepEqual(judgedPlaces(true), ["own", "child", "cut", "chimney"]);
  assert.deepEqual(judgedPlaces(false), ["own", "child", "chimney"]);
});

test("marginsText gives each client's judged places and their share off what each makes", () => {
  const c = { shown: { own: 98, child: 100, cut: 61, chimney: 43 } };
  const expected = { own: 100, child: 100, cut: 60, chimney: 43 };
  assert.equal(marginsText([["the player's client", c]], expected),
    "the player's client own 98 (-2.0%), child 100 (+0.0%), cut 61 (+1.7%), chimney 43 (+0.0%)");
  assert.equal(marginsText([["a", c], ["b", c]], expected, ["own"]),
    "a own 98 (-2.0%); b own 98 (-2.0%)");
});

test("savingText gives the server's net id'd smoke and each client's mirrors received", () => {
  assert.equal(savingText({ peak: 50, total: 160 }, [["a", 150], ["b", 148]]),
    "the server's ZxSmoke with a net id: peak 50, 160 spawned; ZxSmoke mirrors received: a 150, "
    + "b 148");
});
