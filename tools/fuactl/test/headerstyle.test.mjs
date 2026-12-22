import { test } from "node:test";
import assert from "node:assert/strict";
import { buildHeaderStyleWad, rowsMatching, isRed, judgeHeaderStyleFrom, STYLE, BROKEN } from "../scenarios/headerstyle.mjs";

const LOG = "headerstyle.wad:FUAHEADR, line 3: unknown keyword 'bogus'; this FUAHEADR is ignored.\n";
const text = (t, y) => ({ x: 100, y, w: 40, text: t });
const good = { texts: [text("Home Base", 30), text("Net Play", 30), text("Search", 120), text("Customize Controls", 180), text("st_scale=true", 0)], barRows: 96, height: 720, log: LOG };

// [Doruk-Aksoy] A frame w wide whose top `red` rows are pure red at every column and the rest grey.
const frame = (w, h, red) => {
  const data = Buffer.alloc(w * h * 3, 90);
  for (let y = 0; y < red; y++) for (let x = 0; x < w; x++) data[(y * w + x) * 3 + 1] = data[(y * w + x) * 3 + 2] = 0, data[(y * w + x) * 3] = 255;
  return { w, h, channels: 3, data };
};

test("the wad carries the style lump before the broken one", () => {
  const buf = buildHeaderStyleWad();
  assert.equal(buf.toString("latin1", 0, 4), "PWAD");
  const body = buf.toString("latin1");
  assert.ok(body.indexOf(STYLE) > 0 && body.indexOf(BROKEN) > body.indexOf(STYLE));
});

test("red rows are counted down the left edge until the first other colour", () => {
  assert.equal(rowsMatching(frame(8, 20, 7), isRed), 7);
  assert.equal(rowsMatching(frame(8, 20, 0), isRed), 0);
  assert.equal(rowsMatching(frame(8, 20, 20), isRed), 20);
});

test("a styled bar with its labels, a menu below it and the broken lump reported passes", () => {
  const r = judgeHeaderStyleFrom("MAP01 vk", good);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS MAP01 vk: red bar 96 rows of 720/);
});

test("the shipped bar fails on every count", () => {
  const r = judgeHeaderStyleFrom("MAP01 vk", { texts: [text("Main Menu", 20), text("Play Online!", 20), text("OPTIONS", 60)], barRows: 0, height: 720, log: "" });
  assert.equal(r.failed, 1);
  for (const f of ['no "Home Base" tab', 'no "Net Play" tab', '"Main Menu" was drawn', '"Play Online!" was drawn', "the bar is 0 red rows of 720", "the malformed FUAHEADR was not reported"]) assert.ok(r.line.includes(f), f);
});

test("the broken lump's label, a label off the bar and a menu row under it each fail", () => {
  const broken = judgeHeaderStyleFrom("x", { ...good, texts: [...good.texts, text("Broken", 30)] });
  assert.match(broken.line, /"Broken" was drawn/);
  const low = judgeHeaderStyleFrom("x", { ...good, texts: good.texts.map((t) => (t.text === "Net Play" ? { ...t, y: 100 } : t)) });
  assert.match(low.line, /a tab label is drawn below the bar/);
  const under = judgeHeaderStyleFrom("x", { ...good, texts: good.texts.map((t) => (t.text === "Search" ? { ...t, y: 50 } : t)) });
  assert.match(under.line, /the menu draws under the bar \("Search" at 50\)/);
  const missing = judgeHeaderStyleFrom("x", { ...good, texts: good.texts.filter((t) => t.text !== "Customize Controls") });
  assert.match(missing.line, /no "Customize Controls" row/);
  const short = judgeHeaderStyleFrom("x", { ...good, barRows: 50 });
  assert.match(short.line, /the bar is 50 red rows of 720/);
});
