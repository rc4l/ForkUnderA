import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { carriedSettings, ccacheEnv, initialCacheScript, isNinja, keptBesideEngine, mainCheckout, missingSubmodules, msvcEnv, ninjaConfigureArgs, ninjaEnv, parseCMakeCache, parseEnvBlock, parseSettings, pickCcache, pickSeed, pickVisualStudio, pkgConfigPath, prepareWorktree, readCMakeCache } from "../src/ninjabuild.mjs";
import { buildErrors, compile, configureWith, needsNinjaSwitch } from "../src/shot.mjs";
import { tempDir } from "../src/tempdir.mjs";

const slash = (p) => p.replace(/\\/g, "/");
const CACHE = [
  "# a comment", "//Help text", "CMAKE_GENERATOR:INTERNAL=Visual Studio 17 2022", "FUA_MCP_BRIDGE:BOOL=ON", "SPIRV_WERROR:BOOL=ON",
  "NO_FMOD:UNINITIALIZED=ON", "CMAKE_PREFIX_PATH:UNINITIALIZED=C:\\libs\\static", "CMAKE_CXX_FLAGS:STRING=/DWIN32 /EHsc", "CMAKE_LINKER:FILEPATH=C:/VS/link.exe",
  "GLEW_LIBRARY:FILEPATH=C:/libs/static/lib/libglew32.lib", "OPUS_LIBRARIES:STRING=C:/libs/opus.lib", "CMAKE_CONFIGURATION_TYPES:UNINITIALIZED=Debug", "FLUID_LIBRARY:FILEPATH=FLUID_LIBRARY-NOTFOUND", "ZDOOM_OUTPUT_DIR:PATH=C:/old/build-win",
  "D3D_INCLUDE_DIR:PATH=C:/old/dxsdk/Include", "SND:FILEPATH=C:/libs/a.lib;C:/old/dxsdk/Lib/b.lib", "OTHER:FILEPATH=C:/old/only-there/c.lib", "BINDIR:PATH=bin",
  "pkgcfg_lib_FFMPEG_avcodec:FILEPATH=C:/libs/avcodec.lib", "\"odd:name\":STRING=x", ""].join("\r\n");

test("a CMake cache is read by name, and its generator says whether it is Ninja's", () => {
  const c = parseCMakeCache(CACHE);
  assert.deepEqual(c.get("CMAKE_GENERATOR"), { type: "INTERNAL", value: "Visual Studio 17 2022", help: "Help text" });
  assert.deepEqual(c.get("NO_FMOD"), { type: "UNINITIALIZED", value: "ON", help: "" });
  assert.equal(c.get("odd:name").value, "x");
  assert.equal(isNinja(c), false);
  assert.equal(isNinja(parseCMakeCache("CMAKE_GENERATOR:INTERNAL=Ninja Multi-Config")), true);
  assert.equal(isNinja(null), false);
  assert.equal(readCMakeCache(tempDir("fuactl-nocache-")), null);
});

test("a new build folder takes the hand-set options, ours and the libraries found, never a path inside the old folder", () => {
  const got = carriedSettings(parseCMakeCache(CACHE), { seedDir: "C:/old/build-win", seedRoot: "C:/old", root: "D:\\new", exists: (p) => p.startsWith("D:/new/dxsdk") });
  assert.deepEqual(Object.fromEntries(got.map((s) => [s.name, s.value])), {
    FUA_MCP_BRIDGE: "ON", NO_FMOD: "ON", CMAKE_PREFIX_PATH: "C:/libs/static", CMAKE_CXX_FLAGS: "/DWIN32 /EHsc", GLEW_LIBRARY: "C:/libs/static/lib/libglew32.lib", OPUS_LIBRARIES: "C:/libs/opus.lib",
    D3D_INCLUDE_DIR: "D:/new/dxsdk/Include", SND: "C:/libs/a.lib;D:/new/dxsdk/Lib/b.lib", OTHER: "C:/old/only-there/c.lib",
  });
  assert.equal(got.find((s) => s.name === "NO_FMOD").type, "STRING", "UNINITIALIZED is no type set() takes");
  // [Doruk-Aksoy] A checkout whose name starts with the old one's is another checkout, not a folder inside it.
  const near = carriedSettings(parseCMakeCache("A:PATH=C:/old-two/x"), { seedDir: "C:/old/build-win", seedRoot: "C:/old", root: "D:/new", exists: () => true });
  assert.equal(near[0].value, "C:/old-two/x");
  assert.equal(initialCacheScript([{ name: "A", type: "STRING", value: "C:/a;b \"c\"" }]), "set(A [==[C:/a;b \"c\"]==] CACHE STRING \"Carried over by fuactl build --ninja\" FORCE)\n");
});

// [Doruk-Aksoy] A folder made from a carried one lost OPENSSL_USE_STATIC_LIBS, a plain STRING by then, and the server registry did not link.
test("a hand-set option survives being carried from one Ninja folder to the next", () => {
  const where = { seedDir: "C:/old/build-win", seedRoot: "C:/old", root: "C:/old", exists: () => true };
  const next = (text) => carriedSettings(parseCMakeCache(text), where).map((s) => s.name);
  assert.deepEqual(next("OPENSSL_USE_STATIC_LIBS:STRING=ON\nNO_OPENAL:STRING=OFF"), ["OPENSSL_USE_STATIC_LIBS", "NO_OPENAL"]);
  assert.deepEqual(next("//Carried over by fuactl build --ninja\nMY_OWN:STRING=1\n\n//Something else\nTHEIRS:STRING=1"), ["MY_OWN"]);
});

test("a Ninja folder is configured for Release alone, and with ccache only when there is one", () => {
  const base = { source: "S", dir: "B", script: "I", ninja: "C:\\VS\\ninja.exe" };
  const args = ninjaConfigureArgs({ ...base, ccache: "C:\\cc\\ccache.exe" });
  assert.deepEqual(args.slice(0, 8), ["-S", "S", "-B", "B", "-G", "Ninja Multi-Config", "-C", "I"]);
  assert.ok(args.includes("-DCMAKE_CONFIGURATION_TYPES=Release") && args.includes("-DCMAKE_MAKE_PROGRAM=C:/VS/ninja.exe"));
  assert.ok(args.includes("-DCMAKE_C_COMPILER_LAUNCHER=C:/cc/ccache.exe") && args.includes("-DCMAKE_CXX_COMPILER_LAUNCHER=C:/cc/ccache.exe"));
  const plain = ninjaConfigureArgs({ ...base, script: null, ccache: null });
  assert.ok(plain.includes("-UCMAKE_CXX_COMPILER_LAUNCHER") && !plain.some((a) => /ccache/.test(a)) && !plain.includes("-C"));
});

test("ccache is FUACTL_CCACHE's, PATH's, then winget's, and 0 turns it off", () => {
  const env = { PATH: "C:\\one;C:\\two", LOCALAPPDATA: "C:\\local" }, at = (...ok) => (f) => ok.includes(slash(f));
  assert.equal(slash(pickCcache(env, at("C:/two/ccache.exe", "C:/local/Microsoft/WinGet/Links/ccache.exe"))), "C:/two/ccache.exe");
  assert.equal(slash(pickCcache(env, at("C:/local/Microsoft/WinGet/Links/ccache.exe"))), "C:/local/Microsoft/WinGet/Links/ccache.exe");
  assert.equal(pickCcache(env, () => false), null);
  assert.equal(pickCcache({ ...env, FUACTL_CCACHE: "0" }, () => true), null);
  assert.equal(pickCcache({ FUACTL_CCACHE: "X" }, () => false), "X");
});

test("ccache hashes paths from the checkout, unless the environment already says how", () => {
  assert.deepEqual(ccacheEnv("C:/x", {}), { CCACHE_BASEDIR: path.resolve("C:/x"), CCACHE_NOHASHDIR: "1", CCACHE_SLOPPINESS: "pch_defines,time_macros" });
  assert.deepEqual(Object.keys(ccacheEnv("C:/x", { CCACHE_BASEDIR: "D:/", CCACHE_SLOPPINESS: "none" })), ["CCACHE_NOHASHDIR"]);
});

const VCVARS = "VCToolsVersion=14.44\r\nINCLUDE=C:\\inc\r\nLIB=C:\\lib\r\nPath=C:\\VS\\bin;C:\\W\\System32;C:\\W\r\nnot a variable\r\n";
test("the compiler's environment is asked for with a short PATH and goes ahead of the caller's", () => {
  let asked = null;
  const run = (cmd, args, opts) => { asked = { cmd, args, opts }; return { status: 0, stdout: VCVARS }; };
  const env = { SystemRoot: "C:\\W", ComSpec: "cmd", Path: "C:\\old\\cl;C:\\git", TEMP: "T", LONG: "x", CCACHE_NOHASHDIR: "0" };
  const got = ninjaEnv("C:/root", "C:/VS", env, run);
  assert.ok(!/old|git/.test(asked.opts.env.PATH) && !("LONG" in asked.opts.env), "vcvars64.bat never sees the caller's PATH");
  assert.match(asked.args.at(-1), /vcvars64\.bat/);
  assert.equal(got.PATH, "C:\\VS\\bin;C:\\old\\cl;C:\\git");
  assert.ok(!("Path" in got), "one PATH, or Windows picks either");
  assert.deepEqual([got.INCLUDE, got.LIB, got.LONG, got.CCACHE_NOHASHDIR, slash(got.DXSDK_DIR)], ["C:\\inc", "C:\\lib", "x", "0", "C:/root/dxsdk"]);
  assert.deepEqual(parseEnvBlock("A=b=c\r\n=C:=x\r\n"), { A: "b=c" });
  assert.throws(() => msvcEnv("C:/VS", env, () => ({ status: 0, stdout: "PATH=C:\\W\r\n" })), /did not set up the compiler/);
  assert.throws(() => msvcEnv("C:/VS", env, () => ({ status: 1, stdout: VCVARS, stderr: "The input line is too long." })), /input line is too long/);
});

test("Visual Studio is the first 2022 edition with a C++ compiler", () => {
  assert.match(slash(pickVisualStudio({ ProgramFiles: "C:/PF" }, (f) => slash(f).includes("/BuildTools/"))), /^C:\/PF\/.*2022\/BuildTools$/);
  const roots = { ProgramFiles: "C:/PF", "ProgramFiles(x86)": "C:/PF86" };
  assert.match(slash(pickVisualStudio(roots, (f) => slash(f).startsWith("C:/PF86/"))), /^C:\/PF86\/.*2022\/Community$/);
  assert.match(slash(pickVisualStudio(roots, () => true)), /^C:\/PF\//, "Program Files first when both hold one");
  assert.match(slash(pickVisualStudio({}, (f) => slash(f).includes("(x86)/") && slash(f).includes("/BuildTools/"))), /^C:\/Program Files \(x86\)\/.*2022\/BuildTools$/);
  assert.equal(pickVisualStudio({}, () => false), null);
});

test("pkg-config is pointed at the carried libraries, with the empty first entry the engine's CMake needs", () => {
  assert.equal(pkgConfigPath([{ name: "CMAKE_PREFIX_PATH", value: "C:/libs;C:/none" }], (d) => !/none/.test(d)), ";C:/libs/lib/pkgconfig");
  assert.equal(pkgConfigPath([], () => true), null);
});

test("a new folder's settings come from the one named, this checkout's, then the main checkout's", () => {
  const top = tempDir("fuactl-seed-"), root = path.join(top, "wt"), main = path.join(top, "main");
  const configured = (d) => { fs.mkdirSync(d, { recursive: true }); fs.writeFileSync(path.join(d, "CMakeCache.txt"), ""); };
  fs.mkdirSync(root);
  const pick = (from = null) => pickSeed(root, from, { main: () => main });
  assert.equal(pick(), null);
  configured(path.join(main, "build-win"));
  assert.equal(pick(), path.join(main, "build-win"));
  configured(path.join(root, "build-win"));
  assert.equal(pick(), path.join(root, "build-win"));
  assert.equal(pick(main), path.join(main, "build-win"), "a checkout may be named instead of its build folder");
  assert.throws(() => pick(top), /no CMakeCache\.txt/);
  assert.equal(slash(mainCheckout("X", () => ({ status: 0, stdout: "C:/main/.git\n" }))), "C:/main");
  assert.equal(mainCheckout("X", () => ({ status: 128, stdout: "" })), null);
});

test("an engine run from the folder keeps its DLLs and IWAD, not the old build's own output", () => {
  assert.deepEqual(keptBesideEngine(["forkundera.exe", "OpenAL32.dll", "freedoom2.wad", "lights.pk3", "sweep"]), ["OpenAL32.dll", "freedoom2.wad"]);
});

test("a build switches when asked, or when there is no configured folder", () => {
  const vs = parseCMakeCache("CMAKE_GENERATOR:INTERNAL=Visual Studio 17 2022");
  assert.deepEqual([needsNinjaSwitch(null, false), needsNinjaSwitch(vs, false), needsNinjaSwitch(vs, true)], [true, false, true]);
});

test("a Ninja build takes its width as -j, and a locked incremental link or a Ninja error is named", () => {
  let args = null, env = null;
  compile("cmake", tempDir("fuactl-ninja-"), "build-win", ["zdoom"], () => {}, "Release", (cm, a, o) => { args = a; env = o.env; return { status: 0, stdout: "" }; }, 6, { ninja: true, env: { A: "1" } });
  assert.deepEqual(args.slice(args.indexOf("--") + 1), ["-j", "6"]);
  assert.deepEqual(env, { A: "1" });
  assert.equal(buildErrors("LINK : fatal error LNK1168: cannot open Release\\forkundera.exe for writing").locked, true);
  assert.equal(buildErrors("LINK : fatal error LNK1104: cannot open file 'Release\\forkundera.exe'").locked, true);
  assert.equal(buildErrors("LINK : fatal error LNK1104: cannot open file 'Diligent-static.lib'").locked, false, "a missing library is no running engine");
  assert.deepEqual(buildErrors("ninja: error: loading 'build.ninja'\nCMake Error at x\nok").errors, ["ninja: error: loading 'build.ninja'", "CMake Error at x"]);
});

test("--set gives cmake its options, in the build's own environment", () => {
  assert.deepEqual(parseSettings("FUA_DILIGENT_LTCG=ON,A=1,2,B_C="), ["FUA_DILIGENT_LTCG=ON", "A=1,2", "B_C="]);
  assert.deepEqual(parseSettings(undefined), []);
  assert.throws(() => parseSettings(true), /NAME=VALUE/);
  assert.equal(ninjaConfigureArgs({ source: "S", dir: "B", ninja: "n", set: ["A=1"] }).at(-1), "-DA=1");
  const calls = [], said = [], run = (status) => (cm, args, o) => { calls.push([args, o.env]); return { status, stdout: "fine\nCMake Error: nope\n" }; };
  configureWith("cmake", "R", "build-win", ["A=1"], (m) => said.push(m), { E: "1" }, run(0));
  assert.deepEqual(calls, [[["-DA=1", path.join("R", "build-win")], { E: "1" }]]);
  assert.throws(() => configureWith("cmake", "R", "build-win", [], (m) => said.push(m), {}, run(1)), /configuring build-win again failed/);
  assert.deepEqual(said, ["CMake Error: nope"]);
});

test("a new worktree gets its submodules and a copy of the seed's dxsdk, and one that has them is left alone", () => {
  const gitmodules = "[submodule \"a\"]\n\tpath = deps/a\n\turl = x\n[submodule \"b\"]\n\tpath = deps/b\n";
  assert.deepEqual(missingSubmodules("R", { gitmodules, exists: (f) => slash(f) === "R/deps/a/CMakeLists.txt" }), ["deps/b"]);
  assert.deepEqual(missingSubmodules(tempDir("fuactl-nomodules-")), []);
  const ran = [], copied = [], said = [];
  const deps = (over = {}) => ({ run: (cmd, args) => { ran.push(args); return { status: 0 }; }, missing: () => ["deps/b"], exists: (f) => slash(f) === "S/dxsdk", copy: (a, b) => copied.push([slash(a), slash(b)]), ...over });
  prepareWorktree("R", "S", (m) => said.push(m), deps());
  assert.deepEqual(ran, [["-C", "R", "submodule", "update", "--init", "--recursive"]]);
  assert.deepEqual(copied, [["S/dxsdk", "R/dxsdk"]]);
  assert.equal(said.length, 2);
  prepareWorktree("R", "S", assert.fail, deps({ missing: () => [], exists: () => true, run: assert.fail, copy: assert.fail }));
  prepareWorktree("R", null, assert.fail, deps({ missing: () => [], copy: assert.fail }));
  assert.throws(() => prepareWorktree("R", "S", () => {}, deps({ run: () => ({ status: 1, stderr: "x\nfatal: no network\n" }) })), /fatal: no network/);
});
