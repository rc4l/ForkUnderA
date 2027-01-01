import { test } from "node:test";
import assert from "node:assert/strict";
import { STOPS, parseTrain, judgeRide, judgeView, judgeLinks, judgePictures, mostOf } from "../scenarios/leveledittrain.mjs";
import { buildTrain, trainPk3, CAR } from "../fixtures/leveledit/train.mjs";

const riders = [0, 50, 51, 52, 53].map((tid) => ({ tid, car: 1, u: tid, v: 0, z: 0 }));
const stand = (stop) => ({ stops: 1, station: stop.i, speed: 0, refused: 0, length: 9000, x: stop.x, y: stop.y, angle: 0, riders });
const stands = [...STOPS, STOPS[0]].map(stand);
const run = { ...stands[0], speed: 14 };

test("what the train says is read whole", () => {
  const said = "TRAIN stops 2 at 6 speed 13.875 refused 0 length 9120.5 car 1074 2200 0.5\nTRAIN rider 50 car 0 50 1.52588e-05 0\nTRAIN rider 0 car 1 -10 8 0\n";
  assert.deepEqual(parseTrain(said), { stops: 2, station: 6, speed: 13.875, refused: 0, length: 9120.5, x: 1074, y: 2200, angle: 0.5,
    riders: [{ tid: 50, car: 0, u: 50, v: 1.52588e-05, z: 0 }, { tid: 0, car: 1, u: -10, v: 8, z: 0 }] });
  assert.equal(parseTrain(undefined), null);
});

test("a ride is judged on its stops, its speed, its fit and its riders", () => {
  assert.deepEqual(judgeRide(stands, [run]), []);
  assert.match(judgeRide([...stands.slice(1), { ...stands[0], x: stands[0].x + 1 }], [run]).join(), /stood 1.000 from stop/);
  assert.match(judgeRide([...stands.slice(1), { ...stands[0], station: 1 }], [run]).join(), /nowhere near/);
  assert.match(judgeRide(stands.slice(0, 1), [run]).join(), /it stood at stops/);
  assert.match(judgeRide(stands, [{ ...run, speed: 9 }]).join(), /fastest was 9/);
  assert.match(judgeRide(stands, [{ ...run, refused: 3 }]).join(), /3 moves did not fit/);
  assert.match(judgeRide(stands, [{ ...run, riders: riders.map((r) => ({ ...r, u: r.u + 3 })) }]).join(), /the player went 3.0 units/);
  assert.match(judgeRide(stands, [{ ...run, riders: riders.map((r) => (r.tid === 51 ? { ...r, car: 2 } : r)) }]).join(), /passenger 51 went out of their car/);
});

test("a view that eases after the car is told from one that steps with it", () => {
  const trace = (steps) => ["us,x,y", ...steps.reduce((rows, d) => [...rows, [0, rows.at(-1)[1] + d, 0]], [[0, 0, 0]]).map((r) => r.join(","))].join("\n");
  assert.deepEqual(judgeView(trace(Array(12).fill([0, 14]).flat())), []);
  assert.match(judgeView(trace(Array(12).fill([7, 14]).flat())).join(), /part of a tic's way in 12 frames/);
  assert.deepEqual(judgeView(trace([...Array(12).fill([0, 14]).flat(), 0, 13.4])), []);
  assert.match(judgeView(trace([...Array(12).fill([0, 14]).flat(), 13.3, 0.7])).join(), /part of a tic's way in 1 frames/);
  assert.match(judgeView(trace([0, 0, 0])).join(), /in only 0 of/);
  assert.match(judgeView("us,deg\n0,0").join(), /no x and y/);
});

test("a surface drawn under a number no longer its own is a fault, and a ride where none got another number proves nothing", () => {
  const said = 'x [{"name":"gpu/late_links","max":7}] y';
  assert.equal(mostOf(said, "gpu/late_links"), 7);
  assert.equal(mostOf(said, "levelmesh/repaint_link"), 0);
  assert.deepEqual(judgeLinks(900, 0), []);
  assert.match(judgeLinks(900, 7).join(), /^7 surfaces/);
  assert.match(judgeLinks(0, 0).join(), /nothing was tried/);
});

test("a car's walls that went along are held to baked ones", () => {
  assert.deepEqual(judgePictures([{ name: "in a bend", diff: 0.4 }]), []);
  assert.deepEqual(judgePictures([{ name: "in a bend", diff: 9 }, { name: "on a straight", diff: null }]), ["the picture in a bend differs from a baked one by 9.0 in a block", "no picture on a straight"]);
});

test("the map closes every sector and has a car's walls all inside its sill", () => {
  const m = buildTrain(), ends = new Map();
  const count = (sector, v, d) => ends.set(`${sector} ${v}`, (ends.get(`${sector} ${v}`) ?? 0) + d);
  for (const l of m.lines) {
    count(m.sides[l.sidefront].sector, l.v1, 1); count(m.sides[l.sidefront].sector, l.v2, -1);
    if (l.sideback !== undefined) { count(m.sides[l.sideback].sector, l.v2, 1); count(m.sides[l.sideback].sector, l.v1, -1); }
  }
  assert.deepEqual([...ends].filter(([, n]) => n !== 0), []);
  for (let car = 0; car < 3; car++) assert.equal(m.sectors.filter((s) => s.id === CAR.tag + car).length, 1);
  assert.equal(m.lines.filter((l) => l.id >= CAR.door && l.id < CAR.door + 6).length, 6);
  assert.ok(trainPk3().includes("acs/train.o"));
  assert.ok(buildTrain({ passengers: false }).things.length < m.things.length);
});

test("every wall is wound with its sector on its right, pillars too", () => {
  const m = buildTrain(), rims = m.sectors.map(() => []);
  const at = (v) => [m.vertices[v].x, m.vertices[v].y];
  const sides = m.lines.flatMap((l) => [[l.sidefront, at(l.v1), at(l.v2)], ...(l.sideback === undefined ? [] : [[l.sideback, at(l.v2), at(l.v1)]])]).map(([side, a, b]) => [m.sides[side].sector, a, b]);
  for (const [sector, a, b] of sides) rims[sector].push([a, b]);
  const turns = (rim, [x, y]) => Math.round(rim.reduce((sum, [a, b]) => {
    const u = [a[0] - x, a[1] - y], v = [b[0] - x, b[1] - y];
    return sum + Math.atan2(u[0] * v[1] - u[1] * v[0], u[0] * v[0] + u[1] * v[1]);
  }, 0) / (2 * Math.PI));
  const wrong = sides.filter(([sector, a, b]) => {
    const long = Math.hypot(b[0] - a[0], b[1] - a[1]);
    return turns(rims[sector], [(a[0] + b[0]) / 2 + (b[1] - a[1]) / long / 4, (a[1] + b[1]) / 2 - (b[0] - a[0]) / long / 4]) !== -1;
  });
  assert.deepEqual(wrong, []);
});
