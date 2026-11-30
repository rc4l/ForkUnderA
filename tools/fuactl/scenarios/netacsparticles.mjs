// [Doruk-Aksoy] ACS SpawnParticle in a netgame: the server's scripts spawn particles, and exit 0 when the server holds none (it draws nothing), the player's
// client and an observer each hold every particle near it as single player does, none far off, and of a burst of 100 in one tic only what the per-tic cap
// leaves. Fails with SVC2_SPAWNPARTICLE left unsent (fua_debug_netdrop).
//
// usage:  node scenarios/netacsparticles.mjs
import { ACSF, PCD, SCRIPT, callFunc } from "../src/acs.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { who, result, NET_CONFIGS } from "../src/netacs.mjs";
import { buildParticlesPk3, judgeParticles, BURST, STRINGS } from "./acsparticles.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] How many particles one client takes a tic (kParticlesPerTic in features/acs-parity).
export const PER_TIC = 64;
// [Doruk-Aksoy] Script 3: one particle far past the send range, which no client gets.
export const FAR_COLOR = 0x00ffff;
export const FAR_SCRIPT = [...callFunc(ACSF.SpawnParticle, [FAR_COLOR, 1, 255, 8, 20000 << 16, 20000 << 16, 0]), PCD.DROP,
  PCD.BEGINPRINT, PCD.PUSHNUMBER, STRINGS.indexOf("far"), PCD.PRINTSTRING, PCD.ENDLOG, PCD.TERMINATE];
// [Doruk-Aksoy] Tics between a script and the read, inside the 35 a default particle lives.
export const READ_AFTER = 4;

export function buildNetParticlesPk3() {
  return buildParticlesPk3({ extraScripts: [{ code: FAR_SCRIPT, type: SCRIPT.CLOSED, number: 3 }] });
}

// [Doruk-Aksoy] From the server's console: script 1, then each machine's particles while the shortest-lived still lives; then the far one and the burst in one
// tic, and each client's share of the burst.
export async function judgeNetplay(set, label, opts, deps = {}) {
  const { exec = cap.exec, waitTics = cap.waitTics } = deps;
  const sc = set.server.c;
  const read = async (m) => (await m.c.rpc("world.particles", {}).catch(() => null))?.particles;
  await waitTics(sc, 35);
  const faults = /particles/.test(String(await exec(sc, "puke 1", { quietMs: 100 }))) ? [] : ["the server: script 1 never logged"];
  await waitTics(sc, READ_AFTER);
  faults.push(...judgeParticles(await read(set.server), { present: false }).map((f) => `the server: ${f}`));
  for (const m of set.clients) faults.push(...judgeParticles(await read(m), { burst: 0 }).map((f) => `${who(m)}: ${f}`));
  await exec(sc, "puke 3;puke 2", { quietMs: 100 });
  await waitTics(sc, READ_AFTER);
  for (const m of set.clients) {
    const rows = (await read(m)) || [];
    const burst = rows.filter((r) => (r.color & 0xffffff) === BURST.color).length;
    if (burst !== PER_TIC) faults.push(`${who(m)}: ${burst} burst particles, not the ${PER_TIC} the cap lets through`);
    if (rows.some((r) => (r.color & 0xffffff) === FAR_COLOR)) faults.push(`${who(m)}: the far particle reached it`);
  }
  return result(label, faults, `the server holds no particles, each client holds every near one as single player does and not the far one, and ${PER_TIC} of a burst of ${BURST.count}`);
}

export const CONFIGS = NET_CONFIGS;

runScenarioIfMain(import.meta.url, () => ({ name: "netacsparticles", wad: buildNetParticlesPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
