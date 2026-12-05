import { test } from "node:test";
import assert from "node:assert/strict";
import { decode, escapeHtml, plainText, articleOf, headings, idsOf, searchSections, resolveHref, navGroups, linkProblems, pageHtml, listPages, buildSite, runDocs }
  from "../src/docsite.mjs";

const art = (body) => `<!doctype html><p>frame</p><article class="doc">\n${body}</article>\n<footer>x</footer>`;

const INDEX = `<h1 id="ref">Reference</h1>
<p>Intro &amp; more.</p>
<h2 id="categories">Categories</h2>
<h3 id="acs">ACS</h3>
<ul class="cards"><li><a href="acs/Two.html">Two</a> b</li><li><a href="acs/One.html#use">One</a> a</li><li><a href="acs/Two.html">again</a></li></ul>
<h3 id="none">Nothing yet</h3>
<p><a href="https://example.com/">out</a></p>
`;
const ONE = `<h1 id="one">One &lt;thing&gt;</h1>
<p>Lead.</p>
<h2 id="use">Use <code>it</code></h2>
<p>Some <strong>text</strong>.<!-- example
x --></p>
<h3 id="deep">Deep</h3>
<p>More, see <a href="Two.html#top">two</a> and <a href="../index.html">home</a>.</p>
<h4>Small</h4>
`;
const TWO = `<h1 id="top">Two</h1>
<p>Only text.</p>
`;
const FILES = { "index.html": art(INDEX), "acs/One.html": art(ONE), "acs/Two.html": art(TWO), "acs/fua.acs": "x", "assets/style.css": "", "Lone.html": art("<h1>Lone</h1>\n") };
const read = (p) => FILES[p];

test("text helpers decode, escape and flatten HTML", () => {
  assert.equal(decode("&lt;a&gt; &amp; &quot;b&quot; &#39;c&#39; &#x41;&#66; &nbsp;&bogus;"), "<a> & \"b\" 'c' AB  &bogus;");
  assert.equal(escapeHtml('<a href="x">&</a>'), "&lt;a href=&quot;x&quot;&gt;&amp;&lt;/a&gt;");
  assert.equal(plainText("<p>a <b>b</b>\n<!-- hidden --> &amp;  c</p>"), "a b & c");
});

test("a page's article is what sits inside <article class=\"doc\">, or null", () => {
  assert.equal(articleOf(art("<p>x</p>\n")), "<p>x</p>\n");
  assert.equal(articleOf("<p>no article</p>"), null);
  assert.equal(articleOf('</article><article class="doc">'), null);
});

test("headings come with their level, id and text, and ids are every id of the page", () => {
  assert.deepEqual(headings(ONE), [{ level: 1, id: "one", text: "One <thing>" }, { level: 2, id: "use", text: "Use it" }, { level: 3, id: "deep", text: "Deep" },
    { level: 4, id: null, text: "Small" }]);
  assert.deepEqual([...idsOf(ONE)], ["one", "use", "deep"]);
});

test("search sections cut a page at each h2 and h3 with an id, the lead without its title", () => {
  assert.deepEqual(searchSections(ONE), [{ h: "", a: "", x: "Lead." }, { h: "Use it", a: "use", x: "Some text." }, { h: "Deep", a: "deep", x: "More, see two and home. Small" }]);
  assert.deepEqual(searchSections("<h1>T</h1>"), []);
});

test("links resolve against the page's folder, schemes and protocol-relative links aside", () => {
  assert.deepEqual(resolveHref("acs/One.html", "Two.html#top"), { file: "acs/Two.html", frag: "top" });
  assert.deepEqual(resolveHref("acs/One.html", "#use"), { file: "acs/One.html", frag: "use" });
  assert.deepEqual(resolveHref("acs/One.html", "../../README.md"), { outside: true, file: "../README.md", frag: "" });
  assert.equal(resolveHref("index.html", "https://x/"), null);
  assert.equal(resolveHref("index.html", "mailto:a@b"), null);
  assert.equal(resolveHref("index.html", "//cdn/x.js"), null);
});

test("the sidebar is Start, one group per h3 with the pages it links in order, then Other", () => {
  const groups = navGroups(INDEX, ["index.html", "acs/One.html", "acs/Two.html", "Lone.html"]);
  assert.deepEqual(groups, [{ title: "Start", pages: ["index.html"] }, { title: "ACS", pages: ["acs/Two.html", "acs/One.html"] }, { title: "Other", pages: ["Lone.html"] }]);
  assert.deepEqual(navGroups(INDEX, ["index.html", "acs/One.html", "acs/Two.html"]).map((g) => g.title), ["Start", "ACS"]);
});

test("link problems: leaving the site, a missing page or anchor, and an h2 or h3 without an id", () => {
  const articles = new Map([["index.html", INDEX], ["acs/One.html", ONE + '<a href="Nope.html">x</a><a href="Two.html#gone">y</a><a href="../../x.md">z</a><img src="fua.acs"><h2>Bare</h2>']]);
  assert.deepEqual(linkProblems(articles, new Set(["acs/fua.acs"])), [
    "index.html: acs/Two.html names no page or file",
    "index.html: acs/Two.html names no page or file",
    "acs/One.html: Two.html#top names no page or file",
    "acs/One.html: Nope.html names no page or file",
    "acs/One.html: Two.html#gone names no page or file",
    "acs/One.html: ../../x.md leaves docs/modding; link to GitHub instead",
    "acs/One.html: heading \"Bare\" has no id",
  ]);
  articles.set("acs/Two.html", TWO);
  assert.deepEqual(linkProblems(articles, new Set()).filter((p) => p.includes("anchor")), ["acs/One.html: Two.html#gone names no anchor in acs/Two.html"]);
});

test("a page's frame links everything relative to its folder and marks the page it is", () => {
  const titles = new Map([["index.html", "Reference"], ["acs/One.html", "One <thing>"], ["acs/Two.html", "Two"]]);
  const groups = [{ title: "Start", pages: ["index.html"] }, { title: "A & B", pages: ["acs/One.html", "acs/Two.html"] }];
  const html = pageHtml({ page: "acs/One.html", title: "One <thing>", article: ONE, groups, titles, prev: "index.html", next: "acs/Two.html" });
  for (const s of ['<title>One &lt;thing&gt; · ZandroX modding reference</title>', 'href="../assets/style.css"', 'src="../assets/search.js"', 'data-root="../"',
    '<h2>A &amp; B</h2>', '<a href="../acs/One.html" class="active" aria-current="page">One &lt;thing&gt;</a>', ">Overview</a>",
    '<li class="l2"><a href="#use">Use it</a></li>', '<li class="l3"><a href="#deep">Deep</a></li>', '<a class="pn prev" href="../index.html"><span>Previous</span>Reference</a>',
    '<a class="pn next" href="../acs/Two.html"><span>Next</span>Two</a>', "blob/main/docs/modding/acs/One.html", `<article class="doc">\n${ONE}</article>`])
    assert.ok(html.includes(s), s);
  assert.equal(articleOf(html), ONE);
  const lone = pageHtml({ page: "index.html", title: "T", article: TWO, groups, titles, prev: undefined, next: undefined });
  assert.ok(lone.includes('data-root=""') && lone.includes('<aside class="rail"></aside>') && lone.includes('<nav class="pager" aria-label="Pages"><span></span><span></span></nav>'));
});

test("listing walks every folder, assets too, sorted", () => {
  const tree = { "": ["b.html", "acs", "assets", "a.html"], acs: ["x.html"], assets: ["style.css"] };
  const readdir = (p) => tree[p.replace(/\\/g, "/").replace(/^root\/?/, "")].map((name) => ({ name, isDirectory: () => name in tree }));
  assert.deepEqual(listPages("root", readdir), ["a.html", "acs/x.html", "assets/style.css", "b.html"]);
});

test("the site holds each listed page in sidebar order, the search index, and the problems found", () => {
  const { out, problems } = buildSite(Object.keys(FILES), read);
  assert.deepEqual([...out.keys()], ["index.html", "acs/Two.html", "acs/One.html", "Lone.html", "assets/search.js"]);
  assert.deepEqual(problems, []);
  assert.ok(out.get("acs/Two.html").includes('<a class="pn prev" href="../index.html">'));
  assert.ok(out.get("Lone.html").includes("<title>Lone · ") && out.get("Lone.html").includes('<a class="pn prev" href="acs/One.html">'));
  const search = JSON.parse(out.get("assets/search.js").replace(/^window\.FUA_SEARCH=/, "").replace(/;\n$/, ""));
  assert.deepEqual(search.filter((s) => s.p === "acs/One.html").map((s) => [s.t, s.h, s.a]), [["One <thing>", "", ""], ["One <thing>", "Use it", "use"], ["One <thing>", "Deep", "deep"]]);
  const bad = buildSite(["index.html", "x.html"], (p) => (p === "x.html" ? "<p>none</p>" : art(INDEX)));
  assert.ok(bad.problems.includes('x.html: no <article class="doc">'));
  assert.deepEqual(buildSite(["x.html"], () => "<p/>").problems, ['x.html: no <article class="doc">', "index.html: missing"]);
});

test("docs fails on a stale page or index and on a problem, and --write rewrites only what changed", () => {
  const { out } = buildSite(Object.keys(FILES), read);
  const disk = { ...FILES, ...Object.fromEntries([...out].map(([p, t]) => [p, t.replace(/\n/g, "\r\n")])) };
  const deps = (d) => ({ list: () => Object.keys(d), read: (p) => d[p], writeFile: (p, t) => { d[p] = t; written.push(p); } });
  let written = [];
  assert.deepEqual(runDocs({}, deps(disk)), { lines: ["PASS docs: 4 pages current, every link and anchor found"], code: 0 });
  const stale = { ...disk, "acs/Two.html": art(TWO + "<p>new</p>\n") };
  delete stale["assets/search.js"];
  const r = runDocs({}, deps(stale));
  assert.deepEqual([r.code, written], [1, []]);
  assert.deepEqual(r.lines, ["FAIL docs: 2 stale (acs/Two.html, assets/search.js); run fuactl docs --write"]);
  const w = runDocs({ write: true }, deps(stale));
  assert.deepEqual([w.code, w.lines, written], [0, ["PASS docs: 4 pages, 2 rewritten, every link and anchor found"], ["acs/Two.html", "assets/search.js"]]);
  const many = Object.fromEntries(["index.html", ...[1, 2, 3, 4, 5, 6].map((n) => `p${n}.html`)].map((p) => [p, art('<h1 id="p">P</h1>\n')]));
  assert.match(runDocs({}, deps(many)).lines[0], /stale \(index\.html, p1\.html, p2\.html, p3\.html, p4\.html, \.\.\.\)/);
  const broken = { ...disk, "acs/Two.html": art('<h1 id="top">Two</h1><a href="gone.html">x</a>') };
  const b = runDocs({ write: true }, deps(broken));
  assert.deepEqual([b.code, b.lines[0]], [1, "FAIL docs: acs/Two.html: gone.html names no page or file"]);
});

test("the checked-in docs site is what its pages make, and every link and anchor in it leads somewhere", () => {
  const r = runDocs();
  assert.deepEqual([r.code, r.lines.length], [0, 1], r.lines.join("\n"));
  assert.match(r.lines[0], /^PASS docs: \d+ pages current, every link and anchor found$/);
});
