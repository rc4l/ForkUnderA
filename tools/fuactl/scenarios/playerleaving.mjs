// [Doruk-Aksoy] The event before a leaving player loses their body (features/player-leaving) without a server: exit 0 when a removed bot and the player going to spectate each fire GAMEEVENT_FUA_PLAYERLEAVING once with their whole inventory
// [Doruk-Aksoy] before the DISCONNECT scripts, a bot whose handler removes its body is gone all the same, and a script without an activator runs on through it.
//
// usage:  node scenarios/playerleaving.mjs
import { runScenarioIfMain, compareEachLaunch } from "../src/template.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { ANSWER, buildLeavingPk3, leaveFaults, SCRIPT, WHY } from "./netplayerleaving.mjs";

export const BOT = 1;
// [Doruk-Aksoy] Nobody has an account offline.
const NOBODY = { loggedin: 0 };
const GONE = "leave left disconnect";

export async function judgeLaunch(c, inst, label) {
  const puke = (script, arg = "") => cap.exec(c, `puke ${script} ${arg}`, { quietMs: 120 });
  const clock = async () => Number(/zxclock (\d+)/.exec(await puke(SCRIPT.CLOCK))?.[1]);
  // [Doruk-Aksoy] What the engine logs as a command makes a player leave, who has everything and was readied by a script when one is given.
  const leave = async (player, command, ready = null) => {
    await puke(SCRIPT.EQUIP, player);
    if (ready !== null) await puke(ready, player);
    const from = readEngineLog(inst).length;
    await cap.exec(c, command, { quietMs: 200 });
    await cap.waitTics(c, 20);
    return readEngineLog(inst).slice(from);
  };
  const removeBot = async (what, ready = null) => {
    await cap.exec(c, "addbot");
    await cap.waitTics(c, 35);
    return leaveFaults(what, await leave(BOT, "removebots", ready), BOT, GONE, { ...NOBODY, why: WHY.DISCONNECT });
  };
  await cap.waitTics(c, 10);
  const faults = [...await removeBot("removing a bot"), ...await removeBot("removing a morphed bot", SCRIPT.MORPH)];
  await puke(SCRIPT.ANSWER, ANSWER.REMOVE);
  faults.push(...await removeBot("removing a bot whose handler removes its body"));
  await puke(SCRIPT.ANSWER, ANSWER.NONE);
  const before = await clock();
  await cap.waitTics(c, 10);
  const after = await clock();
  if (!(after > before)) faults.push(`a script without an activator stopped as that bot left (${before}, then ${after})`);
  faults.push(...leaveFaults("spectating", await leave(0, "spectate"), 0, "leave disconnect", { ...NOBODY, why: WHY.SPECTATE }));
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: bots, one morphed and one whose handler removed its body, and the player going to spectate fired one event each with the whole inventory`, failed: 0 };
}

runScenarioIfMain(import.meta.url, () => ({ name: "playerleaving", wad: buildLeavingPk3(), maps: ["MAP01"], sides: [{ name: "vk" }], judgeLaunch }), compareEachLaunch);
