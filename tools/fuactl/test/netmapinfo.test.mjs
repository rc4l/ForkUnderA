// [Doruk-Aksoy] netmapinfo's own judgement, with no engine.
import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { CASES, CONFIGS, REFUSAL, buildMapInfoWad, judgeNetplay, judgeOutcome, withLump } from "../scenarios/netmapinfo.mjs";
import { wad } from "../src/udmf.mjs";
import { tempDir } from "../src/tempdir.mjs";

const SERVER_FILE = "server.wad";
const setOf = (playing = true) => ({ iwad: "stock.wad", clients: [{ player: 0 }], server: { c: { rpc: async () => ({ clients: playing ? [{ player: 0, state: "spawned", spectating: false }] : [] }) } } });
const configOf = (name) => CONFIGS.find((c) => c.name === name);

// [Doruk-Aksoy] A wad's lumps by name, read from its directory.
function lumpsOf(file) {
  const count = file.readInt32LE(4), at = file.readInt32LE(8), out = {};
  for (let i = 0; i < count; i++) {
    const e = at + 16 * i, start = file.readInt32LE(e);
    out[file.toString("latin1", e + 8, e + 16).replace(/\0+$/, "")] = file.toString("latin1", start, start + file.readInt32LE(e + 4));
  }
  return out;
}

// [Doruk-Aksoy] A server that compares the case's lump or not, with every join it was asked for.
function fakes({ refuses = true, joins = true } = {}) {
  const asked = [], written = {};
  return {
    asked, written,
    deps: {
      write: (name, data) => { written[name] = data; return name; },
      editIwad: (iwad, name) => `${iwad}+${name}`,
      refuse: async (_set, refusal, { files }) => { asked.push({ refusal, files }); return refuses ? 1 : 0; },
      join: async (set, { files }) => { asked.push({ iwad: set.iwad, files }); if (!joins) throw new Error("refused too"); },
    },
  };
}

test("each case's two map files differ by its lump alone, and the include's ZMAPINFO names it", () => {
  for (const c of Object.values(CASES)) {
    const a = lumpsOf(buildMapInfoWad(c, 800)), b = lumpsOf(buildMapInfoWad(c, 400));
    assert.deepEqual(Object.keys(a), Object.keys(b));
    assert.deepEqual(Object.keys(a).filter((name) => a[name] !== b[name]), [c.lump]);
  }
  assert.ok(lumpsOf(buildMapInfoWad(CASES.include, 800)).ZMAPINFO.includes(`"${CASES.include.lump}"`));
});

test("a lump added to a wad leaves the others as they were", () => {
  const before = wad([{ name: "ONE", data: "first" }, { name: "TWO", data: "second" }]);
  assert.deepEqual(lumpsOf(withLump(before, "UMAPINFO", "third")), { ONE: "first", TWO: "second", UMAPINFO: "third" });
});

test("an outcome other than the wanted one fails and says both", () => {
  assert.deepEqual(judgeOutcome("L", "a client", "joined", "joined"), { line: "PASS L: a client joined", failed: 0 });
  assert.deepEqual(judgeOutcome("L", "a client", "was not refused", "was refused"), { line: "FAIL L: a client was not refused, wanted was refused", failed: 1 });
});

test("a server that compares the lump passes, each client bringing the files it is named for", async () => {
  const f = fakes();
  const r = await judgeNetplay(setOf(), "L", { wadPath: SERVER_FILE, iwad: "stock.wad", config: configOf("umapinfo") }, f.deps);
  assert.equal(r.failed, 0, r.lines.join("\n"));
  assert.deepEqual(f.asked, [
    { refusal: REFUSAL, files: ["netmapinfo-umapinfo-edited"] },
    { refusal: REFUSAL, files: [SERVER_FILE, "netmapinfo-umapinfo-extra"] },
    { iwad: "stock.wad", files: [SERVER_FILE, "netmapinfo-umapinfo-harmless"] },
    { iwad: "stock.wad+UMAPINFO", files: undefined },
  ]);
  assert.deepEqual(Object.keys(lumpsOf(f.written["netmapinfo-umapinfo-extra"])), ["UMAPINFO"]);
  const g = fakes();
  assert.equal((await judgeNetplay(setOf(), "L", { wadPath: SERVER_FILE, iwad: "stock.wad", config: configOf("include") }, g.deps)).lines.length, 4, "only UMAPINFO is tried in an IWAD");
});

test("a server that does not compare it fails both refusals, and a client kept out wrongly fails too", async () => {
  const at = { wadPath: SERVER_FILE, iwad: "stock.wad", config: configOf("umapinfo") };
  assert.equal((await judgeNetplay(setOf(), "L", at, fakes({ refuses: false }).deps)).failed, 2);
  const r = await judgeNetplay(setOf(false), "L", at, fakes({ joins: false }).deps);
  assert.equal(r.failed, 3);
  assert.match(r.lines.join("\n"), /IWAD has a UMAPINFO did not join \(refused too\), wanted joined[\s\S]*is gone, wanted is playing/);
});

test("the IWAD a client brings keeps the stock one's name, with the lump added", async () => {
  const iwad = path.join(tempDir("netmapinfo-test-"), "stock.wad");
  fs.writeFileSync(iwad, wad([{ name: "ONE", data: "first" }]));
  const f = fakes();
  const { editIwad, ...deps } = f.deps;
  assert.equal((await judgeNetplay(setOf(), "L", { wadPath: SERVER_FILE, iwad, config: configOf("umapinfo") }, deps)).failed, 0);
  const brought = f.asked.at(-1).iwad;
  assert.notEqual(brought, iwad);
  assert.equal(path.basename(brought), "stock.wad");
  assert.deepEqual(Object.keys(lumpsOf(fs.readFileSync(brought))), ["ONE", "UMAPINFO"]);
});
