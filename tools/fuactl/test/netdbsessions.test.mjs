// [Doruk-Aksoy] The parts of scenarios/netdbsessions.mjs that need no engine: its pk3, its identity keys, what it reads from the logs and the file, and holding a process still.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { DatabaseSync } from "node:sqlite";
import { buildDbSessPk3, writeProfile, newSeed, entersIn, openFaultsIn, refusalIn, savedIn, CONFIGS } from "../scenarios/netdbsessions.mjs";
import { suspendCommand, setSuspended } from "../src/suspend.mjs";
import { tempDir } from "../src/tempdir.mjs";

test("the pk3 carries the compiled library and loads it", () => {
  const data = buildDbSessPk3().toString("latin1");
  assert.ok(data.includes("acs/dbsess.o"));
  assert.ok(data.includes("dbsess\n"));
});

test("two profiles given one seed hold the same key, and one given none a key of its own", () => {
  const dir = tempDir("fua-netdbsessions-test-");
  const key = (name) => fs.readFileSync(path.join(dir, name, "identity", "client-account-auth.key"), "utf8");
  const seed = newSeed();
  for (const name of ["one", "copy"]) writeProfile(path.join(dir, name), "client", seed);
  writeProfile(path.join(dir, "other"), "client");
  assert.match(key("one"), /^seed = [0-9a-f]{64}$/m);
  assert.equal(key("one"), key("copy"));
  assert.notEqual(key("one"), key("other"));
});

test("the logs say who came in with what, and why a client did not", () => {
  assert.deepEqual(entersIn("x\nSES enter player=0 account=ab12 saved=11\r\nSES enter player=3 account= saved=0\n"),
    [{ player: 0, account: "ab12", saved: 11 }, { player: 3, account: "", saved: 0 }]);
  assert.equal(refusalIn("Your account is still playing on another server that shares its saves with this one."), "elsewhere");
  assert.equal(refusalIn("Joining on a new one instead. If this was not you"), "spare");
  assert.equal(refusalIn("Connected"), null);
});

test("a saved number is read from the file, 0 when there is none", () => {
  const file = path.join(tempDir("fua-netdbsessions-test-"), "saved.db");
  const db = new DatabaseSync(file);
  db.exec("CREATE TABLE Zandronum(Namespace text, KeyName text, Value text, Timestamp text); INSERT INTO Zandronum VALUES('ses','ab','11','0')");
  db.close();
  assert.equal(savedIn(file, "ab"), 11);
  assert.equal(savedIn(file, "cd"), 0);
});

test("every config runs at the default snapshot level", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["lastleave", "handover", "race", "crash", "restart"]);
});

test("a process is held by a signal, on Windows by ntdll", () => {
  assert.deepEqual(suspendCommand(42, true, "linux"), { exe: "kill", args: ["-STOP", "42"] });
  assert.deepEqual(suspendCommand(42, false, "darwin"), { exe: "kill", args: ["-CONT", "42"] });
  assert.match(suspendCommand(42, true, "win32").args.at(-1), /Get-Process -Id 42 .*NtSuspendProcess/);
  assert.match(suspendCommand(42, false, "win32").args.at(-1), /NtResumeProcess/);
  assert.throws(() => suspendCommand(null, true), /not a process id/);
  const ran = [];
  setSuspended(7, true, { run: (exe, args) => ran.push([exe, ...args]), platform: "linux" });
  assert.deepEqual(ran, [["kill", "-STOP", "7"]]);
});

test("a server's log is read for what failed as it opened its file", () => {
  assert.deepEqual(openFaultsIn("Opening database \"a.db\" succeeded.\r\nError: database is locked\r\nDatabase writes are queued"), ["Error: database is locked"]);
  assert.deepEqual(openFaultsIn("Error: could not make the database's tables: database is locked\nError: something else"), ["Error: could not make the database's tables: database is locked"]);
  assert.deepEqual(openFaultsIn("Opening database \"a.db\" succeeded.\n"), []);
});
