// [Doruk-Aksoy] An actor named in a synced key (FUASYNC with features/actor-refs), as docs/modding/lumps/FUASYNC.html advises: exit 0 when a net reference the server
// stores there with fua_RefNetID gives, through fua_NetIDRef, every client's own reference to that actor, a late joiner's too, and 0 on each once the actor is gone; when
// the server's plain reference stored beside it never names that actor on a client, the reason for the advice; and when both name it in single player.
//
// usage:  node scenarios/netsyncrefs.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { acsScripts, callFunc, PCD, SCRIPT } from "../src/acs.mjs";
import { SPECIAL, THING } from "../src/doomnums.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import { addPlayerStarts, onSnapshots, runSteps, withNetCopies, who, result } from "../src/netacs.mjs";
import { addClient } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { logged } from "./acshandles.mjs";

export const FN = { GetActorHandle: 24020, HandleValid: 24021, SetActorData: 24032, GetActorData: 24033, HasActorData: 24034, RefNetID: 24158, NetIDRef: 24159 };
export const STRINGS = [" ", "ownernet", "ownerraw", "zxrefs"];
const S = Object.fromEntries(STRINGS.map((s, i) => [s, i]));
export const TID = { owner: 5, pet: 7 };
export const SET = 1, REMOVE = 2, CENSUS = 3;

const fn = (name, ...args) => callFunc(FN[name], args);
const of = (tid) => fn("GetActorHandle", tid);
const same = (l, r) => [...l, ...r, PCD.EQ];
const put = (key, value) => [...fn("SetActorData", of(TID.pet), S[key], value), PCD.DROP];
const get = (key) => fn("GetActorData", of(TID.pet), S[key]);
const say = (tag, values) => [PCD.BEGINPRINT, PCD.PUSHNUMBER, S[tag], PCD.PRINTSTRING, ...values.flatMap((v) => [PCD.PUSHNUMBER, S[" "], PCD.PRINTSTRING, ...v, PCD.PRINTNUMBER]), PCD.ENDLOG];

// [Doruk-Aksoy] What the census logs, in order.
export const CENSUS_NAMES = ["the keys set", "the net reference names the owner", "the net reference names an actor", "the plain reference names the owner", "the plain reference names the pet", "the owner's net reference is the stored one"];
export const SCRIPTS = [
  // [Doruk-Aksoy] The owner takes the server's first handle, where a client's first goes to the pet whose keys arrive.
  { number: SET, code: [...of(TID.owner), PCD.DROP, ...put("ownernet", fn("RefNetID", of(TID.owner))), ...put("ownerraw", of(TID.owner)), PCD.TERMINATE] },
  { number: REMOVE, code: [PCD.PUSHNUMBER, TID.owner, PCD.LSPEC1, SPECIAL.Thing_Remove, PCD.TERMINATE] },
  { number: CENSUS, code: [...say("zxrefs", [
    [...fn("HasActorData", of(TID.pet), S.ownernet), ...fn("HasActorData", of(TID.pet), S.ownerraw), PCD.ADD],
    [...same(fn("NetIDRef", get("ownernet")), of(TID.owner)), ...fn("HandleValid", of(TID.owner)), PCD.ANDLOGICAL],
    fn("HandleValid", fn("NetIDRef", get("ownernet"))),
    [...same(get("ownerraw"), of(TID.owner)), ...fn("HandleValid", of(TID.owner)), PCD.ANDLOGICAL],
    same(get("ownerraw"), of(TID.pet)),
    same(fn("RefNetID", of(TID.owner)), get("ownernet"))]), PCD.TERMINATE] },
].map((s) => ({ type: SCRIPT.CLOSED, ...s }));

export function buildNetSyncRefsPk3() {
  const m = new UdmfMap();
  m.room(0, 0, 512, 512, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 }, () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: 128, y: 64, angle: 270, type: 1 });
  addPlayerStarts(m, [[256, 64], [384, 64]]);
  m.thing({ x: 100, y: 400, angle: 90, type: THING.Zombieman, id: TID.owner, ambush: true });
  m.thing({ x: 300, y: 300, angle: 0, type: THING.ExplosiveBarrel, id: TID.pet });
  return pk3([
    { name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", m, { behavior: acsScripts(withNetCopies(SCRIPTS, [CENSUS]), STRINGS) })) },
    { name: "fuasync.txt", data: "Class ExplosiveBarrel { OwnerNet OwnerRaw }\n" },
  ]);
}

// [Doruk-Aksoy] What is wrong with one machine's census: a client's plain reference may name nothing or another actor, but never the owner; `gone` is once the owner is removed.
export function censusFaults(text, { client, gone }) {
  const got = logged(text, "zxrefs");
  if (!got) return [`it logged no census (${String(text).trim().slice(0, 100)})`];
  const named = gone ? 0 : 1, want = [2, named, named, client ? 0 : named, null, named];
  return CENSUS_NAMES.flatMap((n, i) => (want[i] === null || got[i] === want[i] ? [] : [`${n} gave ${got[i]}, not ${want[i]}`]));
}

// [Doruk-Aksoy] Single player, where both kinds name the owner while it lives.
export async function judgeLaunch(c, _inst, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  await waitTics(c, 5);
  await exec(c, `puke ${SET}`);
  await waitTics(c, 5);
  const faults = censusFaults(await exec(c, `puke ${CENSUS}`, { quietMs: 400 }), { client: false, gone: false });
  await exec(c, `puke ${REMOVE}`);
  await waitTics(c, 5);
  faults.push(...censusFaults(await exec(c, `puke ${CENSUS}`, { quietMs: 400 }), { client: false, gone: true }).map((f) => `once it was gone, ${f}`));
  return result(label, faults, "both kinds of reference named the owner while it lived and nothing after");
}

export async function judgeNetplay(set, label, _opts = {}, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics, join = addClient, run = runSteps } = deps;
  const sc = set.server.c, faults = [], wrong = [];
  const census = async (when, gone) => {
    for (const [m, l] of await run(set, [{ script: CENSUS, tags: ["c"] }], { by: set.server })) {
      faults.push(...censusFaults(l.c, { client: m !== set.server, gone }).map((f) => `${who(m)} ${when}: ${f}`));
      if (m !== set.server && !gone && logged(l.c, "zxrefs")?.[4] === 1) wrong.push(who(m));
    }
  };
  await waitTics(sc, 35);
  await exec(sc, `puke ${SET}`);
  await waitTics(sc, 35);
  await join(set, { role: "latejoin" });
  await waitTics(sc, 35);
  await census("with the owner", false);
  await exec(sc, `puke ${REMOVE}`);
  await waitTics(sc, 70);
  await census("once it was gone", true);
  return result(label, faults, `the net reference named the owner on every client, a late joiner's too, and nothing once it was gone; the plain one never did${wrong.length ? `, naming the pet itself on ${wrong.join(" and ")}` : ""}`);
}

export const CONFIGS = onSnapshots([{ name: "snap3", players: 1, serverCvars: { fua_snap_nolegacy: 3, sv_nomonsters: 0 } }]);
export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netsyncrefs", wad: buildNetSyncRefsPk3(), maps: ["MAP01"], sides: SIDES, configs: CONFIGS, judgeLaunch, judgeNetplay }), compareOfflineAndOnline);
