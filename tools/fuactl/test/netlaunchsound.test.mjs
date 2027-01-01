import { test } from "node:test";
import assert from "node:assert/strict";
import { buildRoomMap, judgeLaunches, judgeNetplay, CONFIGS, POLLS, START } from "../scenarios/netlaunchsound.mjs";
import { SHOTS } from "../scenarios/netdeathsound.mjs";

const members = [{ role: "player" }, { role: "observer" }];
const flight = [{ launch: 1, death: 0 }, { launch: 1, death: 0 }, { launch: 0, death: 1 }];

test("player 1 faces the west wall from far enough for the launch sound to be heard first", () => {
  const p1 = buildRoomMap().things.find((t) => t.type === 1);
  assert.deepEqual([p1.x, p1.y, p1.angle], [START.x, START.y, 180]);
  assert.ok(START.x > 20 * 20);
});

test("a launch heard once on each client until the rocket explodes is no fault", () => {
  assert.deepEqual(judgeLaunches(members, [[flight, flight], [flight, flight]]), []);
});

test("a client faults on a launch it never heard, one heard twice, and one the explosion left playing", () => {
  const silent = flight.map((p) => ({ ...p, launch: 0 }));
  assert.deepEqual(judgeLaunches(members, [[flight, silent], [flight, flight]]), ["the player's client heard 1 of 2 launches"]);
  assert.deepEqual(judgeLaunches(members, [[flight], [[{ launch: 2, death: 0 }, ...flight]]]), ["the observer's client played the launch sound twice at once"]);
  assert.deepEqual(judgeLaunches(members, [[[...flight, { launch: 1, death: 1 }]], [flight]]), ["the player's client still played the launch sound over the explosion"]);
  assert.deepEqual(judgeLaunches(members, [[[...flight, { launch: 1, death: 1 }]], [flight]], true), [], "one made on the shooter plays on");
  assert.deepEqual(judgeLaunches(members, [[flight.slice(0, 2)], [flight]]), ["the player's client never heard a rocket explode"]);
});

test("each shot is fired by the player and polled on every client", async () => {
  const sent = [];
  let polls = 0;
  const exec = async (c, cmd) => {
    sent.push(`${c}: ${cmd}`);
    if (cmd !== "listsoundchannels") return "";
    return Math.floor(polls++ / 2) % POLLS < 5 ? "weapons/rocklf at (1, 2, 3), channel 1\n" : "weapons/rocklx at (1, 2, 3), channel 1\n";
  };
  const set = { clients: [{ role: "player", c: "p" }, { role: "observer", c: "o" }] };
  const verdict = await judgeNetplay(set, "lan", { exec, waitTics: async () => {} });
  assert.match(JSON.stringify(verdict), /until it exploded/);
  assert.equal(sent.filter((s) => s === "p: +attack").length, SHOTS);
  assert.equal(sent.filter((s) => s === "o: listsoundchannels").length, SHOTS * POLLS);
});

// [rc4l] A server runs at level 2 unless told otherwise, and only there was the launch unheard.
test("the default level is among the configs", () => {
  assert.deepEqual(CONFIGS.filter((c) => c.serverCvars.fua_snap_nolegacy === 2).map((c) => c.name), ["level2shooter", "level2", "level2ping100"]);
});
