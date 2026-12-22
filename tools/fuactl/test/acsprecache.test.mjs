import { test } from "node:test";
import assert from "node:assert/strict";
import { buildAcsPrecacheWad, parsePrecacheCounts, judgeAcsPrecache, toneWav, EXPECTED, STRINGS, SIDES } from "../scenarios/acsprecache.mjs";

const LOG = "FUA caching: 120 textures (3.1 MB) marked in 2 ms\nFUA caching: 40 sounds precached\n"
  + "FUA caching: 119 textures (3.0 MB) marked in 2 ms\nFUA caching: 38 sounds precached\n";

test("each level load's counts are read in order", () => {
  assert.deepEqual(parsePrecacheCounts(LOG), [{ textures: 120, sounds: 40 }, { textures: 119, sounds: 38 }]);
  assert.deepEqual(parsePrecacheCounts(""), []);
  assert.deepEqual(parsePrecacheCounts("FUA caching: 3 textures (0.1 MB) marked in 1 ms\n"), []);
});

test("exactly the expected extra sounds and textures pass", () => {
  const [on, off] = parsePrecacheCounts(LOG);
  assert.equal(judgeAcsPrecache("x", on, off, EXPECTED.classes).failed, 0);
  assert.equal(judgeAcsPrecache("x", { textures: 119, sounds: 39 }, off, EXPECTED.sounds).failed, 0);
  assert.equal(judgeAcsPrecache("x", on, off, EXPECTED.sounds).failed, 1);
});

test("each side has its expected counts, and the default side leaves the level unset", () => {
  for (const side of SIDES) assert.equal(side.expected, EXPECTED[side.name], side.name);
  assert.equal(SIDES.find((s) => s.name === "sounds").launchCvars.fua_caching_acs_names, undefined);
  assert.equal(SIDES.find((s) => s.name === "classes").launchCvars.fua_caching_acs_names, 2);
});

test("no names taken, one too many, or a missing load each fail", () => {
  const off = { textures: 119, sounds: 38 };
  const e = EXPECTED.classes;
  assert.match(judgeAcsPrecache("x", off, off, e).line, /^FAIL x: 0 more sounds and 0 more textures/);
  assert.match(judgeAcsPrecache("x", { textures: 120, sounds: 41 }, off, e).line, /^FAIL x: 3 more sounds/);
  assert.match(judgeAcsPrecache("x", { textures: 121, sounds: 40 }, off, e).line, /^FAIL x: 2 more sounds and 2 more textures/);
  assert.match(judgeAcsPrecache("x", off, undefined, e).line, /holds one precache count/);
  assert.match(judgeAcsPrecache("x", undefined, undefined, e).line, /holds no precache count/);
});

test("the wad holds the sounds, the class, its sprite and the script's strings", () => {
  const text = buildAcsPrecacheWad().toString("latin1");
  for (const name of ["SNDINFO", "DECORATE", "ZXPING", "ZXSEE", "ZXAOA0", "BEHAVIOR", "ZXAcsOnly", ...STRINGS]) assert.ok(text.includes(name), name);
  const wav = toneWav();
  assert.equal(wav.toString("latin1", 0, 4), "RIFF");
  assert.equal(wav.readUInt32LE(40), wav.length - 44);
});
