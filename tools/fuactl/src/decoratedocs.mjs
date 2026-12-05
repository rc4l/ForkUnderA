// [Doruk-Aksoy] The DECORATE and lump samples in docs/modding's decorate, lumps and models pages: every code block without a language that defines an actor or
// names its lump, so a scenario can load them all and spawn each class offline and in a netgame. Other blocks (signatures, fragments) are left out.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { codeBlocks, htmlPages } from "./docexamples.mjs";

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const DOC_FOLDERS = ["decorate", "lumps", "models"].map((f) => path.resolve(HERE, "../../../docs/modding", f));

// [Doruk-Aksoy] What `find` gives for each page of one folder, or of several with each page named by its folder.
function eachPage(dirs, find, read, list) {
  const many = Array.isArray(dirs);
  return [].concat(dirs).flatMap((dir) => htmlPages(dir, list).flatMap((f) => find(read(path.join(dir, f), "utf8"), many ? `${path.basename(dir)}/${f}` : f)));
}

// [Doruk-Aksoy] Each block of a page that defines an actor, with the classes it defines in order.
export function decorateExamples(html, page = "") {
  return codeBlocks(html, "").map(({ code, start }) => ({ page, line: start, code, classes: [...code.matchAll(/^\s*actor\s+([A-Za-z0-9_.]+)/gim)].map((m) => m[1]) }))
    .filter((e) => e.classes.length);
}

// [Doruk-Aksoy] Every sample in the pages of `dirs`, pages in name order.
export function allDecorateExamples(dirs = DOC_FOLDERS, read = fs.readFileSync, list = fs.readdirSync) {
  return eachPage(dirs, decorateExamples, read, list);
}

// [Doruk-Aksoy] A class defined by two samples, which one lump cannot hold.
export function decorateExampleFaults(examples) {
  const faults = [], seen = new Map();
  for (const e of examples) for (const c of e.classes) {
    const key = c.toLowerCase(), at = `${e.page}:${e.line}`;
    if (seen.has(key)) faults.push(`${at}: class ${c} is also defined at ${seen.get(key)}`);
    else seen.set(key, at);
  }
  return faults;
}

// [Doruk-Aksoy] Each block of a page whose first line is a comment naming a lump (`// CVARINFO`), which a DECORATE sample needs loaded beside it.
export function lumpExamples(html, page = "") {
  return codeBlocks(html, "").map(({ code, start }) => ({ page, line: start, code, lump: (/^\s*\/\/\s*([A-Z]+)\s*$/.exec(code.split("\n")[0]) || [])[1] }))
    .filter((e) => e.lump);
}

// [Doruk-Aksoy] Every lump sample in the pages of `dirs`, pages in name order.
export function allLumpExamples(dirs = DOC_FOLDERS, read = fs.readFileSync, list = fs.readdirSync) {
  return eachPage(dirs, lumpExamples, read, list);
}

// [Doruk-Aksoy] The lump samples as pk3 files, one per lump name, its samples joined.
export function sideLumps(examples) {
  const byLump = new Map();
  for (const e of examples) byLump.set(e.lump, [...(byLump.get(e.lump) || []), e.code]);
  return [...byLump].map(([lump, codes]) => ({ name: `${lump.toLowerCase()}.txt`, data: codes.join("\n") + "\n" }));
}

// [Doruk-Aksoy] One DECORATE lump of every sample, each after a comment naming where it came from.
export function decorateLump(examples) {
  return examples.map((e) => `// ${e.page}:${e.line}\n${e.code}`).join("\n");
}
