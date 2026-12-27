import { test } from "node:test";
import assert from "node:assert/strict";
import fs from "node:fs";
import path from "node:path";
import { samplesIn, samplePack, stalePacks, packPath, readSite, SAMPLES } from "../src/samplepacks.mjs";
import { SITE, listPages, runDocs, escapeHtml } from "../src/docsite.mjs";

const site = { "lumps/samples/a/fuabrows.txt": "corners 0\r\n", "lumps/samples/a/graphics/x.png": "\r\n\0", "lumps/other.html": "" };
const read = (files) => (p) => Buffer.from(files[p], "latin1");

test("a sample is a folder's files, and nothing else on the site", () => {
  assert.deepEqual([...samplesIn(Object.keys(site))], [["a", ["fuabrows.txt", "graphics/x.png"]]]);
});

test("text packs with one kind of line end, and pictures byte for byte", () => {
  const body = samplePack("a", ["graphics/x.png", "fuabrows.txt"], read(site)).toString("latin1");
  assert.ok(body.includes("fuabrows.txtcorners 0\nPK"));
  assert.ok(body.includes("graphics/x.png\r\n\0PK"));
});

test("a missing or older download is stale until it is what the folder makes", () => {
  const files = { ...site };
  const [[at, data]] = stalePacks(Object.keys(files), read(files));
  assert.equal(at, packPath("a"));
  files[at] = data.toString("latin1");
  assert.equal(stalePacks(Object.keys(files), read(files)).size, 0);
  files["lumps/samples/a/fuabrows.txt"] = "corners 50\n";
  assert.equal(stalePacks(Object.keys(files), read(files)).size, 1);
});

test("fuactl docs packs a sample on --write, and fails without it", () => {
  const files = { "index.html": '<article class="doc">\n<h1>Docs</h1>\n</article>', ...site };
  delete files["lumps/other.html"];
  const io = { list: () => Object.keys(files), read: (p) => files[p], readBytes: read(files), writeFile: (p, t) => { files[p] = Buffer.isBuffer(t) ? t.toString("latin1") : t; } };
  assert.match(runDocs({}, io).lines.join("\n"), /stale \(.*fua-menu-a\.pk3/);
  runDocs({ write: true }, io);
  assert.ok(files[packPath("a")]);
  assert.doesNotMatch(runDocs({}, io).lines.join("\n"), /stale/);
});

const onDisk = samplesIn(listPages());
const page = fs.readFileSync(path.join(SITE, "lumps/Online_menu_samples.html"), "utf8").replace(/\r\n/g, "\n");

test("the page shows each sample's lumps as they are, its picture, its download and every graphic", () => {
  assert.ok(onDisk.size >= 3);
  for (const [name, inside] of onDisk) {
    assert.ok(page.includes(`href="samples/fua-menu-${name}.pk3"`), name);
    assert.ok(page.includes(`src="images/online-menu-${name}.png"`), name);
    for (const f of inside) {
      if (f.endsWith(".txt")) assert.ok(page.includes(`<pre><code>${escapeHtml(readSite(SITE)(`${SAMPLES}/${name}/${f}`).toString("utf8").replace(/\r\n/g, "\n"))}</code></pre>`), `${name}/${f}`);
      else assert.ok(page.includes(`src="samples/${name}/${f}"`), `${name}/${f}`);
    }
  }
});

test("every graphic a sample ships is used by its lumps under a name a lump can have", () => {
  for (const [name, inside] of onDisk) {
    const lumps = inside.filter((f) => f.endsWith(".txt")).map((f) => readSite(SITE)(`${SAMPLES}/${name}/${f}`).toString("utf8")).join("\n");
    for (const f of inside.filter((g) => g.endsWith(".png"))) {
      const lump = path.basename(f, ".png").toUpperCase();
      assert.ok(lump.length <= 8 && lumps.includes(`"${lump}"`), `${name}/${f}`);
    }
  }
});
