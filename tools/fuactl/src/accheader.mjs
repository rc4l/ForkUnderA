// [Doruk-Aksoy] fua.acs, the header an ACC script includes in place of zcommon.acs: every function and constant zt-bcc's lib/zcommon.bcs declares,
// written as ACC declares them, plus the few ACC's own headers name that zcommon.bcs does not. Generated, never edited: `fuactl acc-header --write`.
//
// What needs the compiler itself stays zt-bcc's: a function taking a function reference (fua_TraceCallback), vec2 and vec3, random[Stream] and type checks.
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { bccPaths } from "./docexamples.mjs";

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const ACC_HEADER = path.resolve(HERE, "../../../docs/modding/acs/fua.acs");
export const ACC_OWN_HEADERS = ["zspecial.acs", "zdefs.acs", "zwvars.acs"];
export const BCC_REPO = "https://github.com/Doruk-Aksoy/bcc_fixed";

// [Doruk-Aksoy] The ACC to compile with and the folder holding its own headers: FUACTL_ACC (and FUACTL_ACC_INCLUDE), else none.
export function accPaths(env = process.env) {
  const exe = env.FUACTL_ACC || "";
  return { exe, include: env.FUACTL_ACC_INCLUDE || (exe ? path.dirname(exe) : "") };
}

const stripComments = (text) => String(text).replace(/\/\*[\s\S]*?\*\//g, "").replace(/\/\/.*$/gm, "");

// [Doruk-Aksoy] `text` split at each `sep` outside parentheses.
export function splitTop(text, sep) {
  const out = [];
  let depth = 0, from = 0;
  for (let i = 0; i < text.length; i++) {
    if (text[i] === "(") depth++;
    else if (text[i] === ")") depth--;
    else if (text[i] === sep && depth === 0) { out.push(text.slice(from, i)); from = i + 1; }
  }
  out.push(text.slice(from));
  return out;
}

// [Doruk-Aksoy] The entries of each `special ... ;` list, which ends at the first `;` outside parentheses, as one inside marks optional parameters.
export function specialEntries(text) {
  const out = [];
  for (const m of String(text).matchAll(/\bspecial\b/gi)) {
    const from = m.index + m[0].length;
    const end = splitTop(text.slice(from), ";")[0];
    out.push(...splitTop(end, ","));
  }
  return out;
}

const count = (part) => splitTop(part, ",").filter((p) => p.trim()).length;
const LITERAL = /^-?(0x[0-9a-f]+|\d+)$/i;
const literal = (v) => (v.startsWith("-") ? -Number(v.slice(1)) : Number(v));

// [Doruk-Aksoy] A zcommon.bcs constant's value as ACC reads it: no digit separators, and true and false as 1 and 0.
export const accValue = (v) => v.trim().replace(/(?<=[0-9a-f])'(?=[0-9a-f])/gi, "").replace(/\btrue\b/g, "1").replace(/\bfalse\b/g, "0");

// [Doruk-Aksoy] One `N:Name(params)...` entry of a special list, with its least and most arguments; `bccOnly` when a parameter is a function reference.
export function parseSpecial(entry) {
  const m = /^\s*(-?\d+)\s*:\s*(\w+)\s*\(/.exec(entry);
  if (!m) return null;
  let depth = 1, i = m[0].length;
  for (; i < entry.length && depth; i++) depth += entry[i] === "(" ? 1 : entry[i] === ")" ? -1 : 0;
  const params = entry.slice(m[0].length, i - 1);
  const [required, optional = ""] = splitTop(params, ";");
  const min = count(required);
  return { number: Number(m[1]), name: m[2], min, max: min + count(optional), bccOnly: /\bfunction\b/.test(params) };
}

// [Doruk-Aksoy] zcommon.bcs's specials and enum constants in order, each constant's value as ACC can read it.
export function parseBcsCommon(text) {
  const t = stripComments(text);
  const constants = [], specials = [];
  for (const m of t.matchAll(/\benum\b\s*(?::\s*\w+\s*)?\{([^}]*)\}/g)) {
    let prev = null;
    for (const item of splitTop(m[1], ",").map((s) => s.trim()).filter(Boolean)) {
      const eq = item.indexOf("=");
      const name = (eq < 0 ? item : item.slice(0, eq)).trim();
      const value = eq >= 0 ? accValue(item.slice(eq + 1)) : !prev ? "0" : LITERAL.test(prev.value) ? String(literal(prev.value) + 1) : `${prev.name} + 1`;
      prev = { name, value };
      constants.push(prev);
    }
  }
  specials.push(...specialEntries(t).map(parseSpecial).filter(Boolean));
  return { constants, specials };
}

// [Doruk-Aksoy] ACC's own headers: their specials (arguments as written) and defines.
export function parseAccHeaders(texts) {
  const specials = [], defines = [];
  for (const text of texts) {
    const t = stripComments(text);
    for (const m of t.matchAll(/^\s*#define\s+(\w+)\s+(.+?)\s*$/gim)) defines.push({ name: m[1], value: m[2] });
    for (const entry of specialEntries(t)) {
      const s = /^\s*(-?\d+)\s*:\s*(\w+)\s*\(([^)]*)\)/.exec(entry);
      if (s) specials.push({ number: Number(s[1]), name: s[2], args: s[3].replace(/\s+/g, "") });
    }
  }
  return { specials, defines };
}

const accArgs = (s) => s.args ?? (s.min === s.max ? `${s.min}` : `${s.min},${s.max}`);

// [Doruk-Aksoy] fua_Vec's most arguments: a cross product's six operands, the channel and the operation.
export const VEC_MAX_ARGS = 8;

// [Doruk-Aksoy] fua_Vec and its FUA_VEC_ numbers from zt-bcc's src/fua_vec.h, which zt-bcc calls itself rather than declaring it in zcommon.bcs.
export function vecDeclarations(vecText) {
  const constants = parseBcsCommon(vecText).constants;
  const func = constants.find((c) => c.name === "FUA_VEC_FUNC");
  return { constants, specials: func ? [{ number: -Number(func.value), name: "fua_Vec", min: 1, max: VEC_MAX_ARGS }] : [] };
}

// [Doruk-Aksoy] The engine's line special numbers, from the DEFINE_SPECIAL lines of actionspecials.h.
export const ENGINE_SPECIALS = path.resolve(HERE, "../../../src/zandronum/src/actionspecials.h");
export function engineLineSpecials(text) {
  return new Set([...String(text).matchAll(/^\s*DEFINE_SPECIAL\(\s*\w+\s*,\s*(\d+)/gm)].map((m) => Number(m[1])));
}

export const ENGINE_ACS = path.resolve(HERE, "../../../src/zandronum/src/p_acs.cpp");

// [Doruk-Aksoy] The engine's ACS functions by number, as p_acs.cpp's EACSFunctions enum names them (some entries are spelt ASCF_).
export function engineFunctions(text) {
  const body = /enum\s+EACSFunctions\s*\{([\s\S]*?)\n\};/.exec(String(text));
  const out = new Map();
  let n = -1;
  for (const part of body ? stripComments(body[1]).split(",") : []) {
    const m = /^\s*A(?:CS|SC)F_(\w+)\s*(?:=\s*(\d+))?\s*$/.exec(part);
    if (!m) continue;
    n = m[2] !== undefined ? Number(m[2]) : n + 1;
    out.set(n, m[1]);
  }
  return out;
}

// [Doruk-Aksoy] zcommon.bcs names that differ from the engine's on purpose: Zandronum's and BCC's spellings of the same function.
export const FUNCTION_ALIASES = { 64: "stricmp", 106: "ForceToSpectate", 207: "Floor", 208: "Round", 209: "Ceil" };
// [Doruk-Aksoy] zcommon.bcs functions this engine lacks (UZDoom's ScriptCall, slideshows, subtitles, air friction, ZDaemon's polyobject set), and its end marker.
export const NOT_IN_ENGINE = new Set([210, 211, 214, 302, ...Array.from({ length: 12 }, (_, i) => 800 + i), 100000]);

// [Doruk-Aksoy] Each zcommon.bcs function whose number the engine gives another function or none, so a script calling it by that name would run something else.
export function functionNameFaults(bcsText, engine) {
  return parseBcsCommon(bcsText).specials.filter((s) => s.number < 0).flatMap(({ number, name }) => {
    const n = -number, have = engine.get(n), alias = FUNCTION_ALIASES[n];
    if (NOT_IN_ENGINE.has(n)) return [];
    if (!have) return [`${name} (${number}): the engine has no function ${n}`];
    return have.toLowerCase() === name.toLowerCase() || (alias && alias === have) ? [] : [`${name} (${number}): the engine's ${n} is ${have}`];
  });
}

// [Doruk-Aksoy] The text of fua.acs from zcommon.bcs, ACC's own headers and zt-bcc's fua_vec.h; an ACC line special missing from `lineSpecials` is left out, as it would compile to nothing.
export function buildAccHeader(bcsText, accTexts, vecText = "", lineSpecials = null) {
  const bcs = parseBcsCommon(bcsText), acc = parseAccHeaders(accTexts), vec = vecDeclarations(vecText);
  const known = new Set([...bcs.constants, ...bcs.specials].map((x) => x.name.toLowerCase()));
  const fresh = (x) => !known.has(x.name.toLowerCase()) && known.add(x.name.toLowerCase());
  const inEngine = (s) => !lineSpecials || s.number <= 0 || lineSpecials.has(s.number);
  const accSpecials = acc.specials.filter(fresh);
  const specials = [...bcs.specials.filter((s) => !s.bccOnly), ...vec.specials.filter(fresh), ...accSpecials.filter(inEngine)];
  const defines = [...bcs.constants, ...vec.constants.filter(fresh), ...acc.defines.filter(fresh)];
  const skipped = bcs.specials.filter((s) => s.bccOnly).map((s) => s.name);
  const missing = accSpecials.filter((s) => !inEngine(s)).map((s) => `${s.name} (${s.number})`);
  return [
    "// [Doruk-Aksoy] ZandroX's ACS functions and constants for ACC: include this file in place of zcommon.acs, never beside it.",
    "// [Doruk-Aksoy] Generated by `fuactl acc-header --write` from zt-bcc's lib/zcommon.bcs and ACC's own headers, so edit those instead.",
    `// [Doruk-Aksoy] zt-bcc (${BCC_REPO}) also compiles what ACC cannot: vec2 and vec3, random[Stream], type checks and function references.`,
    ...(skipped.length ? [`// [Doruk-Aksoy] Left out, as they need zt-bcc: ${skipped.join(", ")}.`] : []),
    ...(missing.length ? [`// [Doruk-Aksoy] Left out, as no engine ever gave these ACC line specials an action: ${missing.join(", ")}.`] : []),
    "",
    "special",
    specials.map((s, i) => `\t${s.number}:${s.name}(${accArgs(s)})${i === specials.length - 1 ? ";" : ","}`).join("\n"),
    "",
    ...defines.map((d) => `#define ${d.name} ${d.value}`),
    "",
  ].join("\n");
}

// [Doruk-Aksoy] The header as the zt-bcc checkout and ACC now make it, or null with why when either is missing.
export function currentAccHeader({ bcc = bccPaths(), acc = accPaths(), exists = fs.existsSync, read = fs.readFileSync } = {}) {  const zcommon = path.join(bcc.lib, "zcommon.bcs"), vec = path.resolve(bcc.lib, "../src/fua_vec.h");
  if (!exists(zcommon) || !exists(vec)) return { text: null, why: `no zt-bcc checkout at ${path.dirname(bcc.lib)} (set FUACTL_BCC)` };
  const own = ACC_OWN_HEADERS.map((f) => path.join(acc.include, f));
  if (!acc.include || !own.every((f) => exists(f))) return { text: null, why: `no ACC headers at ${acc.include || "(unset)"} (set FUACTL_ACC)` };
  const bcs = read(zcommon, "latin1");
  return { text: buildAccHeader(bcs, own.map((f) => read(f, "latin1")), read(vec, "latin1"), engineLineSpecials(read(ENGINE_SPECIALS, "latin1"))), why: "",
    nameFaults: functionNameFaults(bcs, engineFunctions(read(ENGINE_ACS, "latin1"))) };
}

// [Doruk-Aksoy] Compiles ACC source `code` into `dir/name.o` against fua.acs and returns its bytes, or throws with what ACC said.
export function compileAcs(code, name, dir, { exe, header = ACC_HEADER } = accPaths(), run = spawnSync) {
  fs.mkdirSync(dir, { recursive: true });
  const source = path.join(dir, `${name}.acs`), object = path.join(dir, `${name}.o`);
  fs.writeFileSync(source, code);
  const r = run(exe, ["-i", path.dirname(header), source, object], { encoding: "utf8", cwd: dir });
  const said = `${r.stdout || ""}${r.stderr || ""}`;
  if (r.status !== 0 || /\*{4} (ERROR|WARNING) \*{4}/.test(said)) throw new Error(`${name} doesn't compile with ACC:\n${said.slice(said.search(/\*{4}|$/)).trim()}`);
  return fs.readFileSync(object);
}

// [Doruk-Aksoy] An ACC library calling every function fua.acs declares with its least and its most arguments (one at least, as ACC refuses `Special()`).
export function everyCallLibrary(headerText) {
  const call = (name, n) => `\t${name}(${Array(n).fill(0).join(", ")});`;
  const calls = [...String(headerText).matchAll(/^\t-?\d+:(\w+)\((\d+)(?:,(\d+))?\)/gm)]
    .flatMap(([, name, min, max = min]) => [call(name, Math.min(Math.max(Number(min), 1), Number(max))), call(name, Number(max))]);
  return `#library "fuaacc"\n#include "fua.acs"\n\nscript "FuaAccEveryCall" (void)\n{\n${calls.join("\n")}\n}\n`;
}

// [Doruk-Aksoy] `fuactl acc-header`: exit 1 when fua.acs is stale or the every-call library does not compile with ACC, and `write` regenerates it first.
export function runAccHeader({ write = false } = {}, { current = currentAccHeader, acc = accPaths(), header = ACC_HEADER, compile = compileAcs,
  exists = fs.existsSync, read = fs.readFileSync, writeFile = fs.writeFileSync, tmp = () => fs.mkdtempSync(path.join(os.tmpdir(), "fua-acc-")) } = {}) {
  const { text, why, nameFaults = [] } = current();
  if (!text) return { lines: [`SKIP acc-header: ${why}`], code: 0 };
  if (nameFaults.length) return { lines: nameFaults.map((f) => `FAIL acc-header: zcommon.bcs's ${f}`), code: 1 };
  if (write) writeFile(header, text);
  else if (!exists(header) || String(read(header, "latin1")).replace(/\r\n/g, "\n") !== text)
    return { lines: [`FAIL acc-header: ${header} is not what zcommon.bcs makes; run fuactl acc-header --write`], code: 1 };
  try {
    compile(everyCallLibrary(text), "fuaacc", tmp(), { exe: acc.exe, header });
  } catch (e) { return { lines: [`FAIL acc-header: ${e.message}`], code: 1 }; }
  const functions = (text.match(/^\t-?\d+:/gm) || []).length, constants = (text.match(/^#define /gm) || []).length;
  return { lines: [`PASS acc-header: ${write ? "wrote" : "checked"} ${functions} functions and ${constants} constants, each function called with its least and most arguments under ACC`], code: 0 };
}
