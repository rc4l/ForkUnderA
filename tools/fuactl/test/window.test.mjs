import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import { windowKind, parseWindowLines, listScript, HIDDEN_DESKTOP_PREFIX, shotScript, resizeScript, gameWindowOf, activateScript, postScript, parseShotLine, parseXwd } from "../src/window.mjs";

// [rc4l] Queue #41 was read off a hung GL window and a minimized backend one, with PowerShell written beside the tool each time.
test("a window is the game's by its title", () => {
  assert.equal(windowKind("Fua v0.3.0  64-bit (experimental fac32fc2f27b)"), "game");
  assert.equal(windowKind("Fua 5093018a  64-bit (experimental 5093018a94d5)"), "game");
  assert.equal(windowKind("Fua Fatal Error"), null);
  assert.equal(windowKind("ForkUnderA - Diligent (Vulkan) backend"), null, "the backend draws in the game's window");
  assert.equal(windowKind("Default IME"), null);
});

test("the listing's lines become windows with their state, and anything else is skipped", () => {
  const text = "noise\r\n290196720|118836|0|1|0,0,1040,679|Fua v0.3.0 | odd title\r\n2955214|118836|1|0|0,1364,160,1392|ForkUnderA - Diligent (Vulkan) backend\n\n";
  const w = parseWindowLines(text);
  assert.equal(w.length, 2);
  assert.deepEqual(w[0], { hwnd: "290196720", pid: 118836, minimized: false, hung: true,
    rect: { left: 0, top: 0, right: 1040, bottom: 679 }, title: "Fua v0.3.0 | odd title", kind: "game" });
  assert.equal(w[1].minimized, true);
  assert.equal(w[1].kind, null);
});

// [Doruk-Aksoy] A hidden suite's engines sit on desktops of their own, which the user's desktop never lists, so cameraidle and windowresize found no window there.
test("the listing reads each hidden launch's desktop as well as the user's, by hiddenrun's own prefix", () => {
  const s = listScript();
  assert.match(s, /EnumWindows\(\$each/);
  assert.match(s, /foreach \(\$d in \$fuaDesks\) \{ \[void\]\[FuaWin\]::EnumDesktopWindows\(\$d, \$each/);
  // [Doruk-Aksoy] A capture, resize or alt-tab of a hidden window moves onto its desktop first, or the handle is invalid.
  for (const script of [s, shotScript("1", "a.png"), resizeScript("1", 8, 8), activateScript(["1"], true)]) {
    assert.ok(script.includes(`StartsWith('${HIDDEN_DESKTOP_PREFIX}')`));
    assert.match(script, /SetThreadDesktop\(\$d\)/);
  }
  for (const script of [shotScript("7", "a.png"), resizeScript("7", 8, 8), activateScript(["7"], true)]) assert.match(script, /\nEnter-FuaDesktop /);
  const helper = fs.readFileSync(new URL("../native/hiddenrun/hiddenrun.cpp", import.meta.url), "utf8");
  assert.ok(helper.includes(`kDesktopPrefix = L"${HIDDEN_DESKTOP_PREFIX}"`));
});

test("a capture names the window and quotes the path PowerShell's way", () => {
  const s = shotScript("123", "C:/it's here/a.png");
  assert.match(s, /\[IntPtr\]123/);
  assert.match(s, /Save\('C:\/it''s here\/a\.png'\)/);
});

test("an alt-tab is told to each of the instance's windows, away or back, and counted", () => {
  const away = activateScript(["11", "22"], false);
  assert.match(away, /PostMessage\(\[IntPtr\]11, 28, \[IntPtr\]0, \[IntPtr\]0\)/);
  assert.match(away, /PostMessage\(\[IntPtr\]22, 28, \[IntPtr\]0, /);
  assert.match(away, /"POSTED\|\{0\}" -f \$n/);
  assert.match(activateScript(["11"], true), /PostMessage\(\[IntPtr\]11, 28, \[IntPtr\]1, /);
});

test("messages are posted in order to each window, a key up's lParam past 31 bits whole", () => {
  const s = postScript(["5", "6"], [[0x104, 0x12, 0x20380001], [0x105, 0x12, 0xe0380001]]);
  const posts = s.split("\n").filter((l) => l.includes("[FuaWin]::PostMessage("));
  assert.equal(posts.length, 4);
  assert.match(posts[0], /PostMessage\(\[IntPtr\]5, 260, \[IntPtr\]18, \[IntPtr\]540540929\)/);
  assert.match(posts[1], /PostMessage\(\[IntPtr\]5, 261, \[IntPtr\]18, \[IntPtr\]3761766401\)/);
  assert.match(posts[2], /\[IntPtr\]6, 260/);
});

test("a resize keeps the window where it stands and sizes the instance's game window", () => {
  const s = resizeScript("77", 900, 700);
  assert.match(s, /\[IntPtr\]77/);
  assert.match(s, /MoveWindow\(\$h, \$r\.L, \$r\.T, 900, 700, \$true\)/);
  const w = (pid, kind) => ({ pid, kind, hwnd: `${pid}${kind}` });
  assert.equal(gameWindowOf([w(2, "game"), w(1, null), w(1, "game")], 1).hwnd, "1game");
  assert.equal(gameWindowOf([w(1, null)], 1), null);
  assert.equal(gameWindowOf([w(2, "game")], 1), null);
});

test("a shot line gives whether the window was captured and its client size", () => {
  assert.deepEqual(parseShotLine("noise\r\nSHOT|1|1100|700\r\n"), { ok: true, width: 1100, height: 700 });
  assert.deepEqual(parseShotLine("SHOT|0|1|1"), { ok: false, width: 1, height: 1 });
});

test("no shot line is a failed capture of no size", () => {
  assert.deepEqual(parseShotLine(""), { ok: false, width: 0, height: 0 });
  assert.deepEqual(parseShotLine(undefined), { ok: false, width: 0, height: 0 });
});

// [Doruk-Aksoy] An xwd dump of width by height pixels (32 or 24 bits, LSB- or MSB-first) with the X server's usual red, green, blue masks.
// [Doruk-Aksoy] colormap gives entry i's 8-bit red, green and blue, written 16 bits wide as xwd does.
function xwdDump(w, h, pixels, { bpp = 32, byteOrder = 0, format = 2, visualClass = 4, name = "win\0", colors = 0, colormap = () => [0, 0, 0] } = {}) {
  const header = Buffer.alloc(100 + name.length);
  const fields = [100 + name.length, 7, format, 24, w, h, 0, byteOrder, 32, byteOrder, 32, bpp, w * (bpp / 8), visualClass,
    0xff0000, 0x00ff00, 0x0000ff, 8, colors, colors, w, h, 0, 0, 0];
  fields.forEach((v, i) => header.writeUInt32BE(v, i * 4));
  header.write(name, 100, "latin1");
  const bytes = bpp / 8, data = Buffer.alloc(w * h * bytes);
  pixels.forEach((p, i) => { for (let b = 0; b < bytes; b++) data[i * bytes + b] = (p >>> (8 * (byteOrder === 1 ? bytes - 1 - b : b))) & 0xff; });
  const map = Buffer.alloc(colors * 12);
  for (let i = 0; i < colors; i++) {
    map.writeUInt32BE(i, i * 12);
    colormap(i).forEach((v, c) => map.writeUInt16BE(v * 257, i * 12 + 4 + c * 2));
  }
  return Buffer.concat([header, map, data]);
}

test("a DirectColor dump's channels go through its colormap, and a short colormap leaves them as stored", () => {
  const inverted = (i) => [255 - i, i, 128];
  assert.deepEqual([...parseXwd(xwdDump(1, 1, [0x10a0ff], { visualClass: 5, colors: 256, colormap: inverted })).rgb], [0xef, 0xa0, 128]);
  assert.deepEqual([...parseXwd(xwdDump(1, 1, [0x10a0ff], { visualClass: 5, colors: 16, colormap: inverted })).rgb], [0x10, 0xa0, 0xff]);
});

test("an xwd dump decodes to RGB through its masks in either byte order", () => {
  for (const byteOrder of [0, 1]) {
    const img = parseXwd(xwdDump(2, 1, [0x112233, 0xa0b0c0], { byteOrder, colors: 2 }));
    assert.deepEqual({ w: img.w, h: img.h, rgb: [...img.rgb] }, { w: 2, h: 1, rgb: [0x11, 0x22, 0x33, 0xa0, 0xb0, 0xc0] });
  }
  assert.deepEqual([...parseXwd(xwdDump(1, 1, [0x0a0b0c], { bpp: 24 })).rgb], [0x0a, 0x0b, 0x0c]);
});

test("an xwd dump of another format, visual or depth, or a short one, is not decoded", () => {
  assert.equal(parseXwd(xwdDump(1, 1, [0], { format: 1 })), null);
  assert.equal(parseXwd(xwdDump(1, 1, [0], { visualClass: 3 })), null);
  assert.equal(parseXwd(xwdDump(1, 1, [0], { bpp: 16 })), null);
  assert.equal(parseXwd(xwdDump(4, 4, [0]).subarray(0, 120)), null);
  assert.equal(parseXwd(Buffer.alloc(10)), null);
  assert.equal(parseXwd(null), null);
});
