import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { extrasAdded, lastStartup, editedEngineDir, judgeJoin, buildEditedLightsPk3, buildNetStockExtrasPk3, EDITED_GLDEFS, EXTRAS } from "../scenarios/netstockextras.mjs";
import { tempDir } from "../src/tempdir.mjs";

test("the extras a log added are read by file name from the engine's adding lines", () => {
  const log = " adding C:/fua/fua_core.pk3, 742 lumps\n adding C:/fua/lights.pk3, 9 lumps\n adding C:\\fua\\brightmaps.pk3, 40 lumps\n";
  assert.deepEqual(extrasAdded(log), EXTRAS);
  assert.deepEqual(extrasAdded(" adding C:/fua/mylights.pk3, 2 lumps\n adding C:/fua/lights.pk3.bak, 2 lumps\n"), []);
  assert.deepEqual(extrasAdded(""), []);
  assert.deepEqual(extrasAdded(" adding C:/fua/lights.pk3\x1c-, 8 lumps\n adding C:/fua/brightmaps.pk3\x1c[Gold], 500 lumps\n"), EXTRAS, "the engine colours the name's end");
});

test("a restarted engine is judged by its last startup alone", () => {
  const log = "W_Init: Init WADfiles.\n adding C:/fua/lights.pk3, 8 lumps\nwad_reload: restarting\nW_Init: Init WADfiles.\n adding C:/fua/fua_core.pk3, 742 lumps\n";
  assert.deepEqual(extrasAdded(lastStartup(log)), []);
  assert.deepEqual(extrasAdded(lastStartup(" adding C:/fua/lights.pk3, 8 lumps\n")), ["lights.pk3"], "a log without the startup line is read whole");
});

test("the edited lights.pk3 puts a light on every player, a copy other than the server's", () => {
  assert.match(EDITED_GLDEFS, /object DoomPlayer/);
  assert.ok(buildEditedLightsPk3().toString("latin1").includes("FUA_SEEPLAYERS"));
  assert.ok(buildNetStockExtrasPk3().length > 0);
});

test("the edited folder carries the engine's binaries and pk3s with lights.pk3 replaced", () => {
  const from = tempDir("nse-src-");
  for (const [name, data] of [["forkundera.exe", "exe"], ["a.dll", "dll"], ["fua_core.pk3", "core"], ["lights.pk3", "stock"], ["notes.txt", "x"]]) fs.writeFileSync(path.join(from, name), data);
  fs.mkdirSync(path.join(from, "sub.pk3"));
  const out = editedEngineDir(path.join(from, "forkundera.exe"), Buffer.from("edited"));
  assert.equal(out.engine, path.join(out.dir, "forkundera.exe"));
  assert.deepEqual(fs.readdirSync(out.dir).sort(), ["a.dll", "forkundera.exe", "fua_core.pk3", "lights.pk3"]);
  assert.equal(fs.readFileSync(path.join(out.dir, "lights.pk3"), "utf8"), "edited");
  assert.equal(fs.readFileSync(path.join(out.dir, "fua_core.pk3"), "utf8"), "core");
});

// [Doruk-Aksoy] Linux's binary has no extension and its libraries are .so files, so a copy by extension alone left the suite spawning a missing engine.
test("the edited folder carries a Linux engine and its shared libraries", () => {
  const from = tempDir("nse-src-");
  for (const [name, data] of [["forkundera", "elf"], ["libdiscord.so", "so"], ["libfoo.so.1", "so1"], ["fua_core.pk3", "core"], ["CMakeCache.txt", "x"]]) fs.writeFileSync(path.join(from, name), data);
  const out = editedEngineDir(path.join(from, "forkundera"), Buffer.from("edited"));
  assert.equal(fs.readFileSync(out.engine, "utf8"), "elf");
  assert.deepEqual(fs.readdirSync(out.dir).sort(), ["forkundera", "fua_core.pk3", "libdiscord.so", "libfoo.so.1", "lights.pk3"]);
});

test("a file the disk cannot link is copied instead", () => {
  const from = tempDir("nse-src-");
  fs.writeFileSync(path.join(from, "forkundera.exe"), "exe");
  const _fs = { ...fs, linkSync: () => { throw new Error("EXDEV"); } };
  const out = editedEngineDir(path.join(from, "forkundera.exe"), Buffer.from("e"), { _fs });
  assert.equal(fs.readFileSync(out.engine, "utf8"), "exe");
});

test("a join passes only with the wanted outcome and the wanted extras", () => {
  assert.equal(judgeJoin("L", "c", { joined: true, added: EXTRAS, wantJoined: true, wantAdded: EXTRAS }).failed, 0);
  const refusedWrongly = judgeJoin("L", "c", { joined: false, added: [], wantJoined: true, wantAdded: [] });
  assert.equal(refusedWrongly.failed, 1);
  assert.match(refusedWrongly.line, /^FAIL L: c was refused with \[\], wanted a join/);
  assert.equal(judgeJoin("L", "c", { joined: true, added: ["lights.pk3"], wantJoined: true, wantAdded: [] }).failed, 1);
});
