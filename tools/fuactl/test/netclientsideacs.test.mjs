import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { buildClientsideAcsPk3, DECORATE, painLines, painFaults, glowFaults, want, CONFIGS, PAINS, MONSTERS, GLOWS } from "../scenarios/netclientsideacs.mjs";

test("the clientside-ACS template's monsters call the script from Pain, the caller's argument through CallACS, the picker's name from its tag, and its map holds each by tid", () => {
  const files = Object.fromEntries(readPk3(buildClientsideAcsPk3()).map((f) => [f.name, f.data]));
  assert.match(DECORATE, /Pain:\n {4}POSS G 4 A_ClientsideACSExecute\("ZxCsPain", 1\)/);
  assert.match(DECORATE, /A_ClientsideACSExecute\("ZxCsPain", CallACS\("ZxCsSeven"\) \+ 2\)/);
  assert.match(DECORATE, /actor ZxCsPicker\n\{[\s\S]*Tag "ZxCsPain"[\s\S]*A_ClientsideACSExecute\(GetTag\(\), 5\)/);
  assert.match(DECORATE, /actor ZxCsGlowServer\n\{\n {2}\+CLIENTSIDEONLY[\s\S]*A_ClientsideACSExecute\("ZxCsServer"\)/);
  const lumps = readWad(files["maps/MAP01.wad"]);
  const behavior = lumps.find((l) => l.name === "BEHAVIOR").data;
  assert.equal(behavior.toString("latin1", 0, 4), "ACSE");
  for (const name of ["ZxCsPain", "ZxCsSeven", "ZxCsGlowRun", "ZxCsServer"]) assert.ok(behavior.includes(Buffer.from(`${name}\0`, "latin1")), name);
  const textmap = lumps.find((l) => l.name === "TEXTMAP").data.toString();
  for (const mon of MONSTERS) assert.match(textmap, new RegExp(`id = ${mon.tid};`));
  assert.match(files["mapinfo.txt"].toString(), /20500 = ZxCsPainer\n {2}20501 = ZxCsCaller\n {2}20502 = ZxCsPicker/);
});

test("the clientside-ACS judge counts each monster's runs by argument and wants a monster activating every one", () => {
  const log = "zxcs pain 1 1 5\nzxcs pain 1 1 5\nzxcs pain 3 1 6\nnoise\n";
  assert.deepEqual(painLines(log)[2], { arg: 3, monster: 1, tid: 6 });
  assert.deepEqual(painFaults("c", painLines(log), { ZxCsPainer: 2, ZxCsCaller: 1 }), []);
  assert.match(painFaults("c", painLines(log), { ZxCsPainer: 4, ZxCsCaller: 1 })[0], /^c ran ZxCsPainer's script 2 times, not 4$/);
  assert.match(painFaults("c", painLines(log), { ZxCsPainer: 2, ZxCsCaller: 0 })[0], /ZxCsCaller's script 1 times, not 0/);
  assert.deepEqual(painFaults("c", painLines(log), { ZxCsPainer: 2 }), []);
  assert.match(painFaults("c", painLines("zxcs pain 1 0 0\n"), { ZxCsPainer: 1 })[0], /1 times without a monster as its activator/);
});

test("the clientside-ACS judge reads the glow classes' rows from fua_snap_cosmetics", () => {
  const good = `  ${GLOWS.cosmetic}: row 1 (no server copy), +CLIENTSIDEONLY, inert \n  ${GLOWS.networked}: row 2 (server copy kept), +CLIENTSIDEONLY, runs server script ZxCsServer\n`;
  assert.deepEqual(glowFaults(good), []);
  const old = `  ${GLOWS.cosmetic}: row 2 (server copy kept), +CLIENTSIDEONLY, calls A_ClientsideACSExecute\n  ${GLOWS.networked}: row 2 (server copy kept), +CLIENTSIDEONLY, calls A_ClientsideACSExecute\n`;
  const faults = glowFaults(old);
  assert.equal(faults.length, 2);
  assert.match(faults[0], /made ZxCsGlow "ZxCsGlow: row 2 \(server copy kept\), \+CLIENTSIDEONLY, calls A_ClientsideACSExecute"/);
  assert.match(glowFaults("")[1], /made ZxCsGlowServer "nothing"/);
});

test("the clientside-ACS configs want every monster's runs on legacy and on mirrors, and none from a mirror that does not animate", () => {
  const by = Object.fromEntries(CONFIGS.map((c) => [c.name, c]));
  const all = { ZxCsPainer: PAINS, ZxCsCaller: PAINS, ZxCsPicker: PAINS };
  assert.deepEqual(want(PAINS), all);
  for (const name of ["legacy", "snap2", "snap3"]) assert.deepEqual(by[name].want, all);
  assert.equal(by.legacy.serverCvars.fua_snap, 0);
  assert.equal(by.snap2.serverCvars.fua_snap_nolegacy, 2);
  assert.equal(by.snap3.serverCvars.fua_snap_nolegacy, 3);
  assert.equal(by.snap3still.clientCvars.fua_csnap_localanim, 0);
  assert.deepEqual(by.snap3still.want, { ZxCsPainer: 0, ZxCsCaller: 0, ZxCsPicker: 0 });
});
