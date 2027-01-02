import test from "node:test";
import assert from "node:assert/strict";
import { judgeAccounts, judgeLaunch } from "../scenarios/accountreload.mjs";

// [MGOOOOOO] The next copy's number after either reload is a fault, whichever copy the game began as.
test("accountreload fails a game that plays as another copy after a reload", () => {
  assert.deepEqual(judgeAccounts("x", [0, 0, 0]), { line: "PASS x: still copy 1 on this machine after each of 2 reloads", failed: 0 });
  assert.deepEqual(judgeAccounts("x", [1, 1, 0]), { line: "FAIL x: copy 2 on this machine plays as copy 1 after reload 2", failed: 1 });
  assert.equal(judgeAccounts("x", [0, 1, 2]).line, "FAIL x: copy 1 on this machine plays as copy 2 after reload 1");
});

test("accountreload asks the game before and after two reloads that each change the wads", async () => {
  const said = [], answers = [2, 2, 3];
  const c = { rpc: async (cmd) => { assert.equal(cmd, "app.instance"); return { instance: answers.shift() }; } };
  const r = await judgeLaunch(c, {}, "x", { wadPath: "C:/m.wad" }, { exec: async (_, text) => said.push(text), sleep: async () => {}, waitInLevel: async () => {} });
  assert.equal(said.length, 2);
  assert.match(said[0], /^wad_reload - C:\/m\.wad .*extra\.pk3 map=MAP01$/);
  assert.equal(said[1], "wad_reload - C:/m.wad map=MAP01");
  assert.equal(r.failed, 1);
});
