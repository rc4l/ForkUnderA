import { test } from "node:test";
import assert from "node:assert/strict";
import { WRITES, READS, CLIENT_WRITE, STEPS, LATE, judgeMachine, buildNetPlayerFieldsPk3 } from "../scenarios/netacsplayerfields.mjs";

const ONE = 65536;
const line = (tag, checks) => `${tag} ${checks.map((c) => c.want).join(" ")}`;
const logs = { n1: line("n1", WRITES), n2: line("n2", READS), n3: line("n3", CLIENT_WRITE), n2b: line("n2", READS) };

test("the server writes, every machine reads, a client tries its own write, then all read again; a late joiner reads", () => {
  assert.deepEqual(STEPS.map((s) => [s.script, s.clients !== false, s.server !== false]), [[11, false, true], [12, true, true], [13, true, false], [12, true, true]]);
  assert.deepEqual(LATE.map((s) => [s.script, s.server]), [[12, false]]);
});

test("each machine passes with the reads, and fails on a missing write, an accepted client write or a stale read", () => {
  assert.deepEqual(judgeMachine(logs, { role: "server" }), []);
  assert.deepEqual(judgeMachine(logs, { role: "observer" }), []);
  assert.deepEqual(judgeMachine({ n2: logs.n2 }, { role: "latejoin" }), []);
  assert.match(judgeMachine({ ...logs, n1: "" }, { role: "server" }).join(), /n1 logged nothing/);
  assert.match(judgeMachine({ ...logs, n3: "n3 1" }, { role: "player" }).join(), /SetField\(UseRange\) read 1, not 0/);
  const stale = logs.n2b.replace(String(100 * ONE), String(64 * ONE));
  assert.match(judgeMachine({ ...logs, n2b: stale }, { role: "observer" }).join(), /after the clients' writes, UseRange read/);
});

test("the server must walk and the player's client must predict the server's speed within 35%", () => {
  assert.deepEqual(judgeMachine({ ...logs, n4: `n4 ${4 * ONE}` }, { role: "server" }), []);
  assert.match(judgeMachine({ ...logs, n4: "n4 0" }, { role: "server" }).join(), /walked at 0/);
  assert.deepEqual(judgeMachine({ ...logs, n4: `n4 ${5.2 * ONE}` }, { role: "player" }, 4 * ONE), []);
  assert.match(judgeMachine({ ...logs, n4: `n4 ${8 * ONE}` }, { role: "player" }, 4 * ONE).join(), /predicted speed 8 differs from the server's 4/);
});

test("the pk3 builds with the map's netgame starts and the DECORATE", () => {
  const text = buildNetPlayerFieldsPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("decorate.txt"));
});
