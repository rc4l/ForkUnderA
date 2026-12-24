// [Kaori-Chani] The blocked missile scenario: its map, its configs and its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { atLevel3 } from "../src/netplay.mjs";
import { DOWN_ED, UP_ED, LEVEL_ED, GUNNER_TID, ROCKET, FLY_SPRITE, ROCKET_RADIUS, ROCKET_HEIGHT,
  SPEED, PITCH, DOWN_FROM, UP_FROM, LEVEL_FROM, CEILING, GUNNER_X, FACE_X, BLOCK, LANES, LIMIT,
  CLEAR, DEATH_TICS, READ_TICS, DECORATE, CONFIGS, buildBlockedMap, buildBlockedPk3, rocketsOf,
  pathZ, serverFaults, offBy, heightFaults, offText }
  from "../scenarios/netblockedheight.mjs";

const row = (y, x, z, sprite = FLY_SPRITE) => ({ c: ROCKET, x, y, z, sprite });
const REACH = FACE_X - ROCKET_RADIUS, FALL = Math.tan(PITCH * Math.PI / 180) * (REACH - GUNNER_X);
const FROM = { [DOWN_ED]: DOWN_FROM, [UP_ED]: UP_FROM, [LEVEL_ED]: LEVEL_FROM };
const zAt = ({ gunner }) => FROM[gunner]
  + ((gunner === UP_ED) ? FALL : (gunner === DOWN_ED) ? -FALL : 0);
// [Kaori-Chani] A machine's reads of every lane's flight, its explosions moved by `lift`.
const reads = (lift = 0, fly = 0) => [
  LANES.map((l) => row(l.y, GUNNER_X, FROM[l.gunner])),
  LANES.map((l) => row(l.y, REACH, zAt(l) + fly)),
  LANES.map((l) => row(l.y, REACH, zAt(l) + lift, "MISLB"))];
const server = rocketsOf(reads());

test("each rocket's path meets its block's face clear of the plane past it", () => {
  assert.deepEqual(serverFaults(server), []);
  assert.ok(FALL / Math.tan(PITCH * Math.PI / 180) / SPEED + DEATH_TICS + 20 < READ_TICS);
  for (const l of LANES) assert.ok((zAt(l) > 0) && (zAt(l) + ROCKET_HEIGHT < CEILING), l.name);
  assert.ok(BLOCK > 2 * SPEED);
});

test("a server's flight that tests nothing is a fault of the fixture", () => {
  assert.equal(serverFaults(rocketsOf([])).length, LANES.length);
  const early = rocketsOf(reads().map((r) => r.map((a) => ({ ...a, x: a.x - 2 * SPEED }))));
  assert.match(serverFaults(early)[0], /not at its block's face/);
  const near = (lift) => serverFaults(rocketsOf(reads(lift)))
    .map((f) => /the (\w+) lane's rocket .* too near its block's plane/.exec(f)[1]);
  assert.deepEqual(near(CLEAR + 10), ["pillar", "level"]);
  assert.deepEqual(near(-CLEAR - 10), ["hanging"]);
});

test("a client's explosion off the server's height is a fault, legacy's flight isn't", () => {
  assert.deepEqual(heightFaults(offBy(rocketsOf(reads()), server), true), []);
  assert.deepEqual(heightFaults(offBy(rocketsOf(reads(LIMIT - 1)), server), true), []);
  const high = offBy(rocketsOf(reads(LIMIT + 1)), server);
  assert.deepEqual(heightFaults(high, false).length, LANES.length);
  assert.equal(heightFaults(high, false)[0],
    "the pillar lane's explosion stood 9.0 units above the server's");
  const low = offBy(rocketsOf(reads(0, -20)), server);
  assert.deepEqual(heightFaults(low, false), []);
  assert.equal(heightFaults(low, true)[2],
    "the hanging lane's rocket flew 20.0 units below the server's path");
  assert.match(offText(low), /^pillar 0\.0\/-20\.0, closed/);
  const none = offBy(rocketsOf([]), server);
  assert.equal(heightFaults(none, true)[0], "the pillar lane never showed its explosion");
  assert.match(offText(none), /pillar none\/none/);
});

test("the server's path is the line through its flight, and other actors aren't rockets", () => {
  assert.equal(pathZ([row(0, 0, 100), row(0, 100, 80)], 50), 90);
  const other = { ...row(LANES[0].y, 1, 1), c: "Other" };
  assert.equal(rocketsOf([[other], null]).pillar.flying.length, 0);
});

test("a dormant gunner faces each block, two raised, one closed and one hanging", () => {
  const m = buildBlockedMap();
  assert.deepEqual(m.sectors.slice(1).map((s) => [s.heightfloor, s.heightceiling]),
    [[160, CEILING], [CEILING, CEILING], [0, 48], [160, CEILING]]);
  const gunners = m.things.filter((t) => Object.keys(FROM).includes(String(t.type)));
  assert.deepEqual(gunners.map((g) => [g.x, g.y, g.type, g.id, g.dormant]),
    LANES.map((l) => [GUNNER_X, l.y, l.gunner, GUNNER_TID, true]));
  for (const s of m.things.filter((t) => t.type <= 4))
    assert.ok(LANES.every((l) => Math.abs(s.y - l.y) > BLOCK));
  assert.deepEqual(readPk3(buildBlockedPk3()).map((f) => f.name),
    ["maps/MAP01.wad", "decorate.txt"]);
  assert.ok(DECORATE.includes(`${DOWN_FROM}, 0, 0, CMF_AIMDIRECTION, ${PITCH})`));
  assert.ok(DECORATE.includes(`${UP_FROM}, 0, 0, CMF_AIMDIRECTION, -${PITCH})`));
  assert.ok(DECORATE.includes(`${LEVEL_FROM}, 0, 0, CMF_AIMDIRECTION, 0)`));
});

test("legacy is the control beside level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, atLevel3(c)]), [["legacy", false], ["snap3", true]]);
});
