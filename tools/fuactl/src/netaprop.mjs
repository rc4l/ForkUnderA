// [Doruk-Aksoy] ACS actor properties a server script sets on the player's pawn, checked on the server, its player's client and a late joiner: each property's value
// [Doruk-Aksoy] is kept in a cvar on each machine, a server cvar for the server's and a user cvar for each client's, which the judge reads back.
import { UdmfMap, wad, mapLumps, pk3 } from "./udmf.mjs";
import { acsScripts, callFunc, callSpecial, ACSF, PCD, SCRIPT, SCRIPTF } from "./acs.mjs";
import { SPECIAL } from "./doomnums.mjs";
import { addClient } from "./netplay.mjs";
import * as cap from "./capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
const SET_ACTIVATOR_TO_PLAYER = 131;
export const SET_SCRIPT = 1, SHOW_SCRIPT = 2, RESHOW_SCRIPT = 3;

// [Doruk-Aksoy] A property is { key, aprop, want, what, shown }: the cvars are zx_<key> on clients and zx_<key>_server on the server, `what` names it in a fault and `shown` prints a value.
export const cvarNames = (props) => [...props.map((p) => `zx_${p.key}`), ...props.map((p) => `zx_${p.key}_server`)];

const toPlayer = [PCD.PUSHSCRIPTVAR, 0, PCD.CALLFUNC, 1, SET_ACTIVATOR_TO_PLAYER, PCD.DROP];
const getProp = (aprop) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, aprop, PCD.GETACTORPROPERTY];
const setProp = (aprop, value) => [PCD.PUSHNUMBER, 0, PCD.PUSHNUMBER, aprop, PCD.PUSHNUMBER, value, PCD.SETACTORPROPERTY];
const showClients = callSpecial(SPECIAL.ACS_ExecuteAlways, [SHOW_SCRIPT, 0]);

// [Doruk-Aksoy] Closed, on the server, with the player's number: sets each property on its pawn, keeps what the server then holds, and has every client show its own.
export function setScript(props) {
  const server = props.length;
  return [...toPlayer, ...props.flatMap((p) => setProp(p.aprop, p.want)),
    ...props.flatMap((p, i) => [PCD.PUSHNUMBER, server + i, ...getProp(p.aprop), PCD.CALLFUNC, 2, ACSF.SetCVar, PCD.DROP]), ...showClients, PCD.TERMINATE];
}

// [Doruk-Aksoy] Closed and clientside, its activator the pawn: the client's own user cvars take the values it holds.
export function showScript(props) {
  return [...props.flatMap((p, i) => [...callFunc(ACSF.ConsolePlayerNumber, []), PCD.PUSHNUMBER, i, ...getProp(p.aprop), PCD.CALLFUNC, 3, ACSF.SetUserCVar, PCD.DROP]), PCD.TERMINATE];
}

// [Doruk-Aksoy] Closed, on the server, with the player's number: every client shows the pawn's values again, the late joiner among them.
export function reshowScript() {
  return [...toPlayer, ...showClients, PCD.TERMINATE];
}

export function buildNetApropPk3(props) {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256]]) m.thing({ x, y: 64, angle: 90, type });
  const scripts = [{ code: setScript(props), number: SET_SCRIPT, type: SCRIPT.CLOSED, args: 1 },
    { code: showScript(props), number: SHOW_SCRIPT, type: SCRIPT.CLOSED, flags: SCRIPTF.CLIENTSIDE },
    { code: reshowScript(), number: RESHOW_SCRIPT, type: SCRIPT.CLOSED, args: 1 }];
  const names = cvarNames(props);
  const cvars = names.map((n, i) => `${i < props.length ? "user" : "server"} int ${n} = 0;\n`).join("");
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(scripts, names, { enhanced: true }) })) },
    { name: "cvarinfo.txt", data: cvars },
  ]);
}

// [Doruk-Aksoy] What is wrong with the values each machine holds, `held` as { who: { key: value } }.
export function judgeHeld(props, held) {
  return Object.entries(held).flatMap(([who, h]) => props.flatMap((p) => (h[p.key] === p.want ? [] : [`${who} holds ${p.what} ${p.shown(h[p.key])}, not ${p.shown(p.want)}`])));
}

const cvarOf = async (c, name) => Number(/is "(-?\d+)"/.exec(String(await cap.exec(c, name)))?.[1]);

// [Doruk-Aksoy] The netgame judge: the server sets every property, a late joiner joins, every client shows its values again, and each machine's are read back.
export function netApropJudge(props, passed) {
  return async (set, label) => {
    const sc = set.server.c;
    const [player] = set.clients;
    await cap.waitTics(sc, 35);
    await cap.exec(sc, `puke ${SET_SCRIPT} ${player.player}`);
    await cap.waitTics(sc, 35);
    const late = await addClient(set, { role: "latejoin" });
    await cap.waitTics(sc, 35);
    await cap.exec(sc, `puke ${RESHOW_SCRIPT} ${player.player}`);
    await cap.waitTics(sc, 35);
    // [Doruk-Aksoy] One cvar at a time, since two console reads at once on one machine take each other's output.
    const read = async (c, suffix) => {
      const out = {};
      for (const p of props) out[p.key] = await cvarOf(c, `zx_${p.key}${suffix}`);
      return out;
    };
    const faults = judgeHeld(props, { "the server": await read(sc, "_server"), "the player's client": await read(player.c, ""), "the late joiner": await read(late.c, "") });
    return { line: faults.length ? `FAIL ${label}: ${faults.join("; ")}` : `PASS ${label}: ${passed}`, failed: faults.length ? 1 : 0 };
  };
}
