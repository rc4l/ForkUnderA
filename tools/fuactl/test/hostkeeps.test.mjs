import test from "node:test";
import assert from "node:assert/strict";
import { CONFIGS, NAME, judgeBeside, judgeMoved, openedCopy, startedWith } from "../scenarios/hostkeeps.mjs";

test("hostkeeps passes a game that is copy 1 and whose closed file is free, and names each miss", () => {
  assert.match(judgeBeside("x", { copy: 0, hosted: true }, true), /a file it closed is free/);
  assert.match(judgeBeside("x", { copy: 0, hosted: true }, false), /no other system keeps a held file/);
  assert.equal(judgeBeside("x", { copy: 1, hosted: true, held: "EBUSY" }), "FAIL x: a game started beside a server plays as copy 2 on this machine, not 1; its server keeps a file the game has closed (EBUSY)");
  assert.equal(judgeBeside("x", { copy: 0, hosted: false, held: "EBUSY" }), "FAIL x: the game never joined the server it started");
  assert.deepEqual(CONFIGS.map((c) => c.name), ["beside", "moved"]);
});

test("hostkeeps reads the last start's files from the log and wants the copy that was kept", () => {
  const log = "hosting: -iwad a.wad\nhosting:   -file C:/one/z.wad\nhosting:   +map MAP01\nhosting: -iwad a.wad\r\nhosting:   -file C:/kept/z.wad\r\nhosting:   +map MAP01\r\n";
  assert.deepEqual(startedWith(log), ["C:/kept/z.wad"]);
  assert.deepEqual(startedWith("nothing was started"), []);
  assert.match(judgeMoved("x", { hosted: true, files: startedWith(log), kept: "C:/kept", joined: true }), /^PASS x: /);
  assert.match(judgeMoved("x", { hosted: true, files: startedWith(log), kept: "C:/kept" }), /^FAIL x: .*never got onto it$/);
  assert.deepEqual(openedCopy(` adding C:/one/${NAME}, 3 lumps\n adding C:/kept/${NAME}, 3 lumps\r\n adding C:/lights.pk3-, 8 lumps\n`), [`C:/kept/${NAME}`]);
  assert.deepEqual(openedCopy("nothing was opened"), []);
  assert.equal(judgeMoved("x", { hosted: true, files: ["C:/one/z.wad"], kept: "C:/kept" }), "FAIL x: Continue started the server with C:/one/z.wad, not the copy in C:/kept");
  assert.match(judgeMoved("x", { hosted: true, files: [], kept: "C:/kept" }), /with no file, not the copy/);
  assert.match(judgeMoved("x", { hosted: false }), /^FAIL x: the game never joined the server it started/);
});
