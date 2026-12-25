// [Doruk-Aksoy] The stock lights.pk3 and brightmaps.pk3 at a join (features/stock-extras): a joining client loads only the server's files, so it joins without them however it joins and whatever copies it has.
//
// usage:  node scenarios/netstockextras.mjs
import fs from "node:fs";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, readEngineLog } from "../src/netplay.mjs";
import { resolveEngine } from "../src/launch.mjs";
import { scaled } from "../src/timeouts.mjs";
import { tempDir } from "../src/tempdir.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 96 };
export const EXTRAS = ["lights.pk3", "brightmaps.pk3"];
// [Doruk-Aksoy] An edited lights.pk3, a copy other than the server's as a server of another build has: a big light on every player.
export const EDITED_GLDEFS = "pointlight FUA_SEEPLAYERS\n{\n  color 1.0 1.0 1.0\n  size 256\n}\n\nobject DoomPlayer\n{\n  frame PLAY { light FUA_SEEPLAYERS }\n}\n";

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

// [Doruk-Aksoy] The log of the engine's last startup, as a join from a running engine restarts it onto the server's files.
export function lastStartup(logText) {
  const text = String(logText);
  const at = text.lastIndexOf("W_Init:");
  return at < 0 ? text : text.slice(at);
}

// [Doruk-Aksoy] A runnable copy of the engine's folder with lights.pk3 replaced, files linked where the disk allows and copied where not.
export function editedEngineDir(engine, lightsPk3, { _fs = fs } = {}) {
  const from = path.dirname(engine), binary = path.basename(engine);
  const dir = tempDir("netstockextras-");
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
  results.push(judgeJoin(label, "a client with the stock copies", { joined: true, added: extrasAdded(readEngineLog(set.clients[0].inst)), wantJoined: true, wantAdded: [] }));

  // [Doruk-Aksoy] Each runs as its own client and joins without the extras, as the server never lists them.
  const joins = [
    ["a client with -nolights -nobrightmaps", { args: ["-nolights", "-nobrightmaps"] }],
    ["a client with autoloadlights and autoloadbrightmaps off", { startCvars: { autoloadlights: "false", autoloadbrightmaps: "false" } }],
    ["a client started offline that joins from the browser", { via: "browser" }],
    ["a client started offline that types connect", { via: "console" }],
  ];
  for (const [who, spec] of joins) {
    const j = await tryJoin(set, spec);
    results.push(judgeJoin(label, who, { joined: j.joined, added: extrasAdded(lastStartup(j.log)), wantJoined: true, wantAdded: [] }));
  }

  const edited = editedEngineDir(resolveEngine(), buildEditedLightsPk3());
  try {
    const other = await tryJoin(set, { engine: edited.engine });
    results.push(judgeJoin(label, "a client whose lights.pk3 is not the server's", { joined: other.joined, added: extrasAdded(other.log), wantJoined: true, wantAdded: [] }));
  } finally {
    // [Doruk-Aksoy] The copy goes once its engine is closed with the set; a held file is left for the OS's temp sweep.
    process.once("exit", () => { try { fs.rmSync(edited.dir, { recursive: true, force: true }); } catch { /* held */ } });
  }
  return { lines: results.map((r) => r.line), failed: results.reduce((n, r) => n + r.failed, 0) };
}

export const CONFIGS = [{ name: "joins", players: 1 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netstockextras", wad: buildNetStockExtrasPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
