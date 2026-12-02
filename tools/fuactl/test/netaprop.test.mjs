import { test } from "node:test";
import assert from "node:assert/strict";
import { setScript, showScript, reshowScript, buildNetApropPk3, judgeHeld, cvarNames, SHOW_SCRIPT } from "../src/netaprop.mjs";
import { PROPS as THRU, WANT, buildNetThruBitsPk3 } from "../scenarios/netthrubits.mjs";
import { ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";

const PROPS = [{ key: "a", aprop: 44, want: 7, what: "a of", shown: (v) => v }, { key: "b", aprop: 45, want: 9, what: "b of", shown: (v) => v }];

test("each machine is judged on each property", () => {
  assert.deepEqual(judgeHeld(PROPS, { server: { a: 7, b: 9 }, client: { a: 7, b: 9 } }), []);
  assert.deepEqual(judgeHeld(PROPS, { client: { a: 0, b: 9 } }), ["client holds a of 0, not 7"]);
  assert.deepEqual(judgeHeld(PROPS, { joiner: { a: 7 } }), ["joiner holds b of undefined, not 9"]);
});

test("the server sets every property, keeps its own in the server cvars, and has the clients show theirs", () => {
  const words = setScript(PROPS);
  assert.ok(words.includes(7) && words.includes(9));
  assert.equal(words.filter((w, i) => w === ACSF.SetCVar && words[i - 2] === PCD.CALLFUNC).length, 2);
  const exec = [PCD.PUSHNUMBER, SHOW_SCRIPT, PCD.PUSHNUMBER, 0, PCD.LSPEC1 + 1, SPECIAL.ACS_ExecuteAlways];
  for (const script of [setScript(PROPS), reshowScript()]) assert.ok(script.join().includes(exec.join()));
});

test("the clientside script writes one user cvar a property", () => {
  const words = showScript(PROPS);
  assert.equal(words.filter((w, i) => w === ACSF.SetUserCVar && words[i - 2] === PCD.CALLFUNC).length, 2);
  assert.equal(words.at(-1), PCD.TERMINATE);
});

test("the pk3 declares a user and a server cvar a property", () => {
  assert.deepEqual(cvarNames(PROPS), ["zx_a", "zx_b", "zx_a_server", "zx_b_server"]);
  const text = buildNetApropPk3(PROPS).toString("latin1");
  assert.ok(text.includes("user int zx_a = 0;") && text.includes("server int zx_b_server = 0;"));
});

test("netthrubits wants groups 1 and 32 on every machine and names them in hex", () => {
  assert.equal(WANT >>> 0, 0x80000001);
  assert.deepEqual(judgeHeld(THRU, { client: { thrubits: 0 } }), ["client holds the groups 0x0, not 0x80000001"]);
  assert.ok(buildNetThruBitsPk3().toString("latin1").includes("server int zx_thrubits_server"));
});
