import { test } from "node:test";
import assert from "node:assert/strict";
import { ROOM, LEDGE, WATCHER, EXPECT, PITCH, RECOIL, KEPT_PITCH, DASH_PITCH, buildRoom, buildShotsPk3, sightScript, seen, SIGHT_MARK, mirrored, judgeShots } from "../scenarios/reversegravityshots.mjs";
import { MIRROR } from "../scenarios/reversegravity.mjs";
import { fileText, readPk3 } from "../src/udmf.mjs";

test("the upright room has a raised ledge and a standing watcher; its mirror hangs both from the ceiling", () => {
  const up = buildRoom(false);
  assert.deepEqual(up.sectors.map((s) => [s.heightfloor, s.heightceiling]), [[0, ROOM.height], [LEDGE.height, ROOM.height]]);
  assert.equal(up.things.find((t) => t.id === WATCHER.tid).type, WATCHER.ednum);
  const rev = buildRoom(true);
  assert.deepEqual(rev.sectors.map((s) => [s.heightfloor, s.heightceiling]), [[MIRROR - ROOM.height, MIRROR], [MIRROR - ROOM.height, MIRROR - LEDGE.height]]);
  assert.equal(rev.things.find((t) => t.id === WATCHER.tid).type, WATCHER.hungEdnum);
});

test("the pk3 holds both maps with the sight script and a kit spawning every class judged", () => {
  const files = readPk3(buildShotsPk3());
  for (const map of ["MAP01", "MAP02"]) assert.ok(files.some((f) => f.name === `maps/${map}.wad`), map);
  const decorate = fileText(files, "decorate.txt");
  const kit = decorate.slice(decorate.indexOf("Actor ZXFireKit"));
  for (const cls of Object.keys(EXPECT)) assert.ok(kit.includes(`"${cls}"`), cls);
  assert.ok(Buffer.from(sightScript()).includes(Buffer.from(SIGHT_MARK)));
});

test("the sight line is read out of the log", () => {
  assert.equal(seen(`${SIGHT_MARK}1`), 1);
  assert.equal(seen(`noise\n${SIGHT_MARK}0\n`), 0);
  assert.equal(seen("nothing"), null);
});

// [MGOOOOOO] An upright firing and the reversed one the engine should give, built through mirrored() itself.
function firings() {
  const player = { c: "ZXGravityStepper", player: 0, x: 128, y: 512, z: 0, hgt: 56, vx: 0, vy: 0, vz: 0, angle: 0 };
  const actors = Object.entries(EXPECT).flatMap(([cls, { count }], k) => Array.from({ length: count }, (_, i) =>
    ({ c: cls, x: 140 + k, y: 505 + i, z: 30 + k, hgt: 8, vx: 9, vy: 1.5 + i, vz: -0.75, angle: 7 + k })));
  const pitch = PITCH - RECOIL.set + RECOIL.block;
  const moves = { dash: { tics: 1, vx: 5.4, vy: 2.7, vz: 2, pitch: DASH_PITCH }, aim: { tics: 1, vx: 8.4, vy: 0, vz: 2.8, pitch: DASH_PITCH } };
  const turned = (m) => ({ ...m, vy: -m.vy, vz: -m.vz, pitch: -m.pitch });
  const up = { sight: 1, tics: 1, player, actors, pitch, moves };
  const rev = { sight: 1, tics: 1, player: { ...player, z: MIRROR - 56 }, actors: actors.map((r) => mirrored(r, EXPECT[r.c].how, player.y)), pitch: -pitch, kept: -KEPT_PITCH,
    moves: { dash: turned(moves.dash), aim: turned(moves.aim) } };
  return { up, rev };
}

test("a firing that mirrors as the body says passes", () => {
  const { up, rev } = firings();
  assert.deepEqual(judgeShots(up, rev), []);
});

test("a rolled spawn left unturned, a lost class and a blind eye are each named", () => {
  const { up, rev } = firings();
  const unturned = rev.actors.map((r) => (r.c === "ZXShotA" ? { ...r, y: up.actors.find((a) => a.c === "ZXShotA").y } : r)).filter((r) => r.c !== "ZXMarkD");
  const problems = judgeShots(up, { ...rev, sight: 0, actors: unturned });
  assert.equal(problems.length, 3);
  assert.match(problems[0], /reversed, it did not see the watcher/);
  assert.match(problems[1], /^ZXShotA: y /);
  assert.match(problems[2], /^ZXMarkD: 1 upright and 0 reversed/);
});

test("a recoil taken in the world's frame on a half-turned body, or one that never ran, is named", () => {
  const { up, rev } = firings();
  assert.match(judgeShots(up, { ...rev, pitch: up.pitch - 2 * RECOIL.set })[0], /^reversed, the kit's recoil left the pitch/);
  assert.match(judgeShots({ ...up, pitch: PITCH }, { ...rev, pitch: -PITCH })[0], /^upright, the kit's recoil left the pitch/);
});

test("a kept pitch read back in the frame it was written in, after a flip, is named", () => {
  const { up, rev } = firings();
  assert.match(judgeShots(up, { ...rev, kept: KEPT_PITCH })[0], /^a pitch of 10.1 written flipped read back as 10.1 upright/);
});

test("a move taken in the world's frame on a half-turned body, and a view PitchFromVel left unturned, are named", () => {
  const { up, rev } = firings();
  const stuck = { ...up.moves.dash, vz: 0 };
  const problems = judgeShots(up, { ...rev, moves: { dash: { ...stuck, pitch: up.moves.dash.pitch }, aim: rev.moves.aim } });
  assert.equal(problems.length, 2);
  assert.match(problems[0], /^reversed, the dash left speeds \(5.4, 2.7, 0\), not \(5.4, -2.7, -2\)/);
  assert.match(problems[1], /^reversed, PitchFromVel turned the view/);
  assert.match(judgeShots({ ...up, moves: { ...up.moves, aim: { ...up.moves.aim, vz: 0 } } }, rev)[0], /^upright, the aim left a vertical speed of 0/);
});

test("each way of mirroring turns what it should", () => {
  const r = { x: 10, y: 520, z: 30, hgt: 8, vx: 1, vy: 2, vz: 3, angle: 10 };
  assert.deepEqual(mirrored(r, "roll", 512), { ...r, y: 504, z: MIRROR - 38, vy: -2, vz: -3, angle: 350 });
  assert.deepEqual(mirrored(r, "world", 512), { ...r, z: MIRROR - 38, vz: -3 });
  assert.deepEqual(mirrored(r, "lift", 512), { ...r, z: MIRROR - 38, vz: -3 });
  assert.deepEqual(mirrored(r, "point", 512), { ...r, y: 504, z: MIRROR - 30 });
});
