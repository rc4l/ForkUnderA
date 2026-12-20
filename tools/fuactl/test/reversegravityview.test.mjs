import { test } from "node:test";
import assert from "node:assert/strict";
import { ROOM, LEDGE, START, COLOURS, OLD_LIMITS, PLAYER_HEIGHT, LOOK, across, buildRoom, buildViewPk3, judgeControls } from "../scenarios/reversegravityview.mjs";
import { readPk3 } from "../src/udmf.mjs";

test("the turned room swaps floor and ceiling, hangs the ledge across the line and starts the player there", () => {
  const up = buildRoom(false);
  assert.deepEqual(up.sectors.map((s) => [s.heightfloor, s.heightceiling, s.texturefloor, s.textureceiling]),
    [[0, ROOM.height, "ZXRED", "ZXBLU"], [LEDGE.height, ROOM.height, "ZXCYN", "ZXBLU"]]);
  const turned = buildRoom(true);
  assert.deepEqual(turned.sectors.map((s) => [s.heightfloor, s.heightceiling, s.texturefloor, s.textureceiling]),
    [[-ROOM.height, 0, "ZXBLU", "ZXRED"], [-ROOM.height, -LEDGE.height, "ZXBLU", "ZXCYN"]]);
  const ys = (m) => m.vertices.slice(4).map((v) => v.y).sort((a, b) => a - b);
  assert.deepEqual(ys(turned), ys(up).map(across).sort((a, b) => a - b));
  assert.equal(turned.things[0].y, across(START.y));
});

test("the turned room's north wall wears the upright room's south wall", () => {
  const wallOf = (m, y) => {
    const line = m.lines.find((l) => m.vertices[l.v1].y === y && m.vertices[l.v2].y === y);
    return m.sides[line.sidefront].texturemiddle;
  };
  assert.equal(wallOf(buildRoom(true), ROOM.size), wallOf(buildRoom(false), 0));
  assert.equal(wallOf(buildRoom(true), 0), wallOf(buildRoom(false), ROOM.size));
});

test("the pk3 holds both maps, the flip and a flat texture of each colour", () => {
  const files = readPk3(buildViewPk3());
  for (const map of ["MAP01", "MAP02"]) assert.ok(files.some((f) => f.name === `maps/${map}.wad`), map);
  assert.ok(Buffer.from(files.find((f) => f.name === "decorate.txt").data).toString().includes('A_ChangeFlag("REVERSEGRAVITY", true)'));
  for (const name of Object.keys(COLOURS)) assert.ok(files.some((f) => f.name === `textures/${name}.png`), name);
});

// [MGOOOOOO] Upright readings and the turned ones the engine should give.
function readings() {
  const up = {
    looked: { yaw: LOOK.yaw, pitch: LOOK.pitch },
    before: { x: 128, y: 512 }, strafed: { x: 128.5, y: 540 },
    chase: { viewx: 5, viewy: 512, viewz: PLAYER_HEIGHT + 8 },
    limits: { down: OLD_LIMITS.down, up: -OLD_LIMITS.up },
  };
  const rev = {
    looked: { yaw: 360 - LOOK.yaw, pitch: -LOOK.pitch },
    before: { x: 128, y: 512 }, strafed: { x: 128.5, y: 484 },
    chase: { viewx: 5, viewy: 512, viewz: -(PLAYER_HEIGHT + 8) },
    limits: { down: -OLD_LIMITS.down, up: OLD_LIMITS.up },
  };
  return { up, rev };
}

test("controls that mirror pass", () => {
  const { up, rev } = readings();
  assert.deepEqual(judgeControls(up, rev), []);
});

test("unturned turning, strafing, chase camera and limits are each named", () => {
  const { up, rev } = readings();
  const problems = judgeControls(up, {
    ...rev,
    looked: { yaw: LOOK.yaw, pitch: LOOK.pitch },
    strafed: { x: 128.5, y: 540 },
    chase: { ...rev.chase, viewz: up.chase.viewz },
    limits: { down: -OLD_LIMITS.up, up: OLD_LIMITS.up },
  });
  assert.equal(problems.length, 5);
  assert.match(problems[0], /^turned left/);
  assert.match(problems[1], /^looking to the screen's bottom/);
  assert.match(problems[2], /^the strafe moved/);
  assert.match(problems[3], /^its chase camera/);
  assert.match(problems[4], /^its pitch stops/);
});
