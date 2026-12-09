import { test } from "node:test";
import assert from "node:assert/strict";
import { parseSbarDef, judgeDraws, glyphsAt, buildSbarDefPk3, pictureCounts, judgePictureCounts, SBARDEF, BROKEN, START, PATCHES } from "../scenarios/id24sbardef.mjs";

const head = "sbardef bars 3 fonts 2 active 1\nsbardef bar 0 session 0 mode 2 hud 0 weapon 1 slot 2 ammotype 0 health 100 armor 0\n";
const draw = (d) => d.map(([n, x, y]) => `sbardef draw "${n}" ${x} ${y}`).join("\n");

test("fua_sbardef's report reads as the bar, its facts and each patch drawn", () => {
  const r = parseSbarDef(head + draw([["ZXBAR", 0, 168], ["ZXNUM1", 72, 171]]));
  assert.equal(r.bars, 3);
  assert.equal(r.active, true);
  assert.deepEqual(r.facts, { bar: 0, session: 0, mode: 2, hud: 0, weapon: 1, slot: 2, ammotype: 0, health: 100, armor: 0 });
  assert.deepEqual(r.draws, [["ZXBAR", 0, 168], ["ZXNUM1", 72, 171]]);
  assert.equal(parseSbarDef("sbardef none").none, true);
  assert.equal(parseSbarDef('Unknown command "fua_sbardef"').active, null);
});

test("draws pass where wanted and fail when missing, stray, extra or on another bar", () => {
  const r = parseSbarDef(head + draw(START));
  assert.deepEqual(judgeDraws(r, { bar: 0, want: START, absent: ["ZXKEY"], what: "w" }), []);
  assert.deepEqual(judgeDraws(r, { bar: 1, want: [["ZXKEY", 239, 171]], absent: ["ZXBAR"], what: "w" }), [
    "w: bar 0 is up, not 1",
    `w: ZXKEY@239,171 not drawn (drew ${START.map(([n, x, y]) => `${n}@${x},${y}`).join(" ")})`,
    "w: ZXBAR@0,168 drawn where its condition fails",
  ]);
  assert.deepEqual(judgeDraws(parseSbarDef(head), { bar: 0, only: true, what: "w" }), []);
  assert.deepEqual(judgeDraws(r, { bar: 0, want: [START[0]], only: true, what: "w" }).length, 1);
  assert.deepEqual(judgeDraws(parseSbarDef("sbardef none"), { bar: 0, what: "w" }), ["w: no SBARDEF was read"]);
  assert.deepEqual(judgeDraws(parseSbarDef("sbardef bars 3 fonts 2 active 0\n"), { bar: 0, what: "w" }), ["w: the SBARDEF bar is not up"]);
  assert.deepEqual(judgeDraws(parseSbarDef(""), { bar: 0, what: "w" }), ["w: fua_sbardef gave no report"]);
});

test("a number's glyphs read left to right within their columns and row", () => {
  const r = parseSbarDef(head + draw([["ZXNUM0", 34, 188], ["ZXNUM5", 28, 188], ["ZXNUM0", 60, 188], ["ZXNUM9", 28, 171]]));
  assert.deepEqual(glyphsAt(r, 0, 41, 188), ["ZXNUM5", "ZXNUM0"]);
  assert.deepEqual(glyphsAt(r, 60, 80, 188), ["ZXNUM0"]);
});

test("the pk3 holds the map, every picture and the lumps each variant adds", () => {
  const text = buildSbarDefPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad"));
  for (const p of Object.keys(PATCHES)) assert.ok(text.includes(`graphics/${p.toLowerCase()}.lmp`), p);
  assert.ok(text.includes("sbardef.json"));
  assert.ok(!text.includes("sbarinfo.txt"));
  assert.ok(buildSbarDefPk3({ sbarinfo: true }).toString("latin1").includes("sbarinfo.txt"));
  assert.ok(buildSbarDefPk3({ sbardef: BROKEN }).toString("latin1").includes('"conditions": []'));
  assert.equal(SBARDEF.data.statusbars.length, 3);
});

test("a picture's bottom rows and marks are counted by colour and judged against their bounds", () => {
  const blue = [0, 0, 200], green = [0, 200, 0], grey = [90, 90, 90];
  // [Doruk-Aksoy] A 10 by 25 RGB picture: its bottom two rows blue but one pixel, and three green pixels above.
  const w = 10, h = 25, data = Buffer.alloc(w * h * 3);
  for (let y = 0; y < h; y++) for (let x = 0; x < w; x++) {
    const c = y >= 23 && !(y === 24 && x === 0) ? blue : y === 5 && x < 3 ? green : grey;
    data.set(c, (y * w + x) * 3);
  }
  const counts = pictureCounts({ w, h, channels: 3, colorType: 2, data }, [1, 2, 198], green);
  assert.equal(counts.barShare, 19 / 20);
  assert.equal(counts.fullCount, 3);
  assert.deepEqual(judgePictureCounts(counts, { barShare: [0.4, 1], fullCount: [0, 50], what: "p" }), []);
  assert.deepEqual(judgePictureCounts(counts, { barShare: [0, 0.05], fullCount: [300, Infinity], what: "p" }), [
    "p: 95.0% of the bottom rows are the bar's colour, not 0-5%",
    "p: 3 pixels are the fullscreen mark's colour, not 300-Infinity",
  ]);
});
