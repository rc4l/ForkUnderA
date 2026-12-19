// [Kaori-Chani] The door race scenario: its map and script, the movers line it reads, its judges.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { TAGWAITDIRECT, DOOR_ANIMATED, TAG, OPEN, CLOSE_SPEED, ANIM_DELAY, HOLDBACK_GAP, RACE_TICS,
  SCRIPTS, CONFIGS, buildDoorRaceMap, buildDoorRacePk3, goneMetOf, judgeServerDoor,
  judgeClientDoor, SHORT_TAG, SHORT_SPEED, SHORT_INDEX, DOOR_INDEX, suppressedOf,
  judgeShortDoor, raceCode } from "../scenarios/netdoorrace.mjs";

test("netdoorrace closes the door, waits for its mover and opens the animated door at once", () => {
  const code = SCRIPTS[0].code;
  const at = (n) => code.indexOf(n);
  assert.ok(at(SPECIAL.Door_Close) > 0);
  assert.equal(code[at(TAGWAITDIRECT) + 1], TAG);
  assert.ok(at(TAGWAITDIRECT) > at(SPECIAL.Door_Close));
  assert.ok(code.lastIndexOf(DOOR_ANIMATED) > at(TAGWAITDIRECT));
  assert.equal(code.at(-1), PCD.TERMINATE);
  assert.equal(ANIM_DELAY, 0, "no closing write mends the client");
  // [Kaori-Chani] The close outlasts the holdback, so its start record lands while it runs, and
  // the race's window outlasts both.
  const closeTics = OPEN / (CLOSE_SPEED / 8);
  assert.ok(closeTics > HOLDBACK_GAP * 2);
  assert.ok(RACE_TICS > closeTics + HOLDBACK_GAP * 2);
});

test("netdoorrace's short lane closes inside the holdback and then opens its own door", () => {
  const code = SCRIPTS[1].code;
  assert.equal(SCRIPTS[1].number, 2);
  assert.equal(code[code.indexOf(TAGWAITDIRECT) + 1], SHORT_TAG);
  assert.deepEqual(code, raceCode(SHORT_TAG, SHORT_SPEED));
  assert.deepEqual(SCRIPTS[0].code, raceCode(TAG, CLOSE_SPEED), "one race, two doors");
  // [Kaori-Chani] Its close ends before its first record lands, so nothing holds the open.
  assert.ok(OPEN / (SHORT_SPEED / 8) < HOLDBACK_GAP);
});

test("netdoorrace's door sectors are tagged, open and faced by the animated door's picture", () => {
  const m = buildDoorRaceMap();
  const door = m.sectors[DOOR_INDEX];
  assert.equal(door.id, TAG);
  assert.equal(door.heightceiling, OPEN);
  assert.equal(m.sectors[SHORT_INDEX].id, SHORT_TAG);
  assert.equal(m.sectors[SHORT_INDEX].heightceiling, OPEN);
  const names = readPk3(buildDoorRacePk3()).map((f) => f.name);
  assert.deepEqual(names, ["maps/MAP01.wad", "animdefs.txt"]);
});

test("goneMetOf sums the movers lines' count, null with none", () => {
  const line = (n) => `[snap] movers: 3 records | 9 plane verifications suppressed (${n} met by`
    + " the owner's gone), 0 on linked planes";
  assert.equal(goneMetOf(`${line(1)}\nx\n${line(2)}\n`), 3);
  assert.equal(goneMetOf(line(0)), 0);
  assert.equal(goneMetOf("nothing"), null);
  assert.equal(goneMetOf(undefined), null);
});

test("netdoorrace wants the server's door open, each client's at its height, the race run", () => {
  assert.deepEqual(judgeServerDoor(64), []);
  assert.deepEqual(judgeServerDoor(0),
    ["its door's ceiling is 0, so the animated door never opened"]);
  assert.deepEqual(judgeServerDoor(undefined), ["read no door sector"]);
  assert.deepEqual(judgeClientDoor(64, 64, 1, true), []);
  assert.deepEqual(judgeClientDoor(64, 64, null, false), []);
  assert.deepEqual(judgeClientDoor(0, 64, 1, true),
    ["its door's ceiling is 0, not the server's 64"]);
  assert.deepEqual(judgeClientDoor(64, 64, 0, true),
    ["no GONE met a held write (0), so the race went untested"]);
  assert.deepEqual(judgeClientDoor(undefined, 64, null, true),
    ["its door's ceiling is unread, not the server's 64",
      "no GONE met a held write (no movers line), so the race went untested"]);
});

test("suppressedOf sums the movers lines' held plane writes, null with none", () => {
  const line = (n) => `[snap] movers: 3 records | ${n} plane verifications suppressed (0 met by`
    + " the owner's gone), 0 on linked planes";
  assert.equal(suppressedOf(`${line(2)}\nx\n${line(0)}\n`), 2);
  assert.equal(suppressedOf(line(0)), 0);
  assert.equal(suppressedOf("nothing"), null);
});

test("netdoorrace's short lane wants each client's door at the server's, its open unheld", () => {
  assert.deepEqual(judgeShortDoor(128, 128, 0, true), []);
  assert.deepEqual(judgeShortDoor(128, 128, null, false), []);
  assert.deepEqual(judgeShortDoor(0, 128, 0, true),
    ["its short door's ceiling is 0, not the server's 128"]);
  assert.deepEqual(judgeShortDoor(128, 128, 1, true),
    ["its short door's open was held (1 plane writes suppressed), so the race went the long "
      + "lane's way"]);
  assert.deepEqual(judgeShortDoor(128, 128, null, true),
    ["its short door's open was held (no movers line plane writes suppressed), so the race went "
      + "the long lane's way"]);
});

test("netdoorrace runs legacy against level 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.equal(CONFIGS[0].serverCvars.fua_snap, 0);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
});
