import { test } from "node:test";
import assert from "node:assert/strict";
import { MAPS, buildPk3, judgeCopies } from "../scenarios/netpointblank.mjs";
import { readPk3 } from "../src/udmf.mjs";

test("every item a map fires is a class of the file, and each map has a control", () => {
  const text = readPk3(buildPk3()).find((f) => f.name === "decorate.txt").data.toString();
  for (const { items, cls } of Object.values(MAPS)) {
    assert.ok(items.control);
    for (const name of [cls, ...Object.values(items)]) assert.ok(text.includes(`Actor ${name}`), name);
  }
});

const server = { x: 520, y: 256, z: 32, sprite: "BAL1C" };
const copy = (over) => [{ role: "player", drawn: { ...server, ...over } }];

test("a copy near the server's in its frame passes", () => {
  assert.equal(judgeCopies(server, copy({ x: 518 })).bad, 0);
});

test("a copy far off, one in another frame, one not drawn and a missile the server has not got all fail", () => {
  assert.equal(judgeCopies(server, copy({ x: 505 })).bad, 1);
  assert.equal(judgeCopies(server, copy({ sprite: "BAL1A" })).bad, 1);
  assert.equal(judgeCopies(server, [{ role: "player", drawn: undefined }]).bad, 1);
  assert.equal(judgeCopies(undefined, copy({})).bad, 2);
});
