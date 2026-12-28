// [Doruk-Aksoy] iwadstore's file and its judges, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { NAME, LAUNCHES, buildIwad, readsIn, storedDigests, sha256, judgeLaunch } from "../scenarios/iwadstore.mjs";
import { readWad } from "../src/udmf.mjs";
import { tempDir } from "../src/tempdir.mjs";

test("two builds hold a MAP01, are one size and differ", () => {
  const [a, b] = [buildIwad(100), buildIwad(200)];
  assert.ok(readWad(a).some((l) => l.name === "MAP01"));
  assert.equal(a.length, b.length);
  assert.notEqual(sha256(a), sha256(b));
});

test("only this folder's file counts as read, however its path is written", () => {
  const log = ["IWADs: reading C:\\Temp\\X/doom2.wad, new or changed", "IWADs: reading C:/other/doom2.wad, new", "IWADs: reading c:/temp/x/DOOM2.wad, new", "W_Init: Init WADfiles."].join("\r\n");
  assert.equal(readsIn(log, "C:/Temp/X"), 2);
  assert.equal(readsIn("", "C:/Temp/X"), 0);
});

test("a torn copy in the store does not count", () => {
  const root = tempDir("iwadstoretest"), bytes = buildIwad(100), good = sha256(bytes);
  assert.deepEqual(storedDigests(root), []);
  for (const d of [good, "0".repeat(64)]) {
    fs.mkdirSync(path.join(root, "iwads", d), { recursive: true });
    fs.writeFileSync(path.join(root, "iwads", d, NAME), bytes);
  }
  fs.writeFileSync(path.join(root, "iwads", "known.txt"), "");
  assert.deepEqual(storedDigests(root), [good]);
});

test("a launch passes on its reads and a whole copy of every build so far", () => {
  const [first, again] = LAUNCHES;
  assert.equal(judgeLaunch(first, 1, ["a"], ["a"]), null);
  assert.equal(judgeLaunch(again, 0, ["a"], ["a"]), null);
  assert.equal(judgeLaunch(first, 0, ["a"], ["a"]), "a new file: read 0 times, want 1");
  assert.equal(judgeLaunch(again, 1, ["a"], ["a"]), "the same file: read 1 times, want 0");
  assert.match(judgeLaunch(first, 1, [], ["abcdefgh12"]), /no whole copy of abcdefgh$/);
});
