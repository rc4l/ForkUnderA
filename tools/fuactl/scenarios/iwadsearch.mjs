// [Doruk-Aksoy] features/iwad-startup on Freedoom 2: exit 0 when a launch that knows its IWAD (named with -iwad, by a mod's GAMEINFO, or saved with "don't ask") finds it in the player's folders without opening any other there, a restart runs the same one, and only a launch that knows none opens them all.
//
// usage:  node scenarios/iwadsearch.mjs [port]
// The folder's other IWADs are decoys no game is made of, whose IWADINFO the engine complains about whenever it opens one.
import fs from "node:fs";
import path from "node:path";
import { wad, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance, slashed } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import * as cap from "../src/capture.mjs";
import { tempDir } from "../src/tempdir.mjs";

// [Doruk-Aksoy] A name no game goes by, so only a search for that name finds it, and the one a saved pick means.
export const NAMED = "fuatwin.wad", SAVED = "freedoom2.wad";
export const DECOYS = ["doom.wad", "heretic.wad", "tnt.wad"];

// [Doruk-Aksoy] Every name iwadinfo.txt searches for, so no IWAD of the machine's own counts as new and opens the modal dialog.
export function seenList(iwadinfo) {
  const names = /^Names\s*\{([^}]*)\}/m.exec(iwadinfo)[1];
  return [...names.matchAll(/"([^"]+)\.[^".]+"/g)].map((m) => m[1].toLowerCase()).join(";");
}

export const decoy = () => wad([{ name: "IWADINFO", data: "IWAD { Game = \"Decoy\" }" }]);
export const gameinfo = (name) => pk3([{ name: "GAMEINFO.txt", data: `IWAD = "${name}"\n` }]);

// [Doruk-Aksoy] How each launch knows its IWAD, which config section lists the folder, how often it starts, and whether it has to open everything.
export const LAUNCHES = [
  { name: "a named IWAD", iwad: NAMED, runs: NAMED, section: "IWADSearch.Directories" },
  { name: "a named IWAD in a WAD folder", iwad: NAMED, runs: NAMED, section: "fua_WadFolders" },
  { name: "a mod's GAMEINFO IWAD", mod: NAMED, runs: NAMED, section: "IWADSearch.Directories" },
  { name: "a saved pick, then a restart", saved: SAVED, runs: SAVED, section: "IWADSearch.Directories", restart: true },
  { name: "a folder to choose from", iwad: "", saved: SAVED, runs: SAVED, section: "IWADSearch.Directories", all: true },
];

const plain = (s) => s.replace(/\\/g, "/").toLowerCase();

// [Doruk-Aksoy] The decoys a log says were opened, each named on the line its complaint starts, and how many times this folder's `name` was loaded.
export function openedDecoys(log, folder) {
  const lines = log.split(/\r?\n/).filter((l) => /Script error, "IWADINFO"/.test(l)).map(plain);
  return DECOYS.filter((d) => lines.some((l) => l.includes(`${plain(folder)}/${d}`)));
}
export function loads(log, folder, name) {
  return log.split(/\r?\n/).filter((l) => plain(l).includes(` adding ${plain(folder)}/${name}`)).length;
}

// [Doruk-Aksoy] What is wrong with a launch, or null.
export function judgeLaunch(launch, log, folder) {
  const want = launch.restart ? 2 : 1, got = loads(log, folder, launch.runs), opened = openedDecoys(log, folder);
  if (got !== want) return `${launch.name}: loaded ${launch.runs} ${got} times, want ${want}`;
  if (launch.all) return opened.length === DECOYS.length ? null : `${launch.name}: opened only ${opened.join(", ") || "none"} of the folder`;
  return opened.length ? `${launch.name}: also opened ${opened.join(", ")}` : null;
}

// [Doruk-Aksoy] The launch's options, `iwad: null` leaving -iwad out.
export function launchOptions(launch, folder, modPath, seen) {
  return {
    iwad: launch.iwad === undefined ? null : launch.iwad || slashed(folder),
    extraArgs: launch.mod ? ["-file", slashed(modPath)] : [],
    startCvars: { queryiwad: "false", defaultiwad: launch.saved ? path.parse(launch.saved).name : "", fua_iwads_seen: seen },
    iniSections: { [launch.section]: { Path: slashed(folder) } },
  };
}

async function runLaunch(launch, port, folder, files, seen) {
  const inst = await launchInstance({ port, map: "MAP01", cvars: MUTE, ...launchOptions(launch, folder, files.mod, seen) });
  try {
    const cl = await attach(inst);
    await cap.waitInLevel(cl, cl.scaled(60000));
    if (launch.restart) {
      // [Doruk-Aksoy] With the saved pick gone, only what is already running says which IWAD the restart wants.
      await cap.exec(cl, "set defaultiwad missing");
      await cap.exec(cl, `wad_reload - ${slashed(files.extra)} map=MAP01`);
      await cap.sleep(3000);
      await cap.waitInLevel(cl, cl.scaled(60000));
    }
    return judgeLaunch(launch, fs.readFileSync(inst.log, "latin1"), folder);
  } finally {
    await stopInstance(inst);
  }
}

export async function compareIwadSearch({ port = 7797 }) {
  const base = tempDir("iwadsearch"), folder = path.join(base, "wads");
  fs.mkdirSync(folder, { recursive: true });
  for (const name of [NAMED, SAVED]) fs.copyFileSync(FREEDOOM2, path.join(folder, name));
  for (const name of DECOYS) fs.writeFileSync(path.join(folder, name), decoy());
  const files = { mod: path.join(base, "mod.pk3"), extra: path.join(base, "extra.pk3") };
  fs.writeFileSync(files.mod, gameinfo(NAMED));
  fs.writeFileSync(files.extra, pk3([{ name: "zxiwadsearch.txt", data: "a second file, so the reload changes the set\n" }]));
  const seen = seenList(fs.readFileSync(new URL("../../../src/zandronum/wadsrc/static/iwadinfo.txt", import.meta.url), "latin1"));
  const lines = [];
  let failed = 0;
  for (const launch of LAUNCHES) {
    let fault;
    try { fault = await runLaunch(launch, port, folder, files, seen); } catch (e) { fault = `${launch.name}: ${e.message}`; }
    lines.push(fault ? `FAIL MAP01 ${fault}` : `PASS MAP01 ${launch.name}: ran ${launch.runs}, opened ${launch.all ? "every" : "no"} other IWAD`);
    if (fault) failed++;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] No sides, so the suite's OpenGL pass leaves it: nothing here is drawn.
runScenarioIfMain(import.meta.url, () => ({ name: "iwadsearch", sides: [] }), compareIwadSearch);
