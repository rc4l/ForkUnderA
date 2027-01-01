// [Doruk-Aksoy] Deaths that jump in their first tic and last: each case's actor and kill, and the judge of a client's markers, their order and a late joiner's.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { CASES, CONFIGS, DECORATE, PUFF_LINE, PUFF_LINES, RAY, RAY_OUT, RAY_SAID, RAYS, actorText, buildDeathWayPk3, outOfOrder, ringFaults } from "../scenarios/netdeathway.mjs";
import { DROP_SPEED, HANG_Z, MARK, SAID, SPOTS, className, killAt, spawnAt, spotOf, lettersAt,
  serverFaults, clientFaults } from "../scenarios/netgoneturns.mjs";

test("each case's Death rests after its last state and names only labels it has", () => {
  for (const c of CASES) {
    const text = actorText(c);
    assert.ok(DECORATE.includes(text));
    assert.ok(!text.includes("HOLD"));
    assert.equal(text.match(/TNT1 A (-1|35)\n    Stop/g).length, c.death.filter((w) => w === "Stop").length);
    for (const word of c.death.join(" ").match(/"(\w+)"/g) ?? [])
      assert.ok(c.death.includes(`${word.slice(1, -1)}:`), `${c.name} has no ${word}`);
  }
  assert.match(actorText(CASES.find((c) => c.name === "held")), /TNT1 A 35 A_Jump\(256, "Go"\)/);
  assert.match(actorText(CASES.find((c) => c.monster)), /\n {2}MONSTER\n/);
  const long = actorText(CASES.find((c) => c.name === "long"));
  assert.equal(long.split(PUFF_LINE).length - 1, PUFF_LINES);
  assert.ok(20 * PUFF_LINES > 81 && !long.includes("PUFFS"), "past a mod's longest");
  assert.match(DECORATE, /Actor ZxWayPuff\n[^]*TNT1 A 1\n/);
  assert.ok(buildDeathWayPk3().toString("latin1").includes("decorate.txt"));
});

test("a missile hangs and is killed by its drop, anything else by Thing_Destroy", () => {
  const m = CASES.findIndex((c) => c.missile), p = CASES.findIndex((c) => !c.missile);
  assert.ok(spawnAt(m, 0, CASES).join(" ").includes(`${PCD.PUSHNUMBER} ${HANG_Z * 65536} `));
  assert.ok(!spawnAt(p, 0, CASES).includes(HANG_Z * 65536));
  assert.ok(killAt(m, 0, CASES).includes(SPECIAL.ThrustThingZ));
  assert.ok(killAt(m, 0, CASES).includes(DROP_SPEED * 4));
  assert.ok(killAt(p, 0, CASES).includes(SPECIAL.Thing_Destroy));
  assert.ok(DROP_SPEED > HANG_Z, "it lands on its first tic");
});

const rowsOf = (prefix, wayOf) => CASES.flatMap((c, i) => Array.from({ length: SPOTS }, (_, k) =>
  [...wayOf(c, k)].map((l) => ({ c: prefix + l, ...spotOf(i, k) }))).flat());
const wayOf = (c, k) => c.ways[k % c.ways.length];

test("a client owes each state of the server's way, once and in order", () => {
  const all = rowsOf(MARK, wayOf), said = lettersAt(rowsOf(SAID, wayOf), SAID, CASES);
  assert.deepEqual(serverFaults(rowsOf(SAID, wayOf), CASES), []);
  assert.deepEqual(clientFaults(all, said, CASES), []);
  assert.match(clientFaults(rowsOf(MARK, (c, k) => wayOf(c, k).slice(-1)), said, CASES)[0],
    /^the jump case left "C" where the server's went by "AC" at 24 of 24$/);
  assert.equal(outOfOrder(all), 0);
  assert.equal(outOfOrder([...all].reverse()), CASES.reduce((n, c) => n + Array.from({ length: SPOTS },
    (_, k) => wayOf(c, k).length - 1).reduce((a, b) => a + b, 0), 0));
  assert.equal(outOfOrder(undefined), 0);
});

test("each ray of a ring points the server's way, and none is made twice", () => {
  const ring = (c, at = (k) => k) => Array.from({ length: RAYS }, (_, k) => ({ c, x: 100 + RAY_OUT * Math.cos(at(k) * Math.PI / 2), y: RAY_OUT * Math.sin(at(k) * Math.PI / 2) }));
  assert.equal(actorText(CASES.find((c) => c.name === "ring")).split("A_SetAngle(angle + 90)").length - 1, RAYS);
  assert.deepEqual(ringFaults(ring(RAY), ring(RAY_SAID)), []);
  assert.deepEqual(ringFaults(ring(RAY, () => 0), ring(RAY_SAID)), ["3 of the 4 rays of the rings point another way, with 4 made"]);
  assert.deepEqual(ringFaults([...ring(RAY), ...ring(RAY)], ring(RAY_SAID)), ["0 of the 4 rays of the rings point another way, with 8 made"]);
  assert.deepEqual(ringFaults(undefined, []), []);
});

test("one that rests for good is no actor left behind, any other is", () => {
  const said = rowsOf(SAID, wayOf), left = (c) => ({ c: className(c), x: 0, y: 0 });
  assert.deepEqual(serverFaults([...said, left(CASES.find((c) => c.rests))], CASES), []);
  assert.match(serverFaults([...said, left(CASES.find((c) => !c.rests))], CASES)[0], /1 actors are left/);
});

test("the configs are level 3, on a LAN and over a lossy link", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.lag, c.loss]), [["snap3", undefined, undefined],
    ["snap3ping100loss", "100", "5"], ["snap3ping100deathloss", "100", undefined]]);
  for (const c of CONFIGS)
    assert.deepEqual(c.serverCvars, { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3,
      ...(c.name.endsWith("deathloss") ? { fua_snap_debug_deathloss: 1 } : {}) });
});
