// [Kaori-Chani] The mirror-lights scenario: its lit cycler and settler and their GLDEFS, the drawn
// light count at a spot, and the toggle's judge.
import test from "node:test";
import assert from "node:assert/strict";
import { CYCLER, CYCLER_SPOT, SETTLER, SETTLER_SPOT, LIGHT_NEAR, DECORATE, GLDEFS, CONFIGS,
  buildMirrorLightsMap, buildMirrorLightsPk3, lightsAt, judgeToggle, judgeNetplay }
  from "../scenarios/netmirrorlights.mjs";

const [X, Y] = CYCLER_SPOT;

test("the cycler changes state every 3 tics and the settler keeps its second frame, lit", () => {
  assert.ok(DECORATE.includes(`actor ${CYCLER} 20393`));
  assert.match(DECORATE, /Spawn:\n\t\tBAL1 AB 3\n\t\tLoop/);
  assert.ok(DECORATE.includes(`actor ${SETTLER} 20394`));
  assert.match(DECORATE, /Spawn:\n\t\tBAL1 A 10\n\t\tBAL1 B -1\n\t\tStop/);
  assert.match(GLDEFS, /pointlight ZXCYCLERLIGHT/);
  for (const name of [CYCLER, SETTLER])
    assert.ok(GLDEFS.includes(`object ${name}\n{\n  frame BAL1 { light ZXCYCLERLIGHT }`));
  const things = buildMirrorLightsMap().things;
  assert.ok(things.some((t) => t.type === 20393 && t.x === X && t.y === Y));
  assert.ok(things.some((t) => t.type === 20394
    && t.x === SETTLER_SPOT[0] && t.y === SETTLER_SPOT[1]));
  assert.ok(Math.hypot(SETTLER_SPOT[0] - X, SETTLER_SPOT[1] - Y) > LIGHT_NEAR);
  const text = buildMirrorLightsPk3().toString("latin1");
  assert.ok(text.includes("decorate.txt") && text.includes("gldefs.txt"));
});

test("the configs run legacy as the control, then levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 2);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
});

test("lightsAt counts the drawn dynamic lights on a spot only, not dormant ones", () => {
  const light = (dx, dormant) =>
    ({ c: "DynamicLight", x: X + dx, y: Y, ...(dormant ? { dormant: 1 } : {}) });
  const rows = [light(0), light(LIGHT_NEAR), light(LIGHT_NEAR + 1), light(0, true),
    { c: CYCLER, x: X, y: Y }];
  assert.equal(lightsAt(rows, CYCLER_SPOT), 2);
  assert.equal(lightsAt(rows, SETTLER_SPOT), 0);
  assert.equal(lightsAt(undefined, CYCLER_SPOT), 0);
});

test("judgeToggle wants exactly one drawn light before the toggle and after it", () => {
  assert.deepEqual(judgeToggle(CYCLER, { before: 1, after: 1 }), []);
  assert.deepEqual(judgeToggle(CYCLER, { before: 2, after: 2 }), [
    `the ${CYCLER} held 2 drawn lights before the toggle, not 1`,
    `the ${CYCLER} held 2 drawn lights after it, not 1`]);
  assert.deepEqual(judgeToggle(SETTLER, { before: 1, after: 0 }),
    [`the ${SETTLER} held 0 drawn lights after it, not 1`]);
  assert.deepEqual(judgeToggle(SETTLER, { before: 0, after: 1 }),
    [`the ${SETTLER} held 0 drawn lights before the toggle, not 1`]);
});

test("judgeNetplay toggles r_lights on each client in turn, reading every row", async () => {
  const set = { server: { c: "s", role: "server" },
    clients: [{ c: "p", role: "player", player: 0 }, { c: "o", role: "observer", player: 1 }] };
  const sent = [], asked = [];
  const lit = (c) => [{ c: "DynamicLight", x: X, y: Y },
    { c: "DynamicLight", x: SETTLER_SPOT[0], y: SETTLER_SPOT[1] }];
  // [Kaori-Chani] The player's client draws a second cycler light, as a level-2 hidden copy did.
  const doubled = async (c, args) => {
    asked.push(args);
    return c === "p" ? [...lit(c), { c: "DynamicLight", x: X, y: Y }] : lit(c);
  };
  const deps = { waitTics: async () => {}, rows: doubled,
    exec: async (c, text) => { sent.push(`${c}:${text}`); } };
  const r = await judgeNetplay(set, "MAP01 snap", {}, deps);
  assert.deepEqual(sent, ["p:r_lights 0", "p:r_lights 1", "o:r_lights 0", "o:r_lights 1"]);
  assert.ok(asked.every((a) => a.all === 1));
  assert.equal(r.failed, 1);
  assert.match(r.line, /^FAIL MAP01 snap: the player's client: the ZxLitCycler held 2 drawn/);
  assert.doesNotMatch(r.line, /observer/);
  const clean = await judgeNetplay(set, "MAP01 snap", {},
    { ...deps, rows: async (c) => lit(c) });
  assert.equal(clean.failed, 0);
  assert.match(clean.line, /^PASS MAP01 snap: each client drew one light/);
});
