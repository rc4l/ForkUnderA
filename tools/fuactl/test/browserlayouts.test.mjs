import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeLayoutFrom, readLayout, tallestRun, STYLES, CONFIGS, HOSTNAME, ROW_HEIGHT, TITLE_STEP } from "../scenarios/browserlayouts.mjs";

// [Doruk-Aksoy] A 1000x500 frame at two pixels a unit.
const texts = (over = {}) => Object.values({
  row: { text: HOSTNAME, x: 100, y: 120, w: 90 }, count: { text: "0/32", x: 850, y: 120, w: 30 },
  title: { text: HOSTNAME, x: 60, y: 320, w: 90 }, map: { text: "MAP01  -  Cooperative", x: 60, y: 320 + 2 * TITLE_STEP, w: 150 },
  files: { text: "freedoom2.wad", x: 420, y: 320, w: 80 }, who: { text: "No one playing", x: 780, y: 320, w: 90 },
  join: { text: "JOIN", x: 180, y: 440, w: 30 }, ...over }).filter(Boolean);
const stacked = { texts: texts(), width: 1000, height: 500, rowRun: 2 * ROW_HEIGHT, backdrop: 50000, cursor: 0 };
const classic = { ...stacked, texts: texts({ row: { text: HOSTNAME, x: 120, y: 120, w: 170 } }), backdrop: 400000, cursor: 900 };

test("each layout has a config whose wad carries its lump", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["stacked", "classic"]);
  for (const c of CONFIGS) assert.ok(c.wad.toString("latin1").includes(STYLES[c.name]), c.name);
});

test("the row and the details' name are told apart by height", () => {
  const f = readLayout([...texts(), { text: `${HOSTNAME} 2`, x: 100, y: 150, w: 100 }], HOSTNAME);
  assert.equal(f.row.y, 120);
  assert.equal(f.title.y, 320);
});

test("the tallest run of a column is measured", () => {
  const data = Buffer.from([1, 9, 9, 1, 9].flatMap((v) => [v, v, v]));
  assert.equal(tallestRun({ w: 1, h: 5, channels: 3, data }, (px) => px[0] === 9, 0), 2);
});

test("both layouts pass as they should look", () => {
  for (const [name, m] of [["stacked", stacked], ["classic", classic]]) {
    const r = judgeLayoutFrom(`MAP01 ${name}`, name, m);
    assert.equal(r.failed, 0, r.line);
    assert.match(r.line, /^PASS MAP01 .*: details under a full-width list, rows 48 pixels tall/);
  }
});

test("the shipped layout fails both", () => {
  const split = texts({ title: { text: HOSTNAME, x: 660, y: 121, w: 90 }, map: { text: "MAP01", x: 660, y: 149, w: 50 }, count: { text: "0/32", x: 520, y: 120, w: 30 },
    files: { text: "freedoom2.wad", x: 660, y: 200, w: 80 }, who: { text: "No one playing", x: 660, y: 240, w: 90 }, join: { text: "JOIN", x: 780, y: 440, w: 30 } });
  const line = (name, over) => judgeLayoutFrom("x", name, { ...stacked, texts: split, rowRun: 32, ...over }).line;
  for (const f of ["the details are not under the list", "JOIN is at 780 of 1000", "not side by side", "the player count is at 520 of 1000", "a row is 32 pixels tall, not 48"]) assert.ok(line("stacked").includes(f), f);
  for (const f of ["the backdrop shows through 10% of the frame", "not in BigFont", "the main menu's cursor drew 0 pixels"]) assert.ok(line("classic").includes(f), f);
});

test("a stacked list without panels or in another font fails, and so does an empty screen", () => {
  assert.match(judgeLayoutFrom("x", "stacked", { ...stacked, backdrop: 400000 }).line, /the panels are missing/);
  assert.match(judgeLayoutFrom("x", "stacked", { ...stacked, texts: classic.texts }).line, /the rows changed font/);
  assert.match(judgeLayoutFrom("x", "stacked", { ...stacked, texts: [] }).line, /nothing on the screen reads as row, title, map, players, files, who, join/);
});
