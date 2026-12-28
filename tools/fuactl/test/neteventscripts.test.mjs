// [Doruk-Aksoy] The neteventscripts scenario's configs and what it reads off a client.
import test from "node:test";
import assert from "node:assert/strict";
import { clientStarts, CONFIGS, healthFaults, hitStarts, SERVER_ORDER } from "../scenarios/neteventscripts.mjs";

test("every config runs two clients on snapshot level 3 alone", () => {
  for (const c of CONFIGS) assert.deepEqual([c.players, c.serverCvars.fua_snap, c.serverCvars.fua_snap_send, c.serverCvars.fua_snap_nolegacy], [2, 1, 1, 3], c.name);
});

test("the server starts every script but the clientside one", () => {
  assert.ok(SERVER_ORDER.length > 0 && !SERVER_ORDER.includes("cs"));
});

test("a clientside start is read with its activator's class, or none", () => {
  assert.deepEqual(hitStarts("X", 30, 20), ["11 20 X", "12 30 X"]);
  assert.deepEqual(clientStarts("zxcs 11 40 10 class ZXEventPost\nzxcs 12 40 0 class \nzxev one40 11 40 10\n"), ["11 40 ZXEventPost", "12 40 "]);
});

test("a machine holding the wrong health is named", () => {
  const right = [{ c: "ZXEventPost", health: 990 }, { c: "ZXEventPlayer", health: 90 }];
  assert.deepEqual(healthFaults("x", right), []);
  assert.deepEqual(healthFaults("x", right.slice(1)), ["x holds no ZXEventPost with 990 health"]);
  assert.equal(healthFaults("x", []).length, 2);
});
