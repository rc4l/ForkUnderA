// [Doruk-Aksoy] The modding docs' sample packs: each folder of docs/modding/lumps/samples is a mod's files, and its download beside it is those files in a pk3.
//
// `fuactl docs` fails when a download is not what its folder makes; `--write` packs it again first.
import fs from "node:fs";
import path from "node:path";
import { pk3 } from "./udmf.mjs";

export const SAMPLES = "lumps/samples";
export const packPath = (name) => `${SAMPLES}/fua-menu-${name}.pk3`;

// [Doruk-Aksoy] Each sample's name with its files, by their paths in the site.
export function samplesIn(files) {
  const out = new Map();
  for (const f of files) {
    const m = f.match(/^lumps\/samples\/([^/]+)\/(.+)$/);
    if (m) out.set(m[1], [...(out.get(m[1]) ?? []), m[2]]);
  }
  return out;
}

// [Doruk-Aksoy] A sample's pk3, its text with the same line ends whichever way git checked it out.
export function samplePack(name, inside, read) {
  return pk3([...inside].sort().map((f) => {
    const data = read(`${SAMPLES}/${name}/${f}`);
    return { name: f, data: f.endsWith(".txt") ? Buffer.from(data.toString("latin1").replace(/\r\n/g, "\n"), "latin1") : data };
  }));
}

// [Doruk-Aksoy] The downloads that differ from their folders, by path, each with the bytes it should hold.
export function stalePacks(files, read) {
  const out = new Map();
  for (const [name, inside] of samplesIn(files)) {
    const data = samplePack(name, inside, read), at = packPath(name);
    if (!files.includes(at) || !read(at).equals(data)) out.set(at, data);
  }
  return out;
}

// [Doruk-Aksoy] A sample's folder as the site has it on disk.
export const readSite = (dir) => (p) => fs.readFileSync(path.join(dir, p));
