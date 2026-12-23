import { test } from "node:test";
import assert from "node:assert/strict";
import { STATUES, CHECKS, STATUE_HEALTH, ACTOR_DEAD, buildUdmfResetMap, buildUdmfResetPk3, judgeCounters } from "../scenarios/udmfreset.mjs";
import { readPk3 } from "../src/udmf.mjs";

test("each statue carries its map keys and tid", () => {
  const text = buildUdmfResetMap().textmap();
  assert.equal((text.match(/doublehealth = true;/g) || []).length, 3);
  assert.match(text, /health = 0;/);
  assert.match(text, /health = 0\.5;/);
  for (const s of STATUES) assert.match(text, new RegExp(`id = ${s.tid};`));
});

test("the checks want doubled health once, the half-health statue's own start health, and the placed dead one dead", () => {
  const want = Object.fromEntries(CHECKS.map(([what, , , w]) => [what, w]));
  assert.equal(want["the killed doubled statue's health"], 2 * STATUE_HEALTH);
  assert.equal(want["the killed half-health statue's start health"], STATUE_HEALTH / 2);
  assert.equal(want["the placed dead statue is dead"], ACTOR_DEAD);
});

test("the pk3 holds the map, the statue and the counters", () => {
  const names = readPk3(buildUdmfResetPk3()).map((f) => f.name);
  assert.deepEqual(names, ["maps/MAP01.wad", "decorate.txt", "cvarinfo.txt"]);
});

test("the counters pass all checks and two deaths, and name a failed check, a missed death or a script that never ran", () => {
  assert.deepEqual(judgeCounters(1, 2), []);
  assert.match(judgeCounters(1 | (1 << 3), 2).join(), /hurt doubled statue's health/);
  assert.match(judgeCounters(1, 1).join(), /ran 1 times, not twice/);
  assert.match(judgeCounters(null, null).join(), /never ran.*ran no times/);
});

import { STATUE } from "../scenarios/udmfreset.mjs";
import { STATUE_X, WANT_HEALTH, statueRows, judgeServer, judgeClient, judgeNetplay, buildNetUdmfResetPk3 } from "../scenarios/netudmfreset.mjs";

const row = (i, health, sprite = "POSSA") => ({ c: STATUE, x: STATUE_X[i], health, sprite });
const goodServer = () => WANT_HEALTH.map((h, i) => row(i, h ?? 0, h === null ? "POSSL" : "POSSA"));

test("the netgame map adds player starts to the statues' map", () => {
  const files = readPk3(buildNetUdmfResetPk3());
  assert.ok(files.find((f) => f.name === "maps/MAP01.wad").data.toString("latin1").includes("type = 2;"));
});

test("statues are found by where they stand, other actors and strays left out", () => {
  const rows = statueRows([row(1, 40), { c: "DoomPlayer", x: STATUE_X[0], health: 100 }, { ...row(2, 40), x: STATUE_X[2] + 5 }]);
  assert.equal(rows[0], null);
  assert.equal(rows[1].health, 40);
  assert.equal(rows[2], null);
  assert.deepEqual(statueRows(undefined), STATUE_X.map(() => null));
});

test("the server passes each statue's map health and the placed dead one dead, and names each that is off", () => {
  assert.deepEqual(judgeServer(goodServer()), []);
  const bad = goodServer();
  bad[1] = row(1, 160);
  bad[3] = row(3, 0, "POSSA");
  bad[4] = null;
  assert.deepEqual(judgeServer(bad), ["the killed doubled statue's health is 160, not 40", "the placed dead statue stands at health 0, showing POSSA",
    "the killed half-health statue is missing"]);
  bad[3] = row(3, 5, "POSSL");
  assert.match(judgeServer(bad).join(), /stands at health 5, showing POSSL/);
});

test("a client passes holding the server's health and frame for each statue, and names each difference", () => {
  const server = goodServer();
  assert.deepEqual(judgeClient(goodServer(), server), []);
  const client = goodServer();
  client[0] = row(0, 20);
  client[3] = row(3, 0, "POSSA");
  client[4] = null;
  assert.deepEqual(judgeClient(client, [...server.slice(0, 4), server[4]]), ["the untouched doubled statue's health is 20, not the server's 40",
    "the placed dead statue shows POSSA, not the server's POSSL", "holds no killed half-health statue"]);
  assert.deepEqual(judgeClient([], [null]), []);
});

test("the net judge resets the map once, then holds the server and every machine to it", async () => {
  const sent = [];
  const machines = { server: goodServer(), p1: goodServer(), late: goodServer() };
  machines.late[1] = row(1, 20);
  const set = { server: { c: "server", role: "server" }, clients: [{ c: "p1", role: "player" }] };
  const deps = { waitTics: async () => {}, exec: async (c, t) => sent.push(`${c}:${t}`), rows: async (c) => machines[c], join: async () => ({ c: "late", role: "latejoin" }) };
  const r = await judgeNetplay(set, "MAP01 snap-survival", deps);
  assert.deepEqual(sent, ["server:puke 1", "server:resetmap"]);
  assert.equal(r.failed, 1, r.line);
  assert.match(r.line, /killed doubled statue's health is 20, not the server's 40/);
});
