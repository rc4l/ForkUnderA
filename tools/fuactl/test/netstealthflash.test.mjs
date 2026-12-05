import { test } from "node:test";
import assert from "node:assert/strict";
import { alphaOf, judgeFlash, judgeNetplay, CONFIGS, SCRIPTS, WINDOW_TICS, SAMPLE_TICS } from "../scenarios/netstealthflash.mjs";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

// [Kaori-Chani] The server's own fade, sampled every two tics: opaque at the hit, 1.5/35 off a tic, at 0 by the 24th.
const fade = [0, ...Array.from({ length: WINDOW_TICS / SAMPLE_TICS }, (_, i) => Math.max(0, 1 - (i * SAMPLE_TICS * 1.5) / 35))];

test("script 1 hurts the stealth actor by one point", () => {
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 0, PCD.LSPEC1 + 2, SPECIAL.Thing_Damage, PCD.TERMINATE]);
});

// [Kaori-Chani] A snapshot client is read through its mirror, and a legacy copy does not stand in for one.
test("the stealth actor is read from its mirror under the snapshot", () => {
  const rows = [{ c: "ZXStealth", alpha: 0.5 }, { c: "ZXStealth", alpha: 0.25, mirror: 1 }, { c: "Other", alpha: 1 }];
  assert.equal(alphaOf(rows), 0.5);
  assert.equal(alphaOf(rows, true), 0.25);
  assert.equal(alphaOf([{ c: "ZXStealth", alpha: 0.5 }], true), null);
  assert.equal(alphaOf([{ c: "ZXStealth" }]), 1, "a row without an alpha is opaque");
});

test("a read that starts invisible, flashes and fades back passes", () => {
  assert.deepEqual(judgeFlash(fade), []);
  // [Kaori-Chani] A client a few tics behind, in 63rds, still passes.
  const late = [0, 0, 0, ...fade.slice(1, -2).map((a) => Math.round(a * 63) / 63)];
  assert.deepEqual(judgeFlash(late), []);
  // [Kaori-Chani] Runner A's server, whose first read landed 11 tics into the fade, flashed too.
  assert.deepEqual(judgeFlash([0, 0.529, 0.357, 0.186, 0.015, 0, 0]), []);
});

// [Kaori-Chani] A legacy client that takes the flash and never fades fails on its last read alone, the line the lan gate entries start.
test("a client stuck opaque after the hit fails only on its last read", () => {
  const stuck = [0, ...fade.slice(1).map(() => 1)];
  assert.deepEqual(judgeFlash(stuck).slice(0, -1), ["still visible at the end, alpha 1"]);
});

test("a read that never flashes, stays visible, starts visible or loses the actor fails", () => {
  const never = fade.map(() => 0);
  assert.deepEqual(judgeFlash(never).slice(0, 1), ["never flashed, peak 0"]);
  const lit = [1, ...fade.slice(1)];
  assert.deepEqual(judgeFlash(lit).slice(0, 1), ["visible before the hit, alpha 1"]);
  assert.match(judgeFlash(never).at(-1), /^read 0, 0/);
  assert.deepEqual(judgeFlash([0, null, 0], { mirror: true }), ["holds no mirror of the stealth actor"]);
});

// [Kaori-Chani] A bridge whose sim.tic jumps past each wait, so the judge's waits end at once.
function bridge() {
  let tic = 0;
  return { onEvent: () => () => {}, rpc: async (cmd) => (cmd === "sim.tic" ? { gametic: (tic += 1000) } : {}) };
}

test("a snap3 config reads each client's mirror before the hit and through the window, and labels its lines", async () => {
  let reads = 0, hit = false;
  const server = bridge();
  const rpc = server.rpc;
  server.rpc = async (cmd, args) => { if (JSON.stringify(args ?? "").includes("puke")) hit = true; return rpc(cmd, args); };
  // [Kaori-Chani] Each instance walks the fade from the hit on; the observer's mirror never flashes.
  const step = new Map();
  const rows = async (c, extra = {}) => {
    reads++;
    const i = hit ? (step.get(c) ?? 0) + 1 : 0;
    step.set(c, i);
    const alpha = c.dark ? 0 : fade[Math.min(i, fade.length - 1)];
    return [{ c: "ZXStealth", alpha, ...(extra.mirrors === 1 ? { mirror: 1 } : {}) }];
  };
  const out = { server: { c: server }, clients: [{ role: "player", player: 0, c: {} }, { role: "observer", player: 1, c: { dark: true } }] };
  const { lines, failed } = await judgeNetplay(out, "MAP01", { config: CONFIGS.find((c) => c.name === "snap3") }, { rows });
  assert.equal(failed, 1);
  assert.equal(reads, 3 * (1 + WINDOW_TICS / SAMPLE_TICS));
  assert.equal(lines[0], "PASS MAP01 server: the stealth actor flashed and faded back as the server's did");
  assert.equal(lines[1], "PASS MAP01 player player 0: the stealth actor flashed and faded back as the server's did");
  assert.match(lines[2], /^FAIL MAP01 observer player 1: never flashed, peak 0; read 0, 0/);
});

test("the configs are legacy and the snapshot netcode at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap, c.serverCvars.fua_snap_nolegacy]), [["legacy", 0, 0], ["snap", 1, 2], ["snap3", 1, 3]]);
});

// [Kaori-Chani] A config with no cvars runs the engine's default, the snapshot at level 2, so its clients are read through their mirrors, not the hidden legacy copy that never ticks.
test("a config with no cvars reads its clients through mirrors", async () => {
  const asked = [];
  const rows = async (c, extra = {}) => { asked.push(extra); return [{ c: "ZXStealth", alpha: 0 }]; };
  const out = { server: { c: bridge() }, clients: [{ role: "player", player: 0, c: {} }] };
  const { lines } = await judgeNetplay(out, "MAP01", { config: { name: "lan" } }, { rows });
  assert.deepEqual(asked.slice(0, 2), [{}, { mirrors: 1 }]);
  assert.equal(lines[1], "FAIL MAP01 player player 0: holds no mirror of the stealth actor");
});
