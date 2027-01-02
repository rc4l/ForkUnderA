// [rc4l] gamefiles' files and its judge, without an engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { GAMES, MODS, iwadinfo, judgeLists } from "../scenarios/gamefiles.mjs";
import { wad, readWad, readPk3 } from "../src/udmf.mjs";

const base = wad([{ name: "MAP01", data: "" }, { name: "PLAYPAL", data: "x" }]);
const own = Object.keys(GAMES), other = Object.keys(MODS);

test("each game is of its own kind, and only those with a game's extension say what they are", () => {
  assert.deepEqual(own.map((n) => n.split(".").pop()), ["ipk3", "ipk7", "iwad", "wad"]);
  assert.match(String(readPk3(GAMES[own[0]](base)).find((f) => f.name === "iwadinfo.txt").data), /Name = "Zx One"/);
  assert.equal(GAMES[own[1]](base).toString("latin1", 0, 2), "7z");
  const three = GAMES[own[2]](base);
  assert.equal(three.toString("latin1", 0, 4), "IWAD");
  assert.deepEqual(readWad(three).map((l) => l.name), ["IWADINFO", "MAP01", "PLAYPAL"]);
  assert.match(iwadinfo("A B"), /Autoname = "fua\.test\.ab"/);
});

test("no mod here is a game: one isn't marked, one doesn't say so, one has no palette", () => {
  assert.equal(MODS[other[0]]().toString("latin1", 0, 4), "PWAD");
  assert.ok(!readPk3(MODS[other[1]]()).some((f) => /iwadinfo/i.test(f.name)));
  const marked = MODS[other[2]]();
  assert.equal(marked.toString("latin1", 0, 4), "IWAD");
  assert.ok(!readWad(marked).some((l) => l.name === "PLAYPAL"));
});

test("the lists pass only with every game in the one and every mod in the other", () => {
  assert.equal(judgeLists({ found: own }), null);
  assert.equal(judgeLists({ found: own, games: own, mods: other }), null);
  assert.equal(judgeLists({ found: own.slice(1) }), `the startup list misses ${own[0]}`);
  assert.equal(judgeLists({ found: own, games: [...own, other[0]], mods: [...other.slice(1), own[3]] }),
    `the game list has ${other[0]}; the mod list misses ${other[0]}; the mod list has ${own[3]}`);
});
