// [Kaori-Chani] The far spawner scenario: its spawners and markers, its configs, and the judge of
// a client's markers.
import test from "node:test";
import assert from "node:assert/strict";
import { SPAWNERS, PERIOD, CULL_NEAR, CULL_FAR, STALL_US, STALL_TICS, SLACK, MIN_MARKS, DECORATE,
  CONFIGS, CLIENT_CVARS, buildFarMap, buildFarPk3, markCounts, markFaults }
  from "../scenarios/netfarspawn.mjs";

const spawner = (name) => SPAWNERS.find((s) => s.name === name);

test("the far spawner stands past the lowered far radius by more than the band, the near one in it",
  () => {
    const things = buildFarMap().things;
    const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
    assert.equal(starts.length, 4);
    for (const s of SPAWNERS) {
      const [thing] = things.filter((t) => t.type === s.ed);
      assert.deepEqual([thing.x, thing.y], s.at);
    }
    for (const st of starts) {
      const d = (s) => Math.hypot(spawner(s).at[0] - st.x, spawner(s).at[1] - st.y);
      assert.ok(d("far") > CULL_FAR + 256 + 1000, "far");
      assert.ok(d("near") < 512, "near");
    }
    assert.ok(buildFarPk3().toString("latin1").includes("decorate.txt"));
  });

test("each spawner spawns its own clientside marker every PERIOD tics", () => {
  for (const s of SPAWNERS) {
    assert.ok(DECORATE.includes(`Actor ${s.cls} ${s.ed}`));
    assert.ok(DECORATE.includes(`CAND A ${PERIOD} A_SpawnItemEx("${s.mark}", 0, 0, 0, 0, 0, 0, `
      + "0, SXF_NOCHECKPOSITION)\n    Loop"));
    assert.ok(new RegExp(`Actor ${s.mark}\\s*\\{\\s*\\+CLIENTSIDEONLY`).test(DECORATE));
  }
  assert.equal(PERIOD, 7);
});

test("the configs are legacy, then level 3, the clients' radii lowered and the stall about 5 tics",
  () => {
    assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
    assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
    for (const c of CONFIGS) assert.deepEqual(c.clientCvars, CLIENT_CVARS);
    assert.deepEqual(CLIENT_CVARS,
      { fua_csnap_cull_near: CULL_NEAR, fua_csnap_cull_far: CULL_FAR });
    assert.equal(STALL_US, 150000);
    assert.equal(MIN_MARKS, Math.floor(STALL_TICS / PERIOD / 2));
  });

test("markCounts counts each spawner's own markers, no mirror among them", () => {
  const rows = [{ c: "ZxNearMark" }, { c: "ZxNearMark" }, { c: "ZxFarMark" },
    { c: "ZxFarMark", mirror: 1 }, { c: "ZxNearSpawner" }];
  assert.deepEqual(markCounts(rows), { near: 2, far: 1 });
  assert.deepEqual(markCounts(undefined), { near: 0, far: 0 });
});

test("markFaults passes far markers within the slack and fails a short window or a far shortfall",
  () => {
    assert.deepEqual(markFaults({ near: 40, far: 40 - SLACK }), []);
    assert.deepEqual(markFaults({ near: MIN_MARKS, far: MIN_MARKS + SLACK }), []);
    const bad = markFaults({ near: MIN_MARKS - 1, far: 0 });
    assert.equal(bad.length, 2);
    assert.match(bad[0], /shows 24 ZxNearMark, under 25, so the window didn't run/);
    assert.match(bad[1], /shows 0 ZxFarMark against 24 ZxNearMark, more than 2 apart, .* lost 24/);
  });
