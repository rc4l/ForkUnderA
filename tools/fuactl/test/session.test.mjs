import { test } from "node:test";
import assert from "node:assert/strict";
import { goneBeforeBridge, withAttached } from "../src/session.mjs";

test("an engine gone before its bridge is named by its exit code or the signal that killed it", () => {
  assert.equal(goneBeforeBridge({ exitCode: null, signalCode: null }), null);
  assert.equal(goneBeforeBridge(null), null);
  assert.equal(goneBeforeBridge({ exitCode: null, signalCode: "SIGSEGV" }), "engine was killed by SIGSEGV before bridge came up");
  assert.match(goneBeforeBridge({ exitCode: 1, signalCode: null }), /^engine exited \(1\) before bridge came up$/);
});

test("a launch handed to a body is stopped whatever happens, a failed attach included", async () => {
  const stopped = [];
  const launch = async (opts) => ({ name: opts.name });
  const stop = async (inst) => { stopped.push(inst.name); };
  const closed = [];
  const connect = async (inst) => ({ close: () => closed.push(inst.name) });
  assert.equal(await withAttached({ name: "ok" }, async (c, inst) => `ran ${inst.name}`, { launch, connect, stop }), "ran ok");
  await assert.rejects(withAttached({ name: "refused" }, async () => "never", { launch, connect: async () => { throw new Error("connect ECONNREFUSED"); }, stop }), /ECONNREFUSED/);
  await assert.rejects(withAttached({ name: "threw" }, async () => { throw new Error("judged"); }, { launch, connect, stop }), /judged/);
  assert.deepEqual(stopped, ["ok", "refused", "threw"], "no engine outlives its scenario");
  assert.deepEqual(closed, ["ok", "threw"]);
});
