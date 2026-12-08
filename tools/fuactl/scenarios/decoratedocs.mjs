// [Doruk-Aksoy] The DECORATE samples in docs/modding/decorate (src/decoratedocs.mjs): exit 0 when every sample loads as one lump, each of its classes summons
// offline, and in a netgame every client holds each class the server still has after a player summons them all. A sample the engine refuses stops the load.
//
// usage:  node scenarios/decoratedocs.mjs
import { UdmfMap, wad, mapLumps, pk3 } from "../src/udmf.mjs";
import { runScenarioIfMain, compareOfflineAndOnline, MUTE } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, actorRows, onSnapshots, who, result } from "../src/netacs.mjs";
import { allDecorateExamples, allLumpExamples, decorateExampleFaults, decorateLump, sideLumps } from "../src/decoratedocs.mjs";

export const PLAYER = { x: 128, y: 512 };

export function buildDocsMap() {
  const m = new UdmfMap();
  m.room(0, 0, 2048, 1024, { heightfloor: 0, heightceiling: 256, texturefloor: "FLOOR4_8", textureceiling: "CEIL3_5", lightlevel: 192 },
    () => ({ side: { texturemiddle: "STARTAN2" } }));
  m.thing({ x: PLAYER.x, y: PLAYER.y, angle: 0, type: 1 });
  addPlayerStarts(m, [[PLAYER.x, PLAYER.y + 128], [PLAYER.x, PLAYER.y - 128]]);
  return m;
}

export function buildDocsPk3(examples, lumps = []) {
  return pk3([{ name: "maps/MAP01.wad", data: wad(mapLumps("MAP01", buildDocsMap())) }, { name: "decorate.txt", data: Buffer.from(decorateLump(examples), "latin1") },
    ...sideLumps(lumps)]);
}

const classesOf = (examples) => examples.flatMap((e) => e.classes);

// [Doruk-Aksoy] The classes a server sends its clients: Zandronum gives a dynamic light's classes no network index (network.cpp), so no client holds a summoned one.
export function sentClasses(examples) {
  const parents = new Map(examples.flatMap((e) => [...e.code.matchAll(/^\s*actor\s+([A-Za-z0-9_.]+)\s*:\s*([A-Za-z0-9_.]+)/gim)].map((m) => [m[1].toLowerCase(), m[2]])));
  const isLight = (cls, depth = 0) => {
    const parent = parents.get(cls.toLowerCase());
    return parent !== undefined && depth < 32 && (/Light/i.test(parent) || isLight(parent, depth + 1));
  };
  return classesOf(examples).filter((c) => !isLight(c));
}

// [Doruk-Aksoy] Summons each class in turn through `exec`, returning a fault for each the console calls unknown.
export async function summonAll(classes, exec) {
  const faults = [];
  for (const cls of classes) {
    const out = String(await exec(`summon ${cls}`));
    if (/unknown|not found|cannot/i.test(out)) faults.push(`summon ${cls}: ${out.trim().split("\n").pop()}`);
  }
  return faults;
}

// [Doruk-Aksoy] The classes the server held both before and after a client was read, which that client must hold too.
export function missingOnClient(serverBefore, client, serverAfter, classes) {
  const wanted = new Set(classes.map((c) => c.toLowerCase()));
  const names = (rows) => new Set(rows.map((r) => String(r.c).toLowerCase()).filter((c) => wanted.has(c)));
  const before = names(serverBefore), after = names(serverAfter), mine = names(client);
  return [...before].filter((c) => after.has(c) && !mine.has(c)).sort();
}

export function judgeWith(examples, deps = {}) {
  const { waitTics = cap.waitTics, execOn = (c) => (text) => cap.exec(c, text, { quietMs: 300 }), rows = actorRows } = deps;
  const classes = classesOf(examples);
  return {
    judgeLaunch: async (c, inst, label) => {
      for (const cheat of ["god", "notarget"]) await execOn(c)(cheat);
      const faults = await summonAll(classes, execOn(c));
      await waitTics(c, 35);
      return result(label, faults, `${examples.length} samples load and their ${classes.length} classes summon`);
    },
    judgeNetplay: async (set, label) => {
      const player = set.clients.find((m) => m.role === "player");
      for (const cheat of ["god", "notarget"]) await execOn(player.c)(cheat);
      const faults = await summonAll(classes, execOn(player.c));
      await waitTics(set.server.c, 35);
      for (const m of set.clients) {
        const before = await rows(set.server.c), mine = await rows(m.c, { mirrors: 1 });
        await waitTics(set.server.c, 2);
        const missing = missingOnClient(before, mine, await rows(set.server.c), sentClasses(examples));
        if (missing.length) faults.push(`${who(m)} lacks ${missing.join(", ")}`);
      }
      return result(label, faults, `${examples.length} samples load on the server and its clients, and every client holds the summoned classes the server does`);
    },
  };
}

export const SIDES = [{ name: "vk", launchCvars: { ...MUTE, sv_nomonsters: 0 } }];
export const CONFIGS = onSnapshots([{ name: "lan", players: 1, observers: 1 }]);

// [Doruk-Aksoy] A class two samples define fails before any launch, as one lump cannot hold both.
export async function compareDocs(opts, { examples = allDecorateExamples(), lumps = allLumpExamples(), compare = compareOfflineAndOnline } = {}) {
  const faults = decorateExampleFaults(examples);
  if (faults.length) return { lines: faults.map((f) => `FAIL ${f}`), failed: faults.length };
  return compare({ ...opts, wad: buildDocsPk3(examples, lumps), ...judgeWith(examples) });
}

runScenarioIfMain(import.meta.url, () => ({ name: "decoratedocs", maps: ["MAP01"], sides: SIDES, configs: CONFIGS }), compareDocs);
