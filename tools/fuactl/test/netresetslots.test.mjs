// [Kaori-Chani] The reset-slots scenario: its actors, scripts and cvars, and the judges of a
// client's handles and tints.
import test from "node:test";
import assert from "node:assert/strict";
import { SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { refOf } from "../scenarios/acshandles.mjs";
import { STRINGS, A_TID, B_TID, GLOW, DECORATE, GLDEFS, SCRIPTS, CONFIGS, OPEN_SCRIPT,
  CLIENT_SCRIPT, buildResetSlotsMap, buildResetSlotsPk3, handleFaults, tintFaults }
  from "../scenarios/netresetslots.mjs";

test("two untouched glowing actors, the server's scripts and the clientside one", () => {
  assert.ok(DECORATE.includes(`Actor ZxSlotGlow ${GLOW}`) && DECORATE.includes("BON1 A -1"));
  assert.match(GLDEFS, /fua_Material "zxslot" .*fua_Uniform vec3 tint = 1\.0 0\.0 0\.0/);
  const things = buildResetSlotsMap().things;
  for (const tid of [A_TID, B_TID]) assert.ok(things.some((t) => t.type === GLOW && t.id === tid));
  assert.equal(SCRIPTS.find((s) => s.number === OPEN_SCRIPT).type, SCRIPT.OPEN);
  const client = SCRIPTS.find((s) => s.number === CLIENT_SCRIPT);
  assert.equal(client.flags, SCRIPTF.CLIENTSIDE);
  assert.equal(client.args, 2);
  // [Kaori-Chani] A step's handle cvar is its own index, its tid cvar 3 on.
  for (const step of [1, 2, 3]) {
    assert.equal(STRINGS[step], `zx_h${step}`);
    assert.equal(STRINGS[step + 3], `zx_t${step}`);
  }
  const text = buildResetSlotsPk3().toString("latin1");
  for (const lump of ["decorate.txt", "gldefs.txt", "shaders/acs/slot.fp", "cvarinfo.txt"])
    assert.ok(text.includes(lump), lump);
});

test("the configs are survival at levels 2 and 3, resetting ACS globals at a map reset", () => {
  assert.deepEqual(CONFIGS.map((c) => c.name), ["snap", "snap3"]);
  for (const c of CONFIGS) {
    assert.equal(c.serverCvars.survival, 1);
    assert.equal(c.serverCvars.compat_resetglobalvarsonmapreset, 1);
  }
  assert.equal(CONFIGS[0].serverCvars.fua_snap_nolegacy, 2);
  assert.equal(CONFIGS[1].serverCvars.fua_snap_nolegacy, 3);
});

test("handleFaults wants the first actor's handle after the reset to be its own", () => {
  const good = { t1: A_TID, h2: refOf(1, 1), t2: B_TID, h3: refOf(2, 1), t3: A_TID };
  assert.deepEqual(handleFaults(good), []);
  assert.deepEqual(handleFaults({ ...good, h3: good.h2, t3: B_TID }),
    [`after the reset its handle to tid ${A_TID} was ${good.h2}, tid ${B_TID}'s`]);
  assert.deepEqual(handleFaults({ ...good, h3: 0, t3: 0 }),
    [`after the reset its handle 0 to tid ${A_TID} named tid 0`]);
  assert.deepEqual(handleFaults({ ...good, t1: 0 }),
    [`before the reset its handle to tid ${A_TID} named tid 0`]);
});

test("tintFaults wants each actor's tint as the server lists it", () => {
  const listed = (a, b) => ({ [`tid${A_TID}`]: { uniforms: { tint: a } },
    [`tid${B_TID}`]: { uniforms: { tint: b } } });
  const server = listed([0, 1, 0], [0, 0, 1]);
  assert.deepEqual(tintFaults(listed([0, 1, 0], [0, 0, 1]), server), []);
  assert.deepEqual(tintFaults(listed([0, 0, 1], [0, 0, 1]), server),
    [`tid ${A_TID}'s tint is 0,0,1, not the server's 0,1,0`]);
  assert.deepEqual(tintFaults({}, server), [
    `tid ${A_TID}'s tint is unlisted, not the server's 0,1,0`,
    `tid ${B_TID}'s tint is unlisted, not the server's 0,0,1`]);
  assert.deepEqual(tintFaults(server, {}), [`the server lists no tint for tid ${A_TID}`,
    `the server lists no tint for tid ${B_TID}`]);
});
