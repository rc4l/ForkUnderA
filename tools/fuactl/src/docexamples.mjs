// [Doruk-Aksoy] The ACS examples in docs/modding/acs: each bcs or acs code block is a whole library, and the HTML comment after it names the console steps that
// run it and the log each must print, so a scenario can compile every example (zt-bcc or ACC) and check it in the engine.
//
//   <pre><code class="language-bcs">#library &quot;fuahome&quot;
//   ...
//   </code></pre>
//   <!-- example
//   pukename Place 100 680 0
//   pukename Seek => /homing on 31/
//   -->
//
// Each line is a step: a console command, then ` => /regex/` when its output must match; `@changemap MAP01` changes map and waits for it. Examples compile
// with `-target fua`, as they are ZandroX's. `<!-- example: compile -->` only compiles the block.
import fs from "node:fs";
import path from "node:path";
import { spawnSync } from "node:child_process";
import { fileURLToPath } from "node:url";
import { decode } from "./docsite.mjs";

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const DOCS = path.resolve(HERE, "../../../docs/modding/acs");

// [Doruk-Aksoy] One step of a marker: its command, and the pattern its output must match or null.
export function parseStep(text) {
  const m = /^(.*?)\s*=>\s*\/(.*)\/([a-z]*)$/.exec(text.trim());
  return m ? { command: m[1].trim(), want: new RegExp(m[2], m[3]) } : { command: text.trim(), want: null };
}

// [Doruk-Aksoy] Every `<pre><code>` block of a page in `lang` ("" for one without a language), with its decoded code, the line its `<pre>` is on and the HTML after it.
export function codeBlocks(html, lang) {
  const text = String(html).replace(/\r\n/g, "\n");
  const open = lang ? `<code class="language-${lang}">` : "<code>";
  return [...text.matchAll(/<pre><code( class="[^"]*")?>([\s\S]*?)<\/code><\/pre>/g)].filter((m) => `<code${m[1] || ""}>` === open).map((m) => {
    const code = decode(m[2]);
    return { code: code.endsWith("\n") ? code : code + "\n", start: text.slice(0, m.index).split("\n").length, after: text.slice(m.index + m[0].length) };
  });
}

// [Doruk-Aksoy] The example languages: bcs blocks compile with zt-bcc, acs blocks with ACC against fua.acs.
export const EXAMPLE_LANGS = ["bcs", "acs"];

// [Doruk-Aksoy] Every bcs and acs block of a page in page order, with its language, library name, the line it starts on and its steps; a block without a marker has steps null.
export function docExamples(html, page = "") {
  const blocks = EXAMPLE_LANGS.flatMap((lang) => codeBlocks(html, lang).map((b) => ({ ...b, lang }))).sort((a, b) => a.start - b.start);
  return blocks.map(({ code, start, after, lang }) => {
    const library = /#library\s+"([^"]+)"/.exec(code)?.[1] || null;
    const marker = /^\s*<!--\s*example(:\s*compile\s*|\s*\n([\s\S]*?))-->/.exec(after);
    const steps = !marker ? null : marker[2] === undefined ? [] : marker[2].split("\n").filter((l) => l.trim()).map(parseStep);
    return { page, line: start, code, library, steps, compileOnly: !!marker && marker[2] === undefined, lang };
  });
}

// [Doruk-Aksoy] The HTML pages of `dir`, in name order.
export function htmlPages(dir, list = fs.readdirSync) {
  return list(dir).filter((f) => f.endsWith(".html")).sort();
}

// [Doruk-Aksoy] Every example in the pages of `dir`.
export function allDocExamples(dir = DOCS, read = fs.readFileSync, list = fs.readdirSync) {
  return htmlPages(dir, list).flatMap((f) => docExamples(read(path.join(dir, f), "utf8"), f));
}

// [Doruk-Aksoy] What is wrong with a page's examples as written: no marker, no library name, a name another example has, or a library name zt-bcc refuses.
export function exampleFaults(examples) {
  const faults = [], seen = new Map();
  for (const e of examples) {
    const at = `${e.page}:${e.line}`;
    if (e.steps === null) faults.push(`${at}: no <!-- example: ... --> marker after the block`);
    if (!e.library) faults.push(`${at}: no #library line`);
    else if (e.library.length > 8) faults.push(`${at}: library "${e.library}" is longer than 8 characters`);
    else if (seen.has(e.library)) faults.push(`${at}: library "${e.library}" is also ${seen.get(e.library)}'s`);
    else seen.set(e.library, at);
  }
  return faults;
}

// [Doruk-Aksoy] The zt-bcc to compile with and its lib folder: FUACTL_BCC (and FUACTL_BCC_LIB), else the zt-bcc checkout beside the repository.
export function bccPaths(env = process.env) {
  const exe = env.FUACTL_BCC || path.resolve(HERE, "../../../../zt-bcc/build/zt-bcc.exe");
  return { exe, lib: env.FUACTL_BCC_LIB || path.resolve(path.dirname(exe), "../lib") };
}

// [Doruk-Aksoy] Compiles `code` into `dir/name.o` and returns its bytes, or throws with what zt-bcc said; warnings count as failures, as zt-bcc's own doc test has it.
export function compileBcs(code, name, dir, { exe, lib, target = "fua" } = bccPaths(), run = spawnSync) {
  fs.mkdirSync(dir, { recursive: true });
  const source = path.join(dir, `${name}.bcs`), object = path.join(dir, `${name}.o`);
  fs.writeFileSync(source, code);
  const r = run(exe, ["-i", lib, "-target", target, source, object], { encoding: "utf8", cwd: dir });
  const said = `${r.stdout || ""}${r.stderr || ""}`.trim();
  if (r.status !== 0 || /warning|error/i.test(said)) throw new Error(`${name} doesn't compile cleanly:\n${said}`);
  return fs.readFileSync(object);
}
