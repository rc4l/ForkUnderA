"""
surface.py -- UZDoom's ZScript surface, and what FUA already has of each piece.

Pure functions over text, so tools/zscript_tracker_test.py covers them without a clone:

  read_dump(text)                  the ported compiler's symbol dump: classes, structs, enums, constants, fields, functions,
                                   properties and flags, with their qualifiers and hashes
  spell(syms, files)               each declaration's signature and spelling, read from its file at the line the dump gives
  resolve(syms)                    each member's effective scope and version from its class
  scan_natives / scan_fields / scan_classes / scan_cpp_flags / scan_cpp_props / scan_hooks / scan_keywords
                                   UZDoom's C++: where each native lives, where C++ calls into script, gated keywords
  scan_fua(files)                  FUA's tree: action functions, DECORATE variables, flags, properties, constants, actors, C++ classes
  fua_hint(row, uz, fua)           the one line saying where FUA already has a row's piece, or ""

zstracker.py feeds these the files of a UZDoom revision and of our checkout, and the dump the headless test binary
(tests/'s zandrox_tests_zscript) writes of the revision's script files.
"""
import hashlib
import re

# ---------------------------------------------------------------------------------------------
# Tokens

TOKEN = re.compile(r"""
    (?P<nl>\n)
  | (?P<ws>[ \t\r\f\v]+)
  | (?P<lc>//[^\n]*)
  | (?P<bc>/\*.*?(?:\*/|\Z))
  | (?P<str>"(?:\\.|[^"\\\n])*"?)
  | (?P<chr>'(?:\\.|[^'\\\n])*'?)
  | (?P<num>0[xX][0-9a-fA-F]+[uUlL]*|(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?[fF]?|\d+(?:[eE][+-]?\d+)?[uUlLfF]*)
  | (?P<id>[A-Za-z_]\w*)
  | (?P<pp>\#[^\n]*)
  | (?P<op>>>>=|<<=|>>=|\.\.\.|\.\.|::|->|<>=|~==|&&|\|\||<<|>>>|>>|\+\+|--|\*\*|[-+*/%&|^!=<>]=|.)
""", re.X | re.S)


class Tok:
    __slots__ = ("kind", "text", "line")

    def __init__(self, kind, text, line):
        self.kind, self.text, self.line = kind, text, line


def tokenize(text):
    """ZScript text -> tokens without comments, preprocessor lines or whitespace, each with its line."""
    out, line = [], 1
    for m in TOKEN.finditer(text):
        kind = m.lastgroup
        s = m.group()
        if kind in ("id", "num", "str", "chr", "op"):
            out.append(Tok(kind, s, line))
        line += s.count("\n")
    return out


def norm(toks):
    """Tokens -> one normalised line: what a hash or a signature sees, blind to spacing and comments."""
    return " ".join(t.text for t in toks)


def short_hash(text):
    return hashlib.sha1(text.encode("utf-8")).hexdigest()[:10]


def match_close(toks, i):
    """Index of the bracket closing toks[i] (one of ( [ {), or len(toks) when it never closes."""
    pairs = {"(": ")", "[": "]", "{": "}"}
    stack = [pairs[toks[i].text]]
    j = i + 1
    while j < len(toks) and stack:
        t = toks[j].text if toks[j].kind == "op" else ""
        if t in pairs:
            stack.append(pairs[t])
        elif stack and t == stack[-1]:
            stack.pop()
        j += 1
    return j - 1 if not stack else len(toks)


# ---------------------------------------------------------------------------------------------
# Declarations

# [rc4l] Flags the row's `flags` column keeps; scope, version and deprecation have columns of their own.
FLAG_WORDS = ("native", "static", "virtual", "override", "final", "action", "private", "protected", "vararg",
              "readonly", "internal", "transient", "meta", "abstract", "sealed", "unsafe", "norollback", "const")

# [rc4l] The dump's columns, as features/zscript/headless/symboldump.h writes them.
DUMP_COLUMNS = ("kind", "owner", "name", "file", "line", "flags", "scope", "version", "deprecated", "parent", "replaces",
                "parts", "hash")
AGGREGATES = ("class", "struct", "mixin")


def lower(t):
    return t.text.lower() if t.kind == "id" else t.text


def read_dump(text, prefix="wadsrc/static/"):
    """The ported compiler's symbol dump -> its declarations, named as the compiler's name table spells them."""
    syms = []
    for line in text.splitlines():
        if not line:
            continue
        s = dict(zip(DUMP_COLUMNS, line.split("\t")))
        parts = s.pop("parts")
        parts = parts.split(",") if parts else []
        s.update(file=prefix + s["file"], line=int(s["line"]), flags=set(s["flags"].split()), sig="")
        if s["kind"] == "enum":
            s["values"] = parts
        elif s["kind"] in ("prop", "flag"):
            s["fields"] = parts
        syms.append(s)
    return syms


# [rc4l] The words just before a declaration's name that say it is one of its kind.
NAME_AFTER = {"class": ("class",), "struct": ("struct",), "mixin": ("class",), "enum": ("enum",),
              "prop": ("property",), "flag": ("flagdef", "internal")}


def names_it(kind, toks, k):
    """Whether toks[k], already the declaration's name, sits where a declaration of that kind puts its name."""
    before = lower(toks[k - 1]) if k > 0 else ""
    after = toks[k + 1].text if k + 1 < len(toks) else ""
    if kind in NAME_AFTER:
        return before in NAME_AFTER[kind]
    if kind == "fn":
        return after == "("
    if kind == "const":
        return before in ("const", "]") or after == "["
    # [rc4l] A field's name ends the head or comes before a comma, its array size or an initialiser, never its type.
    return after in ("", ",", "[", "=")


def dotted_after(head, word):
    """The dotted name after the first `word` token of a head, as a class head names its parent or what it replaces."""
    for k, t in enumerate(head):
        if lower(t) == word:
            names, k = [], k + 1
            while k < len(head) and head[k].kind == "id":
                names.append(head[k].text)
                k += 2 if k + 1 < len(head) and head[k + 1].text == "." else len(head)
            return ".".join(names)
    return ""


def head_end(toks, i, kind):
    """Where the head starting at toks[i] ends: its ; or, past a constant's braces, the { that opens a body."""
    stops = (";",) if kind in ("const", "field", "prop", "flag") else (";", "{")
    while i < len(toks):
        t = toks[i]
        if t.kind == "op" and t.text in stops:
            return i
        if t.kind == "op" and t.text in ("(", "[", "{"):
            i = match_close(toks, i)
        i += 1
    return i


def head_at(toks, line, kind, name):
    """(head tokens, name token) of the declaration of that kind and name starting on a line, or None."""
    starts = [i for i, t in enumerate(toks) if t.line == line and (i == 0 or toks[i - 1].line != line
                                                                     or toks[i - 1].text in (";", "{", "}"))]
    want = name.lower()
    for i in starts:
        head = toks[i:head_end(toks, i, kind)]
        for k, t in enumerate(head):
            if t.kind == "id" and t.text.lower() == want and names_it(kind, head, k):
                return head, t
    return None


def spell(syms, files):
    """Give each declaration its signature and its name and owner as its file spells them, which the dump cannot."""
    toks_of = {}
    for s in syms:
        if s["file"] not in toks_of:
            toks_of[s["file"]] = tokenize(files.get(s["file"], ""))
        found = head_at(toks_of[s["file"]], s["line"], s["kind"], s["name"])
        if found is None:
            continue
        head, name = found
        s["name"] = name.text
        if s["kind"] == "class":
            s["parent"], s["replaces"] = dotted_after(head, ":"), dotted_after(head, "replaces")
        s["sig"] = norm(head) + (" { %d values }" % len(s["values"]) if s["kind"] == "enum" else "")
    spelled = {}
    for s in syms:
        if s["owner"]:
            s["owner"] = ".".join(spelled.get(".".join(s["owner"].lower().split(".")[:n + 1]), part)
                                  for n, part in enumerate(s["owner"].split(".")))
        if s["kind"] in AGGREGATES:
            # [rc4l] A nested struct's row is named by its whole path, as its members' owner is.
            s["name"] = s["owner"] + "." + s["name"] if s["owner"] else s["name"]
            s["owner"] = ""
            spelled[s["name"].lower()] = s["name"].split(".")[-1]
    return syms


def include_list(text):
    """zscript.txt -> (its version, the files it includes, in order)."""
    m = re.search(r'^\s*version\s+"([^"]+)"', text, re.M)
    return (m.group(1) if m else ""), re.findall(r'^\s*#include\s+"([^"]+)"', text, re.M)


def resolve(syms):
    """Give each member its class's scope and version where it names none, as the compiler does."""
    heads = {}
    for s in syms:
        if s["kind"] in ("class", "struct", "mixin"):
            heads.setdefault(s["name"].lower(), s)
    for s in syms:
        head = heads.get(s["owner"].lower()) if s["owner"] else None
        if head is None:
            continue
        if not s["scope"] and s["kind"] in ("fn", "field"):
            s["scope"] = head["scope"]
        if not s["version"]:
            s["version"] = head["version"]
    return syms


# ---------------------------------------------------------------------------------------------
# UZDoom's C++

def strip_prefix(cpp):
    """A C++ class or struct name -> the script name UZDoom registers it under (AActor -> Actor, _Screen -> Screen)."""
    return cpp[1:] if cpp else cpp


def line_of(text, pos):
    return text.count("\n", 0, pos) + 1


C_NOISE = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|//[^\n]*|/\*.*?(?:\*/|\Z)', re.S)


def strip_c_comments(text):
    """C++ text with its comments blanked and its lines kept, so a commented-out macro is not read as live."""
    def blank(m):
        t = m.group()
        return t if t[0] in "\"'" else re.sub(r"[^\n]", " ", t)
    return C_NOISE.sub(blank, text)


NATIVE = re.compile(r"\bDEFINE_ACTION_FUNCTION(?:_NATIVE0?)?\s*\(\s*(\w+)\s*,\s*(\w+)")


def scan_natives(path, text):
    """{(class, function) lowercased: (C++ class, 'path:line')} for each native function UZDoom's C++ defines.

    One defined inside a macro, for classes the macro stamps out, is keyed ('*', function) with no C++ class.
    """
    out = {}
    for m in NATIVE.finditer(text):
        eol = text.find("\n", m.end())
        loc = "%s:%d" % (path, line_of(text, m.start()))
        if text[m.end():eol if eol >= 0 else len(text)].rstrip().endswith("\\"):
            out.setdefault(("*", m.group(2).lower()), ("", loc))
        else:
            out[(strip_prefix(m.group(1)).lower(), m.group(2).lower())] = (m.group(1), loc)
    return out


def actor_classes(syms):
    """The lowercased names of Actor and every class that descends from it, from the parsed class headers."""
    parent = {s["name"].lower(): s.get("parent", "").lower() for s in syms if s["kind"] == "class"}
    out = set()
    for name in parent:
        seen, cur = set(), name
        while cur and cur not in seen:
            if cur == "actor":
                out.add(name)
                break
            seen.add(cur)
            cur = parent.get(cur, "")
    return out


FIELD = re.compile(r"\bDEFINE_(FIELD|FIELD_X|FIELD_UNSIZED|FIELD_NAMED|FIELD_NAMED_X|FIELD_X_BIT|FIELD_BIT|"
                   r"FIELD_NAMED_UNSIZED|FIELD_FIXED|FIELD_BAM|GLOBAL|GLOBAL_NAMED|GLOBAL_UNSIZED)\s*\(([^)]*)\)")


def field_key(macro, args):
    """A DEFINE_FIELD*/DEFINE_GLOBAL* use -> (script class, script name, C++ class, C++ member)."""
    a = [x.strip() for x in args.split(",")]
    if macro in ("GLOBAL", "GLOBAL_UNSIZED"):
        return "_", a[0], "", a[0]
    if macro == "GLOBAL_NAMED":
        return "_", a[1], "", a[0]
    if macro in ("FIELD_X", "FIELD_UNSIZED", "FIELD_X_BIT"):
        return a[0], a[2], a[1], a[2]
    if macro == "FIELD_NAMED_X":
        return a[0], a[3], a[1], a[2]
    if macro in ("FIELD_NAMED", "FIELD_NAMED_UNSIZED", "FIELD_BIT", "FIELD_FIXED", "FIELD_BAM"):
        return strip_prefix(a[0]), a[2], a[0], a[1]
    return strip_prefix(a[0]), a[1], a[0], a[1]


def scan_fields(path, text):
    """{(class, field) lowercased: (C++ class, C++ member, 'path:line')} for each field UZDoom's C++ exports."""
    out = {}
    for m in FIELD.finditer(text):
        cls, name, icls, member = field_key(m.group(1), m.group(2))
        out[(cls.lower(), name.lower())] = (icls, member, "%s:%d" % (path, line_of(text, m.start())))
    return out


def binds_zscript(path, text):
    """Whether a file of FUA's C++ binds natives to script: ZScript's own code, or a file that includes its VM, since
    DECORATE's action functions use a macro of the same name and never include it. Tests' fixtures bind nothing."""
    if not path.endswith(".cpp") or path.endswith(("_test.cpp", "_zstest.cpp")):
        return False
    return "/features/zscript/" in path or '#include "features/zscript/vm/vm.h"' in text


IMPLEMENT = re.compile(r"\bIMPLEMENT_(?:POINTY_|ABSTRACT_|ABSTRACT_POINTY_)?CLASS\s*\(\s*(\w+)")


def scan_classes(path, text):
    """{script class lowercased: (C++ class, 'path:line')} for each class UZDoom's or FUA's C++ implements."""
    return {strip_prefix(m.group(1)).lower(): (m.group(1), "%s:%d" % (path, line_of(text, m.start())))
            for m in IMPLEMENT.finditer(text)}


FLAG_TABLE = re.compile(r"\bFFlagDef\s+(\w+?)FlagDefs\s*\[")
FLAG = re.compile(r"\bDEFINE_(FLAG|FLAG2|PROTECTED_FLAG|PROTECTED_FLAG2|FLAG2_DEPRECATED|DEPRECATED_FLAG|DUMMY_FLAG)"
                  r"\s*\(([^)]*)\)")


def scan_cpp_flags(path, text):
    """{(class, flag) lowercased: (class, flag, 'path:line', deprecated)} for each actor flag a C++ table defines."""
    out = {}
    tables = [(m.start(), m.group(1)) for m in FLAG_TABLE.finditer(text)]
    for m in FLAG.finditer(text):
        a = [x.strip() for x in m.group(2).split(",")]
        macro = m.group(1)
        if macro in ("DEPRECATED_FLAG", "DUMMY_FLAG"):
            table = [name for pos, name in tables if pos < m.start()]
            cls, name = (re.sub(r"^(Internal|More)", "", table[-1]) if table else "") or "Actor", a[0]
        elif macro in ("FLAG2", "PROTECTED_FLAG2", "FLAG2_DEPRECATED"):
            cls, name = strip_prefix(a[2]), a[1]
        else:
            cls, name = strip_prefix(a[2]), a[1]
        dep = macro in ("DEPRECATED_FLAG", "DUMMY_FLAG", "FLAG2_DEPRECATED")
        out[(cls.lower(), name.lower())] = (cls, name, "%s:%d" % (path, line_of(text, m.start())), dep)
    return out


PROP = re.compile(r"^\s*DEFINE_(PROPERTY|CLASS_PROPERTY|INFO_PROPERTY|CLASS_PROPERTY_PREFIX)\s*\(([^)]*)\)", re.M)


def scan_cpp_props(path, text):
    """{(class or prefix, property) lowercased: (class, property, 'path:line')} for each C++ actor property."""
    out = {}
    for m in PROP.finditer(text):
        a = [x.strip() for x in m.group(2).split(",")]
        loc = "%s:%d" % (path, line_of(text, m.start()))
        if m.group(1) == "CLASS_PROPERTY_PREFIX":
            out[(a[0].lower(), a[1].lower())] = (a[0], a[1], loc)
            out.setdefault((a[3].lower(), a[1].lower()), (a[3], a[1], loc))
        else:
            out[(a[2].lower(), a[0].lower())] = (a[2], a[0], loc)
    return out


HOOK = re.compile(r"\b(IFVIRTUAL|IFVIRTUALPTR|IFVIRTUALPTRNAME|IFOVERRIDENVIRTUALPTRNAME|IFVM)\s*\(([^)]*)\)"
                  r"|\bFindFunction\s*\(\s*&\s*\w+\s*,\s*(NAME_\w+|\"\w+\")\s*,\s*(NAME_\w+|\"\w+\")\s*\)")


def name_arg(a):
    """NAME_Inventory, "Inventory" or AInventory as a hook macro takes it -> Inventory."""
    a = a.strip()
    if a.startswith("NAME_"):
        return a[5:]
    if a.startswith('"'):
        return a.strip('"')
    return a


def enclosing_function(lines, index):
    """The C++ function a line sits in: the nearest unindented line above it that opens a parameter list."""
    for k in range(index, -1, -1):
        s = lines[k]
        if not s or s[0] in " \t#/{}" or "(" not in s or s.rstrip().endswith(";"):
            continue
        m = re.search(r"([~\w]+(?:::[~\w]+)*)\s*\(", s)
        if m:
            if m.group(1).startswith("DEFINE_ACTION_FUNCTION"):
                inner = re.search(r"\(\s*(\w+)\s*,\s*(\w+)", s)
                return "%s.%s" % (strip_prefix(inner.group(1)), inner.group(2)) if inner else m.group(1)
            return m.group(1)
    return ""


def scan_hooks(path, text):
    """[(script class, function, form, 'path:line', enclosing C++ function)] for each place C++ calls into script."""
    out, lines = [], text.split("\n")
    for m in HOOK.finditer(text):
        if m.group(1):
            form = m.group(1)
            a = [x.strip() for x in m.group(2).split(",")]
            if form in ("IFVIRTUAL", "IFVM"):
                cls, fn = a[0], a[1]
            else:
                cls, fn = a[1], a[2]
            cls = name_arg(cls)
            if form in ("IFVIRTUAL", "IFVIRTUALPTR"):
                cls = strip_prefix(cls)
        else:
            form, cls, fn = "FindFunction", name_arg(m.group(3)), name_arg(m.group(4))
        ln = line_of(text, m.start())
        if lines[ln - 1].lstrip().startswith("#define"):
            continue
        out.append((cls, name_arg(fn), form, "%s:%d" % (path, ln), enclosing_function(lines, ln - 1)))
    return out


KEYWORD = re.compile(r"^\s*'(\w+)'\s*\{\s*RET\(\s*ParseVersion\s*>=\s*MakeVersion\((\d+)\s*,\s*(\d+)(?:\s*,\s*(\d+))?\)",
                     re.M)


def scan_keywords(path, text):
    """[(keyword, 'major.minor.rev', 'path:line')] for each keyword the scanner gates on the declared version."""
    return [(m.group(1), "%s.%s.%s" % (m.group(2), m.group(3), m.group(4) or "0"),
             "%s:%d" % (path, line_of(text, m.start()))) for m in KEYWORD.finditer(text)]


# ---------------------------------------------------------------------------------------------
# FUA's tree

FUA_ACTION = re.compile(r"\bDEFINE_ACTION_FUNCTION(?:_PARAMS)?\s*\(\s*(\w+)\s*,\s*(\w+)")
FUA_VAR = re.compile(r"\bDEFINE_(?:EXT_)?MEMBER_VARIABLE(?:_ALIAS)?\s*\(\s*(\w+)")
DECORATE_ACTOR = re.compile(r"^\s*actor\s+(\w+)", re.M | re.I)
DECORATE_CONST = re.compile(r"^\s*const\s+(?:int|float|fixed)\s+(\w+)\s*=", re.M | re.I)
CPP_AGGREGATE = re.compile(r"^(?:class|struct)\s+(?:\w+\s+)*?(\w+)\s*(?::[^;{]*)?\{?\s*$", re.M)


def cpp_members(text, start):
    """{member: line} of the class or struct whose head ends at `start`: the names declared at its top depth."""
    brace = text.find("{", start)
    if brace < 0:
        return {}
    members, depth, i, line = {}, 0, brace, line_of(text, brace)
    stmt_start = brace + 1
    while i < len(text):
        c = text[i]
        if c == "\n":
            line += 1
        elif c == "{":
            depth += 1
            if depth == 1:
                stmt_start = i + 1
        elif c == "}":
            depth -= 1
            if depth == 0:
                break
            if depth == 1:
                stmt_start = i + 1
        elif c == ";" and depth == 1:
            stmt = re.sub(r"//[^\n]*|/\*.*?\*/", " ", text[stmt_start:i], flags=re.S)
            stmt = re.sub(r"^\s*(?:public|private|protected)\s*:", " ", stmt.strip())
            if "(" not in stmt and not stmt.lstrip().startswith(("typedef", "using", "friend", "enum", "static_assert")):
                stmt = re.sub(r"\[[^\]]*\]|=[^,]*|:\s*\d+", " ", stmt)
                for part in stmt.split(","):
                    ids = re.findall(r"[A-Za-z_]\w*", part)
                    if ids:
                        members.setdefault(ids[-1], line)
            stmt_start = i + 1
        i += 1
    return members


def scan_fua(files):
    """FUA's tree {path: text} -> what each kind of row can be matched against, by lowercased name."""
    fua = dict(actions={}, vars={}, flags={}, props={}, consts={}, actors={}, classes={}, aggregates={})
    for path, text in files.items():
        low = path.lower()
        if low.endswith((".cpp", ".h", ".hpp")):
            text = strip_c_comments(text)
        if low.endswith(".cpp"):
            for m in FUA_ACTION.finditer(text):
                fua["actions"].setdefault(m.group(2).lower(), "%s:%d" % (path, line_of(text, m.start())))
            for m in FUA_VAR.finditer(text):
                fua["vars"].setdefault(m.group(1).lower(), "%s:%d" % (path, line_of(text, m.start())))
            for key, (cls, name, loc, _dep) in scan_cpp_flags(path, text).items():
                fua["flags"].setdefault(key, loc)
            for key, (cls, name, loc) in scan_cpp_props(path, text).items():
                fua["props"].setdefault(key, loc)
            for key, val in scan_classes(path, text).items():
                fua["classes"].setdefault(val[0], val[1])
        if low.endswith((".h", ".hpp")):
            for m in CPP_AGGREGATE.finditer(text):
                fua["aggregates"].setdefault(m.group(1), ("%s:%d" % (path, line_of(text, m.start())),
                                                          cpp_members(text, m.start(1))))
        if low.endswith(".txt") and "/actors/" in low.replace("\\", "/"):
            for m in DECORATE_ACTOR.finditer(text):
                fua["actors"].setdefault(m.group(1).lower(), "%s:%d" % (path, line_of(text, m.start())))
            for m in DECORATE_CONST.finditer(text):
                fua["consts"].setdefault(m.group(1).lower(), "%s:%d" % (path, line_of(text, m.start())))
    return fua


def fua_hint(row, uz, fua):
    """Where FUA already has a row's piece, as 'what path:line', or "" when nothing of the same name exists."""
    kind, owner, name = row["kind"], row["owner"].lower(), row["name"].lower()
    if kind == "fn":
        return "action " + fua["actions"][name] if owner in uz["actors"] and name in fua["actions"] else ""
    if kind == "field":
        if owner == "actor" and name in fua["vars"]:
            return "var " + fua["vars"][name]
        cpp = uz["fields"].get((owner, name))
        if cpp and cpp[0] in fua["aggregates"]:
            members = fua["aggregates"][cpp[0]][1]
            if cpp[1] in members:
                return "member %s:%d" % (fua["aggregates"][cpp[0]][0].rsplit(":", 1)[0], members[cpp[1]])
        return ""
    if kind in ("class", "struct"):
        cpp = uz["cpp_names"].get(name)
        if cpp and cpp in fua["classes"]:
            return "class " + fua["classes"][cpp]
        if cpp and cpp in fua["aggregates"]:
            return kind + " " + fua["aggregates"][cpp][0]
        if name in fua["actors"]:
            return "decorate " + fua["actors"][name]
        return ""
    if kind == "flag" and (owner, name) in fua["flags"]:
        return "flag " + fua["flags"][(owner, name)]
    if kind == "prop" and (owner, name) in fua["props"]:
        return "prop " + fua["props"][(owner, name)]
    if kind == "const" and name in fua["consts"]:
        return "const " + fua["consts"][name]
    if kind == "enum":
        values = row.get("values") or []
        have = sum(1 for v in values if v.lower() in fua["consts"])
        return "consts %d/%d" % (have, len(values)) if have else ""
    return ""
