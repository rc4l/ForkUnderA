// [MGOOOOOO] netweaponlook's reading of a weapon layer and of what a client knows is carried.
import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, looksOf, carried } from "../scenarios/netweaponlook.mjs";

const read = (sprite, frame, sy, layer = 1) => ({ replies: [{ layers: [{ layer: 1000, sprite: "PISF", frame: 0, sy: 32 }, { layer, sprite, frame, sy }] }] });

test("the weapon's looks, the commonest first and each once", () => {
  assert.equal(looksOf([read("PISG", 0, 32), read("SHTG", 1, 48), read("SHTG", 1, 48)]), "SHTGB at 48, PISGA at 32");
  assert.equal(looksOf([{ replies: [{ layers: [] }] }, { replies: [null] }]), "none");
});

test("items are counted by class", () => {
  assert.equal(carried([{ c: "ZxPlainMode" }, { c: "ZxHiddenMode" }], "ZxPlainMode"), 1);
  assert.equal(carried([], "ZxPlainMode"), 0);
});

test("the old netcode plays too, and is marked as the one that tells no server-only token", () => {
  assert.deepEqual(CONFIGS.filter((c) => c.legacy).map((c) => c.serverCvars.fua_snap_nolegacy), [0]);
});
