import { test } from "node:test";
import assert from "node:assert/strict";
import { CASES, caseSections, caseArgs, judgeCase } from "../scenarios/configmigrate.mjs";

const byName = Object.fromEntries(CASES.map((c) => [c.name, c]));

test("each case saves its cvar in the game's section with the version it was saved at", () => {
  assert.deepEqual(caseSections(byName["server-before"]), { "Doom.NetServerInfo": { sv_autocompat: "false" }, LastRun: { "Version-fua": 6 } });
  assert.deepEqual(caseSections(byName["single-at"]), { "Doom.LocalServerInfo": { sv_autocompat: "false" }, LastRun: { "Version-fua": 7 } });
});

test("only a server case hosts, quietly, on a port beside the bridge's, a case's own settings after", () => {
  assert.deepEqual(caseArgs(byName["single-before"], 7900), []);
  assert.deepEqual(caseArgs(byName["server-before"], 7900), ["-host", "-port", "7920", "+sv_broadcast", "0", "+sv_fua_serverregistry_announce", "0"]);
  assert.deepEqual(caseArgs(byName["server-command-line"], 7900).slice(-2), ["+sv_autocompat", "0"]);
});

test("a case passes only on its wanted value, naming what was saved", () => {
  const c = byName["server-before"];
  assert.equal(judgeCase(c, "true"), null);
  assert.equal(judgeCase(c, "false"), "server-before: sv_autocompat is false from [Doom.NetServerInfo] false saved at Version-fua 6, want true");
  assert.equal(judgeCase(c, null), "server-before: sv_autocompat never answered");
});

test("every role is checked both before and at the reset's version", () => {
  for (const role of ["single", "server"]) {
    const rows = CASES.filter((c) => c.role === role);
    assert.ok(rows.some((c) => c.want !== c.saved) && rows.some((c) => c.want === c.saved));
  }
});

test("the light mode is checked from a config saved before UZDoom's defaults and one saved at them", () => {
  assert.deepEqual(caseSections(byName["lightmode-before"]), { "Doom.ConsoleVariables": { r_lightmode: "3" }, LastRun: { "Version-fua": 7 } });
  assert.equal(byName["lightmode-at"].want, byName["lightmode-at"].saved);
});
