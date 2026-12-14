import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { buildClientsideAcsPk3, DECORATE, painLines, painFaults, glowFaults, want, CONFIGS, PAINS, MONSTERS, GLOWS, PROBES, WEAPON, probeLines, probeFaults, probeWant } from "../scenarios/netclientsideacs.mjs";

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

test("the probes call ZxCsProbe from a first-tic chain, a NoDelay frame, a missile's chain and Death, and a timed frame, each by its own argument", () => {
  assert.match(DECORATE, /actor ZxCsZero\n\{[\s\S]*Spawn:\n {4}BAL1 A 0\n {4}BAL1 A 0 A_ClientsideACSExecute\("ZxCsProbe", 4\)/);
  assert.match(DECORATE, /BAL1 A 0 NoDelay A_ClientsideACSExecute\("ZxCsProbe", 5\)/);
  assert.match(DECORATE, /actor ZxCsBoomFast\n\{[\s\S]*Speed 30[\s\S]*Death:\n {4}TNT1 A 0 A_ClientsideACSExecute\("ZxCsProbe", 9\)/);
  assert.match(DECORATE, /actor ZxCsPuff : BulletPuff\n\{[\s\S]*\+ALWAYSPUFF[\s\S]*TNT1 A 0 A_ClientsideACSExecute\("ZxCsProbe", 14\)/);
  assert.match(DECORATE, /actor ZxCsJump\n\{[\s\S]*TNT1 A 35 A_Jump\(256, "Go"\)\n {4}Wait\n {2}Go:\n {4}TNT1 A 0 A_ClientsideACSExecute\("ZxCsProbe", 12\)/);
  assert.match(DECORATE, /actor ZxCsWeapon : Weapon[\s\S]*Select:\n {4}TNT1 A 0 A_ClientsideACSExecute\("ZxCsProbe", 1\)/);
  const args = [...PROBES.map((p) => p.arg), ...PROBES.filter((p) => p.skips).map((p) => p.skips), WEAPON.arg];
  assert.equal(new Set(args).size, args.length);
  const behavior = readWad(Object.fromEntries(readPk3(buildClientsideAcsPk3()).map((f) => [f.name, f.data]))["maps/MAP01.wad"]).find((l) => l.name === "BEHAVIOR").data;
  for (const name of ["ZxCsProbe", ...PROBES.map((p) => p.cls), WEAPON.cls]) assert.ok(behavior.includes(Buffer.from(`${name}\0`, "latin1")), name);
});

test("the probe judge counts runs by argument, and an undefined Select is left unjudged", () => {
  assert.deepEqual(probeLines("zxcs probe 4\nzxcs probe 9\nzxcs pain 1 1 5\n"), [4, 9]);
  const all = [...PROBES.map((p) => p.arg), WEAPON.arg];
  assert.deepEqual(probeFaults("c", all, probeWant(1, 1)), []);
  assert.deepEqual(probeFaults("c", PROBES.map((p) => p.arg), probeWant(1)), []);
  assert.match(probeFaults("c", PROBES.map((p) => p.arg), probeWant(1, 1))[0], /^c ran ZxCsWeapon's Select's script 0 times, not 1$/);
  assert.match(probeFaults("s", [4], probeWant(0, 0))[0], /^s ran ZxCsZero's script 1 times, not 0$/);
  assert.deepEqual(probeFaults("c", [...PROBES.map((p) => p.arg), 99], probeWant(1)), ["c ran ZxCsJumpIf's skipped frame's script 1 times, not 0"]);
  assert.equal(probeWant(0, 1, 1)[14], 1, "a cosmetic copy ticks where mirrors stand still");
  assert.equal(probeWant(0, 0)[14], 0, "the server runs none");
});

test("every client wants each probe once, the still mirrors none but the cosmetic copy, which ticks, once, and every client the weapon's Select once", () => {
  for (const c of CONFIGS) {
    const still = c.name === "snap3still";
    for (const role of ["player", "observer"]) assert.deepEqual(c.probes(role), probeWant(still ? 0 : 1, 1, 1), `${c.name} ${role}`);
  }
});
