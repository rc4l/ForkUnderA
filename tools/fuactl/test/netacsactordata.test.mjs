import { test } from "node:test";
import assert from "node:assert/strict";
import { STEPS, LATE, DEFAULT, judgeMachine, buildNetActorDataPk3 } from "../scenarios/netacsactordata.mjs";
import { refOf } from "../scenarios/acshandles.mjs";

// [Doruk-Aksoy] Script 1's log as acsactordata wants it, with the full barrel's one warning.
const d1 = `d1 1 3 3 1 -9 0 1 4 1 ${refOf(21)} ${refOf(21)} 0 0 64 0 1 9 5 0\nfua_SetActorData: a ExplosiveBarrel already carries 64 keys, so "k64" was not set.`;
// [Doruk-Aksoy] Script 7's log on each side: the probe's key, the client-side-only probe's and the gun's.
const d7 = { server: "d7 21 -7 5", player: "d7 -7 4 5", observer: "d7 -7 4 -7" };

test("script 1 runs everywhere, the server alone sets its value and removes the barrel, the clients alone read, and 7 runs everywhere", () => {
  assert.deepEqual(STEPS.map((s) => [s.script, s.clients !== false, s.server !== false]), [[1, true, true], [4, false, true], [5, true, false], [7, true, true]]);
  assert.deepEqual(LATE.map((s) => s.script), [5]);
});

test("each machine: its own store, the server's value never on a client, the removed barrel's values gone", () => {
  assert.deepEqual(judgeMachine({ d1, d4: "d4 1", d7: d7.server }, { role: "server" }), []);
  assert.match(judgeMachine({ d1, d4: "d4 0", d7: d7.server }, { role: "server" }).join(), /took 0/);
  assert.deepEqual(judgeMachine({ d1, d5: `d5 ${DEFAULT} -1 0`, d7: d7.player }, { role: "player" }), []);
  assert.match(judgeMachine({ d1, d5: "d5 77 -1 0", d7: d7.observer }, { role: "observer" }).join(), /server's value as 77/);
  assert.match(judgeMachine({ d1, d5: `d5 ${DEFAULT} 9 1`, d7: d7.player }, { role: "player" }).join(), /read 9, has 1/);
  assert.deepEqual(judgeMachine({ d5: `d5 ${DEFAULT} -1 0` }, { role: "latejoin" }), []);
});

test("DECORATE's writes: a plain actor's on the server alone, a client-side-only one's on its client, the gun's on the player's machines", () => {
  assert.deepEqual(judgeMachine({ d1, d5: `d5 ${DEFAULT} -1 0`, d7: d7.observer }, { role: "observer" }), []);
  assert.match(judgeMachine({ d1, d4: "d4 1", d7: "d7 21 4 5" }, { role: "server" }).join(), /client-side-only probe's key as 4/);
  assert.match(judgeMachine({ d1, d5: `d5 ${DEFAULT} -1 0`, d7: "d7 -7 4 -7" }, { role: "player" }).join(), /gun's key as -7, not 5/);
  assert.match(judgeMachine({ d1, d5: `d5 ${DEFAULT} -1 0` }, { role: "player" }).join(), /script d7 logged nothing/);
});

test("the pk3 builds", () => {
  assert.ok(buildNetActorDataPk3().toString("latin1").includes("maps/MAP01.wad"));
});
