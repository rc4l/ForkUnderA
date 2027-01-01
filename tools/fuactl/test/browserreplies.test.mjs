// [MGOOOOOO] The browser scenario's made-up answers and what it makes of the engine's side of them.
import { test } from "node:test";
import assert from "node:assert/strict";
import { ANSWER_WITHIN_MS, SEATS, CONFIGS, ROWS, cutBeforeFiles, cutBeforeFlagWords, cutBeforePlayers, cutList, footerSays, healthy, judgeAlone, judgeFull, judgeHandedOn, judgeHostile, judgeInside, judgeOtherTab, judgePicked, judgePunch, judgeUpdate, labelRed, labelSpot, longList, panelName, punchRegistry } from "../scenarios/browserreplies.mjs";
import { Message, Reader, unpackDatagram } from "../src/zanpacket.mjs";
import { decodePNGBytes, solidPNG } from "../src/pngcore.mjs";

const read = (sent) => { const r = new Reader(unpackDatagram(sent)); return { r, head: [r.long(), r.long(), r.string(), r.long()] }; };

test("a healthy answer lists as many players as it says, and a cut one ends before its count", () => {
  const { r, head } = read(healthy("v1", "Name", 2));
  assert.deepEqual(head, [5660023, 0, "v1", 0x1 | 0x8 | 0x10 | 0x80 | 0x80000 | 0x100000]);
  assert.deepEqual([r.string(), r.string(), r.byte(), r.byte(), r.byte(), r.byte(), r.byte()], ["Name", "MAP01", 16, 0, 0, 0, 2]);
  for (const i of [0, 1]) assert.deepEqual([r.string(), r.short(), r.short(), r.byte(), r.byte(), r.byte()], [`Player ${i}`, i, 40, 0, 0, 1]);
  assert.equal(r.byte(), -1);
  for (const cut of [cutBeforeFiles, cutBeforeFlagWords, cutBeforePlayers]) {
    const got = read(cut("v1", "Name"));
    assert.equal(got.r.string(), "Name");
    assert.equal(got.r.byte(), -1);
  }
});

test("a registry's long list names each server once, over as many datagrams as it takes, and a cut one ends in a block", () => {
  const seen = new Set(), ends = [];
  for (const [n, sent] of longList(ROWS + 200).entries()) {
    const r = new Reader(unpackDatagram(sent));
    assert.deepEqual([r.long(), r.byte()], [6, n]);
    let command;
    while ((command = r.byte()) === 1) { seen.add([r.byte(), r.byte(), r.byte(), r.byte(), r.byte()].join(".")); assert.equal(r.short(), 9); }
    ends.push(command);
    assert.ok(sent.length < 1500);
  }
  assert.equal(seen.size, ROWS + 200);
  assert.deepEqual([ends.at(-1), ...new Set(ends.slice(0, -1))], [2, 7]);
  const r = new Reader(unpackDatagram(cutList()));
  assert.deepEqual([r.long(), r.byte(), r.byte(), r.byte()], [6, 0, 8, -1]);
});

test("a hostile answer is judged by the game going on, its neighbour's row and its own players", () => {
  assert.match(judgeHostile("x", { ms: 20, inLevel: true, neighbour: "Neighbour", players: SEATS }), /^PASS x: the game went on, 64 players listed$/);
  assert.match(judgeHostile("x", { ms: 20, inLevel: false }), /^FAIL x: the player was thrown out of the level$/);
  assert.match(judgeHostile("x", { ended: "socket closed" }), /^FAIL x: the game ended \(socket closed\)$/);
  const bad = judgeHostile("x", { ms: ANSWER_WITHIN_MS + 500, neighbour: "Player 80", players: 200 });
  for (const want of [/^FAIL/, /stood still for 2\.0 s/, /now called "Player 80"/, /listed with 200 players/]) assert.match(bad, want);
  assert.match(judgeHostile("x", { ms: 20, neighbour: "Neighbour", players: -1 }), /listed with -1 players/);
});

test("a registry that loses a punch's first packet answers the others, and the server wanted next has to be the one opened", () => {
  const heard = [], reply = punchRegistry(new Set(["1.2.3.4:5"]), heard);
  const leg = (cookie, server) => new Message().long(5660034).string(cookie).string(server).sent();
  assert.equal(reply(leg("", "1.2.3.4:5")), null);
  const r = new Reader(unpackDatagram(reply(leg("", "1.2.3.5:5"))));
  assert.deepEqual([r.long(), r.long(), r.string()], [10, -1, "cookie"]);
  assert.equal(reply(leg("cookie", "1.2.3.5:5")), null);
  assert.deepEqual(heard.map((l) => [l.cookie, l.server]), [["", "1.2.3.4:5"], ["", "1.2.3.5:5"], ["cookie", "1.2.3.5:5"]]);
  const list = new Reader(unpackDatagram(reply(new Message().long(5660028).sent())));
  assert.deepEqual([list.long(), list.byte(), list.byte()], [6, 0, 2]);
  const got = (server) => [{ cookie: "", server }, { cookie: "cookie", server }];
  assert.match(judgePunch({ next: "b", afterOne: got("b"), last: "c", afterMany: got("c") }), /^PASS/);
  const bad = judgePunch({ next: "b", afterOne: got("a"), last: "c", afterMany: [] });
  for (const want of [/^FAIL/, /asked to open a when b is wanted/, /asked to open nobody when c is wanted, and hears nothing at all/]) assert.match(bad, want);
});

test("the browser's own lines are judged for a lone server, an empty tab, an update, a pick and the player's own server", () => {
  assert.match(judgeAlone({ drawn: true }), /^PASS/);
  assert.match(judgeAlone({ drawn: false, said: "1 hidden, running a different version" }), /^FAIL .*"1 hidden, running a different version"/);
  assert.match(judgeOtherTab(4, "4 listed under PUBLIC"), /^PASS/);
  assert.match(judgeOtherTab(4, undefined), /^FAIL .*"nothing"/);
  assert.match(judgeUpdate({ greyed: true, asked: 1, listed: true }), /^PASS/);
  for (const [seen, want] of [[{ greyed: false }, /can be joined/], [{ greyed: true, asked: 0 }, /never asked it again/], [{ greyed: true, asked: 2, listed: false }, /asked 2 times/]]) assert.match(judgeUpdate(seen), want);
  assert.match(judgePicked("A", { before: "A", after: "A", back: "A", asked: "A" }), /^PASS/);
  assert.match(judgePicked("A", { before: "A", after: "B", back: "B" }), /^FAIL .*shows B once.*shows B after a look.*JOIN asked nobody/);
  assert.match(judgeInside(["a", "b"], { listed: true, names: ["a", "b"] }), /^PASS/);
  assert.match(judgeInside(["a", "b"], { listed: true, names: ["old", undefined] }), /^FAIL .*listed as old, nothing/);
  assert.match(judgeInside(["a"], { listed: false, names: [] }), /never listed/);
});

test("a server full of bots has its seats drawn red, and bots are what its answer says they are", () => {
  const seats = [{ text: " 0/16 ", x: 8, y: 8, w: 16 }], red = (rgb) => labelRed(decodePNGBytes(solidPNG(rgb)), seats, "0/16");
  assert.match(judgeFull("0/16", red([200, 40, 40])), /^PASS .*0\/16 is red$/);
  assert.match(judgeFull("0/16", red([200, 200, 200])), /^FAIL .*drawn as free \(0\.0 redder/);
  assert.match(judgeFull("0/16", labelRed(decodePNGBytes(solidPNG([200, 40, 40])), [], "0/16")), /^FAIL .*no "0\/16" to look at$/);
  assert.equal(labelRed(null, seats, "0/16"), null);
  const { r } = read(healthy("v1", "Name", 1, true));
  r.string(); r.string();
  for (let i = 0; i < 5; i++) r.byte();
  assert.deepEqual([r.string(), r.short(), r.short(), r.byte(), r.byte(), r.byte()], ["Player 0", 0, 40, 0, 1, 1]);
});

test("the row of a server that left is judged by the name the next one there is listed under", () => {
  assert.match(judgeHandedOn({ left: true, asked: 1, name: undefined }), /^PASS/);
  assert.match(judgeHandedOn({ left: true, asked: 1, name: "The one before" }), /^FAIL .*listed as "The one before"/);
  assert.match(judgeHandedOn({ left: false, asked: 1 }), /^FAIL .*stayed listed$/);
  assert.match(judgeHandedOn({ left: true, asked: 0 }), /^FAIL .*never asked$/);
});

test("a click goes to the label of those very words, not to a line that holds them", () => {
  const texts = [{ text: "text 178 157 250 Servers anyone can join", x: 0, y: 9, w: 276 }, { text: "JOIN", x: 766, y: 508, w: 45 }];
  assert.deepEqual(labelSpot(texts, "JOIN"), { x: 789, y: 508 });
  assert.throws(() => labelSpot(texts.slice(0, 1), "JOIN"), /no label says just "JOIN"/);
});

test("the panel's name is the one that stands right of its own row, and the last line is found by its words", () => {
  const texts = [{ text: "One", x: 20 }, { text: "Two", x: 20 }, { text: "Two ", x: 300 }, { text: "JOIN", x: 320 }];
  assert.equal(panelName(texts, ["One", "Two"]), "Two");
  assert.equal(panelName(texts.slice(0, 2), ["One", "Two"]), undefined);
  assert.equal(footerSays([{ text: "JOIN" }, { text: " 2 did not respond " }]), "2 did not respond");
  assert.equal(footerSays([{ text: "4 servers" }]), undefined);
  assert.equal(footerSays([{ text: "No servers found" }, { text: "1 hidden, running a different version" }]), "1 hidden, running a different version");
  assert.equal(footerSays([{ text: "|  Looking for servers" }]), "|  Looking for servers");
});

test("two configs face made-up servers and the other plays on a real one", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, c.players]), [["browser", 0], ["rows", 0], ["inside", 1]]);
});
