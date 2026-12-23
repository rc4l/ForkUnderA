import { test } from "node:test";
import assert from "node:assert/strict";
import { readWad } from "../src/udmf.mjs";
import { buildLightTableWad, compareEachSetting, ROOMS, SETTINGS, VANTAGES, BOXES } from "../scenarios/lighttable.mjs";
import { apiOptions, judgedAgainstUzdoom, picturesAsTemplate, compareTemplate } from "../src/template.mjs";
import { judgeLightTableSends, meanOf, SENT_CEILING } from "../scenarios/lighttablesends.mjs";

test("MAP01 holds every light table room and MAP02 all but the 3D floor's, each with the script that changes them", () => {
  const lumps = readWad(buildLightTableWad()).map((l) => ({ name: l.name, text: l.data.toString("latin1") }));
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP", "MAP02", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  const sectors = (t) => (t.match(/^sector/gm) || []).length;
  // [rc4l] Each room is a sector with its dark corner block, and the 3D floor adds its control sector.
  assert.equal(sectors(lumps[1].text), ROOMS.length * 2 + 1);
  assert.equal(sectors(lumps[5].text), (ROOMS.length - 1) * 2);
  assert.equal(VANTAGES.length, ROOMS.length);
});

// [Doruk-Aksoy] Both UZDoom and ours take each setting, and ours is pictured at UZDoom's tic, since the rooms change every tic.
test("compareEachSetting runs the comparison under every setting on both sides, pinned, and names its lines by it", async () => {
  const asked = [];
  const r = await compareEachSetting({ name: "lt" }, async (o) => {
    asked.push(o);
    return { lines: ["PASS view"], failed: o.sides[0].commands.length ? 1 : 0, refused: o.name === "lt_linearfog" };
  });
  assert.deepEqual(asked.map((a) => a.name), ["lt_lightmode8", "lt_lightmode3", "lt_lightmode0", "lt_linearfog"]);
  assert.deepEqual(asked.map((a) => a.sides), SETTINGS.map((s) => [{ name: "uz", uzdoom: true, commands: s.commands }, { name: "vk", commands: s.commands }]));
  assert.ok(asked.every((a) => a.pinTics));
  assert.deepEqual(r.lines, SETTINGS.map((s) => `${s.name}: PASS view`));
  assert.equal(r.failed, 3);
  assert.equal(r.refused, true);
});

// [Doruk-Aksoy] It rebuilt UZDoom's sides itself, so its OpenGL pass drew ours on Vulkan and --no-uzdoom still launched UZDoom.
test("compareEachSetting keeps the sides and pinning a pass gave it, each side taking the setting", async () => {
  const asked = [];
  await compareEachSetting({ name: "lt", pinTics: false, sides: [{ name: "vk", commands: ["stat fps"] }, { name: "ogl_vk", api: "opengl" }] }, async (o) => { asked.push(o); return { lines: [], failed: 0 }; });
  assert.deepEqual(asked[1].sides, [{ name: "vk", commands: ["stat fps", "r_lightmode 3"] }, { name: "ogl_vk", api: "opengl", commands: ["r_lightmode 3"] }]);
  assert.ok(asked.every((a) => a.pinTics === false));
});

test("a pass treats compareEachSetting as compareTemplate: UZDoom stays the reference with UZDoom, and Vulkan is without it", () => {
  const opts = { name: "lighttable", maps: ["MAP01"], vantages: VANTAGES, boxes: BOXES };
  assert.ok(picturesAsTemplate(compareEachSetting) && picturesAsTemplate(compareTemplate) && !picturesAsTemplate(async () => ({})));
  assert.ok(judgedAgainstUzdoom(opts, compareEachSetting));
  assert.deepEqual(apiOptions("opengl")(opts, compareEachSetting).sides, [{ name: "uz", uzdoom: true }, { name: "vk", api: "opengl" }]);
  const alone = apiOptions("opengl", { uzdoom: false })({ ...opts, pinTics: true }, compareEachSetting);
  assert.equal(alone.pinTics, true, "kept, so compareTemplate pictures both of ours at the same computed tics");
  assert.ok(alone.sides.length === 2 && alone.sides.every((s) => !s.uzdoom));
  assert.deepEqual(alone.sides.map((s) => s.api), [undefined, "opengl"]);
});

test("light changes the table carries pass, and no tic, no change or records sent again fail", () => {
  assert.equal(judgeLightTableSends("x", { shading: 8, sent: 0, tics: 280 }).failed, 0);
  assert.match(judgeLightTableSends("x", { shading: 8, sent: 0, tics: 0 }).line, /no tic ran/);
  assert.match(judgeLightTableSends("x", { shading: 0, sent: 0, tics: 280 }).line, /did not change/);
  assert.match(judgeLightTableSends("x", { shading: 8, sent: 30, tics: 280 }).line, /30\.00 surface records sent a frame/);
  assert.equal(judgeLightTableSends("x", { shading: 8, sent: 0.1, tics: 280 }).failed, 1, "the fewest the spare words' garbage sent");
  assert.equal(judgeLightTableSends("x", { shading: 8, sent: SENT_CEILING, tics: 280 }).failed, 0);
});

test("meanOf reads a counter's mean and 0 for one never counted", () => {
  assert.equal(meanOf([{ name: "gpu/repaint_sent", mean: "0.25" }], "gpu/repaint_sent"), 0.25);
  assert.equal(meanOf([], "gpu/repaint_sent"), 0);
});
