// [Kaori-Chani] The ThruBits and name-tag scenario: its posts, their DECORATE and script, and the
// judge's reading of world.actors' `thru` and `tag`.
import test from "node:test";
import assert from "node:assert/strict";
import { POSTS, DECORATE, SCRIPTS, STRINGS, CONFIGS, POST_Y, APROP_NameTag, APROP_FUA_ThruBits,
  buildThruTagMap, buildThruTagPk3, shownOf, judgePosts, legacyOnly }
  from "../scenarios/netthrutag.mjs";
import { PCD } from "../src/acs.mjs";

// [Kaori-Chani] One row a post shows for a phase, as world.actors lists it.
const rowFor = (p, phase) => {
  const want = p[phase];
  return { c: p.cls, ...(want.thru !== 0 ? { thru: want.thru } : {}),
    ...(want.shown !== p.cls ? { tag: want.shown } : {}) };
};
const rowsFor = (phase) => POSTS.map((p) => rowFor(p, phase));

test("each post has its actor, its lines, a thing with its tid, and its own x", () => {
  const things = buildThruTagMap().things;
  for (const p of POSTS) {
    assert.ok(DECORATE.includes(`actor ${p.cls} ${p.ed}\n`), p.name);
    for (const l of p.lines) assert.ok(DECORATE.includes(`  ${l}\n`), l);
    assert.ok(things.some((t) => t.type === p.ed && t.id === p.tid && t.x === p.x
      && t.y === POST_Y), p.name);
  }
  assert.equal(new Set(POSTS.map((p) => p.x)).size, POSTS.length);
  assert.ok(buildThruTagPk3().toString("latin1").includes("decorate.txt"));
});

test("the script sets each post's property by number, the tags by string index", () => {
  const code = SCRIPTS[0].code;
  assert.equal(code.filter((op) => op === PCD.SETACTORPROPERTY).length, POSTS.length);
  assert.equal(code[code.length - 1], PCD.TERMINATE);
  const group = POSTS.find((p) => p.name === "group");
  assert.deepEqual(group.set, [APROP_FUA_ThruBits, 6]);
  assert.deepEqual(POSTS.find((p) => p.name === "named").set, [APROP_NameTag, 0]);
  assert.deepEqual(POSTS.find((p) => p.name === "unnamed").set, [APROP_NameTag, 1]);
  assert.deepEqual(STRINGS, ["Renamed", ""]);
  for (const p of POSTS) assert.ok(code.includes(p.tid), p.name);
});

test("a row shows its tag, else its class's name, and its groups, else 0", () => {
  assert.deepEqual(shownOf({ c: "ZxNamedPost", tag: "Plain" }), { thru: 0, shown: "Plain" });
  assert.deepEqual(shownOf({ c: "ZxGroupPost", thru: 6 }), { thru: 6, shown: "ZxGroupPost" });
});

test("rows as the server holds them pass, before the script and after it", () => {
  assert.deepEqual(judgePosts(rowsFor("before"), "before"), []);
  assert.deepEqual(judgePosts(rowsFor("after"), "after"), []);
});

test("a mirror on the class's groups or tags fails each post the script moved", () => {
  const faults = judgePosts(rowsFor("before"), "after");
  assert.equal(faults.length, POSTS.length);
  assert.match(faults[0], /^group held groups 1 showing "ZxGroupPost" after the script, not 6/);
  assert.match(faults[1], /^named held groups 0 showing "Plain" after the script, not 0 showing/);
  assert.match(faults[1], /"Renamed"$/);
  assert.match(faults[2], /^unnamed held groups 0 showing "Classy"/);
});

test("a cleared tag shown as the class's name passes, and a missing post fails", () => {
  const cleared = (r) => (r.c === "ZxUnnamedPost" ? { ...r, tag: "ZxUnnamedPost" } : r);
  const rows = rowsFor("after").map(cleared);
  assert.deepEqual(judgePosts(rows, "after"), []);
  assert.deepEqual(judgePosts(rows.slice(1), "after"), ["no ZxGroupPost after the script"]);
  const twice = [...rows, { c: "ZxGroupPost" }];
  assert.equal(judgePosts(twice, "after").length, 1, "each row is judged");
  assert.deepEqual(judgePosts(undefined, "before").length, POSTS.length);
});

test("legacy's joiner skips the cleared tag alone; the configs are legacy then level 3", () => {
  const stale = rowsFor("before");
  const skip = (p) => p.legacyJoinerGap === true;
  const lanes = judgePosts(stale, "after", skip).map((f) => f.split(" ")[0]);
  assert.deepEqual(lanes, ["group", "named"]);
  assert.deepEqual(POSTS.filter(skip).map((p) => p.name), ["unnamed"]);
  assert.deepEqual(CONFIGS.map((c) => c.name), ["legacy", "snap3"]);
  assert.equal(legacyOnly(CONFIGS[0]), true);
  assert.equal(legacyOnly(CONFIGS[1]), false);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
  assert.equal(legacyOnly(undefined), true);
});
