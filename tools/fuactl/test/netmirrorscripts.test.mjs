// [Kaori-Chani] The mirror-scripts scenario: its caller, marker and scripts, its configs, and the
// judge of each machine's script runs against the server's frames.
import test from "node:test";
import assert from "node:assert/strict";
import { PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { CALLER, CALLER_ED, CALLER_TID, MARK, SERVER_ONLY, CLIENT_SIDE, BLOCK_CS, PLAIN_CS, LOG,
  BLOCKS, PLAIN, BLOCK_TICS, READ_TICS, CALLER_SPOT, DECORATE, STRINGS, SCRIPTS, CONFIGS,
  buildScriptsMap, buildScriptsPk3, runCounts, markCount, serverFaults, clientFaults,
  runsText, callerScriptSends, sendFaults } from "../scenarios/netmirrorscripts.mjs";

// [Kaori-Chani] A machine's runs, every count 0 but those given.
const runs = (given) => ({ serverOnly: 0, clientSide: 0, blockCs: 0, plainCs: 0, ...given });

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

test("each See block spawns a marker and starts three scripts, then plain frames one", () => {
  const caller = DECORATE.slice(DECORATE.indexOf(`Actor ${CALLER}`),
    DECORATE.indexOf(`Actor ${MARK}`));
  assert.ok(caller.includes(`Actor ${CALLER} ${CALLER_ED}`));
  const block = `TROO A ${BLOCK_TICS} { A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, `
    + `SXF_NOCHECKPOSITION | SXF_CLIENTSIDE); ACS_NamedExecute("${SERVER_ONLY}", 0); `
    + `ACS_NamedExecute("${CLIENT_SIDE}", 0); A_ClientsideACSExecute("${BLOCK_CS}"); }`;
  assert.equal(caller.split(block).length - 1, BLOCKS);
  const plain = `TROO A ${BLOCK_TICS} A_ClientsideACSExecute("${PLAIN_CS}")\n`;
  assert.equal(caller.split(plain).length - 1, PLAIN);
  assert.ok(caller.indexOf(plain) > caller.lastIndexOf(block));
  assert.ok(caller.includes("TROO A -1"));
  const mark = DECORATE.slice(DECORATE.indexOf(`Actor ${MARK}`));
  for (const line of ["+CLIENTSIDEONLY", "+NOINTERACTION", "TNT1 A 3000"])
    assert.ok(mark.includes(line), line);
});

test("script 1 wakes the caller, and every script but the server-only one is CLIENTSIDE", () => {
  assert.deepEqual(SCRIPTS.map((s) => [s.number ?? s.name, s.type, s.flags ?? 0]),
    [[1, SCRIPT.CLOSED, 0], [SERVER_ONLY, SCRIPT.CLOSED, 0],
      [CLIENT_SIDE, SCRIPT.CLOSED, SCRIPTF.CLIENTSIDE],
      [BLOCK_CS, SCRIPT.CLOSED, SCRIPTF.CLIENTSIDE],
      [PLAIN_CS, SCRIPT.CLOSED, SCRIPTF.CLIENTSIDE]]);
  assert.deepEqual(SCRIPTS[0].code, [PCD.PUSHNUMBER, CALLER_TID, PCD.LSPEC1,
    SPECIAL.Thing_Activate, PCD.TERMINATE]);
  assert.deepEqual(STRINGS, [LOG[SERVER_ONLY], LOG[CLIENT_SIDE], LOG[BLOCK_CS], LOG[PLAIN_CS]]);
  assert.deepEqual(SCRIPTS[4].code, [PCD.BEGINPRINT, PCD.PUSHNUMBER, 3, PCD.PRINTSTRING,
    PCD.ENDLOG, PCD.TERMINATE]);
  assert.equal(READ_TICS, 130);
});

test("the configs are legacy, then level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.deepEqual(CONFIGS.map((c) => c.serverCvars.fua_snap_nolegacy), [0, 3]);
});

test("runCounts counts each script's line, and markCount the markers", () => {
  const text = `${LOG[SERVER_ONLY]}\n${LOG[CLIENT_SIDE]}\nother\n${LOG[CLIENT_SIDE]}\n`
    + `${LOG[PLAIN_CS]}\n`;
  assert.deepEqual(runCounts(text), runs({ serverOnly: 1, clientSide: 2, plainCs: 1 }));
  assert.deepEqual(runCounts(undefined), runs({}));
  assert.equal(markCount([{ c: MARK }, { c: CALLER }, { c: MARK }]), 2);
  assert.equal(markCount(null), 0);
  assert.equal(runsText(runs({ serverOnly: 4, plainCs: 2 })), "4/0/0/2");
});

test("the server runs the server-only script once a block and nothing only a client does", () => {
  assert.deepEqual(serverFaults(runs({ serverOnly: BLOCKS }), 0), []);
  const faults = serverFaults(runs({ serverOnly: 2, clientSide: 1, blockCs: 2, plainCs: 3 }), 3);
  assert.equal(faults.length, 5);
  assert.match(faults[0], /ran ZxServerOnly 2 times, not once for each of 4 blocks/);
  assert.match(faults[1], /ran ZxClientSide 1 times, which only a client runs/);
  assert.match(faults[2], /ran ZxBlockClientSide 2 times/);
  assert.match(faults[3], /ran ZxPlainClientSide 3 times/);
  assert.match(faults[4], /made 3 ZxScriptMark/);
});

test("a client runs no server-only script and each CLIENTSIDE one once a server frame", () => {
  const good = runs({ clientSide: 4, blockCs: 4, plainCs: PLAIN });
  assert.deepEqual(clientFaults(good, 4, 4), []);
  const twice = clientFaults(runs({ serverOnly: 3, clientSide: 7, blockCs: 8, plainCs: 0 }), 3, 4);
  assert.equal(twice.length, 4);
  assert.match(twice[0], /ran the server-only ZxServerOnly 3 times/);
  assert.match(twice[1], /ran ZxClientSide 7 times, not once for each of the server's 4 blocks/);
  assert.match(twice[2], /ran ZxBlockClientSide 8 times, not once for each of the server's 4/);
  assert.match(twice[3], /ran ZxPlainClientSide 0 times, not once for each of 2 frames/);
  assert.match(clientFaults(good, 0, 4)[0], /no ZxScriptMark/);
});

// [Kaori-Chani] A captured ACSScriptExecute: its id byte, the script's net id, the activator's, and
// the rest, as fua_netcap writes it.
const names = { SVC: { 10: "SVC_ACSSCRIPTEXECUTE", 11: "SVC_OTHER" }, SVC2: {} };
const hex = (...shorts) => "0a" + shorts.map((s) => [s & 255, s >> 8]
  .map((b) => b.toString(16).padStart(2, "0")).join("")).join("") + "0000";
const line = (client, script, activator, id = 10) =>
  ({ tic: 1, client, reliable: true, id, ext: -1, size: 9, hex: hex(script, activator) });

test("callerScriptSends counts each client's starts on the caller by script net id", () => {
  const lines = [line(0, 0xfffe, 7), line(0, 0xfffe, 7), line(0, 0xfffd, 7), line(1, 0xfffe, 7),
    line(1, 0xfffe, 8), line(1, 0xfffe, 7, 11), { ...line(1, 0xfffe, 7), hex: "0a" }];
  assert.deepEqual(callerScriptSends(lines, names, 7),
    { 0: { 65534: 2, 65533: 1 }, 1: { 65534: 1 } });
});

test("the server sends each client one script's start once a block, and no other", () => {
  assert.deepEqual(sendFaults({ 0: { 5: BLOCKS }, 1: { 5: BLOCKS } }, 2, 7), []);
  const extra = sendFaults({ 0: { 5: BLOCKS, 6: BLOCKS, 9: PLAIN } }, 2, 7);
  assert.equal(extra.length, 2);
  assert.match(extra[0], /to 1 of 2 clients/);
  assert.match(extra[1], /client 0 ACSScriptExecute on the caller for 3 scripts \(4\/4\/2\), so/);
  assert.match(sendFaults({ 0: { 5: 3 } }, 1, 7)[0],
    /client 0 3 ACSScriptExecute on the caller, not/);
  assert.match(sendFaults({}, 1, -1)[0], /lists no ZxScriptCaller/);
});
