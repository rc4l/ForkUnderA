// [Kaori-Chani] Monsters that each make an effect every 90 tics, while one client stands still for
// eight seconds from early in a time freeze: exit 0 when it then makes their effects when the other
// client does, none of its mirrors left behind by the stall or by the freeze it ran past.
//
// usage:  node scenarios/netstallclock.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] A stall far past the 64 tics a client makes up, begun LEAD tics into the freeze,
// which ends well inside it.
export const STALL_MS = 8000, FREEZE_TICS = 150, LEAD = 20;
// [Kaori-Chani] The tics watched after it, over three loops, and how far off an effect may be: one
// left behind by the freeze is off by over 20.
export const PERIOD = 90, WATCH_TICS = 330, SLACK = 10;
// [Kaori-Chani] The first instants after the stall don't count, as it makes up its last tics then.
export const SETTLE_MS = 400;
export const MONSTERS = 6;
const each = [...Array(MONSTERS).keys()];
const monster = (k) => `ZxClockMonster${k}`, mark = (k) => `ZxClockMark${k}`;
export const DECORATE = `
Actor ZxClockFreezer : PowerTimeFreezer\n{\n  Powerup.Duration ${FREEZE_TICS}\n}
${each.map((k) => `Actor ${monster(k)} ${20700 + k}
{\n  Radius 16\n  Height 56\n  States\n  {\n  Spawn:
    TROO C ${1 + k * PERIOD / MONSTERS}\n  Run:\n    TROO A ${PERIOD - 1}
    TROO B 1 A_SpawnItemEx("${mark(k)}", 0, 0, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_CLIENTSIDE)
    Goto Run\n  }\n}
Actor ${mark(k)}\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A -1
    Stop\n  }\n}`).join("\n")}`;

const STRINGS = ["ZxClockFreezer", "zxclock ", ...each.map(mark)];
const str = (s) => [PCD.PUSHNUMBER, STRINGS.indexOf(s)], num = (n) => [PCD.PUSHNUMBER, n];
// [Kaori-Chani] A client's line on the tic a monster's effect is first there.
const watchScript = (k) => (at) => new AcsScript().label("tic")
  .emit(...str(mark(k)), ...num(0), PCD.THINGCOUNTNAME, PCD.ASSIGNSCRIPTVAR, 0)
  .emit(PCD.PUSHSCRIPTVAR, 0, PCD.PUSHSCRIPTVAR, 1, PCD.EQ).jump(PCD.IFGOTO, "none")
  .emit(PCD.BEGINPRINT, ...str("zxclock "), PCD.PRINTSTRING, ...num(k), PCD.PRINTNUMBER, PCD.ENDLOG)
  .emit(PCD.PUSHSCRIPTVAR, 0, PCD.ASSIGNSCRIPTVAR, 1)
  .label("none").emit(PCD.DELAYDIRECT, 1).jump(PCD.GOTO, "tic").words(at);
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED, flags: SCRIPTF.NET,
    code: [...str("ZxClockFreezer"), ...num(1), PCD.GIVEINVENTORY, PCD.TERMINATE] },
  ...each.map((k) => ({ number: 10 + k, type: SCRIPT.OPEN, flags: SCRIPTF.CLIENTSIDE,
    code: watchScript(k) })),
];

export function buildStallClockPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 900, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[1000, 128], [1100, 128], [1200, 128]]);
  each.forEach((k) => m.thing({ x: 300 + 200 * k, y: 700, angle: 270, type: 20700 + k }));
  return pk3([{ name: "maps/MAP01.wad",
    data: wad(mapLumps("MAP01", m, { behavior: acsScripts(SCRIPTS, STRINGS) })) },
  { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] The monsters whose effects the stalled client told between `from` and `to`, in ms,
// with the nearest of the other's over SLACK tics away, and those that made none.
export function clockFaults(stalled, other, from, to) {
  return each.flatMap((k) => {
    const late = stalled[k].filter((t) => t >= from && t <= to).map((t) =>
      other[k].map((u) => t - u).sort((a, b) => Math.abs(a) - Math.abs(b))[0] ?? Infinity)
      .map((ms) => Math.round(ms * 35 / 1000));
    if (!late.length) return [`monster ${k} made no effect after the stall`];
    const off = late.filter((d) => Math.abs(d) > SLACK);
    return off.length ? [`monster ${k}'s effects were ${off.join(", ")} tics off`] : [];
  });
}

// [Kaori-Chani] When each client's log told each monster's effects, until stop is called.
function watchMarks(clients) {
  const at = clients.map(() => each.map(() => []));
  const read = clients.map((m) => readEngineLog(m.inst).length);
  const timer = setInterval(() => clients.forEach((m, i) => {
    const text = readEngineLog(m.inst), now = Date.now();
    // [Kaori-Chani] Up to the last whole line, so a line half written is read the next time.
    const end = text.lastIndexOf("\n") + 1;
    for (const r of text.slice(read[i], end).matchAll(/zxclock (\d+)/g)) at[i][+r[1]].push(now);
    read[i] = Math.max(read[i], end);
  }), 12);
  return { at, stop: () => clearInterval(timer) };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, [player] = set.clients;
  const marks = watchMarks(set.clients);
  try {
    await cap.exec(player.c, "puke 1", { quietMs: 20 });
    await cap.waitTics(sc, LEAD);
    await cap.exec(player.c, `fua_debug_framestall_us ${STALL_MS * 1000}`, { quietMs: 60 });
    await cap.exec(player.c, "fua_debug_framestall_us 0", { quietMs: 60, timeoutMs: 30000 });
    const from = Date.now() + SETTLE_MS;
    await cap.waitTics(sc, WATCH_TICS);
    // [Kaori-Chani] One the other client is yet to tell can't be judged.
    const to = Date.now() - SLACK * 1000 / 35;
    return result(label, clockFaults(marks.at[0], marks.at[1], from, to),
      "the client that stood still makes every monster's effects when the other does");
  } finally {
    marks.stop();
  }
}

const base = { players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS } };
export const CONFIGS = [
  { name: "snap3", ...base },
  { name: "snap3threaded", ...base, threaded: true },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netstallclock", wad: buildStallClockPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
