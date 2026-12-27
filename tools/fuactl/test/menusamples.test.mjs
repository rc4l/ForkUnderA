import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { NAMES, expectedPictures, judgeMenuSampleFrom, configs } from "../scenarios/menusamples.mjs";
import { samplesIn, SAMPLES } from "../src/samplepacks.mjs";
import { SITE, listPages } from "../src/docsite.mjs";

const lump = 'backdrop "SKY1" tile\ntitle "M_DOOM"\n';
const good = { lump, name: "FUA sample 1", texts: [{ text: "FUA sample 1" }], images: [{ name: "SKY1" }, { name: "M_DOOM" }], log: "loaded\n" };

test("every sample in the docs is run, from its download, and names its two pictures", () => {
  assert.deepEqual([...samplesIn(listPages()).keys()].sort(), [...NAMES].sort());
  assert.deepEqual(configs().map((c) => c.wad.readUInt32LE(0)), NAMES.map(() => 0x04034b50));
  for (const n of NAMES) assert.equal(expectedPictures(fs.readFileSync(path.join(SITE, SAMPLES, n, "fuabrows.txt"), "utf8")).length, 2, n);
});

test("a sample that draws and reports nothing passes", () => {
  const r = judgeMenuSampleFrom("MAP01 skull", good);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS MAP01 skull: SKY1 and M_DOOM drawn/);
});

test("a missing picture, no server and a reported lump each fail", () => {
  const { line, failed } = judgeMenuSampleFrom("x", { ...good, texts: [], images: [{ name: "SKY1" }], log: "FUAHEADR line 3: unknown keyword 'x'\n" });
  assert.equal(failed, 1);
  for (const f of ["M_DOOM is not drawn", '"FUA sample 1" is not listed', "FUAHEADR line 3"]) assert.ok(line.includes(f), f);
});
