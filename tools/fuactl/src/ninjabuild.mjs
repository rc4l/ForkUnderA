// [Doruk-Aksoy] Windows builds with Ninja and ccache: a build folder made from another one's settings, and the compiler environment both need (docs/windows-ninja-build.md).
import { spawnSync } from "node:child_process";
import fs from "node:fs";
import path from "node:path";

// [Doruk-Aksoy] What a build, configure or test run may print before Node stops it: a build from an empty tree prints far past spawnSync's 1 MB default, and the cut-off build left its compilers running.
export const TOOL_OUTPUT_LIMIT = 1 << 28;

const slashes = (p) => String(p).replace(/\\/g, "/");
const inside = (value, dir) => `${slashes(value).toLowerCase()}/`.includes(`${slashes(dir).toLowerCase().replace(/\/+$/, "")}/`);

// [Doruk-Aksoy] The first Visual Studio 2022 edition that has `file`, or null: the full editions install under Program Files, Build Tools under Program Files (x86).
export function visualStudioWith(file, env = process.env, exists = fs.existsSync) {
  const roots = [env.ProgramFiles || "C:/Program Files", env["ProgramFiles(x86)"] || "C:/Program Files (x86)"];
  return roots.flatMap((r) => ["Community", "Professional", "Enterprise", "BuildTools"].map((e) => path.join(r, "Microsoft Visual Studio/2022", e))).find((d) => exists(path.join(d, file))) || null;
}

// [Doruk-Aksoy] The Visual Studio 2022 whose C++ compiler a Ninja build uses, or null.
export function pickVisualStudio(env = process.env, exists = fs.existsSync) { return visualStudioWith("VC/Auxiliary/Build/vcvars64.bat", env, exists); }

// [Doruk-Aksoy] The ccache a build uses: FUACTL_CCACHE ("0" for none), else PATH's, else winget's, which a shell opened before the install does not have on its PATH.
export function pickCcache(env = process.env, exists = fs.existsSync) {
  if (env.FUACTL_CCACHE === "0") return null;
  if (env.FUACTL_CCACHE) return env.FUACTL_CCACHE;
  const dirs = (env.PATH || env.Path || "").split(";").filter(Boolean);
  if (env.LOCALAPPDATA) dirs.push(path.join(env.LOCALAPPDATA, "Microsoft/WinGet/Links"));
  return dirs.map((d) => path.join(d, "ccache.exe")).find((f) => exists(f)) || null;
}

// [Doruk-Aksoy] The help text of a carried setting, by which a folder made from this one knows it was set by hand.
const CARRIED = "Carried over by fuactl build --ninja";

// [Doruk-Aksoy] A CMakeCache.txt as name -> { type, value, help }.
export function parseCMakeCache(text) {
  const out = new Map();
  let help = "";
  for (const line of text.split(/\r?\n/)) {
    if (line.startsWith("//")) { help += line.slice(2); continue; }
    const m = /^(?:"([^"]+)"|([^#/:=][^:=]*)):([A-Z]+)=(.*)$/.exec(line);
    if (m) out.set(m[1] || m[2], { type: m[3], value: m[4], help });
    help = "";
  }
  return out;
}

export function readCMakeCache(dir) {
  const file = path.join(dir, "CMakeCache.txt");
  return fs.existsSync(file) ? parseCMakeCache(fs.readFileSync(file, "utf8")) : null;
}

export function isNinja(cache) { return /^Ninja/.test(cache?.get("CMAKE_GENERATOR")?.value || ""); }

const OWN_OPTION = /^(FUA_|ZX_|FORCE_INTERNAL_|NO_(FMOD|OPENAL)$|OPENSSL_USE_STATIC_LIBS$|ZDOOM_EXE_NAME$|CMAKE_PREFIX_PATH$|CMAKE_POLICY_VERSION_MINIMUM$|CMAKE_C(XX)?_FLAGS$)/;
const TOOL_FOUND = /^(CMAKE_|pkgcfg_|MSVC_REDIST_DIR$|COVERAGE_COMMAND$)/;

// [Doruk-Aksoy] What a new build folder takes from another's cache: the options set by hand, our own options and the libraries found, never a path inside the old build folder; a path inside the old checkout moves to the new one when it is there too.
export function carriedSettings(cache, { seedDir, seedRoot, root, exists = fs.existsSync }) {
  const out = [];
  for (const [name, { type, value, help }] of cache) {
    if (type === "INTERNAL" || type === "STATIC" || !value || /-NOTFOUND$/.test(value)) continue;
    const own = OWN_OPTION.test(name) || ((type === "UNINITIALIZED" || help === CARRIED) && !TOOL_FOUND.test(name));
    // [Doruk-Aksoy] By its value, not its type: a library given with -D or a -C script may be a plain STRING.
    const found = type !== "BOOL" && !TOOL_FOUND.test(name) && value.split(";").every((v) => /^[A-Za-z]:[\\/]/.test(v));
    if (!(own || found) || value.split(";").some((v) => inside(v, seedDir))) continue;
    const moved = value.split(";").map((v) => {
      if (!inside(v, seedRoot)) return slashes(v) === v || !/^[A-Za-z]:\\/.test(v) ? v : slashes(v);
      const here = `${slashes(root).replace(/\/+$/, "")}/${slashes(v).slice(slashes(seedRoot).replace(/\/+$/, "").length + 1)}`;
      return exists(here) ? here : slashes(v);
    }).join(";");
    out.push({ name, type: type === "UNINITIALIZED" ? "STRING" : type, value: moved });
  }
  return out;
}

// [Doruk-Aksoy] Settings as a cmake -C script, since a static library list alone is longer than a command line may be.
export function initialCacheScript(settings) {
  return settings.map(({ name, type, value }) => `set(${name} [==[${value}]==] CACHE ${type} "${CARRIED}" FORCE)\n`).join("");
}

// [Doruk-Aksoy] cmake's arguments for a new Ninja folder: Release alone, since two configurations cannot share the servercommands.cpp the build generates into the source tree.
export function ninjaConfigureArgs({ source, dir, script, ninja, ccache, set = [] }) {
  const args = ["-S", source, "-B", dir, "-G", "Ninja Multi-Config", ...(script ? ["-C", script] : []), `-DCMAKE_MAKE_PROGRAM=${slashes(ninja)}`,
    "-DCMAKE_CONFIGURATION_TYPES=Release", "-DCMAKE_TRY_COMPILE_CONFIGURATION=Release"];
  for (const lang of ["C", "CXX"]) args.push(ccache ? `-DCMAKE_${lang}_COMPILER_LAUNCHER=${slashes(ccache)}` : `-UCMAKE_${lang}_COMPILER_LAUNCHER`);
  return [...args, ...set.map((s) => `-D${s}`)];
}

// [Doruk-Aksoy] --set's NAME=VALUE options for cmake, whose values may hold commas of their own.
export function parseSettings(text) {
  if (!text) return [];
  const out = String(text).split(/,(?=[A-Za-z_][\w-]*=)/);
  for (const s of out) if (!/^[A-Za-z_][\w-]*=/.test(s)) throw new Error(`--set takes NAME=VALUE, not "${s}"`);
  return out;
}

// [Doruk-Aksoy] ccache's settings for a checkout, each only where the environment has none: paths hash relative to the checkout, so every worktree shares one cache.
export function ccacheEnv(root, env = process.env) {
  const ours = { CCACHE_BASEDIR: path.resolve(root), CCACHE_NOHASHDIR: "1", CCACHE_SLOPPINESS: "pch_defines,time_macros" };
  return Object.fromEntries(Object.entries(ours).filter(([k]) => !env[k]));
}

// [Doruk-Aksoy] `set`'s output as an object, its PATH under one name.
export function parseEnvBlock(text) {
  const out = {};
  for (const line of text.split(/\r?\n/)) {
    const at = line.indexOf("=");
    if (at > 0) out[/^path$/i.test(line.slice(0, at)) ? "PATH" : line.slice(0, at)] = line.slice(at + 1);
  }
  return out;
}

// [Doruk-Aksoy] Visual Studio's x64 compiler environment, asked for with Windows' own PATH alone, since vcvars64.bat fails on a very long one.
export function msvcEnv(vs, env = process.env, run = spawnSync) {
  const win = env.SystemRoot || "C:\\Windows";
  const keep = ["SystemRoot", "SystemDrive", "ComSpec", "TEMP", "TMP", "ProgramFiles", "ProgramFiles(x86)", "ProgramData", "CommonProgramFiles"];
  const base = Object.fromEntries(keep.filter((k) => env[k]).map((k) => [k, env[k]]));
  const system = [`${win}\\System32`, win, `${win}\\System32\\Wbem`, `${win}\\System32\\WindowsPowerShell\\v1.0`].join(";");
  const bat = path.join(vs, "VC/Auxiliary/Build/vcvars64.bat");
  const r = run(env.ComSpec || "cmd.exe", ["/d", "/s", "/c", `"call "${bat}" >nul && set"`], { env: { ...base, PATH: system }, encoding: "utf8", windowsVerbatimArguments: true });
  const got = parseEnvBlock(r.stdout || "");
  if (r.status !== 0 || !got.VCToolsVersion || !got.INCLUDE || !got.LIB) throw new Error(`${bat} did not set up the compiler: ${(r.stderr || "no VCToolsVersion").trim().slice(0, 300)}`);
  return { ...got, PATH: got.PATH.split(";").filter((d) => d && !system.split(";").includes(d)).join(";") };
}

// [Doruk-Aksoy] The whole environment a Ninja configure or build runs in: the caller's, Visual Studio's compiler ahead of any other on PATH, and ccache's settings.
export function ninjaEnv(root, vs, env = process.env, run = spawnSync) {
  const msvc = msvcEnv(vs, env, run);
  const { PATH, Path, ...rest } = env;
  return { ...rest, ...Object.fromEntries(["INCLUDE", "LIB", "LIBPATH", "VCToolsVersion", "VCToolsInstallDir", "VCINSTALLDIR", "WindowsSdkDir", "WindowsSDKVersion"].filter((k) => msvc[k]).map((k) => [k, msvc[k]])),
    PATH: `${msvc.PATH};${PATH || Path || ""}`, ...ccacheEnv(root, env), DXSDK_DIR: path.join(root, "dxsdk") };
}

// [Doruk-Aksoy] pkg-config's search path from the carried CMAKE_PREFIX_PATH, with the empty first entry src/CMakeLists.txt's own prefix needs; without it the engine is built without FFmpeg.
export function pkgConfigPath(settings, exists = fs.existsSync) {
  const prefixes = (settings.find((s) => s.name === "CMAKE_PREFIX_PATH")?.value || "").split(";").filter(Boolean);
  const dirs = prefixes.map((p) => path.join(p, "lib/pkgconfig")).filter((d) => exists(d)).map(slashes);
  return dirs.length ? `;${dirs.join(";")}` : null;
}

// [Doruk-Aksoy] The checkout a worktree belongs to, whose build folder a new worktree's takes its settings from.
export function mainCheckout(root, run = spawnSync) {
  const r = run("git", ["-C", root, "rev-parse", "--path-format=absolute", "--git-common-dir"], { encoding: "utf8" });
  return r.status === 0 && r.stdout.trim() ? path.dirname(r.stdout.trim()) : null;
}

// [Doruk-Aksoy] The build folder whose settings a new one takes: the one named, else this checkout's own, else the main checkout's.
export function pickSeed(root, from, { exists = fs.existsSync, main = mainCheckout } = {}) {
  const configured = (d) => exists(path.join(d, "CMakeCache.txt"));
  if (from) {
    const dir = [from, path.join(from, "build-win")].find(configured);
    if (!dir) throw new Error(`--from ${from}: no CMakeCache.txt there or in its build-win`);
    return path.resolve(dir);
  }
  const mainRoot = main(root);
  const dirs = [path.join(root, "build-win"), ...(mainRoot ? [path.join(mainRoot, "build-win")] : [])];
  return dirs.find(configured) || null;
}

// [Doruk-Aksoy] The files a build does not make that a run from the folder needs beside the engine: the runtime DLLs and an IWAD.
export function keptBesideEngine(names) { return names.filter((f) => /\.(dll|wad)$/i.test(f)); }

// [Doruk-Aksoy] The submodules .gitmodules names that a new worktree has not checked out yet.
export function missingSubmodules(root, { exists = fs.existsSync, gitmodules = null } = {}) {
  const file = path.join(root, ".gitmodules");
  const text = gitmodules ?? (exists(file) ? fs.readFileSync(file, "utf8") : "");
  return [...text.matchAll(/^\s*path\s*=\s*(.+?)\s*$/gm)].map((m) => m[1]).filter((p) => !exists(path.join(root, p, "CMakeLists.txt")));
}

// [Doruk-Aksoy] What a new worktree lacks before it can configure: its submodules, and the DirectX headers (dxsdk) as a copy of the seed checkout's, since a link there would take the original with it when the worktree is deleted.
export function prepareWorktree(root, seedRoot, log, { run = spawnSync, missing = missingSubmodules, exists = fs.existsSync, copy = (a, b) => fs.cpSync(a, b, { recursive: true, dereference: true }) } = {}) {
  const lacking = missing(root);
  if (lacking.length) {
    log(`checking out ${lacking.join(", ")} (a few minutes)`);
    const r = run("git", ["-C", root, "submodule", "update", "--init", "--recursive"], { encoding: "utf8", maxBuffer: TOOL_OUTPUT_LIMIT });
    if (r.status !== 0) throw new Error(`git submodule update --init --recursive failed: ${(r.stderr || "").trim().split(/\r?\n/).pop()}`);
  }
  const from = seedRoot && path.join(seedRoot, "dxsdk"), to = path.join(root, "dxsdk");
  if (from && !exists(to) && exists(from)) {
    log(`copying dxsdk from ${seedRoot}`);
    copy(from, to);
  }
}

function runCmake(cm, args, env, logFile) {
  const r = spawnSync(cm, args, { encoding: "utf8", maxBuffer: TOOL_OUTPUT_LIMIT, env });
  const out = (r.stdout || "") + (r.stderr || "");
  fs.writeFileSync(logFile, out);
  return { ok: r.status === 0 && !r.error, out };
}

// [Doruk-Aksoy] Make build-win a Ninja folder: a Visual Studio one is renamed build-win-vs, never deleted, and comes back if the new one does not configure.
export function switchToNinja({ root, cmake, from = null, set = [], log = console.error, env = process.env }) {
  const dir = path.join(root, "build-win"), old = path.join(root, "build-win-vs");
  const vs = pickVisualStudio(env);
  if (!vs) throw new Error("no Visual Studio 2022 with C++ tools found, whose compiler and Ninja the build uses");
  const ninja = path.join(vs, "Common7/IDE/CommonExtensions/Microsoft/CMake/Ninja/ninja.exe");
  if (!fs.existsSync(ninja)) throw new Error("Visual Studio has no Ninja: add \"C++ CMake tools for Windows\" in its installer");
  const ccache = pickCcache(env);
  log(ccache ? `ccache: ${ccache}` : "ccache: not found, so a new checkout compiles everything (winget install Ccache.Ccache)");
  const source = path.join(root, "src/zandronum"), buildEnv = ninjaEnv(root, vs, env);
  const cache = readCMakeCache(dir);

  const seedDir = isNinja(cache) && !from ? dir : pickSeed(root, from);
  prepareWorktree(root, seedDir && path.dirname(seedDir), log);
  const settings = seedDir ? carriedSettings(readCMakeCache(seedDir), { seedDir, seedRoot: path.dirname(seedDir), root }) : [];
  log(seedDir ? `settings: ${settings.length} from ${seedDir}` : "settings: CMake's defaults, as no configured build folder was found (name one with --from)");
  const pkg = pkgConfigPath(settings);
  if (pkg && !env.PKG_CONFIG_PATH) buildEnv.PKG_CONFIG_PATH = pkg;

  const moved = fs.existsSync(dir) && !isNinja(cache);
  if (moved) {
    if (fs.existsSync(old)) throw new Error(`${old} already exists: move it away, as build-win is kept there`);
    try { fs.renameSync(dir, old); }
    catch (e) { throw new Error(`could not rename ${dir} (${e.code}): quit the engine, build or shell that uses it`); }
    log(`the Visual Studio folder is now ${old}`);
  }
  fs.mkdirSync(dir, { recursive: true });
  const script = path.join(dir, "carried-settings.cmake"), logFile = path.join(root, "build-win", "configure.log");
  fs.writeFileSync(script, initialCacheScript(settings.length ? settings : [{ name: "FUA_MCP_BRIDGE", type: "BOOL", value: "ON" }]));
  const { ok, out } = runCmake(cmake, ninjaConfigureArgs({ source, dir, script, ninja, ccache, set }), buildEnv, logFile);
  if (!ok) {
    const failed = path.join(root, "build-win-failed");
    log(out.split(/\r?\n/).filter((l) => /CMake Error|error:/i.test(l)).slice(0, 10).join("\n"));
    if (moved) {
      fs.rmSync(failed, { recursive: true, force: true });
      fs.renameSync(dir, failed);
      fs.renameSync(old, dir);
    }
    throw new Error(`the Ninja folder did not configure (${path.join(moved ? failed : dir, "configure.log")})${moved ? "; build-win is the Visual Studio folder again" : ""}`);
  }
  const beside = path.join(moved ? old : seedDir || dir, "Release");
  if (beside !== path.join(dir, "Release") && fs.existsSync(beside)) {
    fs.mkdirSync(path.join(dir, "Release"), { recursive: true });
    for (const f of keptBesideEngine(fs.readdirSync(beside))) fs.copyFileSync(path.join(beside, f), path.join(dir, "Release", f));
  }
  log(`${dir} builds with Ninja`);
}
