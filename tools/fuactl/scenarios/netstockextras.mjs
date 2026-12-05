// [Doruk-Aksoy] The stock lights.pk3 and brightmaps.pk3 at a join (features/stock-extras): a client with the stock copies or with them off joins, one with an edited lights.pk3 is refused.
//
// usage:  node scenarios/netstockextras.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, readEngineLog } from "../src/netplay.mjs";
import { resolveEngine } from "../src/launch.mjs";
import { scaled } from "../src/timeouts.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 };
export const EXTRAS = ["lights.pk3", "brightmaps.pk3"];
// [Doruk-Aksoy] The cheat an edited lights.pk3 would carry: a big light on every player, so enemies show in the dark.
export const EDITED_GLDEFS = "pointlight FUA_SEEPLAYERS\n{\n  color 1.0 1.0 1.0\n  size 256\n}\n\nobject DoomPlayer\n{\n  frame PLAY { light FUA_SEEPLAYERS }\n}\n";
export const REFUSED = "Protected lump authentication failed";

export function buildNetStockExtrasPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256], [3, 384], [4, 512]]) m.thing({ x, y: 64, angle: 90, type });
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) }]);
}

export function buildEditedLightsPk3() {
  return pk3([{ name: "gldefs.txt", data: EDITED_GLDEFS }]);
}

// [Doruk-Aksoy] Which stock extras a log says the engine added, by file name, with the engine's colour escapes (\x1c then a letter or [name]) taken out first.
export function extrasAdded(logText) {
  const text = String(logText).replace(/\x1c(\[[^\]]*\]|.)/g, "");
  return EXTRAS.filter((name) => new RegExp(`^ ?adding .*[\\\\/]${name.replace(".", "\\.")}(?=,|\\s*$)`, "im").test(text));
}

// [Doruk-Aksoy] A runnable copy of the engine's folder with lights.pk3 replaced, files linked where the disk allows and copied where not.
export function editedEngineDir(engine, lightsPk3, { tmp = os.tmpdir(), _fs = fs } = {}) {
  const from = path.dirname(engine), binary = path.basename(engine);
  const dir = _fs.mkdtempSync(path.join(tmp, "netstockextras-"));
  for (const name of _fs.readdirSync(from)) {
    // [Doruk-Aksoy] The engine by its own name, since Linux's has no extension, and Linux's .so libraries beside Windows' dlls.
    if ((name !== binary && !/\.(exe|dll|pk3|so(\.\d+)*)$/i.test(name)) || name.toLowerCase() === "lights.pk3") continue;
    const src = path.join(from, name);
    if (!_fs.statSync(src).isFile()) continue;
    try { _fs.linkSync(src, path.join(dir, name)); } catch { _fs.copyFileSync(src, path.join(dir, name)); }
  }
  _fs.writeFileSync(path.join(dir, "lights.pk3"), lightsPk3);
  return { dir, engine: path.join(dir, binary) };
}

// [Doruk-Aksoy] One check of a client's join and the extras it loaded, as a line and a fail count.
export function judgeJoin(label, who, { joined, added, wantJoined, wantAdded }) {
  const ok = joined === wantJoined && added.join(",") === wantAdded.join(",");
  const said = `${joined ? "joined" : "was refused"} with [${added.join(", ")}]`;
  return { line: `${ok ? "PASS" : "FAIL"} ${label}: ${who} ${said}${ok ? "" : `, wanted ${wantJoined ? "a join" : "a refusal"} with [${wantAdded.join(", ")}]`}`, failed: ok ? 0 : 1 };
}

async function tryJoin(set, spec) {
  try {
    await addClient(set, spec, { timeoutMs: scaled(25000) });
    return { joined: true, log: readEngineLog(set.clients.at(-1).inst) };
  } catch (e) {
    return { joined: false, log: `${readEngineLog(set.clients.at(-1).inst)}\n${e.message}` };
  }
}

export async function judgeNetplay(set, label) {
  const results = [];
  const serverAdded = extrasAdded(readEngineLog(set.server.inst));
  results.push(judgeJoin(label, "the server", { joined: true, added: serverAdded, wantJoined: true, wantAdded: EXTRAS }));
  results.push(judgeJoin(label, "a client with the stock copies", { joined: true, added: extrasAdded(readEngineLog(set.clients[0].inst)), wantJoined: true, wantAdded: EXTRAS }));

  const switches = await tryJoin(set, { args: ["-nolights", "-nobrightmaps"] });
  results.push(judgeJoin(label, "a client with -nolights -nobrightmaps", { joined: switches.joined, added: extrasAdded(switches.log), wantJoined: true, wantAdded: [] }));

  const settings = await tryJoin(set, { startCvars: { autoloadlights: "false", autoloadbrightmaps: "false" } });
  results.push(judgeJoin(label, "a client with autoloadlights and autoloadbrightmaps off", { joined: settings.joined, added: extrasAdded(settings.log), wantJoined: true, wantAdded: [] }));

  const edited = editedEngineDir(resolveEngine(), buildEditedLightsPk3());
  try {
    const cheat = await tryJoin(set, { engine: edited.engine });
    const named = cheat.log.includes(REFUSED);
    const r = judgeJoin(label, "a client with an edited lights.pk3", { joined: cheat.joined, added: extrasAdded(cheat.log), wantJoined: false, wantAdded: EXTRAS });
    results.push(named || r.failed ? r : { line: `FAIL ${label}: the edited client's refusal never named "${REFUSED}"`, failed: 1 });
  } finally {
    // [Doruk-Aksoy] The copy goes once its engine is closed with the set; a held file is left for the OS's temp sweep.
    process.once("exit", () => { try { fs.rmSync(edited.dir, { recursive: true, force: true }); } catch { /* held */ } });
  }
  return { lines: results.map((r) => r.line), failed: results.reduce((n, r) => n + r.failed, 0) };
}

export const CONFIGS = [{ name: "joins", players: 1 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netstockextras", wad: buildNetStockExtrasPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
