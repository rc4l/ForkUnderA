import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { buildClientSetupPk3, DECORATE, ACTORS, CONFIGS, PLACED_ED, setupLines, setupWant, setupFaults, glowFaults } from "../scenarios/netclientsetup.mjs";

test("the ClientSetup template's classes log from the label, the moved one passes it, the child inherits it and the off one stops it", () => {
  assert.match(DECORATE, /actor ZxSetupNear\n\{[\s\S]*ClientSetup:\n {4}TNT1 A 0 A_ClientsideACSExecute\("ZxSetupLog"\)\n {4}Stop/);
  assert.match(DECORATE, /actor ZxSetupMoved\n\{[\s\S]*Moved:\n {4}POSS B 4\n {4}Goto ClientSetup\n {2}ClientSetup:\n[\s\S]*Goto Idle/);
  assert.match(DECORATE, /actor ZxSetupChild : ZxSetupNear \{\}/);
  assert.match(DECORATE, /actor ZxSetupOff : ZxSetupNear\n\{\n {2}States\n {2}\{\n {2}ClientSetup:\n {4}Stop/);
  assert.match(DECORATE, /actor ZxSetupGlow\n\{\n {2}\+CLIENTSIDEONLY/);
  const files = Object.fromEntries(readPk3(buildClientSetupPk3()).map((f) => [f.name, f.data]));
  const lumps = readWad(files["maps/MAP01.wad"]);
  const behavior = lumps.find((l) => l.name === "BEHAVIOR").data;
  for (const name of ["ZxSetupLog", "Moved", ...ACTORS.map((a) => a.cls)]) assert.ok(behavior.includes(Buffer.from(`${name}\0`, "latin1")), name);
  assert.match(lumps.find((l) => l.name === "TEXTMAP").data.toString(), new RegExp(`type = ${PLACED_ED};[\\s\\S]*id = 10;|id = 10;[\\s\\S]*type = ${PLACED_ED};`));
  assert.match(files["mapinfo.txt"].toString(), /20520 = ZxSetupPlaced/);
});

test("the ClientSetup judge counts each actor's runs by tid and names strays", () => {
  const tids = setupLines("zxsetup 10\nzxsetup 11\nnoise\nzxsetup 12\nzxsetup 13\nzxsetup 14\nzxsetup 16\n");
  assert.deepEqual(tids, [10, 11, 12, 13, 14, 16]);
  assert.deepEqual(setupFaults("c", tids, setupWant(1)), []);
  assert.deepEqual(setupWant(1, 0), { 10: 1, 11: 1, 12: 1, 13: 1, 14: 1, 15: 0, 16: 0 });
  assert.match(setupFaults("c", [...tids, 11], setupWant(1))[0], /^c ran ZxSetupNear's ClientSetup 2 times, not 1$/);
  assert.match(setupFaults("c", tids, setupWant(0))[0], /ZxSetupPlaced's ClientSetup 1 times, not 0/);
  assert.match(setupFaults("c", [...tids, 0], setupWant(1))[0], /1 times with no actor's tid \(0\)/);
});

test("the ClientSetup judge wants the glow class inert", () => {
  assert.deepEqual(glowFaults("  ZxSetupGlow: row 1 (no server copy), +CLIENTSIDEONLY, inert \n"), []);
  assert.deepEqual(glowFaults("  ZxSetupGlow: row 2 (server copy kept), +CLIENTSIDEONLY, ACS-named, inert\n"), []);
  assert.match(glowFaults("  ZxSetupGlow: row 2 (server copy kept), calls X\n")[0], /made ZxSetupGlow "ZxSetupGlow: row 2[^"]*", not inert$/);
  assert.match(glowFaults("")[0], /made ZxSetupGlow "nothing"/);
});

test("the ClientSetup configs run at snapshot level 3, one with mirrors that do not animate", () => {
  const by = Object.fromEntries(CONFIGS.map((c) => [c.name, c]));
  for (const c of CONFIGS) assert.equal(c.serverCvars.fua_snap_nolegacy, 3);
  assert.equal(by.snap3still.clientCvars.fua_csnap_localanim, 0);
});
