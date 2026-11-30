import { test } from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad, parseUdmf } from "../src/udmf.mjs";
import { buildHubReturnPk3, judgeHubReturn, crowdLines, crowdSteps, CROWD, SECTORS_B } from "../scenarios/hubreturn.mjs";

const files = () => Object.fromEntries(readPk3(buildHubReturnPk3()).map((f) => [f.name, f.data.toString("latin1")]));
const textmap = (name) => {
  const pk = readPk3(buildHubReturnPk3()).find((f) => f.name === `maps/${name}.wad`);
  return parseUdmf(readWad(pk.data).find((l) => l.name === "TEXTMAP").data.toString("latin1"));
};

// [Doruk-Aksoy] Both maps in one hub, a shader each, neither reading the clock, so a return can be judged against the first picture.
test("the hub's two maps each have a GLDEFS shader of their own and share a hub cluster", () => {
  const f = files();
  assert.match(f["mapinfo.txt"], /cluster 1 \{ hub \}/);
  assert.match(f["mapinfo.txt"], /map MAP01 "Hub A" \{ cluster = 1 \}/);
  assert.match(f["mapinfo.txt"], /map MAP02 "Hub B" \{ cluster = 1 \}/);
  assert.match(f["gldefs.txt"], /Texture "STARTAN2"[\s\S]*red\.fp[\s\S]*Texture "BRICK1"[\s\S]*green\.fp/);
  for (const s of ["shaders/red.fp", "shaders/green.fp"]) assert.doesNotMatch(f[s], /timer/);
});

// [Doruk-Aksoy] The second map has more sectors than the first, and the first starts with nothing but its player, its crowd summoned later.
test("the second map's sectors outnumber the first's, and the first starts empty", () => {
  const a = textmap("MAP01"), b = textmap("MAP02");
  assert.ok(b.sector.length > SECTORS_B && b.sector.length > 4 * a.sector.length);
  assert.deepEqual(a.thing.map((t) => Number(t.type)), [1]);
});

test("the crowd is summoned in lines of a hundred at most", () => {
  const lines = crowdLines();
  assert.equal(lines.length, CROWD / 100);
  assert.equal(lines.join(";").split(";").length, CROWD);
  assert.deepEqual(crowdLines(250, 100).map((l) => l.split(";").length), [100, 100, 50]);
  assert.match(lines[0], /^summon HealthBonus;summon HealthBonus/);
});

test("the verdict passes only same pictures, no pipelines after the first round, a growth that made none, and no stale binding", () => {
  const good = { returns: [{ worst: 1 }, { worst: 2 }], made: { first: 40, returns: 0, growth: 0 }, replaced: 2, stale: 0 };
  const r = judgeHubReturn(good);
  assert.equal(r.failed, 0);
  assert.equal(r.lines.length, 6);
  assert.equal(judgeHubReturn({ ...good, returns: [{ worst: 1 }, { worst: 40 }] }).failed, 1);
  assert.match(judgeHubReturn({ ...good, made: { first: 40, returns: 22, growth: 0 } }).lines.join("\n"), /FAIL 22 pipelines made going back and forth/);
  assert.match(judgeHubReturn({ ...good, replaced: 0 }).lines.join("\n"), /FAIL the summoned crowd replaced 0/);
  assert.match(judgeHubReturn({ ...good, made: { first: 40, returns: 0, growth: 22 } }).lines.join("\n"), /FAIL 22 pipelines made by that growth/);
  assert.match(judgeHubReturn({ ...good, stale: 3 }).lines.join("\n"), /FAIL 3 bindings committed holding a stale level buffer/);
});

// [Doruk-Aksoy] The crowd's lines are summoned from spots apart from each other, all inside the far room.
test("each crowd line is summoned from a spot of its own inside the far room", () => {
  const steps = crowdSteps();
  assert.equal(steps.length, CROWD / 100);
  assert.equal(new Set(steps.map((s) => `${s.at.x},${s.at.y}`)).size, steps.length);
  for (const s of steps) assert.ok(s.at.x > 2560 && s.at.x < 3584 && s.at.y > 0 && s.at.y < 2048, JSON.stringify(s.at));
  assert.deepEqual(steps.map((s) => s.line), crowdLines());
});
