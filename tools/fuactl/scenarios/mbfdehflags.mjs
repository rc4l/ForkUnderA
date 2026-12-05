// [Doruk-Aksoy] uzdoom@9082ef7d's MBF21 flag handling: exit 0 when a missile given BOUNCES by A_AddFlags rebounds as high as MBF's factor for its
// current flags says (45% plain, 85% with FLOAT and DROPOFF), Boom's two colour bits set the standard translation they name and A_JumpIfFlagsSet
// reads them back, and MISSILE added after BOUNCES turns a grenade bounce into Doom's classic one, offline and on a server and its clients.
//
// usage:  node scenarios/mbfdehflags.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";

// [Doruk-Aksoy] The vanilla flag word's bits A_AddFlags takes, and what the engine stores for them.
export const BOUNCES = 0x20000000, MISSILE = 0x10000, NOGRAVITY = 0x200, COLOUR1 = 0x04000000, COLOUR2 = 0x08000000;
const BOUNCE_DEH = 1 << 18;
export const CLASSIC = (1 << 12) | 2 | 4 | BOUNCE_DEH, GRENADE = (1 << 12) | 1 | 2 | 4 | 8 | 32 | BOUNCE_DEH;
// [Doruk-Aksoy] TRANSLATION(TRANSLATION_Standard, 2): both colour bits.
export const BOTH_COLOURS = (3 << 16) | 2;
export const DROP = 384;
// [Doruk-Aksoy] Each falling missile's rebound over its drop, MBF's factor squared; the old build's own 0.7 gives 0.49 for both.
export const BALLS = { ZxBounceLow: { ratio: 0.45 * 0.45, x: 384, tid: 1 }, ZxBounceFloat: { ratio: 0.85 * 0.85, x: 640, tid: 2 } };
export const TOLERANCE = 0.08;
export const STRINGS = ["Drop"];
export const SWITCH_TID = 3;
const SETACTORSTATE = 334;

const actor = (name, num, flags, states) => [`actor ${name} ${num}`, "{", "\tRadius 8", "\tHeight 16", ...flags.map((f) => `\t${f}`), "\tStates", "\t{", ...states, "\t}", "}"].join("\n");
// [Doruk-Aksoy] A missile held up until script 1 drops it, BOUNCES added by MBF21's pointer as it lets go.
const ball = (name, num, flags) => actor(name, num, ["+MISSILE", "+NOGRAVITY", ...flags], ["\tSpawn:", "\t\tBAL1 A -1", "\t\tStop",
  "\tDrop:", `\t\tBAL1 A 1 A_AddFlags(${BOUNCES})`, `\t\tBAL1 A -1 A_RemoveFlags(${NOGRAVITY})`, "\t\tStop", "\tDeath:", "\t\tBAL1 A -1", "\t\tStop"]);
export const DECORATE = [
  ball("ZxBounceLow", 20350, []),
  ball("ZxBounceFloat", 20351, ["+FLOAT", "+DROPOFF"]),
  actor("ZxColour", 20352, ["+NOGRAVITY"], ["\tSpawn:", "\t\tTNT1 A 1", `\t\tTNT1 A 1 A_AddFlags(${COLOUR1 | COLOUR2})`, `\t\tTNT1 A 1 A_JumpIfFlagsSet("Seen", ${COLOUR1 | COLOUR2})`,
    "\t\tTNT1 A -1", "\t\tStop", "\tSeen:", '\t\tTNT1 A -1 A_SpawnItemEx("ZxColourSeen")', "\t\tStop"]),
  // [Doruk-Aksoy] Switched by script 1 once clients are in, since a joiner is sent a missile's spawn and not its changed flags.
  actor("ZxSwitch", 20353, ["+NOGRAVITY"], ["\tSpawn:", "\t\tTNT1 A -1", "\t\tStop", "\tDrop:", `\t\tTNT1 A 1 A_AddFlags(${BOUNCES})`, `\t\tTNT1 A 1 A_JumpIfFlagsSet("Grenade", ${BOUNCES})`,
    "\t\tTNT1 A -1", "\t\tStop", "\tGrenade:", '\t\tTNT1 A 1 A_SpawnItemEx("ZxBounceSeen")', `\t\tTNT1 A -1 A_AddFlags(${MISSILE})`, "\t\tStop"]),
  actor("ZxColourSeen", 20354, ["+NOGRAVITY"], ["\tSpawn:", "\t\tTNT1 A -1", "\t\tStop"]),
  actor("ZxBounceSeen", 20355, ["+NOGRAVITY"], ["\tSpawn:", "\t\tTNT1 A -1", "\t\tStop"]),
].join("\n") + "\n";

export function buildDehFlagsMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 512, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [name, b] of Object.entries(BALLS)) m.thing({ x: b.x, y: 640, angle: 270, type: name === "ZxBounceLow" ? 20350 : 20351, height: DROP, id: b.tid });
  m.thing({ x: 512, y: 800, angle: 270, type: 20352, height: 32 });
  m.thing({ x: 512, y: 900, angle: 270, type: 20353, height: 32, id: SWITCH_TID });
  m.thing({ x: 512, y: 128, angle: 90, type: 1 });
  addPlayerStarts(m, [[384, 128], [640, 128]]);
  return m;
}

// [Doruk-Aksoy] Script 1, NET: both balls and the switching actor to their Drop state.
export const DROP_SCRIPT = [...[...Object.values(BALLS).map((b) => b.tid), SWITCH_TID].flatMap((tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 0, SETACTORSTATE, PCD.DROP]),
  PCD.TERMINATE];

export const buildMbfDehFlagsPk3 = () => pk3([
  { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDehFlagsMap(), { behavior: acsScripts([{ code: DROP_SCRIPT, type: SCRIPT.CLOSED, number: 1, flags: SCRIPTF.NET }], STRINGS) })) },
  { name: "decorate.txt", data: DECORATE },
]);

// [Doruk-Aksoy] Folds one sample of rows into each ball's track: its lowest point while it falls, landed once a sample rises past that after
// half its drop, so a sample missing the floor's one tic still finds the first bounce, then its highest point after.
export function trackApex(tracks, rows) {
  for (const name of Object.keys(BALLS)) {
    const mine = rows.filter((r) => r.c === name);
    const r = mine.find((x) => x.mirror) || mine[0];
    if (!r) continue;
    const t = (tracks[name] ||= { min: Infinity, landed: false, apex: 0 });
    if (t.landed) t.apex = Math.max(t.apex, r.z);
    else if (r.z < t.min) t.min = r.z;
    else if (t.min < DROP / 2 && r.z > t.min + 4) { t.landed = true; t.apex = r.z; }
  }
  return tracks;
}

// [Doruk-Aksoy] Each ball whose rebound is off MBF's by more than the tolerance, or that never bounced.
export function judgeApex(tracks) {
  return Object.entries(BALLS).flatMap(([name, b]) => {
    const t = tracks[name];
    if (!t || !t.landed || t.apex <= 0) return [`${name} never rebounded`];
    const ratio = t.apex / DROP;
    return Math.abs(ratio - b.ratio) > TOLERANCE ? [`${name} rebounded to ${ratio.toFixed(2)} of its drop, MBF's ${b.ratio.toFixed(2)}`] : [];
  });
}

// [Doruk-Aksoy] The colour, the bounce type MISSILE switched, and both A_JumpIfFlagsSet markers, in one instance's rows.
// [Kaori-Chani] With `mirrors`, a level-3 client's, which holds no legacy actor, they are read off its mirrors instead.
export function judgeFlags(rows, { markers = true, mirrors = false } = {}) {
  const faults = [];
  const legacy = (c) => rows.find((r) => r.c === c && !r.mirror === !mirrors);
  const colour = legacy("ZxColour"), sw = legacy("ZxSwitch");
  if (!colour || colour.tr !== BOTH_COLOURS) faults.push(`ZxColour's translation ${colour ? colour.tr : "missing"}, not ${BOTH_COLOURS}`);
  if (!sw || sw.bounce !== CLASSIC) faults.push(`ZxSwitch's bounce flags ${sw ? sw.bounce : "missing"}, not Doom's classic ${CLASSIC}`);
  if (markers) for (const m of ["ZxColourSeen", "ZxBounceSeen"]) if (!legacy(m)) faults.push(`no ${m}: A_JumpIfFlagsSet missed its bits`);
  return faults;
}

// [Doruk-Aksoy] Samples every instance's rows for four seconds of falls and rebounds, one track per instance.
async function watchBalls(cs, { rows = actorRows, sleep = (ms) => new Promise((ok) => setTimeout(ok, ms)), samples = 160 } = {}) {
  const tracks = cs.map(() => ({}));
  for (let i = 0; i < samples; i++) {
    for (let k = 0; k < cs.length; k++) trackApex(tracks[k], await rows(cs[k], { mirrors: 1 }));
    await sleep(15);
  }
  return tracks;
}

const execOf = (deps) => deps.exec || ((c, text) => cap.exec(c, text, { quietMs: 100 }));

export async function judgeLaunch(c, inst, label, files = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows } = deps;
  await waitTics(c, 10);
  await execOf(deps)(c, "puke 1");
  const [tracks] = await watchBalls([c], deps);
  await waitTics(c, 10);
  const faults = [...judgeApex(tracks), ...judgeFlags(await rows(c))];
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: both missiles rebounded by MBF's factors, the colour bits and the switched bounce read back`, failed: 0 };
}

export async function judgeNetplay(set, label, { config = {} } = {}, deps = {}) {
  const { waitTics = cap.waitTics, rows = actorRows } = deps;
  const level3 = Number(config.serverCvars?.fua_snap_nolegacy ?? 0) >= 3;
  const members = [set.server, ...set.clients];
  await waitTics(set.server.c, 35);
  await execOf(deps)(set.server.c, "puke 1");
  const tracks = await watchBalls(members.map((m) => m.c), deps);
  await waitTics(set.server.c, 10);
  const faults = [];
  for (let k = 0; k < members.length; k++) {
    const m = members[k];
    const mirrors = level3 && k > 0;
    faults.push(...[...judgeApex(tracks[k]), ...judgeFlags(await rows(m.c, mirrors ? { mirrors: 1 } : undefined), { markers: k === 0, mirrors })].map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "the server and every client saw MBF's rebounds, the colour bits and the switched bounce");
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE } }];
// [Kaori-Chani] And at legacy level 3, where each client's flags are its mirrors'.
export const CONFIGS = [{ name: "lan", players: 1, observers: 1 }, { name: "snap", players: 1, observers: 1, serverCvars: SNAP_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "mbfdehflags", wad: buildMbfDehFlagsPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }),
  compareOfflineAndOnline);
