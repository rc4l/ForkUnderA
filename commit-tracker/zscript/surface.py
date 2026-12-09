"""
surface.py -- UZDoom's ZScript surface, and what FUA already has of each piece.

Pure functions over text, so tools/zscript_tracker_test.py covers them without a clone:

  parse_zscript(path, text)        classes, structs, enums, constants, fields, functions, properties, flags of one .zs file
  resolve(syms)                    each member's effective scope and version from its class
  scan_natives / scan_fields / scan_classes / scan_cpp_flags / scan_cpp_props / scan_hooks / scan_keywords
                                   UZDoom's C++: where each native lives, where C++ calls into script, gated keywords
  scan_fua(files)                  FUA's tree: action functions, DECORATE variables, flags, properties, constants, actors, C++ classes
  fua_hint(row, uz, fua)           the one line saying where FUA already has a row's piece, or ""

zstracker.py feeds these the files of a UZDoom revision and of our checkout.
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


def split_top(toks, sep=",", angles=False):
    """Split tokens on `sep` outside brackets (and outside <...> when `angles`), as type lists need."""
    parts, cur, depth, angle = [], [], 0, 0
    for t in toks:
        s = t.text if t.kind == "op" else ""
        if s in ("(", "[", "{"):
            depth += 1
        elif s in (")", "]", "}"):
            depth -= 1
        elif angles and s == "<":
            angle += 1
        elif angles and s in (">", ">>", ">>>"):
            angle = max(0, angle - len(s))
        if s == sep and depth == 0 and angle == 0:
            parts.append(cur)
            cur = []
        else:
            cur.append(t)
    parts.append(cur)
    return parts


# ---------------------------------------------------------------------------------------------
# Declarations

# [rc4l] Words that qualify a declaration rather than name its type; the ones in ARG_MODIFIERS take a bracketed argument.
MODIFIERS = {"native", "static", "virtual", "override", "final", "action", "private", "protected", "clearscope",
             "play", "ui", "virtualscope", "vararg", "deprecated", "version", "readonly", "internal", "transient",
             "meta", "abstract", "sealed", "unsafe", "norollback", "latent"}
ARG_MODIFIERS = {"action", "deprecated", "version", "sealed", "unsafe"}
SCOPES = ("play", "ui", "clearscope", "virtualscope")
# [rc4l] Flags the row's `flags` column keeps; scope, version and deprecation have columns of their own.
FLAG_WORDS = ("native", "static", "virtual", "override", "final", "action", "private", "protected", "vararg",
              "readonly", "internal", "transient", "meta", "abstract", "sealed", "unsafe", "norollback", "const")


def lower(t):
    return t.text.lower() if t.kind == "id" else t.text


def str_arg(toks):
    """The first string literal inside a modifier's brackets, unquoted."""
    for t in toks:
        if t.kind == "str":
            return t.text.strip('"')
    return ""


def read_modifiers(toks):
    """(flags, scope, version, deprecated, rest): a declaration head's qualifiers, and the tokens that are not."""
    flags, scope, version, deprecated, rest = set(), "", "", "", []
    i = 0
    while i < len(toks):
        t = toks[i]
        w = lower(t)
        if t.kind == "id" and w in MODIFIERS:
            arg = []
            if w in ARG_MODIFIERS and i + 1 < len(toks) and toks[i + 1].text == "(":
                end = match_close(toks, i + 1)
                arg = toks[i + 2:end]
                i = end
            if w in SCOPES:
                scope = w
            elif w == "version":
                version = str_arg(arg)
            elif w == "deprecated":
                deprecated = str_arg(arg) or "yes"
            else:
                flags.add(w)
        else:
            rest.append(t)
        i += 1
    return flags, scope, version, deprecated, rest


def sym(kind, owner, name, toks, path, line, sig=None, **extra):
    s = dict(kind=kind, owner=owner, name=name, file=path, line=line, sig=sig if sig is not None else norm(toks),
             hash=short_hash(norm(toks)), flags=set(), scope="", version="", deprecated="")
    s.update(extra)
    return s


class Parser:
    """Walks one file's tokens, keeping each declaration and skipping bodies, Default blocks and States."""

    def __init__(self, path, toks):
        self.path, self.toks, self.syms = path, toks, []

    def until(self, i, *stops):
        """Index of the first token from i that is one of `stops`, at bracket depth 0."""
        while i < len(self.toks):
            s = self.toks[i].text
            if self.toks[i].kind == "op" and s in stops:
                return i
            if self.toks[i].kind == "op" and s in ("(", "[", "{"):
                i = match_close(self.toks, i)
            i += 1
        return len(self.toks)

    def top(self):
        i = 0
        while i < len(self.toks):
            i = self.decl(i, "", top=True)
        return self.syms

    def decl(self, i, owner, top=False):
        """Read one declaration at i (top level or inside `owner`), returning where the next one starts."""
        t, toks = self.toks[i], self.toks
        w = lower(t)
        if t.kind == "op":
            return i + 1
        nxt = toks[i + 1] if i + 1 < len(toks) else None
        if w in ("class", "struct") and nxt is not None and nxt.kind == "id":
            return self.aggregate(i, owner, w)
        if w in ("extend", "mixin") and nxt is not None and lower(nxt) in ("class", "struct") and i + 2 < len(toks):
            return self.aggregate(i + 1, owner, "mixin" if w == "mixin" else None)
        if w == "enum":
            return self.enum(i, owner)
        if w == "const":
            end = self.until(i, ";")
            name = toks[i + 1].text if nxt is not None and nxt.kind == "id" else ""
            self.syms.append(sym("const", owner, name, toks[i:end], self.path, t.line))
            return end + 1
        if w == "static" and nxt is not None and lower(nxt) == "const":
            end = self.until(i, ";")
            body = toks[i:end]
            names = [b.text for k, b in enumerate(body[:-1]) if b.kind == "id" and body[k + 1].text == "["]
            self.syms.append(sym("const", owner, names[0] if names else "", body, self.path, t.line))
            return end + 1
        if w == "version" and top:
            return i + 2
        if top:
            return i + 1
        if w in ("default",) and nxt is not None and nxt.text == "{":
            return match_close(toks, i + 1) + 1
        if w == "states":
            j = i + 1
            if j < len(toks) and toks[j].text == "(":
                j = match_close(toks, j) + 1
            return match_close(toks, j) + 1 if j < len(toks) and toks[j].text == "{" else j
        if w in ("property", "flagdef"):
            end = self.until(i, ";")
            if w == "property" and nxt is not None and lower(nxt) == "prefix":
                return end + 1
            kind = "prop" if w == "property" else "flag"
            fields = [b.text for b in toks[i + 3:end] if b.kind == "id"]
            self.syms.append(sym(kind, owner, nxt.text if nxt is not None else "", toks[i:end], self.path, t.line,
                                 fields=fields))
            return end + 1
        if w == "mixin":
            return self.until(i, ";") + 1
        return self.member(i, owner)

    def aggregate(self, i, owner, kind):
        """class/struct NAME ... { body } -- or extend/mixin forms, where `kind` is None/'mixin'."""
        toks = self.toks
        word = lower(toks[i])
        name_tok = toks[i + 1]
        name = name_tok.text if not owner else owner + "." + name_tok.text
        brace = self.until(i, "{", ";")
        head = toks[i:brace]
        if kind is not None:
            flags, scope, version, deprecated, rest = read_modifiers(head[2:])
            parent, replaces = "", ""
            for k, r in enumerate(rest):
                if r.text == ":" and k + 1 < len(rest):
                    parent = rest[k + 1].text
                if lower(r) == "replaces" and k + 1 < len(rest):
                    replaces = rest[k + 1].text
            s = sym(kind if kind == "mixin" else word, "", name, head, self.path, toks[i].line,
                    parent=parent, replaces=replaces)
            s.update(flags=flags, scope=scope, version=version, deprecated=deprecated)
            self.syms.append(s)
        if brace >= len(toks) or toks[brace].text == ";":
            return brace + 1
        close = match_close(toks, brace)
        j = brace + 1
        while j < close:
            j = self.decl(j, name)
        return close + 1

    def enum(self, i, owner):
        toks = self.toks
        brace = self.until(i, "{", ";")
        if brace >= len(toks) or toks[brace].text == ";":
            return brace + 1
        close = match_close(toks, brace)
        name = toks[i + 1].text if toks[i + 1].kind == "id" else ""
        values = [p[0].text for p in split_top(toks[brace + 1:close]) if p and p[0].kind == "id"]
        sig = norm(toks[i:brace]) + " { %d values }" % len(values)
        self.syms.append(sym("enum", owner, name, toks[i:close + 1], self.path, toks[i].line, sig=sig, values=values))
        return close + 1

    def member(self, i, owner):
        """A field list or a function: whichever comes first, a name followed by ( or a ; at depth 0."""
        toks = self.toks
        j = i
        while j < len(toks):
            t = toks[j]
            if t.kind == "op" and t.text in (";", "}"):
                return self.fields(i, j, owner)
            if t.kind == "op" and t.text == "{":
                return match_close(toks, j) + 1
            if t.kind == "op" and t.text in ("(", "["):
                j = match_close(toks, j) + 1
                continue
            if t.kind == "id" and j + 1 < len(toks) and toks[j + 1].text == "(":
                if lower(t) in ARG_MODIFIERS:
                    j = match_close(toks, j + 1) + 1
                    continue
                return self.function(i, j, owner)
            j += 1
        return j

    def fields(self, i, end, owner):
        head = self.toks[i:end]
        flags, scope, version, deprecated, rest = read_modifiers(head)
        for part in split_top(rest, ",", angles=True):
            cut = next((n for n, t in enumerate(part) if t.text == "["), len(part))
            names = [t for t in part[:cut] if t.kind == "id"]
            if not names:
                continue
            s = sym("field", owner, names[-1].text, head, self.path, names[-1].line)
            s["hash"] = short_hash(norm(head) + "|" + names[-1].text)
            s.update(flags=flags, scope=scope, version=version, deprecated=deprecated)
            self.syms.append(s)
        return end + 1

    def function(self, i, name_at, owner):
        toks = self.toks
        close = match_close(toks, name_at + 1)
        j = close + 1
        while j < len(toks) and not (toks[j].kind == "op" and toks[j].text in (";", "{", "}")):
            j += 1
        head = toks[i:j]
        flags, scope, version, deprecated, _ = read_modifiers(toks[i:name_at])
        if any(lower(t) == "const" for t in toks[close + 1:j]):
            flags.add("const")
        end = j
        if j < len(toks) and toks[j].text == "{":
            end = match_close(toks, j)
        s = sym("fn", owner, toks[name_at].text, toks[i:end + 1], self.path, toks[name_at].line, sig=norm(head))
        s.update(flags=flags, scope=scope, version=version, deprecated=deprecated)
        self.syms.append(s)
        return end + 1


def parse_zscript(path, text):
    """One .zs file -> its declarations, each a dict with kind, owner, name, file, line, sig, hash and qualifiers."""
    return Parser(path, tokenize(text)).top()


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
                   r"FIELD_NAMED_UNSIZED|GLOBAL|GLOBAL_NAMED|GLOBAL_UNSIZED)\s*\(([^)]*)\)")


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
    if macro in ("FIELD_NAMED", "FIELD_NAMED_UNSIZED", "FIELD_BIT"):
        return strip_prefix(a[0]), a[2], a[0], a[1]
    return strip_prefix(a[0]), a[1], a[0], a[1]


def scan_fields(path, text):
    """{(class, field) lowercased: (C++ class, C++ member, 'path:line')} for each field UZDoom's C++ exports."""
    out = {}
    for m in FIELD.finditer(text):
        cls, name, icls, member = field_key(m.group(1), m.group(2))
        out[(cls.lower(), name.lower())] = (icls, member, "%s:%d" % (path, line_of(text, m.start())))
    return out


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
