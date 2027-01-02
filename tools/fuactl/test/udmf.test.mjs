import { test } from "node:test";
import assert from "node:assert/strict";
import zlib from "node:zlib";
import { UdmfMap, wad, mapLumps, readWad, parseUdmf, pk3, pk7, readPk3, fileText, teamInfo, hexenMapLumps, doomMapLumps, float } from "../src/udmf.mjs";
import { THING, SPECIAL } from "../src/doomnums.mjs";
import { PCD } from "../src/acs.mjs";
import { binaryMap } from "../src/mapdata.mjs";

test("fileText reads a pk3 file list's text, as text or bytes, the way pk3 writes it, and names the files when one is missing", () => {
  const files = [{ name: "decorate.txt", data: "actor A {}" }, { name: "bin.dat", data: Buffer.from([0x41, 0xE9]) }, { name: "empty.txt" }];
  assert.equal(fileText(files, "decorate.txt"), "actor A {}");
  assert.equal(fileText(files, "bin.dat"), "A\u00e9");
  assert.equal(fileText(files, "empty.txt"), "");
  assert.equal(fileText(files, "bin.dat"), readPk3(pk3(files)).find((f) => f.name === "bin.dat").data.toString("latin1"));
  assert.throws(() => fileText(files, "gone.txt"), /no gone\.txt among decorate\.txt, bin\.dat, empty\.txt/);
});

test("teamInfo clears the core teams and declares each named one with its items and own lines", () => {
  assert.equal(teamInfo({ Blue: ["PlayerStartThingNumber 9"], Red: [] }),
    'ClearTeams\n\nTeam "Blue"\n{\n  PlayerColor "00 00 BF"\n  TextColor "Blue"\n  FlagItem "BlueFlag"\n  SkullItem "BlueSkullST"\n  PlayerStartThingNumber 9\n}\n\n'
    + 'Team "Red"\n{\n  PlayerColor "BF 00 00"\n  TextColor "Red"\n  FlagItem "RedFlag"\n  SkullItem "RedSkullST"\n}\n');
});
import { buildHorizonWad } from "../scenarios/horizon.mjs";
import { buildPointlightWad, VANTAGES } from "../scenarios/pointlight.mjs";

// [rc4l] A wad's lumps with their contents as text, which is how these tests read TEXTMAP and markers.
const lumpsOf = (buf) => readWad(buf).map((l) => ({ name: l.name, text: l.data.toString("latin1") }));

test("a position is written as a bare float, never quoted", () => {
  // [rc4l] The first template map quoted them, and the engine dropped the player start and crashed.
  const m = new UdmfMap();
  m.vertex(0, 0);
  m.thing({ x: 512, y: 724.5, angle: 90, type: 1 });
  const t = m.textmap();
  assert.match(t, /x = 0\.0;/);
  assert.match(t, /x = 512\.0;/);
  assert.match(t, /y = 724\.5;/);
  assert.doesNotMatch(t, /x = "/);
  assert.match(t, /angle = 90;/);
});

// [Doruk-Aksoy] health = 2 is an int token and 2.0 a float one, which the engine reads apart.
test("float() writes a whole number as a float token and a fraction as itself", () => {
  const m = new UdmfMap();
  m.thing({ x: 0, y: 0, angle: 0, type: 3004, health: float(2), gravity: float(0), scale: float(0.5), score: 3 });
  const t = m.textmap();
  assert.match(t, /health = 2\.0;/);
  assert.match(t, /gravity = 0\.0;/);
  assert.match(t, /scale = 0\.5;/);
  assert.match(t, /score = 3;/);
});

test("a room is wound so it is on every wall's right", () => {
  const m = new UdmfMap();
  m.room(0, 0, 64, 32, { heightfloor: 0 });
  const v = (i) => m.vertices[i];
  for (const l of m.lines) {
    const a = v(l.v1), b = v(l.v2);
    // [rc4l] The room's centre must lie on the right of a -> b, where cross(b - a, c - a) < 0.
    const cross = (b.x - a.x) * (16 - a.y) - (b.y - a.y) * (32 - a.x);
    assert.ok(cross < 0, `wall ${a.x},${a.y} -> ${b.x},${b.y} faces away from its room`);
  }
  assert.equal(m.vertices.length, 4, "corners are shared, not duplicated");
});

test("a map that runs scripts carries its BEHAVIOR between TEXTMAP and ENDMAP", () => {
  const names = mapLumps("MAP01", new UdmfMap(), { behavior: Buffer.from("ACS") }).map((l) => l.name);
  assert.deepEqual(names, ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
});

test("a map's extra lumps go after its BEHAVIOR, before ENDMAP", () => {
  const names = mapLumps("MAP01", new UdmfMap(), { behavior: Buffer.from("ACS"), extra: [{ name: "DIALOGUE", data: "x" }] }).map((l) => l.name);
  assert.deepEqual(names, ["MAP01", "TEXTMAP", "BEHAVIOR", "DIALOGUE", "ENDMAP"]);
});

test("a block is a two-sided sector inside another, on every line's front, styled on the side facing out", () => {
  const m = new UdmfMap();
  const outer = m.room(0, 0, 256, 256, { heightfloor: 0 });
  const inner = m.block(64, 64, 192, 192, { heightfloor: 0, id: 7 }, outer, () => ({ texturebottom: "BRICK1" }),
    (edge) => ({ texturebottom: edge.toUpperCase() }));
  const lines = m.lines.slice(4);
  assert.equal(lines.length, 4);
  for (const l of lines) {
    const a = m.vertices[l.v1], b = m.vertices[l.v2];
    const cross = (b.x - a.x) * (128 - a.y) - (b.y - a.y) * (128 - a.x);
    assert.ok(cross < 0, `block line ${a.x},${a.y} -> ${b.x},${b.y} faces away from the block`);
    assert.equal(m.sides[l.sidefront].sector, inner);
    assert.match(m.sides[l.sidefront].texturebottom, /^(WEST|NORTH|EAST|SOUTH)$/);
    assert.deepEqual(m.sides[l.sideback], { sector: outer, texturebottom: "BRICK1" });
    assert.equal(l.twosided, true);
    assert.equal(l.blocking, undefined);
  }
});

test("a block's lines take their own properties per edge", () => {
  const m = new UdmfMap();
  const outer = m.room(0, 0, 256, 256, { heightfloor: 0 });
  m.block(64, 64, 192, 192, { heightfloor: 0 }, outer, () => ({}), () => ({}), (edge) => (edge === "west" ? { alpha: 0.5 } : {}));
  const lines = m.lines.slice(4);
  assert.deepEqual(lines.map((l) => l.alpha), [0.5, undefined, undefined, undefined]);
  assert.ok(lines.every((l) => l.twosided === true));
  assert.match(m.textmap(), /alpha = 0\.5;/);
});

test("a shape is a two-sided sector of any outline inside another, on every line's front", () => {
  const m = new UdmfMap();
  const outer = m.room(0, 0, 256, 256, { heightfloor: 0 });
  const inner = m.shape([[64, 64], [96, 192], [192, 160]], { heightfloor: 0 }, outer);
  const lines = m.lines.slice(4);
  assert.equal(lines.length, 3);
  for (const l of lines) {
    const a = m.vertices[l.v1], b = m.vertices[l.v2];
    const cross = (b.x - a.x) * (139 - a.y) - (b.y - a.y) * (117 - a.x);
    assert.ok(cross < 0, `shape line ${a.x},${a.y} -> ${b.x},${b.y} faces away from the shape`);
    assert.equal(m.sides[l.sidefront].sector, inner);
    assert.equal(m.sides[l.sideback].sector, outer);
  }
});

test("the frustum corner's patch lies past GL's estimate and inside what the corner sees, and its verdict wants the patch's colour", async () => {
  const { buildFrustumCornerWad, PATCH, judgeFrustumCorner } = await import("../scenarios/frustumcorner.mjs");
  assert.ok(buildFrustumCornerWad().length > 0);
  for (const [x, y] of PATCH) {
    const heading = Math.atan2(x, y) * 180 / Math.PI;
    assert.ok(heading > 71 && heading < 90, `patch point ${x},${y} at ${heading.toFixed(1)} degrees`);
  }
  const patch = { mean: 29, r: 0, g: 0, b: 86 };
  assert.equal(judgeFrustumCorner("x", { r: 2, g: 3, b: 80 }, patch).failed, 0);
  assert.match(judgeFrustumCorner("x", { r: 55, g: 55, b: 55 }, patch).line, /^FAIL x: the walk cut the corner/);
  assert.match(judgeFrustumCorner("x", patch, { mean: 3, r: 3, g: 3, b: 3 }).line, /^FAIL x: the patch is not drawn/);
});

test("a self-referencing square puts both sides of every line in its own new sector", () => {
  const m = new UdmfMap();
  m.room(0, 0, 256, 256, { heightfloor: 0 });
  const hidden = m.selfRef(64, 64, 192, 192, { heightfloor: 48 });
  const lines = m.lines.slice(4);
  assert.equal(lines.length, 4);
  for (const l of lines) {
    assert.equal(m.sides[l.sidefront].sector, hidden);
    assert.equal(m.sides[l.sideback].sector, hidden);
    assert.equal(l.twosided, true);
  }
  assert.equal(m.sectors[hidden].heightfloor, 48);
});

test("strings are quoted and booleans are bare", () => {
  const m = new UdmfMap();
  const s = m.sector({ texturefloor: "FLOOR4_8", heightfloor: 0 });
  m.wall(0, 0, 0, 64, s, { texturemiddle: "STARTAN2" }, { special: 9 });
  const t = m.textmap();
  assert.match(t, /texturefloor = "FLOOR4_8";/);
  assert.match(t, /texturemiddle = "STARTAN2";/);
  assert.match(t, /blocking = true;/);
  assert.match(t, /special = 9;/);
});

test("a wad holds its lumps in order with a directory that points at them", () => {
  const m = new UdmfMap();
  m.room(0, 0, 64, 64, { heightfloor: 0 });
  const lumps = lumpsOf(wad([...mapLumps("MAP01", m), { name: "longlumpname", data: "x" }]));
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "ENDMAP", "LONGLUMP"]);
  assert.equal(lumps[0].text, "");
  assert.match(lumps[1].text, /^namespace = "zdoom";/);
  assert.equal(lumps[3].text, "x");
});

test("the horizon template has a horizon line with a texture GL never draws, and a skybox in MAP02", () => {
  const lumps = lumpsOf(buildHorizonWad());
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "ENDMAP", "MAP02", "TEXTMAP", "ENDMAP"]);
  const [map01, map02] = [lumps[1].text, lumps[4].text];
  for (const t of [map01, map02]) {
    assert.match(t, /special = 9;/);
    assert.match(t, /texturemiddle = "STARTAN2";/);
    assert.match(t, /type = 1;/);
  }
  assert.doesNotMatch(map01, /type = 9080;/, "MAP01's sky is a texture");
  assert.match(map02, /type = 9080;/, "MAP02's sky is a place");
});

test("the point-light template stands a white light above eye level, inside its radius of the wall every vantage faces", () => {
  const lumps = lumpsOf(buildPointlightWad());
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "ENDMAP"]);
  const t = lumps[1].text;
  assert.match(t, /type = 9800;/);
  assert.match(t, /height = 256;/);
  assert.match(t, /arg3 = 160;/);
  assert.match(t, /type = 1;/);
  // [rc4l] Every vantage looks north up the middle at the lit wall, from further back each time.
  const ys = VANTAGES.map((v) => v.at.y);
  assert.ok(VANTAGES.every((v) => v.at.x === 1024 && v.at.angle === 90));
  assert.deepEqual([...ys].sort((p, q) => q - p), ys);
});

// [Doruk-Aksoy] Each flag on its own actor's model, a top-only voxel, and MAP02 standing whole, whole and culled slabs where MAP01 stands the dont, plain and forced ones.
test("the model culling template flags one actor each way and stands each against a slab of known culling", async () => {
  const { buildModelCullFlagsPk3 } = await import("../scenarios/modelcullflags.mjs");
  const files = Object.fromEntries(readPk3(buildModelCullFlagsPk3()).map((f) => [f.name, f.data]));
  const modeldef = files["modeldef.txt"].toString("latin1"), decorate = files["decorate.txt"].toString("latin1");
  assert.match(modeldef, /Model ZXDont\n\{[^}]*\n  DONTCULLBACKFACES\n/);
  assert.match(modeldef, /Model ZXForced\n\{[^}]*\n  FORCECULLBACKFACES\n/);
  assert.doesNotMatch(modeldef, /Model ZX(Plain|Whole)\n\{[^}]*CULLBACKFACES/);
  assert.match(decorate, /Actor ZXDont 20100\n\{\n  RenderStyle Translucent/);
  assert.match(decorate, /Actor ZXForced 20102\n\{\n  RenderStyle Normal/);
  const kvx = files["models/flat.kvx"];
  assert.equal(kvx[4 + 24 + 17 * 4 + 16 * 17 * 2 + 2], 16, "only the top face is meshed");
  const typesOf = (name) => [...lumpsOf(files[name])[1].text.matchAll(/type = (\d+);/g)].map((t) => Number(t[1]));
  assert.deepEqual(typesOf("maps/MAP01.wad"), [20100, 20101, 20102, 1]);
  assert.deepEqual(typesOf("maps/MAP02.wad"), [20103, 20103, 20101, 1]);
});

// [Doruk-Aksoy] The prism has quads, an eight-cornered cap by negative indices, a face before any usemtl, CRLF and comments, and every broken file is in the pk3 under a model of its own.
test("the OBJ template ships the prism and every broken file under MODELDEF", async () => {
  const { buildObjModelPk3, prismObj, BROKEN, ACTORS } = await import("../scenarios/objmodel.mjs");
  const files = Object.fromEntries(readPk3(buildObjModelPk3()).map((f) => [f.name, f.data]));
  const prism = prismObj();
  assert.ok(prism.includes("\r\n") && prism.startsWith("#"), "CRLF and a comment");
  assert.ok(prism.indexOf("f 1 2 3 4 5 6 7 8") < prism.indexOf("usemtl"), "a face before any usemtl");
  assert.match(prism, /usemtl STARTAN2(\r\nf \d+\/\d+ \d+\/\d+ \d+\/\d+ \d+\/\d+){8}/, "eight quad sides");
  assert.match(prism, /f( -\d\/-1){8}\r\n$/, "an eight-cornered cap by negative indices");
  for (const file of Object.keys(BROKEN)) assert.ok(`models/${file}` in files, file);
  const modeldef = files["modeldef.txt"].toString("latin1");
  for (const a of ACTORS) assert.ok(modeldef.includes(`Model ${a.name}\n{\n  Path "models/"\n  Model 0 "${a.file}"\n`), a.name);
  // [Doruk-Aksoy] UZDoom stops on the broken files, so its side has the safe prism alone.
  const uz = Object.fromEntries(readPk3(buildObjModelPk3({ uzdoom: true })).map((f) => [f.name, f.data]));
  assert.ok(Object.keys(BROKEN).every((file) => !(`models/${file}` in uz)));
  assert.equal(uz["models/prism.obj"].toString("latin1"), prismObj(32, 96, { uzdoomSafe: true }));
  assert.equal((uz["modeldef.txt"].toString("latin1").match(/^Model /gm) || []).length, 1);
  assert.equal((uz["decorate.txt"].toString("latin1").match(/^Actor /gm) || []).length, 1);
});

// [Doruk-Aksoy] UZDoom drew the last side in BROWN1 while a face came before the first usemtl, so the prism it is judged by has none, and no face past four corners.
test("the UZDoom-safe prism has no face before usemtl and fans its caps into the triangles ours would", async () => {
  const { prismObj, capFaces } = await import("../scenarios/objmodel.mjs");
  const faces = prismObj(32, 96, { uzdoomSafe: true }).split("\r\n").filter((l) => /^(f|usemtl) /.test(l));
  assert.equal(faces[0], "usemtl STARTAN2", "no face before the first usemtl");
  assert.ok(faces.filter((l) => l.startsWith("f ")).every((l) => l.split(" ").length <= 5), "no face past four corners");
  assert.equal(faces.filter((l) => l.startsWith("f ")).length, 6 + 8 + 6, "each cap six triangles beside the eight sides");
  assert.deepEqual(capFaces([1, 2, 3, 4], true), ["f 1 2 3", "f 1 3 4"]);
  assert.deepEqual(capFaces([1, 2, 3, 4], false), ["f 1 2 3 4"]);
  assert.equal(prismObj(), prismObj(32, 96, { uzdoomSafe: false }), "the default keeps the edge cases the objmodel scenario loads");
});

// [Doruk-Aksoy] One model past 300k vertices on its own and six that pass it only together, each voxel meshing twelve triangles a column.
test("the high-poly template places one model over the old ceiling and six that pass it together", async () => {
  const { buildModelHighPolyPk3, MODELS, MID_AT } = await import("../scenarios/modelhighpoly.mjs");
  const files = Object.fromEntries(readPk3(buildModelHighPolyPk3()).map((f) => [f.name, f.data]));
  const vertices = (m) => m.voxel[0] * m.voxel[1] * 12 * 3;
  assert.ok(vertices(MODELS[0]) > 300000, "the slab alone passes the old ceiling");
  assert.ok(vertices(MODELS[1]) * 3 < 300000 && vertices(MODELS[1]) * MID_AT.length > 300000, "the blocks pass it only together");
  for (const m of MODELS) assert.equal(files[`models/${m.file}`].readInt32LE(4), m.voxel[0], `${m.file} is ${m.voxel[0]} columns wide`);
  const types = [...lumpsOf(files["maps/MAP01.wad"])[1].text.matchAll(/type = (\d+);/g)].map((t) => Number(t[1]));
  assert.equal(types.filter((t) => t === MODELS[0].num).length, 1);
  assert.equal(types.filter((t) => t === MODELS[1].num).length, MID_AT.length);
});

// [Doruk-Aksoy] MAP01 splits the slab's centre into a pad sector and has the slab behind the wall, MAP02 differs only by the pad and that slab, MAP03 has no slab.
test("the model render radius template puts the slab's centre where each map needs it", async () => {
  const { buildModelRenderRadiusPk3, BIG } = await import("../scenarios/modelrenderradius.mjs");
  const files = Object.fromEntries(readPk3(buildModelRenderRadiusPk3()).map((f) => [f.name, f.data]));
  assert.match(files["decorate.txt"].toString("latin1"), new RegExp(`Actor ${BIG.name} ${BIG.num}\n\{\n  Radius 16\n`));
  assert.match(files["modeldef.txt"].toString("latin1"), /Skin 0 "slab.png"/, "UZDoom hangs on a voxel model with no skin");
  assert.ok("models/slab.png" in files);
  assert.doesNotMatch(files["decorate.txt"].toString("latin1"), /RenderRadius/, "ours reaches as far as its model on its own");
  const uz = Object.fromEntries(readPk3(buildModelRenderRadiusPk3({ renderRadius: 400 })).map((f) => [f.name, f.data]));
  assert.match(uz["decorate.txt"].toString("latin1"), /\n  RenderRadius 400\n/);
  const textOf = (name) => lumpsOf(files[name])[1].text;
  const count = (text, re) => [...text.matchAll(re)].length;
  assert.equal(count(textOf("maps/MAP01.wad"), new RegExp(`type = ${BIG.num};`, "g")), 2);
  assert.equal(count(textOf("maps/MAP02.wad"), new RegExp(`type = ${BIG.num};`, "g")), 1);
  assert.equal(count(textOf("maps/MAP03.wad"), new RegExp(`type = ${BIG.num};`, "g")), 0);
  assert.equal(count(textOf("maps/MAP01.wad"), /^sector$/gm), count(textOf("maps/MAP02.wad"), /^sector$/gm) + 1, "only MAP01 has the pad");
});

// [Doruk-Aksoy] The pistol's model carries FORCECULLBACKFACES, and closed script 2 sets its puker's render style to ACS's Translucent.
test("the HUD force-cull template flags the pistol's model and gives MAP01 the script that makes the player translucent", async () => {
  const { buildHudForceCullPk3, TRANSLUCENT_PLAYER } = await import("../scenarios/hudforcecull.mjs");
  const files = Object.fromEntries(readPk3(buildHudForceCullPk3()).map((f) => [f.name, f.data]));
  assert.match(files["modeldef.txt"].toString("latin1"), /Model Pistol\n\{[^}]*\n  FORCECULLBACKFACES\n[^}]*FrameIndex PISG A/);
  const map = readWad(files["maps/MAP01.wad"]);
  assert.deepEqual(map.map((l) => l.name), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.deepEqual(map[2].data, TRANSLUCENT_PLAYER);
  assert.deepEqual([3, 4, 5, 6].map((i) => TRANSLUCENT_PLAYER.readInt32LE(8 + 4 * i)), [4, PCD.PUSHNUMBER, 64, PCD.SETACTORPROPERTY]);
});

// [Doruk-Aksoy] The broken variant adds a shader reading a name no base shader has on STARTAN3's west wall, and the plain one is hwshader's room as it was.
test("the hardware shader template's broken variant adds a third shader that reads an undeclared name, on its own wall", async () => {
  const { buildHwShaderPk3 } = await import("../scenarios/hwshader.mjs");
  const plain = Object.fromEntries(readPk3(buildHwShaderPk3()).map((f) => [f.name, f.data]));
  const broken = Object.fromEntries(readPk3(buildHwShaderPk3({ broken: true })).map((f) => [f.name, f.data]));
  assert.equal(plain["shaders/broken.fp"], undefined);
  assert.doesNotMatch(plain["gldefs.txt"].toString("latin1"), /STARTAN3/);
  assert.doesNotMatch(lumpsOf(plain["maps/MAP01.wad"])[1].text, /STARTAN3/);
  assert.match(broken["gldefs.txt"].toString("latin1"), /HardwareShader Texture "STARTAN3"\n\{\n\tShader "shaders\/broken.fp"\n\}/);
  assert.match(broken["shaders/broken.fp"].toString("latin1"), /notABaseShaderName/);
  assert.match(lumpsOf(broken["maps/MAP01.wad"])[1].text, /texturemiddle = "STARTAN3";/);
});

// [Doruk-Aksoy] MAP01 puts a shader on three walls and the cube's graphics/ skin; MAP02 has plain magenta in each place, and the two clashing shaders define EDGE apart.
test("the hardware shader names template shades three walls and a model in MAP01 and leaves MAP02 plain magenta", async () => {
  const { buildHwShaderNamesPk3 } = await import("../scenarios/hwshadernames.mjs");
  const files = Object.fromEntries(readPk3(buildHwShaderNamesPk3()).map((f) => [f.name, f.data]));
  assert.match(files["gldefs.txt"].toString("latin1"), /HardwareShader ZXSKIN \{ Shader "shaders\/model.fp" \}/);
  assert.match(files["shaders/names.fp"].toString("latin1"), /uniform vec3 camerapos;\nvarying vec4 pixelpos;/);
  assert.match(files["shaders/clash_a.fp"].toString("latin1"), /#define EDGE 0\.25/);
  assert.match(files["shaders/clash_b.fp"].toString("latin1"), /#define EDGE 0\.75/);
  assert.match(files["shaders/model.fp"].toString("latin1"), /gl_TextureMatrix\[7\]\[3\]/);
  const shaded = lumpsOf(files["maps/MAP01.wad"])[1].text, plain = lumpsOf(files["maps/MAP02.wad"])[1].text;
  assert.match(shaded, /texturemiddle = "STARTAN2";/);
  assert.doesNotMatch(shaded, /ZXMAG/);
  assert.match(shaded, /type = 20110;/);
  assert.equal((plain.match(/texturemiddle = "ZXMAG";/g) ?? []).length, 3);
  assert.match(plain, /type = 20111;/);
  assert.match(files["modeldef.txt"].toString("latin1"), /Path "graphics\/"\n  Skin 0 "ZXSKIN.png"/);
});

// [Doruk-Aksoy] Both maps are one dark room, MAP01 in coloured fog and MAP02 in black; two Bright actors and a plain one, the cube drawn as a model.
test("the bright-fog template stands Bright and plain actors in a dark room, coloured fog in MAP01 and black fog in MAP02", async () => {
  const { buildBrightFogPk3 } = await import("../scenarios/brightfog.mjs");
  const files = Object.fromEntries(readPk3(buildBrightFogPk3()).map((f) => [f.name, f.data]));
  const one = lumpsOf(files["maps/MAP01.wad"])[1].text, two = lumpsOf(files["maps/MAP02.wad"])[1].text;
  assert.match(one, /fadecolor = 2109536;/);
  assert.doesNotMatch(two, /fadecolor/);
  for (const t of [one, two]) { assert.match(t, /lightlevel = 64;/); for (const n of [20130, 20131, 20132]) assert.match(t, new RegExp(`type = ${n};`)); }
  const dec = files["decorate.txt"].toString("latin1");
  assert.match(dec, /ZXBS A -1 Bright/);
  assert.match(dec, /ZXBM A -1 Bright/);
  assert.match(dec, /ZXPS A -1\n/);
  assert.match(files["modeldef.txt"].toString("latin1"), /Model ZXBrightModel[\s\S]*FrameIndex ZXBM A 0 0/);
  const grab = files["sprites/ZXBSA0.png"];
  const at = grab.indexOf("grAb", 0, "latin1");
  assert.deepEqual([grab.readInt32BE(at + 4), grab.readInt32BE(at + 8)], [32, 64]);
});

// [Doruk-Aksoy] Odd maps are shaded and even ones their oracles, MAP03 and MAP04 fogged; one glow shader serves both contracts and the oracle's glow wall and sprite wear a white brightmap.
test("the hardware shader lighting template pairs shaded maps with oracles, fogged and not, and names the uzdoom contract once", async () => {
  const { buildHwShaderLightingPk3 } = await import("../scenarios/hwshaderlighting.mjs");
  const files = Object.fromEntries(readPk3(buildHwShaderLightingPk3()).map((f) => [f.name, f.data]));
  const gldefs = files["gldefs.txt"].toString("latin1");
  assert.equal((gldefs.match(/shaders\/oldglow\.fp/g) ?? []).length, 3);
  assert.equal((gldefs.match(/fua_ProcessLighting uzdoom/g) ?? []).length, 1);
  assert.match(gldefs, /HardwareShader Sprite "ZXGLA0"/);
  assert.match(gldefs, /brightmap texture ZXORF \{ map ZXWHITE \}/);
  assert.match(gldefs, /brightmap sprite ZXORA0 \{ map ZXWHITE \}/);
  assert.match(files["shaders/oldglow.fp"].toString("latin1"), /vec4 Process\(vec4 color\)/);
  assert.match(files["shaders/newglow.fp"].toString("latin1"), /vec4 ProcessTexel\(\)/);
  const text = (n) => lumpsOf(files[`maps/MAP0${n}.wad`])[1].text;
  for (const n of [1, 3]) { assert.match(text(n), /texturemiddle = "ZXSHA";/); assert.match(text(n), /type = 20120;/); assert.doesNotMatch(text(n), /ZXORF/); }
  for (const n of [2, 4]) { assert.match(text(n), /texturemiddle = "ZXORF";/); assert.match(text(n), /type = 20121;/); assert.doesNotMatch(text(n), /ZXSH/); }
  for (const n of [1, 2]) assert.doesNotMatch(text(n), /fadecolor/);
  for (const n of [3, 4]) assert.match(text(n), /fadecolor = 2109536;/);
  assert.doesNotMatch(files["decorate.txt"].toString("latin1"), /Bright/);
});

// [Doruk-Aksoy] Each UZDoom row has its shader and GLDEFS line, odd maps shaded and even ones their oracles, the sprite only in the first pair.
test("the hardware shader parity template gives each UZDoom row a shaded wall and an oracle", async () => {
  const { buildHwShaderParityPk3 } = await import("../scenarios/hwshaderparity.mjs");
  const files = Object.fromEntries(readPk3(buildHwShaderParityPk3()).map((f) => [f.name, f.data]));
  const gldefs = files["gldefs.txt"].toString("latin1");
  assert.match(gldefs, /Texture redtex "ZXRED" Texture greentex "ZXGRN"/);
  assert.match(gldefs, /Define ZXUSEBLUE Define ZXBLUE = "\(220\.0 \/ 255\.0\)"/);
  assert.match(gldefs, /HardwareShader Sprite "ZXPSA0" \{ Shader "shaders\/sprite\.fp" Texture bluetex "ZXBLU" \}/);
  assert.match(gldefs, /brightmap texture ZXPTC \{ map ZXHALF \}/);
  for (const [lump, entry] of [["textures", /ProcessTexel/], ["texcoord", /vec2 GetTexCoord\(\)/], ["setup", /void SetupMaterial/],
    ["legacy", /Material ProcessMaterial\(\)/], ["newlight", /vec4 ProcessLight\(Material material, vec4 color\)/], ["oldprocess", /vec4 Process\(vec4 color\)/]])
    assert.match(files[`shaders/${lump}.fp`].toString("latin1"), entry, lump);
  const text = (n) => lumpsOf(files[`maps/MAP0${n}.wad`])[1].text;
  assert.match(text(1), /texturemiddle = "ZXPTA";/);
  assert.match(text(1), /type = 20130;/);
  assert.match(text(2), /texturemiddle = "ZXORYEL";/);
  assert.match(text(2), /type = 20131;/);
  assert.match(text(3), /texturemiddle = "ZXPTE";/);
  assert.match(text(4), /texturemiddle = "ZXORBLU";/);
  for (const n of [3, 4]) assert.doesNotMatch(text(n), /type = 2013/);
  for (const n of [2, 4]) assert.doesNotMatch(text(n), /ZXPT/);
  // [Doruk-Aksoy] Per wall, sixteen maps whose player faces the wall PER_WALL names.
  const { PER_WALL } = await import("../scenarios/hwshaderparity.mjs");
  const walls = Object.fromEntries(readPk3(buildHwShaderParityPk3({ perWall: true })).map((f) => [f.name, f.data]));
  assert.equal(PER_WALL.length, 16);
  assert.ok(walls["maps/MAP16.wad"]);
  const start = (n) => lumpsOf(walls[`maps/MAP${String(n).padStart(2, "0")}.wad`])[1].text.match(/type = 1;[\s\S]*?\}|angle = (\d+);\s*type = 1;/)[0];
  assert.match(start(2), /angle = 270;/);
  assert.match(start(4), /angle = 0;/);
  assert.equal(PER_WALL[5].shaded, false);
  assert.equal(PER_WALL[8].pair, 1);
});

test("the sky templates carry what reproduces each fault: a scripted reflective pool, and a court too wide for the sky walls", async () => {
  const { buildSkymirrorWad } = await import("../scenarios/skymirror.mjs");
  const { buildSkyzenithWad } = await import("../scenarios/skyzenith.mjs");
  const mirror = lumpsOf(buildSkymirrorWad());
  assert.deepEqual(mirror.map((l) => l.name), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP"]);
  assert.match(mirror[1].text, /id = 125;/);
  assert.match(mirror[1].text, /type = 9080;/);
  assert.equal(mirror[2].text.slice(0, 4), "ACS\0");
  const zenith = lumpsOf(buildSkyzenithWad())[1].text;
  assert.match(zenith, /x = 4096\.0;/);
  assert.match(zenith, /textureceiling = "F_SKY1";/);
});

test("a map reads back through parseUdmf with every value typed as it was written", () => {
  const m = new UdmfMap();
  m.room(0, 0, 64, 32, { heightfloor: 8, texturefloor: "FLOOR4_8" }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 16.5, y: 8, type: 1 });
  const u = parseUdmf(`// [rc4l] a comment the engine skips\n${m.textmap()}`);
  assert.equal(u.namespace, "zdoom");
  assert.deepEqual([u.vertex.length, u.linedef.length, u.sidedef.length, u.sector.length, u.thing.length], [4, 4, 4, 1, 1]);
  assert.deepEqual([u.sector[0].heightfloor, u.sector[0].texturefloor, u.linedef[0].blocking], [8, "FLOOR4_8", true]);
  assert.deepEqual([u.thing[0].x, u.thing[0].y], [16.5, 8]);
  assert.throws(() => readWad(Buffer.from("ZWAD....")), /not a wad/);
});

test("a skybox room is a 512 box with a wall texture per side and the default SkyViewpoint in its middle", () => {
  const m = new UdmfMap();
  m.skyboxRoom(4000, 4000);
  const u = parseUdmf(m.textmap());
  assert.deepEqual(u.sidedef.map((s) => s.texturemiddle), ["BROWN1", "COMPBLUE", "BRICK1", "STARTAN2"]);
  assert.deepEqual([u.thing[0].type, u.thing[0].x, u.thing[0].y, u.thing[0].height], [9080, 4256, 4256, 128]);
  assert.equal(u.sector[0].heightceiling, 384);
});

test("stacked rooms put a ceiling at 128 under a room dx east whose floor is at 128, with a shared-TID anchor in each", () => {
  const m = new UdmfMap();
  const { lower, upper } = m.stackedRooms({ dx: 2048, upperWidth: 1024, tid: 3 });
  const u = parseUdmf(m.textmap());
  assert.deepEqual([u.sector[lower].heightceiling, u.sector[upper].heightfloor, u.sector[upper].textureceiling], [128, 128, "F_SKY1"]);
  assert.deepEqual(u.vertex.map((v) => v.x).sort((a, b) => a - b).slice(-2), [3072, 3072]);
  assert.deepEqual(u.thing.map((t) => [t.type, t.x, t.id]), [[9078, 64, 3], [9077, 2112, 3]]);
});

test("the water template has a swimmable 3D floor on the pool's tag, and its colour set by script, by map, or not at all", async () => {
  const { buildWater3dWad } = await import("../scenarios/water3d.mjs");
  const lumps = lumpsOf(buildWater3dWad());
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "BEHAVIOR", "ENDMAP", "MAP02", "TEXTMAP", "ENDMAP",
    "MAP03", "TEXTMAP", "ENDMAP"]);
  for (const i of [1, 5, 8]) {
    assert.match(lumps[i].text, /special = 160;/);
    assert.match(lumps[i].text, /arg0 = 9;/);
    assert.match(lumps[i].text, /arg1 = 2;/);
  }
  assert.match(lumps[5].text, /lightcolor = 6598655;/);
  assert.doesNotMatch(lumps[8].text, /lightcolor/);
});

test("the warp template floors its pool with FWATER1 and makes that flat warp2 in an ANIMDEFS lump", async () => {
  const { buildWarpwaterWad } = await import("../scenarios/warpwater.mjs");
  const lumps = lumpsOf(buildWarpwaterWad());
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "TEXTMAP", "ENDMAP", "ANIMDEFS"]);
  assert.match(lumps[1].text, /texturefloor = "FWATER1";/);
  assert.equal(lumps[3].text, "warp2 flat FWATER1\n");
});

test("the scroll-floor template's block carries the scrolling sector type and the camera stands off it", async () => {
  const { buildScrollFloorWad, VANTAGES: at } = await import("../scenarios/scrollfloor.mjs");
  const textmap = readWad(buildScrollFloorWad()).find((l) => l.name === "TEXTMAP").data.toString("latin1");
  const u = parseUdmf(textmap);
  assert.deepEqual(u.sector.map((s) => s.special ?? 0), [0, 206]);
  assert.ok(at[0].at.y < 512, "the camera must not stand on the scroller, which would carry it");
});

// [Doruk-Aksoy] The step between its captures moves the floor 2 units a tic, never a whole 64-unit tile of FLAT14, so the two can never match.
test("the scroll-floor template steps a distance that is not a whole tile", async () => {
  const { STEP_TICS } = await import("../scenarios/scrollfloor.mjs");
  assert.ok(STEP_TICS > 0);
  assert.notEqual((STEP_TICS * 2) % 64, 0);
});

// [rc4l] Each new template's ingredient read back out of its own TEXTMAP, so a builder that drops it fails here rather than as a scenario that tests nothing.
const textmaps = (buf) => readWad(buf).filter((l) => l.name === "TEXTMAP").map((l) => parseUdmf(l.data.toString("latin1")));

test("the wall-light template transfers to the north wall by line id on MAP01 and lights it 255 outright on MAP02", async () => {
  const { buildWallLightWad } = await import("../scenarios/walllight.mjs");
  const buf = buildWallLightWad();
  const [transfer, fixed] = textmaps(buf);
  assert.ok(transfer.linedef.some((l) => l.special === 16 && l.arg0 === 1));
  assert.ok(transfer.linedef.some((l) => l.id === 1));
  assert.ok(readWad(buf).some((l) => l.name === "BEHAVIOR"));
  assert.ok(fixed.sidedef.some((s) => s.light === 255 && s.lightabsolute === true));
});

test("the raised 3D floor template makes its control room a 3D floor in the tagged block and raises it by script", async () => {
  const { buildRaised3DFloorWad } = await import("../scenarios/raised3dfloor.mjs");
  const buf = buildRaised3DFloorWad();
  const [u] = textmaps(buf);
  assert.ok(u.linedef.some((l) => l.special === 160 && l.arg0 === 3));
  assert.deepEqual(u.sector.filter((s) => s.id).map((s) => s.id), [3, 4]);
  assert.ok(readWad(buf).some((l) => l.name === "BEHAVIOR"));
});

test("the desaturation template writes 0.99 on MAP01 and an out-of-range 99 on MAP02", async () => {
  const { buildDesaturateWad } = await import("../scenarios/desaturate.mjs");
  assert.deepEqual(textmaps(buildDesaturateWad()).map((u) => u.sector[0].desaturation), [0.99, 99]);
});

test("the mirror-behind template's pillar stands on its own block behind the player, facing a mirror", async () => {
  const { buildMirrorBehindWad, VANTAGES: at } = await import("../scenarios/mirrorbehind.mjs");
  const [u] = textmaps(buildMirrorBehindWad());
  assert.ok(u.linedef.some((l) => l.special === 182));
  assert.equal(u.sector.length, 2);
  const pillar = u.thing.find((t) => t.type === 48);
  assert.ok(pillar.y < at[0].at.y, "the pillar must be behind the player");
});

test("an opening is one two-sided line with its front sector on the right, each side styled by its own argument", () => {
  const m = new UdmfMap();
  const a = m.sector({}), b = m.sector({});
  const l = m.opening(0, 0, 64, 0, a, b, { texturebottom: "BROWN1" }, { texturetop: "STARTAN2" }, { special: 9 });
  assert.equal(l, 0);
  assert.deepEqual(m.lines[0], { v1: 0, v2: 1, sidefront: 0, sideback: 1, twosided: true, special: 9 });
  assert.deepEqual(m.sides, [{ sector: a, texturebottom: "BROWN1" }, { sector: b, texturetop: "STARTAN2" }]);
});

test("the mirror-sky template's yard is shallower than the player stands from the mirror, with a low sky beyond the window beside it", async () => {
  const { buildMirrorSkyWad, VANTAGES: at } = await import("../scenarios/mirrorsky.mjs");
  const [u] = textmaps(buildMirrorSkyWad());
  const mirror = u.linedef.find((l) => l.special === 182);
  assert.ok(mirror);
  const yard = u.sector.find((s) => s.textureceiling === "F_SKY1");
  assert.ok(yard.heightceiling < u.sector[0].heightceiling, "the yard's sky must sit below the room's ceiling");
  const yardDepth = 1024 - 528, mirrorY = u.vertex[mirror.v1].y;
  assert.ok(mirrorY - at[0].at.y > yardDepth, "the reflected eye must stand beyond the yard's far wall");
  assert.equal(u.linedef.filter((l) => l.twosided).length, 2, "the window and its far edge");
});

test("the sky-wall-below template's closed strip is a sky sector shut below eye level between the player and a room the walk never reaches", async () => {
  const { buildSkyWallBelowWad } = await import("../scenarios/skywallbelow.mjs");
  const [u] = textmaps(buildSkyWallBelowWad());
  const closed = u.sector.find((s) => s.heightfloor === s.heightceiling);
  assert.equal(closed.textureceiling, "F_SKY1");
  assert.ok(closed.heightceiling > 0 && closed.heightceiling < 41, "above the floor, below the eye");
  assert.equal(u.linedef.filter((l) => l.twosided).length, 2);
  assert.ok(u.thing.some((t) => t.type === 9080), "a skybox for the sky wall to show");
});

test("the deep horizon template stands the player 256 over the court, and only its oblique vantage judges the band", async () => {
  const { buildHorizonDeepWad, VANTAGES: at, BOXES } = await import("../scenarios/horizondeep.mjs");
  const [u] = textmaps(buildHorizonDeepWad());
  assert.ok(u.linedef.some((l) => l.special === 9));
  assert.equal(u.sector[1].heightfloor - u.sector[0].heightfloor, 256);
  assert.equal(BOXES.MAP01.band.vantage, "oblique");
  assert.ok(at.find((v) => v.name === "oblique").at.angle !== 90, "square-on, the depth fight never shows");
});

test("the open skybox template's viewpoint stands in a room of sky and horizon lines, under a six-face GLDEFS skybox", async () => {
  const { buildSkyboxOpenWad } = await import("../scenarios/skyboxopen.mjs");
  const buf = buildSkyboxOpenWad();
  const lumps = lumpsOf(buf);
  assert.match(lumps.find((l) => l.name === "GLDEFS").text, /skybox OBOX/);
  assert.match(lumps.find((l) => l.name === "MAPINFO").text, /sky1 = "OBOX"/);
  const names = lumps.map((l) => l.name);
  assert.equal(names.indexOf("TX_END") - names.indexOf("TX_START"), 7, "six faces between the markers");
  const [u] = textmaps(buf);
  const box = u.sector.find((s) => s.texturefloor === "F_SKY1");
  assert.equal(box.textureceiling, "F_SKY1");
  assert.equal(u.linedef.filter((l) => l.special === 9).length, 4);
  assert.ok(u.thing.some((t) => t.type === 9080));
});

test("the water-tint template's additive water is tinted by closed script 2, which each side pukes once its level is up", async () => {
  const { buildWaterTintWad, SIDES } = await import("../scenarios/watertint.mjs");
  const buf = buildWaterTintWad();
  const [u] = textmaps(buf);
  const water = u.linedef.find((l) => l.special === 160);
  assert.deepEqual([water.arg2, water.arg3], [64, 128]);
  const behavior = readWad(buf).find((l) => l.name === "BEHAVIOR").data;
  assert.equal(behavior.readInt32LE(behavior.readInt32LE(4) + 4), 2, "closed, so it runs only when puked");
  assert.ok(SIDES.length === 2 && SIDES.every((s) => s.commands.includes("puke 2")));
});

test("the inverted-back template's strip has its floor above its ceiling, which meets the room's ceiling, and a red wall behind", async () => {
  const { buildInvertedBackWad, SIDES } = await import("../scenarios/invertedback.mjs");
  const [u] = textmaps(buildInvertedBackWad());
  const [room, inverted] = u.sector;
  assert.ok(inverted.heightfloor > inverted.heightceiling, "floor above ceiling");
  assert.equal(inverted.heightfloor, room.heightceiling, "so UZDoom draws no top on the wall between them");
  assert.ok(u.sidedef.some((s) => s.texturemiddle === "REDWALL"));
  assert.deepEqual(SIDES.map((s) => s.name), ["uz", "vk"]);
});

test("the missing-lower template sinks an untextured recess into the floor and looks at a red wall before it", async () => {
  const { buildMissingLowerWad, VANTAGES: at, BOXES } = await import("../scenarios/missinglower.mjs");
  const [u] = textmaps(buildMissingLowerWad());
  assert.ok(u.sector[1].heightfloor < u.sector[0].heightfloor, "a recess");
  assert.ok(u.sidedef.filter((s) => s.sector === 1).every((s) => !s.texturebottom), "its steps have no lower texture");
  assert.deepEqual(at.map((v) => v.name), ["red", "down"], "stale red must be in GL's framebuffer before the steps are judged");
  assert.equal(BOXES.MAP01.steps.vantage, "down");
});

test("the open-lower template raises an untextured sill above the eye with a red wall beyond it", async () => {
  const { buildOpenLowerWad, VANTAGES: at, BOXES } = await import("../scenarios/openlower.mjs");
  const [u] = textmaps(buildOpenLowerWad());
  const [room, sill] = u.sector;
  assert.ok(sill.heightfloor - room.heightfloor > 41, "the sill's top is above the eye");
  assert.ok(u.sidedef.filter((s) => s.sector === 1).every((s) => !s.texturebottom), "its faces have no lower texture");
  assert.ok(u.sidedef.some((s) => s.texturemiddle === "REDWALL"), "a red wall shows through the gap");
  assert.equal(at[0].at.z, room.heightfloor, "the eye stands on the hall's floor");
  assert.equal(BOXES.MAP01.gap.vantage, "sill");
});

test("the missing-upper template raises an untextured island's ceiling over the room and stands inside it looking up", async () => {
  const { buildMissingUpperWad, VANTAGES: at, SIDES } = await import("../scenarios/missingupper.mjs");
  const [u] = textmaps(buildMissingUpperWad());
  const [room, island] = u.sector;
  assert.ok(island.heightceiling > room.heightceiling, "the island's ceiling is above the room's");
  assert.ok(u.sidedef.filter((s) => s.sector === 1).every((s) => !s.texturetop), "and no upper closes the step");
  assert.ok(at[0].at.x > 256 && at[0].at.x < 768 && at[0].at.y > 256 && at[0].at.y < 768 && at[0].at.pitch < 0);
  assert.ok(SIDES[0].uzdoom, "UZDoom's fill as the reference");
});

test("the missing-upper template's second map tags the room so its open script can raise the ceiling past the island's", async () => {
  const { buildMissingUpperWad, ROOM_TAG, BOXES } = await import("../scenarios/missingupper.mjs");
  const [, u] = textmaps(buildMissingUpperWad());
  const [room, island] = u.sector;
  assert.equal(room.id, ROOM_TAG);
  assert.ok(room.heightceiling + 192 > island.heightceiling, "a 192 raise takes the room's ceiling past the island's");
  assert.ok(BOXES.MAP02.ceiling, "judged over the island's ceiling as MAP01 is");
});

test("the sky-hole template leaves the yard's north wall bare under a sky, with a lit room behind it that nothing joins", async () => {
  const { buildSkyHoleWad } = await import("../scenarios/skyhole.mjs");
  const [u] = textmaps(buildSkyHoleWad());
  const bare = u.linedef.filter((l) => l.sideback === undefined && !u.sidedef[l.sidefront].texturemiddle);
  assert.equal(bare.length, 1, "one bare one-sided wall");
  assert.equal(u.sector[u.sidedef[bare[0].sidefront].sector].textureceiling, "F_SKY1");
  assert.ok(u.linedef.every((l) => !l.twosided), "nothing joins the room behind it");
});

test("the sky-hole template's pillar maps keep the field beyond the bare wall in the yard's own sector, one with a skybox and one without", async () => {
  const { buildSkyHoleWad } = await import("../scenarios/skyhole.mjs");
  const [, portal, dome] = textmaps(buildSkyHoleWad());
  for (const u of [portal, dome]) {
    assert.equal(u.sector.length - (u === portal ? 1 : 0), 1, "the yard, the corridor and the field are one sector");
    const bare = u.linedef.filter((l) => !u.sidedef[l.sidefront].texturemiddle);
    assert.equal(bare.length, 1, "one bare one-sided wall");
    const pillar = u.thing.find((t) => t.type === THING.TechPillar);
    assert.ok(pillar && pillar.y > u.vertex[bare[0].v1].y, "the pillar stands beyond the bare wall");
  }
  assert.ok(portal.thing.some((t) => t.type === THING.SkyViewpoint));
  assert.ok(!dome.thing.some((t) => t.type === THING.SkyViewpoint));
});

test("the camera-texture template declares a wide camera texture fitted smaller, shows it on the screen wall and aims a tagged camera at it from an OPEN script", async () => {
  const { buildCameraTexWad } = await import("../scenarios/cameratex.mjs");
  const lumps = lumpsOf(buildCameraTexWad());
  const animdefs = lumps.find((l) => l.name === "ANIMDEFS").text;
  const [, w, h, fw, fh] = animdefs.match(/cameratexture FUACAM (\d+) (\d+) fit (\d+) (\d+)/).map(Number);
  assert.ok(w > h && fw < w, "wider than tall, fitted smaller than its pixels");
  assert.equal(fw / fh, w / h);
  const [u] = textmaps(buildCameraTexWad());
  assert.equal(u.sidedef.filter((s) => s.texturemiddle === "FUACAM").length, 1);
  const camera = u.thing.find((t) => t.type === 9001);
  const behavior = readWad(buildCameraTexWad()).find((l) => l.name === "BEHAVIOR").data;
  const words = [];
  for (let i = 8; i + 4 <= behavior.readInt32LE(4); i += 4) words.push(behavior.readInt32LE(i));
  assert.deepEqual(words.slice(0, 7), [PCD.PUSHNUMBER, camera.id, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 90, PCD.SETCAMERATOTEXTURE]);
});

test("the sprite-slot template stands animated decorations both north and south of the player, so turning round shows frames never drawn", async () => {
  const { buildSpriteSlotsWad, VANTAGES } = await import("../scenarios/spriteslots.mjs");
  const [u] = textmaps(buildSpriteSlotsWad());
  const start = u.thing.find((t) => t.type === 1);
  const decorations = u.thing.filter((t) => t.type !== 1);
  assert.ok(decorations.some((t) => t.y > start.y) && decorations.some((t) => t.y < start.y));
  assert.deepEqual(VANTAGES.map((v) => v.at.angle), [90, 270]);
});

test("the skybox-beyond template puts a tower taller than the skybox area's walls in a sealed room beside it", async () => {
  const { buildSkyboxBeyondWad } = await import("../scenarios/skyboxbeyond.mjs");
  const [u] = textmaps(buildSkyboxBeyondWad());
  const viewpoint = u.thing.find((t) => t.type === THING.SkyViewpoint);
  const tower = u.sector.find((s) => s.heightfloor >= 1000);
  const skyArea = u.sector.find((s) => s.texturefloor === "FLOOR0_1");
  assert.ok(viewpoint && tower && skyArea);
  assert.ok(tower.heightfloor > skyArea.heightceiling, "the tower rises over the skybox walls");
});

test("the transfer-heights template tags its lake from a control sector's Transfer_Heights line, the surface above the lake's own floor", async () => {
  const { buildTransferHeightsWad } = await import("../scenarios/transferheights.mjs");
  const [u] = textmaps(buildTransferHeightsWad());
  const line = u.linedef.find((l) => l.special === SPECIAL.Transfer_Heights);
  const lake = u.sector.find((s) => s.id === line.arg0);
  const control = u.sector[u.sidedef[line.sidefront].sector];
  assert.ok(control.heightfloor > lake.heightfloor);
  assert.ok(control.lightcolor > 0);
});

test("a pk3 reads back as the files it was written from, in order", () => {
  const files = [{ name: "maps/MAP01.wad", data: wad([{ name: "MAP01", data: "" }]) }, { name: "modeldef.txt", data: "Model Pistol { }" },
    { name: "models/empty.kvx", data: "" }];
  const back = readPk3(pk3(files));
  assert.deepEqual(back.map((f) => f.name), files.map((f) => f.name));
  assert.equal(back[1].data.toString("latin1"), "Model Pistol { }");
  assert.equal(back[2].data.length, 0);
  assert.deepEqual(readWad(back[0].data).map((l) => l.name), ["MAP01"]);
});

test("a pk3 that is not one, or whose file was changed, is refused", () => {
  assert.throws(() => readPk3(Buffer.from("PWAD")), /not a pk3/);
  const buf = pk3([{ name: "a.txt", data: "abc" }]);
  buf[30 + "a.txt".length] ^= 1;
  assert.throws(() => readPk3(buf), /a\.txt: CRC mismatch/);
});

test("a deflated pk3 reads back inflated, and a compression method it cannot read is refused by name", () => {
  const files = [{ name: "music/a.wav", data: Buffer.alloc(4096, 0x80) }, { name: "mapinfo.txt", data: "map MAP01 {}" }, { name: "empty", data: "" }];
  const buf = pk3(files, { deflate: true });
  assert.ok(buf.length < 4096, "silence deflates to far less than it holds");
  const back = readPk3(buf);
  assert.deepEqual(back.map((f) => [f.name, f.data.length, f.deflated]), [["music/a.wav", 4096, true], ["mapinfo.txt", 12, true], ["empty", 0, true]]);
  assert.equal(back[1].data.toString("latin1"), "map MAP01 {}");
  assert.equal(readPk3(pk3(files))[0].deflated, undefined);
  const odd = Buffer.from(buf);
  odd.writeUInt16LE(14, odd.readUInt32LE(odd.length - 22 + 16) + 10);
  assert.throws(() => readPk3(odd), /music\/a\.wav: compression method 14, not stored or deflated/);
});

test("the wipe scenario reads fua_wipe_report and fails a wipe never presented, a cut, a wrong start or end, and the old map before the second", async () => {
  const { buildWipeWad, parseWipeReport, wipeFault, judgeWipes } = await import("../scenarios/wipe.mjs");
  assert.ok(buildWipeWad().length > 0);
  assert.equal(parseWipeReport("Unknown command"), null);
  const melt = (span) => ({ frames: 10, span, sinceLast: -1, toBefore: [1, 10, 20, 30, 40, 50, 60, 70, 80, 90], toAfter: [90, 80, 70, 60, 50, 40, 30, 20, 10, 1] });
  const text = "wipes started 2, presented 2\nwipe 1: 3 frames, before to after 50.00, before to the last wipe's after -1.00\n  frame 1: 2.00 from before, 48.00 from after\n  frame 2: 25.00 from before, 25.00 from after\n"
    + "  frame 3: 49.00 from before, 1.00 from after\nwipe 2: 0 frames, before to after 40.00, before to the last wipe's after 3.50\n";
  const r = parseWipeReport(text);
  assert.deepEqual([r.started, r.presented, r.wipes.length], [2, 2, 2]);
  assert.deepEqual(r.wipes[0], { frames: 3, span: 50, sinceLast: -1, toBefore: [2, 25, 49], toAfter: [48, 25, 1] });
  assert.equal(r.wipes[1].sinceLast, 3.5);
  assert.equal(wipeFault(melt(100)), null);
  assert.match(wipeFault({ ...melt(100), frames: 3 }), /3 frames presented/);
  assert.match(wipeFault(melt(2)), /two ends look alike/);
  assert.match(wipeFault({ ...melt(100), toBefore: [60, ...melt(100).toBefore.slice(1)] }), /did not start there/);
  assert.match(wipeFault({ ...melt(100), toAfter: [...melt(100).toAfter.slice(0, 9), 60] }), /did not end there/);
  assert.match(wipeFault({ ...melt(100), toBefore: [1, 1, 1, 1, 1, 99, 99, 99, 99, 99], toAfter: [99, 99, 99, 99, 99, 1, 1, 1, 1, 1] }), /cut rather than melted/);
  const good = { started: 2, presented: 2, wipes: [melt(100), { ...melt(80), sinceLast: 10 }] };
  assert.equal(judgeWipes("x", good).failed, 0);
  assert.match(judgeWipes("x", good).line, /^PASS x: wipe 1 10 frames, wipe 2 10 frames$/);
  assert.match(judgeWipes("x", null).line, /no fua_wipe_report answer/);
  assert.match(judgeWipes("x", { started: 2, presented: 0, wipes: [] }).line, /2 of 2 wipes never reached the screen/);
  assert.match(judgeWipes("x", { started: 1, presented: 1, wipes: [melt(100)] }).line, /1 wipes began/);
  assert.match(judgeWipes("x", { ...good, wipes: [melt(100), { ...melt(80), sinceLast: 70 }] }).line, /the intermission was gone before it began/);
});

test("the wipe scenario's window is small enough that its traced frames outnumber tics, so the intermission's last tic is drawn every run", async () => {
  const { SIZE } = await import("../scenarios/wipe.mjs");
  assert.ok(SIZE[0] * SIZE[1] <= 640 * 400, `${SIZE.join("x")} reads back too slowly to draw each tic`);
});

test("the command-safety template ships a script and both menu kinds trying atexit, and its verdict wants every route refused and writeini beside the config", async () => {
  const { buildCommandSafetyWad, judgeCommandSafetyFrom } = await import("../scenarios/commandsafety.mjs");
  const lumps = readWad(buildCommandSafetyWad());
  const behavior = lumps.find((l) => l.name === "BEHAVIOR").data.toString("latin1");
  const menudef = lumps.find((l) => l.name === "MENUDEF").data.toString("latin1");
  assert.match(behavior, /atexit "echo fua-script-ran"/);
  assert.match(menudef, /SafeCommand "Probe", "atexit \\"echo fua-option-ran\\""/);
  assert.match(menudef, /FreeformMenu "FuaSafetyFree"[\s\S]*Command "atexit \\"echo fua-freeform-ran\\""/);
  const saved = { file: "/cfg/---fua-commandsafety.ini", exists: true };
  assert.equal(judgeCommandSafetyFrom("x", { listed: "Registered atexit commands:\n", refusals: 2, saved }).failed, 0);
  assert.match(judgeCommandSafetyFrom("x", { listed: "echo fua-option-ran\n", refusals: 2, saved }).line, /the option registered an atexit command/);
  assert.match(judgeCommandSafetyFrom("x", { listed: "", refusals: 1, saved }).line, /1 of the 2 menu items were refused/);
  assert.match(judgeCommandSafetyFrom("x", { listed: "", refusals: 2, saved: null }).line, /writeini named no file/);
  assert.match(judgeCommandSafetyFrom("x", { listed: "", refusals: 2, saved: { file: "../fua-commandsafety", exists: true } }).line, /writeini wrote \.\.\/fua-commandsafety/);
  assert.match(judgeCommandSafetyFrom("x", { listed: "", refusals: 2, saved: { ...saved, exists: false } }).line, /which is not there/);
});

test("the upmenu template ships its menus and the script that goes back, and its verdict wants the right menu after every step", async () => {
  const { buildUpMenuWad, judgeUpMenuFrom, openMenu, STEPS, TITLES } = await import("../scenarios/upmenu.mjs");
  const lumps = readWad(buildUpMenuWad());
  const menudef = lumps.find((l) => l.name === "MENUDEF").data.toString("latin1");
  for (const [name, title] of Object.entries(TITLES)) assert.match(menudef, new RegExp(`Menu "${name}"[^"]*"${title}"`));
  assert.match(menudef, /^\tCommand "Back", "upmenu"[\s\S]*SafeCommand "Back", "prevmenu"[\s\S]*\t\tCommand "upmenu"/m);
  assert.match(lumps.find((l) => l.name === "BEHAVIOR").data.toString("latin1"), /openmenu FuaUpRoot\0openmenu FuaUpKeys\0upmenu\0/);
  assert.equal(openMenu([{ text: "UP ROOT" }, { text: "Next" }]), "UP ROOT");
  assert.equal(openMenu([{ text: "text 505 102 270 UP ROOT" }]), "none");
  const right = STEPS.map(([, , want]) => want);
  assert.equal(judgeUpMenuFrom("x", right, true).failed, 0);
  assert.match(judgeUpMenuFrom("x", right.with(7, "UP ROOT"), true).line, /upmenu on the last menu left UP ROOT, not none/);
  assert.match(judgeUpMenuFrom("x", right, false).line, /stayed paused/);
});

test("the slider-mouse-step template gives its sliders their lines, and its verdict wants each slider's own steps and both its ends", async () => {
  const { buildMouseStepWad, judgeMouseStepFrom, sliderProblems, SLIDERS } = await import("../scenarios/slidermousestep.mjs");
  const lumps = readWad(buildMouseStepWad());
  const menudef = lumps.find((l) => l.name === "MENUDEF").data.toString("latin1"), cvarinfo = lumps.find((l) => l.name === "CVARINFO").data.toString("latin1");
  assert.match(menudef, /IfOption\(zxotherport\)\n\t\{\n\t\tzx_NoSuchKeyword 1/);
  assert.match(menudef, /"zx_ms_plain", 0, 1, 0.05, 3\n\tSlider "Halved", "zx_ms_halved", 0, 1, 0.05, 3\n\tIfOption\(fua\)\n\t\{\n\t\tfua_MouseStep 0.025\n/);
  assert.match(menudef, /CVar "zx_ms_ffine"\n\t\tRange 0, 1, 0.25\n\t\}\n\tfua_MouseStep 0.125\n/);
  assert.match(menudef, /CVar "zx_ms_fzero"[^}]*\}\n\tfua_MouseStep 0\n/);
  assert.match(cvarinfo, /^user float zx_ms_plain = 1;$/m);
  assert.match(cvarinfo, /^user int zx_ms_whole = 100;$/m);
  const at = (s) => ({ clicked: s.mouse ? [s.min, s.min < s.mouse ? s.mouse : 2 * s.mouse, s.max] : [0.11, 0.33, 0.77], low: s.min, high: s.max, from: s.min, to: s.min + s.step });
  const right = SLIDERS.map(at), [plain, halved] = SLIDERS;
  assert.equal(judgeMouseStepFrom("x", right).failed, 0);
  assert.match(judgeMouseStepFrom("x", right.with(2, null)).line, /^FAIL x: Coarse was not on screen$/);
  assert.match(sliderProblems(halved, { ...right[1], clicked: [0.1, 0.13, 0.2] })[0], /Halved was dragged to 0.13, off its step of 0.025/);
  assert.match(sliderProblems(halved, { ...right[1], clicked: [0.1] })[0], /took only 1 values/);
  assert.match(sliderProblems(halved, { ...right[1], high: 0.975 })[0], /from 0 to 0.975, not 0 to 1/);
  assert.match(sliderProblems(halved, { ...right[1], to: 0.025 })[0], /arrow key moved it by 0.0250, not 0.05/);
  assert.match(sliderProblems(plain, { ...right[0], clicked: [0.1, 0.15, 0.2] })[0], /Plain landed only on its keyboard step/);
});

test("the property-constants template writes its integer properties with constants and a flag line after them, and judges by its markers", async () => {
  const { buildPropertyConstantsWad, propertyConstantsDecorate, judgePropertyConstantsFrom, PROPS, PASS, FAIL } = await import("../scenarios/propertyconstants.mjs");
  const lumps = readWad(buildPropertyConstantsWad());
  assert.equal(lumps.find((l) => l.name === "DECORATE").data.toString(), propertyConstantsDecorate());
  const dec = propertyConstantsDecorate();
  for (const p of PROPS) assert.match(dec, new RegExp(`\\t${p.name} ${p.text.replace(/[()|]/g, "\\$&")}\\n`));
  assert.match(dec, /ZX_PC_MAGIC \| 1073741824\n\t[^\n]*\n\t[^\n]*\n\t[^\n]*\n\t[^\n]*\n\t-SOLID\n/);
  assert.equal(judgePropertyConstantsFrom("x", ["DoomPlayer", PASS]).failed, 0);
  assert.match(judgePropertyConstantsFrom("x", [PASS]).line, /^PASS x: Stamina 1073741864, Accuracy 98307, Mass 1024, Health 72, Threshold 0 from their constants$/);
  assert.match(judgePropertyConstantsFrom("x", ["DoomPlayer"]).line, /^FAIL x: the check actor reached no verdict/);
  assert.match(judgePropertyConstantsFrom("x", [FAIL]).line, /^FAIL x: 0 passed and 1 failed/);
  assert.equal(judgePropertyConstantsFrom("x", [PASS, PASS]).failed, 1);
});

test("the options-search template judges each menu step it read and the cvar the found row changed", async () => {
  const { buildOptionsSearchWad, judgeOptionsSearchFrom, cvarValue } = await import("../scenarios/optionssearch.mjs");
  assert.ok(readWad(buildOptionsSearchWad()).some((l) => l.name === "MAP01"));
  assert.equal(cvarValue('"am_rotate" is "1"'), "1");
  assert.equal(cvarValue("nothing"), null);
  const good = {
    openedRow: {}, count: 1, submenuRow: null, backQuery: "field of view",
    found: ["OPTIONS", "am_rotate1", "AUTOMAP OPTIONS", "Rotate automap Off"],
    before: "0", after: "1",
    cleared: ["OPTIONS", "Search", "Customize Controls"],
    submenu: ["FIELD OF VIEW", "Field of View 90"],
    back: ["OPTIONS", "field of view2", "FUA OPTIONS", "Field of View", "FIELD OF VIEW", "Field of View 90"],
    controls: ["CUSTOMIZE CONTROLS", "weapnext1", "Weapons", "Next weapon WheelDown"],
  };
  assert.equal(judgeOptionsSearchFrom("x", good).failed, 0);
  const faults = (over) => judgeOptionsSearchFrom("x", { ...good, ...over }).line;
  assert.match(faults({ openedRow: null }), /has no search row/);
  assert.match(faults({ found: ["am_rotate1"] }), /did not find Rotate automap/);
  assert.match(faults({ count: 2 }), /counted 2 found, not 1/);
  assert.match(faults({ found: [...good.found, "Customize Controls"] }), /own rows stayed/);
  assert.match(faults({ after: "0" }), /left am_rotate at 0 \(was 0\)/);
  assert.match(faults({ before: null }), /left am_rotate/);
  assert.match(faults({ cleared: ["Rotate automap Off"] }), /did not bring the Options menu back/);
  assert.match(faults({ submenuRow: {} }), /did not open it/);
  assert.match(faults({ backQuery: undefined }), /did not return to the results/);
  assert.match(faults({ back: ["OPTIONS", "Customize Controls"] }), /did not return to the results/);
  assert.match(faults({ controls: [...good.controls, "Rotate automap Off"] }), /did not keep to its own rows/);
});

test("the options-search template judges a mod's menu with a search box of its own", async () => {
  const { modMenudef, modMenuFaults, MOD_ROWS } = await import("../scenarios/optionssearch.mjs");
  assert.match(modMenudef(), /IfOption\(fua\)\n\t\{\n\t\tfua_Search\n\t\}/);
  const t = (y, text) => ({ x: 100, y, w: 10, text });
  const read = (box, ...texts) => ({ images: [{ x: 10, y: box, name: "FUA_FIND" }], texts });
  const good = {
    opened: read(60, t(20, "First line"), t(40, "Second line"), t(80, "Deeper"), t(100, "Entry 1")),
    scrolled: read(60, t(20, "First line"), t(40, "Second line"), t(200, `Entry ${MOD_ROWS}`)),
    found: ["DEEPER ROWS", "Buried choice Off"], buried: "true", redone: { images: [], texts: [t(40, "New row")] },
  };
  assert.deepEqual(modMenuFaults(good), []);
  const faults = (over) => modMenuFaults({ ...good, ...over }).join("; ");
  assert.match(faults({ opened: read(10, ...good.opened.texts) }), /not between its second line and its first row/);
  assert.match(faults({ scrolled: read(60, t(30, "Second line"), t(200, `Entry ${MOD_ROWS}`)) }), /rows above the box scrolled/);
  assert.match(faults({ scrolled: good.opened }), /did not scroll to the last/);
  assert.match(faults({ found: ["Entry 1"] }), /did not find its submenu's row \(Entry 1\)/);
  assert.match(faults({ buried: "false" }), /left the mod's cvar at false/);
  assert.match(faults({ redone: read(40, t(60, "Old row")) }), /could not be redefined/);
});

test("the options-search template finds the search row and fails a search row or a kept label that moves between keystrokes", async () => {
  const { searchRowOf, stillFaults, judgeOptionsSearchFrom } = await import("../scenarios/optionssearch.mjs");
  const t = (x, y, text) => ({ x, y, w: 10, text });
  const read = (typed, labelX, valueX, rows) => ({ typed, images: [{ x: 10, y: 80, name: "FUA_SLIK" }, { x: labelX, y: 40, name: "FUA_FIND" }],
    texts: [t(500, 10, "OPTIONS"), ...(valueX === null ? [t(labelX + 33, 40, "Search")] : [t(valueX, 40, typed), t(900, 40, "12")]), ...rows] });
  assert.equal(searchRowOf({ texts: [t(1, 1, "nothing")], images: [] }), null);
  const row = searchRowOf(read("ro", 400, 430, [t(380, 80, "Rotate automap")]));
  assert.equal(row.label.x, 400);
  assert.equal(row.value.x, 430);
  assert.equal(row.found, 12);
  const hint = searchRowOf(read("", 400, null, []));
  assert.deepEqual([hint.value, hint.found], [null, null], "the hint is not typed text");
  const still = [[read("", 400, null, [t(300, 80, "Customize Controls")]), read("r", 400, 430, [t(380, 80, "Rotate automap")]),
    read("ro", 400, 430, [t(380, 80, "Rotate automap"), t(380, 100, "Rotate more")]), read("rot", 400, 430, [t(380, 90, "Rotate automap")])]];
  assert.deepEqual(stillFaults(still), []);
  const moved = (i, r) => { const runs = [still[0].slice()]; runs[0][i] = r; return stillFaults(runs).join("; "); };
  assert.match(moved(2, read("ro", 410, 440, [t(380, 80, "Rotate automap")])), /the search box moved from 400,40 to 410,40 after "ro"/);
  assert.match(moved(2, read("ro", 400, 450, [t(380, 80, "Rotate automap")])), /the typed text moved from x 430 to 450 after "ro"/);
  assert.match(moved(3, read("rot", 400, 430, [t(420, 90, "Rotate automap")])), /1 lines moved sideways after "rot" \("Rotate automap" 380->420\)/);
  assert.match(moved(2, { typed: "ro", texts: [], images: [] }), /no search row after "ro"/);
  assert.match(stillFaults([[still[0][0], read("r", 400, 430, [t(380, 80, "Customize Controls")])]]).join(), /1 lines moved sideways after "r" \("Customize Controls" 300->380\)/, "a row kept from the menu to its first results is judged too");
  assert.deepEqual(stillFaults([[...still[0], read("rota", 400, 430, [t(1, 90, "On"), t(2, 95, "On")])]]), [], "texts drawn twice are not compared");
  const valued = (typed, label, x) => read(typed, 400, 430, [t(x, 80, label), t(x + 100, 80, "Default")]);
  assert.deepEqual(stillFaults([[still[0][0], valued("s", "Cursor", 300), valued("so", "Chat sound", 360)]]), [], "one value in two different rows is not paired");
  assert.match(stillFaults([[still[0][0], valued("s", "Chat sound", 300), valued("so", "Chat sound", 360)]]).join(), /"Chat sound \| Default" 300->360/);
  assert.deepEqual(stillFaults([[still[0][0], read("s", 400, 430, [t(300, 80, "Bar"), t(500, 80, "      ")]), read("so", 400, 430, [t(300, 80, "Bar"), t(560, 80, "      ")])]]), [], "blank texts such as a slider track are left out");
  assert.match(judgeOptionsSearchFrom("x", { found: [], cleared: [], submenu: [], back: [], controls: [], before: null, after: null, still: [[still[0][0], read("r", 420, 430, [])]] }).line, /^FAIL x: the search box moved/);
});

test("the option-widgets template reads the long menu's rows and names each reading that is off", async () => {
  const { buildOptionWidgetsWad, menudef, rowsOf, spanOf, faultsOf, judgeOptionWidgetsFrom, sliderColours, colourBars, colourFaults, boxWidth, KNOB } = await import("../scenarios/optionwidgets.mjs");
  assert.ok(readWad(buildOptionWidgetsWad()).some((l) => l.name === "CVARINFO"));
  assert.equal(menudef().match(/\tCommand "Row \d\d"/g).length, 60);
  const t = (y, text) => ({ x: 1, y, w: 10, text });
  const rows = rowsOf([t(30, "Row 05"), t(10, "LONG"), t(20, "Row 04"), t(40, "Rows")]);
  assert.deepEqual(rows.map((r) => [r.n, r.y]), [[4, 20], [5, 30]]);
  assert.deepEqual(spanOf(rows), [4, 5]);
  assert.deepEqual(spanOf([]), [NaN, NaN]);
  assert.deepEqual(faultsOf([["a", 1, 1], ["b", "red", /^r/], ["c", 2, (v) => v > 1]]), []);
  assert.deepEqual(faultsOf([["a", 1, 2], ["b", "red", /^b/], ["c", 2, (v) => v > 2]]), ["a: 1, not 2", 'b: "red", not /^b/', "c: 2"]);
  const img = { w: 8, h: 20, data: Buffer.alloc(8 * 20 * 3, 30), channels: 3 };
  img.data.set(KNOB, (5 * 8 + 6) * 3);
  img.data.set([20, 120, 20], (5 * 8 + 5) * 3);
  img.data.set([20, 120, 20], (5 * 8 + 1) * 3);
  assert.deepEqual(sliderColours(img, { x: 1, w: 2, y: 2 }), { knob: 1, green: 1 });
  const wide = { w: 100, h: 30, data: Buffer.alloc(100 * 30 * 3), channels: 3 }, colour = [0, 255, 128];
  const images = colour.flatMap((v, i) => {
    for (const [x, part] of [[6, 0], [93, 255]]) wide.data.set(colour.map((c, k) => (k === i ? part : c)), ((i * 9 + 2) * 100 + x) * 3);
    return [{ name: "fua_colb", x: 4, y: i * 9 }, { name: i ? "fua_colk" : "FUA_COLC", x: 4 + Math.round((v / 255) * 85), y: i * 9 }];
  });
  wide.data.set([9, 10, 14], (19 * 100 + 14) * 3);
  const bars = colourBars(wide, images.reverse());
  assert.deepEqual(bars.map((b) => b.under), [0, 85, 43]);
  assert.equal(colourFaults(bars, colour), "");
  assert.equal(colourFaults(bars, [0, 255, 0]), "bar 0 shows 0,255,128, not 0,255,0, bar 0 shows 255,255,128, not 255,255,0, bar 1 shows 0,0,128, not 0,0,0, bar 1 shows 0,255,128, not 0,255,0, bar 2's knob is 43 along");
  assert.equal(colourFaults(colourBars(wide, []), colour), "0 colour bars");
  assert.equal(boxWidth([{ name: "FUA_BOXR", x: 90 }, { name: "FUA_BOXR", x: 30 }, { name: "FUA_BOXR", x: 90 }, { name: "FUA_BOXR", x: 2 }, { name: "fua_boxt", x: 0 }], "fua_boxr", 3), 27);
  assert.match(colourFaults(colourBars(wide, images.filter((i) => i.name === "fua_colb")), colour), /knob is NaN along/);
  assert.match(judgeOptionWidgetsFrom("x", [["a", 1, 1]]).line, /^PASS x: 1 readings/);
  assert.deepEqual(judgeOptionWidgetsFrom("x", [["a", 1, 2]]), { line: "FAIL x: a: 1, not 2", failed: 1 });
});

test("the translation-change template recolours its tagged pillar from MAP01's start and redefines the colours only when puked, MAP02 starting in them", async () => {
  const { buildTranslationChangeWad, GREEN, RED } = await import("../scenarios/translationchange.mjs");
  const buf = buildTranslationChangeWad();
  const maps = textmaps(buf);
  assert.equal(maps.length, 2);
  for (const u of maps) assert.ok(u.thing.some((t) => t.type === THING.TechPillar && t.id > 0));
  const words = (b) => { const out = []; for (let i = 8; i + 4 <= b.readInt32LE(4); i += 4) out.push(b.readInt32LE(i)); return out; };
  const [first, second] = readWad(buf).filter((l) => l.name === "BEHAVIOR").map((l) => words(l.data));
  const range = (r) => [PCD.PUSHNUMBER, r[0], PCD.PUSHNUMBER, r[1], PCD.PUSHNUMBER, r[2], PCD.PUSHNUMBER, r[3], PCD.TRANSLATIONRANGE1];
  const at = (ws, seq) => ws.findIndex((_, i) => seq.every((w, k) => ws[i + k] === w));
  assert.ok(at(first, range(GREEN[0])) >= 0 && at(first, range(RED[0])) > at(first, range(GREEN[0])), "MAP01 green, then red in the closed script");
  assert.ok(at(first, [PCD.LSPEC1 + 1, SPECIAL.Thing_SetTranslation]) >= 0);
  assert.ok(at(second, range(RED[0])) >= 0 && at(second, range(GREEN[0])) < 0, "MAP02 red from its start");
});

test("the premultiplied-blend template puts an additive and a translucent column and pane in MAP01, and MAP02 has both columns translucent", async () => {
  const { buildPremulBlendWad, ADD_EDNUM, TRANS_EDNUM, SIDES, BOXES } = await import("../scenarios/premulblend.mjs");
  const buf = buildPremulBlendWad();
  const decorate = readWad(buf).find((l) => l.name === "DECORATE").data.toString("latin1");
  assert.match(decorate, new RegExp(`ZXPremulAdd : ShortGreenColumn ${ADD_EDNUM}\\n\\{\\n  RenderStyle Add\\n  Alpha 0.6`));
  assert.match(decorate, new RegExp(`ZXPremulTrans : ShortGreenColumn ${TRANS_EDNUM}\\n\\{\\n  RenderStyle Translucent\\n  Alpha 0.6`));
  const [scene, oracle] = textmaps(buf);
  const columns = (u) => u.thing.filter((t) => t.type >= ADD_EDNUM).map((t) => t.type);
  assert.deepEqual(columns(scene), [ADD_EDNUM, TRANS_EDNUM]);
  assert.deepEqual(columns(oracle), [TRANS_EDNUM, TRANS_EDNUM]);
  const panes = scene.linedef.filter((l) => l.alpha === 0.5).map((l) => l.renderstyle);
  assert.deepEqual(panes, ["add", "translucent"]);
  // [Doruk-Aksoy] Off against on holds everything to a ceiling, and the additive column against MAP02's translucent one to a floor.
  assert.deepEqual(SIDES.map((s) => s.cvars.fua_dg_premulblend), [0, 1, 1]);
  assert.deepEqual(SIDES[2].commands, ["map MAP02"]);
  const { scene: all, addcol, transcol, addpane, transpane, apart } = BOXES.MAP01;
  for (const b of [all, addcol, transcol, addpane, transpane]) assert.deepEqual([b.pair, b.floor], [["off", "on"], undefined]);
  assert.deepEqual([apart.pair, apart.box, apart.ceiling], [["on", "trans"], addcol.box, undefined]);
});

test("the slot-recycle template gives every pillar a class and translation of its own, more of them than 128 slots, 40 to a room", async () => {
  const { buildSlotRecycleWad, ROOMS, PER_ROOM, FIRST_EDNUM, judgeSlotRecycle, SLOT_LINE } = await import("../scenarios/slotrecycle.mjs");
  const buf = buildSlotRecycleWad();
  const decorate = readWad(buf).find((l) => l.name === "DECORATE").data.toString("latin1");
  const translations = [...decorate.matchAll(/Translation "([^"]+)"/g)].map((m) => m[1]);
  assert.equal(translations.length, ROOMS * PER_ROOM);
  assert.equal(new Set(translations).size, translations.length, "every pillar's palette is its own");
  assert.ok(ROOMS * PER_ROOM > 128 && PER_ROOM < 128);
  const [u] = textmaps(buf);
  const pillars = u.thing.filter((t) => t.type >= FIRST_EDNUM);
  assert.equal(new Set(pillars.map((t) => t.type)).size, ROOMS * PER_ROOM);
  // [Doruk-Aksoy] The verdict wants the table line, recycling, bindless on and every visit alike.
  const line = "material slots: 128 of 128 in the table, 4 pinned, 118 recycled since load, bindless on, past the fill (0 since load)";
  assert.match(line, SLOT_LINE);
  // [Doruk-Aksoy] At the cut the overflowed table draws without the array, and its shaders lack it.
  const cut = "material slots: 128 of 128 in the table, 4 pinned, 0 recycled since load, bindless off, scene array off";
  assert.equal(judgeSlotRecycle("t", { stats: line, cut, diffs: [{ visit: 0, room: 0, diff: 0 }] }).failed, 0);
  assert.match(judgeSlotRecycle("t", { stats: line, cut: cut.replace("array off", "array on"), diffs: [] }).line, /still carry the material array/);
  assert.match(judgeSlotRecycle("t", { stats: line, cut: cut.replace("bindless off", "bindless on"), diffs: [] }).line, /no overflow was drawn/);
  assert.match(judgeSlotRecycle("t", { stats: line, cut: "bindless off, past the fill (0 since load)", diffs: [] }).line, /names no scene array/);
  assert.match(judgeSlotRecycle("t", { stats: line, diffs: [] }).line, /names no scene array/);
  assert.equal(judgeSlotRecycle("t", { stats: line.replace("118 recycled", "0 recycled"), cut, diffs: [] }).failed, 1);
  assert.equal(judgeSlotRecycle("t", { stats: line.replace("bindless on", "bindless off"), cut, diffs: [] }).failed, 1);
  assert.equal(judgeSlotRecycle("t", { stats: line.replace("(0 since", "(3 since"), cut, diffs: [] }).failed, 1);
  assert.equal(judgeSlotRecycle("t", { stats: line, cut, diffs: [{ visit: 5, room: 0, diff: 0.5 }] }).failed, 1);
  assert.equal(judgeSlotRecycle("t", { stats: line, cut, diffs: [{ visit: 5, room: 0, diff: null }] }).failed, 1);
  assert.equal(judgeSlotRecycle("t", { stats: "no line", diffs: [] }).failed, 1);
});

// [rc4l] The binary loaders read what UDMF never reaches, such as Hexen's numbering of its lines.
test("a Hexen-format map holds the UdmfMap's geometry, flags and things, reads back through binaryMap, and refuses what it cannot hold", () => {
  const m = new UdmfMap();
  const room = m.room(0, 0, 256, 128, { heightceiling: 128, texturefloor: "FLOOR4_8", lightlevel: 200, id: 9 }, (edge) => ({
    side: { texturemiddle: "STARTAN2" }, line: edge === "east" ? { special: 121, arg0: 5, repeatspecial: true, impact: true } : {} }));
  m.block(64, 32, 128, 96, { heightfloor: 16, heightceiling: 128 }, room);
  m.thing({ x: 32, y: 64, angle: 90, type: 1, id: 4, skill1: false, skill2: false, single: false });
  const lumps = hexenMapLumps("MAP01", m);
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "THINGS", "LINEDEFS", "SIDEDEFS", "VERTEXES", "SEGS", "SSECTORS", "NODES", "SECTORS", "REJECT", "BLOCKMAP", "BEHAVIOR"]);
  assert.equal(lumps.at(-1).data.toString("latin1", 0, 4), "ACS\0");
  const map = binaryMap(new Map(lumps.map((l) => [l.name, Buffer.isBuffer(l.data) ? l.data : Buffer.alloc(0)])));
  assert.equal(map.vertex.length, m.vertices.length);
  assert.deepEqual(map.linedef[2], { v1: m.lines[2].v1, v2: m.lines[2].v2, flags: 0x1 | 0x200 | (3 << 10), special: 121, arg0: 5, arg1: 0, arg2: 0, arg3: 0, arg4: 0, sidefront: 2, sideback: undefined });
  assert.equal(map.linedef[4].flags, 0x4);
  assert.equal(map.linedef[4].sideback, 5);
  assert.deepEqual(map.sidedef[0], { offsetx: 0, offsety: 0, texturetop: "-", texturebottom: "-", texturemiddle: "STARTAN2", sector: 0 });
  assert.deepEqual(map.sector[0], { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "-", lightlevel: 200, special: 0, id: 9 });
  assert.equal(map.sector[1].lightlevel, 160);
  // [rc4l] Hard and nightmare only, co-op and deathmatch, and every class since it names none.
  assert.deepEqual(map.thing[0], { id: 4, x: 32, y: 64, height: 0, angle: 90, type: 1, flags: 0x2 | 0x4 | 0xe0 | 0x200 | 0x400, special: 0, arg0: 0, arg1: 0, arg2: 0, arg3: 0, arg4: 0 });
  m.thing({ x: 0, y: 0, type: 1, class2: true });
  assert.equal(binaryMap(new Map([["BEHAVIOR", Buffer.alloc(0)], ["THINGS", hexenMapLumps("MAP01", m)[1].data]])).thing[1].flags & 0xe0, 0x40);
  m.lines[0].id = 3;
  assert.throws(() => hexenMapLumps("MAP01", m), /cannot hold id/);
  delete m.lines[0].id;
  Object.assign(m.lines[0], { playeruse: true, playercross: true });
  assert.throws(() => hexenMapLumps("MAP01", m), /one activation, not playercross and playeruse/);
});

// [Doruk-Aksoy] Both models have two keyframes, an MD3 and an MD2, each actor's two states drawn as keyframes 0 and 1, and both are placed.
test("the GPU models template animates an MD3 and an MD2 between two keyframes", async () => {
  const { buildGpuModelsPk3, MODELS } = await import("../scenarios/gpumodels.mjs");
  const files = Object.fromEntries(readPk3(buildGpuModelsPk3()).map((f) => [f.name, f.data]));
  assert.equal(files["models/anim.md3"].readInt32LE(76), 2, "the MD3 has two frames");
  assert.equal(files["models/anim.md2"].readInt32LE(4 + 9 * 4), 2, "the MD2 has two frames");
  const modeldef = files["modeldef.txt"].toString("latin1");
  for (const m of MODELS) assert.match(modeldef, new RegExp(`Model ${m.name}\n\{[^}]*FrameIndex BAR1 A 0 0\n  FrameIndex BAR1 B 0 1\n\}`));
  assert.match(files["decorate.txt"].toString("latin1"), /BAR1 A 35\n    BAR1 B 35\n    Loop/);
  const types = [...lumpsOf(files["maps/MAP01.wad"])[1].text.matchAll(/type = (\d+);/g)].map((t) => Number(t[1]));
  for (const m of MODELS) assert.equal(types.filter((t) => t === m.num).length, 1);
});

// [MGOOOOOO] The broken block's coordinate table is all 0, 0 and the whole one's is its corners' own, while the GL commands of both draw the block's own triangles, wound alike.
test("the MD2 GL commands template writes the block's triangles as GL commands, its table broken in one copy", async () => {
  const { buildMd2GlCommandsPk3, TRIS, UVS, BLOCK } = await import("../scenarios/md2glcommands.mjs");
  const filesOf = (broken) => Object.fromEntries(readPk3(buildMd2GlCommandsPk3({ broken })).map((f) => [f.name, f.data]));
  const table = (b) => UVS.map((_, i) => [0, 2].map((c) => b.readInt16LE(b.readInt32LE(4 + 11 * 4) + i * 4 + c)));
  assert.deepEqual(table(filesOf(true)["models/block.md2"]), UVS.map(() => [0, 0]));
  assert.deepEqual(table(filesOf(false)["models/block.md2"]), UVS);
  const b = filesOf(true)["models/block.md2"], tris = [];
  for (let at = b.readInt32LE(4 + 14 * 4), n = b.readInt32LE(at); n !== 0; at += 4 + Math.abs(n) * 12, n = b.readInt32LE(at)) {
    const v = Array.from({ length: Math.abs(n) }, (_, k) => b.readInt32LE(at + 4 + k * 12 + 8));
    for (let k = 0; k + 2 < v.length; k++) tris.push(n < 0 ? [v[0], v[k + 1], v[k + 2]] : k % 2 ? [v[k + 1], v[k], v[k + 2]] : [v[k], v[k + 1], v[k + 2]]);
  }
  const turn = (t) => { const i = t.indexOf(Math.min(...t)); return [...t.slice(i), ...t.slice(0, i)].join(); };
  assert.deepEqual(tris.map(turn).sort(), TRIS.map(turn).sort());
  const files = filesOf(true);
  assert.match(files["modeldef.txt"].toString("latin1"), /Model ZXMd2Block\n\{[^}]*Model 0 "block.md2"/);
  assert.equal([...lumpsOf(files["maps/MAP01.wad"])[1].text.matchAll(/type = (\d+);/g)].filter((t) => Number(t[1]) === BLOCK).length, 1);
});

// [rc4l] Doom format is how MBF21's line flag bits reach the engine, so they are written raw.
test("a Doom-format map holds the UdmfMap's geometry, a line's raw flag bits, special and tag, and Doom's thing flags", () => {
  const m = new UdmfMap();
  m.room(0, 0, 256, 128, { heightceiling: 128, texturefloor: "FLOOR4_8", id: 7 }, (edge) => ({
    side: { texturemiddle: "STARTAN2" }, line: edge === "east" ? { special: 23, tag: 7, doomflags: 0x800 | 0x2000 } : {} }));
  m.thing({ x: 32, y: 64, angle: 90, type: 1, skill1: false, skill2: false, single: false, ambush: true });
  const lumps = doomMapLumps("MAP01", m);
  assert.deepEqual(lumps.map((l) => l.name), ["MAP01", "THINGS", "LINEDEFS", "SIDEDEFS", "VERTEXES", "SEGS", "SSECTORS", "NODES", "SECTORS", "REJECT", "BLOCKMAP"]);
  const map = binaryMap(new Map(lumps.map((l) => [l.name, Buffer.isBuffer(l.data) ? l.data : Buffer.alloc(0)])));
  assert.equal(map.namespace, "doom (binary)");
  const east = m.lines.findIndex((l) => l.special === 23);
  assert.deepEqual(map.linedef[east], { v1: m.lines[east].v1, v2: m.lines[east].v2, flags: 0x1 | 0x800 | 0x2000, special: 23, id: 7, sidefront: east, sideback: undefined });
  assert.equal(map.sector[0].id, 7);
  // [rc4l] Hard and nightmare, ambush, and not in single player.
  assert.deepEqual(map.thing[0], { x: 32, y: 64, angle: 90, type: 1, flags: 0x2 | 0x4 | 0x8 | 0x10 });
  m.thing({ x: 0, y: 0, type: 1 });
  assert.equal(binaryMap(new Map([["THINGS", doomMapLumps("MAP01", m)[1].data]])).thing[1].flags, 0x7);
  m.lines[0].arg0 = 3;
  assert.throws(() => doomMapLumps("MAP01", m), /Doom format cannot hold arg0/);
});

// [MGOOOOOO] Both columns are the one red voxel box, only the second translated, and the texel main read for red (entry 16) is black.
test("the voxel translation template draws two columns as the red voxel box and translates only the second", async () => {
  const { buildVoxelTranslationWad, PLAIN, TRANSLATED } = await import("../scenarios/voxeltranslation.mjs");
  const lumps = readWad(buildVoxelTranslationWad());
  assert.deepEqual(lumps.map((l) => l.name), ["DECORATE", "MAP01", "TEXTMAP", "ENDMAP", "VOXELDEF", "VX_START", "ZXCUBE", "VX_END"]);
  const dec = lumps[0].data.toString("latin1");
  assert.match(dec, new RegExp(`actor ZXVoxelPlain : Column ${PLAIN}\n\\{\n\\}`));
  assert.match(dec, new RegExp(`actor ZXVoxelTranslated : Column ${TRANSLATED}\n\\{\n  Translation "176:191=192:207"\n\\}`));
  assert.match(lumps[4].data.toString("latin1"), /^COLUA = "ZXCUBE"/);
  const palette = lumps[6].data.subarray(lumps[6].data.length - 768);
  assert.deepEqual([...palette.subarray(3, 6)], [63, 0, 0]);
  assert.deepEqual([...palette.subarray(48, 51)], [0, 0, 0]);
  const textmap = lumps[2].data.toString("latin1");
  for (const n of [PLAIN, TRANSLATED]) assert.match(textmap, new RegExp(`type = ${n};`));
});

test("tiles draw lines only where two differ, solid ones as walls facing the open side", () => {
  const m = new UdmfMap(), a = m.sector({}), b = m.sector({});
  // [Doruk-Aksoy] Two tiles of one sector, one of another and a solid one.
  m.tiles([0, 64, 128], [0, 64, 128], (i, j) => (j === 0 ? a : i === 0 ? b : null), { texturemiddle: "STARTAN2" });
  assert.equal(m.lines.filter((l) => l.twosided).length, 1);
  assert.equal(m.lines.length, 9);
  for (const l of m.lines) {
    const [p, q] = [m.vertices[l.v1], m.vertices[l.v2]], mx = (p.x + q.x) / 2 + Math.sign(q.y - p.y), my = (p.y + q.y) / 2 - Math.sign(q.x - p.x);
    assert.equal(m.sides[l.sidefront].sector, my < 64 ? a : b, `${p.x},${p.y} to ${q.x},${q.y}`);
    assert.ok(mx > 0 && mx < 128 && my > 0 && my < 128 && !(mx > 64 && my > 64), "its front is inside");
  }
});

test("pk7 packs the files back to back behind a start header whose sums are right, and names and sizes them", () => {
  const files = [{ name: "iwadinfo.txt", data: "abc" }, { name: "b.wad", data: Buffer.alloc(200, 7) }], buf = pk7(files);
  assert.equal(buf.toString("hex", 0, 8), "377abcaf271c0004");
  const at = Number(buf.readBigUInt64LE(12)), size = Number(buf.readBigUInt64LE(20)), header = buf.subarray(32 + at);
  assert.equal(buf.readUInt32LE(8), zlib.crc32(buf.subarray(12, 32)));
  assert.deepEqual([at, header.length, buf.readUInt32LE(28)], [203, size, zlib.crc32(header)]);
  assert.equal(buf.toString("latin1", 32, 35), "abc");
  assert.ok(header.includes(Buffer.from("iwadinfo.txt\0b.wad\0", "utf16le")));
  assert.ok(header.includes(Buffer.from([0xff, 203, 0, 0, 0, 0, 0, 0, 0])));
  const one = pk7(files.slice(0, 1));
  assert.ok(one.length < 32 + 3 + 80);
});
