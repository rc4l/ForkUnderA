// [Doruk-Aksoy] iwadsearch's files and its judge, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { NAMED, SAVED, DECOYS, LAUNCHES, seenList, decoy, gameinfo, openedDecoys, loads, judgeLaunch, launchOptions } from "../scenarios/iwadsearch.mjs";
import { readWad, readPk3 } from "../src/udmf.mjs";
import { engineArgs } from "../src/launch.mjs";

const [named, , mod, saved, choose] = LAUNCHES;
const opened = (...files) => files.map((f) => `C:\\T\\wads/${f}: Script error, "IWADINFO" line 1:\nUnknown keyword 'Decoy'\n\nIgnoring its IWADINFO.`).join("\n");
const added = (file) => ` adding C:/T/wads/${file}, 3000 lumps\n`;

test("a decoy holds only an IWADINFO, and the mod names its IWAD", () => {
  assert.deepEqual(readWad(decoy()).map((l) => l.name), ["IWADINFO"]);
  assert.ok(readPk3(gameinfo(NAMED)).some((f) => f.name === "GAMEINFO.txt" && String(f.data).includes(NAMED)));
});

test("the seen list covers every name the engine searches for", () => {
  const seen = seenList(fs.readFileSync(new URL("../../../src/zandronum/wadsrc/static/iwadinfo.txt", import.meta.url), "latin1")).split(";");
  for (const name of ["doom2", "freedoom2", "square1", ...DECOYS.map((d) => d.slice(0, -4))]) assert.ok(seen.includes(name), name);
  assert.ok(!seen.includes(NAMED.slice(0, -4)));
});

test("only this folder's decoys and loads count", () => {
  assert.deepEqual(openedDecoys(opened("doom.wad", "tnt.wad"), "C:/T/wads"), ["doom.wad", "tnt.wad"]);
  assert.deepEqual(openedDecoys(opened("doom.wad"), "C:/U/wads"), []);
  assert.equal(loads(added(NAMED) + added(NAMED), "C:\\T\\wads", NAMED), 2);
  assert.equal(loads(added(NAMED), "C:/T/wads", SAVED), 0);
});

test("a launch that knows its IWAD passes only when it opened nothing else, one that does not only when it opened all", () => {
  assert.equal(judgeLaunch(named, added(NAMED), "C:/T/wads"), null);
  assert.match(judgeLaunch(named, opened("tnt.wad") + "\n" + added(NAMED), "C:/T/wads"), /also opened tnt\.wad/);
  assert.match(judgeLaunch(named, "", "C:/T/wads"), /0 times, want 1/);
  assert.match(judgeLaunch(saved, added(SAVED), "C:/T/wads"), /1 times, want 2/);
  assert.equal(judgeLaunch(choose, opened(...DECOYS) + "\n" + added(SAVED), "C:/T/wads"), null);
  assert.match(judgeLaunch(choose, added(SAVED), "C:/T/wads"), /opened only none/);
});

test("only a launch that names an IWAD passes -iwad, and none may ask", () => {
  const args = (l) => engineArgs(launchOptions(l, "C:/T/wads", "C:/T/mod.pk3", "doom2"), "x.ini");
  assert.deepEqual(args(named).slice(0, 2), ["-iwad", NAMED]);
  assert.deepEqual(args(choose).slice(0, 2), ["-iwad", "C:/T/wads"]);
  assert.ok(!args(mod).includes("-iwad") && args(mod).includes("C:/T/mod.pk3"));
  assert.ok(!args(saved).includes("-iwad"));
  assert.equal(launchOptions(saved, "f", "m", "s").startCvars.defaultiwad, "freedoom2");
  assert.ok(LAUNCHES.every((l) => launchOptions(l, "f", "m", "s").startCvars.queryiwad === "false"));
});
