// [Doruk-Aksoy] A client's window resized over and over: exit 0 when the server keeps the client, its own ACS GetScreenWidth and GetScreenHeight are 0, and a CLIENTSIDE
// script's are the client's size. The build before told the server the size at every step, and 100 in 10 seconds is the command flood a server bans for.
//
// usage:  node scenarios/netresize.mjs
import { UdmfMap, wad, mapLumps } from "../src/udmf.mjs";
import { acsScripts, AcsScript, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { result, NET_CONFIGS } from "../src/netacs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";

const ROOM = { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 };
// [Doruk-Aksoy] More sizes than the flood rule's 100 commands, inside its 10 seconds.
export const FLOOD = { commands: 100, ms: 10000 };
export const SIZES = Array.from({ length: 140 }, (_, k) => [640 + 2 * k, 480 + k]);
export const STEP_MS = 30;
const REPORT_TICS = 10;

// [Doruk-Aksoy] Every player's ENTER script, once run by the server and once CLIENTSIDE, each logging the screen where it runs.
export function buildScript(start = 0) {
  return new AcsScript().label("again").emit(PCD.BEGINPRINT, PCD.PUSHNUMBER, 0, PCD.PRINTSTRING, PCD.PLAYERNUMBER, PCD.PRINTNUMBER, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING,
    PCD.GETSCREENWIDTH, PCD.PRINTNUMBER, PCD.PUSHNUMBER, 1, PCD.PRINTSTRING, PCD.GETSCREENHEIGHT, PCD.PRINTNUMBER, PCD.PUSHNUMBER, 2, PCD.PRINTSTRING, PCD.ENDLOG,
    PCD.DELAYDIRECT, REPORT_TICS).jump(PCD.GOTO, "again").words(start);
}

export function buildResizeWad() {
  const m = new UdmfMap();
  m.room(0, 0, 1024, 512, ROOM, () => ({ side: { texturemiddle: "STARTAN2" } }));
  for (const [type, x] of [[1, 128], [2, 256]]) m.thing({ x, y: 64, angle: 90, type });
  return wad(mapLumps("MAP01", m, { behavior: acsScripts([{ code: buildScript, type: SCRIPT.ENTER, number: 1 },
    { code: buildScript, type: SCRIPT.ENTER, number: 2, flags: SCRIPTF.CLIENTSIDE }], ["screen", " ", "."]) }));
}

// [Doruk-Aksoy] The last "WxH" a machine's script logged for a player, or null.
export function scriptSize(log, player) {
  const all = [...String(log).matchAll(new RegExp(`screen${player} (\\d+) (\\d+)\\.`, "g"))];
  return all.length ? `${all.at(-1)[1]}x${all.at(-1)[2]}` : null;
}

// [Doruk-Aksoy] The render size vid_showcurrentscaling prints, as "WxH", or null.
export function clientSize(text) {
  const m = /Render resolution: (\d+) x (\d+)/.exec(String(text));
  return m ? `${m[1]}x${m[2]}` : null;
}

export function judgeResize({ kept, first, server, script, client }) {
  if (!kept) return ["the server dropped the client that resized its window"];
  if (!client || client === first) return [`the client's window never changed size (${client})`];
  const faults = server === "0x0" ? [] : [`the server's script reads ${server}, not 0x0`];
  if (script !== client) faults.push(`the client's own script reads ${script}, not its ${client}`);
  return faults;
}

export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, send = cap.send, waitTics = cap.waitTics, listen = cap.listen, sleep = cap.sleep } = deps;
  const resizer = set.clients.find((c) => c.role === "player");
  await waitTics(set.server.c, 35);
  const first = clientSize(await exec(resizer.c, "vid_showcurrentscaling"));
  for (const [w, h] of SIZES) {
    await send(resizer.c, `vid_setsize ${w} ${h}`).catch(() => {});
    await sleep(STEP_MS);
  }
  await waitTics(set.server.c, 70);
  const kept = ((await set.server.c.rpc("net.state", {}))?.clients || []).some((c) => c.player === resizer.player);
  if (!kept) {
    // [Doruk-Aksoy] A kicked client sits in its full console, which can leave the set's later checks without an answer.
    resizer.c.close();
    resizer.c = null;
    return result(label, judgeResize({ kept }), "");
  }
  const heard = listen(set.server.c), own = listen(resizer.c);
  let server, script;
  try {
    await waitTics(set.server.c, 3 * REPORT_TICS);
    server = scriptSize(heard.text(), resizer.player);
    script = scriptSize(own.text(), resizer.player);
  } finally { heard.off(); own.off(); }
  const client = clientSize(await exec(resizer.c, "vid_showcurrentscaling"));
  return result(label, judgeResize({ kept, first, server, script, client }), `kept through ${SIZES.length} resizes, its own script reading ${client} and the server's 0x0`);
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netresize", wad: buildResizeWad(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
