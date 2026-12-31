import { test } from "node:test";
import assert from "node:assert/strict";
import { apart, buildMap, buildWad, DAMAGE, DODGERS, EDGE, FLYERS, HEALTH, judgeFlight, judgeHits, judgeLaunch, KINDS, laneY, LEDGE_X, PLAYER, rowsOf, TICS, WAKE_TIC } from "../scenarios/sensechase.mjs";
import { parseUdmf } from "../src/udmf.mjs";

// [Doruk-Aksoy] A flight along its lane: up to this height by the ledge, on at another, down before the player, with a lean while it turns.
function flight(name, cruise, { step = 5, lean = 0, low = 28, back = name === "SnDive", fast = back ? 3 : 6 } = {}) {
  let { x } = FLYERS.find((k) => k.name === name), z = 28, climb = 0, turned = false;
  return Array.from({ length: TICS }, (_, i) => {
    turned ||= back && x >= PLAYER[0] - 60 && z < low + 2;
    x = Math.min(x + (turned ? -step : step), PLAYER[0] - 60);
    const wanted = turned ? cruise : x < LEDGE_X[1] + 30 ? EDGE + 8 : x < PLAYER[0] - 700 ? cruise : low;
    climb += Math.max(-1, Math.min(1, Math.max(-fast, Math.min(fast, (wanted - z) / 8)) - climb));
    z += climb;
    return { x, y: PLAYER[1], z, facing: 0, from: 0, to: i < 80 ? 3 : 0, roll: i < 80 ? (-lean * (40 - Math.abs(i - 40))) / 40 : 0 };
  });
}
function tics(change = {}) {
  const of = { SnSoar: flight("SnSoar", 28, { lean: 25, ...change.SnSoar }), SnDive: flight("SnDive", 216, change.SnDive) };
  for (const [name, edit] of Object.entries(change.rows ?? {})) of[name] = edit(of[name]);
  return Array.from({ length: TICS }, (_, i) => Object.fromEntries(Object.entries(of).map(([k, t]) => [k, t[i]]).filter(([, r]) => r)));
}
const faults = (change) => judgeFlight(tics(change)).faults.join("; ");
const health = (never, half, always) => ({ SnNever: HEALTH - never * DAMAGE, SnHalf: HEALTH - half * DAMAGE, SnAlways: HEALTH - always * DAMAGE });

test("every kind has its own lane, and only the flyers' are crossed by the ledge", () => {
  const u = parseUdmf(buildMap().textmap()), text = buildWad().toString("latin1");
  KINDS.forEach(({ name, num }, k) => {
    assert.deepEqual(u.thing.filter((t) => t.type === num).map((t) => t.y), [laneY(k)]);
    assert.ok(text.includes(`actor ${name} ${num}`));
  });
  assert.equal(u.sector.filter((s) => s.heightfloor === EDGE).length, 1);
  for (const { chance } of DODGERS) assert.ok(text.includes(`fua_DodgeChance ${chance}`));
  for (const { props } of FLYERS) assert.ok(text.includes(props));
});

test("a good flight passes, and each fault is named", () => {
  assert.equal(faults(), "");
  assert.match(faults({ SnSoar: { step: 2 } }), /SnSoar: came no nearer/);
  assert.match(faults({ SnSoar: { lean: 5 } }), /leaned by 5 degrees/);
  assert.match(faults({ SnSoar: { lean: -25 } }), /leaned out of its turns/);
  assert.match(faults({ SnSoar: { lean: 45 } }), /leaned by 45 degrees/);
  assert.match(faults({ SnDive: { low: 150 } }), /dived to 1\d\d units only/);
  assert.match(faults({ SnDive: { fast: 6 } }), /^SnDive: rose by [56]\.\d units a tic$/);
  assert.match(faults({ SnDive: { fast: 18 } }), /dropped by 1\d\.\d units a tic/);
  assert.match(faults({ SnDive: { back: false } }), /did not fly off after its dive/);
  assert.match(faults({ rows: { SnDive: () => flight("SnDive", 28) } }), /SnDive: flew \d+ units high/);
  assert.match(faults({ rows: { SnSoar: (t) => t.map((r, i) => (i === 200 ? { ...r, z: r.z + 24 } : r)) } }), /climb changed by/);
  assert.match(faults({ rows: { SnSoar: (t) => t.map((r, i) => (i > 130 && i < 160 ? { ...r, x: t[130].x } : r)) } }), /stood 2\d tics at the ledge/);
  assert.match(faults({ rows: { SnSoar: (t) => t.map((r, i) => (i === 300 ? { ...r, roll: 12 } : r)) } }), /in one tic/);
  assert.match(faults({ rows: { SnSoar: (t) => t.map((r, i) => (i >= 300 && i < 308 ? { ...r, to: 12 } : r)) } }), /its turn changed by 12\.0 degrees in one tic/);
  assert.match(faults({ rows: { SnSoar: (t) => t.slice(0, 100) } }), /listed on 100 of/);
});

test("the more it dodges the less it is hit", () => {
  assert.deepEqual(judgeHits(health(18, 9, 2)).faults, []);
  assert.match(judgeHits(health(5, 3, 0)).faults.join(), /hit only 5 times/);
  assert.match(judgeHits(health(18, 12, 9)).faults.join(), /SnAlways: hit 9 times/);
  assert.match(judgeHits(health(18, 18, 2)).faults.join(), /SnHalf: hit 18 times/);
  assert.equal(judgeHits({}).faults.length, 3);
});

test("reads the drawn turn and lean, across the full circle", () => {
  assert.deepEqual(rowsOf("copied 3 SnSoar at 10.5 -20 30 from 10 20 30 to 11 20 30 facing 90 from 88 to 90 frame 4 rolled -12.50"), { SnSoar: { x: 10.5, y: -20, z: 30, facing: 90, from: 88, to: 90, roll: -12.5 } });
  assert.equal(apart(350, 10), -20);
});

test("a launch aims at each dodger in turn and judges what it saw", async () => {
  const all = tics(), aims = [];
  const launch = (start) => {
    let now = start;
    const c = { rpc: async (cmd, args) => { if (cmd === "player.setpos") aims.push(args.angle); return cmd === "world.actors" ? { actors: Object.entries(health(18, 9, 2)).map(([k, h]) => ({ c: k, health: h })) } : {}; } };
    const row = (id, name, r) => `copied ${id} ${name} at ${r.x} ${r.y} ${r.z} from 0 0 0 to 0 0 0 facing 0 from 0 to ${r.to ?? 0} frame 0 rolled ${r.roll}`;
    return judgeLaunch(c, null, "vk", {}, { settle: async () => {}, step: async (_, n) => { now += n; }, exec: async (_, cmd) => cmd !== "fua_copy_monsters" ? "" :
      [`copied tic ${now}`, ...DODGERS.map(({ name }, k) => row(k, name, { x: 1300, y: laneY(k), z: 0, roll: 0 })), ...Object.entries(all[Math.max(0, now - WAKE_TIC - 1)] ?? {}).map(([k, r], i) => row(9 + i, k, r))].join("\n") });
  };
  assert.match((await launch(40)).line, /^PASS vk: hits 18 \/ 9 \/ 2/);
  assert.equal(aims[0], 90);
  assert.ok(Math.abs(aims[2] - 180) < 0.01 && apart(aims[1], 180) > 0 && apart(aims[3], 180) < 0);
  assert.match((await launch(WAKE_TIC)).line, /too late to watch/);
});
