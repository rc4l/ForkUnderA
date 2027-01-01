import { test } from "node:test";
import assert from "node:assert/strict";
import { id24EdNums, id24SpriteFrames, missingClasses, leftoverStock, mapThings, reskinDehacked, judgeLog, buildId24Map, buildId24Pk3, judgeReskinReport, LOR_BAR, RESKIN_AMMO, PEN, GIVES, LIBRARY, RESKINS } from "../scenarios/id24actors.mjs";

test("the stock DoomEdNums list gives every ID24 editor number, negative as UZDoom numbers them", () => {
  const things = id24EdNums();
  assert.ok(things.length >= 50, String(things.length));
  assert.deepEqual(things.find((t) => t.cls === "ID24Ghoul"), { ednum: -28672, cls: "ID24Ghoul" });
  assert.ok(things.some((t) => t.cls === "ID24Incinerator"));
  assert.deepEqual(id24EdNums("  -5 = ID24Thing\n 3004 = ZombieMan\n12 = ID24Other // x"), [{ ednum: -5, cls: "ID24Thing" }, { ednum: 12, cls: "ID24Other" }]);
});

test("a class missing, doubled or present passes only at the count wanted", () => {
  const things = [{ ednum: -1, cls: "A" }, { ednum: -2, cls: "B" }];
  assert.deepEqual(missingClasses([{ c: "A" }, { c: "B" }], things), []);
  assert.deepEqual(missingClasses([{ c: "A" }, { c: "A" }], things), ["A (-1) 2", "B (-2) 0"]);
  assert.deepEqual(missingClasses([{ c: "A" }, { c: "A" }, { c: "B" }], things, null), []);
  assert.deepEqual(missingClasses([{ c: "A" }], things, null), ["B (-2) 0"]);
});

test("the log passes once lights.pk3 loaded and lit no missing class", () => {
  assert.deepEqual(judgeLog(" adding C:/x/lights.pk3, 8 lumps\n"), []);
  assert.deepEqual(judgeLog(" adding C:/Program Files/x/lights.pk3, 8 lumps\n"), []);
  assert.deepEqual(judgeLog(""), ["lights.pk3 was not loaded, so its lights went unchecked"]);
  assert.deepEqual(judgeLog(" adding C:/x/lights.pk3, 8 lumps\nWarning: dynamic lights attached to non-existent actor ID24IncineratorFlame\n"),
    ["lights.pk3 lights ID24IncineratorFlame, which does not exist"]);
});

test("the map stores each editor number as Doom's unsigned short in the pen, and the pk3 loads the give library", () => {
  const m = buildId24Map([{ ednum: -28672, cls: "ID24Ghoul" }, { ednum: 3004, cls: "X" }]);
  const pen = m.things.filter((t) => t.x >= PEN.x0);
  assert.deepEqual(pen.map((t) => t.type), [36864, 3004]);
  const text = buildId24Pk3().toString("latin1");
  assert.ok(text.includes(`acs/${LIBRARY}.o`) && text.includes("loadacs.txt"));
  for (const cls of GIVES) assert.ok(text.includes(cls), cls);
  assert.ok(buildId24Pk3(["ABCDE"]).toString("latin1").includes("sprites/ABCDE0.png"));
});

test("the sprite frames are each state's sprite and letters, labels and quotes aside, with TNT1 left out", () => {
  const text = "  States {\n  Spawn:\n    GHUL AB 10 A_Look\n  See: \"XWEP\" \"[\\\" 4\n    TNT1 A -1\n  Death: BBQ1 C 5 Bright\n    goto Spawn\n  }\n";
  assert.deepEqual(id24SpriteFrames([text]), ["BBQ1C", "GHULA", "GHULB", "XWEP[", "XWEP\\"]);
  const stock = id24SpriteFrames();
  assert.ok(stock.length > 50 && !stock.some((f) => f.startsWith("TNT1")), String(stock.length));
});

test("a class two things spawn is wanted twice, and the re-skins are placed after the ID24 numbers", () => {
  const things = [{ ednum: -1, cls: "A" }, { ednum: 2004, cls: "A" }];
  assert.deepEqual(missingClasses([{ c: "A" }, { c: "A" }], things), []);
  assert.deepEqual(missingClasses([{ c: "A" }], things), ["A (-1) 1", "A (2004) 1"]);
  assert.deepEqual(mapThings([{ ednum: -1, cls: "A" }], RESKINS.slice(0, 1)), [{ ednum: -1, cls: "A" }, { ednum: 2004, cls: "ID24Incinerator" }]);
});

test("the patch gives each re-skinned stock thing its ID24 message, and a stock item left beside its stand-in is a fault", () => {
  const deh = reskinDehacked();
  for (const r of RESKINS) assert.ok(deh.includes(`Thing ${r.thing} (${r.stock})\nPickup message = ${r.message}\n`), r.stock);
  assert.ok(buildId24Pk3(["ABCDE"]).toString("latin1").includes("dehacked.txt"));
  assert.deepEqual(leftoverStock([{ c: "ID24Incinerator" }, { c: "Shotgun" }]), []);
  assert.deepEqual(leftoverStock([{ c: "PlasmaRifle" }, { c: "Cell" }]), ["PlasmaRifle beside ID24Incinerator", "Cell beside ID24Fuel"]);
});

test("the bar shows the fuel icon for the re-skinned cells, and an Incinerator on other ammo or no report is a fault", () => {
  assert.deepEqual(LOR_BAR.data.statusbars[0].children[0].graphic.conditions, [{ condition: 5, param: RESKIN_AMMO }]);
  assert.ok(buildId24Pk3(["ABCDE"]).toString("latin1").includes("sbardef.json"));
  const report = (ammotype, draws) => ({ facts: { ammotype }, draws });
  assert.deepEqual(judgeReskinReport(report(2, [["ZXFUEL", 0, 168]])), []);
  assert.deepEqual(judgeReskinReport(report(-1, [])), ["with the Incinerator up the bar reads ammo type -1, not the re-skinned cells' 2", "with the Incinerator up the bar drew no fuel icon"]);
  assert.deepEqual(judgeReskinReport({ facts: null, draws: [] }), ["fua_sbardef gave no report, so the bar's ammo went unchecked"]);
});
