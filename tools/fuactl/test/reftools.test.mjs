import { test } from "node:test";
import assert from "node:assert/strict";
import { judgeRefTools, buildRefToolsPk3, SCRIPTS, STEPS, REPORT, FN, FQ } from "../scenarios/reftools.mjs";

const line = (tag, change = {}) => `${tag} ${STEPS[tag].map(([, , want], i) => change[i] ?? want).join(" ")}`;
const good = { p1: line("p1"), p2: line("p2"), all: REPORT.all.join("\n"), one: REPORT.one.join("\r\n") };

test("the run passes with every answer and names each wrong one", () => {
  assert.deepEqual(judgeRefTools(good), []);
  assert.match(judgeRefTools({ ...good, p1: line("p1", { 0: 0 }) }).join(), /p1\[0\] \(a monster's monster master is set\) is 0, not 1/);
  assert.match(judgeRefTools({ ...good, p2: line("p2", { 5: 3 }) }).join(), /FQ_DATA of 0 finds only the key set to 0\) is 3/);
  assert.match(judgeRefTools({ ...good, p2: "" }).join(), /script p2 logged nothing/);
});

test("a report with a line missing, changed or too many is named", () => {
  assert.match(judgeRefTools({ ...good, all: REPORT.all.slice(0, -1).join("\n") }).join(), /no line "TID 7 is shared.*listed 2 ranges and shared TIDs, not 3/);
  assert.match(judgeRefTools({ ...good, one: [...REPORT.one, "  7: 1 actor on 1 TID, 1 from the map: Clip 1"].join("\n") }).join(), /\(one\) listed 2 ranges/);
  assert.match(judgeRefTools({ ...good, all: "Unknown command \"fua_tids\"" }).join(), /Unknown command/);
});

test("the scripts call the new function and filters and the pk3 holds its map", () => {
  assert.equal(FN.SetPointer, 24160);
  assert.deepEqual([FQ.DATA, FQ.HASDATA], [19, 20]);
  assert.ok(SCRIPTS[1].includes(FN.SetPointer) && SCRIPTS[2].includes(FQ.DATA) && SCRIPTS[2].includes(FQ.HASDATA));
  assert.ok(buildRefToolsPk3().toString("latin1").includes("maps/MAP01.wad"));
});
