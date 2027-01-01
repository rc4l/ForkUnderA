// [MGOOOOOO] Actors that something takes away around a jump on their last frames, a hundred of each: exit 0 when every client makes each one's effects as often as the server ran them.
// [MGOOOOOO] One lot goes before its turn with the jump still ahead, one goes on the tic it passed a jump on, which a client may take either way, so the server keeps a last record of each, three go round a loop with a jump back to its first frame in it, and one is held on a frame by a check that no client can make.
//
// usage:  node scenarios/netlastdraws.mjs [port] [--config snap3|snap3slow]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { lossReportOf, serverReport } from "./netdeathloss.mjs";

export const COLUMNS = 25, ROWS = 4, COUNT = COLUMNS * ROWS, STEP = 40, STAY = 14, CUT_AT = 6, HOLD = 7, READ_TICS = 140;
const Y0 = 256, TAKER = "ZxDrawTaker", TAKER_TID = 90, MARK = "ZxDrawMark", SAID = "ZxDrawSaid", LONG = "ZxDrawLong", KEY = "ZxDrawKey";
const spawn = (cls, flags) => `TNT1 A 0 A_SpawnItemEx("${cls}", 0, 0, 0, 0, 0, 0, 0, ${flags})`;
// [MGOOOOOO] An effect: the server's own count of it, then what each client makes.
const effect = [spawn(SAID, "SXF_NOCHECKPOSITION"), spawn(MARK, "SXF_NOCHECKPOSITION | SXF_CLIENTSIDE")];
// [MGOOOOOO] Each lot's frames past its Fade label, first one long enough for clients to hear of before any effect, the tic it is taken away on, none for a script's own removal once its first stay is over, and whether the server keeps a last record of each.
export const GROUPS = [
  { name: "a jump ahead", cls: "ZxDrawAhead", after: CUT_AT, fade: [`BAL1 D ${STAY}`, 'TNT1 A 0 A_Jump(128, "Stay")', ...effect, "Stop", "Stay:", "BAL1 B -1", "Stop"] },
  { name: "a jump behind", cls: "ZxDrawWent", told: true, fade: [`BAL1 D ${STAY}`, ...effect, 'TNT1 A 0 A_Jump(128, "Long")', "BAL1 B 5", "Stop", "Long:", spawn(LONG, "SXF_NOCHECKPOSITION"), "BAL1 C -1", "Stop"] },
  { name: "a loop", cls: "ZxDrawLoop", after: STAY + 30, fade: [`BAL1 D ${STAY}`, "Round:", "BAL1 A 1", ...effect, 'TNT1 A 0 A_Jump(128, "Round")', "BAL1 B 1", ...effect, "Loop"] },
  { name: "a loop of its own frames' effects", cls: "ZxDrawLoopOwn", after: STAY + 30, fade: [`BAL1 D ${STAY}`, "Round:", effect[0], effect[1].replace("TNT1 A 0", "BAL1 A 1"), 'TNT1 A 0 A_Jump(128, "Round")', effect[0], effect[1].replace("TNT1 A 0", "BAL1 B 2"), "Loop"] },
  // [MGOOOOOO] A frame whose jump is taken is left at once, whatever its stay.
  { name: "a loop whose jump has a stay", cls: "ZxDrawLoopStay", after: STAY + 30, fade: [`BAL1 D ${STAY}`, "Round:", "BAL1 A 1", ...effect, 'BAL1 C 1 A_Jump(128, "Round")', ...effect, "Loop"] },
  // [MGOOOOOO] No client knows what an actor carries, so one that hears of its last round with its leave may not go on past it.
  { name: "a frame held by what it carries", cls: "ZxDrawHeld", after: STAY + 4 * HOLD + 1, fade: [`TNT1 A 0 A_GiveInventory("${KEY}", 1)`, `BAL1 D ${STAY}`, "Hold:", `BAL1 A ${HOLD}`, `TNT1 A 0 A_JumpIfInventory("${KEY}", 1, "Hold")`, ...effect, "BAL1 B -1", "Stop"] },
];
const lines = (list) => list.map((l) => (l.endsWith(":") ? `  ${l}` : `    ${l}`)).join("\n");
const actor = (name, props, states) => `Actor ${name}\n{\n  ${props}\n  States\n  {\n${lines(states)}\n  }\n}\n`;
export const DECORATE = GROUPS.map((g, i) => actor(`${g.cls} ${20721 + i}`, "Radius 8\n  Height 16", ["Spawn:", "BAL1 A -1", "Stop", "Fade:", ...g.fade])).join("")
  + actor(`${TAKER} 20720`, "+NOINTERACTION", ["Spawn:", "TNT1 A -1", "Stop", ...GROUPS.flatMap((g, i) => (g.after ? [`Take${i}:`, `TNT1 A ${g.after}`, `TNT1 A 0 Thing_Remove(${i + 1})`, "Goto Spawn"] : []))])
  + `Actor ${KEY} : Inventory\n{\n  Inventory.MaxAmount 1\n}\n`
  + actor(MARK, "+CLIENTSIDEONLY\n  +NOINTERACTION", ["Spawn:", "TNT1 A 3000", "Stop"]) + [SAID, LONG].map((n) => actor(n, "+SERVERSIDEONLY\n  +NOINTERACTION", ["Spawn:", "TNT1 A 3000", "Stop"])).join("");

export function buildDrawsPk3() {
  const m = new UdmfMap(), width = COLUMNS * STEP + 80;
  m.room(0, 0, width, Y0 + GROUPS.length * ROWS * STEP + 80, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  // [MGOOOOOO] First, so that its turn comes ahead of theirs.
  m.thing({ x: 40, y: 64, angle: 0, type: 20720, id: TAKER_TID });
  m.thing({ x: width / 2, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [64, 128, -64].map((dx) => [width / 2 + dx, 64]));
  for (const [g] of GROUPS.entries())
    for (let k = 0; k < COUNT; k++) m.thing({ x: 60 + (k % COLUMNS) * STEP, y: Y0 + (g * ROWS + Math.floor(k / COLUMNS)) * STEP, angle: 0, type: 20721 + g, id: g + 1 });
  const strings = ["Fade", ...GROUPS.map((_, i) => `Take${i}`)];
  const set = (tid, label) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, strings.indexOf(label), PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP];
  const scripts = GROUPS.map((g, i) => ({ number: i + 1, type: SCRIPT.CLOSED, code: [...set(i + 1, "Fade"), ...(g.after ? set(TAKER_TID, `Take${i}`) : [PCD.DELAYDIRECT, STAY, ...callSpecial(SPECIAL.Thing_Remove, [i + 1])]), PCD.TERMINATE] }));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, strings) })) }, { name: "decorate.txt", data: DECORATE }]);
}

// [MGOOOOOO] How many of the effects at each of a group's places a machine has, by place.
export function effectsAt(rows, cls, g) {
  const at = Array(COUNT).fill(0);
  for (const r of (rows ?? []).filter((x) => x.c === cls)) {
    const k = Math.round((r.x - 60) / STEP), row = Math.round((r.y - Y0) / STEP) - g * ROWS;
    if (row >= 0 && row < ROWS) at[row * COLUMNS + k]++;
  }
  return at;
}
// [MGOOOOOO] A client's count against the server's: those of a group's actors with too few or too many.
export function groupFaults(own, server) {
  const less = own.filter((n, k) => n < server[k]).length, more = own.filter((n, k) => n > server[k]).length;
  return [...(less ? [`${less} of ${COUNT} made too few`] : []), ...(more ? [`${more} of ${COUNT} made too many`] : [])];
}

export async function judgeNetplay(set, label, { config = {} } = {}) {
  const sc = set.server.c, out = [];
  // [MGOOOOOO] Slow enough that a client often reads an actor's last record and its leave at once.
  for (const m of config.stallUs ? set.clients : []) await cap.exec(m.c, `fua_debug_framestall_us ${config.stallUs}`, { quietMs: 100 });
  await cap.waitTics(sc, 35);
  for (const [g, { name, cls, told }] of GROUPS.entries()) {
    await serverReport(set);
    await cap.exec(sc, "fua_snap_stats 600", { quietMs: 100 });
    await cap.exec(sc, `puke ${g + 1}`, { quietMs: 60 });
    await cap.waitTics(sc, READ_TICS);
    const report = lossReportOf(await serverReport(set)), rows = await actorRows(sc, { all: true }), server = effectsAt(rows, SAID, g);
    const left = rows.filter((r) => r.c === cls).length, long = rows.filter((r) => r.c === LONG).length, sum = server.reduce((a, b) => a + b, 0), faults = [];
    for (const m of set.clients) faults.push(...groupFaults(effectsAt(await actorRows(m.c, { all: true }), MARK, g), server).map((f) => `${who(m)}: ${f}`));
    if (told && report.ends !== COUNT) faults.push(`the server kept ${report.ends ?? 0} last records of ${COUNT}`);
    if (left || (told && (long === 0 || long === COUNT))) faults.push(`tested nothing: ${left} of ${COUNT} are left, ${long} had jumped`);
    if (process.env.ZX_COUNTS) console.log(name, "server", server.slice(0, 12).join(" "), "client", effectsAt(await actorRows(set.clients[0].c, { all: true }), MARK, g).slice(0, 12).join(" "));
    out.push(`${faults.length ? "FAIL" : "PASS"} ${label} ${name}: ${faults.join("; ") || `each client made the server's ${sum} effects`}`);
  }
  await cap.exec(sc, "fua_snap_stats 0", { quietMs: 100 });
  return { lines: out, failed: out.filter((l) => l.startsWith("FAIL")).length };
}

const level3 = { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 }, both = { players: 1, observers: 1 };
export const CONFIGS = [{ name: "snap3", ...both, serverCvars: level3 }, { name: "snap3slow", ...both, stallUs: 50000, serverCvars: level3 }];

runScenarioIfMain(import.meta.url, () => ({ name: "netlastdraws", wad: buildDrawsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
