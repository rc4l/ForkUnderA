import { test } from "node:test";
import assert from "node:assert/strict";
import { PARTICLES, BURST, STRINGS, buildScript, burstScript, buildParticlesPk3, judgeParticles, particleColumn, rowShowing, judgeParticlePicture, UZDOOM_CHAIN } from "../scenarios/acsparticles.mjs";
import { FAR_COLOR, FAR_SCRIPT, PER_TIC, READ_AFTER, buildNetParticlesPk3, judgeNetplay } from "../scenarios/netacsparticles.mjs";
import { ACSF, PCD } from "../src/acs.mjs";

// [Doruk-Aksoy] A live particle's row as world.particles lists it, `k` tics after it spawned.
function row(p, k = 3) {
  const w = p.want, life = w.lifetime ?? 255;
  return { color: p.color, ttl: life - k, alpha: Math.min(1, w.alpha - k * w.fadestep), fadestep: w.fadestep, size: w.size + k * w.sizestep, sizestep: w.sizestep,
    bright: w.bright, x: w.x ?? 0, y: w.y ?? 0, z: w.z ?? 0 };
}
const live = () => PARTICLES.filter((p) => !p.gone).map((p) => row(p));
const burst = (n) => Array.from({ length: n }, () => ({ color: BURST.color, ttl: 250, alpha: 1, fadestep: 0, size: 2, sizestep: 0, bright: 1 }));

test("script 1 calls SpawnParticle once a particle, script 2 a hundred times in a loop, and the pk3 holds both", () => {
  const words = buildScript();
  assert.equal(words.filter((w, i) => w === ACSF.SpawnParticle && words[i - 2] === PCD.CALLFUNC).length, PARTICLES.length);
  assert.ok(burstScript(0).includes(BURST.count));
  assert.deepEqual(STRINGS, ["particles", "burst", "far"]);
  assert.ok(buildParticlesPk3().toString("latin1").includes("maps/MAP01.wad"));
  assert.match(UZDOOM_CHAIN, /gl_particles_style 1;puke 1;wait 5;screenshot/);
  // [Doruk-Aksoy] UZDoom's swap, as the scenario expects it: red's end size 0 never fades, blue's fade step 255 grows it, green's end size 3 ends it.
  assert.deepEqual(PARTICLES.map((p) => [p.name, p.args.length]), [["red", 16], ["blue", 16], ["green", 16], ["yellow", 1], ["magenta", 16]]);
  assert.equal(PARTICLES.find((p) => p.name === "blue").want.sizestep, 1);
});

test("each particle's state is judged against the tics it has thought, the ended ones and the burst counted", () => {
  assert.deepEqual(judgeParticles([...live(), ...burst(BURST.count)]), []);
  assert.deepEqual(judgeParticles([...live(), ...burst(64)], { burst: 64 }), []);
  assert.match(judgeParticles([...live(), ...burst(64)]).join(), /64 burst particles, not 100/);
  const rows = [...live(), ...burst(BURST.count)];
  rows[0] = { ...rows[0], size: 10 };
  assert.match(judgeParticles(rows).join(), /red particle is at alpha 1 and size 10 after 3 tics, not 1 and 64/);
  rows[0] = { ...live()[0], sizestep: 0.5 };
  assert.match(judgeParticles(rows).join(), /red particle steps by fade 0 and size 0.5/);
  assert.match(judgeParticles([...live(), { color: 0x00ff00 }, ...burst(BURST.count)]).join(), /green particle is still there/);
  assert.match(judgeParticles([live()[0], ...burst(BURST.count)]).join(), /0 blue particles, not 1/);
  const yellow = live().map((r) => (r.color === 0xffff00 ? { ...r, x: 5, bright: 1 } : r));
  assert.match(judgeParticles([...yellow, ...burst(BURST.count)]).join(), /yellow particle's fullbright is 1.*yellow particle is at 5,0,0/);
  assert.deepEqual(judgeParticles([], { present: false }), []);
  assert.match(judgeParticles(live(), { present: false }).join(), /holds 3 particles, where a server draws none/);
});

test("a picture shows each particle somewhere down its column, and the ended one nowhere", () => {
  assert.equal(particleColumn(0, 1024, 640), 512);
  assert.equal(particleColumn(-96, 1024, 640), 352);
  const w = 200, h = 100;
  const img = { w, h, channels: 3, colorType: 2, data: Buffer.alloc(w * h * 3) };
  const paint = (x, y, [r, g, b]) => { for (let dy = -3; dy <= 3; dy++) for (let dx = -3; dx <= 3; dx++) img.data.set([r, g, b], ((y + dy) * w + x + dx) * 3); };
  paint(particleColumn(-96, w, h), 30, [255, 0, 0]);
  paint(particleColumn(0, w, h), 60, [0, 0, 255]);
  assert.equal(rowShowing(img, particleColumn(0, w, h), [0, 0, 255]) > 50, true);
  assert.equal(rowShowing(img, particleColumn(0, w, h), [0, 255, 0]), -1);
  assert.deepEqual(judgeParticlePicture(img), []);
  paint(particleColumn(96, w, h), 40, [0, 255, 0]);
  assert.match(judgeParticlePicture(img).join(), /green particle shows at/);
  const blank = { w, h, channels: 3, colorType: 2, data: Buffer.alloc(w * h * 3) };
  assert.match(judgeParticlePicture(blank).join(), /red particle shows nowhere.*blue particle shows nowhere/);
});

test("the netgame: the server holds none, each client every near particle, not the far one, and the cap's share of the burst", async () => {
  assert.ok(FAR_SCRIPT.includes(FAR_COLOR));
  assert.ok(buildNetParticlesPk3().toString("latin1").includes("maps/MAP01.wad"));
  assert.ok(READ_AFTER < 35);
  // [Doruk-Aksoy] Each client's list before the burst and after it.
  const member = (role, before, after = before) => {
    let reads = 0;
    return { role, c: { rpc: async () => ({ particles: reads++ ? after : before }) } };
  };
  const sent = [];
  const deps = { exec: async (c, t) => { sent.push(t); return t === "puke 1" ? "particles" : ""; }, waitTics: async () => {} };
  const good = (m) => member(m, live(), [...live(), ...burst(PER_TIC)]);
  const r = await judgeNetplay({ server: member("server", []), clients: [good("player"), good("observer")] }, "MAP01 lan", {}, deps);
  assert.equal(r.failed, 0, r.line);
  assert.deepEqual(sent, ["puke 1", "puke 3;puke 2"]);
  const bad = await judgeNetplay({ server: member("server", live()), clients: [member("player", live(), [...burst(PER_TIC), { color: FAR_COLOR }]), member("observer", [], burst(BURST.count))] },
    "MAP01 lan", {}, { ...deps, exec: async () => "" });
  assert.match(bad.line, /the server: script 1 never logged/);
  assert.match(bad.line, /the server: it holds 3 particles/);
  assert.match(bad.line, /the player's client: the far particle reached it/);
  assert.match(bad.line, /the observer's client: 0 red particles/);
  assert.match(bad.line, /the observer's client: 100 burst particles, not the 64 the cap lets through/);
});
