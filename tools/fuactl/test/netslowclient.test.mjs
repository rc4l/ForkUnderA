// [Doruk-Aksoy] netslowclient's judge: a slow client's game must run nearly as many tics as the server's.
import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeAdvance, MIN_SHARE } from "../scenarios/netslowclient.mjs";

test("a client that keeps up with the server passes", () => {
  assert.equal(judgeAdvance("x", { serverTics: 385, clientTics: 380, playing: true }).failed, 0);
});

test("a client whose game ran at the share the old backlog left fails, naming both counts", () => {
  const r = judgeAdvance("x", { serverTics: 385, clientTics: 225, playing: true });
  assert.equal(r.failed, 1);
  assert.match(r.line, /225 tics to the server's 385/);
  assert.ok(225 / 385 < MIN_SHARE);
});

test("a server that ran nothing, or a client that left, fails", () => {
  assert.equal(judgeAdvance("x", { serverTics: 0, clientTics: 0, playing: true }).failed, 1);
  assert.match(judgeAdvance("x", { serverTics: 385, clientTics: 384, playing: false }).line, /left the game/);
});
