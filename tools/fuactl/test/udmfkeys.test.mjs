import { test } from "node:test";
import assert from "node:assert/strict";
import { buildMap, buildUdmfKeysPk3, pushScript, MAPS, CHECKS, READ, COUNTER, TID, TAG, PROBE, FLOATER, DECORATE, uzdoomChain, COUNTER_CVAR } from "../scenarios/udmfkeys.mjs";
import { parseUdmf, readPk3 } from "../src/udmf.mjs";
import { judgeCounter } from "../src/template.mjs";
import { ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const thing = (u, id) => u.thing.find((t) => t.id === id);

test("each map is the same level in the zdoom, dsda and eternity namespaces", () => {
  assert.deepEqual(Object.values(MAPS), ["zdoom", "dsda", "eternity"]);
  for (const namespace of Object.values(MAPS)) assert.equal(parseUdmf(buildMap(namespace).textmap()).namespace, namespace);
  assert.deepEqual(readPk3(buildUdmfKeysPk3()).map((f) => f.name),
    ["maps/MAP01.wad", "maps/MAP02.wad", "maps/MAP03.wad", "mapinfo.txt", "cvarinfo.txt", "decorate.txt"]);
});

test("the things carry the keys as floats where a float token is the point", () => {
  const text = buildMap("zdoom").textmap();
  for (const written of ["health = 0.5;", "health = 2.0;", "health = -50.5;", "gravity = 0.0;", "user_count = 7.9;", "user_speed = 1.5;",
    "user_level = 3;", "nocount = true;", "friendlyseeblocks = 20;"]) assert.ok(text.includes(written), written);
  const u = parseUdmf(text);
  assert.equal(thing(u, TID.floater).type, PROBE);
  assert.equal(thing(u, TID.airborne).type, FLOATER);
  assert.ok(thing(u, TID.half).dormant && thing(u, TID.friend).friend);
  assert.equal(u.thing.filter((t) => t.type === 2014 && t.nocount).length, 1);
  assert.match(DECORATE, new RegExp(`actor ZxUdmfProbe ${PROBE}[\\s\\S]*var float user_speed;[\\s\\S]*actor ZxUdmfFloater : ZxUdmfProbe ${FLOATER}`));
});

test("the sectors carry the fractional heights, the ice and the two walking lines", () => {
  const text = buildMap("zdoom").textmap();
  assert.ok(text.includes("heightfloor = 8.5;") && text.includes("heightceiling = 120.25;") && text.includes("frictionfactor = 0.97;"));
  const u = parseUdmf(text);
  const walking = u.linedef.filter((l) => l.walking);
  assert.equal(walking.length, 2);
  for (const l of walking) {
    assert.equal(l.special, SPECIAL.Light_ChangeToValue);
    assert.equal(l.monstercross, true);
    assert.ok([TAG.walkAir, TAG.walkGround].includes(l.arg0));
  }
});

test("the open script pushes the sliders and the crossers east, and the checks read through the right words", () => {
  const words = pushScript();
  for (const tid of [TID.icy, TID.dry, TID.airborne, TID.grounded]) assert.ok(words.some((w, i) => w === tid && words[i - 1] === PCD.PUSHNUMBER));
  assert.equal(words.filter((w) => w === ACSF.SetActorVelocity).length, 4);
  assert.deepEqual(READ.userVar([TID.user, "user_speed"]), [PCD.PUSHNUMBER, TID.user, PCD.PUSHNUMBER, 3, PCD.CALLFUNC, 2, ACSF.GetUserVariable]);
  assert.deepEqual(READ.iceLead(100).slice(-3), [PCD.PUSHNUMBER, 100 * 65536, PCD.GT]);
  assert.match(judgeCounter("MAP01", `"zx_udmfkeys_wrong" is "3"`, COUNTER).line, /: health 0\.5 halves a zombie's 20$/);
  assert.equal(CHECKS.length, 16);
  assert.match(uzdoomChain(), new RegExp(`^wait 35;puke 1;wait \\d+;${COUNTER_CVAR};quit$`));
});
