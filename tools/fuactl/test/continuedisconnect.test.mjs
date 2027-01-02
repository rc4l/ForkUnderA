import { test } from "node:test";
import assert from "node:assert/strict";
import { CLASSES, buildContinueDisconnectWad, judgeReturn, judgeRefused, buildRefusedWad, STOOD_WITHIN, CONFIGS, LEAVES } from "../scenarios/continuedisconnect.mjs";

test("the netgame's map is a room of its own with player starts", () => {
  const bytes = buildContinueDisconnectWad().toString("latin1");
  assert.ok(bytes.includes("MAP01") && bytes.includes("TEXTMAP"));
  for (const c of CLASSES) assert.ok(bytes.includes(`actor ${c} : DoomPlayer`) && bytes.includes(`addplayerclass ${c}\n`));
  assert.ok(CLASSES.length > 1, "the client's class is past the one class the save's files have");
  assert.deepEqual(CONFIGS, [{ name: "lan", players: 1, serverCvars: { fua_snap: 1, fua_snap_send: 1, fua_snap_nolegacy: 3 } }]);
});

test("a client back where the saved game was left passes", () => {
  assert.deepEqual(judgeReturn({ role: "single", x: 10, y: 20 }, { x: 10 + STOOD_WITHIN, y: 20 }), []);
});

// [Doruk-Aksoy] The old build loaded the save before its restart and crashed, so nothing came back.
test("a client that never came back, stayed online or stands elsewhere fails, saying which", () => {
  assert.deepEqual(judgeReturn(null, { x: 0, y: 0 }), ["the client never came back up in a level after its disconnect"]);
  assert.deepEqual(judgeReturn({ role: "client", x: 0, y: 0 }, { x: 0, y: 0 }), ["the client is client after its disconnect, not single"]);
  assert.deepEqual(judgeReturn({ role: "single", x: 30, y: 40 }, { x: 0, y: 0 }), ["the client stands 50.0 units from where the saved game was left"]);
});

// [Doruk-Aksoy] A join the server refused never got in, so Continue has nothing to return from.
test("a refused join passes only when it was refused and nothing restarted after", () => {
  assert.ok(buildRefusedWad().toString("latin1").includes("FuaRefusedJoinProbe"));
  assert.deepEqual(judgeRefused(false, "Protected lump authentication failed.\nPlease make sure"), []);
  assert.deepEqual(judgeRefused(false, "wad_reload: restarting onto the new WAD set...\nProtected lump authentication failed."), [], "a restart before the refusal is the join's own");
  assert.deepEqual(judgeRefused(false, "Level authentication failed.\nwad_reload: restarting onto the new WAD set..."), ["the refused client restarted into its saved game, though it never got into the server"]);
  assert.deepEqual(judgeRefused(false, "Connecting to 127.0.0.1"), ["the client carrying a file the server lacks was never refused"]);
  assert.deepEqual(judgeRefused(true, ""), ["the client carrying a file the server lacks joined"]);
});

test("a client leaves by the server's kick and by its own disconnect", () => {
  const set = { server: { c: "server" } }, client = { c: "client", player: 3 };
  assert.deepEqual(Object.entries(LEAVES).map(([how, leave]) => [how, ...leave(set, client)]), [["kicked", "server", "kick_idx 3"], ["disconnected", "client", "disconnect"]]);
});
