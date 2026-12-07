// [Doruk-Aksoy] The weapon layers scenario: its gun, its pk3 and its judges' readings.
import { test } from "node:test";
import assert from "node:assert/strict";
import { TURNED, PICKED, PAWN_LAYERS, PAWN_CLEARED, DECORATE, PLAYER_DECORATE, KEYCONF, TRNSLATE, buildMap, buildOverlaysScenarioPk3, layerFaults, sameLayerFaults } from "../scenarios/decorateoverlays.mjs";

test("the gun makes both layers and runs every layer function on layer 2", () => {
  for (const a of [`A_Overlay(${TURNED.layer}, "Turned", true)`, `A_Overlay(${PICKED.layer}, "Picked", true)`, "A_OverlayPivotAlign(0, PSPA_CENTER, PSPA_BOTTOM)",
    "A_OverlayPivot(0, 0.25, 0.75)", "A_OverlayRotate(0, 30)", "A_OverlayRotate(0, 15, WOF_ADD)", "A_OverlayScale(0, 1.5, 0.5)", "A_OverlayVertexOffset(0, 2, 4, -6)",
    'A_OverlayTranslation(0, "ZxLayerRed")', "A_OverlayFlags(0, PSPF_ALPHA|PSPF_FLIP, true)", "A_OverlayAlpha(0, 0.5)", "A_OverlayOffset(0, 10, 4, WOF_RELATIVE)",
    "OverlayAlpha(0) == 0.5", 'A_Jump(256, "PickedFar")'])
    assert.ok(DECORATE.includes(a), a);
  assert.match(TRNSLATE, /^ZxLayerRed = /);
});

test("each jump skips a state of another frame, so a missed jump shows", () => {
  assert.match(DECORATE, /"TurnedHeld"\)\n\t\tPISG E -1/);
  assert.match(DECORATE, /"PickedFar"\)\n\tPickedNear:\n\t\tPISG C -1/);
  assert.equal(PICKED.frame, 3);
  assert.equal(TURNED.frame, 1);
});

test("the turned offset is (10, 4) moved along a 45-degree turn", () => {
  assert.ok(Math.abs(TURNED.sx - 9.899) < 0.001 && Math.abs(TURNED.sy - 4.243) < 0.001);
});

test("the map has the starts and the pk3 its lumps", () => {
  assert.ok(buildMap().things.some((t) => t.type === 1));
  const text = buildOverlaysScenarioPk3().toString("latin1");
  for (const name of ["maps/MAP01.wad", "decorate.txt", "trnslate.txt", "keyconf.txt", "ZxLayerPlayer"]) assert.ok(text.includes(name), name);
});

const turnedRow = { layer: 2, sprite: "PISG", frame: 1, rotation: 45, pivotx: 0.25, pivoty: 0.75, scalex: 1.5, scaley: 0.5, alpha: 0.5, flags: TURNED.flags,
  sx: 9.899, sy: 4.243, translation: 589824, owner: "ZxLayerGun", offset: 20 };

test("layerFaults reads a layer's frame and fields", () => {
  assert.deepEqual(layerFaults("c", [turnedRow], TURNED), []);
  assert.deepEqual(layerFaults("c", [], TURNED), ["c has no layer 2"]);
  assert.deepEqual(layerFaults("c", [{ ...turnedRow, frame: 4, translation: 0 }], TURNED), ["c's layer 2: frame PISG 4, not PISG 1, no translation"]);
  assert.deepEqual(layerFaults("c", [{ ...turnedRow, rotation: 30, flags: 2063 }], TURNED), [`c's layer 2: rotation 30, not 45.000, flags 2063, not ${TURNED.flags}`]);
  assert.deepEqual(layerFaults("c", [{ layer: -3, sprite: "PISG", frame: 2 }], PICKED), ["c's layer -3: frame PISG 2, not PISG 3"]);
});

test("sameLayerFaults holds a client's state and translation to the server's", () => {
  assert.deepEqual(sameLayerFaults("c", [turnedRow], [turnedRow], 2), []);
  assert.deepEqual(sameLayerFaults("c", [turnedRow], [], 2), []);
  assert.deepEqual(sameLayerFaults("c", [{ ...turnedRow, offset: 19 }], [turnedRow], 2), ["c's layer 2 is in ZxLayerGun+19 translated 589824, the server's in ZxLayerGun+20 translated 589824"]);
});

test("the player class is the only one, weaponless, and its block tests A_Overlay's and A_ClearOverlays' results once", () => {
  assert.equal(KEYCONF, "clearplayerclasses\naddplayerclass ZxLayerPlayer\n");
  assert.match(PLAYER_DECORATE, /Player\.StartItem "Clip", 10/);
  for (const a of ['if (A_Overlay(-7, "Badge", true) && !A_Overlay(-7, "Badge", true))', `if (A_ClearOverlays(${PAWN_CLEARED[1]}, ${PAWN_CLEARED[0]}) == 2)`, "user_made = 1;", 'A_Jump(256, "BadgeFar")'])
    assert.ok(PLAYER_DECORATE.includes(a), a);
  assert.deepEqual(PAWN_LAYERS.map((w) => w.layer), [-7, -8, -10]);
});

test("layerFaults holds a player layer to its owner class and owner bit", () => {
  const row = { layer: -7, sprite: "PISG", frame: 3, owner: "ZxLayerPlayer", pawn: true };
  assert.deepEqual(layerFaults("c", [row], PAWN_LAYERS[0]), []);
  assert.deepEqual(layerFaults("c", [{ ...row, owner: "ZxLayerGun", pawn: false }], PAWN_LAYERS[0]), ["c's layer -7: in ZxLayerGun's state, not ZxLayerPlayer's, not the player's own"]);
  assert.deepEqual(layerFaults("c", [{ ...turnedRow, pawn: true }], { ...TURNED, pawn: false }), ["c's layer 2: the player's own"]);
});
