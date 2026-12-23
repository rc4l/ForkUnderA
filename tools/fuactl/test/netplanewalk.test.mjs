// [Kaori-Chani] netplanewalk's map, scripts, the extrap clamps line's walks and the verdict over
// the alternating phases.
import { test } from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER_ED, ROCKET_RADIUS, SPEED, FIRE_HEIGHT, HALL_X, HALL_Y, GUNNER_X, LANES,
  LIFT_LANE, LIFT_TAG, LIFT_X, LIFT_LENGTH, LIFT_HALF, LIFT_HEIGHT, SIDE_X, SIDE_LIFT_TAG,
  CRUSH_TAG, LIFT_SPEED, LIFT_WAIT, CRUSH_SPEED, PHASES, SHARE, DECORATE, SCRIPTS, CONFIGS,
  buildPlaneWalkMap, buildPlaneWalkPk3, readWalks, judgeWalks }
  from "../scenarios/netplanewalk.mjs";

// [Kaori-Chani] The line as this commit prints it, its walks and traced as given.
const line = (walks, perTic, traced = 900) => "[snap] extrap clamps: 0 wall, 0 ceiling (frames) "
  + `| 120 wall traces | 4000 box plane reads, 12.0 a frame, 40 the worst | ${walks} walks for a `
  + `moved plane, ${perTic} a tic, 3 spared by their boxes | ${traced} traced: 30 sweeps, 10 `
  + "reused (25%, 1 units)";
// [Kaori-Chani] The line as the parent printed it, with nothing spared.
const PARENT = "[snap] extrap clamps: 0 wall, 0 ceiling (frames) | 120 wall traces | 4000 box "
  + "plane reads, 12.0 a frame, 40 the worst | 700 walks for a moved plane, 10.00 a tic | 900 "
  + "traced: 30 sweeps, 10 reused (25%, 1 units)";

test("a gunner faces east on each lane, the lift lies under one, and the room apart is past them",
  () => {
    const m = buildPlaneWalkMap();
    const gunners = m.things.filter((t) => t.type === GUNNER_ED);
    assert.deepEqual(gunners.map((t) => [t.x, t.y, t.angle]), LANES.map((y) => [GUNNER_X, y, 0]));
    const [start] = m.things.filter((t) => t.type === 1);
    assert.ok(LANES.every((y) => Math.abs(start.y - y) > 32));
    const lift = m.sectors.findIndex((s) => s.id === LIFT_TAG);
    assert.equal(m.sectors[lift].heightfloor, LIFT_HEIGHT);
    const ys = m.lines.filter((l) => m.sides[l.sidefront].sector === lift)
      .flatMap((l) => [m.vertices[l.v1].y, m.vertices[l.v2].y]);
    assert.deepEqual([Math.min(...ys), Math.max(...ys)],
      [LANES[LIFT_LANE] - LIFT_HALF, LANES[LIFT_LANE] + LIFT_HALF]);
    assert.ok(FIRE_HEIGHT > LIFT_HEIGHT + 8);
    assert.ok(LIFT_X + LIFT_LENGTH < HALL_X);
    assert.ok(SIDE_X - HALL_X > 4 * SPEED + 2 * ROCKET_RADIUS);
    for (const tag of [SIDE_LIFT_TAG, CRUSH_TAG]) assert.ok(m.sectors.some((s) => s.id === tag));
    assert.ok(HALL_Y > LANES[LANES.length - 1]);
    assert.ok(buildPlaneWalkPk3().toString("latin1").includes("decorate.txt"));
  });

test("the gunners loop their shot, and the script starts both lifts and the crusher", () => {
  assert.match(DECORATE,
    /A_SpawnProjectile\("ZxLaneRocket", 128, 0, 0, CMF_AIMDIRECTION\)\n\s*Loop/);
  const code = SCRIPTS[0].code;
  const has = (special, args) => {
    const at = code.indexOf(special);
    return at >= 0 && args.every((a) => code.includes(a));
  };
  assert.ok(has(SPECIAL.Plat_PerpetualRaise, [LIFT_TAG, SIDE_LIFT_TAG, LIFT_SPEED, LIFT_WAIT]));
  assert.ok(has(SPECIAL.Ceiling_CrushAndRaise, [CRUSH_TAG, CRUSH_SPEED]));
  assert.equal(SPECIAL.Ceiling_CrushAndRaise, 42);
  assert.equal(code[code.length - 1], PCD.TERMINATE);
  assert.equal(CONFIGS[0].serverCvars.fua_snap_nolegacy, 3);
});

test("the newest line's walks, mean a tic and traced are read, the parent's line too", () => {
  assert.deepEqual(readWalks(`${line(10, "0.50")}\n${line(40, "2.00", 800)}\n`),
    { walks: 40, perTic: 2, traced: 800 });
  assert.deepEqual(readWalks(PARENT), { walks: 700, perTic: 10, traced: 900 });
  assert.equal(readWalks("[snap] ghostframe: 98 mirrors"), null);
});

const phases = (off, on) => PHASES.map((local) => ({ local,
  walks: readWalks(local ? line(30, on) : line(700, off)) }));

test("walks a tic under a quarter with the boxes pass, the parent's equal ones fail", () => {
  assert.equal(judgeWalks("x", phases("10.00", "0.80")).failed, 0);
  const parent = judgeWalks("x", PHASES.map((local) => ({ local, walks: readWalks(PARENT) })));
  assert.equal(parent.failed, 1);
  assert.match(parent.line, new RegExp(`not under ${SHARE} of 10\\.00 without`));
  assert.equal(judgeWalks("x", phases("10.00", "2.50")).failed, 1);
});

test("a phase with no line, no traced missile or no walk is a fault", () => {
  const p = phases("10.00", "0.80");
  p[0].walks = null;
  assert.match(judgeWalks("x", p).line,
    /phase 1 \(fua_csnap_planelocal 0\): no extrap clamps line/);
  const q = phases("10.00", "0.80");
  q[1].walks = readWalks(line(0, "0.00", 0));
  assert.match(judgeWalks("x", q).line, /phase 2 \(fua_csnap_planelocal 1\): no missile traced/);
  const r = phases("10.00", "0.80");
  r[1].walks = readWalks(line(0, "0.00"));
  assert.match(judgeWalks("x", r).line, /lane over the lift was never read again/);
  const s = phases("10.00", "0.80");
  s[0].walks = readWalks(line(0, "0.00"));
  assert.match(judgeWalks("x", s).line, /no plane moved near a trace/);
  assert.match(judgeWalks("x", []).line, /no phases read/);
});
