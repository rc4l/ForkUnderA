// [Kaori-Chani] Three ACS-spawned copies of a +NONETID effect on zxglow, one given zxred and one a
// tint of its own before their first tick, the third left plain: exit 0 when each client holds each
// copy's material and own uniforms as the server does, where a copy event carried neither (B.12).
//
// usage:  node scenarios/netdressedcopy.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { GLDEFS, SHADERS } from "./hwactormaterials.mjs";

export const FX = "ZxDressFx";
// [Kaori-Chani] Each copy's spot and the tid it holds for its script's calls alone, and what it
// holds after: its material's name and own uniform mask, absent for none.
export const COPIES = [
  { name: "material", spot: 11, tid: 21, x: 256, want: { mat: "zxred" } },
  { name: "uniform", spot: 12, tid: 22, x: 512, want: { mat: "zxglow", uni: 1 } },
  { name: "plain", spot: 13, tid: 23, x: 768, want: { mat: "zxglow" } },
];
export const ROW_Y = 384, X_SLACK = 1;

export const DECORATE = `
Actor ${FX}
{
  +NONETID
  +NOINTERACTION
  +NOGRAVITY
  fua_Material "zxglow"
  States
  {
  Spawn:
    BAL1 A 3000
    Stop
  }
}
`;

// [Kaori-Chani] The ACS functions by number, as fua.acs declares them.
const F = { material: 24006, uniform3f: 24009 };
export const STRINGS = [FX, "zxred", "tint"];
const s = (name) => STRINGS.indexOf(name);
const drop = (words) => [...words, PCD.DROP];

// [Kaori-Chani] Puked on the server: each copy spawned at its spot with its tid, the first two
// dressed by it, then every tid taken away in the same tic, so the TID rule sees none at the flush.
export const SCRIPTS = [
  { open: false, number: 1, code: [
    ...COPIES.flatMap((c) => drop(callFunc(ACSF.SpawnSpotForced, [s(FX), c.spot, c.tid, 0]))),
    ...drop(callFunc(F.material, [COPIES[0].tid, s("zxred")])),
    ...drop(callFunc(F.uniform3f, [COPIES[1].tid, s("tint"), 0, 65536, 0])),
    ...COPIES.flatMap((c) => callSpecial(SPECIAL.Thing_ChangeTID, [c.tid, 0])),
    PCD.TERMINATE] },
];

export function buildDressMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, { heightfloor: 0, heightceiling: 160, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "BROWN1" } }));
  m.thing({ x: 384, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[512, 64], [640, 64], [768, 64]]);
  for (const c of COPIES)
    m.thing({ x: c.x, y: ROW_Y, angle: 270, type: THING.MapSpot, id: c.spot });
  return m;
}

export function buildDressPk3() {
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDressMap(),
      { behavior: acsScripts(SCRIPTS, STRINGS) })) },
    { name: "decorate.txt", data: DECORATE },
    { name: "gldefs.txt", data: GLDEFS },
    ...Object.entries(SHADERS).map(([name, src]) => ({ name: `shaders/${name}.fp`, data: src })),
  ]);
}

const look = (r) => `${r.mat ?? "none"}/${r.uni ?? 0}`;

// [Kaori-Chani] One machine's faults: a copy it holds none of at its spot, or one whose material or
// own uniforms differ from what the copy holds.
export function copyFaults(rows) {
  const faults = [];
  for (const c of COPIES) {
    const here = (rows || []).filter((r) => (r.c === FX) && (Math.abs(r.x - c.x) <= X_SLACK)
      && (Math.abs(r.y - ROW_Y) <= X_SLACK));
    if (!here.length) {
      faults.push(`it holds no ${c.name} copy`);
      continue;
    }
    for (const r of here)
      if (((r.mat ?? null) !== (c.want.mat ?? null)) || ((r.uni ?? 0) !== (c.want.uni ?? 0)))
        faults.push(`its ${c.name} copy${r.mirror ? " (a mirror)" : ""} holds ${look(r)}, `
          + `not ${look(c.want)}`);
  }
  return faults;
}

// [Kaori-Chani] One machine's copies for the line, by name, each row's look.
export function copiesText(rows) {
  return COPIES.map((c) => `${c.name} ${(rows || []).filter((r) => (r.c === FX)
    && (Math.abs(r.x - c.x) <= X_SLACK)).map((r) => look(r) + (r.mirror ? "m" : "")).join(",")
    || "-"}`).join(", ");
}

// [Kaori-Chani] Whether a config's clients are judged: at level 3 with the snapshot on, which
// --matrix's level over the legacy config is not; legacy never sent a +NONETID actor's look.
export const isJudged = (config) => Number(config?.serverCvars?.fua_snap_nolegacy ?? 0) >= 3
  && Number(config?.serverCvars?.fua_snap ?? 1) !== 0;

// [Kaori-Chani] Long enough for a copy's enter and props to reach every client.
export const SETTLE_TICS = 70;

export async function judgeNetplay(set, label, ctx) {
  const sc = set.server.c;
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, SETTLE_TICS);
  const judged = isJudged(ctx?.config);
  const server = await actorRows(sc, { all: true });
  const faults = copyFaults(server).map((f) => `${who(set.server)}: ${f}`);
  const named = [];
  for (const m of set.clients) {
    const rows = await actorRows(m.c, { all: true, mirrors: 1 });
    if (judged) faults.push(...copyFaults(rows).map((f) => `${who(m)}: ${f}`));
    named.push(`${who(m)} ${copiesText(rows)}`);
  }
  const r = result(label, faults, "the server's copies hold their looks"
    + (judged ? ", and each client's the same" : ""));
  return { ...r, line: `${r.line}; looks (material/uniforms, m a mirror): the server `
    + `${copiesText(server)}; ${named.join("; ")}${judged ? "" : " (recorded)"}` };
}

// [Kaori-Chani] Legacy as the control, whose clients are recorded, then level 3, which is judged.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netdressedcopy", wad: buildDressPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
