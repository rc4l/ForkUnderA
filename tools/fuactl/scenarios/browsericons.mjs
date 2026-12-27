// [Doruk-Aksoy] A server's row and the JOIN button drawn from a FUABROWS lump's pictures (features/menu-style): exit 0 when a password-protected server on the LAN is listed
// with its lock, player and ping icons over the selected row's picture, and JOIN takes the lump's picture and words.
//
// usage:  node scenarios/browsericons.mjs
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { clientLaunch } from "../src/netplay.mjs";
import { launchInstance } from "../src/launch.mjs";
import { attach } from "../src/session.mjs";
import { readMenu, clickLabel } from "../src/ui.mjs";
import { countMatching } from "./headerpictures.mjs";
import { framed, near, buildBrowserPicturesWad } from "./browserpictures.mjs";
import { tempDir } from "../src/tempdir.mjs";
import * as cap from "../src/capture.mjs";

export const HOSTNAME = "FUA icons";
export const WORDS = "Enter";
export const COLOURS = { lock: [255, 0, 0], players: [0, 255, 0], ping: [255, 255, 0], row: [0, 0, 200], join: [160, 0, 160] };
export const PICTURES = Object.fromEntries(Object.entries(COLOURS).map(([k, rgb]) => [`ZX${k.toUpperCase()}`, framed(10, 10, 0, rgb)]));

// [Doruk-Aksoy] Every ping range takes one icon, since the test server's ping is not the point.
export const STYLE = [
  "icon { locked ZXLOCK players ZXPLAYERS pinggood ZXPING pingfair ZXPING pingpoor ZXPING pingunknown ZXPING }",
  "row { selected picture ZXROW border 2 }",
  "button join { picture ZXJOIN border 2 }",
  `label { join "${WORDS}" }`,
].join("\n");

export const MIN_PIXELS = 60;

export function judgeBrowserIconsFrom(label, { texts, counts }) {
  const faults = [];
  if (!texts.some((t) => t.text.trim() === HOSTNAME)) faults.push(`"${HOSTNAME}" is not listed`);
  if (!texts.some((t) => t.text.trim() === WORDS)) faults.push(`no "${WORDS}" button`);
  for (const [name, n] of Object.entries(counts)) if (n < MIN_PIXELS) faults.push(`the ${name} picture drew ${n} pixels`);
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `the row drew its ${Object.entries(counts).map(([k, n]) => `${k} ${n}`).join(", ")} pixels, and the button says "${WORDS}"`}`, failed: faults.length ? 1 : 0 };
}

export async function judgeNetplay(set, label) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { decodePNG } = await import("../src/pngcore.mjs");

  const client = { inst: null, c: null, role: "player", lag: 0, loss: 0, jitter: 0, player: -1 };
  set.clients.push(client);
  client.inst = await launchInstance(clientLaunch(set, 0, { via: "lan" }));
  const c = client.c = await attach(client.inst);

  const address = `127.0.0.1:${set.gamePort}`;
  for (let i = 0; i < 80 && !((await c.rpc("browser.list", {}))?.servers || []).some((s) => s.address === address && s.name); i++) await cap.sleep(250);

  await cap.exec(c, "openmenu fua_PlayOnline", { quietMs: 600 });
  for (const text of ["MULTIPLAYER", "PRIVATE", HOSTNAME]) {
    await clickLabel(c, text).catch(() => {});
    await cap.sleep(400);
  }
  const { texts } = await readMenu(c);
  const shot = await captureVulkan(c, path.join(tempDir("browsericons-"), "menu.png"));
  if (!shot) return { line: `FAIL ${label}: no frame captured`, failed: 1 };

  const img = decodePNG(shot);
  return judgeBrowserIconsFrom(label, { texts, counts: Object.fromEntries(Object.entries(COLOURS).map(([k, rgb]) => [k, countMatching(img, near(rgb), img.h)])) });
}

export const CONFIGS = [{ name: "lan", players: 0, broadcast: true, serverCvars: { sv_hostname: HOSTNAME, sv_password: "zx", sv_forcepassword: 1 } }];

runScenarioIfMain(import.meta.url, () => ({ name: "browsericons", wad: buildBrowserPicturesWad(STYLE, PICTURES), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
