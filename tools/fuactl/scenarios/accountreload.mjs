// [MGOOOOOO] The account a player plays as across a change of wads: exit 0 when the game is the same copy on this machine after a wad_reload that restarts it as before, and not the next one, whose account, records and progress are its own.
//
// usage:  node scenarios/accountreload.mjs
import { runScenarioIfMain, compareEachLaunch, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { buildRestartMap, reloadCommand, reloadSets } from "./mbfdehrestart.mjs";
import { wad, mapLumps, pk3 } from "../src/udmf.mjs";
import fs from "node:fs";
import path from "node:path";
import { tempDir } from "../src/tempdir.mjs";

// [MGOOOOOO] The verdict from the copy's number at the start and after each reload.
export function judgeAccounts(label, [first, ...after]) {
  const at = after.findIndex((n) => n !== first);
  return at < 0 ? { line: `PASS ${label}: still copy ${first + 1} on this machine after each of ${after.length} reloads`, failed: 0 }
    : { line: `FAIL ${label}: copy ${first + 1} on this machine plays as copy ${after[at] + 1} after reload ${at + 1}`, failed: 1 };
}

export async function judgeLaunch(c, inst, label, { wadPath }, deps = {}) {
  const { exec = (cc, text) => cap.exec(cc, text, { quietMs: 600 }), sleep = cap.sleep, waitInLevel = cap.waitInLevel } = deps;
  const extra = path.join(tempDir("accountreload-"), "extra.pk3");
  fs.writeFileSync(extra, pk3([{ name: "zxaccount.txt", data: "a second file, so the reload changes the set\n" }]));
  const copy = async () => (await c.rpc("app.instance", {})).instance;
  const copies = [await copy()];
  for (const set of reloadSets(wadPath, extra)) {
    await exec(c, reloadCommand(set));
    await sleep(3000);
    await waitInLevel(c);
    copies.push(await copy());
  }
  return judgeAccounts(label, copies);
}

runScenarioIfMain(import.meta.url, () => ({ name: "accountreload", wad: wad(mapLumps("MAP01", buildRestartMap())), maps: ["MAP01"], sides: [{ name: "vk", launchCvars: { ...MUTE } }], judgeLaunch }), compareEachLaunch);
