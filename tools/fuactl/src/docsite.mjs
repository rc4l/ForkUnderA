// [Doruk-Aksoy] The modding docs site in docs/modding: each page is an HTML file whose `<article class="doc">` is written by hand, and this builds the
// rest of it (head, sidebar from index.html's categories, "on this page", previous and next, footer) plus assets/search.js, and checks every link.
//
// `fuactl docs` fails when a page's frame or the search index is stale or a link or anchor leads nowhere; `--write` rebuilds them first.
import fs from "node:fs";
import path from "node:path";
import { fileURLToPath } from "node:url";
import { stalePacks, readSite } from "./samplepacks.mjs";

const HERE = path.dirname(fileURLToPath(import.meta.url));
export const SITE = path.resolve(HERE, "../../../docs/modding");
export const SOURCE = "https://github.com/rc4l/ForkUnderA/blob/main/docs/modding/";
export const BRAND = "FUA modding reference";
const ARTICLE_OPEN = '<article class="doc">';

const ENTITIES = { amp: "&", lt: "<", gt: ">", quot: '"', "#39": "'", nbsp: " " };
// [Doruk-Aksoy] Text with its character references decoded.
export const decode = (s) => String(s).replace(/&(#x[0-9a-f]+|#\d+|\w+);/gi, (m, e) =>
  e[0] === "#" ? String.fromCodePoint(e[1].toLowerCase() === "x" ? parseInt(e.slice(2), 16) : Number(e.slice(1))) : ENTITIES[e] ?? m);
export const escapeHtml = (s) => String(s).replace(/[&<>"]/g, (c) => ({ "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" })[c]);
// [Doruk-Aksoy] The text a reader sees of some HTML, its whitespace collapsed.
export const plainText = (s) => decode(String(s).replace(/<!--[\s\S]*?-->/g, " ").replace(/<[^>]+>/g, "")).replace(/\s+/g, " ").trim();

// [Doruk-Aksoy] The hand-written part of a page, or null when it has none.
export function articleOf(text) {
  const from = text.indexOf(ARTICLE_OPEN), to = text.lastIndexOf("</article>");
  return from < 0 || to < from ? null : text.slice(from + ARTICLE_OPEN.length, to).replace(/^\n/, "");
}

// [Doruk-Aksoy] Each h1 to h4 of an article with its level, id (null without one) and text.
export function headings(article) {
  return [...article.matchAll(/<h([1-4])\b([^>]*)>([\s\S]*?)<\/h\1>/g)].map((m) => ({ level: Number(m[1]), id: (/\bid="([^"]*)"/.exec(m[2]) || [])[1] ?? null, text: plainText(m[3]) }));
}

export const idsOf = (article) => new Set([...article.matchAll(/\bid="([^"]*)"/g)].map((m) => m[1]));

// [Doruk-Aksoy] The search entries of a page: its text cut at each h2 and h3 that has an id.
export function searchSections(article) {
  const parts = article.split(/(?=<h[23]\b[^>]*\bid=")/);
  return parts.map((part) => {
    const h = /^<h([23])\b[^>]*\bid="([^"]*)"[^>]*>([\s\S]*?)<\/h\1>/.exec(part);
    return { h: h ? plainText(h[3]) : "", a: h ? h[2] : "", x: plainText(h ? part.slice(h[0].length) : part.replace(/<h1\b[\s\S]*?<\/h1>/, "")) };
  }).filter((s) => s.h || s.x);
}

// [Doruk-Aksoy] A page path relative to the site, posix-style, from `href` on page `from`; null when it leaves the site or names a scheme.
export function resolveHref(from, href) {
  if (/^[a-z][a-z0-9+.-]*:/i.test(href) || href.startsWith("//")) return null;
  const [file, frag = ""] = href.split("#");
  const target = file ? path.posix.normalize(path.posix.join(path.posix.dirname(from), file)) : from;
  return target.startsWith("..") ? { outside: true, file: target, frag } : { file: target, frag };
}

// [Doruk-Aksoy] The sidebar's groups from index.html: one per h3, holding the pages it links to in order; pages it never links to go in "Other".
export function navGroups(indexArticle, pages) {
  const groups = [{ title: "Start", pages: ["index.html"] }];
  for (const part of indexArticle.split(/(?=<h[23]\b)/).filter((p) => p.startsWith("<h3"))) {
    const title = plainText(/<h3\b[^>]*>([\s\S]*?)<\/h3>/.exec(part)[1]);
    const linked = [...part.matchAll(/href="([^"#]+\.html)(#[^"]*)?"/g)].map((m) => resolveHref("index.html", decode(m[1]))?.file)
      .filter((f) => f && pages.includes(f) && f !== "index.html");
    if (linked.length) groups.push({ title, pages: [...new Set(linked)] });
  }
  const listed = new Set(groups.flatMap((g) => g.pages));
  const other = pages.filter((p) => !listed.has(p));
  return other.length ? [...groups, { title: "Other", pages: other }] : groups;
}

// [Doruk-Aksoy] Every link and anchor of every page that leads nowhere in the site.
export function linkProblems(articles, files) {
  const ids = new Map([...articles].map(([p, a]) => [p, idsOf(a)]));
  const problems = [];
  for (const [page, article] of articles) {
    for (const m of article.matchAll(/\b(href|src)="([^"]*)"/g)) {
      const r = resolveHref(page, decode(m[2]));
      if (!r) continue;
      if (r.outside) { problems.push(`${page}: ${m[2]} leaves docs/modding; link to GitHub instead`); continue; }
      if (ids.has(r.file)) { if (r.frag && !ids.get(r.file).has(r.frag)) problems.push(`${page}: ${m[2]} names no anchor in ${r.file}`); }
      else if (!files.has(r.file)) problems.push(`${page}: ${m[2]} names no page or file`);
    }
    for (const h of headings(article)) if (h.level > 1 && h.level < 4 && !h.id) problems.push(`${page}: heading "${h.text}" has no id`);
  }
  return problems;
}

const ICONS = {
  menu: '<svg viewBox="0 0 24 24" width="20" height="20" aria-hidden="true"><path d="M4 7h16M4 12h16M4 17h16" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>',
  search: '<svg class="search-icon" viewBox="0 0 24 24" width="16" height="16" aria-hidden="true"><circle cx="11" cy="11" r="6.5" fill="none" stroke="currentColor" stroke-width="2"/><path d="M16 16l4.5 4.5" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>',
  print: '<svg viewBox="0 0 24 24" width="18" height="18" aria-hidden="true"><path d="M7 9V3h10v6M7 17H4v-7h16v7h-3M7 14h10v7H7z" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/></svg>',
  sun: '<svg class="i-sun" viewBox="0 0 24 24" width="18" height="18" aria-hidden="true"><circle cx="12" cy="12" r="4.5" fill="none" stroke="currentColor" stroke-width="2"/><path d="M12 2v2.5M12 19.5V22M2 12h2.5M19.5 12H22M4.9 4.9l1.8 1.8M17.3 17.3l1.8 1.8M4.9 19.1l1.8-1.8M17.3 6.7l1.8-1.8" stroke="currentColor" stroke-width="2" stroke-linecap="round"/></svg>',
  moon: '<svg class="i-moon" viewBox="0 0 24 24" width="18" height="18" aria-hidden="true"><path d="M20 14.5A8 8 0 0 1 9.5 4a8 8 0 1 0 10.5 10.5z" fill="none" stroke="currentColor" stroke-width="2" stroke-linejoin="round"/></svg>',
};

// [Doruk-Aksoy] One whole page: the frame around its article, every link in it relative to the page's folder.
export function pageHtml({ page, title, article, groups, titles, prev, next }) {
  const up = "../".repeat(page.split("/").length - 1);
  const href = (p) => up + p;
  const sidebar = groups.map((g) => `<div class="nav-group"><h2>${escapeHtml(g.title)}</h2><ul>${g.pages.map((p) =>
    `<li><a href="${href(p)}"${p === page ? ' class="active" aria-current="page"' : ""}>${escapeHtml(p === "index.html" ? "Overview" : titles.get(p))}</a></li>`).join("")}</ul></div>`).join("");
  const toc = headings(article).filter((h) => h.id && (h.level === 2 || h.level === 3));
  const rail = toc.length < 2 ? "" : `<nav class="toc" aria-label="On this page"><h2>On this page</h2><ul>${toc.map((h) =>
    `<li class="l${h.level}"><a href="#${h.id}">${escapeHtml(h.text)}</a></li>`).join("")}</ul></nav>`;
  const pn = (p, cls, label) => (p ? `<a class="pn ${cls}" href="${href(p)}"><span>${label}</span>${escapeHtml(titles.get(p))}</a>` : "<span></span>");
  return `<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>${escapeHtml(title)} · ${BRAND}</title>
<script>try{var t=localStorage.getItem("fua-docs-theme");if(t)document.documentElement.dataset.theme=t}catch(e){}</script>
<link rel="stylesheet" href="${href("assets/style.css")}">
</head>
<body data-root="${up}">
<header class="topbar">
  <button class="menu-btn" aria-label="Open navigation" aria-expanded="false">${ICONS.menu}</button>
  <a class="brand" href="${href("index.html")}"><span class="brand-mark">fua</span><span class="brand-text">${BRAND}</span></a>
  <div class="search">
    ${ICONS.search}
    <input type="search" id="q" placeholder="Search the docs" autocomplete="off" aria-label="Search the docs">
    <kbd>/</kbd>
    <div class="results" id="results" role="listbox" hidden></div>
  </div>
  <button class="print-btn" aria-label="Print or save as PDF" title="Print or save as PDF">${ICONS.print}</button>
  <button class="theme-btn" aria-label="Toggle colour theme" title="Toggle colour theme">${ICONS.sun}${ICONS.moon}</button>
</header>
<div class="layout">
  <nav class="sidebar" aria-label="Pages">${sidebar}</nav>
  <div class="scrim"></div>
  <main class="content">
${ARTICLE_OPEN}
${article}</article>
    <nav class="pager" aria-label="Pages">${pn(prev, "prev", "Previous")}${pn(next, "next", "Next")}</nav>
    <footer class="foot">Pages built by <code>fuactl docs</code> · <a href="${SOURCE}${page}">Page source</a></footer>
  </main>
  <aside class="rail">${rail}</aside>
</div>
<script src="${href("assets/search.js")}"></script>
<script src="${href("assets/app.js")}"></script>
</body>
</html>
`;
}

// [Doruk-Aksoy] Every file of the site, posix-style and sorted.
export function listPages(dir = SITE, readdir = fs.readdirSync) {
  const walk = (sub) => readdir(path.join(dir, sub), { withFileTypes: true }).flatMap((e) => {
    const rel = sub ? `${sub}/${e.name}` : e.name;
    return e.isDirectory() ? walk(rel) : [rel];
  });
  return walk("").sort();
}

// [Doruk-Aksoy] The whole site from the pages' articles: each page's text, assets/search.js, and what is wrong with its links.
export function buildSite(files, read) {
  const pages = files.filter((f) => f.endsWith(".html") && !f.startsWith("assets/"));
  const articles = new Map();
  const problems = [];
  for (const p of pages) {
    const a = articleOf(read(p).replace(/\r\n/g, "\n"));
    if (a === null) problems.push(`${p}: no <article class="doc">`);
    else articles.set(p, a);
  }
  if (!articles.has("index.html")) return { out: new Map(), problems: [...problems, "index.html: missing"] };
  const titles = new Map([...articles].map(([p, a]) => [p, headings(a).find((h) => h.level === 1)?.text || p]));
  const groups = navGroups(articles.get("index.html"), [...articles.keys()]);
  const order = [...new Set(groups.flatMap((g) => g.pages))];
  const out = new Map();
  order.forEach((page, i) => out.set(page, pageHtml({ page, title: titles.get(page), article: articles.get(page), groups, titles, prev: order[i - 1], next: order[i + 1] })));
  const search = order.flatMap((p) => searchSections(articles.get(p)).map((s) => ({ p, t: titles.get(p), ...s })));
  out.set("assets/search.js", `window.FUA_SEARCH=${JSON.stringify(search)};\n`);
  return { out, problems: [...problems, ...linkProblems(articles, new Set(files))] };
}

// [Doruk-Aksoy] `fuactl docs`: exit 1 when a page or the search index isn't what the articles make, or a link leads nowhere; `write` rebuilds them first.
export function runDocs({ write = false } = {}, { dir = SITE, list = () => listPages(dir), read = (p) => fs.readFileSync(path.join(dir, p), "utf8"),
  readBytes = readSite(dir), writeFile = (p, t) => fs.writeFileSync(path.join(dir, p), t) } = {}) {
  let files = list();
  // [Doruk-Aksoy] The sample packs come first, since a page links to each.
  const packs = stalePacks(files, readBytes);
  if (write && packs.size) { for (const [p, data] of packs) writeFile(p, data); files = list(); }
  const { out, problems } = buildSite(files, read);
  const stale = [...out].filter(([p, t]) => !files.includes(p) || read(p).replace(/\r\n/g, "\n") !== t).map(([p]) => p);
  const old = [...stale, ...packs.keys()];
  if (write) for (const p of stale) writeFile(p, out.get(p));
  const lines = problems.map((p) => `FAIL docs: ${p}`);
  if (!write && old.length) lines.push(`FAIL docs: ${old.length} stale (${old.slice(0, 5).join(", ")}${old.length > 5 ? ", ..." : ""}); run fuactl docs --write`);
  const pages = out.size - 1;
  if (!lines.length) lines.push(`PASS docs: ${pages} pages${write ? `, ${old.length} rewritten` : " current"}, every link and anchor found`);
  return { lines, code: problems.length || (!write && old.length) ? 1 : 0 };
}
