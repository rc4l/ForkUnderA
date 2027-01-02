import { test } from "node:test";
import assert from "node:assert/strict";
import { backward, buildPlacesPk3, DEST, END_X, JUDGES, judgePlace, LINE_X, PIN, PLACES, PORTAL_OUT, PORTAL_X, RADIUS, SCRIPTS, unfolded } from "../scenarios/owneyeplaces.mjs";

const frames = (n, f) => Array.from({ length: n }, (_, i) => ({ us: i * 5000, x: 0, y: 512, z: 41, a0z: 0, ...f(i) }));

test("the lift fails an eye that sways over it and one that never rode", () => {
  const ride = (sway) => frames(400, (i) => ({ z: 41 + (i % 200) / 2 + (i % 2) * sway, a0z: (i % 200) / 2 }));
  assert.deepEqual(JUDGES.lift(ride(0)).faults, []);
  assert.match(JUDGES.lift(ride(12)).faults[0], /swayed/);
  assert.match(JUDGES.lift(frames(50, () => ({}))).faults[0], /not 96/);
});

test("a jump fails on a frame between its sides, past its line or with no arrival", () => {
  const good = frames(100, (i) => ({ x: i < 50 ? LINE_X - 100 + i : DEST[0] + i }));
  assert.deepEqual(JUDGES.jump(good).faults, []);
  assert.match(JUDGES.jump([...good, { x: 9000 }]).faults[0], /between/);
  assert.match(JUDGES.jump([...good, { x: LINE_X + 200 }]).faults[0], /past the line/);
  assert.match(JUDGES.jump(good.slice(0, 50)).faults[0], /nobody/);
});

test("a pinned eye off its pin fails, and one pinned every other tic is held to inline", () => {
  const at = (off) => frames(600, () => ({ x: PIN[0] + off, y: PIN[1] }));
  assert.deepEqual(JUDGES.pin(at(0)).faults, []);
  assert.match(JUDGES.pin(at(11)).faults[0], /11\.00 units off/);
  const place = PLACES.find((p) => p.name === "pinned every other tic");
  assert.deepEqual(judgePlace(place, at(11), at(11)).faults, []);
  assert.equal(judgePlace(place, at(2), at(11)).faults.length, 1);
});

test("a wall passed, a push not taken and a run that went back fail", () => {
  assert.deepEqual(JUDGES.wall(frames(9, () => ({ x: END_X - RADIUS }))).faults, []);
  assert.equal(JUDGES.wall(frames(9, () => ({ x: END_X - RADIUS + 3 }))).faults.length, 1);
  assert.deepEqual(JUDGES.push(frames(200, (i) => ({ x: i }))).faults, []);
  assert.match(JUDGES.push(frames(200, () => ({}))).faults[0], /pushed the eye 0/);
  assert.deepEqual(JUDGES.onward(frames(500, (i) => ({ x: 2 * i }))).faults, []);
  assert.match(JUDGES.onward(frames(500, (i) => ({ x: 2 * i - (i === 300 ? 9 : 0) }))).faults[0], /1 frames went back/);
  assert.deepEqual(backward([{ x: 0 }, { x: 1 }]), { n: 0, worst: 0 });
});

test("a portal fails on a frame past its line, behind its far one, going back or with what is carried left behind", () => {
  const ahead = (r) => ({ ...r, a1x: r.x + 48 * Math.cos(r.yaw * Math.PI / 180), a1y: r.y + 48 * Math.sin(r.yaw * Math.PI / 180), a2x: r.x + 48 * Math.cos(r.yaw * Math.PI / 180), a2y: r.y + 48 * Math.sin(r.yaw * Math.PI / 180) });
  const good = frames(200, (i) => ahead(i < 100 ? { x: PORTAL_X - 100 + i, y: 512, yaw: 0 } : { x: PORTAL_OUT[0], y: PORTAL_OUT[1] + i - 100, yaw: 90 }));
  assert.deepEqual(JUDGES.portal(good).faults, []);
  assert.match(JUDGES.portal(good.slice(0, 50)).faults[0], /50 and 0 frames/);
  assert.match(JUDGES.portal([...good, ahead({ x: PORTAL_X + 9, y: 512, yaw: 0 })]).faults[0], /1 frames past the line/);
  assert.match(JUDGES.portal([...good, ahead({ x: PORTAL_OUT[0], y: PORTAL_OUT[1] - 9, yaw: 90 })]).faults[0], /1 behind the far one/);
  assert.match(JUDGES.portal(good.map((r, i) => (i === 150 ? ahead({ ...r, y: r.y - 9 }) : r))).faults[0], /1 frames went back/);
  assert.match(JUDGES.portal(good.map((r) => ({ ...r, a2x: r.a2x + 19 }))).faults[0], /19\.00 units off/);
});

test("every place has its judge and every script is run by one, and the map builds", () => {
  for (const p of PLACES) assert.equal(typeof JUDGES[p.judge], "function");
  assert.deepEqual(PLACES.map((p) => p.script).filter(Boolean).sort(), Object.values(SCRIPTS));
  assert.ok(buildPlacesPk3().length > 1000);
});

test("a frame is told on one floor either side of the portal, each thing by its own side", () => {
  const near = { x: PORTAL_X - 20, y: 512, yaw: 0, a1x: PORTAL_OUT[0], a1y: PORTAL_OUT[1] + 28, a2x: PORTAL_X + 28, a2y: 512 };
  const far = { x: PORTAL_OUT[0] - 5, y: PORTAL_OUT[1] + 10, yaw: 90, a1x: PORTAL_OUT[0], a1y: PORTAL_OUT[1] + 58, a2x: PORTAL_X + 58, a2y: 512 };
  assert.deepEqual(unfolded(near), { ...near, a1x: PORTAL_X + 28, a1y: 512 });
  assert.deepEqual(unfolded(far), { x: PORTAL_X + 10, y: 517, yaw: 0, a1x: PORTAL_X + 58, a1y: 512, a2x: PORTAL_X + 58, a2y: 512 });
});
