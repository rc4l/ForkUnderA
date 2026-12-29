// [Doruk-Aksoy] features/iwad-registry across launches: exit 0 when a launch reads no IWAD into the store by itself, fua_iwadregister reads and stores a new one once however often it is asked, the next launch's does not read it again, and a changed one is read and stored beside the old.
//
// usage:  node scenarios/iwadstore.mjs [port]
// An engine that stores every IWAD it finds has read this one before the command asks, so its first launch fails here.
import crypto from "node:crypto";
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance, slashed } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { waitInLevel, exec } from "../src/capture.mjs";
import { tempDir } from "../src/tempdir.mjs";

// [Doruk-Aksoy] An IWAD's name on a wad with a MAP01, all the engine asks of Doom II, its room's light telling two builds apart.
export const NAME = "doom2.wad";
export function buildIwad(lightlevel) {
  const m = new UdmfMap();
  m.room(0, 0, 256, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR0_1", textureceiling: "CEIL5_1", lightlevel }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 90, type: 1 });
  return wad(mapLumps("MAP01", m));
}

// [Doruk-Aksoy] The launches in turn: the light the file is built with before it, and how often it must be read.
export const LAUNCHES = [
  { name: "a new file", light: 100, reads: 1 },
  { name: "the same file", light: null, reads: 0 },
  { name: "a changed file", light: 200, reads: 1 },
];

// [Doruk-Aksoy] How many lines of a launch's log say this folder's file was read.
export function readsIn(log, folder) {
  const at = (s) => s.replace(/\\/g, "/").toLowerCase();
  return log.split(/\r?\n/).filter((l) => /IWADs: reading /.test(l) && at(l).includes(`${at(folder)}/${NAME}`)).length;
}

// [Doruk-Aksoy] The digests the store holds a copy under, sorted, each copy checked against its folder's name.
export function storedDigests(root) {
  const dir = path.join(root, "iwads");
  if (!fs.existsSync(dir)) return [];
  return fs.readdirSync(dir).filter((d) => fs.existsSync(path.join(dir, d, NAME)))
    .filter((d) => sha256(fs.readFileSync(path.join(dir, d, NAME))) === d).sort();
}

export const sha256 = (bytes) => crypto.createHash("sha256").update(bytes).digest("hex");

// [Doruk-Aksoy] What is wrong with a launch, or null.
export function judgeLaunch(launch, reads, stored, wanted) {
  if (reads !== launch.reads) return `${launch.name}: read ${reads} times, want ${launch.reads}`;
  const missing = wanted.filter((d) => !stored.includes(d));
  return missing.length ? `${launch.name}: the store has no whole copy of ${missing.map((d) => d.slice(0, 8)).join(", ")}` : null;
}

export async function compareIwadStore({ port = 7797 }) {
  const base = tempDir("iwadstore"), folder = path.join(base, "wads"), userDir = path.join(base, "profile");
  fs.mkdirSync(folder, { recursive: true });
  const listed = folder.replace(/\\/g, "/");
  const lines = [], wanted = [];
  let failed = 0;
  for (const launch of LAUNCHES) {
    if (launch.light != null) {
      const bytes = buildIwad(launch.light);
      fs.writeFileSync(path.join(folder, NAME), bytes);
      // [Doruk-Aksoy] Two builds are one size and may be written within a second, so the file's time says which it is.
      fs.utimesSync(path.join(folder, NAME), 1700000000 + launch.light, 1700000000 + launch.light);
      wanted.push(sha256(bytes));
    }
    let fault;
    try {
      const inst = await launchInstance({ port, map: "MAP01", iwad: FREEDOOM2, cvars: MUTE, userDir,
        iniSections: { "IWADSearch.Directories": { Path: listed }, "FileSearch.Directories": { Path: listed } } });
      try {
        const cl = await attach(inst);
        await waitInLevel(cl, cl.scaled(60000));
        const reads = () => readsIn(fs.readFileSync(inst.log, "latin1"), folder);
        const unasked = reads();
        for (let i = 0; i < 2; i++) await exec(cl, `fua_iwadregister "${slashed(path.join(folder, NAME))}"`);
        fault = unasked ? `${launch.name}: read ${unasked} times before it was asked for`
          : judgeLaunch(launch, reads(), storedDigests(userDir), wanted);
      } finally {
        await stopInstance(inst);
      }
    } catch (e) { fault = `${launch.name}: ${e.message}`; }
    lines.push(fault ? `FAIL MAP01 ${fault}` : `PASS MAP01 ${launch.name}: read ${launch.reads} times, stored`);
    if (fault) failed++;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] No sides, so the suite's OpenGL pass leaves it: nothing here is drawn.
runScenarioIfMain(import.meta.url, () => ({ name: "iwadstore", sides: [] }), compareIwadStore);
