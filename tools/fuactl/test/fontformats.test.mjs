// [Doruk-Aksoy] The font formats template: its folder and sheet fonts, its lines and their boxes.
import { test } from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { buildFontFormatsPk3, stripes, sheet, SHEET_CELL, LINES, BOXES, SIDES } from "../scenarios/fontformats.mjs";

const files = () => Object.fromEntries(readPk3(buildFontFormatsPk3()).map((f) => [f.name, f.data]));

test("stripes alternate their two colours along the diagonal, and a sheet lays cells left to right", () => {
  const px = stripes(4, 1, [1, 2, 3], [9, 9, 9], 2);
  assert.deepEqual([...px], [1, 2, 3, 1, 2, 3, 9, 9, 9, 9, 9, 9]);
  const a = Buffer.from([1, 1, 1]), b = Buffer.from([2, 2, 2]);
  assert.deepEqual([...sheet([a, b], 1, 1)], [1, 1, 1, 2, 2, 2]);
});

test("the pk3 holds MAP01, the folder font's inf and glyphs, one sheet picture of three cells, and a BigFont folder", () => {
  const f = files();
  assert.ok(f["maps/MAP01.wad"]);
  assert.match(String(f["fonts/zxfold/font.inf"]), /Kerning 2\nSpaceWidth 6/);
  assert.equal(String(f["fonts/zxsheet/font.inf"]), `CellSize ${SHEET_CELL.w}, ${SHEET_CELL.h}\n`);
  for (const n of ["fonts/zxfold/0041.png", "fonts/zxfold/0042.png", "fonts/zxsheet/0041.png", "fonts/bigfont/0041.png", "fonts/bigfont/0042.png"]) {
    assert.ok(f[n], n);
  }
  assert.equal(f["fonts/zxsheet/0041.png"].readUInt32BE(16), SHEET_CELL.w * 3, "three cells across");
});

test("each line has its own box under the next line's top, and both sides hide the status bar", () => {
  assert.deepEqual(Object.keys(BOXES.MAP01), LINES.map((l) => l.name));
  const boxes = LINES.map((l) => BOXES.MAP01[l.name].box);
  boxes.slice(1).forEach((b, i) => assert.ok(boxes[i][3] <= b[1] + 0.05, LINES[i].name));
  assert.ok(SIDES.some((s) => s.uzdoom) && SIDES.every((s) => s.cvars.screenblocks === 12));
});
