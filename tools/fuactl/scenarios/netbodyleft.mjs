// [MGOOOOOO] The body a player leaves at a respawn keeps, for someone who joined after three others were left, the colours it had, the picture its last state kept ("####"), and its hanging from a ceiling; exit 0 when the screen shows each the same before and after.
// [MGOOOOOO] And the body a player out of lives leaves keeps its skin and colours for one who loses the packet that parts it from the player, and gets that a ping later.
//
// usage:  node scenarios/netbodyleft.mjs [port] [--config level2|legacy|snap3|level2lost|legacylost|snap3lost]
import path from "node:path";
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, callSpecial, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { captureVulkan } from "../src/shot.mjs";
import { decodePNG, boxDiffMax, boxStats, solidPNG } from "../src/pngcore.mjs";
import { tempDir } from "../src/tempdir.mjs";
import { actorRows, drawnRows, result } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS, addClient, readEngineLog } from "../src/netplay.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

// [MGOOOOOO] The joiner's place, looking north, and the spots someone dies at: one out of its view for the first three, then one to its left, one to its right and one under the ceiling before it.
const EYE = { x: 512, y: 256 }, CEILING = 112, FAR = 448;
const SPOTS = [{ x: 128, y: 128, z: 0 }, { x: 448, y: FAR, z: 0 }, { x: 576, y: FAR, z: 0 }, { x: 512, y: FAR, z: 48 }];
const PLACE = 10, KILL = 20, HANG = 21, KEEPER = "ZxKeeper", SKIN = "zxskin", SKIN_SPRITE = "ZXSK";
// [MGOOOOOO] The parts of the view the three bodies fill, and how far a block of 16 pixels may go there, in levels of 255.
const BOXES = { colours: [0.28, 0.56, 0.45, 0.68], picture: [0.55, 0.56, 0.72, 0.68], hanging: [0.4, 0.12, 0.6, 0.34] }, KEEPS = 6;
// [MGOOOOOO] The part of the view a body in the skin fills at the first of those spots, and the tics from a player's last death to their leaving it.
const BLOCK = [0.31, 0.57, 0.355, 0.64], SPECTATES = 36;
const VIEW = "crosshair 0; screenblocks 12; r_drawplayersprites 0";

const num = (v) => [PCD.PUSHNUMBER, v];
const DECORATE = `ACTOR ${KEEPER} : DoomPlayer
{
  Player.DisplayName "Keeper"
  States
  {
  Death:
    PLAY H 10
    PLAY I 10 A_PlayerScream
    PLAY J 10 A_NoBlocking
    PLAY KLMN 8
    "####" "#" -1
    Stop
  }
}
`;

export function buildLeftPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 1024, { heightfloor: 0, heightceiling: CEILING, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 896, y: 896, angle: 90, type: 1 });
  m.thing({ ...EYE, angle: 90, type: 2 });
  const place = ({ x, y, z }) => [...num(PLAYER_TID), ...num(x * 65536), ...num(y * 65536), ...num(z * 65536), ...num(0), PCD.SETACTORPOSITION, PCD.DROP];
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) }, { number: 2, type: SCRIPT.RESPAWN, code: nameByNumber(PLAYER_TID) },
    ...SPOTS.map((spot, k) => ({ number: PLACE + k, type: SCRIPT.CLOSED, code: [...place(spot), PCD.TERMINATE] })),
    // [MGOOOOOO] A body gives up its TID, which the next one takes.
    { number: KILL, type: SCRIPT.CLOSED, code: [...callSpecial(SPECIAL.Thing_Damage, [PLAYER_TID, 100, 0]), PCD.DELAYDIRECT, 1, ...callSpecial(SPECIAL.Thing_ChangeTID, [PLAYER_TID, 0]), PCD.TERMINATE] },
    { number: HANG, type: SCRIPT.CLOSED, code: [...callFunc(ACSF.SetActorFlag, [PLAYER_TID, 0, 1]), PCD.DROP, PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, ["REVERSEGRAVITY"]) })) },
    { name: "S_SKIN", data: `name = ${SKIN}\nsprite = ${SKIN_SPRITE}\n` }, ...[..."ABCDEFGHIJKLMNOPQRSTUVW"].map((f) => ({ name: `sprites/${SKIN_SPRITE}${f}0.png`, data: solidPNG([119, 255, 111]) })),
    { name: "decorate.txt", data: DECORATE }, { name: "mapinfo.txt", data: `gameinfo\n{\n  playerclasses = "DoomPlayer", "${KEEPER}"\n}\nmap MAP01 "Left"\n{\n}\n` }]);
}

async function judgeLost(set, label) {
  const sc = set.server.c, eye = set.clients.find((c) => c.player === 1).c, out = tempDir("netbodyleft-"), faults = [];
  const bodies = (rows) => rows.filter((r) => /DoomPlayer|ZxKeeper/.test(r.c) && r.player < 0 && r.netid > 0);
  // [MGOOOOOO] The skin is a block of the colours a player's own take the place of, so where both are kept it is red all over.
  const look = async (name) => { const f = await captureVulkan(eye, path.join(out, `${label.replace(" ", "-")}-${name}.png`)), { r, g } = f ? boxStats(decodePNG(f), BLOCK) : { r: NaN, g: NaN }; return { red: r - g > 60, says: `red ${r.toFixed(0)}, green ${g.toFixed(0)}` }; };
  await cap.exec(eye, VIEW);
  for (let i = 0; i < 80 && !/FIGHT!/.test(readEngineLog(set.server.inst)); i++) await cap.waitTics(sc, 10);
  await cap.waitTics(sc, 70);
  await cap.exec(sc, `puke ${PLACE + 1}`);
  await cap.waitTics(sc, 20);
  const alive = await look("alive");
  if (!alive.red) faults.push(`tested nothing: the living player is no red block (${alive.says})`);
  await cap.send(sc, `puke ${KILL}`);
  await cap.waitTics(sc, SPECTATES - 12);
  await cap.send(eye, "fua_debug_droppackets 1");
  if (bodies(await actorRows(sc, { all: true })).length) faults.push("tested nothing: the body was left before a packet could be lost");
  await cap.waitTics(sc, 105);
  const left = await look("left"), toLose = cap.echoedCvar(await cap.exec(eye, "fua_debug_droppackets"), "fua_debug_droppackets");
  if (Number(toLose) !== 0) faults.push(`tested nothing: ${toLose} packet still to lose`);
  const seen = drawnRows(bodies(await actorRows(eye, { all: true, mirrors: true }))).map((r) => r.sprite).join(" and ") || "none";
  if (!left.red) faults.push(`the body is not the red block it was (${left.says}, before ${alive.says}), drawn as ${seen}, not ${SKIN_SPRITE}N`);
  return result(label, faults, `the body kept its skin and colours (${left.says}, before ${alive.says}, drawn as ${seen})`);
}

export async function judgeNetplay(set, label, { config }) {
  if (config.lost) return judgeLost(set, label);
  const sc = set.server.c, player = set.clients.find((c) => c.role === "player"), out = tempDir("netbodyleft-");
  const dies = async (k) => { await cap.exec(sc, `puke ${PLACE + k}`); await cap.waitTics(sc, 20); await cap.exec(sc, `puke ${KILL}`); await cap.waitTics(sc, 100); };
  const respawns = async () => { await cap.exec(player.c, "+use"); await cap.waitTics(sc, 15); await cap.exec(player.c, "-use"); await cap.waitTics(sc, 45); };
  await cap.exec(player.c, "color ff0000");
  await cap.waitTics(sc, 70);
  for (let k = 0; k < 3; k++) { await dies(0); await respawns(); }
  const late = await addClient(set, { role: "latejoin" });
  await cap.exec(late.c, VIEW);
  await cap.waitTics(sc, 40);
  const lines = [];
  for (const [k, name, before] of [[1, "colours", null], [2, "picture", null], [3, "hanging", HANG]]) {
    if (before) { await cap.exec(sc, `puke ${before}`); await cap.waitTics(sc, 20); }
    await dies(k);
    const shot = async (when) => { const f = await captureVulkan(late.c, path.join(out, `${label.replace(" ", "-")}-${name}-${when}.png`)); return f ? decodePNG(f) : null; };
    const dead = await shot("dead");
    // [MGOOOOOO] The class of the next life, whose death ends in a state that keeps the picture before it.
    if (name === "colours") await cap.exec(player.c, "playerclass Keeper");
    await respawns();
    const left = await shot("left");
    const row = (rows) => rows.filter((r) => /DoomPlayer|ZxKeeper/.test(r.c) && r.player < 0).sort((a, b) => a.netid - b.netid).at(-1);
    const seen = row((await actorRows(late.c, { all: true, mirrors: true })).filter((r) => r.mirror || label.endsWith("legacy"))), truth = row(await actorRows(sc, { all: true }));
    const apart = dead && left ? boxDiffMax(dead, left, BOXES[name]) : NaN;
    lines.push(`${apart <= KEEPS ? "PASS" : "FAIL"} ${label} ${name}: ${apart.toFixed(1)} levels apart as their player respawns, at most ${KEEPS} (${truth?.c} ${truth?.sprite} on the server, ${seen?.sprite} on the joiner, translation ${truth?.tr} and ${seen?.tr})`);
  }
  return { lines, failed: lines.filter((l) => l.startsWith("FAIL")).length };
}

const seats = { players: 1, observers: 0 }, lost = { players: 2, observers: 0, lag: "0,200", clientCvars: { skin: SKIN, color: "ff0000" }, lost: true }, LAST_LIFE = { survival: 1, sv_maxlives: 1, sv_survivalcountdowntime: 10 };
export const CONFIGS = [
  { name: "level2", ...seats, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...seats, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...seats, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
  { name: "level2lost", ...lost, serverCvars: { ...LEVEL2_SNAP_CVARS, ...LAST_LIFE } },
  { name: "legacylost", ...lost, serverCvars: { ...LEGACY_SERVER_CVARS, ...LAST_LIFE } },
  { name: "snap3lost", ...lost, serverCvars: { ...SNAP_SERVER_CVARS, ...LAST_LIFE, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netbodyleft", wad: buildLeftPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
