import { test } from "node:test";
import assert from "node:assert/strict";
import { WANT, WANT_ALONE, WANT_SCRIPTED, judge, buildMap, buildPk3, readGrid, compareGrids, uzdoomGrid } from "../scenarios/levelgeometry.mjs";
import { buildNetPk3, judgeLogs, judgeNetplay, STEPS } from "../scenarios/netlevelgeometry.mjs";
import { tempDir } from "../src/tempdir.mjs";

const said = (want) => want.map(([what, value]) => `GEO ${what} ${value}`).join("\n");
const good = (wanted = WANT) => Object.fromEntries(Object.entries(wanted).map(([n, want]) => [n, said(want)]));

test("the run passes with every value and names each wrong or missing one", () => {
  assert.deepEqual(judge(good()), []);
  assert.match(judge({ ...good(), 901: said(WANT[901]).replace("pillar -1", "pillar 0") }).join(), /901 pillar is pillar 0, not -1/);
  assert.match(judge({ ...good(), 904: undefined }).join(), /script 904 said 0 values/);
  assert.deepEqual(judge(good(WANT_ALONE), WANT_ALONE), []);
  assert.match(judge(good(), WANT_ALONE).join(), /script 906 said 0 values/);
  assert.ok(!STEPS.some((s) => s.script === 906) && STEPS.some((s) => s.script === 905));
});

test("the map has a pillar of void, a polyobject and a pk3 that loads the scripts", () => {
  const m = buildMap();
  assert.equal(m.lines.filter((l) => l.id === 25 || l.id === 26).length, 4);
  assert.ok(m.things.some((t) => t.type === 9301));
  assert.ok(buildPk3().includes("acs/geometry.o"));
  assert.ok(buildNetPk3().includes("acs/geometry.o"));
});

const grid = (change = (row) => row) => [...Array(62)].map((_, i) => `GRID ${i - 1} ${change("01".repeat(31), i - 1)}`).join("\n") + "\nGRIDEND 0 -64 10 12\n";

test("two grids agree point by point, or say where they part", () => {
  const ours = readGrid(grid());
  assert.equal(ours.rows.size, 62);
  assert.equal(ours.bounds, "0 -64 10 12");
  assert.deepEqual(compareGrids(ours, readGrid(grid())), []);
  assert.deepEqual(compareGrids(ours, readGrid(grid((row, n) => (n === 3 ? `1${row.slice(1)}` : row)))), ["-1,3 0 1"]);
  assert.match(compareGrids(ours, readGrid("")).join(), /not 62/);
  assert.match(compareGrids(ours, readGrid(grid().replace("GRIDEND 0", "GRIDEND 1"))).join(), /bounds/);
  assert.equal(uzdoomGrid("MAP01", { dir: tempDir("levelgeometry-test-"), run: () => grid() }).rows.size, 62);
});

test("a netgame is judged machine by machine", async () => {
  const server = { role: "server", c: {} }, client = { role: "player", c: {} };
  assert.deepEqual(judgeLogs(new Map([[server, good(WANT_SCRIPTED)], [client, good(WANT_SCRIPTED)]])), []);
  assert.match(judgeLogs(new Map([[server, good(WANT_SCRIPTED)], [client, {}]])).join(), /the player's client: script 901/);
  const joined = [];
  const deps = { waitTics: async () => {}, join: async (set, m) => joined.push(m.role), run: async (set, steps) => { assert.equal(steps, STEPS); return new Map([[server, good(WANT_SCRIPTED)]]); } };
  assert.match((await judgeNetplay({ server }, "lan", {}, deps)).line, /^PASS lan/);
  assert.deepEqual(joined, ["latejoin"]);
});
