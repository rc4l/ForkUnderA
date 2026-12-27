import { test } from "node:test";
import assert from "node:assert/strict";
import * as pics from "../scenarios/browserpictures.mjs";
import * as icons from "../scenarios/browsericons.mjs";

const LOG = "FUABROWS: no picture named 'ZXNONE'; it is not drawn.\nFUABROWS: no sound named 'zx/none'; using 'menu/cursor'.\n";
const good = { counts: { backdrop: 9000, tab: 400 }, edge: 14, height: 720, texts: [{ text: pics.WORDS }], log: LOG };
const strip = (row) => ({ w: row.length, h: 1, channels: 3, data: Buffer.from(row.flat()) });

test("both wads carry their lump and every picture it names", () => {
  for (const s of [pics, icons]) {
    const body = pics.buildBrowserPicturesWad(s.STYLE, s.PICTURES).toString("latin1");
    for (const name of [s.STYLE, "FUABROWS", ...Object.keys(s.PICTURES)]) assert.ok(body.includes(name), name);
    for (const name of Object.keys(s.PICTURES)) assert.ok(s.STYLE.includes(name) && name.length <= 8, `${name} is used and fits a lump name`);
  }
});

test("a framed picture has its edge and its middle", () => {
  const { px } = pics.framed(4, 4, 1, [9, 9, 9], [1, 2, 3]);
  assert.deepEqual([...px.subarray(0, 3)], [9, 9, 9]);
  assert.deepEqual([...px.subarray(15, 18)], [1, 2, 3]);
  assert.deepEqual([...px.subarray(45, 48)], [9, 9, 9]);
});

test("each scenario's colours are told apart", () => {
  for (const { COLOURS } of [pics, icons]) for (const rgb of Object.values(COLOURS))
    assert.equal(Object.values(COLOURS).filter((other) => pics.near(other)(rgb)).length, 1, String(rgb));
});

test("the first run of an edge is measured from the left", () => {
  const e = [255, 0, 255], b = [0, 0, 0];
  assert.equal(pics.firstRun(strip([b, b, e, e, e, b, e]), pics.near(e), 0), 3);
  assert.equal(pics.firstRun(strip([b, b]), pics.near(e), 0), 0);
});

test("pictures drawn at their size pass", () => {
  const r = pics.judgeBrowserPicturesFrom("MAP01 vk", good);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS MAP01 vk: backdrop, tab drawn, the panel's edge 14 pixels of 720/);
});

test("missing pictures, a stretched edge, shipped words and silence each fail", () => {
  const r = pics.judgeBrowserPicturesFrom("x", { counts: { title: 3 }, edge: 200, height: 720, texts: [{ text: "MULTIPLAYER" }], log: "" });
  assert.equal(r.failed, 1);
  for (const f of ["the title picture drew 3 pixels", "the panel's edge is 200 pixels thick of 720, not its own 14", `no "${pics.WORDS}" tab`, "kept its shipped words",
    "the missing picture was not reported", "the missing sound was not reported"]) assert.ok(r.line.includes(f), f);
  assert.equal(pics.judgeBrowserPicturesFrom("x", { ...good, edge: 0 }).failed, 1);
});

test("a row with its icons passes, and one without them fails", () => {
  const texts = [{ text: icons.HOSTNAME }, { text: icons.WORDS }];
  const r = icons.judgeBrowserIconsFrom("MAP01 lan", { texts, counts: { lock: 100, ping: 100 } });
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /lock 100, ping 100 pixels, and the button says "Enter"/);
  const bad = icons.judgeBrowserIconsFrom("x", { texts: [], counts: { lock: 0 } });
  for (const f of [`"${icons.HOSTNAME}" is not listed`, `no "${icons.WORDS}" button`, "the lock picture drew 0 pixels"]) assert.ok(bad.line.includes(f), f);
});
