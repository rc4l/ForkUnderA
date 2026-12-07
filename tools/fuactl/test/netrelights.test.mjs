// [Kaori-Chani] The relights scenario: its sectors and lights, the joiner's ping, and the judges
// of a client's light thinkers and the full updates a capture began.
import fs from "node:fs";
import test from "node:test";
import assert from "node:assert/strict";
import { SCRIPT, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { commandNames, ENUMS } from "../src/netcap.mjs";
import { snapLevel } from "../scenarios/netburrow.mjs";
import { SCRIPTS, CONFIGS, JOINER_PING, STROBE_TAG, GLOW_TAG, FLICKER_TAG, buildRelightsMap,
  buildRelightsPk3, countsOf, lightFaults, fullUpdates } from "../scenarios/netrelights.mjs";

const names = commandNames(fs.readFileSync(ENUMS, "utf8"));
const svc = (name) => Number(Object.keys(names.SVC).find((k) => names.SVC[k] === name));

test("an OPEN script lights three tagged sectors, every word a number", () => {
  assert.equal(SCRIPTS[0].type, SCRIPT.OPEN);
  const code = SCRIPTS[0].code;
  assert.ok(code.every((w) => Number.isInteger(w)), "a word is not a number");
  for (const special of [SPECIAL.Light_Strobe, SPECIAL.Light_Glow, SPECIAL.Light_Flicker])
    assert.ok(code.includes(special), `${special}`);
  assert.equal(code.at(-1), PCD.TERMINATE);
  const tags = buildRelightsMap().sectors.map((s) => s.id).filter(Boolean);
  assert.deepEqual(tags, [STROBE_TAG, GLOW_TAG, FLICKER_TAG]);
  assert.ok(buildRelightsPk3().length > 0);
});

test("the joiner's ping outlasts the client's 3-second wait for its full update", () => {
  assert.ok(JOINER_PING > 3000);
});

test("countsOf and lightFaults hold a client's counts to the server's", () => {
  const server = countsOf({ thinkers: [{ class: "Strobe", count: 1 },
    { class: "Glow2", count: 1 }] });
  assert.deepEqual(server, { Strobe: 1, Glow2: 1 });
  assert.deepEqual(lightFaults({ Strobe: 1, Glow2: 1 }, server), []);
  assert.deepEqual(lightFaults({ Strobe: 2, Glow2: 1 }, server),
    ["2 Strobe thinkers, not the server's 1"]);
  assert.deepEqual(lightFaults({ Strobe: 1, Glow2: 1, Flicker: 1 }, server),
    ["1 Flicker thinkers, not the server's 0"]);
  assert.deepEqual(lightFaults({}, server), ["0 Strobe thinkers, not the server's 1",
    "0 Glow2 thinkers, not the server's 1"]);
});

test("fullUpdates counts the BeginSnapshot commands a capture holds", () => {
  const begin = { id: svc("SVC_BEGINSNAPSHOT"), ext: -1 };
  const end = { id: svc("SVC_ENDSNAPSHOT"), ext: -1 };
  assert.equal(fullUpdates([begin, end, begin, end], names), 2);
  assert.equal(fullUpdates([end], names), 0);
});

test("the configs are legacy and the snapshot at levels 2 and 3", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap", "snap3"]);
  assert.deepEqual(CONFIGS.map(snapLevel), [0, 2, 3]);
});
