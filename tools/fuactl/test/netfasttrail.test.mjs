// [Kaori-Chani] The fast trail scenario: its gunner and two shots, the trails they spawn, its
// configs, and the judges of a machine's trail along the path and the events a client got.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { GUNNER, GUNNER_ED, GUNNER_TID, FAST_TRAIL, FLAME_TRAIL, TRAILS, GUNNER_SPOT, WALL_X,
  LINE_Y, PATH_SLACK, DECORATE, SCRIPTS, CONFIGS, buildTrailMap, buildTrailPk3, onPath,
  trailCounts, serverTrailFaults, clientTrailFaults } from "../scenarios/netfasttrail.mjs";

test("the gunner stands dormant at the west end, facing the wall, the starts off its line", () => {
  const things = buildTrailMap().things;
  const [gunner] = things.filter((t) => t.type === GUNNER_ED);
  assert.deepEqual([gunner.x, gunner.y, gunner.angle, gunner.id, gunner.dormant],
    [...GUNNER_SPOT, 0, GUNNER_TID, true]);
  assert.equal(GUNNER_SPOT[1], LINE_Y);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(Math.abs(s.y - LINE_Y) > 128, "a start stands off the line");
  assert.ok(buildTrailPk3().toString("latin1").includes("decorate.txt"));
});

test("the gunner fires both shots once, each into the wall, each with its own trail", () => {
  assert.ok(DECORATE.includes(`Actor ${GUNNER} ${GUNNER_ED}`));
  assert.ok(DECORATE.includes('A_SpawnProjectile("ZxFastShot", 32, 0, 0, CMF_AIMDIRECTION)'));
  assert.ok(DECORATE.includes('A_SpawnProjectile("ZxFlameShot", 32, 0, 0, CMF_AIMDIRECTION)'));
  assert.ok(DECORATE.includes("Actor ZxFastShot : FastProjectile"));
  assert.ok(DECORATE.includes(`MissileType "${FAST_TRAIL}"`));
  assert.ok(DECORATE.includes("Actor ZxFlameShot : CFlameMissile"));
  assert.ok(DECORATE.includes(`Actor ${FLAME_TRAIL} replaces CFlameFloor`));
  assert.equal((DECORATE.match(/Damage 0/g) || []).length, 2);
  assert.equal((DECORATE.match(/TNT1 A 175/g) || []).length, 2);
});

test("a puked script wakes the gunner", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number, s.type]), [[1, SCRIPT.CLOSED]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, GUNNER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
});

test("onPath takes the line from the gunner to the wall, with the slack", () => {
  assert.ok(onPath({ x: GUNNER_SPOT[0] + 40, y: LINE_Y }));
  assert.ok(onPath({ x: WALL_X + PATH_SLACK, y: LINE_Y - PATH_SLACK }));
  assert.ok(!onPath({ x: WALL_X + PATH_SLACK + 1, y: LINE_Y }));
  assert.ok(!onPath({ x: 600, y: LINE_Y + PATH_SLACK + 1 }));
});

test("trailCounts counts each trail on the path, the rest off it, and the mirrors", () => {
  const rows = [{ c: FAST_TRAIL, x: 200, y: 256 }, { c: FAST_TRAIL, x: 205, y: 257 },
    { c: FLAME_TRAIL, x: 300, y: 250, mirror: 1 }, { c: FAST_TRAIL, x: 200, y: 64 },
    { c: "ZxFastShot", x: 1790, y: 256, mirror: 1 }];
  assert.deepEqual(trailCounts(rows),
    { off: 1, mirrors: 1, [FAST_TRAIL]: 2, [FLAME_TRAIL]: 1 });
  assert.deepEqual(trailCounts(undefined),
    { off: 0, mirrors: 0, [FAST_TRAIL]: 0, [FLAME_TRAIL]: 0 });
});

test("the server must have spawned each trail along the path", () => {
  assert.deepEqual(serverTrailFaults({ off: 0, [FAST_TRAIL]: 330, [FLAME_TRAIL]: 82 }), []);
  assert.deepEqual(serverTrailFaults({ off: 2, [FAST_TRAIL]: 330, [FLAME_TRAIL]: 0 }),
    [`it spawned no ${FLAME_TRAIL} along the path`, "2 trail actor(s) stand off the path"]);
});

test("a client must show each trail within the band, and get under a tenth of it as events", () => {
  const server = { off: 0, [FAST_TRAIL]: 320, [FLAME_TRAIL]: 80 };
  assert.deepEqual(clientTrailFaults({ off: 0, [FAST_TRAIL]: 300, [FLAME_TRAIL]: 90 }, server, 0),
    []);
  assert.deepEqual(clientTrailFaults({ off: 0, [FAST_TRAIL]: 0, [FLAME_TRAIL]: 80 }, server, 0),
    [`it shows 0 ${FAST_TRAIL}, not within 15% of the server's 320`]);
  assert.deepEqual(clientTrailFaults({ off: 0, [FAST_TRAIL]: 320, [FLAME_TRAIL]: 80 }, server,
    41), ["41 cosmetic events reached it against the server's 400 trail actors, so it was sent "
    + "the trail it makes itself"]);
  assert.deepEqual(clientTrailFaults({ off: 0, [FAST_TRAIL]: 320, [FLAME_TRAIL]: 80 }, server,
    40), []);
  assert.deepEqual(clientTrailFaults({ off: 0, mirrors: 83, [FAST_TRAIL]: 320, [FLAME_TRAIL]: 80 },
    server, 0), ["83 trail actor(s) are mirrors, the server's records spent on a trail it makes "
    + "itself"]);
  assert.equal(TRAILS.length, 2);
});
