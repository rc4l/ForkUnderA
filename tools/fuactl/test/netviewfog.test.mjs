// [Doruk-Aksoy] The online view fog template: its scripts run where the judge expects, the console lines and netcap it reads parse as the engine prints them, and its configurations are on the snapshot netcode.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { SCRIPTF } from "../src/acs.mjs";
import { buildNetViewFogPk3, SCRIPTS, CONFIGS, SVC2_FUASETVIEWFOG, parseFogStates, fogFaults, countFogCommands } from "../scenarios/netviewfog.mjs";

const PRINTED = [
  "everyone's: on 0x102030 128.0 to 256.0, drawn 128.0 to 256.0, centre view curve smooth vscale 1.00 churn 0.0/64.0/0.0",
  "own: clearing 0x405060 64.0 to 128.0, drawn 900.0 to 2000.0, clearing 2 of 10 tics, centre view curve smooth vscale 1.00 churn 0.0/64.0/0.0",
  "fua_viewfog: drawing own",
].join("\n");

test("the pk3 holds the map, and the own and CLIENTSIDE scripts are ones a client may puke", () => {
  assert.deepEqual(readPk3(buildNetViewFogPk3()).map((f) => f.name), ["maps/MAP01.wad"]);
  assert.equal(SCRIPTS.find((s) => s.number === 2).flags, SCRIPTF.NET);
  assert.equal(SCRIPTS.find((s) => s.number === 3).flags, SCRIPTF.NET | SCRIPTF.CLIENTSIDE);
  assert.ok(SCRIPTS.filter((s) => ![2, 3].includes(s.number)).every((s) => !s.flags));
});

test("every configuration runs two players on snapshots, one with the legacy commands off", () => {
  assert.ok(CONFIGS.every((c) => c.players === 2 && c.serverCvars.fua_snap === 1 && c.serverCvars.fua_snap_send === 1));
  assert.ok(CONFIGS.some((c) => c.serverCvars.fua_snap_nolegacy === 3));
});

test("fua_viewfog's lines parse into each slot and the one drawn", () => {
  const s = parseFogStates(PRINTED);
  assert.deepEqual(s.everyone, { state: "on", rgb: 0x102030, start: 128, end: 256 });
  assert.deepEqual(s.own, { state: "clearing", rgb: 0x405060, start: 64, end: 128 });
  assert.equal(s.drawing, "own");
  const off = parseFogStates("everyone's: off, centre view curve smooth vscale 1.00 churn 0.0/64.0/0.0");
  assert.deepEqual(off.everyone, { state: "off", rgb: null, start: null, end: null });
  assert.equal(off.own, null);
});

test("a fog as wanted has no faults, and each field that differs or a slot not printed is named", () => {
  const s = parseFogStates(PRINTED);
  assert.deepEqual(fogFaults(s, { everyone: { state: "on", rgb: 0x102030, start: 128 } }, "p0"), []);
  const faults = fogFaults(s, { everyone: { rgb: 0x708090, end: 192 } }, "p0");
  assert.deepEqual(faults, ["p0's everyone fog has rgb 0x102030, not 0x708090", "p0's everyone fog has end 256, not 192"]);
  assert.deepEqual(fogFaults(parseFogStates(""), { own: { state: "off" } }, "p1"), ["p1 prints no own fog"]);
});

test("only the server's view fog commands are counted from a netcap", () => {
  const text = [`0 1 2 232 ${SVC2_FUASETVIEWFOG} 3`, `0 1 2 232 ${SVC2_FUASETVIEWFOG} 3`, "0 1 2 232 75 1", `0 1 2 ${SVC2_FUASETVIEWFOG} 0 1`, "short"].join("\r\n");
  assert.equal(countFogCommands(text), 2);
  assert.equal(countFogCommands(""), 0);
});
