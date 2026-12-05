import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeProps, judgeNetplay, CONFIGS, PHASES, ACTORS, sixtyThirds } from "../scenarios/netactorprops.mjs";

const row = (x, mat, uni, mirror) => ({ c: "ZXPropsGlow", x, ...(mat ? { mat } : {}), ...(uni ? { uni } : {}), ...(mirror ? { mirror: 1 } : {}) });
const [set, dropped] = PHASES.map((p) => p.want);
// [Kaori-Chani] With each actor's stencil, gravity and alpha as the phase wants them.
const extras = ({ fill, grav, alpha, roll }) => ({ ...(fill ? { fill } : {}), ...(grav !== undefined ? { grav } : {}), ...(alpha !== undefined ? { alpha } : {}), ...(roll ? { roll } : {}) });
const held = (want, mirror) => ACTORS.map((a, i) => ({ ...row(a.x, want[i].mat, want[i].uni, mirror), ...extras(want[i]) }));

// [Kaori-Chani] Each actor is found by its x and held to its material and own uniform mask, absent meaning none.
test("each actor is held to its material and own uniforms", () => {
  assert.deepEqual(judgeProps(held(set), set), []);
  assert.deepEqual(judgeProps(held(dropped), dropped), []);
  assert.deepEqual(judgeProps(held(set), dropped), ["actor 1: own uniforms 1, not 0"]);
  const kept = held(set);
  kept[3] = row(896, "zxglow");
  assert.deepEqual(judgeProps(kept, set), ["actor 4: material zxglow, not none"]);
  assert.deepEqual(judgeProps(held(set).slice(1), set), ["holds no actor 1"]);
});

// [Kaori-Chani] Actor 2's stencil, gravity and alpha are held as the server set them, and below level 3 its mirror's
// alpha to the render word's 63rds, since the props tell an exact one only at level 3.
test("a stencil, a gravity and an alpha are held, the alpha exactly only where told", () => {
  const plain = held(set);
  plain[1] = row(512);
  assert.deepEqual(judgeProps(plain, set), ["actor 2: stencil 0x0, not 0xff8000", "actor 2: gravity 1, not 0.25", "actor 2: alpha 1, not 0.300"]);
  const word = held(set, true);
  word[1] = { ...word[1], alpha: Number(sixtyThirds(0.3).toFixed(3)) };
  word[2] = { ...word[2], alpha: Number(sixtyThirds(0.6).toFixed(3)) };
  assert.deepEqual(judgeProps(word, set, { mirror: true }), ["actor 2: alpha 0.302, not 0.300", "actor 3: alpha 0.603, not 0.600"]);
  assert.deepEqual(judgeProps(word, set, { mirror: true, exactAlpha: false }), []);
  assert.deepEqual(judgeProps(held(set, true), set, { mirror: true, exactAlpha: false }),
    ["actor 2: alpha 0.3, not 0.302", "actor 3: alpha 0.6, not 0.603"]);
});

// [Kaori-Chani] Actor 1's roll is held as the server set it, which a mirror has only from the props at level 3.
test("a roll is held", () => {
  const unrolled = held(set, true);
  unrolled[0] = row(256, "zxglow", 1, true);
  assert.deepEqual(judgeProps(unrolled, set, { mirror: true }), ["actor 1: roll 0, not 45"]);
});

// [Kaori-Chani] Actor 3's alpha is its only change, so a level-3 mirror never told its set draws the render word's 63rd.
test("an alpha alone, a set with nothing in its first flags byte, is held exactly at level 3", () => {
  const untold = held(set, true);
  untold[2] = { ...row(768, "zxglow", undefined, true), alpha: Number(sixtyThirds(0.6).toFixed(3)) };
  assert.deepEqual(judgeProps(untold, set, { mirror: true }), ["actor 3: alpha 0.603, not 0.600"]);
});

// [Kaori-Chani] A snapshot client is held to its mirrors, and a legacy copy at the same x does not stand in for one.
test("a snapshot client's mirrors are what it is held to", () => {
  assert.deepEqual(judgeProps(held(set), set, { mirror: true }), [1, 2, 3, 4].map((t) => `holds no mirror of actor ${t}`));
  assert.deepEqual(judgeProps(held(set, true), set, { mirror: true }), []);
  const copies = [...held(set), ...held(dropped, true)];
  assert.deepEqual(judgeProps(copies, dropped, { mirror: true }), []);
});

// [Kaori-Chani] A bridge whose sim.tic jumps past the settle, so the judge's waits end at once.
function bridge() {
  let tic = 0;
  return { onEvent: () => () => {}, rpc: async (cmd) => (cmd === "sim.tic" ? { gametic: (tic += 1000) } : {}) };
}

test("a snap3 config reads each client's mirrors in both phases and labels its lines", async () => {
  const asked = [];
  // [Kaori-Chani] The server's bridge counts its pukes, so each read knows its phase; the player's mirror keeps the first.
  let phase = -1;
  const server = bridge();
  const rpc = server.rpc;
  server.rpc = async (cmd, args) => { if (JSON.stringify(args ?? "").includes("puke")) phase++; return rpc(cmd, args); };
  const rows = async (c, extra = {}) => {
    asked.push(extra);
    return held(c.stale ? set : PHASES[phase].want, extra.mirrors === 1);
  };
  const out = { server: { c: server }, clients: [{ role: "player", player: 0, c: { stale: true } }, { role: "observer", player: 1, c: {} }] };
  const { lines, failed } = await judgeNetplay(out, "MAP01", { config: CONFIGS.find((c) => c.name === "snap3") }, { rows });
  assert.equal(failed, 1);
  const pass = "each actor holds the server's material, own uniforms, stencil, gravity, alpha and roll";
  assert.deepEqual(lines, [`PASS MAP01 server: ${pass}`, "FAIL MAP01 player player 0: dropped: actor 1: own uniforms 1, not 0",
    `PASS MAP01 observer player 1: ${pass}`]);
  // [Kaori-Chani] Each phase reads all three once; the second reads the stale player again on each of its six retries.
  const retries = Array(6).fill({ mirrors: 1 });
  assert.deepEqual(asked, [{}, { mirrors: 1 }, { mirrors: 1 }, {}, { mirrors: 1 }, { mirrors: 1 }, ...retries]);
});

test("the configs are legacy and the snapshot netcode at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap, c.serverCvars.fua_snap_nolegacy]), [["legacy", 0, 0], ["snap", 1, 2], ["snap3", 1, 3]]);
});
