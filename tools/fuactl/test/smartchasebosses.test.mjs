import { test } from "node:test";
import assert from "node:assert/strict";
import { BOSSES, buildBossesWad, countersOf, LANES, MAPS, OPEN_AFTER, PEN_LINES, PENS, PER_KIND, SPECS } from "../scenarios/smartchasebosses.mjs";
import { buildLanesMap, COUNT_AFTER_TICS, cvarOf, tagOf } from "../scenarios/smartchase.mjs";
import { judgeCounter } from "../src/template.mjs";
import { parseUdmf } from "../src/udmf.mjs";

const bossesOf = (map) => parseUdmf(buildLanesMap(SPECS[map]).textmap()).thing.filter((t) => t.id);

test("no boss starts inside another or a line", () => {
  for (const map of MAPS) {
    const u = parseUdmf(buildLanesMap(SPECS[map]).textmap()), bosses = bossesOf(map), r = (t) => BOSSES[t.type - 20000].radius;
    assert.equal(bosses.length, SPECS[map].lanes.reduce((n, l) => n + PER_KIND * l.kinds.length, 0));
    bosses.forEach((t, i) => {
      for (const o of bosses.slice(0, i)) assert.ok(Math.max(Math.abs(t.x - o.x), Math.abs(t.y - o.y)) >= r(t) + r(o), `${t.id} ${o.id}`);
      for (const l of u.linedef) {
        const [a, b] = [u.vertex[l.v1], u.vertex[l.v2]];
        const apart = Math.max(Math.min(a.x, b.x) - t.x, t.x - Math.max(a.x, b.x), Math.min(a.y, b.y) - t.y, t.y - Math.max(a.y, b.y));
        assert.ok(apart >= r(t), `${map} ${t.id} is ${apart} from a line`);
      }
    });
  }
});

test("only pens block monsters alone, and only those that open have the id the script clears", () => {
  const lines = (map) => parseUdmf(buildLanesMap(SPECS[map]).textmap()).linedef.filter((l) => l.blockmonsters);
  assert.equal(lines("MAP01").length, 0);
  assert.equal(lines("MAP02").length, 4 * PENS.length);
  assert.equal(lines("MAP02").filter((l) => l.id === PEN_LINES).length, 4 * PENS.filter((p) => !p.stay).length);
  assert.ok(OPEN_AFTER < COUNT_AFTER_TICS);
});

test("a shut pen must hold all of its bosses and every other lane lets them all go", () => {
  const text = buildBossesWad().toString("latin1");
  for (const lane of [...LANES, ...PENS]) assert.match(text, new RegExp(`server int ${cvarOf(lane)} = -1;`));
  assert.equal(new Set(MAPS.flatMap((m) => SPECS[m].lanes.map((_, k) => `${m}${tagOf(k)}`))).size, LANES.length + PENS.length);
  const [shut, opens] = countersOf("MAP02");
  assert.equal(judgeCounter("MAP02", `"zx_lane_penshut" is "${PER_KIND}"`, shut).failed, 0);
  assert.equal(judgeCounter("MAP02", `"zx_lane_penshut" is "0"`, shut).failed, 1);
  assert.equal(judgeCounter("MAP02", `"zx_lane_penopens" is "1"`, opens).failed, 1);
  assert.equal(judgeCounter("MAP02", `"zx_lane_penopens" is "0"`, opens).failed, 0);
});
