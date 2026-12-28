// [Kaori-Chani] The snapshot recorders against a script: exit 0 when a map's ConsoleCommand can neither start nor stop a recording, on a server or a client, while the console starts and stops one and refuses a device's name.
//
// usage:  node scenarios/recordsafety.mjs
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, consoleCommand, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

// [Kaori-Chani] Each recorder: the machine it runs on, its command, its file's extension and the scripts that call it.
export const RECORDERS = [
  { on: "server", command: "fua_snap_record", stop: "fua_snap_stoprecord", ext: ".zsnap", startScript: 2, stopScript: 3 },
  { on: "client", command: "fua_csnap_record", stop: "fua_csnap_stoprecord", ext: ".csnap", startScript: 4, stopScript: 5 },
];

export function buildRecordSafetyWad() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 256, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 64], [2, 192]]) m.thing({ x, y: 128, angle: 0, type });
  const strings = [], scripts = [];
  for (const r of RECORDERS) for (const [number, text] of [[r.startScript, `${r.command} ${scriptName(r)}`], [r.stopScript, r.stop]]) {
    scripts.push({ code: [...consoleCommand(strings.length), PCD.TERMINATE], type: SCRIPT.CLOSED, number, flags: r.on === "client" ? SCRIPTF.NET | SCRIPTF.CLIENTSIDE : 0 });
    strings.push(text);
  }
  return wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, strings) }));
}

const scriptName = (r) => `byscript-${r.on}`;
const typedName = (r) => `typed-${r.on}`;

// [Kaori-Chani] What is wrong with one recorder, from which of its files exist and whether the typed one outlived the script's stop.
export function judgeRecorder(r, { byScript, typed, survivedStop, stopped, device }) {
  const faults = [];
  if (byScript) faults.push(`a script's ${r.command} wrote a file`);
  if (!typed) faults.push(`${r.command} typed at the console wrote none`);
  else if (!survivedStop) faults.push(`a script's ${r.stop} ended the typed recording`);
  else if (!stopped) faults.push(`${r.stop} typed at the console did not end it`);
  if (!device) faults.push(`${r.command} took a device's name`);
  return faults;
}

// [Kaori-Chani] One recorder on its machine: a script's start and stop, then the console's, the files looked for on disk.
async function judgeOne(r, { c }) {
  const said = async (text) => String(await cap.exec(c, text, { quietMs: 300 }));
  const idle = (text) => /not (currently )?recording/i.test(text);
  const puke = async (script) => { await said(`puke ${script}`); await cap.waitTics(c, 20); };
  await puke(r.startScript);
  await said(r.stop);
  const file = /writing (.+?)\s*$/m.exec(await said(`${r.command} ${typedName(r)}`))?.[1] ?? null;
  const typed = !!file && fs.existsSync(file);
  await puke(r.stopScript);
  const survivedStop = !idle(await said(r.stop));
  const stopped = idle(await said(r.stop));
  const device = /plain name/.test(await said(`${r.command} nul`));
  await said(r.stop);
  const byScript = typed && fs.existsSync(path.join(path.dirname(file), `${scriptName(r)}${r.ext}`));
  return judgeRecorder(r, { byScript, typed, survivedStop, stopped, device });
}

export async function judgeNetplay(set, label) {
  const faults = [];
  for (const r of RECORDERS) faults.push(...(await judgeOne(r, r.on === "server" ? set.server : set.clients[0])));
  return { lines: [faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: no script started or stopped a recording, and the console did both`], failed: faults.length ? 1 : 0 };
}

export const CONFIGS = [{ name: "recorders", players: 1, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "recordsafety", wad: buildRecordSafetyWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
