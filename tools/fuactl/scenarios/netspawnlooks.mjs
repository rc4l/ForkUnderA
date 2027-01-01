// [MGOOOOOO] What a thing takes over from the one that spawned it, on a client: an afterimage's picture, alpha, style, scale, roll and colour by A_SpawnItemEx's SXF_TRANSFER flags, for one there and one that joins
// later, and a hat with +MASTERNOSEE, which its wearer's own view leaves out and another player's shows: exit 0 when a client has them all as the server, and the hat is hidden as offline.
//
// usage:  node scenarios/netspawnlooks.mjs [port] [--config level2|legacy|snap3]
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, AcsScript, PCD, SCRIPT } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { who, actorRows } from "../src/netacs.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxStats, solidPNG } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, addClient, addOffline } from "../src/netplay.mjs";

const MAKER_ED = 14330, MAKER = 7, GIVEINVENTORY = 143;
// [MGOOOOOO] The wearer looks north with the hat 64 units before their eyes, and the other west at it from its side.
const WEARER = [256, 300], HAT = 64, OTHER = [600, WEARER[1] + HAT];
// [MGOOOOOO] Each afterimage's flag, and the row's field that shows it took that over.
export const ECHOES = [
  ["ZxEchoPicture", "TRANSFERSPRITEFRAME", "sprite"], ["ZxEchoAlpha", "TRANSFERALPHA", "alpha"], ["ZxEchoStyle", "TRANSFERRENDERSTYLE", "style"],
  ["ZxEchoScale", "TRANSFERSCALE", "sx"], ["ZxEchoRoll", "TRANSFERROLL", "roll"], ["ZxEchoColour", "TRANSFERTRANSLATION", "tr"],
];
const echo = ([name, , field]) => `ACTOR ${name}\n{\n  +NOINTERACTION\n  States\n  {\n  Spawn:\n${field === "sprite" ? '    "####" "#" 10\n    "####" "#" -1' : "    BAL2 A 10\n    BAL2 A -1"}\n    Stop\n  }\n}\n`;
export const DECORATE = `${ECHOES.map(echo).join("")}ACTOR ZxMaker ${MAKER_ED}
{
  +NOGRAVITY
  RenderStyle Add
  Alpha 0.5
  Scale 1.5
  Translation "112:127=176:191"
  States
  {
  Spawn:
    SKUL A -1
    Stop
  Go:
    SKUL B 0 A_SetRoll(45)
${ECHOES.map(([name, flag], i) => `    SKUL B 0 A_SpawnItemEx("${name}", 0, ${64 * (i + 1)}, 0, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_${flag})`).join("\n")}
    SKUL B -1
    Stop
  }
}
ACTOR ZxHat
{
  +NOINTERACTION
  +MASTERNOSEE
  States
  {
  Spawn:
    ZXSQ A -1
    Stop
  }
}
ACTOR ZxHatGiver : CustomInventory
{
  +INVENTORY.AUTOACTIVATE
  States
  {
  Use:
    TNT1 A 0 A_SpawnItemEx("ZxHat", ${HAT}, 0, 24, 0, 0, 0, 0, SXF_NOCHECKPOSITION | SXF_SETMASTER)
    Stop
  }
}
`;

export function buildLooksPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: 192, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 255 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: WEARER[0], y: WEARER[1], angle: 90, type: 1 });
  m.thing({ x: OTHER[0], y: OTHER[1], angle: 180, type: 2 });
  for (const type of [3, 4]) m.thing({ x: 900, y: 100 + 64 * type, angle: 180, type });
  m.thing({ x: 512, y: 800, height: 32, angle: 180, type: MAKER_ED, id: MAKER });
  const go = [PCD.PUSHNUMBER, MAKER, PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, 1, PCD.SETACTORSTATE, PCD.DROP, PCD.TERMINATE];
  // [MGOOOOOO] The first player alone is given the hat, a moment after they enter.
  const hat = (at) => new AcsScript().emit(PCD.PLAYERNUMBER).jump(PCD.IFGOTO, "end").emit(PCD.PUSHNUMBER, 35, PCD.DELAY, PCD.PUSHNUMBER, 1, PCD.PUSHNUMBER, 1, GIVEINVENTORY).label("end").emit(PCD.TERMINATE).words(at);
  const behavior = acsScripts([{ number: 1, type: SCRIPT.CLOSED, code: go }, { number: 2, type: SCRIPT.ENTER, code: hat }], ["Go", "ZxHatGiver"]);
  return pk3([{ name: "DECORATE", data: DECORATE }, { name: "sprites/ZXSQA0.png", data: solidPNG([220, 30, 30], 64, { grab: [32, 64] }) }, { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }]);
}

// [MGOOOOOO] How a client's afterimages differ from the server's, each by its own field: one line for each, right where a client has one body of it with the server's value.
export function judgeEchoes(ours, theirs) {
  return ECHOES.map(([name, flag, field]) => {
    const want = theirs.find((r) => r.c === name), got = ours.filter((r) => r.c === name).sort((a, b) => (b.mirror || 0) - (a.mirror || 0))[0];
    const value = (r) => (r ? (r[field] ?? 0) : "none");
    const close = !!want && !!got && (typeof value(want) === "number" ? Math.abs(value(got) - value(want)) < 0.02 : value(got) === value(want));
    return { ok: close, text: `SXF_${flag}: ${field} ${value(got)}, the server's ${value(want)}` };
  });
}

const BARE = "screenblocks 12; crosshair 0; r_drawplayersprites 0; con_notifytime 0";
// [MGOOOOOO] Whether the hat fills the middle of a picture.
export const hatInView = (img) => { const { r, g } = boxStats(img, [0.485, 0.46, 0.515, 0.495]); return r - g > 60; };

export async function judgeNetplay(set, label) {
  const sc = set.server.c, lines = [], out = tempDir("netspawnlooks-");
  const wearer = set.clients.find((m) => m.player === 0), other = set.clients.find((m) => m.player === 1);
  const alone = await addOffline(set, { args: ["+map", "MAP01"] });
  await cap.waitInLevel(alone.c);
  await Promise.all([wearer, other, alone].map((m) => cap.exec(m.c, BARE, { quietMs: 60 })));
  await Promise.all([sc, alone.c].map((c) => cap.waitTics(c, 105)));
  const shots = await Promise.all([[wearer, "wearer"], [other, "other"], [alone, "alone"]].map(async ([m, name]) => captureVulkan(m.c, path.join(out, `${name}.png`))));
  const [own, others, offline] = shots.map((f) => (f ? hatInView(decodePNG(f)) : null));
  if (process.env.ZX_CHANGES_LOG) console.log(out);
  const said = (saw) => (saw === null ? "no picture" : saw ? "the hat in their view" : "no hat in their view");
  lines.push(`${offline === false ? "PASS" : "FAIL"} ${label} +MASTERNOSEE offline: the wearer has ${said(offline)}`);
  lines.push(`${own === false ? "PASS" : "FAIL"} ${label} +MASTERNOSEE online: ${who(wearer)}, who wears it, has ${said(own)}`);
  lines.push(`${others === true ? "PASS" : "FAIL"} ${label} +MASTERNOSEE online: ${who(other)}, beside them, has ${said(others)}`);
  await cap.exec(sc, "puke 1", { quietMs: 20 });
  await cap.waitTics(sc, 40);
  const late = await addClient(set, { role: "late joiner" });
  await cap.waitInLevel(late.c);
  await cap.waitTics(sc, 70);
  const served = await actorRows(sc, { all: true });
  for (const m of [other, late]) {
    const rows = await actorRows(m.c, { all: true, mirrors: true });
    for (const { ok, text } of judgeEchoes(rows, served)) lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${who(m)} ${text}`);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

export const CONFIGS = [
  { name: "level2", players: 2, observers: 0, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", players: 2, observers: 0, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", players: 2, observers: 0, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netspawnlooks", wad: buildLooksPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
