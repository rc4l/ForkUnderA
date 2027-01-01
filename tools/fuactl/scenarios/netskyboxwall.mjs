// [Doruk-Aksoy] skyboxwall's copied wall on a level-3 netgame: exit 0 when every machine's wall names the server's portal slot and that slot shows the SkyCamCompat, so a client draws the skybox there and not the wall's texture.
//
// usage:  node scenarios/netskyboxwall.mjs
import { wad, mapLumps } from "../src/udmf.mjs";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import * as cap from "../src/capture.mjs";
import { addPlayerStarts, who, result } from "../src/netacs.mjs";
import { SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import { buildSkyboxWallMap } from "./skyboxwall.mjs";

export const SKYBOX_CLASS = "SkyCamCompat";
const map = () => { const m = buildSkyboxWallMap(); addPlayerStarts(m, [[384, 96], [640, 96]]); return m; };
// [Doruk-Aksoy] The copied wall's line, the one Sector_SetPortal type 5 line.
export const WALL_LINE = map().lines.findIndex((l) => l.special === 57 && l.arg1 === 5);

// [Doruk-Aksoy] One machine's faults against the server's slot: its wall names another, or the slot shows no SkyCamCompat.
// [MGOOOOOO] Not a client's below level 3 (ownSlots), whose hidden copy of the skybox takes a slot of its own beside its mirror's, as no slot's number is ever sent.
export function wallFaults({ transferred, serverTransferred, row, ownSlots = false }) {
  const faults = [];
  if (!(transferred >= 0)) faults.push(`its wall copies no portal (slot ${transferred})`);
  else if (!ownSlots && transferred !== serverTransferred) faults.push(`its wall copies slot ${transferred}, not the server's ${serverTransferred}`);
  if (row?.skybox?.class !== SKYBOX_CLASS) faults.push(`its wall's slot shows ${JSON.stringify(row?.skybox ?? null)}, not the ${SKYBOX_CLASS}`);
  return faults;
}

export async function judgeNetplay(set, label, { config } = {}) {
  await cap.waitTics(set.server.c, 70);
  const read = async (c) => {
    const transferred = (await c.rpc("world.portals", { line: WALL_LINE }))?.lineportal?.transferred;
    const table = await c.rpc("world.portals", {});
    return { transferred, row: table?.sector?.[transferred] };
  };
  const server = await read(set.server.c);
  const faults = [];
  const ownSlots = config?.serverCvars?.fua_snap_nolegacy !== 3;
  for (const m of [set.server, ...set.clients]) {
    const got = await read(m.c);
    faults.push(...wallFaults({ ...got, serverTransferred: server.transferred, ownSlots: ownSlots && m !== set.server }).map((f) => `${who(m)}: ${f}`));
  }
  return result(label, faults, "every machine's copied wall shows the server's skybox");
}

export const CONFIGS = [{ name: "snap3", players: 1, observers: 1, serverCvars: { ...SNAP_SERVER_CVARS, fua_snap_nolegacy: 3 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "netskyboxwall", wad: wad(mapLumps("MAP01", map())), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
