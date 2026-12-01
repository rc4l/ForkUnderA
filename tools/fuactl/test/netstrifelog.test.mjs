import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeMachine, buildStrifeLogPk3, LOG_TEXT, LOG_SCRIPT, CONFIGS } from "../scenarios/netstrifelog.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

test("the server passes once its script logged past SendToCommunicator, and clients are not judged", () => {
  assert.deepEqual(judgeMachine({ sl: "sl\n" }, { role: "server" }), []);
  assert.deepEqual(judgeMachine({}, { role: "server" }), ["script 1 never logged past SendToCommunicator ()"]);
  assert.deepEqual(judgeMachine({ sl: "slow" }, { role: "server" }), ["script 1 never logged past SendToCommunicator (slow)"]);
  assert.deepEqual(judgeMachine({}, { role: "player" }), []);
});

test("the pk3 bases its status bar on Strife's, carries LOG5 and calls SendToCommunicator 5", () => {
  const text = buildStrifeLogPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "sbarinfo.txt", "base Strife;", "log5.txt", LOG_TEXT, "Communicator"]) assert.ok(text.includes(name), name);
  const at = LOG_SCRIPT.indexOf(SPECIAL.SendToCommunicator);
  assert.deepEqual(LOG_SCRIPT.slice(at - 9, at + 1).filter((_, i) => i % 2 === 1), [5, 0, 0, 0, SPECIAL.SendToCommunicator]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap_nolegacy, 2);
});
