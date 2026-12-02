import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { judgeBanners, buildUmapinfoPk3, runInUzdoom, UMAPINFO, BANNERS } from "../scenarios/umapinfo.mjs";

test("the banners pass in order, colour codes and all, and name the first one missing", () => {
  assert.deepEqual(judgeBanners(BANNERS.map((b) => `\x1c+${b}\n`).join("junk\n")), []);
  assert.deepEqual(judgeBanners(BANNERS.map((b) => `+${b.replace("MAP", "map")}`).join("\n")), []);
  assert.deepEqual(judgeBanners(BANNERS.slice(0, 2).join("\n")), [`never logged "${BANNERS[2]}" after the ones before it`]);
  assert.deepEqual(judgeBanners([BANNERS[1], BANNERS[0], BANNERS[0], BANNERS[3]].join("\n")), [`never logged "${BANNERS[1]}" after the ones before it`]);
});

test("the pk3 holds four maps and the UMAPINFO naming the three it judges", () => {
  const text = buildUmapinfoPk3().toString("latin1");
  for (const map of ["MAP01", "MAP02", "MAP03", "MAP04"]) assert.ok(text.includes(`maps/${map}.wad`), map);
  assert.ok(text.includes("umapinfo.txt"));
  for (const name of ["Umap Entry", "Umap Third", "Umap New"]) assert.ok(UMAPINFO.includes(`levelname = "${name}"`), name);
  assert.match(UMAPINFO, /bossaction = Fatso, 11, 0/);
});

test("UZDoom runs the same steps and is judged by its log", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "umapinfo-test-"));
  let asked;
  const pass = runInUzdoom({ dir, run: (o) => { asked = o; return BANNERS.join("\n"); } });
  assert.equal(pass.failed, 0);
  assert.match(pass.line, /^PASS uzdoom: /);
  assert.equal(asked.map, "MAP01");
  assert.ok(fs.existsSync(asked.pk3));
  assert.match(asked.chain, /nextsecret;wait 70;map MAP01;.*kill monsters;wait \d+;quit$/);
  const fail = runInUzdoom({ dir, run: () => "" });
  assert.equal(fail.failed, 1);
  assert.match(fail.line, /^FAIL uzdoom: never logged/);
  fs.rmSync(dir, { recursive: true, force: true });
});
