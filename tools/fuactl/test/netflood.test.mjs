import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeClients, judgeBans, GAPS, SETTLE_TICS, CHANGES, COMMANDS, COMMAND_GAP, SIZES, SIZE_GAP, BAN_FILE, CONFIGS } from "../scenarios/netflood.mjs";

test("the flood's changes fall in the 7-tic window and the steady ones outside every window", () => {
  assert.ok(GAPS.flood <= 7);
  assert.ok(GAPS.steady > 42 && 2 * GAPS.steady > 105);
  assert.ok(SETTLE_TICS > 105);
  assert.equal(new Set(CHANGES).size, CHANGES.length);
});

test("a flooder must be gone and a steady changer kept, with the observer kept either way", () => {
  const both = [{ player: 0 }, { player: 1 }], observerOnly = [{ player: 1 }];
  assert.deepEqual(judgeClients(observerOnly, 0, 1, true), []);
  assert.deepEqual(judgeClients(both, 0, 1, false), []);
  assert.deepEqual(judgeClients(both, 0, 1, true), ["kept player 0, who flooded"]);
  assert.deepEqual(judgeClients(observerOnly, 0, 1, false), ["kicked player 0, who changed steadily"]);
  assert.deepEqual(judgeClients(undefined, 0, 1, true), ["dropped the observer, player 1"]);
});

// [Doruk-Aksoy] The command config sends more spectate requests than the rule's 8 a minute allows, its bans kept in a file of its own.
test("the command flood passes the 8-a-minute rule and keeps its bans apart", () => {
  assert.ok(COMMANDS.length > 8);
  assert.ok(COMMANDS.length * COMMAND_GAP < 60 * 35);
  assert.ok(COMMANDS.every((c) => c === "spectate"));
  const command = CONFIGS.find((c) => c.name === "command");
  assert.deepEqual(command.serverCvars, { sv_banfile: BAN_FILE });
  assert.ok(!BAN_FILE.includes("\\") && BAN_FILE.endsWith(".txt"));
});

test("the drag passes the 100-in-ten-seconds rule, every size its own", () => {
  assert.ok(SIZES.length > 100);
  assert.ok(100 * (SIZE_GAP + 1) < 10 * 35);
  assert.equal(new Set(SIZES).size, SIZES.length);
});

test("a ban list naming 127.0.0.1 fails, any other passes", () => {
  assert.deepEqual(judgeBans("banlist.txt:\n127.0.0.1 Client command flood."), ["banned 127.0.0.1, locking every local client out"]);
  assert.deepEqual(judgeBans("banlist.txt:\n10.0.0.5"), []);
  assert.deepEqual(judgeBans(undefined), []);
});
