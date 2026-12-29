// [Kaori-Chani] Hundreds of actors a script removes at once within their last timed frame, each of
// which the server tells of, as a client that lost a datagram would else take it for one that ran
// out: exit 0 when no client makes an effect of them, every last record is heard and none is left.
// [Kaori-Chani] Its report is what that costs: the snapshot bytes a client is sent from the removal
// on, beside as many removed whose last frames make nothing, of which nothing is told.
//
// usage:  node scenarios/netlastcull.mjs
import fs from "node:fs";
import os from "node:os";
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { commandName, commandNames, ENUMS, parseCapture } from "../src/netcap.mjs";
import { lossReportOf, serverReport } from "./netdeathloss.mjs";

// [Kaori-Chani] The actors of each kind, their grid, and the tics of the last frame and into it.
export const COLUMNS = 25, ROWS = 12, COUNT = COLUMNS * ROWS, STEP = 40, STAY = 14, CUT_AT = 6;
export const LOUD = "ZxCullLoud", QUIET = "ZxCullQuiet", MARK = "ZxCullMark";
export const GROUPS = [{ name: "with effects", cls: LOUD, type: 20710, tid: 1, script: 1 },
  { name: "without", cls: QUIET, type: 20711, tid: 2, script: 2 }];
// [Kaori-Chani] The tics a kept record may go on for (SNAP_END_HOLD), and a few.
export const READ_TICS = CUT_AT + 120;
const Y0 = 256;

const actor = ({ cls, type }) => `Actor ${cls} ${type}
{
  Radius 8
  Height 16
  States
  {
  Spawn:
    BAL1 A -1
    Stop
  Fade:
    BAL1 D ${STAY}
    TNT1 A 0${cls === LOUD ? ` A_SpawnItemEx("${MARK}", 0, 0, 0, 0, 0, 0, 0, SXF_CLIENTSIDE)` : ""}
    Stop
  }
}
`;
export const DECORATE = `${GROUPS.map(actor).join("")}Actor ${MARK}
{
  +CLIENTSIDEONLY
  +NOINTERACTION
  States
  {
  Spawn:
    TNT1 A 3000
    Stop
  }
}
`;
const cullCode = ({ tid }) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1,
  PCD.SETACTORSTATE, PCD.DROP, PCD.DELAYDIRECT, CUT_AT,
  ...callSpecial(SPECIAL.Thing_Remove, [tid]), PCD.TERMINATE];

export function buildCullPk3() {
  const m = new UdmfMap();
  const width = COLUMNS * STEP, depth = Y0 + 2 * ROWS * STEP;
  m.room(0, 0, width + 80, depth + 80, { heightfloor: 0, heightceiling: 256,
    texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
  () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: width / 2, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [64, 128, -64].map((dx) => [width / 2 + dx, 64]));
  for (const [g, { type, tid }] of GROUPS.entries())
    for (let k = 0; k < COUNT; k++)
      m.thing({ x: 60 + (k % COLUMNS) * STEP, angle: 0, type, id: tid,
        y: Y0 + (g * ROWS + Math.floor(k / COLUMNS)) * STEP });
  const behavior = acsScripts(GROUPS.map((g) => ({ number: g.script, type: SCRIPT.CLOSED,
    code: cullCode(g) })), ["Fade"]);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] Each client's snapshot bytes of a capture: in all, and in its fullest tic.
export function snapshotBytes(lines, names) {
  const tics = new Map();
  for (const l of lines.filter((x) => commandName(names, x.id, x.ext) === "SVC2_SNAPSHOT")) {
    const own = tics.get(l.client) ?? new Map();
    tics.set(l.client, own.set(l.tic, (own.get(l.tic) ?? 0) + l.size));
  }
  return [...tics].sort(([a], [b]) => a - b).map(([client, own]) => ({ client,
    sum: [...own.values()].reduce((a, b) => a + b, 0), most: Math.max(...own.values()) }));
}
export const bytesText = (sent) => sent.map(({ client, sum, most }) =>
  `client ${client} ${sum} bytes, ${most} in its fullest tic`).join(", ");

// [Kaori-Chani] A machine's faults: actors left, and effects of ones that never ran out.
export function machineFaults(rows) {
  const count = (cls) => (rows || []).filter((r) => r.c === cls).length, faults = [];
  for (const { cls } of GROUPS) if (count(cls)) faults.push(`${count(cls)} ${cls} are left`);
  if (count(MARK)) faults.push(`${count(MARK)} effects of removed actors were made`);
  return faults;
}
// [Kaori-Chani] The report's: a removed actor not told of, or a client never heard to have it.
export const reportFaults = ({ ends, untold }) => ((ends === COUNT) && (untold === 0)) ? []
  : [`${ends ?? 0} last records kept and ${untold ?? 0} dropped untold, not ${COUNT} and 0`];

export async function judgeNetplay(set, label) {
  const sc = set.server.c, names = commandNames(fs.readFileSync(ENUMS, "utf8")), said = [];
  const held = (await actorRows(sc, { all: true })).filter((r) => r.c === LOUD).length;
  const faults = (held === COUNT) ? [] : [`the server has ${held} ${LOUD}, not ${COUNT}`];
  await serverReport(set);
  await cap.exec(sc, "fua_snap_stats 600", { quietMs: 100 });
  for (const { name, script } of GROUPS) {
    const run = `${label.replace(/\W+/g, "-")}-${script}`;
    const file = path.join(os.tmpdir(), `fua-netlastcull-${run}.netcap`).replace(/\\/g, "/");
    await cap.exec(sc, `fua_netcap_start "${file}"`, { quietMs: 100 });
    await cap.exec(sc, `puke ${script}`, { quietMs: 100 });
    await cap.waitTics(sc, READ_TICS);
    await cap.exec(sc, "fua_netcap_stop", { quietMs: 100 });
    const sent = snapshotBytes(parseCapture(fs.readFileSync(file, "utf8")), names);
    said.push(`${name}: ${bytesText(sent)}`);
  }
  faults.push(...reportFaults(lossReportOf(await serverReport(set))));
  await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
  for (const m of [set.server, ...set.clients]) {
    const rows = await actorRows(m.c, { all: true });
    faults.push(...machineFaults(rows).map((f) => `${who(m)}: ${f}`));
  }
  const r = result(label, faults, `no client made an effect of ${COUNT} actors removed at once`);
  return { ...r, line: `${r.line}; ${said.join("; ")}` };
}

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, both = { players: 1, observers: 1 };
export const CONFIGS = [
  { name: "snap3", ...both, serverCvars: level3 },
  { name: "snap3ping100loss", ...both, lag: "100", loss: "5", serverCvars: level3 },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netlastcull", wad: buildCullPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
