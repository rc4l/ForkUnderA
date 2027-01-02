import { test } from "node:test";
import assert from "node:assert/strict";
import { EYE, MAPS, ROOM, SHOTS, SIDES, TARGET, VIEWS, aimedPoint, buildAccurateAimPk3, direction, hitscanStart, judgeView, lineMiss, roomDistance, targetDistance } from "../scenarios/accurateaim.mjs";
import { fileText, readPk3 } from "../src/udmf.mjs";

const near = (a, b) => assert.ok(Math.hypot(...a.map((v, i) => v - b[i])) < 1e-6, `${a} is not ${b}`);

// [Doruk-Aksoy] The rows a firing gives when each shot leaves `under` below the eye and is turned to the aimed point, or flies parallel to the view.
function firing(view, { under, turned, solid = false }) {
  const rows = {};
  for (const [cls, { turn, puff }] of Object.entries(SHOTS)) {
    const from = [view.x ?? 512, 512, EYE - under], point = aimedPoint(view, turn, solid), dir = direction(view.angle + turn, view.pitch);
    const way = turned ? point.map((v, i) => v - from[i]) : dir;
    const at = puff ? (turned ? point : point.map((v, i) => v - (i === 2 ? under : 0))) : from;
    rows[cls] = { x: at[0], y: at[1], z: at[2] - (puff ? 0 : 4), hgt: puff ? 1 : 8, vx: way[0], vy: way[1], vz: way[2] };
  }
  return rows;
}

test("the pk3 holds every map, and an item and a class for each shot judged", () => {
  const files = readPk3(buildAccurateAimPk3()), decorate = fileText(files, "decorate.txt");
  for (const map of Object.keys(MAPS)) assert.ok(files.some((f) => f.name === `maps/${map}.wad`), map);
  for (const [cls, { item }] of Object.entries(SHOTS)) assert.ok(decorate.includes(`Actor ${cls}\n`) && decorate.includes(`Actor ${item} :`), cls);
  assert.deepEqual(SIDES.map((s) => s.launchCvars.sv_accuratecrosshair), [1, 0]);
});

test("the aimed point is where the eye's line meets the room or the target", () => {
  near(aimedPoint({ angle: 0, pitch: 0 }, 0, false), [ROOM.x, 512, EYE]);
  near(aimedPoint({ angle: 90, pitch: 0 }, 0, false), [512, ROOM.y, EYE]);
  near(aimedPoint({ angle: 0, pitch: 0 }, 0, true), [512 + TARGET.off - TARGET.radius, 512, EYE]);
  assert.ok(Math.abs(aimedPoint({ angle: 180, pitch: 30 }, 0, false)[2]) < 1e-6);
  assert.equal(roomDistance([512, 512, 41], [0, 0, 1]), ROOM.z - 41);
  assert.equal(targetDistance([512, 512, 41], direction(180, 0)), Infinity);
  assert.equal(targetDistance([512, 512, 41], direction(11.25, 0)), Infinity);
  assert.equal(lineMiss([0, 0, 0], [2, 0, 0], [5, 3, 4]), 5);
});

test("a rail's puff standing short of a monster is judged along the rail's flight", () => {
  const view = VIEWS.MAP02[0], rows = firing(view, { under: 5, turned: true, solid: true });
  const from = hitscanStart("ZXAimRailPuff", view, true), point = aimedPoint(view, 0, true), part = 1 - 10 / 180;
  near(from, [512, 504, 36]);
  near(hitscanStart("ZXAimRailPuff", { angle: 90, pitch: 0 }, false), [520, 512, 36]);
  near(hitscanStart("ZXAimPuff", view, true), [512, 512, EYE]);
  const [x, y, z] = from.map((v, i) => v + (point[i] - v) * part);
  Object.assign(rows.ZXAimRailPuff, { x, y, z });
  assert.deepEqual(judgeView(rows, view, { on: true, solid: true }), []);
});

test("shots turned to the point pass with the setting on, and Doom's pass with it off", () => {
  for (const [map, views] of Object.entries(VIEWS)) for (const view of views) {
    const solid = map === "MAP02";
    assert.deepEqual(judgeView(firing(view, { under: 5, turned: true, solid }), view, { on: true, solid }), [], view.name);
    assert.deepEqual(judgeView(firing(view, { under: 5, turned: false, solid }), view, { on: false, solid }), [], view.name);
  }
});

test("either kind fails under the other setting, and so do a missing shot, a sideways one and a puff on the wrong thing", () => {
  const view = VIEWS.MAP01[0], all = Object.keys(SHOTS).length;
  assert.equal(judgeView(firing(view, { under: 5, turned: false }), view, { on: true }).length, all);
  assert.equal(judgeView(firing(view, { under: 5, turned: true }), view, { on: false }).length, all);
  assert.deepEqual(judgeView({}, view, { on: true }).length, all);
  const close = VIEWS.MAP01.find((v) => v.near), sideways = firing(close, { under: 5, turned: false });
  Object.assign(sideways.ZXAimShot, { vx: 0, vy: 20, vz: 0 });
  assert.match(judgeView(sideways, close, { on: true }).join(), /ZXAimShot flew off sideways/);
  const early = firing(view, { under: 5, turned: true });
  early.ZXAimPuff.x = 692;
  assert.match(judgeView(early, view, { on: true }).join(), /ZXAimPuff stands 332/);
});
