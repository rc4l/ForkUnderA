import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeSplash, judgeNetplay, CONFIGS, SMALL_CLIP } from "../scenarios/netsmallclip.mjs";

const splash = (netid, clip, mirror) => ({ c: "ZXSmallSplash", netid, clip, ...(mirror ? { mirror: 1 } : {}) });

// [Kaori-Chani] A legacy client is held to the clip alone; a snapshot client must hold the splash's mirror as well, at the clip.
test("a snapshot client's splash mirror is held to the clip and must be there", () => {
  assert.deepEqual(judgeSplash([splash(85, SMALL_CLIP)]), []);
  assert.deepEqual(judgeSplash([splash(85, SMALL_CLIP)], { mirror: true }), ["holds no mirror of the small splash"]);
  assert.deepEqual(judgeSplash([splash(85, 0, true)], { mirror: true }), ["splash 85 sinks 0 units, not 12"]);
  assert.deepEqual(judgeSplash([splash(85, SMALL_CLIP, true)], { mirror: true }), []);
  assert.deepEqual(judgeSplash([], { mirror: true }), ["holds no small splash"]);
});

// [Kaori-Chani] A bridge whose sim.tic jumps past the settle, so the judge's wait ends at once.
function bridge() {
  let tic = 0;
  return { onEvent: () => () => {}, rpc: async (cmd) => (cmd === "sim.tic" ? { gametic: (tic += 1000) } : {}) };
}

test("a snap config reads each client's mirrors and labels its lines", async () => {
  const asked = [];
  const rows = async (c, extra = {}) => { asked.push(extra); return [splash(85, c.clip, extra.mirrors === 1)]; };
  const set = { server: { c: { ...bridge(), clip: SMALL_CLIP } },
    clients: [{ role: "player", player: 0, c: { clip: 0 } }, { role: "observer", player: 1, c: { clip: SMALL_CLIP } }] };
  const snap = CONFIGS.find((c) => c.name === "snap3");
  const { lines, failed } = await judgeNetplay(set, "MAP01", { config: snap }, { rows });
  assert.equal(failed, 1);
  assert.deepEqual(lines, ["PASS MAP01 server: its splash sinks 12 units", "FAIL MAP01 player player 0: splash 85 sinks 0 units, not 12",
    "PASS MAP01 observer player 1: its splash sinks 12 units"]);
  assert.deepEqual(asked, [{}, { mirrors: 1 }, { mirrors: 1 }]);
});

test("the configs are legacy and the snapshot netcode at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap, c.serverCvars.fua_snap_nolegacy]), [["legacy", 0, 0], ["snap", 1, 2], ["snap3", 1, 3]]);
});

// [Kaori-Chani] A config with no cvars runs the engine's default, the snapshot at level 2, so its clients are read through their mirrors.
test("a config with no cvars reads its clients through mirrors", async () => {
  const asked = [];
  const rows = async (c, extra = {}) => { asked.push(extra); return [splash(85, SMALL_CLIP, false)]; };
  const set = { server: { c: { ...bridge(), clip: SMALL_CLIP } }, clients: [{ role: "player", player: 0, c: {} }] };
  const { lines } = await judgeNetplay(set, "MAP01", { config: { name: "lan" } }, { rows });
  assert.deepEqual(asked, [{}, { mirrors: 1 }]);
  assert.equal(lines[1], "FAIL MAP01 player player 0: holds no mirror of the small splash");
});
