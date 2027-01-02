import test from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { CONFIGS, engineWithPresets, judgeButton, judgeHosted, plainName, PRESETS, TOLD_MS, TYPED } from "../scenarios/hostfromgame.mjs";
import { tempDir } from "../src/tempdir.mjs";

// [MGOOOOOO] The verdict names a server that never came, one without the wad, one under another name, one its host is a stranger on, one nobody else could join and one that went without a word.
test("hostfromgame passes a joined server with the wad, the typed name and a goodbye, and names each miss", () => {
  const ok = { connected: true, wad: "a.wad", held: true, name: "-=[\x1cgRed\x1c-]=- DM", admin: true, joined: true, told: 300 };
  assert.match(judgeHosted("x", ok), /^PASS x: the game joined the server it started, which runs a\.wad .*after 300 ms$/);
  assert.match(judgeHosted("x", { ...ok, connected: false, said: "Windows error 2" }), /^FAIL x: the game never joined .*\(Windows error 2\)$/);
  assert.match(judgeHosted("x", { ...ok, held: false }), /^FAIL x: the server runs without a\.wad$/);
  assert.match(judgeHosted("x", { ...ok, name: "Unnamed" }), /^FAIL x: it is listed as "Unnamed", not "-=\[gRed-\]=- DM"$/);
  assert.match(judgeHosted("x", { ...ok, admin: false }), /^FAIL x: the game that started it isn't its administrator$/);
  assert.match(judgeHosted("x", { ...ok, joined: false, told: null }), /^FAIL x: a second player couldn't join it$/);
  assert.match(judgeHosted("x", { ...ok, told: null }), /^FAIL x: the second player was left waiting when the host stopped it \(never told\)$/);
  assert.match(judgeHosted("x", { ...ok, told: TOLD_MS + 1 }), /^FAIL x: .*\(told after 4001 ms\)$/);
  assert.match(judgeHosted("x", { ...ok, told: TOLD_MS }), /^PASS x/);
  assert.equal(plainName(TYPED), "-=[gRed-]=- DM");
});

// [MGOOOOOO] Each button's own end passes, and each way it went wrong is named with the numbers.
test("hostfromgame judges where STOP, SWITCH and a join elsewhere left the game", () => {
  const want = (name) => CONFIGS.find((c) => c.name === name).want;
  const stop = { button: "STOP SERVER", ready: true, ...want("stop") }, away = { button: "JOIN on another server", ready: true, ...want("elsewhere") };
  assert.match(judgeButton("x", stop, want("stop")), /^PASS x: STOP SERVER left the game on no server, with 1 started in all$/);
  assert.match(judgeButton("x", { ...stop, starts: 2, connected: true, held: true }, want("stop")), /^FAIL x: after STOP SERVER the game started 2 servers, not 1; it is back on a server; its own server still runs$/);
  assert.match(judgeButton("x", { ...stop, ready: false }, want("stop")), /^FAIL x: the game never got as far as STOP SERVER$/);
  assert.match(judgeButton("x", { button: "SWITCH TO THIS", ready: true, ...want("switch") }, want("switch")), /^PASS x: .* on its new server, with 2 started in all$/);
  assert.match(judgeButton("x", { button: "SWITCH TO THIS", ready: true, ...want("stop"), starts: 3 }, want("switch")), /started 3 servers, not 2; it is on no server; its own server is gone$/);
  assert.match(judgeButton("x", away, want("elsewhere")), /^PASS x: .* on the server it asked for, with 1 started in all$/);
  assert.match(judgeButton("x", { ...away, there: false }, want("elsewhere")), /: after JOIN on another server it isn't on the server it asked for$/);
  assert.match(judgeButton("x", { ...stop, there: true }, want("stop")), /: after STOP SERVER it is on the other server$/);
  assert.match(judgeButton("x", { ...stop, button: "Disconnect", menu: true }, want("disconnect")), /^PASS x: Disconnect left the game on no server/);
  assert.match(judgeButton("x", { ...stop, button: "Disconnect", menu: false }, want("disconnect")), /^FAIL x: after Disconnect the main menu isn't open$/);
});

test("hostfromgame's engine folder holds the engine, its data, the files it is given and both presets", () => {
  const from = tempDir("hostfromgame-from-"), extra = path.join(tempDir("hostfromgame-extra-"), "map.wad");
  for (const f of ["engine.exe", "core.pk3", "libx.so.2", "records.db"]) fs.writeFileSync(path.join(from, f), f);
  fs.writeFileSync(extra, "map");
  const engine = engineWithPresets(path.join(from, "engine.exe"), [extra]), dir = path.dirname(engine);
  assert.deepEqual(fs.readdirSync(dir).sort(), ["catalogue", "core.pk3", "engine.exe", "libx.so.2", "map.wad", "zxone.wad", "zxtwo.wad"]);
  for (const { id, name } of PRESETS) {
    const entry = JSON.parse(fs.readFileSync(path.join(dir, "catalogue", id, "addon.json"), "utf8"));
    assert.equal(entry.name, name);
    assert.match(entry.files[0].md5, /^[0-9a-f]{32}$/);
    assert.ok(fs.existsSync(path.join(dir, "catalogue", id, "server.cfg")));
  }
});
