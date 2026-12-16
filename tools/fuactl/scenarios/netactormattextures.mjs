// [Doruk-Aksoy] hwactormattextures.mjs's room hosted: exit 0 when a client, given each material by the server's fua_SetActorMaterial, draws the textured material's art as the pattern drawn alone, and the actors the server left alone as before.
//
// usage:  node scenarios/netactormattextures.mjs [port]
import os from "node:os";
import path from "node:path";
import { runScenarioIfMain, compareNetplay, boxWithin } from "../src/template.mjs";
import { decodePNG, boxDiff } from "../src/pngcore.mjs";
import { captureVulkan } from "../src/shot.mjs";
import * as cap from "../src/capture.mjs";
import { buildHwActorMatTexturesPk3, BOXES } from "./hwactormattextures.mjs";

// [Doruk-Aksoy] Each step's server puke (none for the first), as hwactormattextures' steps run them.
export const NET_STEPS = [{ name: "plain", puke: null }, { name: "ref", puke: 1 }, { name: "tex", puke: 2 }];

// [Doruk-Aksoy] The checks over a client's pictures, each failing past its limit or without its pictures.
export function judgeClientPictures(label, frames, boxes = BOXES.MAP01) {
  const lines = [];
  let failed = 0;
  for (const [name, { box, pair, ceiling, floor }] of Object.entries(boxes)) {
    const [a, b] = pair.map((s) => frames[s]);
    if (!a || !b) { lines.push(`FAIL ${label} ${name}: no capture ${pair.join(" or ")}`); failed++; continue; }
    const d = boxDiff(a, b, box);
    const ok = boxWithin(d, { ceiling, floor });
    if (!ok) failed++;
    lines.push(`${ok ? "PASS" : "FAIL"} ${label} ${name}: mean|d| ${d.toFixed(2)} ${floor === undefined ? `ceiling ${ceiling}` : `floor ${floor}`}`);
  }
  return { lines, failed };
}

// [Doruk-Aksoy] fua_actormaterials' lines, sorted, each an actor's material and uniform values.
export const materialLines = (text) => String(text || "").split(/\r?\n/).filter((l) => l.startsWith("fua_actormaterials: tid=")).map((l) => l.trim()).sort();

// [Doruk-Aksoy] How many fua_Material blocks GLDEFS declares, which a server's read past the Texture lines must find.
export const DECLARED = 3;

async function judgeNetplay(set, label) {
  const sc = set.server.c;
  const player = set.clients.find((c) => c.role === "player");
  const lines = [];
  let failed = 0;
  // [Doruk-Aksoy] The server reads the blocks again as a dedicated one does, Texture lines and all.
  const declared = Number((/(\d+) declared/.exec(await cap.exec(sc, "fua_actormaterials_reread")) || [])[1]);
  if (declared !== DECLARED) { lines.push(`FAIL ${label}: the server read ${declared} fua_Material declarations as a dedicated one does, not ${DECLARED}`); failed++; }
  await cap.exec(player.c, "crosshair 0; r_drawplayersprites 0; show_messages 0", { quietMs: 200 });
  await cap.waitTics(sc, 35);
  const dir = path.join(os.tmpdir(), `netactormattextures-${label.replace(/\W+/g, "-")}`);
  const frames = {};
  for (const step of NET_STEPS) {
    if (step.puke !== null) await cap.exec(sc, `puke ${step.puke}`);
    await cap.waitTics(sc, 35);
    const file = await captureVulkan(player.c, `${dir}-${step.name}.png`);
    frames[step.name] = file ? decodePNG(file) : null;
  }
  const pictures = judgeClientPictures(label, frames);
  lines.push(...pictures.lines);
  failed += pictures.failed;
  // [Doruk-Aksoy] And the client holds each actor's material and uniforms as the server does.
  const [server, client] = await Promise.all([sc, player.c].map(async (c) => materialLines(await cap.exec(c, "fua_actormaterials", { quietMs: 300 }))));
  const same = server.length > 0 && server.join("\n") === client.join("\n");
  if (!same) failed++;
  lines.push(`${same ? "PASS" : "FAIL"} ${label} tables: server ${JSON.stringify(server)}, client ${JSON.stringify(client)}`);
  return { lines, failed };
}

// [Doruk-Aksoy] On loopback, the server reading GLDEFS as a dedicated one does, and at 100 ms of ping.
export const CONFIGS = [{ name: "lan", players: 1 }, { name: "ping100", players: 1, lag: "100" }];

runScenarioIfMain(import.meta.url, () => ({ name: "netactormattextures", wad: buildHwActorMatTexturesPk3(), maps: ["MAP01"], configs: CONFIGS, judgeNetplay }), compareNetplay);
