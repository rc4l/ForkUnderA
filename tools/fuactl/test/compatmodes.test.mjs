import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { word, COMPATF, COMPATF2, PRESETS, COMPLVLS, BASE_COMPLVL, buildPk3, judgeFlags, readProbe, readCvars, presetChain, runInUzdoom, VOODOO_CARRY, oursPreset, oursComplvl, GAMECONF, GAMECONF_FLAGS } from "../scenarios/compatmodes.mjs";

test("a flag word is the signed 32-bit sum of its named bits, and an unknown name is refused", () => {
  assert.equal(word(COMPATF2, ["BADANGLES", "TRANSFERSECRET"]), 1 | (1 << 21));
  assert.equal(word(COMPATF2, ["NOSOULCEILBOUNCE", "NOCOUNTLOST"]), (1 << 22) | (1 << 28));
  assert.equal(word(COMPATF, ["MASKEDMIDTEX"]), -2147483648);
  assert.throws(() => word(COMPATF, ["NOPE"]), /no compat bit NOPE/);
});

test("there are ten presets, the first empty, and four COMPLVLs", () => {
  assert.equal(PRESETS.length, 10);
  assert.deepEqual(PRESETS[0], { compatflags: 0, compatflags2: 0 });
  assert.deepEqual(Object.keys(COMPLVLS), ["vanilla", "boom", "mbf", "mbf21"]);
  assert.ok(COMPLVLS.vanilla.compatflags & (1 << COMPATF.VILEGHOSTS));
});

test("a COMPLVL pk3 defines MAP01 and holds the lump, and the probe only goes to UZDoom", () => {
  const text = (o) => buildPk3(o).toString("latin1");
  assert.ok(!text({}).includes("mapinfo.txt"));
  assert.ok(text({ complvl: "boom" }).includes("complvl.txt") && text({ complvl: "boom" }).includes('map MAP01 "Compat"'));
  assert.ok(text({ probe: true }).includes("ZxCompatProbe"));
  // [Doruk-Aksoy] The base-map case defines no map of its own.
  assert.ok(!text({ complvl: BASE_COMPLVL.lump, defineMap: false }).includes("mapinfo.txt"));
  assert.ok(!text({ complvl: BASE_COMPLVL.lump, defineMap: false, probe: true }).includes("map MAP01"));
});

test("each word that differs is named with both values", () => {
  const want = { compatflags: 5, compatflags2: 9 };
  assert.equal(judgeFlags("x", { compatflags: 5, compatflags2: 9 }, want), null);
  assert.equal(judgeFlags("x", { compatflags: 4, compatflags2: 9 }, want), "x: compatflags 4, UZDoom's 5");
  assert.equal(judgeFlags("x", { compatflags: 4, compatflags2: 8 }, want), "x: compatflags 4, UZDoom's 5, compatflags2 8, UZDoom's 9");
  assert.equal(judgeFlags("x", null, want), "x: never read");
});

test("UZDoom's chain sets every preset from the console and prints its cvars, read back in order", () => {
  const chain = presetChain();
  assert.ok(chain.startsWith("wait 3;compatmode 0;wait 2;compatflags;compatflags2;compatmode 1"));
  assert.ok(chain.endsWith("compatmode 9;wait 2;compatflags;compatflags2;quit"));
  assert.deepEqual(readCvars('"compatflags" is "1" (default: "0")\n"compatflags2" is "2"\n"compatflags" is "-3"\n"compatflags2" is "4"'),
    [{ compatflags: 1, compatflags2: 2 }, { compatflags: -3, compatflags2: 4 }]);
  assert.deepEqual(readProbe("zxcompat 1 2\nzxcompat -3 4"), [{ compatflags: 1, compatflags2: 2 }, { compatflags: -3, compatflags2: 4 }]);
});

test("UZDoom's presets are judged by their cvars and the COMPLVLs by the level each loads", () => {
  const dir = fs.mkdtempSync(path.join(os.tmpdir(), "compatmodes-test-"));
  const cvars = (f) => `"compatflags" is "${f.compatflags}"\n"compatflags2" is "${f.compatflags2}"`;
  const level = (f) => `zxcompat ${f.compatflags} ${f.compatflags2}`;
  const named = (pk3) => pk3.match(/complvl-(\w+)\.pk3$/)[1].replace("base", BASE_COMPLVL.level);
  const good = runInUzdoom({ dir, run: (o) => (o.pk3.endsWith("presets.pk3") ? PRESETS.map(cvars).join("\n") : level(COMPLVLS[named(o.pk3)])) });
  assert.equal(good.line, "PASS uzdoom: 10 compatmodes and 5 COMPLVLs as expected");
  const bad = runInUzdoom({ dir, run: () => cvars(PRESETS[0]) });
  assert.equal(bad.failed, 1);
  assert.match(bad.line, /^FAIL uzdoom: compatmode 1: /);
});

test("ours adds only the voodoo carry to the MBF21 presets and COMPLVL, and an ID24 GAMECONF sets it alone", () => {
  assert.equal(VOODOO_CARRY, 1 << 30);
  for (let mode = 0; mode < PRESETS.length; mode++) {
    const extra = mode === 8 || mode === 9 ? VOODOO_CARRY : 0;
    assert.deepEqual(oursPreset(mode), { compatflags: PRESETS[mode].compatflags, compatflags2: (PRESETS[mode].compatflags2 | extra) | 0 });
  }
  for (const level of Object.keys(COMPLVLS)) assert.equal(oursComplvl(level).compatflags2, (COMPLVLS[level].compatflags2 | (level === "mbf21" ? VOODOO_CARRY : 0)) | 0);
  assert.equal(JSON.parse(GAMECONF).data.executable, "id24");
  assert.deepEqual(GAMECONF_FLAGS, { compatflags: 0, compatflags2: VOODOO_CARRY });
  assert.ok(buildPk3({ gameconf: GAMECONF }).includes(Buffer.from("gameconf.json")));
});
