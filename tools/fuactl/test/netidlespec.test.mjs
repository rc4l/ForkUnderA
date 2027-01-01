// [MGOOOOOO] netidlespec's reading of the two consoles.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, idleSays } from "../scenarios/netidlespec.mjs";

test("the server says who it moved and the client how often it was warned", () => {
  const warn = "you will be forced to spectate due to inactivity\n";
  assert.deepEqual(idleSays("Player was AFK for 1 minute and has been moved", warn), { moved: true, warned: 1 });
  assert.deepEqual(idleSays("", warn + warn), { moved: false, warned: 2 });
  assert.ok(CONFIGS.every((c) => c.serverCvars.sv_afk2spec === 1));
});
