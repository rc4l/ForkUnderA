// [Doruk-Aksoy] netzmapinfo's own judgement, with no engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import { REFUSAL, buildLumpWad, buildZMapInfoWad, judgeNetplay, judgeOutcome, zmapinfo } from "../scenarios/netzmapinfo.mjs";

const SERVER_FILE = "server.wad";
const setOf = (playing) => ({ clients: [{ player: 0 }], server: { c: { rpc: async () => ({ clients: playing ? [{ player: 0, spawned: true, state: "spawned", spectating: false }] : [] }) } } });

// [Doruk-Aksoy] A server that refuses the clients whose files hold a ZMAPINFO other than its own when `checks`, with every file it was asked about.
function fakes(checks, joins = true) {
  const written = {}, asked = [];
  return {
    written, asked,
    deps: {
      write: (name, data) => { written[name] = data; return name; },
      refuse: async (_set, refusal, { files }) => { asked.push({ refusal, files }); return checks ? 1 : 0; },
      join: async (_set, { files }) => { asked.push({ files }); if (!joins) throw new Error("refused too"); },
    },
  };
}

test("the two map files differ by their ZMAPINFO alone", () => {
  const a = buildZMapInfoWad(800).toString("latin1"), b = buildZMapInfoWad(400).toString("latin1");
  assert.notEqual(a, b);
  assert.equal(a.replace(zmapinfo(800), ""), b.replace(zmapinfo(400), ""));
  assert.ok(buildLumpWad("ZMAPINFO", "x").toString("latin1").includes("ZMAPINFO"));
});

test("an outcome other than the wanted one fails and says both", () => {
  assert.deepEqual(judgeOutcome("L", "a client", "joined", "joined"), { line: "PASS L: a client joined", failed: 0 });
  assert.deepEqual(judgeOutcome("L", "a client", "was not refused", "was refused"), { line: "FAIL L: a client was not refused, wanted was refused", failed: 1 });
});

test("a server that checks ZMAPINFO passes, each client bringing the files it is named for", async () => {
  const f = fakes(true);
  const r = await judgeNetplay(setOf(true), "L", { wadPath: SERVER_FILE }, f.deps);
  assert.equal(r.failed, 0, r.lines.join("\n"));
  assert.deepEqual(f.asked, [
    { refusal: REFUSAL, files: ["netzmapinfo-edited"] },
    { refusal: REFUSAL, files: [SERVER_FILE, "netzmapinfo-extra"] },
    { files: [SERVER_FILE, "netzmapinfo-harmless"] },
  ]);
});

test("a server that does not check it fails both refusals, and a lost player or control fails too", async () => {
  assert.equal((await judgeNetplay(setOf(true), "L", { wadPath: SERVER_FILE }, fakes(false).deps)).failed, 2);
  const r = await judgeNetplay(setOf(false), "L", { wadPath: SERVER_FILE }, fakes(true, false).deps);
  assert.equal(r.failed, 2);
  assert.match(r.lines.join("\n"), /is gone, wanted is playing[\s\S]*did not join \(refused too\), wanted joined/);
});
