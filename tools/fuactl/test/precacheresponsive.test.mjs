import { test } from "node:test";
import assert from "node:assert/strict";
import { parsePrecacheReport, judgePrecacheResponsive, PRECACHE_SIDES, MIN_PRECACHE_MS } from "../scenarios/precacheresponsive.mjs";

const [unpeeked, peeked] = PRECACHE_SIDES;
const REPORT = "vulkan: 410 marked textures (52.0 MB) made ahead in 16400 ms (pixels 1, create 2, send 3)\nvulkan: precache's longest stretch without a message peek 41 ms (fua_dg_precache_responsive 1)\n";

test("the report gives the precache's length and longest stretch without a peek", () => {
  assert.deepEqual(parsePrecacheReport(REPORT), { ms: 16400, longestMs: 41 });
  assert.equal(parsePrecacheReport("vulkan: 410 marked textures (52.0 MB) made ahead in 16400 ms"), null);
  assert.equal(parsePrecacheReport(""), null);
});

test("each side passes only when the hung flag is seen as it expects", () => {
  const report = { ms: 16400, longestMs: 41 };
  assert.equal(judgePrecacheResponsive(unpeeked, { report, hungPolls: 3, polls: 9 }).failed, 0);
  assert.equal(judgePrecacheResponsive(unpeeked, { report, hungPolls: 0, polls: 9 }).failed, 1);
  assert.equal(judgePrecacheResponsive(peeked, { report, hungPolls: 0, polls: 9 }).failed, 0);
  assert.match(judgePrecacheResponsive(peeked, { report, hungPolls: 1, polls: 9 }).line, /^FAIL peeked: 1 of 9/);
});

test("a short precache, an unseen window or no report fails rather than passing unproven", () => {
  assert.match(judgePrecacheResponsive(peeked, { report: { ms: MIN_PRECACHE_MS - 1, longestMs: 1 }, hungPolls: 0, polls: 4 }).line, /under the/);
  assert.match(judgePrecacheResponsive(peeked, { report: { ms: 16400, longestMs: 1 }, hungPolls: 0, polls: 0 }).line, /never seen/);
  assert.match(judgePrecacheResponsive(peeked, { report: null, hungPolls: 0, polls: 4 }).line, /no precache report/);
});
