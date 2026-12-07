// [Kaori-Chani] The mirror-lights scenario: its lit cycler and GLDEFS, the light count at its
// spot, and the toggle's judge.
import test from "node:test";
import assert from "node:assert/strict";
import { CYCLER, CYCLER_SPOT, LIGHT_NEAR, DECORATE, GLDEFS, CONFIGS, buildMirrorLightsMap,
  buildMirrorLightsPk3, lightsAt, judgeToggle, judgeNetplay }
  from "../scenarios/netmirrorlights.mjs";

const [X, Y] = CYCLER_SPOT;

test("the cycler changes state every 3 tics, lit by a GLDEFS point light, at its spot", () => {
  assert.ok(DECORATE.includes(`actor ${CYCLER} 20393`));
  assert.match(DECORATE, /Spawn:\n\t\tBAL1 AB 3\n\t\tLoop/);
  assert.match(GLDEFS, /pointlight ZXCYCLERLIGHT/);
  assert.ok(GLDEFS.includes(`object ${CYCLER}\n{\n  frame BAL1 { light ZXCYCLERLIGHT }`));
  assert.ok(buildMirrorLightsMap().things.some((t) => t.type === 20393 && t.x === X && t.y === Y));
  const text = buildMirrorLightsPk3().toString("latin1");
  assert.ok(text.includes("decorate.txt") && text.includes("gldefs.txt"));
});

test("the configs run legacy as the control, then levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 2);
  assert.equal(CONFIGS[2].serverCvars.fua_snap_nolegacy, 3);
});

test("lightsAt counts the dynamic lights on the cycler's spot only", () => {
  const light = (dx) => ({ c: "DynamicLight", x: X + dx, y: Y });
  const rows = [light(0), light(LIGHT_NEAR), light(LIGHT_NEAR + 1), { c: CYCLER, x: X, y: Y }];
  assert.equal(lightsAt(rows), 2);
  assert.equal(lightsAt(undefined), 0);
});

test("judgeToggle wants a light before, none with r_lights 0, one with r_lights 1", () => {
  assert.deepEqual(judgeToggle({ before: 1, off: 0, on: 1 }), []);
  assert.deepEqual(judgeToggle({ before: 0, off: 0, on: 0 }),
    [`the ${CYCLER} held no light before the toggle, so nothing was tested`]);
  assert.deepEqual(judgeToggle({ before: 1, off: 1, on: 0 }),
    [`r_lights 0 left 1 light on the ${CYCLER}`, `r_lights 1 gave the ${CYCLER} no light back`]);
  assert.deepEqual(judgeToggle({ before: 1, off: 2, on: 1 }),
    [`r_lights 0 left 2 lights on the ${CYCLER}`]);
});

test("judgeNetplay toggles r_lights on each client in turn and judges its counts", async () => {
  const set = { server: { c: "s", role: "server" },
    clients: [{ c: "p", role: "player", player: 0 }, { c: "o", role: "observer", player: 1 }] };
  const sent = [], lit = { p: true, o: true };
  const rows = async (c) => (lit[c] ? [{ c: "DynamicLight", x: X, y: Y }] : []);
  const stuck = { waitTics: async () => {}, rows,
    exec: async (c, text) => {
      sent.push(`${c}:${text}`);
      if (c === "p") lit.p = text === "r_lights 1";
    } };
  const r = await judgeNetplay(set, "MAP01 snap3", {}, stuck);
  assert.deepEqual(sent, ["p:r_lights 0", "p:r_lights 1", "o:r_lights 0", "o:r_lights 1"]);
  assert.equal(r.failed, 1);
  assert.match(r.line, /^FAIL MAP01 snap3: the observer's client: r_lights 0 left 1 light/);
  lit.p = lit.o = true;
  const toggles = { waitTics: async () => {}, rows,
    exec: async (c, text) => { lit[c] = text === "r_lights 1"; } };
  const clean = await judgeNetplay(set, "MAP01 snap3", {}, toggles);
  assert.equal(clean.failed, 0);
  assert.match(clean.line, /^PASS MAP01 snap3: each client dropped/);
});
