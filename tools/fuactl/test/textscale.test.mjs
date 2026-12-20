import { test } from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { buildTextScaleWad, SIDES, BOXES, SIZE } from "../scenarios/textscale.mjs";

test("the map's script carries the HudMessage text", () => {
  const lumps = readWad(buildTextScaleWad());
  assert.equal(lumps[0].name, "MAP01");
  assert.ok(lumps.find((l) => l.name === "BEHAVIOR").data.toString("latin1").includes("TEXT SCALED BY THE SCREEN"));
});

test("the oracle is the automatic size at the scenario's size, and the boxes pair the defaults with it and with scaling off", () => {
  const oracle = SIDES.find((s) => s.name === "oracle").launchCvars;
  assert.deepEqual([oracle.con_virtualwidth * 2, oracle.con_virtualheight * 2], SIZE);
  assert.equal(SIDES.find((s) => s.name === "off").launchCvars.con_scaletext, 0);
  assert.deepEqual(BOXES.MAP01.scaled.pair, ["auto", "oracle"]);
  assert.deepEqual(BOXES.MAP01.bigger.pair, ["auto", "off"]);
});
