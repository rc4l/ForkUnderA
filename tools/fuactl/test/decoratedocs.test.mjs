import { test } from "node:test";
import assert from "node:assert/strict";
import { fencedBlocks } from "../src/docexamples.mjs";
import { decorateExamples, allDecorateExamples, decorateExampleFaults, decorateLump, lumpExamples, allLumpExamples, sideLumps } from "../src/decoratedocs.mjs";
import { buildDocsPk3, summonAll, missingOnClient, judgeWith, compareDocs } from "../scenarios/decoratedocs.mjs";

const PAGE = ["intro", "```", "A_Foo(int x)", "```", "```", "// a sample", "actor One", "{", "}", "ACTOR Two.Dot : One replaces Imp", "{", "}", "```",
  "```bcs", "actor Hidden", "```", "```", "  actor Three", "```"].join("\r\n");

test("plain fences are read and other languages' blocks skipped whole", () => {
  assert.deepEqual(fencedBlocks(PAGE, "```").map((b) => b.start), [2, 5, 17]);
  assert.deepEqual(fencedBlocks(PAGE, "```bcs").map((b) => b.code), ["actor Hidden\n"]);
});

test("a page's samples are the plain blocks that define actors, with their classes in order", () => {
  const [a, b] = decorateExamples(PAGE, "p.md");
  assert.deepEqual([a.page, a.line, a.classes], ["p.md", 5, ["One", "Two.Dot"]]);
  assert.deepEqual([b.line, b.classes], [17, ["Three"]]);
  assert.equal(decorateExamples(PAGE).length, 2);
  assert.equal(decorateLump([a, b]), `// p.md:5\n${a.code}\n// p.md:17\n${b.code}`);
});

test("a class two samples define is a fault, in any case", () => {
  const ex = decorateExamples(PAGE, "p.md");
  assert.deepEqual(decorateExampleFaults(ex), []);
  assert.deepEqual(decorateExampleFaults([...ex, { page: "q.md", line: 3, classes: ["ONE"] }]), ["q.md:3: class ONE is also defined at p.md:5"]);
});

test("every sample in docs/modding/decorate defines its classes once", () => {
  const examples = allDecorateExamples();
  assert.ok(examples.length > 0);
  assert.deepEqual(decorateExampleFaults(examples), []);
  assert.deepEqual(allDecorateExamples("d", () => PAGE, () => ["b.md", "a.md", "x.txt"]).map((e) => e.page), ["a.md", "a.md", "b.md", "b.md"]);
});

test("a summon the console refuses is a fault", async () => {
  const said = [];
  const exec = async (text) => { said.push(text); return text.endsWith("Bad") ? "Unknown actor\nUnknown class 'Bad'" : ""; };
  assert.deepEqual(await summonAll(["Good", "Bad"], exec), ["summon Bad: Unknown class 'Bad'"]);
  assert.deepEqual(said, ["summon Good", "summon Bad"]);
});

test("a client lacks only the sample classes the server held on both reads", () => {
  const rows = (...cs) => cs.map((c) => ({ c }));
  assert.deepEqual(missingOnClient(rows("One", "Two", "Three", "DoomImp"), rows("one"), rows("One", "Two", "DoomImp"), ["One", "Two", "Three"]), ["two"]);
  assert.deepEqual(missingOnClient(rows("One"), rows("One"), rows("One"), ["One"]), []);
});

const EXAMPLES = decorateExamples(PAGE, "p.md");

test("offline, every class is summoned with the player a god nobody targets", async () => {
  const said = [];
  const { judgeLaunch } = judgeWith(EXAMPLES, { waitTics: async () => {}, execOn: () => async (t) => { said.push(t); return ""; } });
  const r = await judgeLaunch({}, {}, "MAP01 vk");
  assert.deepEqual([r.failed, r.line], [0, "PASS MAP01 vk: 2 samples load and their 3 classes summon"]);
  assert.deepEqual(said, ["god", "notarget", "summon One", "summon Two.Dot", "summon Three"]);
});

test("online, the player summons and each client must hold what the server does", async () => {
  const server = { c: "s" }, player = { c: "p", role: "player", slot: 0 }, observer = { c: "o", role: "observer", slot: 1 };
  const said = [];
  const rows = async (c) => (c === "o" ? [{ c: "One" }] : [{ c: "One" }, { c: "Three" }]);
  const { judgeNetplay } = judgeWith(EXAMPLES, { waitTics: async () => {}, execOn: (c) => async (t) => { said.push(`${c}:${t}`); return ""; }, rows });
  const r = await judgeNetplay({ server, clients: [player, observer] }, "MAP01 lan");
  assert.equal(r.failed, 1);
  assert.match(r.line, /^FAIL MAP01 lan: .* lacks three$/);
  assert.deepEqual(said.slice(0, 3), ["p:god", "p:notarget", "p:summon One"]);
});

test("the pk3 holds the map and the lump, and a doubled class fails before any launch", async () => {
  assert.ok(buildDocsPk3(EXAMPLES).length > 0);
  const doubled = [...EXAMPLES, { ...EXAMPLES[0], page: "q.md" }];
  const r = await compareDocs({}, { examples: doubled, compare: async () => assert.fail("launched") });
  assert.deepEqual([r.failed, r.lines[0]], [2, "FAIL q.md:5: class One is also defined at p.md:5"]);
  let got;
  await compareDocs({ name: "x" }, { examples: EXAMPLES, compare: async (o) => { got = o; return { lines: [], failed: 0 }; } });
  assert.deepEqual([got.name, typeof got.judgeLaunch, typeof got.judgeNetplay, Buffer.isBuffer(got.wad) || got.wad instanceof Uint8Array], ["x", "function", "function", true]);
});

const LUMPS = ["```", "// CVARINFO", "user int far = 512;", "```", "```", "// not a lump", "actor Four", "```", "```", "// SNDINFO", "x/y DSPISTOL", "```",
  "```", "//CVARINFO", "server int near = 64;", "```"].join("\n");

test("a block opening with a lump's name is that lump's sample, and the pk3 packs each lump once with its samples joined", () => {
  const found = lumpExamples(LUMPS, "p.md");
  assert.deepEqual(found.map((e) => [e.lump, e.line]), [["CVARINFO", 1], ["SNDINFO", 9], ["CVARINFO", 13]]);
  assert.deepEqual(decorateExamples(LUMPS).map((e) => e.classes), [["Four"]]);
  assert.deepEqual(sideLumps(found), [
    { name: "cvarinfo.txt", data: "// CVARINFO\nuser int far = 512;\n\n//CVARINFO\nserver int near = 64;\n\n" },
    { name: "sndinfo.txt", data: "// SNDINFO\nx/y DSPISTOL\n\n" },
  ]);
  const files = { "b.md": LUMPS, "a.txt": "```\n// CVARINFO\n```" };
  assert.deepEqual(allLumpExamples("d", (f) => files[f.slice(2)], () => Object.keys(files)).map((e) => e.page), ["b.md", "b.md", "b.md"]);
  const pk3 = buildDocsPk3(EXAMPLES, found).toString("latin1");
  assert.ok(pk3.includes("cvarinfo.txt") && pk3.includes("sndinfo.txt"));
});
