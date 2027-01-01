// [MGOOOOOO] A loop a player's own client began, by a CLIENTSIDE script, ends when the server alone stops its channel, also where the player's weapon ran A_StopSound on it a moment before; exit 0 when it played till then and has ended after. A stop that is only the weapon's own come back is netownshot's.
//
// usage:  node scenarios/netownloop.mjs [port] [--config level2|legacy|snap3]
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { ACSF, acsScripts, callFunc, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { result, addPlayerStarts } from "../src/netacs.mjs";
import { LEVEL2_SNAP_CVARS, SNAP_SERVER_CVARS, LEGACY_SERVER_CVARS } from "../src/netplay.mjs";
import { silentWav } from "./netmusic.mjs";
import { channelsIn } from "./netsoundonce.mjs";
import { nameByNumber, PLAYER_TID } from "./netpawnfollow.mjs";

const HUM = "zx/hum", BEGIN = 10, END = 11, CHANNEL = 5, PING = 100, STOP_SOUND = 62;
// [MGOOOOOO] The tics from the weapon's stop to the loop, by when that stop has come back from the server, and those in which a client takes the server's stop for its own.
const ECHOED = 20, OWN_STOP_TICS = 70;
const DECORATE = [
  'ACTOR ZxPlayer : DoomPlayer { Player.StartItem "ZxCoil" }',
  `ACTOR ZxCoil : Weapon { States { Ready: SHTG A 1 A_WeaponReady | Loop | Deselect: SHTG A 1 A_Lower | Loop | Select: SHTG A 1 A_Raise | Loop | Fire: SHTG A 2 | SHTG A 10 A_StopSound(${CHANNEL}) | Goto Ready } }`,
].join("\n").replaceAll(" | ", "\n");

export function buildLoopPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 128, angle: 0, type: 1 });
  addPlayerStarts(m, [[128, 320]]);
  const scripts = [{ number: 1, type: SCRIPT.ENTER, code: nameByNumber(PLAYER_TID) },
    { number: BEGIN, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE | SCRIPTF.NET, code: [...callFunc(ACSF.PlaySound, [0, 0, CHANNEL, 65536, 1, 65536]), PCD.DROP, PCD.TERMINATE] },
    { number: END, type: SCRIPT.CLOSED, code: [...callFunc(STOP_SOUND, [PLAYER_TID, CHANNEL]), PCD.DROP, PCD.TERMINATE] }];
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, [HUM]) })) }, { name: "decorate.txt", data: DECORATE }, { name: "sndinfo.txt", data: `${HUM} zxhum\n$limit ${HUM} 0\n` },
    { name: "mapinfo.txt", data: 'gameinfo\n{\n  playerclasses = "ZxPlayer"\n}\nmap MAP01 "Loop"\n{\n}\n' }, { name: "sounds/zxhum.wav", data: silentWav(2) }]);
}

export async function judgeNetplay(set, label) {
  const sc = set.server.c, me = set.clients[0].c, faults = [];
  const plays = async () => channelsIn(await cap.exec(me, "listsoundchannels", { quietMs: 40 })).filter((c) => c.name === HUM).length;
  await cap.waitTics(sc, 70);
  const fired = cap.ticOf(await me.rpc("sim.tic"));
  await cap.send(me, `+attack;wait 3;-attack;wait ${ECHOED};puke ${BEGIN}`);
  await cap.waitTics(me, ECHOED + 10);
  const before = await plays();
  await cap.send(sc, `puke ${END}`);
  const tics = cap.ticOf(await me.rpc("sim.tic")) - fired;
  await cap.waitTics(sc, 30);
  const after = await plays();
  if (tics > OWN_STOP_TICS) faults.push(`tested nothing: the server's stop came ${tics} tics after the shot, not within ${OWN_STOP_TICS}`);
  if (before !== 1) faults.push(`tested nothing: the player's client played ${before} loops before the stop, not 1`);
  if (after !== 0) faults.push(`the player's client still plays ${after} loop after the server's stop, ${tics} tics past the weapon's own, and should play none`);
  return result(label, faults, `the loop a client began itself ended with the server's stop, ${tics} tics past the weapon's own`);
}

const link = { players: 1, observers: 0, lag: `${PING}` };
export const CONFIGS = [
  { name: "level2", ...link, serverCvars: { ...LEVEL2_SNAP_CVARS } },
  { name: "legacy", ...link, serverCvars: { ...LEGACY_SERVER_CVARS } },
  { name: "snap3", ...link, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } },
];

runScenarioIfMain(import.meta.url, () => ({ name: "netownloop", wad: buildLoopPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
