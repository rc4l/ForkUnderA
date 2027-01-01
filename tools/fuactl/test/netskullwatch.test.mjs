// [MGOOOOOO] netskullwatch's reading of what a view is taken from.
import test from "node:test";
import assert from "node:assert/strict";
import { standsAt } from "../scenarios/netskullwatch.mjs";

const skull = { x: 540, y: 520, z: 72 }, body = { x: 640, y: 512, z: 0 };

test("a view is the skull's or the body's by its place and height", () => {
  assert.equal(standsAt([541, 520, 78], skull, body), "the skull");
  assert.equal(standsAt([640, 512, 7], skull, body), "the body");
  assert.equal(standsAt([541, 520, 78], undefined, body), "neither");
});

test("the skull's height over the body's place is neither", () => {
  assert.equal(standsAt([640, 512, 79], skull, body), "neither");
  assert.equal(standsAt([540, 520, 7], skull, body), "neither");
});
