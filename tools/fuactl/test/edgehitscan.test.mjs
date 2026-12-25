import test from "node:test";
import assert from "node:assert/strict";
import { YAWS, WEST, EAST, SHOOTER, judgePuffs } from "../scenarios/edgehitscan.mjs";

test("some shots end past 32768 units from the map's west edge and some do not, on a map inside the span", () => {
  const PISTOL = 8192, past = YAWS.filter((d) => SHOOTER.x + PISTOL * Math.cos((d * Math.PI) / 180) - WEST > 32768);
  assert.ok(past.length >= 4 && past.length < YAWS.length);
  assert.ok(EAST - WEST < 32768);
});

test("a yaw with no puff fails and is named", () => {
  const all = Object.fromEntries(YAWS.map((y) => [y, 1]));
  assert.equal(judgePuffs("x", all).failed, 0);
  assert.match(judgePuffs("x", { ...all, 45: 0 }).line, /no puff from the shots at yaw 45$/);
});
