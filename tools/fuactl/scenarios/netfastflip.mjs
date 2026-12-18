// [Kaori-Chani] Barrels cycling Fast states, one turning its own ALWAYSFAST on, and a random one:
// exit 0 when the server's appearance walk, which withholds APPEAR where a client's mirror gets
// there itself, diverges for neither Fast barrel, as it reads each actor's own flags.
//
// usage:  node scenarios/netfastflip.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { readEngineLog, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] A barrel at its class's flags, one whose action turns ALWAYSFAST on as it spawns,
// and one with a random state, whose census lines show the window was read.
export const BARRELS = [
  { name: "keep", cls: "ZxFastKeep", ed: 20491, at: [384, 512] },
  { name: "flip", cls: "ZxFastFlip", ed: 20492, at: [512, 512] },
  { name: "random", cls: "ZxFastRandom", ed: 20493, at: [640, 512] },
];
// [Kaori-Chani] The Fast cycle's tics, scaled to 2 and 3 where the barrel is fast, at a skill that
// leaves them; a random state's range, then the tics the census runs before the read.
export const CYCLE = [3, 5], RANDOM = [2, 6], RUN_TICS = 700;
// [Kaori-Chani] The fewest decisions the random barrel's line must show, and the share of a Fast
// barrel's decisions the walk may call diverged.
export const MIN_DECISIONS = 50, DIVERGED_SHARE = 0.1;
export const ROOM = [1024, 1024];

export const DECORATE = `
Actor ZxFastKeep 20491
{
  Radius 10
  Height 32
  States
  {
  Spawn:
    BAR1 A 1
  Cycle:
    BAR1 A ${CYCLE[0]} Fast
    BAR1 B ${CYCLE[1]} Fast
    Loop
  }
}

Actor ZxFastFlip : ZxFastKeep 20492
{
  States
  {
  Spawn:
    BAR1 A 1
    BAR1 A 0 A_ChangeFlag("ALWAYSFAST", true)
    Goto Cycle
  }
}

Actor ZxFastRandom : ZxFastKeep 20493
{
  States
  {
  Spawn:
    BAR1 A 1
  Shuffle:
    BAR1 A random(${RANDOM[0]}, ${RANDOM[1]})
    BAR1 B ${CYCLE[1]}
    Loop
  }
}
`;

export function buildFastMap() {
  const m = new UdmfMap();
  m.room(0, 0, ROOM[0], ROOM[1], { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 448, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[576, 128], [704, 128], [320, 128]]);
  for (const b of BARRELS) m.thing({ x: b.at[0], y: b.at[1], angle: 0, type: b.ed });
  return m;
}

export function buildFastPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildFastMap())) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] Each class's line of fua_snap_unwalkable: its underivable count, its decisions and
// each reason's count, by class name; a class with none underivable is not listed.
export const CENSUS_LINE = /^\s+(Zx\w+)\s+(\d+) of (\d+) decisions underivable(.*)$/gm;
export function censusLines(log) {
  const out = {};
  for (const m of String(log).matchAll(CENSUS_LINE)) {
    const reasons = {};
    for (const part of m[4].split(", ").slice(1)) {
      const at = part.lastIndexOf(" ");
      reasons[part.slice(0, at)] = Number(part.slice(at + 1));
    }
    out[m[1]] = { under: Number(m[2]), decisions: Number(m[3]), reasons };
  }
  return out;
}

// [Kaori-Chani] The census's faults: the random barrel's line missing or short, so no window was
// read, and a Fast barrel whose decisions the walk calls diverged past the share.
export function censusFaults(lines) {
  const faults = [];
  const random = lines[BARRELS[2].cls];
  if (!random || (random.decisions < MIN_DECISIONS))
    faults.push(`the census lists ${random ? random.decisions : "no"} decisions for `
      + `${BARRELS[2].cls}, under ${MIN_DECISIONS}, so it read no window`);
  for (const b of BARRELS.slice(0, 2)) {
    const line = lines[b.cls];
    const diverged = line?.reasons.diverged ?? 0;
    if (line && (diverged > line.decisions * DIVERGED_SHARE))
      faults.push(`the walk calls ${diverged} of ${b.cls}'s ${line.decisions} decisions diverged, `
        + `over ${DIVERGED_SHARE * 100}%, so it read `
        + `${b.name === "flip" ? "the class's flags, not the actor's" : "the wrong flags"}`);
  }
  return faults;
}

// [Kaori-Chani] The PASS line's census: each barrel's diverged decisions of its listed ones.
export const censusText = (lines) => BARRELS.map((b) => {
  const line = lines[b.cls];
  return line ? `${b.name} ${line.reasons.diverged ?? 0} diverged of ${line.decisions}`
    : `${b.name} unlisted`;
}).join(", ");

export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  await cap.waitTics(sc, RUN_TICS);
  if (Number(config?.serverCvars?.fua_snap ?? 0) === 0)
    return result(label, [], "legacy withholds no APPEAR, so no walk reads the flags");
  const from = readEngineLog(set.server.inst).length;
  await cap.exec(sc, "fua_snap_unwalkable ZxFast", { quietMs: 200 });
  const done = () => /fua_snap_unwalkable: \d+ classes listed/
    .test(readEngineLog(set.server.inst).slice(from));
  for (let t = 0; (t < 70) && !done(); t += 5) await cap.waitTics(sc, 5);
  const lines = censusLines(readEngineLog(set.server.inst).slice(from));
  const faults = done() ? censusFaults(lines).map((f) => `${who(set.server)}: ${f}`)
    : [`${who(set.server)}: fua_snap_unwalkable never answered`];
  return result(label, faults, `no Fast barrel's walk diverged: ${censusText(lines)}`);
}

// [Kaori-Chani] Legacy as the control, then level 3, where FLAGS carries the flip to the mirror.
// [Kaori-Chani] Level 3 turns the census on, as it tallies only under fua_snap_classcensus.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3, fua_snap_classcensus: 1 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netfastflip", wad: buildFastPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
