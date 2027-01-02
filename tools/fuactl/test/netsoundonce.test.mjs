// [MGOOOOOO] netsoundonce's reading of a client's channels, and how often a sound began.
import test from "node:test";
import assert from "node:assert/strict";
import { channelsIn, heard } from "../scenarios/netsoundonce.mjs";

const RATE = 44100, at = (ms, ...positions) => ({ ms, channels: positions.map((p) => ({ name: "zx/ding", at: p })) });

test("a channel line gives the sound's name and how far it played", () => {
  assert.deepEqual(channelsIn("zx/ding at (1.0, 2.0, 0.0), chan 1, sample 1200\nno channel\nzx/boom at (0, 0, 0) sample 7"),
    [{ name: "zx/ding", at: 1200 }, { name: "zx/boom", at: 7 }]);
});

test("one that plays on began once", () => {
  assert.deepEqual(heard([at(0, 100), at(100, 100 + RATE / 10), at(200)], "zx/ding", RATE), { starts: 1, most: 1, furthest: 100 + RATE / 10 });
});

test("a second one at the same time or after the first began again", () => {
  assert.deepEqual(heard([at(0, 100), at(100, 200, 100 + RATE / 10)], "zx/ding", RATE).starts, 2);
  assert.deepEqual(heard([at(0, 5000), at(100, 300)], "zx/ding", RATE).starts, 2);
  assert.equal(heard([at(0, 100)], "zx/other", RATE).starts, 0);
});
