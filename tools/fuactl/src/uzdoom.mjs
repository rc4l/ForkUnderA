// [Doruk-Aksoy] UZDoom side by side: run a pk3 in a UZDoom build, on a hidden desktop of its own so no window of it ever shows, muted, on a config of its own, and read what it logged,
// so a port can be checked against upstream's behaviour as well as its code.
import fs from "node:fs";
import path from "node:path";
import { spawn, spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { decodePNG, isBlankImage, pngSize } from "./pngcore.mjs";
import { launchRenderer, launchBackendApi, BACKEND_API_NAMES } from "./capture.mjs";

const HERE = path.dirname(fileURLToPath(import.meta.url));
// [Doruk-Aksoy] The repository's Freedoom 2, found here rather than from template.mjs, which imports this module through uzdoomvantage.mjs.
const FREEDOOM2 = path.resolve(HERE, "../../freedoom/freedoom2.wad");

// [Doruk-Aksoy] The UZDoom to run: FUACTL_UZDOOM, else a Release build in a UZDoom-build folder beside the repository.
export function uzdoomExe(env = process.env) {
  return env.FUACTL_UZDOOM || path.resolve(HERE, "../../../../UZDoom-build/Release/uzdoom.exe");
}

// [Doruk-Aksoy] UZDoom's +logfile takes a bare name and writes log-<name>.txt in its working directory; a path makes it print "Could not start log".
export const LOG_NAME = "uzdoom";
// [Doruk-Aksoy] A release (4.14.3) writes the bare name itself, so whichever is there is the log, master's name when neither is.
export const logFileIn = (dir, exists = fs.existsSync) => {
  const master = path.join(dir, `log-${LOG_NAME}.txt`), release = path.join(dir, LOG_NAME);
  return !exists(master) && exists(release) ? release : master;
};

// [Doruk-Aksoy] UZDoom's backends by vid_preferbackend's value; Vulkan by default.
export const UZDOOM_BACKENDS = Object.freeze({ gl: 0, vulkan: 1 });
// [Doruk-Aksoy] Muted, with UZDoom's autoloaded lights.pk3 left on, as ours autoloads the same lights.pk3 (features/stock-extras).
export const UZDOOM_SWITCHES = Object.freeze(["-nosound", "-nomusic"]);

// [Doruk-Aksoy] The command line: the IWAD, the pk3, a config in `dir` so no one's settings change the run, muted, windowed, on `backend`, running though its window is
// never active (i_pauseinbackground stops the game otherwise, and vid_activeinbackground stops the drawing), then the map and one command chain.
// The chain is one string: UZDoom's `wait` only delays the rest of its own string, so "+wait 70 +quit" quits at once.
// The map is loaded a tic in, by that string, since a leading +map is a startup warp, after which UZDoom's OpenGL draws black, and takes the whole string as the map's name.
// [Doruk-Aksoy] No -width or -height, which UZDoom ignores: vid_setsize sets its client area to PARITY_SIZE (win_w/win_h in the ini are the whole window, frame included, which drew 1008x601).
// [Doruk-Aksoy] `files` load after `pk3`, each with -file, and `size` sets the client area, PARITY_SIZE unless a harness pictures at another.
export function uzdoomCommandLine({ exe, iwad = FREEDOOM2, pk3, files = [], map, chain, dir, backend = "vulkan", extra = [], size = PARITY_SIZE }) {
  if (!(backend in UZDOOM_BACKENDS)) throw new Error(`no UZDoom backend ${backend} (${Object.keys(UZDOOM_BACKENDS).join(", ")})`);
  const q = (s) => `"${s}"`;
  return [q(exe), "-iwad", q(iwad), ...[pk3, ...files].filter(Boolean).flatMap((f) => ["-file", q(f)]), "-config", q(path.join(dir, "uzdoom.ini")), ...UZDOOM_SWITCHES,
    "+vid_fullscreen", 0, "+vid_preferbackend", UZDOOM_BACKENDS[backend], "+queryiwad", 0, "+i_pauseinbackground", 0,
    "+vid_activeinbackground", 1, "+vid_setsize", size.width, size.height,
    "+screenshot_dir", q(dir), "+screenshot_type", "png", "+logfile", LOG_NAME, ...extra, `+wait 1;map ${map};${chain}`].join(" ");
}

// [Doruk-Aksoy] The picture size every parity shot is taken at on both engines; UZDoom shot 1520x825 against our 1024x640 before its ini gave it this.
export const PARITY_SIZE = Object.freeze({ width: 1024, height: 640 });
// [Doruk-Aksoy] The light and fog modes both engines are pinned to for a parity shot, UZDoom's own defaults (mode 8, radial fog), as the engines default differently.
export const MATCHED_LIGHTING = Object.freeze({ ours: Object.freeze({ r_lightmode: 8, r_fogmode: 2 }), uzdoom: Object.freeze({ gl_lightmode: 1, gl_fogmode: 2 }) });
// [Doruk-Aksoy] The screen both engines are framed the same on: no status bar or HUD (UZDoom's full status bar shortened its view against our fullscreen HUD) and no console messages over the picture.
export const MATCHED_FRAMING = Object.freeze({ screenblocks: 12, show_messages: 0 });
// [Doruk-Aksoy] The texture filtering both engines are pinned to, ours by default (nearest, no mips), which UZDoom draws alike; its own default (mode 6, anisotropy 16) read as 5% less light on grainy floors.
export const MATCHED_FILTERING = Object.freeze({ ours: Object.freeze({ r_texture_filter: 0, r_texture_filter_anisotropic: 1 }), uzdoom: Object.freeze({ gl_texture_filter: 0, gl_texture_filter_anisotropic: 1 }) });
// [Doruk-Aksoy] Every setting one side (`ours` or `uzdoom`) is pinned to for a parity picture; a harness that sweeps light modes itself leaves `lighting` out.
export function matchedCvars(side, { lighting = true } = {}) {
  if (!(side in MATCHED_FILTERING)) throw new Error(`no parity side ${side} (ours, uzdoom)`);
  return { ...MATCHED_FRAMING, ...(lighting ? MATCHED_LIGHTING[side] : {}), ...MATCHED_FILTERING[side] };
}
// [Doruk-Aksoy] Why a parity picture is not PARITY_SIZE (`who` names whose), or null; two pictures of different sizes measure different things.
export function pictureSizeFault(file, who, size = PARITY_SIZE, read = (f) => pngSize(fs.readFileSync(f).subarray(0, 32))) {
  const got = read(file);
  if (!got) return `${who} picture ${file} is no PNG`;
  return got.width === size.width && got.height === size.height ? null : `${who} picture is ${got.width}x${got.height}, not ${size.width}x${size.height} (${file})`;
}
// [Doruk-Aksoy] UZDoom's ini, seeded before it starts: win_w and win_h start its window near PARITY_SIZE before vid_setsize sets the client area exactly.
export function uzdoomIni({ width = PARITY_SIZE.width, height = PARITY_SIZE.height } = {}) {
  return `[GlobalSettings]
win_w=${width}
win_h=${height}
vid_fullscreen=false
`;
}
// [Doruk-Aksoy] One UZDoom run's tries: yields each launch as run's arguments, and returns the log ("" when none) and the folder it ran in, trying again when no log came, as UZDoom now and then stalls at start.
function* uzdoomTries({ exe = uzdoomExe(), iwad, pk3, files = [], map = "MAP01", chain, dir, backend = "vulkan", extra = [], size = PARITY_SIZE, ini = "", tries = 2, timeoutMs = 60000 }) {
  if (!fs.existsSync(exe)) throw new Error(`no UZDoom at ${exe}; build it or set FUACTL_UZDOOM`);
  for (let attempt = 0; attempt < tries; attempt++) {
    const at = tries > 1 ? path.join(dir, `try${attempt + 1}`) : dir;
    fs.mkdirSync(at, { recursive: true });
    fs.writeFileSync(path.join(at, "uzdoom.ini"), uzdoomIni(size) + ini);
    // [Kaori-Chani] Bypassing the execution policy, which on a restricted box refuses the launcher.
    yield ["powershell", ["-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
      path.join(HERE, "uzdoom-launch.ps1"), "-Exe", exe, "-Dir", at,
      "-TimeoutMs", String(timeoutMs)],
      { encoding: "utf8", env: { ...process.env, FUACTL_LAUNCH_CMDLINE: uzdoomCommandLine({ exe, ...(iwad ? { iwad } : {}), pk3, files, map, chain, dir: at, backend, extra, size }) } }];
    const log = logFileIn(at);
    if (fs.existsSync(log)) return { log: fs.readFileSync(log, "utf8"), dir: at };
  }
  return { log: "", dir };
}

// [Doruk-Aksoy] Runs UZDoom on `map` of `pk3` and `files` with `chain`, in `dir`, with `ini` added to its config, and returns its log and the folder it ran in, holding this whole process until it quits.
export function runUzdoomIn({ run = spawnSync, ...opts }) {
  const tries = uzdoomTries(opts);
  let step;
  while (!(step = tries.next()).done) run(...step.value);
  return step.value;
}

// [Doruk-Aksoy] runUzdoomIn's log alone.
export function runUzdoom(opts) {
  return runUzdoomIn(opts).log;
}

// [Doruk-Aksoy] Runs a program to its end while this process goes on; a program that cannot start settles too, as spawnSync's does.
export function runBesideUs(cmd, args, opts) {
  return new Promise((resolve) => spawn(cmd, args, { ...opts, stdio: "ignore" }).once("error", resolve).once("close", resolve));
}

// [Doruk-Aksoy] runUzdoomIn for a scenario, whose suite runs others in the same process: held by spawnSync, they timed out on answers their engines had sent.
export async function runUzdoomBesideIn({ run = runBesideUs, ...opts }) {
  const tries = uzdoomTries(opts);
  let step;
  while (!(step = tries.next()).done) await run(...step.value);
  return step.value;
}

// [Doruk-Aksoy] runUzdoomBesideIn's log alone.
export async function runUzdoomBeside(opts) {
  return (await runUzdoomBesideIn(opts)).log;
}

// [Doruk-Aksoy] The newest PNG anywhere under `dir`, or null.
export function newestPng(dir) {
  let best = null;
  for (const entry of fs.readdirSync(dir, { withFileTypes: true, recursive: true })) {
    if (!entry.isFile() || !entry.name.endsWith(".png")) continue;
    const file = path.join(entry.parentPath ?? entry.path, entry.name);
    const at = fs.statSync(file).mtimeMs;
    if (!best || at > best.at) best = { file, at };
  }
  return best ? best.file : null;
}

// [Doruk-Aksoy] Whether UZDoom's log says it entered `map`: its "MAP01 - name" line, which a title screen or a map it could not find never prints.
export function uzdoomEntered(log, map) {
  return log.split(/\r?\n/).some((l) => l.toUpperCase().startsWith(`${map.toUpperCase()} - `));
}

// [Doruk-Aksoy] UZDoom's screenshot of `map` with `pk3` loaded, `wait` tics in, without the crosshair or weapon; its path, or an error saying what UZDoom logged, that it never entered the map, or that the picture is blank.
export function uzdoomScreenshot({ pk3, map, dir, wait = 70, extra = ["+crosshair", 0, "+r_drawplayersprites", 0], blank = (file) => isBlankImage(decodePNG(file)), sizeFault = pictureSizeFault, ...rest }) {
  const log = runUzdoom({ pk3, map, dir, chain: `wait ${wait};screenshot;wait 35;quit`, extra, ...rest });
  const png = newestPng(dir);
  const tail = log.split("\n").slice(-8).join("\n");
  if (!png) throw new Error(`UZDoom gave no screenshot of ${map} in ${dir}:\n${tail}`);
  if (!uzdoomEntered(log, map)) throw new Error(`UZDoom never entered ${map}, so ${png} is not of it:\n${tail}`);
  if (blank(png)) throw new Error(`UZDoom's ${rest.backend || "vulkan"} picture of ${map} is blank (${png})`);
  const wrong = sizeFault(png, "UZDoom's");
  if (wrong) throw new Error(wrong);
  return png;
}

// [Doruk-Aksoy] Our backend's APIs a parity harness runs against UZDoom: --api vulkan or opengl for one, both by default, as every test runs OpenGL beside Vulkan.
export function parityApis(args = []) {
  const i = args.indexOf("--api");
  const asked = i >= 0 ? args[i + 1] : "both";
  if (asked === "both") return ["vulkan", "opengl"];
  if (asked === "vulkan" || asked === "opengl") return [asked];
  throw new Error(`--api takes vulkan, opengl or both, not ${asked}`);
}

// [Doruk-Aksoy] The UZDoom backend a harness is judged against: --uzdoom-backend gl or vulkan, OpenGL by default, the reference parity is judged against first (UZDOOM_BACKENDS).
export function parityUzdoomBackend(args = []) {
  const i = args.indexOf("--uzdoom-backend");
  const asked = i >= 0 ? args[i + 1] : "gl";
  if (!(asked in UZDOOM_BACKENDS)) throw new Error(`--uzdoom-backend takes ${Object.keys(UZDOOM_BACKENDS).join(" or ")}, not ${asked}`);
  return asked;
}

// [Doruk-Aksoy] What `dumprenderer` must name for our launch on each API a harness asks for.
export const OUR_API_NAMES = BACKEND_API_NAMES;

// [Doruk-Aksoy] Why our launch is not on `api` by its `dumprenderer` answer (a build without the OpenGL device ignores -opengl and runs Vulkan), or null when it is.
export function ourApiFault(api, probe) {
  const got = launchRenderer(probe) === "vulkan" ? launchBackendApi(probe) : null;
  return got === OUR_API_NAMES[api] ? null : `our launch asked for ${api} and runs ${got || launchRenderer(probe) || "no renderer"}; does this build have the ${api} device?`;
}
