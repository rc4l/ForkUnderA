// [Kaori-Chani] The speed trail scenario: its corridor, sphere and configs, a machine's tally of
// trail rows, and the judges of the server's and both clients' tallies.
import test from "node:test";
import assert from "node:assert/strict";
import { TRAIL, GIVER, GIVER_ED, POWER, OBSERVER_SHARE, DECORATE, CONFIGS, buildSpeedTrailPk3,
  lookOf, tally, trailFaults, observerFaults, tallyText } from "../scenarios/netspeedtrail.mjs";

const row = (mirror, sprite = "PLAYA", tr = 65536) => ({ c: TRAIL, sprite, tr, sx: 1, sy: 1,
  alpha: 0.6, ...(mirror ? { mirror: 1 } : {}) });
const LOOK = "PLAYA tr 65536 scale 1x1";
const t = (own, mirror = 0, powered = 0) =>
  ({ own, mirror, ownLook: null, mirrorLook: null, powered });

test("a look is the sprite and frame, translation and scale", () => {
  assert.equal(lookOf({ sprite: "PLAYB", tr: 3, sx: 0.5, sy: 2, alpha: 0.3 }),
    "PLAYB tr 3 scale 0.5x2");
});

test("a tally sums each kind of trail row over the reads, with the first of each's look", () => {
  const reads = [[row(false), { c: "DoomPlayer" }],
    [row(false, "PLAYB"), row(true, "TNT1A"), { c: POWER }], null];
  assert.deepEqual(tally(reads),
    { own: 2, mirror: 1, ownLook: LOOK, mirrorLook: "TNT1A tr 65536 scale 1x1",
      powered: 1 });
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

test("the observer must hold the powerup, and then make most of the trail itself", () => {
  assert.deepEqual(observerFaults(t(100), t(100 * OBSERVER_SHARE, 0, 50)), []);
  assert.deepEqual(observerFaults(t(100), t(0, 0, 50)),
    ["the observer's client made 0 trail-tics of the server's 100"]);
  assert.deepEqual(observerFaults(t(100), t(0, 90, 50)), [
    "the observer's client held 90 trail-tics of mirrors",
    "the observer's client made 0 trail-tics of the server's 100"]);
  assert.deepEqual(observerFaults(t(100), t(0)),
    ["the observer's copy of the player never held the powerup, so no trail could come"]);
});

test("a server with no trails invalidates the fixture", () => {
  assert.deepEqual(trailFaults({ server: t(0), player: t(0) }), [
    "the server made no trails, so the player never ran fast and the fixture is invalid",
    "the player's client made no trails of its own"]);
});

test("the line gives each kind's count and look, and the sum against the server's", () => {
  const p = { own: 90, mirror: 88, ownLook: LOOK, mirrorLook: null, powered: 7 };
  assert.equal(tallyText("player's client", p, 100),
    `player's client own 90 (${LOOK}), mirrored 88 (none), all 178 = 178%, `
      + "powered in 7 reads");
  assert.equal(tallyText("server", t(0), 0),
    "server own 0 (none), mirrored 0 (none), all 0, powered in 0 reads");
});

test("the sphere gives PowerSpeed on pickup and stands in the run lane", () => {
  assert.match(DECORATE, new RegExp(`^actor ${GIVER} : PowerupGiver ${GIVER_ED}\\n`));
  assert.match(DECORATE, /\+INVENTORY\.AUTOACTIVATE/);
  assert.match(DECORATE, /Powerup\.Type "PowerSpeed"/);
});

test("legacy and level 3, and the corridor builds", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap_nolegacy]),
    [["legacy", 0], ["snap3", 3]]);
  assert.ok(CONFIGS.every((c) => c.clientCvars.cl_run === 1), "a walk leaves no trail to see");
  assert.ok(buildSpeedTrailPk3().length > 0);
});
