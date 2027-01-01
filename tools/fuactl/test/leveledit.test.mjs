import { test } from "node:test";
import assert from "node:assert/strict";
import { WANT, judge, judgeLaunch, buildPk3 } from "../scenarios/leveledit.mjs";
import { buildNetPk3, judgeLogs, judgeNetplay } from "../scenarios/netleveledit.mjs";
import { buildMap, buildPk3 as buildPicturePk3 } from "../scenarios/leveleditpictures.mjs";
import * as made from "../scenarios/leveledit3dfloor.mjs";
import { SIDES, BOXES, VANTAGES } from "../scenarios/leveleditwhole.mjs";
import * as portal from "../scenarios/leveleditportal.mjs";

const said = (n) => WANT[n].map(([what, value]) => `GEO ${what} ${value}`).join("\n");

test("each script's values are judged one by one", () => {
  for (const n of Object.keys(WANT)) assert.deepEqual(judge(n, said(n)), []);
  assert.match(judge(921, said(921).replace("sectors 3", "sectors 2")).join(), /921 sectors is sectors 2, not 3/);
  assert.match(judge(922, undefined).join(), /said 0 values/);
});

test("a launch saves and loads between the scripts", async () => {
  const ran = [];
  const fakes = { exec: async (c, text) => { ran.push(text); return said(Number(text.split(" ")[1])  || 921); }, waitTics: async () => {}, waitInLevel: async () => {} };
  const good = await judgeLaunch({}, {}, "MAP01 vk", {}, fakes);
  assert.equal(good.failed, 0);
  assert.match(good.line, /^PASS/);
  assert.deepEqual(ran.map((t) => t.split(" ")[0]), ["puke", "save", "load", "puke", "puke", "puke", "save", "load", "puke"]);
  const bad = await judgeLaunch({}, {}, "MAP01 vk", {}, { ...fakes, exec: async () => "" });
  assert.equal(bad.failed, 1);
});

test("a netgame's machines are judged on refusing", () => {
  assert.deepEqual(judgeLogs({ net: said(923) }), []);
  assert.match(judgeLogs({ net: said(923).replace("split -1", "split 9") }).join(), /923 split is split 9, not -1/);
  assert.ok(buildNetPk3().includes("acs/edit.o"));
});

test("a netgame's machines are judged on making no spare room", async () => {
  const set = { server: { role: "server", c: "0" }, clients: [{ role: "player", c: "0" }, { role: "latejoin", c: "0" }] };
  const refused = async () => ({ line: "PASS", failed: 0 });
  const exec = async (c) => `LEVELEDIT ROOM ${c}`;
  assert.equal((await judgeNetplay(set, "MAP01", { refused, exec })).failed, 0);
  set.clients[0].c = "1";
  set.clients[1].c = "";
  assert.match((await judgeNetplay(set, "MAP01", { refused, exec })).line, /FAIL MAP01: the player's client made spare room; the late joiner didn't say/);
  assert.equal((await judgeNetplay(set, "MAP01", { refused: async () => ({ line: "FAIL first", failed: 1 }), exec })).line, "FAIL first");
});

test("the maps load the scripts, and the built one has the split wall and the added sectors", () => {
  assert.ok(buildPk3().includes("acs/edit.o"));
  assert.ok(buildPicturePk3(true).includes("acs/edit.o"));
  assert.equal(buildMap(true).lines.length - buildMap(false).lines.length, 23);
  assert.equal(buildMap(true).sectors.length - buildMap(false).sectors.length, 4);
});

test("the 3D floor made of nothing is judged by its own values", async () => {
  const saidThere = (n) => made.WANT[n].map(([what, value]) => `GEO ${what} ${value}`).join("\n");
  const launch = (exec) => made.judgeLaunch({}, {}, "MAP01 vk", {}, { exec, waitTics: async () => {}, waitInLevel: async () => {} });
  const good = await launch(async (c, text) => saidThere(Number(text.split(" ")[1]) || 941));
  assert.equal(good.failed, 0, good.line);
  const bad = await launch(async (c, text) => saidThere(Number(text.split(" ")[1]) || 941).replace("riderz 120", "riderz 0"));
  assert.match(bad.line, /941 riderz is riderz 0, not 120/);
  assert.ok(made.buildPk3().includes("acs/edit.o"));
});

test("the whole map's picture is compared against the patched one, and both against the plain map", () => {
  const names = SIDES.map((s) => s.name);
  for (const { pair = [] } of Object.values(BOXES.MAP01)) for (const side of pair) assert.ok(names.includes(side));
  assert.equal(SIDES.find((s) => s.name === "plain").commands, undefined);
  assert.equal(new Set(VANTAGES.map((v) => v.name)).size, VANTAGES.length);
});

test("the portal map is built with its walls moved and the added sectors there, and judged against the edited one", () => {
  assert.equal(portal.buildMap(true).sectors.length - portal.buildMap(false).sectors.length, 2);
  assert.equal(portal.buildMap(true).lines.length - portal.buildMap(false).lines.length, 12);
  assert.ok(portal.buildPk3(true).includes("acs/edit.o"));
  assert.deepEqual(portal.SIDES.map((s) => Boolean(s.commands)), [false, true, false]);
  assert.ok(portal.BOXES.MAP01.changed.floor > portal.BOXES.MAP01.frame.ceiling);
});
