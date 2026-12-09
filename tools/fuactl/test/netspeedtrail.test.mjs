// [Kaori-Chani] The speed trail scenario: its corridor, sphere and configs, a machine's tally of
// trail rows, and the judge of the server's and the player's client's tallies.
import test from "node:test";
import assert from "node:assert/strict";
import { TRAIL, GIVER, GIVER_ED, DECORATE, CONFIGS, buildSpeedTrailPk3, lookOf, tally,
  trailFaults, tallyText } from "../scenarios/netspeedtrail.mjs";

const row = (mirror, sprite = "PLAYA", tr = 65536) => ({ c: TRAIL, sprite, tr, sx: 1, sy: 1,
  alpha: 0.6, ...(mirror ? { mirror: 1 } : {}) });
const LOOK = "PLAYA tr 65536 scale 1x1";
const t = (own, mirror = 0) => ({ own, mirror, ownLook: null, mirrorLook: null });

test("a look is the sprite and frame, translation and scale", () => {
  assert.equal(lookOf({ sprite: "PLAYB", tr: 3, sx: 0.5, sy: 2, alpha: 0.3 }),
    "PLAYB tr 3 scale 0.5x2");
});

test("a tally sums each kind of trail row over the reads, with the first of each's look", () => {
  const reads = [[row(false), { c: "DoomPlayer" }], [row(false, "PLAYB"), row(true, "TNT1A")],
    null];
  assert.deepEqual(tally(reads),
    { own: 2, mirror: 1, ownLook: LOOK, mirrorLook: "TNT1A tr 65536 scale 1x1" });
  assert.deepEqual(tally([]), t(0));
});

test("the player's own trails and no mirror of them pass, whatever the observer saw", () => {
  assert.deepEqual(trailFaults({ server: t(100), player: t(96), observer: t(0) }), []);
});

test("a mirror on the player's client, or none of its own, are faults", () => {
  assert.deepEqual(trailFaults({ server: t(100), player: t(0, 90) }), [
    "the player's client held 90 trail-tics of mirrors",
    "the player's client made no trails of its own"]);
});

test("a server with no trails invalidates the fixture", () => {
  assert.deepEqual(trailFaults({ server: t(0), player: t(0) }), [
    "the server made no trails, so the player never ran fast and the fixture is invalid",
    "the player's client made no trails of its own"]);
});

test("the line gives each kind's count and look, and the sum against the server's", () => {
  const p = { own: 90, mirror: 88, ownLook: LOOK, mirrorLook: null };
  assert.equal(tallyText("player's client", p, 100),
    `player's client own 90 (${LOOK}), mirrored 88 (none), all 178 = 178%`);
  assert.equal(tallyText("server", t(0), 0), "server own 0 (none), mirrored 0 (none), all 0");
});

test("the sphere gives PowerSpeed on pickup and stands in the run lane", () => {
  assert.match(DECORATE, new RegExp(`^actor ${GIVER} : PowerupGiver ${GIVER_ED}\\n`));
  assert.match(DECORATE, /\+INVENTORY\.AUTOACTIVATE/);
  assert.match(DECORATE, /Powerup\.Type "PowerSpeed"/);
});

test("legacy then level 3, and the corridor builds", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
  assert.ok(buildSpeedTrailPk3().length > 0);
});
