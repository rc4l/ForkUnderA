import { test } from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { buildNetSelfQueryPk3, judgeSelfQuery, JOIN_WITHIN_MS, CONFIGS } from "../scenarios/netselfquery.mjs";

const fine = { listed: true, serverLog: "Launcher challenge from: 127.0.0.1:10878\n", gamePort: 10878, joinMs: 3100, joinError: null };

test("the self-query map is one MAP01 with starts for the player and the late joiner", () => {
  assert.deepEqual(readPk3(buildNetSelfQueryPk3()).map((f) => f.name), ["maps/MAP01.wad"]);
  assert.deepEqual(CONFIGS, [{ name: "lan", players: 1 }]);
});

test("a server that ignored nobody and let a joiner in at once passes", () => {
  assert.deepEqual(judgeSelfQuery(fine), []);
  assert.deepEqual(judgeSelfQuery({ ...fine, joinMs: JOIN_WITHIN_MS }), []);
});

// [Doruk-Aksoy] The old build: its own answer read as an unknown challenge, loopback ignored and the joiner held out about ten seconds.
test("its own socket ignored, a slow or failed join and an unasked query each fail", () => {
  const ignored = "Unknown challenge (128) from 127.0.0.1:10878. Ignoring IP for 10 seconds.\n";
  assert.deepEqual(judgeSelfQuery({ ...fine, serverLog: ignored, joinMs: 9800 }), [
    "the server took its own answer for an unknown challenge and ignored loopback",
    "the late joiner took 9.8 s to get in, over 8 s",
  ]);
  assert.deepEqual(judgeSelfQuery({ ...fine, serverLog: "Unknown challenge (5) from 127.0.0.1:14879.\n" }), [], "a stranger's challenge on another port is not the server's own");
  assert.deepEqual(judgeSelfQuery({ ...fine, serverLog: "Unknown challenge (128) from 127.0.0.1:108781.\n" }), [], "a longer port is another port");
  assert.deepEqual(judgeSelfQuery({ ...fine, serverLog: undefined }), []);
  assert.deepEqual(judgeSelfQuery({ ...fine, joinError: "never joined" }), ["the late joiner never got in: never joined"]);
  assert.deepEqual(judgeSelfQuery({ ...fine, listed: false }), ["the server's browser made no row for its own address, so nothing was asked"]);
  assert.deepEqual(judgeSelfQuery({ ...fine, joinMs: NaN }), [`the late joiner took NaN s to get in, over ${JOIN_WITHIN_MS / 1000} s`]);
});
