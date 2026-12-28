import { test } from "node:test";
import assert from "node:assert/strict";
import { FLOOD, SIZES, STEP_MS, buildScript, buildResizeWad, scriptSize, clientSize, judgeResize, judgeNetplay, CONFIGS } from "../scenarios/netresize.mjs";
import { PCD } from "../src/acs.mjs";

test("the resizes pass the flood rule's count inside its window, each a new size", () => {
  assert.ok(SIZES.length > FLOOD.commands && FLOOD.commands * STEP_MS < FLOOD.ms);
  assert.equal(new Set(SIZES.map(String)).size, SIZES.length);
  assert.ok(buildScript().includes(PCD.GETSCREENWIDTH) && buildScript().includes(PCD.GETSCREENHEIGHT));
  assert.ok(buildResizeWad().length > 0);
  assert.ok(CONFIGS.every((c) => c.players === 1));
});

test("the sizes are read from each side's log", () => {
  assert.equal(scriptSize("screen0 640 480.\nscreen1 1 2.\nscreen0 800 600.\n", 0), "800x600");
  assert.equal(scriptSize("nothing", 0), null);
  assert.equal(clientSize("Render resolution: 918 x 619"), "918x619");
  assert.equal(clientSize(""), null);
});

test("a dropped client, a window that never moved and a stale size each fail", () => {
  assert.match(judgeResize({ kept: false }).join(), /dropped the client/);
  assert.match(judgeResize({ kept: true, first: "1x1", client: "1x1", server: "1x1" }).join(), /never changed size/);
  assert.match(judgeResize({ kept: true, first: "1x1", client: "2x2", script: "2x2", server: "2x2" }).join(), /server's script reads 2x2, not 0x0/);
  assert.match(judgeResize({ kept: true, first: "1x1", client: "2x2", script: "1x1", server: "0x0" }).join(), /own script reads 1x1, not its 2x2/);
  assert.deepEqual(judgeResize({ kept: true, first: "1x1", client: "2x2", script: "2x2", server: "0x0" }), []);
});

test("the netgame resizes the player, then compares the two sizes, or stops at a dropped client", async () => {
  const run = async (clients) => {
    const sent = [], sizes = ["Render resolution: 640 x 480", "Render resolution: 918 x 619"];
    let closed = false;
    const player = { role: "player", player: 0, c: { close: () => { closed = true; } } };
    const server = { rpc: async () => ({ clients }) };
    const set = { server: { c: server }, clients: [{ role: "observer", player: 1, c: {} }, player] };
    const r = await judgeNetplay(set, "MAP01 lan", {}, { exec: async () => sizes.shift(), send: async (c, t) => { sent.push(t); }, waitTics: async () => {},
      sleep: async () => {}, listen: (c) => ({ text: () => (c === server ? "screen0 0 0." : "screen0 918 619."), off: () => {} }) });
    return { r, sent, closed, player };
  };
  const ok = await run([{ player: 0 }, { player: 1 }]);
  assert.equal(ok.r.failed, 0);
  assert.equal(ok.sent.length, SIZES.length);
  const gone = await run([{ player: 1 }]);
  assert.equal(gone.r.failed, 1);
  assert.ok(gone.closed && gone.player.c === null);
});
