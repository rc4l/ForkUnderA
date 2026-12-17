// [Doruk-Aksoy] Decorations whose loop spawns client-side sparks behind a zero-tic first Spawn frame on the loop's own frame: exit 0 when every client, a late joiner too, holds each one's sparks, before and after Thing_Activate sends the switchables through Active, on the legacy netcode and on snapshot levels 2 and 3.
//
// usage:  node scenarios/netzerotic.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { onSnapshots, addPlayerStarts, who } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const WALL = { texturemiddle: "STARTAN2" };
export const SPARK = "ZxZeroTicSpark";
export const SWITCH_TID = 30198;
export const ACTIVATE_SCRIPT = 1;

// [Doruk-Aksoy] Each decoration by its first Spawn frame: the handoff's stalled pair (`SMRT A 0`, the loop's frame), and the controls a one-tic or another-sprite first frame made work.
export const KINDS = [
  { name: "Stuck", first: "SMRT A 0", switchable: false, ednum: 30101 },
  { name: "Opener", first: "SMRT A 1", switchable: false, ednum: 30102 },
  { name: "Sprite", first: "TNT1 A 0", switchable: false, ednum: 30103 },
  { name: "Switch", first: "SMRT A 0", switchable: true, ednum: 30104 },
  { name: "SwitchOpener", first: "SMRT A 1", switchable: true, ednum: 30105 },
];

// [Doruk-Aksoy] One decoration whose loop spawns its own spark every 2 tics, a switchable's Active going back through Spawn as DnD's torches do.
export function decoration(kind) {
  const active = kind.switchable ? `
  Active:
    SMRT A 0
    Goto Spawn
  Inactive:
    SMRT A -1
    Stop` : "";
  return `actor ZxZeroTic${kind.name} ${kind.switchable ? ": SwitchableDecoration " : ""}${kind.ednum}
{
  Radius 8
  Height 32
  +NOGRAVITY
  States
  {
  Spawn:
    ${kind.first}
    SMRT A 0 A_SpawnItemEx("${SPARK}${kind.name}", 0, 0, 40, 0, 0, 1)
    SMRT A 2 bright
    Goto Spawn+1${active}
  }
}
`;
}

export function decorate() {
  const spark = `actor ${SPARK}
{
  RenderStyle Add
  +NOBLOCKMAP
  +NOGRAVITY
  +NOINTERACTION
  +CLIENTSIDEONLY
  States
  {
  Spawn:
    PUFF ABCD 4 bright
    Stop
  }
}
`;
  return [spark, ...KINDS.map((k) => `actor ${SPARK}${k.name} : ${SPARK} {}\n`), ...KINDS.map(decoration)].join("\n");
}

export const SCRIPTS = [
  { number: ACTIVATE_SCRIPT, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Activate, [SWITCH_TID]), PCD.TERMINATE] },
];

// [Doruk-Aksoy] The decorations in a row 320 units ahead of the starts, near every player's view.
export function buildMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, ROOM, () => ({ side: WALL }));
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[448, 128], [576, 128], [384, 128]]);
  KINDS.forEach((k, i) => m.thing({ x: 320 + i * 96, y: 448, angle: 270, type: k.ednum, ...(k.switchable ? { id: SWITCH_TID } : {}) }));
  return m;
}

export function buildZeroTicPk3() {
  const behavior = acsScripts(SCRIPTS, [], { enhanced: true });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildMap(), { behavior })) },
    { name: "decorate.txt", data: decorate() },
  ]);
}

// [Doruk-Aksoy] A decoration sparking every 2 tics, each spark living 16, keeps 8 alive; fewer than 3 is one that stopped or never started.
export const MIN_SPARKS = 3;

// [Doruk-Aksoy] A world.thinkers reply's live sparks by decoration name.
export function sparksOf(reply) {
  const out = Object.fromEntries(KINDS.map((k) => [k.name, 0]));
  for (const t of reply?.thinkers || []) {
    const name = t.class.startsWith(SPARK) ? t.class.slice(SPARK.length) : null;
    if (name !== null && name in out) out[name] = t.count;
  }
  return out;
}

// [Doruk-Aksoy] Each decoration a machine holds too few sparks of.
export function sparkFaults(counts) {
  return KINDS.filter((k) => (counts[k.name] || 0) < MIN_SPARKS).map((k) => `${counts[k.name] || 0} ${SPARK}${k.name} (${k.first})`);
}

// [Doruk-Aksoy] Every decoration the server holds once, so a client's sparks have something to come from.
async function serverFaults(sc) {
  const faults = [];
  for (const k of KINDS) {
    const reply = await sc.rpc("world.thinkers", { class: `ZxZeroTic${k.name}` });
    const n = (reply?.thinkers || []).reduce((sum, t) => sum + t.count, 0);
    if (n !== 1) faults.push(`the server holds ${n} ZxZeroTic${k.name}`);
  }
  return faults;
}

export async function judgeNetplay(set, label) {
  const lines = [];
  let failed = 0;
  const report = (name, faults, pass) => {
    lines.push(faults.length ? `FAIL ${label} ${name}: ${faults.join("; ")}` : `PASS ${label} ${name}: ${pass}`);
    if (faults.length) failed++;
  };
  const sweep = async (phase, members) => {
    for (const m of members) {
      const counts = sparksOf(await m.c.rpc("world.thinkers", { class: SPARK }));
      report(`${who(m)} ${phase}`, sparkFaults(counts), `sparks ${KINDS.map((k) => counts[k.name]).join("/")}`);
    }
  };
  report("server", await serverFaults(set.server.c), "holds every decoration");
  await cap.waitTics(set.server.c, 70);
  await sweep("before activation", set.clients);
  await cap.exec(set.server.c, `puke ${ACTIVATE_SCRIPT}`);
  await cap.waitTics(set.server.c, 70);
  await sweep("after activation", set.clients);
  // [Doruk-Aksoy] A late joiner makes every mirror at once, on the loop the server has run since the map began.
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(late.c, 70);
  await sweep("after joining", [late]);
  return { lines, failed };
}

export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: { fua_snap: 0 } },
  ...onSnapshots([{ name: "snap2", players: 1, observers: 1 }, { name: "snap3", players: 1, observers: 1, serverCvars: { fua_snap_nolegacy: 3 } },
    { name: "snap3ping100", players: 1, observers: 1, lag: "100,100", serverCvars: { fua_snap_nolegacy: 3 } }]),
];

runScenarioIfMain(import.meta.url, () => ({ name: "netzerotic", wad: buildZeroTicPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
