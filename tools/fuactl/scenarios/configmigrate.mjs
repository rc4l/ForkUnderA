// [Doruk-Aksoy] features/config-migrate on Freedoom 2: exit 0 when a config saved before a cvar's reset row comes up at the new default and one saved at that row keeps its value, in single player and on a server, whose NetServerInfo section is read after the game's own.
//
// usage:  node scenarios/configmigrate.mjs [port]
import { runScenarioIfMain, FREEDOOM2, MUTE } from "../src/template.mjs";
import { launchInstance, stopInstance } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import * as cap from "../src/capture.mjs";

// [Doruk-Aksoy] The game section Freedoom 2 reads, iwadinfo's Config for it.
const GAME = "Doom";

// [Doruk-Aksoy] Each case: a cvar saved at an old value in a section, the Version-fua it was saved at, any command-line settings, and what the launch must hold.
export const CASES = [
  { name: "single-before", role: "single", section: "LocalServerInfo", cvar: "sv_autocompat", saved: "false", version: 6, want: "true" },
  { name: "single-at", role: "single", section: "LocalServerInfo", cvar: "sv_autocompat", saved: "false", version: 7, want: "false" },
  { name: "server-before", role: "server", section: "NetServerInfo", cvar: "sv_autocompat", saved: "false", version: 6, want: "true" },
  { name: "server-at", role: "server", section: "NetServerInfo", cvar: "sv_autocompat", saved: "false", version: 7, want: "false" },
  { name: "server-command-line", role: "server", section: "NetServerInfo", cvar: "sv_autocompat", saved: "false", version: 6, args: ["+sv_autocompat", "0"], want: "false" },
  { name: "lightmode-before", role: "single", section: "ConsoleVariables", cvar: "r_lightmode", saved: "3", version: 7, want: "8" },
  { name: "lightmode-at", role: "single", section: "ConsoleVariables", cvar: "r_lightmode", saved: "3", version: 8, want: "3" },
  { name: "scaletext-before", role: "single", section: "ConsoleVariables", cvar: "con_scaletext", saved: "false", version: 7, want: "true" },
];

// [Doruk-Aksoy] The ini sections a case's config holds, as that build saved them.
export function caseSections(c) {
  return { [`${GAME}.${c.section}`]: { [c.cvar]: c.saved }, LastRun: { "Version-fua": c.version } };
}

// [Doruk-Aksoy] A server case hosts without announcing itself, on a game port beside the bridge's, then a case's own command-line settings follow.
export function caseArgs(c, port) {
  const host = c.role === "server" ? ["-host", "-port", String(port + 20), "+sv_broadcast", "0", "+sv_fua_serverregistry_announce", "0"] : [];
  return [...host, ...(c.args || [])];
}

// [Doruk-Aksoy] What is wrong with the value a case's launch holds, or null.
export function judgeCase(c, got) {
  if (got == null) return `${c.name}: ${c.cvar} never answered`;
  return got === c.want ? null
    : `${c.name}: ${c.cvar} is ${got} from [${GAME}.${c.section}] ${c.saved} saved at Version-fua ${c.version}, want ${c.want}`;
}

async function launchCase(c, port) {
  const inst = await launchInstance({ port, map: "MAP01", iwad: FREEDOOM2, cvars: MUTE, extraArgs: caseArgs(c, port), iniSections: caseSections(c) });
  try {
    const cl = await attach(inst);
    await cap.waitInLevel(cl, cl.scaled(60000));
    return judgeCase(c, cap.echoedCvar(await cap.exec(cl, c.cvar), c.cvar));
  } finally {
    await stopInstance(inst);
  }
}

export async function compareConfigMigrate({ port = 7796 }) {
  const lines = [];
  let failed = 0;
  for (const c of CASES) {
    let fault;
    try { fault = await launchCase(c, port); } catch (e) { fault = `${c.name}: ${e.message}`; }
    lines.push(fault ? `FAIL MAP01 ${fault}` : `PASS MAP01 ${c.name}: ${c.cvar} ${c.want} (${c.role}, saved at ${c.version})`);
    if (fault) failed++;
  }
  return { lines, failed };
}

// [Doruk-Aksoy] No sides, so the suite's OpenGL pass leaves it: nothing here is drawn.
runScenarioIfMain(import.meta.url, () => ({ name: "configmigrate", sides: [] }), compareConfigMigrate);
