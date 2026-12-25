import { test } from "node:test";
import assert from "node:assert/strict";
import { CROWD, PLACED, PLACED_VALUE, WATCHED, CHILD, GLOW, FIRST, LATER, UNSET, FUASYNC, CONFIGS, crowdTids, buildSyncPk3, censusWant, censusFaults, setupLines, setupFaults,
  writeFaults, warningFaults, glowFaults, scripts } from "../scenarios/netsyncdata.mjs";

const census = (want) => `zxcensus ${want.join(" ")}`;
const setups = (phase) => [[WATCHED, phase.alpha], [CHILD, FIRST.child], [GLOW, FIRST.glow], [PLACED, PLACED_VALUE], ...crowdTids.map((t) => [t, phase.crowd(t)])]
  .map(([tid, v]) => `zxsetup ${tid} 1 ${v}`).join("\n");

test("a census reads what the server last set, a key set to 0 told apart from a cleared one", () => {
  assert.deepEqual(censusFaults(census(censusWant("first")), censusWant("first")), []);
  assert.deepEqual(censusWant("first").slice(0, 5), [1, FIRST.alpha, 1, 0, 0]);
  assert.deepEqual(censusWant("later").slice(0, 5), [1, LATER.alpha, 0, UNSET, 0]);
  assert.deepEqual(censusWant("later", { beta: 55, gamma: true }).slice(2, 5), [1, 55, 1]);
  assert.equal(censusWant("first", { placedOnly: true })[8], PLACED_VALUE);
  assert.deepEqual(censusFaults(census(censusWant("later")), censusWant("later", { beta: 55 })), ["watched has beta read 0, not 1", `watched beta read ${UNSET}, not 55`]);
  assert.match(censusFaults("nothing here", censusWant("first")).join(), /logged no census/);
});

test("each late copy's ClientSetup runs once with its key already there", () => {
  assert.deepEqual(setupFaults(setupLines(setups(LATER))), []);
  assert.deepEqual(setupFaults(setupLines(setups(FIRST)), "first"), []);
  assert.match(setupFaults(setupLines(setups(LATER).replace(`zxsetup ${WATCHED} 1 ${LATER.alpha}`, `zxsetup ${WATCHED} 0 ${UNSET}`))).join(), /1 copies' .*tid 1 0\/-7, not 1\/-1/);
  assert.match(setupFaults([]).join(), new RegExp(`${CROWD + 4} copies' .*never`));
  assert.match(setupFaults(setupLines(`${setups(LATER)}\nzxsetup ${GLOW} 1 ${FIRST.glow}`)).join(), /tid 3 1\/77 and 1\/77/);
});

test("a client's writes to a synced key are refused and its own taken", () => {
  assert.deepEqual(writeFaults("zxwrite 0 0 -1 1 3\nzxwrite left 1 0", -1), []);
  assert.match(writeFaults("zxwrite 1 1 998 1 3\nzxwrite left 0 0", -1).join(), /gave 1 1 998 1 3 0 0/);
  assert.match(writeFaults("", -1).join(), /gave nothing/);
});

test("each bad declaration is warned of once", () => {
  const all = ["no actor class is named ZxSyncMissing, so", "ZxSyncMany has 8 synced keys, the most a class carries, so K9 is not synced", "ZxSyncPawn is a player class, whose keys are not synced",
    "ZxSyncGlow has synced keys, so it is networked despite", "line 9: expected '{' after ZxSyncBroken, not 'alpha'"];
  assert.deepEqual(warningFaults(all.join("\n")), []);
  assert.match(warningFaults([...all, all[2]].join("\n")).join(), /warned 2 times.*ZxSyncPawn/);
  assert.equal(warningFaults("").length, all.length);
  assert.ok(FUASYNC.split("\n")[8].startsWith("Class ZxSyncBroken"), "the broken block is on the line its warning names");
});

test("the would-be cosmetic class is networked", () => {
  assert.deepEqual(glowFaults("  ZxSyncGlow: row 0 (networked), has synced keys"), []);
  assert.match(glowFaults("  ZxSyncGlow: row 3 (inert), +CLIENTSIDEONLY, ? ").join(), /inert/);
  assert.match(glowFaults("").join(), /"nothing"/);
});

test("the pk3 builds, its clients' scripts copied, every config at level 3 on the snapshots", () => {
  const text = buildSyncPk3().toString("latin1");
  assert.ok(text.includes("fuasync.txt") && text.includes("maps/MAP01.wad"));
  assert.ok(scripts().some((s) => s.number === 1010 && s.flags & 2));
  for (const c of CONFIGS) assert.deepEqual([c.serverCvars.fua_snap, c.serverCvars.fua_snap_send, c.serverCvars.fua_snap_nolegacy], [1, 1, 3]);
});
