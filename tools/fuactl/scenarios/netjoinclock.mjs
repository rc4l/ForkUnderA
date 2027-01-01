// [Kaori-Chani] Monsters at two speeds that loop, an effect every 90 tics, in a frame that looks
// like the long one they spawned in, and a client that joins once they all do: exit 0 when it makes
// their effects when the server does, none of its mirrors standing the spawn frame out first.
//
// usage:  node scenarios/netjoinclock.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, result } from "../src/netacs.mjs";
import { addClient, readEngineLog, SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] The spawn frame outlasts any record's age in the loop, so a mirror left in it is
// late.
export const SPAWN_TICS = 200, PERIOD = 90, WATCH_TICS = 290;
export const SPEEDS = [1, 2, 1, 2, 1, 2, 1, 2];
// [Kaori-Chani] How far off an effect may be, and no joiner's first instants counted.
export const SLACK = 12, SETTLE_MS = 400;
const each = [...SPEEDS.keys()];
// [Kaori-Chani] A_Log tells the server's log and, as its mirror runs the frame, the client's.
export const DECORATE = each.map((k) => `
Actor ZxJoinMonster${k} ${20700 + k}
{\n  Radius 16\n  Height 56\n  +SYNCHRONIZED\n  fua_AnimSpeed "*", ${SPEEDS[k]}\n  States\n  {
  Spawn:\n    TROO A ${(SPAWN_TICS + k * 11) * SPEEDS[k]}\n  Run:
    TROO A ${(PERIOD - 1) * SPEEDS[k]}\n    TROO B 0 A_Log("zxjoin ${k}.")
    TROO B ${SPEEDS[k]} A_SpawnItemEx("ZxJoinMark", 0, 0, 0, 0, 0, 0, 0, SXF_CLIENTSIDE)
    Goto Run\n  }\n}`).join("\n") + `
Actor ZxJoinMark\n{\n  +CLIENTSIDEONLY\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n    TNT1 A 5
    Stop\n  }\n}\n`;

export function buildJoinClockPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 900, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[1000, 128], [1100, 128], [1200, 128]]);
  each.forEach((k) => m.thing({ x: 200 + 200 * k, y: 700, angle: 270, type: 20700 + k }));
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m)) },
    { name: "decorate.txt", data: DECORATE }]);
}

// [Kaori-Chani] The monsters whose effects the joiner told between `from` and `to`, in ms, with the
// nearest of the server's over SLACK tics away, and those that made none.
export function joinFaults(joiner, server, from, to) {
  return each.flatMap((k) => {
    const late = joiner[k].filter((t) => t >= from && t <= to).map((t) => Math.round(35 / 1000
      * (server[k].map((u) => t - u).sort((a, b) => Math.abs(a) - Math.abs(b))[0] ?? Infinity)));
    const name = `monster ${k} at speed ${SPEEDS[k]}`;
    if (!late.length) return [`${name} made no effect`];
    const off = late.filter((d) => Math.abs(d) > SLACK);
    return off.length ? [`${name}: effects ${off.join(", ")} tics off`] : [];
  });
}

// [Kaori-Chani] When each engine's log told each monster's effects, read from `inst`'s end on.
function watchLog(inst) {
  const at = each.map(() => []);
  let read = readEngineLog(inst).length;
  return { at, poll() {
    const text = readEngineLog(inst), end = text.lastIndexOf("\n") + 1, now = Date.now();
    for (const r of text.slice(read, end).matchAll(/zxjoin (\d+)\./g)) at[+r[1]].push(now);
    read = Math.max(read, end);
  } };
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, logs = [watchLog(set.server.inst)];
  const timer = setInterval(() => logs.forEach((l) => l.poll()), 12);
  try {
    // [Kaori-Chani] Till the last is out of its spawn frame and has looped once.
    await cap.waitTics(sc, SPAWN_TICS + each.length * 11 + PERIOD);
    const joiner = await addClient(set, { role: "player" });
    logs.push(watchLog(joiner.inst));
    const from = Date.now() + SETTLE_MS;
    await cap.waitTics(sc, WATCH_TICS);
    // [Kaori-Chani] One the server's log is yet to tell can't be judged.
    const to = Date.now() - SLACK * 1000 / 35;
    return result(label, joinFaults(logs[1].at, logs[0].at, from, to),
      "a client that joins makes every monster's effects when the server does");
  } finally {
    clearInterval(timer);
  }
}

const base = { players: 1, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS } };
export const CONFIGS = [
  { name: "snap3", ...base },
  { name: "snap3threaded", ...base, threaded: true },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netjoinclock", wad: buildJoinClockPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
