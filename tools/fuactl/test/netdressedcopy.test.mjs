// [Kaori-Chani] The dressed copy scenario: its effect class and script, its configs, and the judge
// of each machine's copies' looks.
import test from "node:test";
import assert from "node:assert/strict";
import { ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { FX, COPIES, ROW_Y, DECORATE, STRINGS, SCRIPTS, CONFIGS, buildDressMap, buildDressPk3,
  copyFaults, copiesText, isJudged } from "../scenarios/netdressedcopy.mjs";

// [Kaori-Chani] A row of the effect at a copy's spot holding the given look.
const row = (c, look = c.want, extra = {}) => ({ c: FX, x: c.x, y: ROW_Y, ...look, ...extra });
const rows = () => COPIES.map((c) => row(c));

test("the effect is a standing +NONETID class on zxglow, and a spot stands per copy", () => {
  assert.ok(DECORATE.includes(`Actor ${FX}`));
  for (const flag of ["+NONETID", "+NOINTERACTION", "+NOGRAVITY", 'fua_Material "zxglow"'])
    assert.ok(DECORATE.includes(flag), flag);
  const spots = buildDressMap().things.filter((t) => t.type === THING.MapSpot);
  assert.deepEqual(spots.map((t) => [t.x, t.y, t.id]), COPIES.map((c) => [c.x, ROW_Y, c.spot]));
  const pk3 = buildDressPk3().toString("latin1");
  for (const name of ["decorate.txt", "gldefs.txt", "shaders/"])
    assert.ok(pk3.includes(name), name);
});

test("the script spawns each copy with its tid, dresses two, then takes every tid away", () => {
  const code = SCRIPTS[0].code;
  const at = (seq) => {
    for (let i = 0; i + seq.length <= code.length; ++i)
      if (seq.every((w, k) => code[i + k] === w)) return i;
    return -1;
  };
  const spawns = COPIES.map((c) => at([PCD.PUSHNUMBER, STRINGS.indexOf(FX), PCD.PUSHNUMBER,
    c.spot, PCD.PUSHNUMBER, c.tid]));
  const clears = COPIES.map((c) => at([PCD.PUSHNUMBER, c.tid, PCD.PUSHNUMBER, 0,
    PCD.LSPEC1 + 1, SPECIAL.Thing_ChangeTID]));
  for (const i of [...spawns, ...clears]) assert.ok(i >= 0);
  const dress = at([PCD.PUSHNUMBER, COPIES[0].tid, PCD.PUSHNUMBER, STRINGS.indexOf("zxred")]);
  const tint = at([PCD.PUSHNUMBER, COPIES[1].tid, PCD.PUSHNUMBER, STRINGS.indexOf("tint")]);
  assert.ok(Math.max(...spawns) < dress && dress < tint && tint < Math.min(...clears));
  assert.ok(code.includes(ACSF.SpawnSpotForced));
  assert.equal(code.at(-1), PCD.TERMINATE);
});

test("a machine holding each copy's look passes, a mirror's alike", () => {
  assert.deepEqual(copyFaults(rows()), []);
  assert.deepEqual(copyFaults(COPIES.map((c) => row(c, c.want, { mirror: 1 }))), []);
});

test("a copy arriving plain, a missing copy and a second copy at a spot unlike it fail", () => {
  const plain = COPIES.map((c) => row(c, { mat: "zxglow" }));
  assert.deepEqual(copyFaults(plain), ["its material copy holds zxglow/0, not zxred/0",
    "its uniform copy holds zxglow/0, not zxglow/1"]);
  assert.deepEqual(copyFaults(rows().slice(1)), ["it holds no material copy"]);
  assert.deepEqual(copyFaults([...rows(), row(COPIES[2], { mat: "zxred" }, { mirror: 1 })]),
    ["its plain copy (a mirror) holds zxred/0, not zxglow/0"]);
  assert.deepEqual(copyFaults([{ ...row(COPIES[0]), c: "Other" }, ...rows().slice(1)]),
    ["it holds no material copy"]);
});

test("the line lists each copy's looks, a mirror's marked, and a missing one as -", () => {
  assert.equal(copiesText([row(COPIES[0], COPIES[0].want, { mirror: 1 }), row(COPIES[1])]),
    "material zxred/0m, uniform zxglow/1, plain -");
});

test("levels 2 and 3 are judged, a lower --matrix level recorded", () => {
  assert.deepEqual(CONFIGS.map((c) => [c.name, isJudged(c)]), [["snap3", true]]);
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: "3" } }), true);
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: "2" } }), true);
  assert.equal(isJudged({ serverCvars: { fua_snap_nolegacy: "1" } }), false);
});
