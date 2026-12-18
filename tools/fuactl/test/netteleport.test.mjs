// [Kaori-Chani] The teleport scenario: its map and script, and the judges of the server's moves and
// of where a machine drew the moved player.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { START_X, START_Y, SPOT_TID, STEP, HOLD, TOLERANCE, READ_TICS, CONFIGS, moveScript,
  buildTeleportMap, buildTeleportPk3, moverIn, spotsOf, serverFaults, drawnFaults }
  from "../scenarios/netteleport.mjs";

const row = (x, extra = {}) => ({ player: 0, x, ...extra });
const reads = (...xs) => xs.map((x) => [row(x)]);

test("the player starts on the map spot it teleports back to, the observer's start off it", () => {
  const things = buildTeleportMap().things;
  assert.deepEqual(things.filter((t) => t.type === 1).map((t) => [t.x, t.y]), [[START_X, START_Y]]);
  assert.deepEqual(things.filter((t) => t.type === THING.MapSpot).map((t) => [t.x, t.y, t.id]),
    [[START_X, START_Y, SPOT_TID]]);
  assert.ok(things.some((t) => (t.type === 2) && (t.y !== START_Y)));
  assert.ok(buildTeleportPk3().toString("latin1").includes("maps/MAP01.wad"));
});

test("the script moves the player STEP by SetActorPosition and back by Teleport_NoFog, looping",
  () => {
    const code = moveScript();
    assert.ok(code.every((w) => Number.isInteger(w)), "every word is a number");
    const set = code.indexOf(PCD.SETACTORPOSITION);
    const tele = code.indexOf(SPECIAL.Teleport_NoFog);
    assert.ok((set > 0) && (tele > set), "the SetActorPosition comes before the teleport");
    assert.ok(code.slice(0, set).includes(STEP * 65536) && code.slice(0, set).includes(PCD.ADD));
    assert.deepEqual(code.slice(tele - 9, tele), [PCD.PUSHNUMBER, SPOT_TID, PCD.PUSHNUMBER, 0,
      PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, PCD.LSPEC1 + 3]);
    const holds = code.filter((w, i) => (w === PCD.DELAYDIRECT) && (code[i + 1] === HOLD));
    assert.equal(holds.length, 2);
    assert.deepEqual(code.slice(-2), [PCD.GOTO, 8]);
    assert.equal(SPECIAL.Teleport_NoFog, 71);
  });

test("a machine's moved player is its mirror where it has one, else its own row", () => {
  const legacy = row(1, { c: "DoomPlayer" });
  const mirror = row(2, { mirror: 1 });
  assert.equal(moverIn([row(9, { player: 1 }), legacy, mirror], 0), mirror);
  assert.equal(moverIn([legacy], 0), legacy);
  assert.equal(moverIn([row(9, { player: 1 })], 0), null);
  assert.equal(moverIn(undefined, 0), null);
});

test("the server's spots are its two x values, and only the start and STEP past it pass", () => {
  const spots = spotsOf(reads(START_X, START_X, START_X + STEP, START_X), 0);
  assert.deepEqual(spots, [START_X, START_X + STEP]);
  assert.deepEqual(serverFaults(spots), []);
  assert.match(serverFaults([START_X])[0], /stood at 256, not 256 and 280/);
  assert.match(serverFaults([])[0], /stood at nowhere/);
  assert.equal(serverFaults([START_X, START_X + 10]).length, 1);
  assert.deepEqual(spotsOf([[], [row(START_X + 0.004)]], 0), [START_X]);
});

test("a drawn player between the spots fails, as a glide across the move would", () => {
  const spots = [START_X, START_X + STEP];
  assert.deepEqual(drawnFaults(reads(START_X, START_X + TOLERANCE, START_X + STEP), 0, spots),
    []);
  const glide = drawnFaults(reads(START_X, START_X + 6, START_X + 15.25, START_X + STEP), 0, spots);
  assert.deepEqual(glide, ["drew the player between its spots in 2 reads, at 262.0, 271.3"]);
  assert.deepEqual(drawnFaults(reads(START_X, START_X), 0, spots),
    ["never drew the player at 280"]);
  assert.deepEqual(drawnFaults([[], []], 0, spots),
    ["never drew the player at 256", "never drew the player at 280"]);
});

test("the move stays under the smoothing's snap distance, and four moves are read", () => {
  assert.ok((STEP < 32) && (STEP > 2 * TOLERANCE));
  assert.ok(READ_TICS >= 4 * HOLD);
});

test("legacy is the control and level 3 the judged config, each with an observer", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS[0].serverCvars, LEGACY_SERVER_CVARS);
  assert.deepEqual(CONFIGS[1].serverCvars, { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 });
  assert.ok(CONFIGS.every((c) => (c.players === 1) && (c.observers === 1)));
});
