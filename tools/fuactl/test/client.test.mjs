import { test } from "node:test";
import assert from "node:assert/strict";
import net from "node:net";
import { Worker } from "node:worker_threads";
import { BridgeClient, helloTimeoutMessage } from "../src/client.mjs";

// [Doruk-Aksoy] A healthy engine in a thread of its own: it answers each request 30 ms on, whatever holds this thread.
const ENGINE = `
const net = require("node:net"), { parentPort } = require("node:worker_threads");
net.createServer((s) => {
  s.on("error", () => {});
  s.on("data", (d) => { for (const line of String(d).split("\\n").filter(Boolean)) setTimeout(() => s.write(JSON.stringify({ id: JSON.parse(line).id, ok: true, result: { gametic: 1 } }) + "\\n"), 30); });
}).listen(0, "127.0.0.1", function () { parentPort.postMessage(this.address().port); });`;

// [rc4l] Two fuactl commands at once ended one with a bare "hello timeout"; a connection the engine takes but never greets now says what that can mean.
test("a connection that is never greeted says why it waited", async () => {
  const held = [];
  const server = net.createServer((s) => held.push(s));
  await new Promise((r) => server.listen(0, "127.0.0.1", r));
  const c = new BridgeClient();
  try {
    await c.connect(server.address().port);
    await assert.rejects(c.waitHello(50), (e) => e.message === helloTimeoutMessage(50));
  } finally {
    c.close();
    for (const s of held) s.destroy();
    server.close();
  }
  assert.match(helloTimeoutMessage(1500), /^hello timeout: .* within 1\.5 s; it is still starting, hung \(`fuactl hang --port P` says where\), or an older build whose bridge serves one client at a time/);
});

// [rc4l] nuts.wad with Complex Doom ran 6-second frames, and every rpc timed out with no hint of the stretch that fixed it.
test("an rpc timeout names the command, the wait, the stretch and the hang check", async () => {
  const { rpcTimeoutMessage } = await import("../src/client.mjs");
  const m = rpcTimeoutMessage("console.exec", 8000);
  assert.match(m, /^rpc timeout: console\.exec got no answer within 8 s/);
  assert.match(m, /FUACTL_TIMEOUT_SCALE=N/);
  assert.match(m, /fuactl hang --port P/);
});

// [Doruk-Aksoy] An engine launched with a slow cvar, or switched to one from its console, gets its waits stretched until the cvar goes back.
test("an engine's waits stretch while it holds a slow cvar, from its launch or its console", async () => {
  const sent = [];
  const c = new BridgeClient();
  c.sock = { write: (line) => sent.push(line) };
  assert.equal(c.scaled(8000), 8000);
  c.noteCvars({ fua_dg_spirv_optimize: 1, snd_sfxvolume: 0 });
  assert.equal(c.scaled(8000), 32000);
  const calls = [c.rpc("console.exec", { text: "fua_dg_spirv_optimize 0" })];
  assert.equal(c.scaled(8000), 8000);
  calls.push(c.rpc("console.exec", { text: "fua_dg_spirv_optimize 1" }));
  assert.equal(c.scaled(8000), 32000);
  calls.push(c.rpc("sim.tic"));
  assert.equal(c.scaled(8000), 32000);
  assert.equal(sent.length, 3);
  for (const { reject } of c.pending.values()) reject(new Error("done"));
  for (const p of calls) await assert.rejects(p, /done/);
});

// [Doruk-Aksoy] A suite's scenarios share one process, and one that held it past another's 8 s (UZDoom run to its end) failed the other on an answer already in its socket.
test("an answer that came while this process was held is read, not timed out", async () => {
  const engines = [new Worker(ENGINE, { eval: true }), new Worker(ENGINE, { eval: true })];
  const [holder, waiter] = [new BridgeClient(), new BridgeClient()];
  try {
    const ports = await Promise.all(engines.map((w) => new Promise((r) => w.once("message", r))));
    await holder.connect(ports[0]);
    await waiter.connect(ports[1]);
    for (let i = 0; i < 3; i++) {
      const own = holder.rpc("sim.tic");
      await new Promise((r) => setTimeout(r, 15));
      const answer = waiter.rpc("sim.tic", {}, 100);
      const settled = assert.doesNotReject(answer);
      await own;
      Atomics.wait(new Int32Array(new SharedArrayBuffer(4)), 0, 0, 200);
      await settled;
      assert.deepEqual(await answer, { gametic: 1 });
    }
  } finally {
    holder.close();
    waiter.close();
    await Promise.all(engines.map((w) => w.terminate()));
  }
});

test("an engine that never answers still times out", async () => {
  const c = new BridgeClient();
  c.sock = { write: () => {} };
  await assert.rejects(c.rpc("sim.tic", {}, 20), /^Error: rpc timeout: sim\.tic/);
  assert.equal(c.pending.size, 0);
  await assert.rejects(c.waitEvent("stepped", 20), /event timeout: stepped/);
});
