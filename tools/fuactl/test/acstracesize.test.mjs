import { test } from "node:test";
import assert from "node:assert/strict";
import { judge, buildPk3, buildMap, FN, TR, TID, WANT } from "../scenarios/acstracesize.mjs";
import { THING } from "../src/doomnums.mjs";

const value = (w) => (Array.isArray(w) ? w[0] : w);
const line = (tag, values) => `${tag} ${values.map(value).join(" ")}`;
const good = () => Object.fromEntries(Object.entries(WANT).map(([tag, want]) => [tag, line(tag, want)]));

test("the run passes with every expected value and names each wrong one by index", () => {
  assert.deepEqual(judge(good()), []);
  assert.match(judge({ ...good(), a1: line("a1", [3, ...WANT.a1.slice(1)]) }).join(), /a1\[0\] is 3, not 2/);
  assert.match(judge({ ...good(), d1: "" }).join(), /script d1 logged nothing/);
  // [Doruk-Aksoy] A round pad meets the box 20 away 20 off the line, within a pixel's slack, and not 3 off.
  const offset = WANT.a1[8];
  assert.ok(Array.isArray(offset));
  assert.match(judge({ ...good(), a1: line("a1", WANT.a1.map((w, i) => (i === 8 ? value(w) + 3 * 65536 : w))) }).join(), /a1\[8\]/);
});

test("the new function and properties keep their numbers", () => {
  assert.equal(FN.TracerSize, 24062);
  assert.deepEqual([TR.HitTexture, TR.HitOffset, TR.HitOffsetZ], [20, 21, 22]);
});

test("each imp's box is as far from its line as its tid says", () => {
  const { m } = buildMap();
  const at = (id) => m.things.find((t) => t.id === id);
  const boxGap = (t, ox, oy, dx, dy) => {
    // [Doruk-Aksoy] The nearest corner or face of a 20-radius box to the line through (ox, oy) along (dx, dy).
    const len = Math.hypot(dx, dy), nx = -dy / len, ny = dx / len;
    const centre = Math.abs((t.x - ox) * nx + (t.y - oy) * ny);
    return Math.max(0, centre - 20 * (Math.abs(nx) + Math.abs(ny)));
  };
  for (const [id, gap] of [[TID.A0, 0], [TID.A20, 20], [TID.A40, 40], [TID.A80, 80]]) assert.ok(Math.abs(boxGap(at(id), 100, 200, 1, 0) - gap) < 1e-9, `A${gap}`);
  for (const [id, gap] of [[TID.D0, 0], [TID.D20, 20], [TID.D40, 40], [TID.D80, 80]]) assert.ok(Math.abs(boxGap(at(id), 100, 1100, 1, 1) - gap) < 1e-9, `D${gap}`);
  assert.equal(boxGap(at(TID.HIDDEN), 100, 4200, 1, 0), 26);
  assert.equal(boxGap(at(TID.OPEN), 100, 4200, 1, 0), 26);
  assert.equal(at(TID.A0).type, THING.DoomImp);
  assert.equal(at(TID.CACO).height, 72);
});

test("the pk3 holds the map", () => {
  assert.ok(buildPk3().length > 1000);
});
