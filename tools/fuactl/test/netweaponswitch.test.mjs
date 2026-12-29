// [Kaori-Chani] The weapon switch scenario: its guns, its configs and its judge.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { atLevel3 } from "../src/netplay.mjs";
import { KEY } from "../scenarios/netweaponraise.mjs";
import { BRANCH, HEAD, STEP, WAIT_TICS, LOWER_TICS, LANES, DECORATE, JITTER_MS, CONFIGS,
  LOWERED, CUT_TICS, lanesOf, switchFaults, buildWeaponSwitchPk3 } from "../scenarios/netweaponswitch.mjs";

const [raise, head, late] = LANES;

test("the observer runs a gun's Ready entry once a switch", () => {
  assert.deepEqual(switchFaults(raise, [0, 12], [0, 12]), []);
  assert.deepEqual(switchFaults(head, [2, 14], [3, 15]), [], "an earlier lane's fault, once");
  assert.deepEqual(switchFaults(raise, [0, 12], [0, 24]),
    [`the observer ran ${BRANCH}'s Ready entry 24 times in 12 switches`]);
  assert.deepEqual(switchFaults(head, [2, 14], [2, 13]),
    [`the observer ran ${HEAD}'s Ready entry 11 times in 12 switches`]);
  assert.match(switchFaults(head, [2, 13], [2, 13]).join(), /11 times in 12 .* fixture is invalid/);
});

test("the branch gun's own raise is a step ahead of the server's, by a wait of it", () => {
  assert.equal(2 * STEP, 96);
  const [before, rise] = DECORATE.slice(DECORATE.indexOf("Select:")).split("Rise:\n");
  assert.equal(before.split(`A_Raise(${STEP})`).length, 2, "one step past the jump");
  assert.equal(rise.slice(0, rise.indexOf("Fire:")).split(`A_Raise(${STEP})`).length, 3);
  assert.ok(raise.tics > LOWER_TICS + 2 * WAIT_TICS + 2);
});

test("Ready's entry alone counts, and the head gun's jump leaves it", () => {
  assert.equal(DECORATE.split(`fua_SetActorData(${KEY}, `).length, new Set(LANES.map((l) => l.gun)).size + 1);
  for (const l of LANES) assert.ok(DECORATE.includes(`actor ${l.gun} : Weapon`));
  assert.match(DECORATE.slice(DECORATE.indexOf(HEAD)),
    /A_Jump\(256, "Up"\)\s+TNT1 A 1 A_WeaponReady\s+Goto Ready\s+Idle:/);
});

test("the pk3 holds the map and the guns", () => {
  assert.deepEqual(readPk3(buildWeaponSwitchPk3()).map((f) => f.name),
    ["maps/MAP01.wad", "decorate.txt"]);
});

test("legacy is the control, level 3 judged on a LAN, at 100 ms and jittered", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, atLevel3(c), c.lag ?? "", c.jitter ?? ""]),
    [["legacy", false, "", ""], ["snap3", true, "", ""], ["snap3ping100", true, "100,100", ""],
      ["snap3jitter", true, "", `0,${JITTER_MS}`], ["snap3late", true, "", ""]]);
  assert.ok(head.switches >= 10, "about half of the switches fail, so every run does");
  assert.ok(raise.switches >= 12, "about one in nine fails, so most runs do");
});

// [Doruk-Aksoy] An observer hears of the switch again before the weapon it lowers is down, and the raise's record comes while it still is.
test("an observer told late of a switch still lowers the last weapon as the raise begins", () => {
  assert.deepEqual(lanesOf({ late: true }), [late]);
  assert.deepEqual(lanesOf({}), [raise, head]);
  const own = DECORATE.slice(DECORATE.indexOf(`actor ${LOWERED} : Weapon`));
  assert.ok(own.includes("A_Lower(2)") && !own.includes("fua_SetActorData"));
  assert.equal(96 / 2, 3 * LOWER_TICS);
  assert.ok(CUT_TICS > 6 && CUT_TICS < LOWER_TICS);
  assert.ok(late.tics > 3 * LOWER_TICS + 2 * WAIT_TICS + 2 + CUT_TICS);
});
