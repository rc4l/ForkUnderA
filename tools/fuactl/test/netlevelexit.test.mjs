// [Doruk-Aksoy] The netlevelexit scenario's maps, configs and message reading.
import test from "node:test";
import assert from "node:assert/strict";
import { BRAIN_TID, buildNetLevelExitPk3, buildNetMap, CONFIGS, exitLine, exitMessages, useFaults, voteConfigs } from "../scenarios/netlevelexit.mjs";

test("only MAP01 has the one-time exit switch and the brain", () => {
  const first = buildNetMap(true), next = buildNetMap(false);
  assert.ok(exitLine(first) >= 0);
  assert.equal(first.lines[exitLine(first)].repeatspecial, undefined);
  assert.ok(first.things.some((t) => t.id === BRAIN_TID));
  assert.equal(exitLine(next), -1);
  assert.ok(!next.things.some((t) => t.id === BRAIN_TID));
  assert.ok(buildNetLevelExitPk3().includes("LOADACS.txt"));
});

test("every config runs on snapshot level 3 alone", () => {
  for (const c of CONFIGS) assert.deepEqual([c.serverCvars.fua_snap, c.serverCvars.fua_snap_send, c.serverCvars.fua_snap_nolegacy], [1, 1, 3], c.name);
});

test("the vote config carries its own library, and is left out without one", () => {
  const [c] = voteConfigs({ name: "fuavote", data: Buffer.from("x") });
  assert.ok(c.wad.includes("fuavote.o"));
  assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
  assert.deepEqual(voteConfigs(null), []);
});

test("the names that exited are read from a log", () => {
  assert.deepEqual(exitMessages("Player exited the level.\nother\nTwo Words exited the level.\n"), ["Player", "Two Words"]);
  assert.deepEqual(exitMessages("nothing"), []);
});

test("a use fires one event naming its player", () => {
  const log = (player) => `zxexit kind 0 source 0 held 0 position 0 flags 0 skill -1 line ${exitLine(buildNetMap(true))} player ${player} tid 0 map <MAP02>\n`;
  assert.deepEqual(useFaults("u", log(1), 1, 0), []);
  assert.equal(useFaults("u", log(0), 1, 0).length, 1);
  assert.equal(useFaults("u", log(1) + log(1), 1, 0).length, 1);
  assert.deepEqual(useFaults("u", "", 1, 0), ["u: no event"]);
});
