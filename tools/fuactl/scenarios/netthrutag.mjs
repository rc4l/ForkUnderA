// [Kaori-Chani] ThruBits and name tags a script changes on standing posts: exit 0 when every
// machine, a late joiner's included, holds each post's groups and shows its name as the server's
// does, before the script and after it.
//
// usage:  node scenarios/netthrutag.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, who, result } from "../src/netacs.mjs";
import { addClient, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";

// [Kaori-Chani] ACS properties by number: APROP_NameTag and APROP_FUA_ThruBits.
export const APROP_NameTag = 21, APROP_FUA_ThruBits = 56;
export const STRINGS = ["Renamed", ""];
export const POST_Y = 512, SETTLE_TICS = 35, CHANGE_TICS = 20;

// [Kaori-Chani] Each post: its class and DECORATE lines, its tid, the property the script sets, and
// the groups and shown name each machine holds before the script and after it.
export const POSTS = [
  { name: "group", cls: "ZxGroupPost", ed: 20491, tid: 41, x: 256,
    lines: ["ThruBits 1", "+ALLOWTHRUBITS"], set: [APROP_FUA_ThruBits, 6],
    before: { thru: 1, shown: "ZxGroupPost" }, after: { thru: 6, shown: "ZxGroupPost" } },
  { name: "named", cls: "ZxNamedPost", ed: 20492, tid: 42, x: 512,
    lines: ['Tag "Plain"'], set: [APROP_NameTag, STRINGS.indexOf("Renamed")],
    before: { thru: 0, shown: "Plain" }, after: { thru: 0, shown: "Renamed" } },
  // [Kaori-Chani] A tag of no text leaves the class name shown; legacy's joiner never hears of it.
  { name: "unnamed", cls: "ZxUnnamedPost", ed: 20493, tid: 43, x: 768,
    lines: ['Tag "Classy"'], set: [APROP_NameTag, STRINGS.indexOf("")],
    before: { thru: 0, shown: "Classy" }, after: { thru: 0, shown: "ZxUnnamedPost" },
    legacyJoinerGap: true },
];

const post = (p) => [`actor ${p.cls} ${p.ed}`, "{", "  Radius 16", "  Height 48", "  +SOLID",
  ...p.lines.map((l) => `  ${l}`), "  States", "  {", "  Spawn:", "    BAR1 A -1", "    Stop",
  "  }", "}", ""].join("\n");
export const DECORATE = POSTS.map(post).join("");

const push = (...vals) => vals.flatMap((v) => [PCD.PUSHNUMBER, v]);
// [Kaori-Chani] Puked on the server once every client is in: each post's property, at once.
export const SCRIPTS = [
  { number: 1, type: SCRIPT.CLOSED,
    code: [...POSTS.flatMap((p) => [...push(p.tid, ...p.set), PCD.SETACTORPROPERTY]),
      PCD.TERMINATE] },
];

export function buildThruTagMap() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 768, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8",
    textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 512, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[256, 64], [384, 64], [640, 64]]);
  for (const p of POSTS) m.thing({ x: p.x, y: POST_Y, angle: 270, type: p.ed, id: p.tid });
  return m;
}

export function buildThruTagPk3() {
  const behavior = acsScripts(SCRIPTS, STRINGS);
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildThruTagMap(), { behavior })) },
    { name: "decorate.txt", data: DECORATE },
  ]);
}

// [Kaori-Chani] A row's groups and the name it shows: its tag, else its class's name.
export const shownOf = (r) => ({ thru: r.thru ?? 0, shown: r.tag ?? r.c });

// [Kaori-Chani] Each post a machine's rows hold otherwise than `phase` says, or don't hold at all;
// `skip` leaves a post unjudged.
export function judgePosts(rows, phase, skip = () => false) {
  return POSTS.flatMap((p) => {
    if (skip(p)) return [];
    const held = (rows || []).filter((r) => r.c === p.cls);
    if (held.length === 0) return [`no ${p.cls} ${phase} the script`];
    const want = p[phase];
    return held.map(shownOf).filter((s) => (s.thru !== want.thru) || (s.shown !== want.shown))
      .map((s) => `${p.name} held groups ${s.thru} showing "${s.shown}" ${phase} the script, `
        + `not ${want.thru} showing "${want.shown}"`);
  });
}

export const legacyOnly = (config) => Number(config?.serverCvars?.fua_snap ?? 0) === 0;
const rowsOf = (c) => actorRows(c, { all: 1 });

// [Kaori-Chani] Every machine before the server's script and after it, then a late joiner, which
// gets the posts as they stand.
export async function judgeNetplay(set, label, { config } = {}) {
  const sc = set.server.c;
  const members = [set.server, ...set.clients];
  await cap.waitTics(sc, SETTLE_TICS);
  const faults = [];
  for (const m of members)
    faults.push(...judgePosts(await rowsOf(m.c), "before").map((f) => `${who(m)}: ${f}`));
  await cap.exec(sc, "puke 1", { quietMs: 100 });
  await cap.waitTics(sc, CHANGE_TICS);
  for (const m of members)
    faults.push(...judgePosts(await rowsOf(m.c), "after").map((f) => `${who(m)}: ${f}`));
  const late = await addClient(set, { role: "latejoin" });
  await cap.waitTics(sc, SETTLE_TICS);
  const gap = legacyOnly(config) ? (p) => p.legacyJoinerGap === true : () => false;
  faults.push(...judgePosts(await rowsOf(late.c), "after", gap).map((f) => `${who(late)}: ${f}`));
  return result(label, faults, `every machine, a late joiner's included, holds the ${POSTS.length} `
    + "posts' groups and names before the script and after it");
}

// [Kaori-Chani] Legacy as the control, its late joiner unjudged on the cleared tag, then level 3.
export const CONFIGS = [
  { name: "legacy", players: 1, observers: 1, serverCvars: LEGACY_SERVER_CVARS },
  { name: "snap3", players: 1, observers: 1,
    serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netthrutag", wad: buildThruTagPk3(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
