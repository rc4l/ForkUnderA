// [MGOOOOOO] How the volume of a death cry and the starts of a watched player's are read from a client's channels, and the maps of those and of the netgames beside them.
import test from "node:test";
import assert from "node:assert/strict";
import { readPk3, readWad } from "../src/udmf.mjs";
import { atLevel3 } from "../src/netplay.mjs";
import { volumesOf, buildDeathPk3, CONFIGS as DEATH } from "../scenarios/playerdeathvolume.mjs";
import { buildLoopPk3, CONFIGS as LOOP } from "../scenarios/netownloop.mjs";
import { buildTeamPk3, CONFIGS as TEAMS } from "../scenarios/netlmsview.mjs";
import { startsIn } from "../scenarios/netplayercries.mjs";

const line = (name, { flags = "0x1", volume = "1.00", at = 100 } = {}) => `${name} at (1.00000, 0.00000, 2.00000), channel 2, flags ${flags}, volume ${volume}, gain 0.5000, pitch 128, rate 1.000, sample ${at}\n`;
const reads = (...texts) => texts.map((t) => `${t}${t ? 1 : 0} sounds playing\n`).join("");

test("a sound's volume is read for each copy of it and no other", () => {
  assert.deepEqual(volumesOf(line("zx/quiet", { volume: "0.30" }) + line("zx/loud", { volume: "1.50" }) + line("zx/quiet"), "zx/quiet"), [0.3, 1]);
  assert.deepEqual(volumesOf("0 sounds playing\n", "zx/quiet"), []);
});

test("a sound that plays on began once, one ended and still listed too", () => {
  assert.equal(startsIn(reads("", line("zx/dive", { at: 0 }), line("zx/dive", { at: 300 }), line("zx/dive", { at: 300 }), line("zx/dive", { at: 900 }), line("zx/dive", { at: 0 }), ""), "zx/dive"), 1);
  assert.equal(startsIn(reads("", line("zx/other")), "zx/dive"), 0);
});

test("a sound began again from an earlier sample, by the server's word, or after it was gone", () => {
  assert.equal(startsIn(reads(line("zx/dive", { at: 400 }), line("zx/dive", { at: 0 }), line("zx/dive", { at: 150 })), "zx/dive"), 2);
  assert.equal(startsIn(reads(line("zx/dive", { at: 200 }), line("zx/dive", { flags: "0x200001", at: 0 }), line("zx/dive", { flags: "0x200001", at: 300 })), "zx/dive"), 2);
  assert.equal(startsIn(reads(line("zx/dive", { at: 200 }), "", line("zx/dive", { at: 300 })), "zx/dive"), 2);
});

for (const [name, build, configs] of [["playerdeathvolume", buildDeathPk3, DEATH], ["netownloop", buildLoopPk3, LOOP], ["netlmsview in teams", buildTeamPk3, TEAMS]]) {
  test(`${name} builds its map and plays the default netcode`, () => {
    const map = readPk3(build()).find((e) => /^maps\/map01\.wad$/i.test(e.name)).data;
    assert.ok(readWad(map).some((l) => l.name === "BEHAVIOR" && l.data.length > 0));
    assert.ok(configs.some(atLevel3));
  });
}
