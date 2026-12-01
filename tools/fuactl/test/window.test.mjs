import { test } from "node:test";
import assert from "node:assert/strict";
import { windowKind, parseWindowLines, shotScript, resizeScript, gameWindowOf, activateScript, parseShotLine } from "../src/window.mjs";

// [rc4l] Queue #41 was read off a hung GL window and a minimized backend one, with PowerShell written beside the tool each time.
test("a window is GL's or the backend's by its title", () => {
  assert.equal(windowKind("Fua v0.3.0  64-bit (experimental fac32fc2f27b)"), "gl");
  assert.equal(windowKind("Fua 5093018a  64-bit (experimental 5093018a94d5)"), "gl");
  assert.equal(windowKind("Fua Fatal Error"), null);
  assert.equal(windowKind("ForkUnderA - Diligent (Vulkan) backend"), "vk");
  assert.equal(windowKind("Default IME"), null);
});

test("the listing's lines become windows with their state, and anything else is skipped", () => {
  const text = "noise\r\n290196720|118836|0|1|0,0,1040,679|Fua v0.3.0 | odd title\r\n2955214|118836|1|0|0,1364,160,1392|ForkUnderA - Diligent (Vulkan) backend\n\n";
  const w = parseWindowLines(text);
  assert.equal(w.length, 2);
  assert.deepEqual(w[0], { hwnd: "290196720", pid: 118836, minimized: false, hung: true,
    rect: { left: 0, top: 0, right: 1040, bottom: 679 }, title: "Fua v0.3.0 | odd title", kind: "gl" });
  assert.equal(w[1].minimized, true);
  assert.equal(w[1].kind, "vk");
});

test("a capture names the window and quotes the path PowerShell's way", () => {
  const s = shotScript("123", "C:/it's here/a.png");
  assert.match(s, /\[IntPtr\]123/);
  assert.match(s, /Save\('C:\/it''s here\/a\.png'\)/);
});

test("an alt-tab is told to each of the instance's windows, away or back, and counted", () => {
  const away = activateScript(["11", "22"], false);
  assert.match(away, /PostMessage\(\[IntPtr\]11, 0x001C, \[IntPtr\]0, \[IntPtr\]::Zero\)/);
  assert.match(away, /PostMessage\(\[IntPtr\]22, 0x001C, \[IntPtr\]0, /);
  assert.match(away, /"POSTED\|\{0\}" -f \$n/);
  assert.match(activateScript(["11"], true), /PostMessage\(\[IntPtr\]11, 0x001C, \[IntPtr\]1, /);
});

test("a resize keeps the window where it stands and sizes the instance's game window", () => {
  const s = resizeScript("77", 900, 700);
  assert.match(s, /\[IntPtr\]77/);
  assert.match(s, /MoveWindow\(\$h, \$r\.L, \$r\.T, 900, 700, \$true\)/);
  const w = (pid, kind) => ({ pid, kind, hwnd: `${pid}${kind}` });
  assert.equal(gameWindowOf([w(1, "vk"), w(2, "gl"), w(1, "gl"), w(1, null)], 1).hwnd, "1gl");
  assert.equal(gameWindowOf([w(1, null), w(1, "vk")], 1).hwnd, "1vk");
  assert.equal(gameWindowOf([w(2, "gl")], 1), null);
});

test("a shot line gives whether the window was captured and its client size", () => {
  assert.deepEqual(parseShotLine("noise\r\nSHOT|1|1100|700\r\n"), { ok: true, width: 1100, height: 700 });
  assert.deepEqual(parseShotLine("SHOT|0|1|1"), { ok: false, width: 1, height: 1 });
});

test("no shot line is a failed capture of no size", () => {
  assert.deepEqual(parseShotLine(""), { ok: false, width: 0, height: 0 });
  assert.deepEqual(parseShotLine(undefined), { ok: false, width: 0, height: 0 });
});
