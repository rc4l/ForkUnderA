import test from "node:test";
import assert from "node:assert/strict";
import { DECORATE, WEAPONS, FRACTIONS, drawnLetters, tickFaults, pictureFault } from "../scenarios/subticframes.mjs";

test("the frames weapons rest on A and pass the rest through, each with a frame wanted per fraction", () => {
  assert.match(DECORATE, /actor ZxFramesHalf : Weapon[\s\S]*PISG A 0\.5 A_WeaponReady\n\t\tPISG B 0\.5\n\t\tLoop/);
  assert.match(DECORATE, /actor ZxFramesSpeed : Weapon\n\{\n\tfua_AnimSpeed "Ready", 2\n\tfua_MinAnimTics "Ready", 0/);
  for (const w of WEAPONS) if (w.shows) assert.equal(w.shows.length, FRACTIONS.length, w.name);
});

test("drawnLetters reads the PISG frames fua_2d_list names, and nothing else", () => {
  const listing = "  3: 512,400 228x166 PISGB0 alpha 1.00\n  4: 0,0 1280x720 (fill) alpha 0.50\n  9: 1,2 3x4 PISFA0 alpha 1.00\n12 2D draws, 1 of them named so\n";
  assert.deepEqual(drawnLetters(listing), ["B"]);
  assert.deepEqual(drawnLetters("0 2D draws, 0 of them named so"), []);
});

test("tickFaults names each fraction drawn with another frame, none, or two", () => {
  const half = WEAPONS.find((w) => w.name === "ZxFramesHalf");
  assert.deepEqual(tickFaults(half, "A", [["B"], ["B"], ["A"], ["A"], ["A"]]), []);
  assert.deepEqual(tickFaults(half, "A", [["A"], ["B"], [], ["A", "B"], ["A"]]), ["a half-tic pair: resting in A, drew 0: A not B, 0.5: none not A, 0.75: A+B not A"]);
  const whole = WEAPONS.find((w) => w.name === "ZxFramesWhole");
  assert.deepEqual(tickFaults(whole, "B", FRACTIONS.map(() => ["B"])), []);
  assert.equal(tickFaults(whole, "B", [["C"], ["B"], ["B"], ["B"], ["B"]]).length, 1);
});

test("pictureFault wants a change where the frames differ and none where they do not", () => {
  const half = WEAPONS.find((w) => w.name === "ZxFramesHalf"), whole = WEAPONS.find((w) => w.name === "ZxFramesWhole");
  assert.deepEqual(pictureFault(half, 40), []);
  assert.match(pictureFault(half, 1)[0], /under 12, though the frames differ/);
  assert.deepEqual(pictureFault(whole, 0.5), []);
  assert.match(pictureFault(whole, 9)[0], /over 2, though the frame is the same/);
});
