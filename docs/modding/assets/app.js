// [Doruk-Aksoy] The modding docs' page script, after zt-bcc's doc/html: theme, navigation drawer, search, copy buttons, highlighting and heading links.
(function () {
  var root = document.documentElement;
  var base = document.body.dataset.root || "";

  // [Doruk-Aksoy] The theme flips against whatever shows now and is remembered per browser.
  document.querySelector(".theme-btn").addEventListener("click", function () {
    var dark = root.dataset.theme ? root.dataset.theme === "dark" : matchMedia("(prefers-color-scheme: dark)").matches;
    root.dataset.theme = dark ? "light" : "dark";
    try { localStorage.setItem("fua-docs-theme", root.dataset.theme); } catch (e) {}
  });
  document.querySelector(".print-btn").addEventListener("click", function () { window.print(); });

  // [Doruk-Aksoy] The navigation drawer on narrow screens.
  var menuBtn = document.querySelector(".menu-btn");
  function setNav(open) {
    document.body.classList.toggle("nav-open", open);
    menuBtn.setAttribute("aria-expanded", open ? "true" : "false");
  }
  menuBtn.addEventListener("click", function () { setNav(!document.body.classList.contains("nav-open")); });
  document.querySelector(".scrim").addEventListener("click", function () { setNav(false); });
  var side = document.querySelector(".sidebar"), active = side.querySelector("a.active");
  if (active) side.scrollTop = active.offsetTop - side.clientHeight / 2;

  // [Doruk-Aksoy] Keywords per language; a block without a language takes its folder's.
  var WORDS = {
    acs: "script function int str bool fixed void special world global if else for while do until switch case default break continue return " +
      "terminate restart suspend open enter respawn death return lightning unloading disconnect kill reopen net clientside static const enum struct " +
      "true false null raw include import library define libdefine nocompact wadauthor encryptstrings region endregion",
    decorate: "actor states goto loop stop wait fail spawn see melee missile pain death xdeath raise heal crash replaces native const " +
      "enum var user_int user_fixed int float bool states fixed",
    glsl: "void float int uint bool vec2 vec3 vec4 ivec2 ivec3 ivec4 mat2 mat3 mat4 sampler2D uniform in out inout const if else for while " +
      "return discard true false struct layout",
    gldefs: "hardwareshader shader texture flat sprite define pointlight pulselight flickerlight flickerlight2 sectorlight object frame light " +
      "glow brightmap material normal specular metallic roughness ao speed uniform postprocess name enabled color size offset",
  };
  WORDS.lump = WORDS.gldefs + " model path skin surfaceskin scale frameindex zoffset angleoffset pitchoffset rolloffset rotating flatsurface " +
    "map defaultmap adddefaultmap gameinfo skill cluster episode clearepisodes include next secretnext sky1 music lookup intermission";
  WORDS.bcs = WORDS.acs + " auto let namespace using private extern strict typedef raw";
  WORDS.c = WORDS.acs;
  var sets = {};
  Object.keys(WORDS).forEach(function (k) {
    var s = {};
    WORDS[k].split(" ").forEach(function (w) { s[w.toLowerCase()] = 1; });
    sets[k] = s;
  });
  var folder = (location.pathname.match(/\/(acs|decorate|gldefs|lumps|models)\/[^\/]*$/) || [])[1];
  var TOKEN = /(\/\/[^\n]*|\/\*[\s\S]*?\*\/)|("(?:\\.|[^"\\\n])*"|'(?:\\.|[^'\\\n])*')|(^[ \t]*#[^\n]*)|(\b(?:0x[0-9a-f]+|\d+(?:\.\d+)?)\b)|([A-Za-z_][\w.]*)(?=\s*\()|([A-Za-z_]\w*)/gim;
  function escText(s) { return s.replace(/[&<>]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;" }[c]; }); }
  function highlight(code, words) {
    var text = code.textContent, out = "", last = 0, m;
    TOKEN.lastIndex = 0;
    while ((m = TOKEN.exec(text))) {
      var cls = m[1] ? "com" : m[2] ? "str" : m[3] ? "pp" : m[4] ? "num" : null;
      var word = m[5] || m[6];
      if (word) {
        var lower = word.toLowerCase();
        cls = words[lower] ? "kw" : /^[A-Z][A-Z0-9_]{2,}$/.test(word) ? "cn" : m[5] ? "fn" : null;
      }
      out += escText(text.slice(last, m.index)) + (cls ? '<span class="' + cls + '">' + escText(m[0]) + "</span>" : escText(m[0]));
      last = m.index + m[0].length;
    }
    code.innerHTML = out + escText(text.slice(last));
  }

  // [Doruk-Aksoy] Each code block gets its colours and a copy button.
  document.querySelectorAll(".doc pre").forEach(function (pre) {
    var code = pre.querySelector("code") || pre;
    var lang = (code.className.match(/language-(\w+)/) || [])[1] || (folder === "lumps" || folder === "models" ? "lump" : folder);
    if (lang && sets[lang]) highlight(code, sets[lang]);
    var wrap = document.createElement("div");
    wrap.className = "code-wrap";
    pre.parentNode.insertBefore(wrap, pre);
    wrap.appendChild(pre);
    var b = document.createElement("button");
    b.className = "copy"; b.type = "button"; b.textContent = "Copy";
    b.addEventListener("click", function () {
      var txt = pre.innerText.replace(/\n$/, "");
      var done = function () { b.textContent = "Copied"; b.classList.add("done"); setTimeout(function () { b.textContent = "Copy"; b.classList.remove("done"); }, 1400); };
      if (navigator.clipboard) navigator.clipboard.writeText(txt).then(done, function () {});
    });
    wrap.appendChild(b);
  });

  // [Doruk-Aksoy] Wide tables scroll on their own instead of the page.
  document.querySelectorAll(".doc table").forEach(function (t) {
    var wrap = document.createElement("div");
    wrap.className = "table-wrap";
    t.parentNode.insertBefore(wrap, t);
    wrap.appendChild(t);
  });

  // [Doruk-Aksoy] A link mark beside each heading that has an id.
  document.querySelectorAll(".doc h2[id], .doc h3[id], .doc h4[id]").forEach(function (h) {
    var a = document.createElement("a");
    a.className = "hash"; a.href = "#" + h.id; a.textContent = "#"; a.setAttribute("aria-label", "Link to this section");
    h.appendChild(a);
  });

  // [Doruk-Aksoy] The section in view is marked in the "On this page" rail.
  var tocLinks = Array.prototype.slice.call(document.querySelectorAll(".toc a"));
  if (tocLinks.length && "IntersectionObserver" in window) {
    var byId = {};
    tocLinks.forEach(function (a) { byId[decodeURIComponent(a.hash.slice(1))] = a; });
    var heads = Array.prototype.filter.call(document.querySelectorAll(".doc h2[id], .doc h3[id]"), function (h) { return byId[h.id]; });
    var visible = {};
    var obs = new IntersectionObserver(function (entries) {
      entries.forEach(function (e) { visible[e.target.id] = e.isIntersecting; });
      var cur = null;
      for (var i = 0; i < heads.length; i++) {
        if (visible[heads[i].id]) { cur = heads[i]; break; }
        if (heads[i].getBoundingClientRect().top < 90) cur = heads[i];
      }
      tocLinks.forEach(function (a) { a.classList.remove("on"); });
      if (cur) byId[cur.id].classList.add("on");
    }, { rootMargin: "-56px 0px -60% 0px" });
    heads.forEach(function (h) { obs.observe(h); });
  }

  // [Doruk-Aksoy] Search across every page's sections, from assets/search.js.
  var data = window.FUA_SEARCH || [];
  var q = document.getElementById("q");
  var box = document.getElementById("results");
  var sel = -1;
  function esc(s) { return s.replace(/[&<>"]/g, function (c) { return { "&": "&amp;", "<": "&lt;", ">": "&gt;", '"': "&quot;" }[c]; }); }
  function mark(s, terms) {
    var out = esc(s);
    terms.forEach(function (t) {
      out = out.replace(new RegExp("(" + esc(t).replace(/[.*+?^${}()|[\]\\]/g, "\\$&") + ")", "gi"), "<mark>$1</mark>");
    });
    return out;
  }
  function snippet(text, term) {
    var i = text.toLowerCase().indexOf(term);
    if (i < 0) return text.slice(0, 140) + (text.length > 140 ? "…" : "");
    var s = Math.max(0, i - 50);
    return (s ? "…" : "") + text.slice(s, s + 150) + (s + 150 < text.length ? "…" : "");
  }
  function run() {
    var v = q.value.trim().toLowerCase();
    sel = -1;
    if (v.length < 2) { box.hidden = true; return; }
    var terms = v.split(/\s+/).filter(Boolean);
    var hits = [];
    data.forEach(function (d) {
      var h = (d.h || d.t).toLowerCase(), t0 = d.t.toLowerCase(), x = d.x.toLowerCase(), score = 0;
      for (var i = 0; i < terms.length; i++) {
        var t = terms[i], inH = h.indexOf(t) >= 0 || t0.indexOf(t) >= 0, inX = x.indexOf(t) >= 0;
        if (!inH && !inX) return;
        score += inH ? 10 : 1;
      }
      if (h === v || (!d.h && t0 === v)) score += 20;
      hits.push({ d: d, s: score });
    });
    hits.sort(function (a, b) { return b.s - a.s; });
    hits = hits.slice(0, 12);
    if (!hits.length) { box.innerHTML = '<div class="empty">No matches</div>'; box.hidden = false; return; }
    box.innerHTML = hits.map(function (r) {
      var d = r.d, href = base + d.p + (d.a ? "#" + d.a : "");
      return '<a role="option" href="' + esc(href) + '"><div class="r-path">' + esc(d.t) + "</div>" +
        '<div class="r-head">' + mark(d.h || d.t, terms) + "</div>" +
        '<div class="r-snip">' + mark(snippet(d.x, terms[0]), terms) + "</div></a>";
    }).join("");
    box.hidden = false;
  }
  function move(dir) {
    var items = box.querySelectorAll("a");
    if (!items.length) return;
    if (sel >= 0) items[sel].classList.remove("sel");
    sel = (sel + dir + items.length) % items.length;
    items[sel].classList.add("sel");
    items[sel].scrollIntoView({ block: "nearest" });
  }
  q.addEventListener("input", run);
  q.addEventListener("focus", run);
  q.addEventListener("keydown", function (e) {
    if (e.key === "ArrowDown") { e.preventDefault(); move(1); }
    else if (e.key === "ArrowUp") { e.preventDefault(); move(-1); }
    else if (e.key === "Enter") {
      var items = box.querySelectorAll("a");
      var t = items[sel >= 0 ? sel : 0];
      if (t) { e.preventDefault(); location.href = t.getAttribute("href"); box.hidden = true; }
    } else if (e.key === "Escape") { box.hidden = true; q.blur(); }
  });
  document.addEventListener("click", function (e) { if (!e.target.closest(".search")) box.hidden = true; });
  document.addEventListener("keydown", function (e) {
    if (e.key === "/" && document.activeElement !== q && !/input|textarea/i.test(document.activeElement.tagName)) {
      e.preventDefault(); q.focus(); q.select();
    }
  });
})();
