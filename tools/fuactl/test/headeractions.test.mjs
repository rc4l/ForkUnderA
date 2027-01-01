import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { buildHeaderActionsWad, judgeHeaderActionsFrom, frameY, STYLE, MENUDEF, ONLINE_LABEL, MAIN_Y, MOD_Y, ROW } from "../scenarios/headeractions.mjs";

const text = (t, y) => ({ x: 400, y, w: 60, text: t });
const at = (t, y) => text(t, frameY(y, 720));
const browser = [text("Servers", 40), text("Refresh", 600)];
const good = { main: [at(ONLINE_LABEL, MAIN_Y + ROW)], mod: [at("Play Online", MOD_Y), at("Options", MOD_Y + ROW)], continueShown: false, browser, height: 720 };

test("the wad carries the style and the mod's menu", () => {
  const body = buildHeaderActionsWad().toString("latin1");
  for (const s of [STYLE, MENUDEF, "FUAHEADR", "fua_PlayOnline", "fua_Continue", "fua_Disconnect"]) assert.ok(body.includes(s), s);
});

test("a stock-space y lands on the frame stretched over its height", () => {
  assert.equal(frameY(50, 720), 180);
  assert.equal(frameY(100, 1080), 540);
});

test("no bar, the tabs in the main menu and the hidden rows closed pass", () => {
  const r = judgeHeaderActionsFrom("MAP01 vk", good);
  assert.equal(r.failed, 0, r.line);
  assert.match(r.line, /^PASS MAP01 vk: no bar/);
  const shown = { ...good, continueShown: true, main: [at("Continue", MAIN_Y), at(ONLINE_LABEL, MAIN_Y + 2 * ROW)],
    mod: [at("Play Online", MOD_Y), at("Resume Game", MOD_Y + ROW), at("Options", MOD_Y + 2 * ROW)] };
  assert.equal(judgeHeaderActionsFrom("x", shown).failed, 0);
});

test("the shown bar, missing or misplaced items, wrong states and no browser each fail", () => {
  const r = judgeHeaderActionsFrom("x", { main: [text("Main Menu", 20), text(ONLINE_LABEL, 20), at("Continue", MAIN_Y), at("Disconnect", MAIN_Y)],
    mod: [at("Play Online", MOD_Y), at("Resume Game", MOD_Y + ROW), at("Leave Server", MOD_Y + 2 * ROW), at("Options", MOD_Y + 3 * ROW)],
    continueShown: false, browser: [text("100", 10)], height: 720 });
  assert.equal(r.failed, 1);
  for (const f of ['the hidden bar drew "Main Menu"', `"${ONLINE_LABEL}" in the main menu is at y 20, not 317`, 'the main menu\'s "Continue" is drawn though Continue is not there',
    'the main menu\'s "Disconnect" is drawn', '"Options" in the mod menu is at y 353, not 238', 'the mod menu\'s "Resume Game" does not follow Continue',
    'the mod menu\'s "Leave Server" is drawn', 'fua_PlayOnline did not open the browser ("100")']) assert.ok(r.line.includes(f), f);
  assert.match(judgeHeaderActionsFrom("x", { ...good, main: [], mod: [] }).line, new RegExp(`no "${ONLINE_LABEL}" in the main menu; .*no "Play Online" in the mod menu`));
  assert.match(judgeHeaderActionsFrom("x", { ...good, continueShown: true }).line, /the main menu's "Continue" is missing while Continue is there/);
});

test("the FUAHEADR page's sample is the scenario's own lumps", () => {
  const page = fs.readFileSync(new URL("../../../docs/modding/lumps/FUAHEADR.html", import.meta.url), "utf8").replace(/\r\n/g, "\n");
  const esc = (s) => s.replace(/&/g, "&amp;").replace(/</g, "&lt;").replace(/>/g, "&gt;").replace(/"/g, "&quot;");
  const sample = page.slice(page.indexOf('<h3 id="sample">'), page.indexOf('<h3 id="errors">'));
  assert.ok(sample.includes(`<pre><code>${esc(STYLE.trimEnd())}\n</code></pre>`), "FUAHEADR");
  assert.ok(sample.includes(`<pre><code>${esc(MENUDEF)}\n</code></pre>`), "MENUDEF");
});
