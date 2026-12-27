// [Doruk-Aksoy] The docs' sample packs for the online menu and the tab bar (docs/modding/lumps/samples): exit 0 when each download lists a LAN server with its own pictures and its lumps report nothing.
//
// usage:  node scenarios/menusamples.mjs
import fs from "node:fs";
import path from "node:path";
import { runScenarioIfMain, compareNetplay } from "../src/template.mjs";
import { readEngineLog } from "../src/netplay.mjs";
import { SITE } from "../src/docsite.mjs";
import { SAMPLES, packPath } from "../src/samplepacks.mjs";
import { openLanBrowser } from "./browsericons.mjs";
import { tempDir } from "../src/tempdir.mjs";

export const NAMES = ["skull", "workshop", "console"];
export const HOSTNAME = "FUA sample";

// [Doruk-Aksoy] The pictures every sample's lump names once at the top and the menu always draws.
export function expectedPictures(lump) {
  return ["backdrop", "title"].map((key) => lump.match(new RegExp(`^${key} "(\\w+)"`, "m"))[1]);
}

export function judgeMenuSampleFrom(label, { lump, name, texts, images, log }) {
  const faults = expectedPictures(lump).filter((p) => !images.some((i) => i.name.trim().toUpperCase() === p)).map((p) => `${p} is not drawn`);
  if (!texts.some((t) => t.text.trim() === name)) faults.push(`"${name}" is not listed`);
  faults.push(...log.split(/\r?\n/).filter((l) => /FUABROWS|FUAHEADR/.test(l)).map((l) => l.trim()));
  return { line: `${faults.length ? "FAIL" : "PASS"} ${label}: ${faults.length ? faults.join("; ") : `${expectedPictures(lump).join(" and ")} drawn around the listed server, nothing reported`}`, failed: faults.length ? 1 : 0 };
}

export async function judgeNetplay(set, label, { config }) {
  const { captureVulkan } = await import("../src/shot.mjs");
  const { c, name, texts, images } = await openLanBrowser(set, HOSTNAME, "PUBLIC");
  const shot = await captureVulkan(c, path.join(tempDir("menusamples-"), `${config.name}.png`));
  if (!shot) return { line: `FAIL ${label}: no frame captured`, failed: 1 };
  const lump = fs.readFileSync(path.join(SITE, SAMPLES, config.name, "fuabrows.txt"), "utf8");
  return judgeMenuSampleFrom(label, { lump, name, texts, images, log: readEngineLog(set.clients[0].inst) });
}

export const configs = () => NAMES.map((name) => ({ name, players: 0, broadcast: true, wad: fs.readFileSync(path.join(SITE, packPath(name))) }));

runScenarioIfMain(import.meta.url, () => ({ name: "menusamples", wad: configs()[0].wad, maps: ["MAP01"], configs: configs(), judgeNetplay }), compareNetplay);
