// [Kaori-Chani] The mirror-scripts scenario: its caller, marker and scripts, its configs, and the
// judge of each machine's script runs against the server's blocks.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { CALLER, CALLER_ED, CALLER_TID, MARK, SERVER_ONLY, CLIENT_SIDE, LOG, BLOCKS, BLOCK_TICS,
  READ_TICS, CALLER_SPOT, DECORATE, STRINGS, SCRIPTS, CONFIGS, buildScriptsMap, buildScriptsPk3,
  runCounts, markCount, serverFaults, clientFaults } from "../scenarios/netmirrorscripts.mjs";

test("the dormant caller stands west of the starts, facing them", () => {
  const things = buildScriptsMap().things;
  const callers = things.filter((t) => t.type === CALLER_ED);
  assert.deepEqual(callers.map((c) => [c.x, c.y, c.angle, c.id, c.dormant]),
    [[...CALLER_SPOT, 0, CALLER_TID, true]]);
  const starts = things.filter((t) => t.type >= 1 && t.type <= 4);
  assert.equal(starts.length, 4);
  for (const s of starts) assert.ok(s.x > CALLER_SPOT[0]);
  assert.ok(buildScriptsPk3().toString("latin1").includes("decorate.txt"));
});

test("each See block spawns a client-side marker and names both scripts", () => {
  const caller = DECORATE.slice(DECORATE.indexOf(`Actor ${CALLER}`),
    DECORATE.indexOf(`Actor ${MARK}`));
  assert.ok(caller.includes(`Actor ${CALLER} ${CALLER_ED}`));
  const block = `TROO A ${BLOCK_TICS} { A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, `
    + `SXF_NOCHECKPOSITION | SXF_CLIENTSIDE); ACS_NamedExecute("${SERVER_ONLY}", 0); `
    + `ACS_NamedExecute("${CLIENT_SIDE}", 0); }`;
  assert.equal(caller.split(block).length - 1, BLOCKS);
  assert.ok(caller.includes("TROO A -1"));
  const mark = DECORATE.slice(DECORATE.indexOf(`Actor ${MARK}`));
  for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
    assert.ok(mark.includes(line), line);
});

test("script 1 wakes the caller, and only the CLIENTSIDE script is flagged", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type, s.flags ?? 0]),
    [[1, SCRIPT.CLOSED, 0], [SERVER_ONLY, SCRIPT.CLOSED, 0],
      [CLIENT_SIDE, SCRIPT.CLOSED, SCRIPTF.CLIENTSIDE]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, CALLER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, [LOG[SERVER_ONLY], LOG[CLIENT_SIDE]]);
  assert.deepEqual(SCRIPTS[2].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
    PCD.ENDLOG, PCD.TERMINATE]);
  assert.equal(READ_TICS, 110);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
});

test("runCounts counts each script's line, and markCount the markers", () => {
  const text = `${LOG[SERVER_ONLY]}\n${LOG[CLIENT_SIDE]}\nother\n${LOG[CLIENT_SIDE]}\n`;
  assert.deepEqual(runCounts(text), { serverOnly: 1, clientSide: 2 });
  assert.deepEqual(runCounts(undefined), { serverOnly: 0, clientSide: 0 });
  assert.equal(markCount([{ c: MARK }, { c: CALLER }, { c: MARK }]), 2);
  assert.equal(markCount(null), 0);
});

test("the server runs the server-only script once a block and nothing only a client does", () => {
  assert.deepEqual(serverFaults({ serverOnly: BLOCKS, clientSide: 0 }, 0), []);
  const faults = serverFaults({ serverOnly: 2, clientSide: 1 }, 3);
  assert.equal(faults.length, 3);
  assert.match(faults[0], /ran ZxServerOnly 2 times, not once for each of 4 blocks/);
  assert.match(faults[1], /ran ZxClientSide 1 times, which only a client runs/);
  assert.match(faults[2], /made 3 ZxScriptMark/);
});

test("a client runs no server-only script and the CLIENTSIDE one once a server block", () => {
  assert.deepEqual(clientFaults({ serverOnly: 0, clientSide: 4 }, 4, 4), []);
  const twice = clientFaults({ serverOnly: 3, clientSide: 7 }, 3, 4);
  assert.equal(twice.length, 2);
  assert.match(twice[0], /ran the server-only ZxServerOnly 3 times/);
  assert.match(twice[1], /ran ZxClientSide 7 times, not once for each of the server's 4 blocks/);
  assert.match(clientFaults({ serverOnly: 0, clientSide: 4 }, 0, 4)[0], /no ZxScriptMark/);
});
