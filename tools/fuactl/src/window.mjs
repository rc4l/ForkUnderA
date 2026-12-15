// [rc4l] The engine's top-level windows as Windows sees them, and what one really shows on screen, through user32 from PowerShell (Windows only).
import { spawnSync } from "node:child_process";
import { writePNG } from "./pngcore.mjs";

// [rc4l] Whether a window is the engine's game window, by its title, which the backend draws inside: "game", or null.
export function windowKind(title) {
  const t = String(title);
  // [MGOOOOOO] A release's title carries its tag ("Fua v0.3.0"), a build from a tree without tags its commit ("Fua 5093018a").
  return /^Fua (v|[0-9a-f]{7,} )/.test(t) ? "game" : null;
}

// [rc4l] The listing script's lines, "hwnd|pid|minimized|hung|left,top,right,bottom|title", as records with their kind; anything else is skipped.
export function parseWindowLines(text) {
  const out = [];
  for (const line of String(text).split(/\r?\n/)) {
    const f = line.split("|");
    if (f.length < 6 || !/^\d+$/.test(f[0])) continue;
    const [left, top, right, bottom] = f[4].split(",").map(Number);
    const title = f.slice(5).join("|");
    out.push({ hwnd: f[0], pid: Number(f[1]), minimized: f[2] === "1", hung: f[3] === "1",
      rect: { left, top, right, bottom }, title, kind: windowKind(title) });
  }
  return out;
}

const USER32 = `Add-Type @"
using System; using System.Runtime.InteropServices; using System.Text;
public class FuaWin {
  public delegate bool EnumProc(IntPtr h, IntPtr l);
  [DllImport("user32.dll")] public static extern bool EnumWindows(EnumProc p, IntPtr l);
  [DllImport("user32.dll")] public static extern uint GetWindowThreadProcessId(IntPtr h, out uint pid);
  [DllImport("user32.dll")] public static extern int GetWindowText(IntPtr h, StringBuilder s, int n);
  [DllImport("user32.dll")] public static extern bool IsWindowVisible(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsIconic(IntPtr h);
  [DllImport("user32.dll")] public static extern bool IsHungAppWindow(IntPtr h);
  [DllImport("user32.dll")] public static extern bool GetWindowRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool GetClientRect(IntPtr h, out RECT r);
  [DllImport("user32.dll")] public static extern bool PrintWindow(IntPtr h, IntPtr hdc, uint f);
  [DllImport("user32.dll")] public static extern bool MoveWindow(IntPtr h, int x, int y, int w, int ht, bool repaint);
  [DllImport("user32.dll")] public static extern bool PostMessage(IntPtr h, uint m, IntPtr w, IntPtr l);
  public delegate bool DesktopProc([MarshalAs(UnmanagedType.LPWStr)] string name, IntPtr l);
  [DllImport("user32.dll")] public static extern IntPtr GetProcessWindowStation();
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern bool EnumDesktops(IntPtr station, DesktopProc p, IntPtr l);
  [DllImport("user32.dll", CharSet = CharSet.Unicode)] public static extern IntPtr OpenDesktop(string name, uint flags, bool inherit, uint access);
  [DllImport("user32.dll")] public static extern bool EnumDesktopWindows(IntPtr desk, EnumProc p, IntPtr l);
  [DllImport("user32.dll")] public static extern bool SetThreadDesktop(IntPtr desk);
  [StructLayout(LayoutKind.Sequential)] public struct RECT { public int L, T, R, B; }
}
"@`;

// [Doruk-Aksoy] The desktops hidden launches run on (hiddenrun's pool, UZDoom's shared one), whose windows the user's desktop never lists.
export const HIDDEN_DESKTOP_PREFIX = "fuactl-hidden";

// [Doruk-Aksoy] Every script's start: user32, each hidden launch's desktop opened, and Enter-FuaDesktop moving the script's thread onto window h's desktop, since Windows calls another desktop's window handles invalid (1400).
const PRELUDE = `${USER32}
$fuaDesks = New-Object System.Collections.Generic.List[IntPtr]
[void][FuaWin]::EnumDesktops([FuaWin]::GetProcessWindowStation(), { param($n, $l)
  if ($n.StartsWith('${HIDDEN_DESKTOP_PREFIX}')) { $d = [FuaWin]::OpenDesktop($n, 0, $false, 0x10000000); if ($d -ne [IntPtr]::Zero) { $fuaDesks.Add($d) } }
  return $true }, [IntPtr]::Zero)
function Enter-FuaDesktop([IntPtr]$h) {
  foreach ($d in $fuaDesks) {
    $hit = New-Object System.Collections.Generic.List[IntPtr]
    [void][FuaWin]::EnumDesktopWindows($d, { param($w, $l) if ($w -eq $h) { $hit.Add($w) }; return $true }, [IntPtr]::Zero)
    if ($hit.Count) { [void][FuaWin]::SetThreadDesktop($d); return }
  }
}
`;

// [rc4l] The script that prints every visible top-level window of the engine processes, one line each.
// [Doruk-Aksoy] Those on the user's desktop and on each hidden launch's own.
export function listScript() {
  return `${PRELUDE}
$pids = @(Get-Process -Name forkundera -ErrorAction SilentlyContinue | ForEach-Object { $_.Id })
$lines = New-Object System.Collections.Generic.List[string]
$each = { param($h, $l)
  $p = [uint32]0; [void][FuaWin]::GetWindowThreadProcessId($h, [ref]$p)
  if ($pids -contains $p -and [FuaWin]::IsWindowVisible($h)) {
    $sb = New-Object System.Text.StringBuilder 256; [void][FuaWin]::GetWindowText($h, $sb, 256)
    $r = New-Object FuaWin+RECT; [void][FuaWin]::GetWindowRect($h, [ref]$r)
    $lines.Add(("{0}|{1}|{2}|{3}|{4},{5},{6},{7}|{8}" -f $h, $p, [int][FuaWin]::IsIconic($h), [int][FuaWin]::IsHungAppWindow($h), $r.L, $r.T, $r.R, $r.B, $sb))
  }
  return $true }
[void][FuaWin]::EnumWindows($each, [IntPtr]::Zero)
foreach ($d in $fuaDesks) { [void][FuaWin]::EnumDesktopWindows($d, $each, [IntPtr]::Zero) }
$lines
`;
}

// [rc4l] The script that saves what window hwnd shows to out as a PNG, as the compositor has it rather than GL's own back buffer, printing "SHOT|ok|width|height".
export function shotScript(hwnd, out) {
  return `${PRELUDE}
Add-Type -AssemblyName System.Drawing
$h = [IntPtr]${Number(hwnd)}
Enter-FuaDesktop $h
$r = New-Object FuaWin+RECT; [void][FuaWin]::GetClientRect($h, [ref]$r)
$bmp = New-Object System.Drawing.Bitmap ([Math]::Max(1, $r.R)), ([Math]::Max(1, $r.B))
$g = [System.Drawing.Graphics]::FromImage($bmp); $hdc = $g.GetHdc()
$ok = [FuaWin]::PrintWindow($h, $hdc, 3); $g.ReleaseHdc($hdc); $g.Dispose()
$bmp.Save('${String(out).replace(/'/g, "''")}')
"SHOT|{0}|{1}|{2}" -f [int]$ok, $r.R, $r.B
`;
}

// [rc4l] The script that sizes window hwnd to width by height where it stands, as dragging its corner does, printing "SIZED|1" when it took.
export function resizeScript(hwnd, width, height) {
  return `${PRELUDE}
$h = [IntPtr]${Number(hwnd)}
Enter-FuaDesktop $h
$r = New-Object FuaWin+RECT; [void][FuaWin]::GetWindowRect($h, [ref]$r)
"SIZED|{0}" -f [int][FuaWin]::MoveWindow($h, $r.L, $r.T, ${Number(width)}, ${Number(height)}, $true)
`;
}

// [Doruk-Aksoy] The script that posts each of messages ([message, wParam, lParam]) to each window in hwnds, in order, printing "POSTED|n"; nothing on the desktop moves.
export function postScript(hwnds, messages) {
  const posts = hwnds.flatMap((h) => messages.map(([m, w, l]) =>
    `Enter-FuaDesktop ([IntPtr]${Number(h)}); $n += [int][FuaWin]::PostMessage([IntPtr]${Number(h)}, ${Number(m)}, [IntPtr]${Number(w)}, [IntPtr]${Number(l)})`)).join("\n");
  return `${PRELUDE}
$n = 0
${posts}
"POSTED|{0}" -f $n
`;
}

export const WM_ACTIVATEAPP = 0x1c;

// [rc4l] The script that tells windows hwnds their application was switched to (active) or away from, as alt-tab does.
export function activateScript(hwnds, active) {
  return postScript(hwnds, [[WM_ACTIVATEAPP, active ? 1 : 0, 0]]);
}

// [rc4l] Process pid's game window among windows, or null.
export function gameWindowOf(windows, pid) {
  return windows.find((w) => w.pid === pid && w.kind === "game") ?? null;
}

function runPowerShell(script) {
  // [Doruk-Aksoy] Add-Type compiles with LIB's folders and fails on one that no longer exists (a Visual Studio update leaves it stale), and it needs none.
  const r = spawnSync("powershell", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-Command", script], { encoding: "utf8", env: { ...process.env, LIB: "" } });
  if (r.error) throw r.error;
  return r.stdout || "";
}

// [Doruk-Aksoy] What shotScript printed: whether the window was captured and its client area's size.
export function parseShotLine(text) {
  const line = String(text || "").split(/\r?\n/).find((l) => l.startsWith("SHOT|")) || "";
  const [, ok, width, height] = line.split("|");
  return { ok: ok === "1", width: Number(width) || 0, height: Number(height) || 0 };
}

// [Doruk-Aksoy] An xwd dump's picture as {w, h, rgb}, each pixel read in the dump's byte order through its colour masks, and on DirectColor (Xvfb's default) through the dumped colormap; null for anything but a 24- or 32-bit TrueColor or DirectColor ZPixmap.
export function parseXwd(buf) {
  if (!buf || buf.length < 100) return null;
  const field = (i) => buf.readUInt32BE(i * 4);
  const [headerSize, format, w, h, byteOrder, bpp, stride, visualClass, ncolors] = [field(0), field(2), field(4), field(5), field(7), field(11), field(12), field(13), field(19)];
  const masks = [field(14), field(15), field(16)];
  if (format !== 2 || (visualClass !== 4 && visualClass !== 5) || (bpp !== 24 && bpp !== 32)) return null;
  const start = headerSize + ncolors * 12;
  if (buf.length < start + stride * h) return null;
  // [Doruk-Aksoy] DirectColor's entry i holds each channel's colour for the value i, 16 bits each after the entry's pixel.
  const lut = visualClass === 5 && ncolors >= 256
    ? [0, 1, 2].map((c) => Array.from({ length: 256 }, (_, i) => buf[headerSize + i * 12 + 4 + c * 2])) : null;
  const shiftOf = (mask) => 31 - Math.clz32(mask & -mask);
  const bytes = bpp / 8, rgb = Buffer.alloc(w * h * 3);
  for (let y = 0; y < h; y++)
    for (let x = 0; x < w; x++) {
      const at = start + y * stride + x * bytes;
      let p = 0;
      for (let b = 0; b < bytes; b++) p += buf[at + b] * 2 ** (8 * (byteOrder === 1 ? bytes - 1 - b : b));
      masks.forEach((m, c) => {
        const v = Math.floor(p / 2 ** shiftOf(m)) & 0xff;
        rgb[(y * w + x) * 3 + c] = lut ? lut[c][v] : v;
      });
    }
  return { w, h, rgb };
}

// [Doruk-Aksoy] Process pid's visible X11 window (_NET_WM_PID, through xdotool), or null.
function x11WindowOf(pid) {
  const r = spawnSync("xdotool", ["search", "--onlyvisible", "--pid", String(pid)], { encoding: "utf8" });
  const ids = String(r.stdout || "").split(/\s+/).filter(Boolean);
  return ids.length ? ids[ids.length - 1] : null;
}

// [Doruk-Aksoy] The X11 halves of resizeEngineWindow and shotEngineWindow, where the X server holds what each window presented.
function resizeX11Window(pid, width, height) {
  const id = x11WindowOf(pid);
  return !!id && spawnSync("xdotool", ["windowsize", "--sync", id, String(width), String(height)]).status === 0;
}

function shotX11Window(pid, out) {
  const id = x11WindowOf(pid);
  if (!id) return null;
  const r = spawnSync("xwd", ["-silent", "-id", id], { maxBuffer: 1 << 28 });
  const img = r.status === 0 ? parseXwd(r.stdout) : null;
  if (img) writePNG(out, img.w, img.h, img.rgb);
  return { ok: !!img, width: img ? img.w : 0, height: img ? img.h : 0, out };
}

// [rc4l] Sizes process pid's game window to width by height, false when it has none.
export function resizeEngineWindow(pid, width, height) {
  if (process.platform === "linux") return resizeX11Window(pid, width, height);
  const target = gameWindowOf(engineWindows().windows, pid);
  return !!target && runPowerShell(resizeScript(target.hwnd, width, height)).includes("SIZED|1");
}

// [Doruk-Aksoy] Process pid's game window as the compositor (Windows) or the X server (Linux) shows it, saved to out, so a test sees what was presented rather than what the engine drew offscreen; null when it has none.
export function shotEngineWindow(pid, out) {
  if (process.platform === "linux") return shotX11Window(pid, out);
  const target = gameWindowOf(engineWindows().windows, pid);
  if (!target) return null;
  const shot = parseShotLine(runPowerShell(shotScript(target.hwnd, out)));
  return { ...shot, ok: shot.ok && !target.minimized, out };
}

// [rc4l] Tells every window of process pid its application was switched to or away from, as alt-tab does; the windows told.
export function activateEngineWindows(pid, active) {
  return postEngineMessages(pid, [[WM_ACTIVATEAPP, active ? 1 : 0, 0]]);
}

// [Doruk-Aksoy] Posts messages ([message, wParam, lParam]) to process pid's windows, or with gameOnly its game window alone, as the OS would send them; the messages posted.
export function postEngineMessages(pid, messages, { gameOnly = false } = {}) {
  const own = engineWindows().windows.filter((w) => w.pid === pid && (!gameOnly || w.kind === "game"));
  if (!own.length) return 0;
  const line = runPowerShell(postScript(own.map((w) => w.hwnd), messages)).split(/\r?\n/).find((l) => l.startsWith("POSTED|")) || "";
  return Number(line.split("|")[1]) || 0;
}

// [rc4l] The engine's windows, and with shot the first game window captured to out.
export function engineWindows({ shot = null, out = null } = {}) {
  if (process.platform !== "win32") throw new Error("fuactl window reads Windows' own window state, so it runs on Windows only");
  const windows = parseWindowLines(runPowerShell(listScript()));
  if (!shot) return { windows };
  const target = windows.find((w) => w.kind === "game");
  if (!target) return { windows, shot: null };
  const taken = parseShotLine(runPowerShell(shotScript(target.hwnd, out)));
  return { windows, shot: { hwnd: target.hwnd, out, ...taken, ok: taken.ok && !target.minimized } };
}
