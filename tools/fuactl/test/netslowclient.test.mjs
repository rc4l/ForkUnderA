// [Doruk-Aksoy] netslowclient's judge: a slow client's game must run nearly as many tics as the server's.
import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeAdvance, CONFIGS, MIN_SHARE, STALL_US } from "../scenarios/netslowclient.mjs";

const slow = { playing: true, frameMs: STALL_US / 1000 + 4, threadedTics: 70, threaded: true };

test("a client that keeps up with the server passes", () => {
  assert.equal(judgeAdvance("x", { ...slow, serverTics: 385, clientTics: 380 }).failed, 0);
  assert.equal(judgeAdvance("x", { ...slow, serverTics: 385, clientTics: 380, threadedTics: 0, threaded: false }).failed, 0);
});

test("a client whose game ran at the share the old backlog left fails, naming both counts", () => {
  const r = judgeAdvance("x", { ...slow, serverTics: 385, clientTics: 225 });
  assert.equal(r.failed, 1);
  assert.match(r.line, /225 tics to the server's 385/);
  assert.ok(225 / 385 < MIN_SHARE);
});

test("a server that ran nothing, or a client that left, fails", () => {
  assert.equal(judgeAdvance("x", { ...slow, serverTics: 0, clientTics: 0 }).failed, 1);
  assert.match(judgeAdvance("x", { ...slow, serverTics: 385, clientTics: 384, playing: false }).line, /left the game/);
});

test("a client whose frames were never slowed, or whose tics ran the other way, fails", () => {
  const ran = { ...slow, serverTics: 385, clientTics: 385 };
  for (const frameMs of [7, NaN]) assert.match(judgeAdvance("x", { ...ran, frameMs }).line, /never slowed them/);
  for (const threadedTics of [0, NaN]) assert.match(judgeAdvance("x", { ...ran, threadedTics }).line, /ran on the game thread, with fua_client_gamethread 1/);
  assert.match(judgeAdvance("x", { ...ran, threaded: false }).line, /with fua_client_gamethread 0/);
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.clientCvars.fua_client_gamethread]), [["slow", 1], ["slowinline", 0]]);
});
