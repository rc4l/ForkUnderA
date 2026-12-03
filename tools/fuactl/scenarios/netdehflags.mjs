// [Doruk-Aksoy] MBF21's A_AddFlags on a netgame: exit 0 when a server-side SHADOW, TRANSLUCENT, BOUNCES and MAP07BOSS1 reach every client and a late joiner,
// with the render style, alpha, render flags (ZDOOMTRANS cleared), flags8 and bounce flags they change, none of which the flag words alone carried.
//
// usage:  node scenarios/netdehflags.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, PCD, SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addClient } from "../src/netplay.mjs";
import { onSnapshots, addPlayerStarts, runSteps, actorRows, who, result } from "../src/netacs.mjs";

export const STRINGS = ["Change", "df"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
const SETACTORSTATE = 334;
// [Doruk-Aksoy] Vanilla SHADOW; TRANSLUCENT with BOUNCES as one int; MBF21's MAP07BOSS1, which is flags8's.
export const SHADOW = 0x40000, TRANS_BOUNCES = (0x80000000 | 0x20000000) | 0, MAP07BOSS1 = 0x400;
export const RF_ZDOOMTRANS = 0x10000000, MF8_MAP07BOSS1 = 0x00400000;
export const SHADOW_TID = 5, TRANS_TID = 6;

const actor = (name, change) => [`actor ${name}`, "{", "\tRadius 16", "\tHeight 32", "\t+NOGRAVITY", "\t+ZDOOMTRANS", "\tStates", "\t{", "\tSpawn:", "\t\tBAL1 A -1",
  "\tChange:", `\t\tBAL1 A 1 ${change}`, "\t\tBAL1 A -1", "\t}", "}"].join("\n");

// [Doruk-Aksoy] Script 1, NET: both actors to their Change state, then logs "df".
export const CHANGE_SCRIPT = [
  ...[SHADOW_TID, TRANS_TID].flatMap((tid) => [PCD.PUSHNUMBER, tid, PCD.PUSHNUMBER, S.Change, PCD.PUSHNUMBER, 0, SETACTORSTATE, PCD.DROP]),
  PCD.BEGINPRINT, PCD.PUSHNUMBER, S.df, PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];

export function buildDehFlagsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 128, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 256, y: 64, angle: 90, type: 1 });
  addPlayerStarts(m, [[128, 64], [384, 64]]);
  m.thing({ x: 192, y: 384, angle: 270, type: 20330, id: SHADOW_TID });
  m.thing({ x: 320, y: 384, angle: 270, type: 20331, id: TRANS_TID });
  const decorate = [actor("ZxDehShadow 20330", `A_AddFlags(${SHADOW})`), actor("ZxDehTrans 20331", `A_AddFlags(${TRANS_BOUNCES}, ${MAP07BOSS1})`)].join("\n") + "\n";
  const behavior = acsScripts([{ code: CHANGE_SCRIPT, type: SCRIPT.CLOSED, number: 1, flags: SCRIPTF.NET }], STRINGS);
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior })) }, { name: "decorate.txt", data: decorate }]);
}

// [Doruk-Aksoy] The fields a client must hold as its server does.
export const FIELDS = ["style", "alpha", "rf", "fl", "fl8", "bounce"];
const rowOf = (rows, cls) => rows.find((r) => r.c === cls);

// [Doruk-Aksoy] The server's own actors changed as A_AddFlags meant, against their rows before.
export function judgeServer(before, after) {
  const faults = [];
  const [s0, s1, t0, t1] = [rowOf(before, "ZxDehShadow"), rowOf(after, "ZxDehShadow"), rowOf(before, "ZxDehTrans"), rowOf(after, "ZxDehTrans")];
  if (!s0 || !s1 || !t0 || !t1) return ["the server lists no ZxDehShadow or ZxDehTrans"];
  if (!(s0.rf & RF_ZDOOMTRANS) || !(t0.rf & RF_ZDOOMTRANS)) faults.push("the actors started without ZDOOMTRANS");
  if (!(s1.fl & SHADOW) || s1.style === s0.style || s1.rf & RF_ZDOOMTRANS) faults.push(`SHADOW left ZxDehShadow style ${s1.style}, rf ${s1.rf}, flags ${s1.fl}`);
  if (Math.abs(t1.alpha - 0.5) > 0.01 || !t1.bounce || !(t1.fl8 & MF8_MAP07BOSS1) || t1.rf & RF_ZDOOMTRANS)
    faults.push(`TRANSLUCENT, BOUNCES, MAP07BOSS1 left ZxDehTrans alpha ${t1.alpha}, bounce ${t1.bounce}, flags8 ${t1.fl8}, rf ${t1.rf}`);
  return faults;
}

// [Doruk-Aksoy] What a snapshot mirror draws by, which it holds as the server does while its gameplay words are the legacy copy's.
export const MIRROR_FIELDS = ["style", "alpha", "rf"];
// [Doruk-Aksoy] The bits of a field a client must hold as its server does: of the first flag word only SHADOW, since a snapshot client hides its legacy copy with NOSECTOR.
const MASKS = { fl: SHADOW };
// [Doruk-Aksoy] A mirror's alpha is in 63rds (net-snapshot's QuantAlpha), so it may be a step from the server's.
const differs = (f, a, b, mirror) => (f === "alpha" ? Math.abs(a - b) > (mirror ? 1 / 63 : 0.001) : f in MASKS ? (a & MASKS[f]) !== (b & MASKS[f]) : a !== b);

// [Doruk-Aksoy] Each field of the two actors where a client's row, or a mirror's, differs from its server's.
export function judgeAgreement(server, client) {
  return ["ZxDehShadow", "ZxDehTrans"].flatMap((cls) => {
    const s = rowOf(server, cls), mine = client.filter((r) => r.c === cls);
    if (!mine.some((r) => !r.mirror)) return [`no ${cls}`];
    return mine.flatMap((c) => (c.mirror ? MIRROR_FIELDS : FIELDS).filter((f) => differs(f, s[f], c[f], !!c.mirror))
      .map((f) => `${cls}${c.mirror ? "'s mirror" : ""} ${f} ${c[f]}, the server's ${s[f]}`));
  });
}

export async function judgeNetplay(set, label, deps = {}) {
  const { waitTics = cap.waitTics, join = addClient, run = runSteps, rows = actorRows } = deps;
  await waitTics(set.server.c, 35);
  const before = await rows(set.server.c);
  await run(set, [{ script: 1, tags: ["df"], clients: false }]);
  await waitTics(set.server.c, 35);
  const after = await rows(set.server.c);
  const faults = judgeServer(before, after);
  const agree = async (members) => { for (const m of members) faults.push(...judgeAgreement(after, await rows(m.c, { mirrors: 1 })).map((f) => `${who(m)}: ${f}`)); };
  await agree(set.clients);
  const joiner = await join(set, { role: "latejoin" });
  await waitTics(set.server.c, 35);
  await agree([joiner]);
  return result(label, faults, "every client and a late joiner hold the style, alpha, render flags, flags8 and bounce flags A_AddFlags gave on the server");
}

export const CONFIGS = onSnapshots([{ name: "lan", players: 1, observers: 1 }]);

runScenarioIfMain(import.meta.url, () => ({ name: "netdehflags", wad: buildDehFlagsPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
