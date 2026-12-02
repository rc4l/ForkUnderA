import { test } from "node:test";
import assert from "node:assert/strict";
import { BOX, BOXES, CLEAR, HUDMSG_LAYER_FUA_TOP, boxScript, buildTopLayerPk3, drawsAfterBox, judgeBox, judgeNetplay } from "../scenarios/hudtoplayer.mjs";
import { PCD } from "../src/acs.mjs";

const list = (rows, total) => `${rows.map(([i, name]) => `  ${i}: 0,0 1024x640 ${name} alpha 1.00 target 0`).join("\n")}\n${total} 2D draws, ${rows.length} of them a quarter of the screen or more\n`;

test("the draws after the box are counted from fua_2d_list", () => {
  assert.equal(drawsAfterBox(list([[2, "?"], [40, BOX]], 52)), 11);
  assert.equal(drawsAfterBox(list([[51, BOX]], 52)), 0);
  assert.equal(drawsAfterBox(list([[3, "?"]], 52)), null);
  assert.equal(drawsAfterBox(list([[3, BOX], [9, BOX]], 52)), null);
  assert.equal(drawsAfterBox(""), null);
  assert.equal(drawsAfterBox(undefined), null);
});

test("a top-layer box must have nothing of the co-op info after it, and a default one must", () => {
  const [top, def] = BOXES;
  assert.deepEqual(judgeBox(top, 4, 4), []);
  assert.deepEqual(judgeBox(top, 30, 4), ["the client's box on the top layer was drawn under the co-op info (26 more draws after it)"]);
  assert.deepEqual(judgeBox(def, 30, 4), []);
  assert.deepEqual(judgeBox(def, 4, 4), ["the client's box on the default layer had nothing of the co-op info after it, so the co-op info was not drawn"]);
  assert.deepEqual(judgeBox(top, null, 4), ["the client's box on the top layer was not drawn once in the client's frame"]);
});

test("each box script draws the box on its layer, the server's as HudMessageBold", () => {
  for (const box of BOXES) {
    const words = boxScript(box);
    assert.ok(words.includes(PCD.SETHUDSIZE) && words.includes(PCD.SETFONT));
    assert.equal(words.includes(HUDMSG_LAYER_FUA_TOP), box.layer === "top");
    assert.equal(words.at(-2), box.by === "server" ? PCD.ENDHUDMESSAGEBOLD : PCD.ENDHUDMESSAGE);
  }
  const text = buildTopLayerPk3().toString("latin1");
  assert.ok(text.includes(`graphics/${BOX}.png`) && text.includes("maps/MAP01.wad"));
});

test("the judge runs every box on the client or the server and passes on the right order", async () => {
  const sent = [];
  const set = { server: { c: "server" }, clients: [{ c: "client" }] };
  const deps = { wait: async () => {}, run: async (who, cmd) => { sent.push(`${who} ${cmd}`); return ""; } };
  const wrong = await judgeNetplay(set, "MAP01 lan", {}, { ...deps, after: async (_v, _s, coop) => (coop ? 30 : 4) });
  assert.equal(wrong.failed, 1);
  assert.match(wrong.line, /client's box on the top layer was drawn under/);
  assert.match(wrong.line, /server's box on the top layer was drawn under/);
  assert.ok(sent.includes("client puke 1") && sent.includes("server puke 3") && sent.includes(`client puke ${CLEAR}`));
  assert.ok(sent.indexOf(`client puke ${CLEAR}`) < sent.indexOf("server puke 3"));
  const right = await judgeNetplay(set, "MAP01 lan", {}, { ...deps, after: async (_v, _s, coop, box) => (box.layer === "top" || !coop ? 4 : 30) });
  assert.equal(right.failed, 0, right.line);
});

test("the top-layer box must come back from a savegame as late as it was", async () => {
  const { judgeSaved } = await import("../scenarios/hudtoplayersave.mjs");
  assert.deepEqual(judgeSaved(3, 3), []);
  assert.deepEqual(judgeSaved(null, 3), ["the top-layer box was not drawn once before the save"]);
  assert.deepEqual(judgeSaved(3, null), ["the top-layer box was not drawn once after loading the save"]);
  assert.deepEqual(judgeSaved(3, 9), ["the box came back with 9 draws after it, where it had 3"]);
});
