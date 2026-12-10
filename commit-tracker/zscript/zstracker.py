#!/usr/bin/env python3
"""
zstracker.py -- the ZScript functionality tracker: one row per piece of UZDoom's ZScript, and how much of it FUA has.

  regen                                 rebuild zscript.tsv from the UZDoom clone at the pin, keeping every verdict
  pull     [--to REV]                   fetch UZDoom, move the pin to REV (its remote HEAD by default), report the change
  progress                              recompute progress.json
  check                                 what CI enforces: columns, ids, statuses, verdict hashes, the pin, progress.json,
                                        and a carrier and audience in netfields.tsv for every engine field a script can write
  next     [--stale]                    the first pending row, or the first whose verdict UZDoom has changed since
  show     ID                           a row, with the UZDoom commits that touched its file and their commit-tracker status
  list     [PATTERN] [--status S] [--stale]   matching ids, one per line, with their status
  mark     PATTERN STATUS [--note TEXT] [--append]   set the verdict of every row whose id matches PATTERN (fnmatch)
  registry [--apply]                    the statuses FUA's code decides, against the rows; --apply writes them into the rows
  left     [--by class|area|kind] [--top N]   how many rows FUA lacks or stubs, by group, most first

`fuactl tracker zscript ...` runs this (through commit-tracker/tracker.py).
"""
import argparse
import collections
import fnmatch
import json
import os
import re
import subprocess
import sys
import tempfile

HERE = os.path.dirname(os.path.abspath(__file__))
TRACKER = os.path.dirname(HERE)
sys.path.insert(0, HERE)
sys.path.insert(0, TRACKER)
import ledger as L  # noqa: E402
import vcs  # noqa: E402
import surface as S  # noqa: E402

ROOT = L.ROOT
CONFIG = os.path.join(HERE, "config.json")
TSV = os.path.join(HERE, "zscript.tsv")
PROGRESS = os.path.join(HERE, "progress.json")

COLUMNS = ["id", "area", "scope", "version", "deprecated", "flags", "sig", "file", "native", "fua",
           "hash", "status", "seen", "note"]
CURATED = ("status", "seen", "note")
STATUSES = ["pending", "bound", "script", "stub-cosmetic", "stub-gameplay", "refused", "lacking"]
KINDS = ["class", "struct", "mixin", "enum", "const", "field", "fn", "prop", "flag", "hook", "kw"]
HASH = re.compile(r"^[0-9a-f]{10}$")

# [rc4l] The networking schema's engine half: how each engine field a script can write reaches clients today.
NETFIELDS = os.path.join(HERE, "netfields.tsv")
NET_COLUMNS = ["id", "carrier", "audience", "note"]
ENGINE_OWNERS = ("Actor", "PlayerInfo", "Sector", "LevelLocals", "Line", "Side", "_")
CARRIERS = ["snapshot", "changeset", "send", "none"]
AUDIENCES = ["server", "owner", "team", "all"]

# [rc4l] What FUA's tree offers to the hints: its engine source and the DECORATE actors of its pk3s.
FUA_SOURCES = ("src/zandronum/src",)
FUA_ACTORS = ("src/zandronum/wadsrc", "src/zandronum/wadsrc_bm", "src/zandronum/wadsrc_st", "src/zandronum/wadsrc_lights")


# ---------------------------------------------------------------------------------------------
# Rows

def load_config(path=None):
    with open(path or CONFIG, encoding="utf-8") as fh:
        return json.load(fh)


def header_line(pin):
    return ("# zscript tracker | UZDoom %s | status = %s | seen = the hash a verdict was given against, \"/\" while pending"
            % (pin, "|".join(STATUSES)))


def parse_tsv(text):
    """zscript.tsv text -> (pin from its header, rows as dicts)."""
    pin, rows = "", []
    for line in text.replace("\r\n", "\n").split("\n"):
        if not line:
            continue
        if line.startswith("#"):
            m = re.search(r"UZDoom ([0-9a-f]{40})", line)
            pin = m.group(1) if m else pin
            continue
        f = line.split("\t")
        if f[0] == "id":
            continue
        row = {c: (f[i] if i < len(f) else "") for i, c in enumerate(COLUMNS)}
        row["_nf"] = len(f)
        rows.append(row)
    return pin, rows


def format_tsv(pin, rows):
    out = [header_line(pin), "\t".join(COLUMNS)]
    out += ["\t".join(r.get(c, "") for c in COLUMNS) for r in rows]
    return "\n".join(out) + "\n"


def read_tsv(path=None):
    path = path or TSV
    if not os.path.exists(path):
        return "", []
    with open(path, encoding="utf-8") as fh:
        return parse_tsv(fh.read())


def kind_of(row_id):
    return row_id.split(":", 1)[0]


def is_stale(row):
    return row["status"] != "pending" and row["seen"] != row["hash"]


def area_of(path):
    """A row's area: the folder of its .zs file under zscript/ (two levels at most), or c++ for rows read from C++."""
    if not path.startswith("wadsrc/static/zscript"):
        return "c++"
    parts = path[len("wadsrc/static/zscript/"):].split("/")[:-1]
    return "/".join(parts[:2]) or "base"


def tidy(text):
    return text.replace("\t", " ").replace("\n", " ")


def row_id(kind, owner, name):
    return "%s:%s" % (kind, (owner + "." if owner else "") + name)


def sym_row(s, uz):
    """A declaration from the parser -> its tracker row (curated columns left to merge)."""
    owner, name, kind = s["owner"], s["name"], s["kind"]
    key = (owner.lower(), name.lower())
    native = ""
    if kind == "fn" and key in uz["natives"]:
        native = uz["natives"][key][1]
    elif kind == "fn" and "native" in s["flags"] and key[0] not in uz["native_owners"] and ("*", key[1]) in uz["natives"]:
        native = uz["natives"][("*", key[1])][1]
    elif kind == "field" and key in uz["fields"]:
        native = uz["fields"][key][2]
    elif kind in ("class", "struct") and name.lower() in uz["classes"]:
        native = uz["classes"][name.lower()][1]
    flags = sorted(s["flags"] & set(S.FLAG_WORDS))
    if s.get("parent"):
        flags.append(": " + s["parent"])
    if s.get("replaces"):
        flags.append("replaces " + s["replaces"])
    return dict(id=row_id(kind, owner, name), area=area_of(s["file"]),
                scope=s["scope"], version=s["version"], deprecated=s["deprecated"], flags=" ".join(flags),
                sig=tidy(s["sig"]), file="%s:%d" % (s["file"], s["line"]), native=native, hash=s["hash"],
                _sym=s)


def cpp_rows(uz):
    """Rows UZDoom declares in C++ only: actor flags and properties its tables define, hooks, and gated keywords."""
    rows = []
    for (cls, name, loc, dep) in uz["flags"].values():
        sig = "%sflag %s.%s" % ("deprecated " if dep else "", cls, name)
        rows.append(dict(id="flag:%s.%s" % (cls, name), area="c++", deprecated="yes" if dep else "", sig=sig,
                         file=loc, hash=S.short_hash(sig), _sym=dict(kind="flag", owner=cls, name=name)))
    for (cls, name, loc) in uz["props"].values():
        sig = "property %s.%s" % (cls, name)
        rows.append(dict(id="prop:%s.%s" % (cls, name), area="c++", sig=sig, file=loc, hash=S.short_hash(sig),
                         _sym=dict(kind="prop", owner=cls, name=name)))
    hooks = collections.OrderedDict()
    for cls, fn, form, loc, encl in uz["hooks"]:
        hooks.setdefault((cls, fn), []).append((form, loc, encl))
    for (cls, fn), sites in hooks.items():
        callers = sorted({"%s %s" % (form, encl or loc.rsplit(":", 1)[0]) for form, loc, encl in sites})
        stable = sorted({(form, loc.rsplit(":", 1)[0], encl) for form, loc, encl in sites})
        rows.append(dict(id="hook:%s.%s" % (cls, fn), area="c++", sig="; ".join(callers), file=sites[0][1],
                         native=" ".join(loc for _f, loc, _e in sites), hash=S.short_hash(repr(stable)),
                         _sym=dict(kind="hook", owner=cls, name=fn)))
    for kw, version, loc in uz["keywords"]:
        rows.append(dict(id="kw:" + kw, area="c++", version=version, sig="'%s' from %s" % (kw, version), file=loc,
                         hash=S.short_hash(kw + version), _sym=dict(kind="kw", owner="", name=kw)))
    return rows


def merge(new_rows, old_rows):
    """Carry each id's verdict (status, seen, note) into the regenerated rows; new ids arrive pending."""
    old = {r["id"]: r for r in old_rows}
    for r in new_rows:
        o = old.get(r["id"])
        for c in CURATED:
            r[c] = o[c] if o else {"status": "pending", "seen": "/", "note": ""}[c]
    return new_rows


def progress(pin, rows):
    """The numbers progress.json carries: per status, per kind and per area, and how many verdicts went stale."""
    def counts(rs):
        c = collections.Counter(r["status"] for r in rs)
        return {s: c[s] for s in STATUSES if c[s]}
    by_kind, by_area = collections.defaultdict(list), collections.defaultdict(list)
    for r in rows:
        by_kind[kind_of(r["id"])].append(r)
        by_area[r["area"].split("/")[0]].append(r)
    return {
        "pin": pin,
        "rows": len(rows),
        "status": counts(rows),
        "stale": sum(1 for r in rows if is_stale(r)),
        "kinds": {k: dict(rows=len(by_kind[k]), status=counts(by_kind[k])) for k in KINDS if by_kind[k]},
        "areas": {a: dict(rows=len(by_area[a]), status=counts(by_area[a])) for a in sorted(by_area)},
    }


def progress_text(p):
    return json.dumps(p, indent=1, sort_keys=False) + "\n"


def write_all(pin, rows):
    L.write_text(TSV, format_tsv(pin, rows))
    L.write_text(PROGRESS, progress_text(progress(pin, rows)))


# ---------------------------------------------------------------------------------------------
# Extraction

def uzdoom_repo():
    led = L.load_config()["uzdoom"]
    path = L.clone_path(led)
    if not os.path.isdir(path):
        sys.exit("zscript tracker: no UZDoom clone at %s (clone %s there, or set %s)"
                 % (path, led["remote"], led.get("clone_env", "")))
    return vcs.open_repo("git", path)


def uzdoom_files(repo, sha):
    """{path: text} of what the extraction reads at a UZDoom revision: the script library and the C++ source."""
    names = vcs._text(repo.git("ls-tree", "-r", "--name-only", sha, "--", "wadsrc/static", "src")).split("\n")
    want = [n for n in names if n == "wadsrc/static/zscript.txt"
            or (n.startswith("wadsrc/static/zscript/") and n.endswith(".zs"))
            or (n.startswith("src/") and n.endswith((".cpp", ".h", ".re")))]
    blobs = repo.cat_many((sha, n) for n in want)
    return {path: text for (_rev, path), text in blobs.items()}


# [rc4l] Where a build of tests/ leaves the headless test binary that holds the ported compiler.
SYMBOL_EXES = ("build-tests/Release/zandrox_tests_zscript.exe", "build-tests/zandrox_tests_zscript.exe",
               "build-tests/zandrox_tests_zscript")
SYMBOL_TEST = "SymbolDump.WritesTheTreeItIsPointedAt"
REGISTRY_TEST = "Registry.WritesTheLibrarysNatives"


def symbol_exe(root=ROOT, env=None):
    """The headless test binary to dump symbols with: $ZS_SYMBOLS_EXE, or the one a build of tests/ left."""
    env = os.environ if env is None else env
    if env.get("ZS_SYMBOLS_EXE"):
        return env["ZS_SYMBOLS_EXE"]
    for rel in SYMBOL_EXES:
        if os.path.isfile(os.path.join(root, rel)):
            return os.path.join(root, rel)
    sys.exit("zscript tracker: no headless test binary to dump UZDoom's symbols with; build tests/ into build-tests "
             "(target zandrox_tests_zscript), or set ZS_SYMBOLS_EXE")


def is_script(path):
    return path == "wadsrc/static/zscript.txt" or (path.startswith("wadsrc/static/zscript/") and path.endswith(".zs"))


def run_headless(test, env, out, exe=None, run=subprocess.run):
    """One test of the headless test binary, run with env naming out as the file it writes: that file's text; a failed run exits with its output's end, its errors from a leak report's start if there is one (where it names the largest), and its exit code."""
    proc = run([exe or symbol_exe(), "--gtest_filter=" + test], capture_output=True, text=True, env=dict(os.environ, **env))
    if proc.returncode != 0 or not os.path.isfile(out):
        err = getattr(proc, "stderr", "") or ""
        err = err[max(err.find("ERROR: LeakSanitizer"), 0):]
        sys.exit("zscript tracker: the headless test binary failed %s (exit %s):\n%s\n%s"
                 % (test, proc.returncode, (proc.stdout or "")[-3000:], err[:12000]))
    with open(out, encoding="utf-8") as fh:
        return fh.read()


def dump_symbols(files, exe=None, run=subprocess.run):
    """A tree's files -> the ported compiler's symbol dump of its script library, written by the headless test binary."""
    with tempfile.TemporaryDirectory() as tmp:
        tree, out = os.path.join(tmp, "tree"), os.path.join(tmp, "dump.tsv")
        for path in filter(is_script, files):
            full = os.path.join(tree, path[len("wadsrc/static/"):])
            os.makedirs(os.path.dirname(full), exist_ok=True)
            with open(full, "w", encoding="utf-8", newline="") as fh:
                fh.write(files[path])
        return run_headless(SYMBOL_TEST, dict(ZS_SYMBOLS_ROOT=tree, ZS_SYMBOLS_OUT=out), out, exe, run)


def extract(files, dump=None):
    """UZDoom's files -> (language version, rows in include order, then the C++-only rows)."""
    version, _includes = S.include_list(files.get("wadsrc/static/zscript.txt", ""))
    syms = S.resolve(S.spell(S.read_dump((dump or dump_symbols)(files)), files))
    uz = dict(natives={}, fields={}, classes={}, flags={}, props={}, hooks=[], keywords=[], cpp_names={})
    for path in sorted(files):
        if not path.startswith("src/"):
            continue
        text = files[path]
        if path.endswith(".re"):
            uz["keywords"] += S.scan_keywords(path, text)
            continue
        text = S.strip_c_comments(text)
        uz["natives"].update(S.scan_natives(path, text))
        uz["fields"].update(S.scan_fields(path, text))
        uz["classes"].update(S.scan_classes(path, text))
        uz["flags"].update(S.scan_cpp_flags(path, text))
        uz["props"].update(S.scan_cpp_props(path, text))
        uz["hooks"] += S.scan_hooks(path, text)
    uz["actors"] = S.actor_classes(syms)
    uz["native_owners"] = {key[0] for key in uz["natives"] if key[0] != "*"}
    for key, (cpp, _loc) in uz["natives"].items():
        if cpp:
            uz["cpp_names"].setdefault(key[0], cpp)
    for key, (icls, _m, _loc) in uz["fields"].items():
        if icls:
            uz["cpp_names"].setdefault(key[0], icls)
    for key, (cpp, _loc) in uz["classes"].items():
        uz["cpp_names"][key] = cpp
    rows, seen = [], set()
    for s in syms:
        r = sym_row(s, uz)
        if r["id"].lower() not in seen:
            seen.add(r["id"].lower())
            rows.append(r)
    for r in cpp_rows(uz):
        if r["id"].lower() not in seen:
            seen.add(r["id"].lower())
            rows.append(r)
    return version, rows, uz


def fua_files(root=ROOT):
    """{repo path: text} of what the hints read in our checkout."""
    out = {}
    for base, exts in [(d, (".cpp", ".h")) for d in FUA_SOURCES] + [(d, (".txt",)) for d in FUA_ACTORS]:
        top = os.path.join(root, base)
        for dirpath, _dirs, names in os.walk(top):
            for n in names:
                if n.lower().endswith(exts):
                    full = os.path.join(dirpath, n)
                    rel = os.path.relpath(full, root).replace(os.sep, "/")
                    with open(full, encoding="utf-8", errors="replace") as fh:
                        out[rel] = fh.read()
    return out


def add_hints(rows, uz, fua):
    for r in rows:
        r["fua"] = S.fua_hint(dict(r["_sym"], values=r["_sym"].get("values")), uz, fua)
    return rows


def build(repo, sha, old_rows, dump=None):
    _version, rows, uz = extract(uzdoom_files(repo, sha), dump)
    add_hints(rows, uz, S.scan_fua(fua_files()))
    for r in rows:
        r.pop("_sym", None)
        for c in COLUMNS:
            r.setdefault(c, "")
    return merge(rows, old_rows)


# ---------------------------------------------------------------------------------------------
# The binding registry: what FUA's code decides about each piece its script library declares

# [rc4l] FUA's script library, beside its engine source.
FUA_LIBRARY = "src/zandronum/wadsrc/static"
# [rc4l] The statuses that say FUA's library declares a piece, which only the registry can give.
DECLARED = ("bound", "script", "stub-cosmetic", "stub-gameplay")
# [rc4l] UZDoom's classes whose members FUA's library declares on another: StateProvider's on Inventory, where FUA's DECORATE has them.
OWNER_HOMES = {"stateprovider": "inventory"}


def fua_library(root=ROOT):
    """{path as UZDoom's tree names it: text} of FUA's script library, which dump_symbols reads as it reads UZDoom's."""
    out, base = {}, os.path.join(root, FUA_LIBRARY)
    for dirpath, _dirs, names in os.walk(base):
        for n in names:
            path = "wadsrc/static/" + os.path.relpath(os.path.join(dirpath, n), base).replace(os.sep, "/")
            if is_script(path):
                with open(os.path.join(dirpath, n), encoding="utf-8", errors="replace") as fh:
                    out[path] = fh.read()
    return out


def read_registry(text):
    """The headless binary's registry -> {row id lowercased: (status when bound, status when not, bound in that binary)}."""
    out = {}
    for line in text.splitlines():
        f = line.split("\t")
        if len(f) == 4:
            out[f[0]] = (f[1], f[2], f[3] == "1")
    return out


def registry_dump(exe=None, run=subprocess.run):
    """FUA's library compiled by the headless test binary, with each native's statuses as the compiler's rules give them."""
    with tempfile.TemporaryDirectory() as tmp:
        out = os.path.join(tmp, "registry.tsv")
        return read_registry(run_headless(REGISTRY_TEST, dict(ZS_REGISTRY_OUT=out), out, exe, run))


def fua_exports(files):
    """Row ids, lowercased, of every native FUA's C++ binds, for the engine's bindings the headless binary does not link."""
    out = set()
    for path, text in files.items():
        if S.binds_zscript(path, text):
            text = S.strip_c_comments(text)
            out.update("fn:%s.%s" % key for key in S.scan_natives(path, text) if key[0] != "*")
            out.update("field:%s.%s" % key for key in S.scan_fields(path, text))
    return out


def home_id(rid):
    """The row id, lowercased, under which FUA's library declares a row's piece."""
    kind, _, rest = rid.lower().partition(":")
    owner, dot, name = rest.partition(".")
    home = OWNER_HOMES.get(owner)
    return "%s:%s.%s" % (kind, home, name) if home and dot else rid.lower()


def derive(registry, exports, library, rows):
    """{row id lowercased: status} wherever FUA's code decides it: each native of its library by the rules, bound or not,
    each script function of its library whose body is UZDoom's own, each native field the engine's C++ exports, which
    the headless binary lays out as script where it stands in for the engine's class, and each actor flag and property
    FUA's DECORATE has, which a script class's defaults and flag fields reach through DECORATE's own tables."""
    out = {rid: bound if here or rid in exports else unbound for rid, (bound, unbound, here) in registry.items()}
    hashes = {r["id"].lower(): r["hash"] for r in rows}
    for s in library:
        rid = row_id(s["kind"], s["owner"], s["name"]).lower()
        if s["kind"] == "fn" and "native" not in s["flags"] and hashes.get(rid) == s["hash"]:
            out.setdefault(rid, "script")
        elif s["kind"] == "field" and "native" in s["flags"] and rid in exports:
            out.setdefault(rid, "bound")
    for r in rows:
        kind = kind_of(r["id"])
        if kind in ("flag", "prop") and r["fua"].startswith(kind + " "):
            out.setdefault(r["id"].lower(), "bound")
        home = home_id(r["id"])
        if home in out:
            out.setdefault(r["id"].lower(), out[home])
    return out


def check_registry(rows, derived):
    """Each row whose status disagrees with FUA's code, as strings; an empty list passes."""
    errs = []
    for r in rows:
        want = derived.get(r["id"].lower())
        if want is not None and r["status"] != want:
            errs.append("%s is %s, but FUA's code makes it %s" % (r["id"], r["status"], want))
        elif want is None and r["status"] in DECLARED and kind_of(r["id"]) in ("fn", "field"):
            errs.append("%s is %s, but FUA's library does not declare it so" % (r["id"], r["status"]))
    return errs


def apply_registry(rows, derived):
    """Give each row FUA's code decides that status, judged against its hash; returns the rows it changed."""
    hit = []
    for r in rows:
        want = derived.get(r["id"].lower())
        if want is not None and (r["status"], r["seen"]) != (want, r["hash"]):
            r["status"], r["seen"] = want, r["hash"]
            hit.append(r)
    return hit


def code_statuses(rows):
    """What FUA's code decides now about the rows: its library compiled and dumped, and its C++ scanned."""
    return derive(registry_dump(), fua_exports(fua_files()), S.read_dump(dump_symbols(fua_library())), rows)


# ---------------------------------------------------------------------------------------------
# Commands

def cmd_registry(args):
    pin, rows = read_tsv()
    derived = code_statuses(rows)
    if args.apply:
        hit = apply_registry(rows, derived)
        write_all(pin, rows)
        print("zscript tracker: %d row%s took the status FUA's code gives" % (len(hit), "" if len(hit) == 1 else "s"))
        return 0
    errs = check_registry(rows, derived)
    for e in errs:
        print("zscript tracker: " + e)
    print("zscript tracker: %d statuses come from FUA's code, %s" % (len(derived), "FAIL (registry --apply)" if errs else "ok"))
    return 1 if errs else 0


def cmd_regen(args):
    cfg = load_config()
    repo = uzdoom_repo()
    sha = repo.resolve(cfg["pin"])
    _pin, old = read_tsv()
    rows = build(repo, sha, old)
    write_all(sha, rows)
    report_change(old, rows)
    print("zscript tracker: %d rows at UZDoom %s" % (len(rows), sha[:10]))
    return 0


def diff_rows(old, new):
    """(added, removed, changed) between two row lists, by id; changed means UZDoom's declaration hash moved."""
    o = {r["id"]: r for r in old}
    n = {r["id"]: r for r in new}
    added = [n[i] for i in n if i not in o]
    removed = [o[i] for i in o if i not in n]
    changed = [n[i] for i in n if i in o and o[i]["hash"] != n[i]["hash"]]
    return added, removed, changed


def report_change(old, new, log=None):
    added, removed, changed = diff_rows(old, new)
    if not (added or removed or changed):
        return
    print("zscript tracker: %d added, %d removed, %d changed" % (len(added), len(removed), len(changed)))
    for title, rs in (("removed (a verdict was set)", [r for r in removed if r["status"] != "pending"]),
                      ("changed under a verdict, now stale", [r for r in changed if is_stale(r)])):
        if rs:
            print("  %s:" % title)
            for r in rs:
                print("    %-50s %s" % (r["id"], r["status"]))
                for line in (log(r["file"].rsplit(":", 1)[0]) if log else []):
                    print("      " + line)


def remote_head(repo, to):
    for rev in ([to] if to else ["origin/HEAD", "@{u}"]):
        try:
            return repo.resolve(rev)
        except RuntimeError:
            continue
    sys.exit("zscript tracker: cannot resolve the UZDoom revision to pull to (pass --to)")


def cmd_pull(args):
    cfg = load_config()
    repo = uzdoom_repo()
    print("zscript tracker: fetching UZDoom")
    repo.fetch()
    old_pin = repo.resolve(cfg["pin"])
    sha = remote_head(repo, args.to)
    _pin, old = read_tsv()
    rows = build(repo, sha, old)
    cache = {}

    def log(path):
        if path not in cache:
            out = vcs._text(repo.git("log", "--format=%h %s", "%s..%s" % (old_pin, sha), "--", path))
            cache[path] = [line for line in out.split("\n") if line][:8]
        return cache[path]
    write_all(sha, rows)
    cfg["pin"] = sha
    L.write_text(CONFIG, json.dumps(cfg, indent=1) + "\n")
    report_change(old, rows, log)
    print("zscript tracker: pin %s -> %s, %d rows" % (old_pin[:10], sha[:10], len(rows)))
    return 0


def check_rows(pin, rows, cfg_pin, prog):
    """The problems CI fails on, as strings; an empty list passes."""
    errs = []
    if not re.match(r"^[0-9a-f]{40}$", cfg_pin or ""):
        errs.append("config.json: pin is not a 40-hex UZDoom commit")
    if pin != cfg_pin:
        errs.append("zscript.tsv: header pin %s is not config.json's %s (run regen)" % (pin[:10], (cfg_pin or "")[:10]))
    ids = set()
    for n, r in enumerate(rows, 1):
        where = "zscript.tsv row %d (%s)" % (n, r["id"])
        if r["_nf"] != len(COLUMNS):
            errs.append("%s: %d fields, want %d" % (where, r["_nf"], len(COLUMNS)))
        if r["id"].lower() in ids:
            errs.append("%s: duplicate id" % where)
        ids.add(r["id"].lower())
        if kind_of(r["id"]) not in KINDS:
            errs.append("%s: unknown kind %r" % (where, kind_of(r["id"])))
        if r["status"] not in STATUSES:
            errs.append("%s: status %r is not one of %s" % (where, r["status"], ", ".join(STATUSES)))
        if not HASH.match(r["hash"]):
            errs.append("%s: hash %r is not 10 hex digits" % (where, r["hash"]))
        if r["status"] == "pending" and r["seen"] != "/":
            errs.append("%s: pending, so seen must be \"/\"" % where)
        if r["status"] != "pending" and not HASH.match(r["seen"]):
            errs.append("%s: a verdict needs the hash it was given against in seen (use mark)" % where)
    want = progress(pin, rows)
    if prog != want:
        errs.append("progress.json is stale (run fuactl tracker zscript progress)")
    return errs


def is_engine_field(row):
    """Whether a row is an engine field a script can write: a native, writable field of a world class or the globals."""
    if kind_of(row["id"]) != "field":
        return False
    owner = row["id"].split(":", 1)[1].split(".", 1)[0]
    flags = row["flags"].split()
    return owner in ENGINE_OWNERS and "native" in flags and "readonly" not in flags


def parse_netfields(text):
    """netfields.tsv's rows as dicts, each with its field count as _nf."""
    out = []
    for line in text.splitlines()[1:]:
        if line.strip():
            f = line.split("\t")
            row = {c: (f[i] if i < len(f) else "") for i, c in enumerate(NET_COLUMNS)}
            row["_nf"] = len(f)
            out.append(row)
    return out


def read_netfields(path=None):
    path = path or NETFIELDS
    if not os.path.exists(path):
        return []
    with open(path, encoding="utf-8") as fh:
        return parse_netfields(fh.read())


def check_netfields(rows, net):
    """The problems CI fails on in the schema's engine half: every engine field once, with a known carrier and audience."""
    errs = []
    want = [r["id"] for r in rows if is_engine_field(r)]
    have = collections.Counter(n["id"] for n in net)
    for i in want:
        if not have[i]:
            errs.append("netfields.tsv: engine field %s has no carrier and audience" % i)
    wanted = set(want)
    for n in net:
        where = "netfields.tsv (%s)" % n["id"]
        if n["_nf"] != len(NET_COLUMNS):
            errs.append("%s: %d fields, want %d" % (where, n["_nf"], len(NET_COLUMNS)))
        if n["id"] not in wanted:
            errs.append("%s: not a writable engine field" % where)
        if have[n["id"]] > 1:
            errs.append("%s: listed %d times" % (where, have[n["id"]]))
        if n["carrier"] not in CARRIERS:
            errs.append("%s: carrier %r is not one of %s" % (where, n["carrier"], ", ".join(CARRIERS)))
        if n["audience"] not in AUDIENCES:
            errs.append("%s: audience %r is not one of %s" % (where, n["audience"], ", ".join(AUDIENCES)))
        if (n["carrier"] == "none") != (n["audience"] == "server"):
            errs.append("%s: a field nothing carries goes to the server alone, and only such a field does" % where)
    return sorted(set(errs), key=errs.index)


def cmd_check(_args):
    cfg = load_config()
    pin, rows = read_tsv()
    prog = None
    if os.path.exists(PROGRESS):
        with open(PROGRESS, encoding="utf-8") as fh:
            prog = json.load(fh)
    errs = check_rows(pin, rows, cfg.get("pin"), prog) + check_netfields(rows, read_netfields())
    for e in errs:
        print("zscript tracker: " + e)
    stale = sum(1 for r in rows if is_stale(r))
    print("zscript tracker: %d rows, %s%s" % (len(rows), "FAIL" if errs else "ok",
                                              ", %d verdicts stale (next --stale)" % stale if stale else ""))
    return 1 if errs else 0


def cmd_progress(_args):
    pin, rows = read_tsv()
    L.write_text(PROGRESS, progress_text(progress(pin, rows)))
    p = progress(pin, rows)
    print("zscript tracker: %d rows, %s" % (p["rows"], ", ".join("%s %d" % kv for kv in p["status"].items())))
    return 0


def commit_history(path, folder=None, limit=6):
    """The last commits the UZDoom commit tracker lists for an upstream path, with their status there: (sha, status, title)."""
    folder = folder or L.ledger_dir(L.load_config()["uzdoom"])
    index = os.path.join(folder, "index.tsv")
    shas = []
    if os.path.exists(index):
        with open(index, encoding="utf-8") as fh:
            for line in fh:
                if line.startswith(path + "\t"):
                    shas = line.rstrip("\n").split("\t", 1)[1].split()[-limit:]
                    break
    if not shas:
        return []
    with open(os.path.join(folder, "coverage.tsv"), encoding="utf-8") as fh:
        rows = {r["sha"]: r for r in L.parse_rows(fh.read(), L.BASE_COLUMNS)}
    return [(s, rows[s]["status"] if s in rows else "?", rows[s]["title"] if s in rows else "") for s in shas]


def show(row, net=None):
    for c in COLUMNS:
        if row.get(c):
            print("%-10s %s" % (c, row[c]))
    for n in (read_netfields() if net is None else net):
        if n["id"] == row["id"]:
            print("%-10s %s to %s (%s)" % ("network", n["carrier"], n["audience"], n["note"]))
    if is_stale(row):
        print("%-10s UZDoom changed this since the verdict (%s -> %s); judge it again and mark it"
              % ("stale", row["seen"], row["hash"]))
    hist = commit_history(row["file"].rsplit(":", 1)[0])
    if hist:
        print("commits touching %s (commit tracker):" % row["file"].rsplit(":", 1)[0])
        for sha, status, title in hist:
            print("  %s %-9s %s" % (sha[:10], status, title))


def find(rows, pattern):
    return [r for r in rows if fnmatch.fnmatchcase(r["id"], pattern)]


def cmd_show(args):
    _pin, rows = read_tsv()
    hit = [r for r in rows if r["id"] == args.id] or [r for r in rows if r["id"].lower() == args.id.lower()]
    if not hit:
        sys.exit("zscript tracker: no row %s" % args.id)
    show(hit[0])
    return 0


def cmd_next(args):
    _pin, rows = read_tsv()
    pick = [r for r in rows if (is_stale(r) if args.stale else r["status"] == "pending")]
    if not pick:
        print("zscript tracker: nothing %s" % ("stale" if args.stale else "pending"))
        return 0
    show(pick[0])
    return 0


def cmd_list(args):
    _pin, rows = read_tsv()
    for r in find(rows, args.pattern or "*"):
        if args.status and r["status"] != args.status:
            continue
        if args.stale and not is_stale(r):
            continue
        print("%s\t%s" % (r["id"], r["status"]))
    return 0


LEFT = ("pending", "stub-cosmetic", "stub-gameplay")


def group_of(row, by):
    """The group a row counts under: its class (the owner in its id, else the id's name), its area, or its kind."""
    if by == "area":
        return row["area"] or "-"
    if by == "kind":
        return kind_of(row["id"])
    name = row["id"].split(":", 1)[1]
    return name.split(".", 1)[0]


def left_counts(rows, by):
    """[(group, rows left)] for the rows FUA lacks or stubs, most first and then by name."""
    counts = collections.Counter(group_of(r, by) for r in rows if r["status"] in LEFT)
    return sorted(counts.items(), key=lambda kv: (-kv[1], kv[0]))


def cmd_left(args):
    _pin, rows = read_tsv()
    counts = left_counts(rows, args.by)
    for group, n in counts[:args.top] if args.top else counts:
        print("%6d  %s" % (n, group))
    print("zscript tracker: %d rows left in %d groups" % (sum(n for _g, n in counts), len(counts)))
    return 0


def mark_rows(rows, pattern, status, note=None, append=False):
    """Set the verdict of every row matching pattern; returns the rows it changed."""
    hit = find(rows, pattern)
    for r in hit:
        r["status"] = status
        r["seen"] = "/" if status == "pending" else r["hash"]
        if note is not None:
            r["note"] = (r["note"] + " " + tidy(note)).strip() if append else tidy(note)
    return hit


def cmd_mark(args):
    pin, rows = read_tsv()
    hit = mark_rows(rows, args.pattern, args.status, args.note, args.append)
    if not hit:
        sys.exit("zscript tracker: no row matches %s" % args.pattern)
    write_all(pin, rows)
    print("zscript tracker: %d row%s marked %s" % (len(hit), "" if len(hit) == 1 else "s", args.status))
    return 0


def main(argv=None):
    ap = argparse.ArgumentParser(prog="tracker zscript", description=__doc__,
                                 formatter_class=argparse.RawDescriptionHelpFormatter)
    sub = ap.add_subparsers(dest="cmd", required=True)
    sub.add_parser("regen")
    p = sub.add_parser("pull")
    p.add_argument("--to", help="the UZDoom revision to move the pin to (default: its remote HEAD)")
    sub.add_parser("progress")
    sub.add_parser("check")
    p = sub.add_parser("next")
    p.add_argument("--stale", action="store_true")
    p = sub.add_parser("show")
    p.add_argument("id")
    p = sub.add_parser("list")
    p.add_argument("pattern", nargs="?")
    p.add_argument("--status", choices=STATUSES)
    p.add_argument("--stale", action="store_true")
    p = sub.add_parser("mark")
    p.add_argument("pattern")
    p.add_argument("status", choices=STATUSES)
    p.add_argument("--note")
    p.add_argument("--append", action="store_true", help="append --note to the existing note")
    p = sub.add_parser("registry")
    p.add_argument("--apply", action="store_true", help="write the statuses FUA's code gives into the rows")
    p = sub.add_parser("left")
    p.add_argument("--by", choices=("class", "area", "kind"), default="class")
    p.add_argument("--top", type=int, default=0, help="only the first N groups")
    args = ap.parse_args(argv)
    return {"regen": cmd_regen, "pull": cmd_pull, "progress": cmd_progress, "check": cmd_check, "next": cmd_next,
            "show": cmd_show, "list": cmd_list, "mark": cmd_mark, "registry": cmd_registry, "left": cmd_left}[args.cmd](args)


if __name__ == "__main__":
    sys.exit(main())
