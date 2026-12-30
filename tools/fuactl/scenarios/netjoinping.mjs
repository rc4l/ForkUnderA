// [Kaori-Chani] A client's fake ping over its whole join: exit 0 when one with a ping takes the
// join's three round trips longer to come in than one without, where the connect and the level's
// authentication ran at none, as the dev-mode gate held the setting until the server's word.
//
// usage:  node scenarios/netjoinping.mjs
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { addClient, SNAP_SERVER_CVARS } from "../src/netplay.mjs";
import * as cap from "../src/capture.mjs";
import { buildWadDownloadWad } from "./waddownload.mjs";

// [Kaori-Chani] Under the 3 seconds after which a client asks again, so each stage is asked once.
export const PING = 1500;
// [Kaori-Chani] The connect, the authentication and the snapshot's request take a round trip each,
// where one alone was slowed.
export const MIN_TRIPS = 2.5;

// [Kaori-Chani] The fault from how long each joiner took from its connect to the level, in ms.
export function joinFaults(plain, pinged) {
  const trips = (pinged - plain) / PING;
  return (trips >= MIN_TRIPS) ? [] : [`a ping of ${PING} ms added ${trips.toFixed(1)} round trips `
    + `to the join (${Math.round(plain)} ms without it, ${Math.round(pinged)} with), not `
    + `${MIN_TRIPS}`];
}

// [Kaori-Chani] A client started offline that types connect, so its launch isn't in the time.
export async function joinMs(set, lag, { add = addClient, exec = cap.exec,
  waitInLevel = cap.waitInLevel, now = () => performance.now() } = {}) {
  let from = NaN, to = NaN;
  await add(set, { role: "latejoin", via: "console", lag }, {
    exec: (c, text, ...rest) => {
      if (text.startsWith("connect ")) from = now();
      return exec(c, text, ...rest);
    },
    waitInLevel: async (...args) => {
      const r = await waitInLevel(...args);
      to = now();
      return r;
    },
  });
  return to - from;
}

export async function judgeNetplay(set, label) {
  const plain = await joinMs(set, 0), pinged = await joinMs(set, PING);
  const faults = joinFaults(plain, pinged);
  return faults.length ? { line: `FAIL ${label}: ${faults.join("; ")}`, failed: 1 }
    : { line: `PASS ${label}: a ping of ${PING} ms added ${((pinged - plain) / PING).toFixed(1)} `
      + `round trips to the join`, failed: 0 };
}

export const CONFIGS = [{ name: "snap3", players: 0, serverCvars: SNAP_SERVER_CVARS }];

runScenarioIfMain(import.meta.url, () => ({ name: "netjoinping", wad: buildWadDownloadWad(),
  maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
