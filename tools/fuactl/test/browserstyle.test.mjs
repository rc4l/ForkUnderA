import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { buildBrowserStyleWad, judgeBrowserStyleFrom, shareMatching, isRed, isGreen, isBlue, isPurple, STYLE, BROKEN, HEADER, MENUDEF } from "../scenarios/browserstyle.mjs";
import { styleTables, listing, rawTables } from "./browserstyle.tables.mjs";

const SRC = fs.readFileSync(new URL("../../../src/zandronum/src/features/menu-style/computation/browserstyle_compute.cpp", import.meta.url), "utf8");
const PAGE = fs.readFileSync(new URL("../../../docs/modding/lumps/FUABROWS.html", import.meta.url), "utf8");
const esc = (s) => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");

const LOG = "Script error, \"x.wad:FUABROWS\" line 2: unknown tab 'bogus', expected one of normal, hot, lit; this FUABROWS is ignored\n"
  + "FUABROWS: font 'BigFont' is 16 tall and the menu holds 12; using SmallFont\n";
const good = { panel: 0.8, tabPixels: 900, blue: 0, texts: [{ text: "MULTIPLAYER" }], prompt: 0.1, card: 0.1, log: LOG };

test("the wad carries both styles, the bar's and the menu", () => {
  const body = buildBrowserStyleWad().toString("latin1");
  for (const s of [STYLE, BROKEN, HEADER, MENUDEF, "FUABROWS", "FUAHEADR"]) assert.ok(body.includes(s), s);
});

test("the four colours are told apart", () => {
  for (const [is, px] of [[isRed, [250, 5, 5]], [isGreen, [5, 250, 5]], [isBlue, [5, 5, 250]], [isPurple, [120, 6, 122]]])
    assert.deepEqual([isRed, isGreen, isBlue, isPurple].filter((f) => f(px)), [is]);
});

test("a share leaves the skipped rows out", () => {
  const img = { w: 1, h: 4, channels: 3, data: Buffer.from([255, 0, 0, 0, 0, 0, 255, 0, 0, 0, 0, 0]) };
  assert.equal(shareMatching(img, isRed), 0.5);
  assert.equal(shareMatching(img, isRed, 0.25), 0.25);
});

test("the lumps' colours and both reports pass", () => {
  const r = judgeBrowserStyleFrom("MAP01 vk", good);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS MAP01 vk: panel 80\.0%, lit tab 900 pixels/);
});

test("a build without the lump, or a broken lump that lands, fails", () => {
  const r = judgeBrowserStyleFrom("x", { panel: 0, tabPixels: 0, blue: 0.8, texts: [], prompt: 0, card: 0, log: "" });
  assert.equal(r.failed, 1);
  for (const f of ["red covers 0.0%", "the lit tab drew 0 green pixels", "blue panel was drawn", 'no "MULTIPLAYER" tab', "the link prompt drew 0.0%",
    "the panel menu drew 0.0%", "the malformed FUABROWS was not reported", "the font too tall for the rows was not reported"]) assert.ok(r.line.includes(f), f);
});

test("the page lists every key at its default, and its sample is the scenario's lump", () => {
  const tables = styleTables(SRC);
  const { parts, tints, inks, labels, sounds, icons } = tables;
  assert.equal(parts.length, (SRC.match(/^\t\{ "\w+", "\w+", \{ \d+, \d+, \d+, \d+ \}/gm) ?? []).length);
  assert.ok(parts.length > 40 && tints.length > 40 && inks.length > 20, `${parts.length} ${tints.length} ${inks.length}`);
  assert.ok(PAGE.includes(`<pre><code>${esc(listing(tables))}</code></pre>`), "defaults");
  assert.ok(PAGE.includes(`<pre><code>${esc(STYLE)}\n</code></pre>`), "sample");
  assert.ok(labels.length > 35 && sounds.length === 5 && icons.length === 6, `${labels.length} ${sounds.length} ${icons.length}`);
  for (const i of icons) assert.ok(PAGE.includes(`<code>${i.key}</code>`), i.key);
  for (const i of inks.filter((k) => !k.color)) assert.ok(PAGE.includes(`<li><code>${i.key}</code>: `) && PAGE.includes(`follows <code>${i.follows}</code>`), i.key);
});

test("the listed opacities round back to the shipped ones, so copying the listing changes nothing", () => {
  for (const { raw, listed } of rawTables(SRC)) assert.equal(Math.round(listed * 255), raw);
});
