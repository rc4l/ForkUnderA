// [Kaori-Chani] The suppression scenario: its fixture, how it reads a capture's commands, and
// which sends each level must stop.
import fs from "node:fs";
import test from "node:test";
import assert from "node:assert/strict";
import { SCRIPT } from "../src/acs.mjs";
import { commandNames, ENUMS } from "../src/netcap.mjs";
import { snapLevel } from "../scenarios/netburrow.mjs";
import { DECORATE, SCRIPTS, CONFIGS, STOPS_AT, DIE, TOGGLE, DORMANT, PILLAR, DIE_TID, TOGGLE_TID,
  DORMANT_TID, SPOT_TID, buildSuppressMap, buildSuppressPk3, actorIdOf, sendsOf, sendFaults,
  missingFaults }
  from "../scenarios/netsuppress.mjs";

const names = commandNames(fs.readFileSync(ENUMS, "utf8"));
const idOf = (table, name) =>
  Number(Object.keys(names[table]).find((k) => names[table][k] === name));
const SVC_EXT = idOf("SVC", "SVC_EXTENDEDCOMMAND");
// [Kaori-Chani] A capture line for a command naming net id `id`, as fua_netcap writes one.
const line = (name, id) => {
  const ext = name.startsWith("SVC2_") ? idOf("SVC2", name) : -1;
  const head = ext < 0 ? [idOf("SVC", name)] : [SVC_EXT, ext];
  const hex = [...head, id & 255, id >> 8].map((b) => b.toString(16).padStart(2, "0")).join("");
  return { id: head[0], ext, hex };
};

test("the monsters, the pillar and the spot, with the dormant one flagged", () => {
  for (const [cls, num] of [["ZxSupDie", DIE], ["ZxSupToggle", TOGGLE], ["ZxSupDormant", DORMANT],
    ["ZxSupPillar", PILLAR]])
    assert.ok(DECORATE.includes(`Actor ${cls}`) && DECORATE.includes(` ${num}`), cls);
  // [Kaori-Chani] BOUNCEONACTORS needs ALLOWBOUNCEONACTORS, or the bouncer explodes on the pillar.
  assert.match(DECORATE, /\+ALLOWBOUNCEONACTORS[\s\S]*\+BOUNCEONACTORS/);
  // [Kaori-Chani] Activating a dormant monster sets its tics to 1, so its Spawn state must loop.
  assert.match(DECORATE, /Spawn:\s+TROO A 10\s+Loop/);
  const things = buildSuppressMap().things;
  for (const [type, id] of [[DIE, DIE_TID], [TOGGLE, TOGGLE_TID], [DORMANT, DORMANT_TID]])
    assert.ok(things.some((t) => t.type === type && t.id === id), `${type}`);
  assert.equal(things.find((t) => t.id === DORMANT_TID).dormant, true);
  assert.ok(things.some((t) => t.type === PILLAR) && things.some((t) => t.id === SPOT_TID));
  assert.equal(SCRIPTS[0].type, SCRIPT.CLOSED);
  // [Kaori-Chani] Every word a number, so no special named but missing compiles to a no-op.
  assert.ok(SCRIPTS[0].code.every(Number.isInteger));
  assert.ok(buildSuppressPk3().toString("latin1").includes("decorate.txt"));
});

test("actorIdOf reads the net id after one id byte, or two for an extended command", () => {
  assert.equal(actorIdOf(line("SVC_MOVETHINGEXACT", 0x1234)), 0x1234);
  assert.equal(actorIdOf(line("SVC2_PLAYBOUNCESOUND", 0x0201)), 0x0201);
  assert.equal(actorIdOf({ ext: -1, hex: "2c" }), -1);
});

test("sendsOf counts the death's moves and the activations by actor, and every bounce", () => {
  const ids = { die: 5, toggle: 6, dormant: 7 };
  const lines = [line("SVC_MOVETHINGEXACT", 5), line("SVC_MOVETHINGEXACT", 9),
    line("SVC2_PLAYBOUNCESOUND", 9), line("SVC_THINGACTIVATE", 6), line("SVC_THINGDEACTIVATE", 6),
    line("SVC_THINGDEACTIVATE", 7), line("SVC_THINGACTIVATE", 9)];
  assert.deepEqual(sendsOf(lines, names, ids), { death: 1, bounce: 1, activation: 3 });
});

test("the bounce sound stops from level 2, the death's move and activations at level 3", () => {
  assert.deepEqual(STOPS_AT, { death: 3, bounce: 2, activation: 3 });
  const all = { death: 1, bounce: 2, activation: 3 }, none = { death: 0, bounce: 0, activation: 0 };
  assert.deepEqual(sendFaults(0, all), []);
  assert.deepEqual(sendFaults(2, { ...all, bounce: 0 }), []);
  assert.deepEqual(sendFaults(3, none), []);
  assert.deepEqual(sendFaults(2, all), ["2 bounce sounds went out at level 2"]);
  assert.deepEqual(sendFaults(3, { ...none, death: 1, activation: 3 }),
    ["1 exact moves at the death went out at level 3", "3 activations went out at level 3"]);
  assert.deepEqual(sendFaults(0, { ...all, death: 0 }),
    ["no exact moves at the death went out at level 0"]);
});

test("the configs are legacy and the snapshot at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.deepEqual(CONFIGS.map(snapLevel), [0, 2, 3]);
});

test("a fixture monster the server no longer lists is a fault", () => {
  assert.deepEqual(missingFaults({ die: 5, toggle: 6, dormant: 7 }), []);
  assert.deepEqual(missingFaults({ die: 5, toggle: -2, dormant: 7 }),
    ["the server lists no ZxSupToggle"]);
});
