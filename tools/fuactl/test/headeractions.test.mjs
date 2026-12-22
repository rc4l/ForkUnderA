import { test } from "node:test";
import assert from "node:assert/strict";
import { buildHeaderActionsWad, judgeHeaderActionsFrom, frameY, STYLE, MENUDEF, ITEM_Y } from "../scenarios/headeractions.mjs";

const text = (t, y) => ({ x: 400, y, w: 60, text: t });
const row = (t, i) => text(t, frameY(ITEM_Y + 16 * i, 720));
const menu = [row("Play Online", 0), row("Options", 1)];
const browser = [text("Servers", 40), text("Refresh", 600)];
const good = { menu, continueShown: false, browser, height: 720 };

test("the wad carries the style and the mod's menu", () => {
  const body = buildHeaderActionsWad().toString("latin1");
  for (const s of [STYLE, MENUDEF, "FUAHEADR", "fua_PlayOnline", "fua_Continue", "fua_Disconnect"]) assert.ok(body.includes(s), s);
});

test("a stock-space y lands on the frame stretched over its height", () => {
  assert.equal(frameY(50, 720), 180);
  assert.equal(frameY(100, 1080), 540);
});

test("no bar, the menu in place and the items following their state pass", () => {
  const r = judgeHeaderActionsFrom("MAP01 vk", good);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS MAP01 vk: no bar/);
  assert.equal(judgeHeaderActionsFrom("x", { ...good, continueShown: true, menu: [...menu, row("Resume Game", 2)] }).failed, 0);
});

test("the shown bar, a moved menu, wrong items and no browser each fail", () => {
  const r = judgeHeaderActionsFrom("x", { menu: [text("Main Menu", 20), text("Play Online!", 20), text("Play Online", 266), row("Resume Game", 2), row("Leave Server", 3)],
    continueShown: false, browser: [text("100", 10)], height: 720 });
  assert.equal(r.failed, 1);
  for (const f of ['the hidden bar drew "Main Menu"', 'the hidden bar drew "Play Online!"', '"Play Online" is at y 266, not 180', 'no "Options" row',
    '"Resume Game" is drawn though Continue is not there', '"Leave Server" is drawn though no server is joined', 'fua_PlayOnline did not open the browser ("100")']) assert.ok(r.line.includes(f), f);
  assert.match(judgeHeaderActionsFrom("x", { ...good, continueShown: true }).line, /"Resume Game" is missing while Continue is there/);
  assert.match(judgeHeaderActionsFrom("x", { ...good, menu: [] }).line, /no "Play Online" row/);
});
