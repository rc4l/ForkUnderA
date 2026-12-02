import { test } from "node:test";
import assert from "node:assert/strict";
import { CHECKS, judgeParity, judgeNullDamage, judgeSectorDamage, judgeUzdoom, UZDOOM_CHAIN, sectorHealths, sectorHealthLines, sectorDamageScript, SHARED_STEPS, OURS_STEPS, SET_SECTOR_DAMAGE, parseParity, lineCoord,
  buildScript, buildAcsParityPk3, TERRAIN, judgeTranslations, BARREL_AT, ICE, POOL, STRINGS } from "../scenarios/acsparity.mjs";
import { ACSF, PCD } from "../src/acs.mjs";

const logOf = (values) => `parity ${values.map((v) => (typeof v === "string" ? `<${v}>` : v)).join(" ")}\n`;

test("the log passes with every check's answer and names each wrong one", () => {
  assert.deepEqual(judgeParity(logOf(CHECKS.map((c) => c.want))), []);
  const wrong = CHECKS.map((c) => (c.str ? "x" : 12345));
  assert.equal(judgeParity(logOf(wrong)).length, CHECKS.length);
  assert.match(judgeParity(logOf(wrong))[0], /Floor\(1\.5\) is 12345, not 65536/);
  assert.deepEqual(judgeParity("Unknown function 207"), ["script 1 logged no checks (Unknown function 207)"]);
  assert.deepEqual(judgeParity("parity 1 2"), [`script 1 logged 2 values, not ${CHECKS.length}`]);
});

test("UZDoom is judged by its own Ceil, which adds one to a whole number", () => {
  const uz = CHECKS.map((c) => ("uzdoom" in c ? c.uzdoom : c.want));
  assert.deepEqual(judgeParity(logOf(uz), "uzdoom"), []);
  assert.match(judgeParity(logOf(uz)).join(), /Ceil\(2\.0\) is 196608, not 131072/);
});

test("SetSectorDamage hurts 10 a beat while set, an unknown type alike", () => {
  assert.deepEqual(judgeSectorDamage("sectordamage 90 90", "sectordamage 80 70 70"), []);
  assert.match(judgeSectorDamage("sectordamage 100 100", "sectordamage 80 70 70").join(), /script 3 logged healths 100,100/);
  // [Doruk-Aksoy] An interval of 1 hurt every tic, which the default 32 OURS_STEPS now spells out does not.
  assert.match(judgeSectorDamage("sectordamage 90 90", "sectordamage 0 0 0").join(), /script 4 logged healths 0,0,0, not 80,70,70/);
  assert.match(judgeSectorDamage("", "").join(), /script 3 logged healths null.*script 4 logged healths null/);
  assert.deepEqual(sectorHealths("x sectordamage 1 -2"), [1, -2]);
  assert.deepEqual(sectorHealthLines("sectordamage 90 90\nsectordamage 80 70 70"), [[90, 90], [80, 70, 70]]);
  assert.equal(SET_SECTOR_DAMAGE, 94);
  assert.deepEqual(OURS_STEPS[0].slice(3), [32, 0]);
  const words = sectorDamageScript(SHARED_STEPS).words();
  assert.ok(words.includes(PCD.IFGOTO) && words.includes(SET_SECTOR_DAMAGE) && words.at(-1) === PCD.TERMINATE);
});

test("strings parse without their brackets, an empty one too", () => {
  assert.deepEqual(parseParity("parity 1 <Solid> <> -2"), [1, "Solid", "", -2]);
  assert.equal(parseParity("nothing here"), null);
});

test("DamageActor on a missing tid must give -1", () => {
  assert.deepEqual(judgeNullDamage("damagenull -1"), []);
  assert.deepEqual(judgeNullDamage("damagenull 0"), ["DamageActor on a missing tid gave 0, not -1"]);
  assert.match(judgeNullDamage("").join(), /script 2 logged nothing/);
});

test("line points follow UZDoom's normal and round half to even", () => {
  assert.equal(lineCoord(0, [512, 0], [0, 0], 16384, 0), 384 * 65536);
  assert.equal(lineCoord(1, [512, 0], [0, 0], 32768, 16 * 65536), 16 * 65536);
  assert.equal(lineCoord(0, [0, 0], [0, 0], 32768, 65536), 0);
  assert.equal(lineCoord(0, [0, 0], [1, 0], 5, 0), 5);
  assert.equal(lineCoord(0, [0, 0], [0.5, 0], 5, 0), 2);
  assert.equal(lineCoord(0, [0, 0], [0.5, 0], 3, 0), 2);
});

test("the script runs the named script through StrArg before it prints", () => {
  const words = buildScript();
  assert.deepEqual(words.slice(0, 5), [PCD.PUSHNUMBER, 4, PCD.CALLFUNC, 1, ACSF.StrArg]);
  assert.ok(words.indexOf(PCD.BEGINPRINT) > words.indexOf(PCD.DELAYDIRECT));
});

test("the pk3 holds the map, its named script and the terrain", () => {
  const text = buildAcsParityPk3().toString("latin1");
  assert.ok(text.includes("maps/MAP01.wad") && text.includes("terrain.txt") && text.includes("zxstrarg"));
  assert.match(TERRAIN, /floor CEIL3_5 ZxMud/);
});

test("UZDoom's acsparity log passes with UZDoom's answers and the healths ours logs", () => {
  const values = CHECKS.map((c) => ("uzdoom" in c ? c.uzdoom : c.want));
  const log = `parity ${values.map((v) => (typeof v === "string" ? `<${v}>` : v)).join(" ")}\nsectordamage 90 90\nsectordamage 80 70 70\n`;
  assert.deepEqual(judgeUzdoom(log), []);
  assert.match(judgeUzdoom(log.replace("sectordamage 90 90", "sectordamage 100 100")).join(), /healths 100,100, not 90,90/);
  assert.match(judgeUzdoom(log.replace("sectordamage 80 70 70", "sectordamage 80 60 60")).join(), /script 4 logged healths 80,60,60, not 80,70,70/);
  assert.match(judgeUzdoom("").join(), /script 1 logged no checks/);
  assert.doesNotMatch(UZDOOM_CHAIN, /puke 2/);
  assert.match(UZDOOM_CHAIN, /puke 3;.*puke 4;/);
});

test("SetTranslation's barrels are found where they stand, far and mud on Ice and wet given back its class's", () => {
  const rows = (far, mud, wet) => [{ x: BARREL_AT.far[0], y: BARREL_AT.far[1], tr: far }, { x: BARREL_AT.mud[0], y: BARREL_AT.mud[1], tr: mud },
    { x: BARREL_AT.wet[0], y: BARREL_AT.wet[1], tr: wet }];
  assert.equal(ICE, 196615);
  assert.deepEqual(judgeTranslations(rows(ICE, ICE, 0)), []);
  assert.match(judgeTranslations(rows(ICE, 0, 0)).join(), /mud barrel's translation is 0, not 196615/);
  assert.match(judgeTranslations(rows(ICE, ICE, ICE)).join(), /wet barrel's translation is 196615, not 0/);
  assert.deepEqual(judgeTranslations([]), ["no far barrel in world.actors", "no mud barrel in world.actors", "no wet barrel in world.actors"]);
  assert.equal(judgeTranslations(undefined).length, 3);
});

test("the wet barrel stands in the pool, out of the proximity checks' 300-unit reach of the player", () => {
  const [x, y] = BARREL_AT.wet;
  assert.ok(x > POOL.x0 && x < POOL.x1 && y > POOL.y0 && y < POOL.y1);
  assert.ok(Math.hypot(x - 256, y - 64) > 300);
  assert.ok(STRINGS.includes("") && STRINGS.includes("Ice"));
});
