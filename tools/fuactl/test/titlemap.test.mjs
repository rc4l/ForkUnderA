import { test } from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { buildTitleMapWad, titleSteps, BOXES } from "../scenarios/titlemap.mjs";

test("the wad holds one map named TITLEMAP with a player start", () => {
  const lumps = readWad(buildTitleMapWad());
  assert.equal(lumps[0].name, "TITLEMAP");
  const textmap = lumps.find((l) => l.name === "TEXTMAP").data.toString("latin1");
  assert.match(textmap, /type = 1;/);
});

test("the title step goes to another IWAD and back with no map, and the box compares it with the level", () => {
  const [level, title] = titleSteps("C:\\t\\fua-titlemap.wad", "C:\\i\\freedoom2.wad");
  assert.equal(level.name, "level");
  const reloads = title.commands.filter((c) => typeof c === "string" && c.startsWith("wad_reload"));
  assert.equal(reloads.length, 2);
  assert.match(reloads[1], /^wad_reload C:\/i\/freedoom2\.wad C:\/t\/fua-titlemap\.wad$/);
  assert.ok(!reloads.some((r) => r.includes("map=")));
  assert.deepEqual(BOXES.TITLEMAP.room.pair, ["level", "title"]);
});
