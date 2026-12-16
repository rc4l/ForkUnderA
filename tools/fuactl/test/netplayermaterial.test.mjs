// [Doruk-Aksoy] The remote player material template: its scripts are the ENTER one and CLIENTSIDE ones a client may puke, and the judge reads each picture's body as the colour its step gives.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3 } from "../src/udmf.mjs";
import { SCRIPT, SCRIPTF } from "../src/acs.mjs";
import { buildNetPlayerMaterialPk3, SCRIPTS, STRINGS, NET_STEPS, judgePlayerMaterial, CONFIGS } from "../scenarios/netplayermaterial.mjs";

// [Doruk-Aksoy] A 10x10 picture of one colour, as decodePNG gives one.
const flat = (rgb) => ({ w: 10, h: 10, channels: 3, data: Buffer.from(Array.from({ length: 100 }, () => rgb).flat()) });
const BOX = [0, 0, 1, 1];
const PLAIN = [60, 70, 45];
const good = () => ({ plain: flat(PLAIN), red: flat([255, 0, 0]), green: flat([0, 255, 0]), none: flat(PLAIN) });

test("the pk3 holds the map and both shaders, and every material a script names is declared", () => {
  const names = readPk3(buildNetPlayerMaterialPk3()).map((f) => f.name);
  for (const n of ["maps/MAP01.wad", "gldefs.txt", "shaders/glow.fp", "shaders/red.fp"]) assert.ok(names.includes(n), n);
  assert.deepEqual(STRINGS.filter((s) => s.startsWith("zx")), ["zxred", "zxglow"]);
});

test("the server's ENTER script gives the tid and each step's script is one a client runs itself", () => {
  assert.equal(SCRIPTS[0].type, SCRIPT.ENTER);
  for (const step of NET_STEPS.filter((s) => s.puke !== null)) {
    const script = SCRIPTS.find((s) => s.number === step.puke);
    assert.equal(script.flags, SCRIPTF.NET | SCRIPTF.CLIENTSIDE, step.name);
  }
  assert.ok(CONFIGS.every((c) => c.players === 2 && c.serverCvars.fua_snap === 1));
  assert.ok(CONFIGS.some((c) => c.serverCvars.fua_snap_nolegacy === 3));
});

test("pictures where the body takes each colour and goes back pass", () => {
  assert.equal(judgePlayerMaterial("t", good(), BOX).failed, 0);
});

test("a body the material never reached fails red and green", () => {
  const frames = { ...good(), red: flat(PLAIN), green: flat(PLAIN) };
  const { lines, failed } = judgePlayerMaterial("t", frames, BOX);
  assert.equal(failed, 2);
  assert.ok(lines.some((l) => l.startsWith("FAIL t red")) && lines.some((l) => l.startsWith("FAIL t green")));
});

test("a body left red after none, or red before any script, fails", () => {
  assert.equal(judgePlayerMaterial("t", { ...good(), none: flat([255, 0, 0]) }, BOX).failed, 1);
  assert.equal(judgePlayerMaterial("t", { ...good(), plain: flat([255, 0, 0]) }, BOX).failed, 2);
});

test("a missing picture fails without judging the rest", () => {
  const { lines, failed } = judgePlayerMaterial("t", { ...good(), green: null }, BOX);
  assert.equal(failed, 1);
  assert.match(lines[0], /green: no capture/);
});
