import { test } from "node:test";
import assert from "node:assert/strict";
import { buildHeaderPicturesWad, countMatching, judgeHeaderPicturesFrom, isBar, isHome, PICTURES, STYLE, MIN_PIXELS } from "../scenarios/headerpictures.mjs";

const text = (t, y) => ({ x: 100, y, w: 40, text: t });
const counts = { ZXCAP: 300, ZXMID: 2000, ZXHOME: 900 };
const good = { texts: [text("Play Online!", 30), text("Search", 120), text("Customize Controls", 180)], barRows: 75, height: 720, counts };

// [Doruk-Aksoy] A frame w wide whose top `rows` rows are `rgb` and the rest grey.
const frame = (w, h, rows, rgb) => {
  const data = Buffer.alloc(w * h * 3, 90);
  for (let i = 0; i < w * rows; i++) data.set(rgb, i * 3);
  return { w, h, channels: 3, data };
};

test("the wad carries every picture and the style", () => {
  const body = buildHeaderPicturesWad().toString("latin1");
  for (const p of PICTURES) assert.ok(body.includes(p.name), p.name);
  assert.ok(body.includes(STYLE));
  assert.ok(body.includes("\x89PNG"));
});

test("pixels are counted only in the bar's rows and only of their colour", () => {
  const img = frame(10, 10, 4, PICTURES[3].rgb);
  assert.equal(countMatching(img, isHome, 4), 40);
  assert.equal(countMatching(img, isHome, 2), 20);
  assert.equal(countMatching(img, isHome, 50), 40);
  assert.equal(countMatching(img, isBar, 10), 0);
});

test("a bar drawn from its pictures passes", () => {
  const r = judgeHeaderPicturesFrom("MAP01 vk", good);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS MAP01 vk: bar picture 75 rows of 720/);
});

test("the gradient bar with its text labels fails on every count", () => {
  const r = judgeHeaderPicturesFrom("x", { texts: [text("Main Menu", 20), text("Search", 60)], barRows: 0, height: 720, counts: { ZXCAP: 0, ZXMID: 0, ZXHOME: 0 } });
  assert.equal(r.failed, 1);
  for (const f of ["the bar picture covers 0 rows of 720", "ZXCAP drew 0 pixels", "ZXMID drew 0 pixels", "ZXHOME drew 0 pixels", '"Main Menu" was drawn over its picture', 'no "Play Online!" label', 'no "Customize Controls" row']) assert.ok(r.line.includes(f), f);
});

test("a short bar, a missing picture and a row under the bar each fail", () => {
  assert.match(judgeHeaderPicturesFrom("x", { ...good, barRows: 50 }).line, /covers 50 rows of 720/);
  assert.match(judgeHeaderPicturesFrom("x", { ...good, counts: { ...counts, ZXHOME: MIN_PIXELS - 1 } }).line, new RegExp(`ZXHOME drew ${MIN_PIXELS - 1} pixels`));
  const under = { ...good, texts: good.texts.map((t) => (t.text === "Search" ? { ...t, y: 60 } : t)) };
  assert.match(judgeHeaderPicturesFrom("x", under).line, /the menu draws under the bar \("Search" at 60\)/);
});
