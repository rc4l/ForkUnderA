import test from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { VANTAGES, BOXES, buildStackBesideWad } from "../scenarios/stackbeside.mjs";

const textmap = () => readWad(buildStackBesideWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1");

test("the yard is stacked onto the room upstairs by one pair of look-only stack things", () => {
  const text = textmap();
  assert.equal(text.match(/id = 7;/g).length, 2);
  assert.match(text, /texturetop = "COMPBLUE";/);
});

test("the view from outside the stack and the one inside it are each judged", () => {
  assert.deepEqual(Object.values(BOXES.MAP01).map((b) => b.vantage), VANTAGES.map((v) => v.name));
});
