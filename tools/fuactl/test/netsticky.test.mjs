import { test } from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, readsMirrors, judgeCopy, judgeWalking, judgeViewAlpha, VIEW_ALPHA } from "../scenarios/netsticky.mjs";

test("the configs are legacy, the snapshot at levels 2 and 3, and legacy at 100 ms of ping", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.serverCvars.fua_snap, c.serverCvars.fua_snap_nolegacy]), [["legacy", 0, 0], ["snap", 1, 2], ["snap3", 1, 3], ["ping100", 0, 0]]);
});

// [Kaori-Chani] A config with no cvars runs the engine's default, the snapshot, so its clients are read through their mirrors.
test("only a config that turns the snapshot off reads no mirrors", () => {
  assert.deepEqual(CONFIGS.map(readsMirrors), [false, true, true, false]);
  assert.equal(readsMirrors({ name: "lan" }), true);
});

test("a drill on its host at the server's offset passes, one a ping behind fails", () => {
  const server = [{ c: "ZXNetStick", x: 110, y: 256, z: 24, sprite: "BAL1B" }, { c: "ZXNetWalker", x: 100, y: 256, z: 0 }];
  assert.deepEqual(judgeCopy("MAP03", server, server), []);
  const behind = [{ c: "ZXNetStick", x: 102, y: 256, z: 24, sprite: "BAL1B" }, { c: "ZXNetWalker", x: 100, y: 256, z: 0 }];
  assert.match(judgeCopy("MAP03", server, behind)[0], /^its drill sits \(2\.0, 0\.0, 24\.0\) from its host, 8\.0 off/);
});

test("mid-walk the player's client is judged by its mirror against the body it predicts", () => {
  const server = [{ c: "ZXNetStick", x: 30, y: 64, z: 24 }, { c: "DoomPlayer", player: 0, x: 40, y: 64, z: 0 }];
  const drawn = [{ c: "ZXNetStick", x: 0, y: 64, z: 24 }, { c: "ZXNetStick", x: 40, y: 64, z: 24, mirror: 1 }, { c: "DoomPlayer", player: 0, x: 50, y: 64, z: 0 }];
  assert.deepEqual(judgeWalking("MAP02", server, drawn), []);
  drawn[1].x = 34;
  assert.match(judgeWalking("MAP02", server, drawn)[0], /^mid-walk the player's client drew its drill 6\.0 off/);
});

test("the player's own view draws the drill at its StickHostAlpha, the observer's at its alpha", () => {
  const clients = [{ role: "player", player: 0 }, { role: "observer", player: 1 }];
  const drill = (extra = {}) => [{ c: "ZXNetStick", alpha: 1, ...extra }];
  assert.deepEqual(judgeViewAlpha(clients, [drill({ valpha: VIEW_ALPHA }), drill()]), []);
  assert.deepEqual(judgeViewAlpha(clients, [drill(), drill()]), ["player player 0's own view draws its drill at 1, not 0.25"]);
  assert.deepEqual(judgeViewAlpha(clients, [drill({ valpha: VIEW_ALPHA }), []]), ["observer player 1 holds no drill"]);
});
