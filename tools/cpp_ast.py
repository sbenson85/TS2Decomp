#!/usr/bin/env python3
"""The one place our tools parse C++: tree-sitter-cpp set up for this code base (mutate_schemata.py, mutgen.py, shape.py,
cppblocks.py, auditlint.py).

    src = parse_cpp(text)          # cached; src.root is the tree's root node
    src.span(node)                 # (start, end) of the node in `text`, in characters
    src.byte_to_char / src.char_to_byte, src.row_of(char offset), text_of(node), walk(node), named(node)
    blank_literals(text)           # `text` with comments and literals turned into spaces (same length, same lines)
    blank_code(text)               # the same with preprocessor directives blanked too, and the literals' quotes kept
    outline(text)                  # [Scope]: its namespaces, classes, functions, class members, however broken the rest
    Piece(text, start, end)        # a part of it (one function) parsed on its own; local_type(node, name) in it

tree-sitter works on UTF-8 bytes; every offset a tool shows or edits with is a character offset in the text it passed.
MSVC calling-convention keywords, which the grammar puts in places it can't parse, are blanked to spaces of equal length
before parsing, so offsets are unaffected and `text_of` shows spaces for them.

The parser recovers from what it doesn't know (our TS2_OWNED_STATIC macros, `x->Foo::~Foo()`): the tree around an ERROR
node is mostly good, so a tool should ask `has_error` of the node it cares about, never of the root. Where a tool needs
every function of a file it uses outline() and Piece, which an error elsewhere can't reach.
"""
import re
from bisect import bisect_right
from collections import namedtuple
from functools import lru_cache

import tree_sitter
import tree_sitter_cpp
from tree_sitter import QueryCursor

LANGUAGE = tree_sitter.Language(tree_sitter_cpp.language())
_PARSER = tree_sitter.Parser(LANGUAGE)

_MSVC_CALLCONV = re.compile(rb"\b__(?:thiscall|fastcall|stdcall|cdecl|vectorcall)\b")
_PREPROC_PREFIX = "preproc_"
_CASTS = {"static_cast", "reinterpret_cast", "const_cast", "dynamic_cast", "bit_cast"}


def sanitize(data):
    """`data` (UTF-8 bytes) with MSVC calling-convention tokens blanked to spaces of equal length."""
    return _MSVC_CALLCONV.sub(lambda m: b" " * len(m.group(0)), data)


def parse_bytes(data):
    """The uncached tree of `data` (for short probe snippets)."""
    return _PARSER.parse(sanitize(data))


class Source:
    """A parsed text: its UTF-8 `data`, its `tree` and `root`, and the byte <-> character <-> line mappings."""

    def __init__(self, text):
        self.text = text
        self.data = text.encode("utf-8")
        self.tree = parse_bytes(self.data)
        self.ascii_only = len(self.data) == len(text)
        self._line_bytes = self._line_chars = None

    @property
    def root(self):
        return self.tree.root_node

    def _lines(self):
        if self._line_bytes is None:
            self._line_bytes = [0] + [m.end() for m in re.finditer(rb"\n", self.data)]
            self._line_chars = [0] + [m.end() for m in re.finditer("\n", self.text)]
        return self._line_bytes, self._line_chars

    def char_to_byte(self, at):
        if self.ascii_only:
            return at
        in_bytes, in_chars = self._lines()
        row = bisect_right(in_chars, at) - 1
        return in_bytes[row] + len(self.text[in_chars[row]:at].encode("utf-8"))

    def byte_to_char(self, at):
        if self.ascii_only:
            return at
        in_bytes, in_chars = self._lines()
        row = bisect_right(in_bytes, at) - 1
        return in_chars[row] + len(self.data[in_bytes[row]:at].decode("utf-8"))

    def row_of(self, at):
        """The 0-based line of character offset `at`."""
        return bisect_right(self._lines()[1], at) - 1

    def line_span(self, first, last):
        """(start, end) in characters of the 0-based lines first..last, without the last one's newline."""
        starts = self._lines()[1]
        return starts[first], starts[last + 1] - 1 if last + 1 < len(starts) else len(self.text)

    def span(self, node):
        return self.byte_to_char(node.start_byte), self.byte_to_char(node.end_byte)

    def node_at(self, start, end):
        """The smallest node covering characters [start, end)."""
        return enclosing_node(self.root, self.char_to_byte(start), self.char_to_byte(end))


@lru_cache(maxsize=16)
def parse_cpp(text):
    """The Source of `text`, cached: tools ask about one file many times in a row."""
    return Source(text)


def enclosing_node(root, bs, be):
    """Smallest AST node covering bytes [bs, be)."""
    node = root.descendant_for_byte_range(bs, max(bs, be - 1) if be > bs else bs)
    while node is not None and not (node.start_byte <= bs and be <= node.end_byte):
        node = node.parent
    return node


def text_of(node):
    return node.text.decode("utf-8", errors="replace")


def is_preproc(node):
    return node.type.startswith(_PREPROC_PREFIX)


def has_preproc_or_error(node):
    """Whether `node` is or holds a preprocessor directive, or a part the parser couldn't read."""
    return node.has_error or any(is_preproc(n) for n in walk(node))


def named(node):
    """The named children, comments left out."""
    return [c for c in node.named_children if c.type != "comment"]


def walk(node, skip=()):
    """`node` and its descendants in source order, comments left out; the types in `skip` are neither given nor entered."""
    stack = [node]
    while stack:
        cur = stack.pop()
        if cur.type == "comment" or cur.type in skip:
            continue
        yield cur
        stack.extend(reversed(cur.children))


def ancestors(node):
    """The parents of `node`, innermost first."""
    cur = node.parent
    while cur is not None:
        yield cur
        cur = cur.parent


def unwrap(node):
    """`node` without the parentheses around it."""
    while node is not None and node.type == "parenthesized_expression" and len(named(node)) == 1:
        node = named(node)[0]
    return node


def operator_of(node):
    """The operator of a binary expression, "" for any other node or None."""
    return text_of(node.child_by_field_name("operator")) if node is not None and node.type == "binary_expression" else ""


def base_name(node):
    """The last plain name of a function, declarator or type node: `a::B<int>` -> `B`, `p->Get` -> `Get`; "" for others."""
    while node is not None:
        if node.type in ("template_function", "template_method", "template_type", "qualified_identifier"):
            node = node.child_by_field_name("name")
        elif node.type == "dependent_name":
            node = node.named_children[-1] if node.named_children else None
        elif node.type == "field_expression":
            node = node.child_by_field_name("field")
        elif node.type in ("identifier", "field_identifier", "type_identifier", "primitive_type", "namespace_identifier",
                           "destructor_name", "operator_name"):
            return text_of(node)
        else:
            return ""
    return ""


def call_name(node):
    """The name a call_expression calls (see base_name)."""
    return base_name(node.child_by_field_name("function"))


def call_args(node):
    """The argument nodes of a call_expression."""
    args = node.child_by_field_name("arguments")
    return named(args) if args is not None else []


def template_args(node):
    """The template argument nodes of a call_expression's function."""
    fn = node.child_by_field_name("function")
    while fn is not None and fn.type in ("qualified_identifier", "field_expression", "dependent_name"):
        fn = (fn.child_by_field_name("name") or fn.child_by_field_name("field")
              or (fn.named_children[-1] if fn.named_children else None))
    args = fn.child_by_field_name("arguments") if fn is not None else None
    return named(args) if args is not None else []


def cast_type(node):
    """The text of the type a cast converts to (`reinterpret_cast<T *>(x)`, `(T *)x`), or None when `node` is no cast."""
    if node.type == "cast_expression":
        return text_of(node.child_by_field_name("type"))
    if node.type == "call_expression" and call_name(node) in _CASTS:
        args = template_args(node)
        return text_of(args[0]) if args else ""
    return None


# Comments, raw strings, strings, character literals; a number with digit separators is matched first (and kept), so its
# apostrophes don't open a character literal.
_NUMBER = r"(?P<number>(?<!\w)\d[\w.]*(?:'\w[\w.]*)+)"
_COMMENT = r"(?P<comment>//(?:\\\r?\n|[^\n])*|/\*.*?(?:\*/|\Z))"
_RAW = r'(?P<raw>R"(?P<delim>[^\s()\\]{0,16})\(.*?\)(?P=delim)")'
_STRING = r'"(?:\\.|[^"\\\n])*"'
_CHAR = r"'(?:\\.|[^'\\\n])*'"
_ANY_LITERAL = rf"{_COMMENT}|(?P<string>{_STRING})|(?P<char>{_CHAR})|{_NUMBER}|{_RAW}"
_LITERAL = re.compile(rf"(?=[/\"'\dR])(?:{_ANY_LITERAL})", re.S)  # the lookahead is for speed only
# A preprocessor directive (code has no other `#`) with its continuation lines. A comment in it may run over lines; a
# quote may hide its start.
_DIRECTIVE = (rf"(?P<directive>\#(?:/\*.*?(?:\*/|\Z)|//(?:\\\r?\n|[^\n])*|{_STRING}|{_CHAR}|\\\r?\n|[^\n])*)")
_CODE = re.compile(rf"(?=[/\"'\dR#])(?:{_ANY_LITERAL}|{_DIRECTIVE})", re.S)
_NOT_NEWLINE = re.compile(r"[^\n]")


def spaces(s):
    """Spaces in place of `s`, its newlines kept."""
    return " " * len(s) if "\n" not in s else _NOT_NEWLINE.sub(" ", s)


def blank_literals(text, strings=True, chars=True):
    """`text` with comments, strings and character literals blanked, newlines kept: offsets and line numbers hold.
    strings=False and chars=False keep those literals (what looks like a comment in one stays too)."""
    kept = {"number"} | (set() if strings else {"raw", "string"}) | (set() if chars else {"char"})
    return _LITERAL.sub(lambda m: m.group() if m.lastgroup in kept else spaces(m.group()), text)


def _blank_code(m):
    kind, s = m.lastgroup, m.group()
    if kind == "number":
        return s
    if kind in ("comment", "directive"):
        return spaces(s)
    quote = s.index(s[-1])  # 1 for a raw string
    return s[:quote + 1] + spaces(s[quote + 1:-1]) + s[-1]


def blank_code(text):
    """`text` with comments, preprocessor directives (macro bodies too) and the insides of literals blanked, newlines and
    the literals' quotes kept: what is left is code, at its own offsets."""
    return _CODE.sub(_blank_code, text)


# ---------------------------------------------------------------- outline: scopes and functions, whatever is broken

# Four files in ten hold something the grammar can't read (a macro call without `;`, `= {}` as a default argument,
# `__asm`), and an error in the tree of a whole file can swallow the definitions after it. So outline() pairs the brackets
# of blank_code() and asks the parser about one header at a time: what a header can't tell stays its own problem.

Scope = namedtuple("Scope", "kind name start open close parent bases")
CLASS_NODES = {"class_specifier": "class", "struct_specifier": "class", "union_specifier": "union"}
_ACCESS_LABELS = re.compile(r"(?:\s*(?:public|protected|private)\s*:(?!:)\s*)*")
_MACRO_CALL = re.compile(r"\s*[A-Z][A-Z0-9_]+\s*\(")
_MACRO_NAME = re.compile(r"^\s*[A-Z][A-Z0-9_]+\b(?=\s*[\w~])")
_DECLARATION_START = re.compile(r"\s*(?!(?:const|noexcept|override|final|try|throw)\b)[A-Za-z_~]")
_PARENS = re.compile(r"[()]")
_BRACES = re.compile(r"[{}]")
_BRACKETS = re.compile(r"[(){};]")
_ARMS = re.compile(r"^[ \t]*#[ \t]*(if|el|endif)\w*", re.M)
# SDK macros that stand for a calling convention, and the `try` of `cFoo::cFoo() try : mBar() {`: nothing a header needs.
_NOT_NEEDED = re.compile(r"\b(?:WINAPIV?|WSAAPI|CALLBACK|APIENTRY|NTAPI|STDMETHODCALLTYPE|try)\b")


def match_braces(code):
    """{offset of `{`: offset of its `}`} for blanked `code`."""
    pairs, stack = {}, []
    for m in _BRACES.finditer(code):
        if m.group() == "{":
            stack.append(m.start())
        elif stack:
            pairs[stack.pop()] = m.start()
    return pairs


def _balance(code):
    return code.count("{") - code.count("}"), code.count("(") - code.count(")")


def first_arms(text, code):
    """`code` (blank_code(text)) with the later arms of an #if blanked where an arm leaves a bracket open or closes one it
    didn't open: together such arms would unbalance everything after them. Balanced arms all stay."""
    if "#el" not in text and "# el" not in text:
        return code
    stack, drop = [], []  # stack: the arms of each open #if, as [start of the arm...]
    for m in _ARMS.finditer(blank_literals(text)):  # not the directives in a comment or a raw string
        kind = m.group(1)
        if kind == "if":
            stack.append([m.start()])
        elif stack:
            stack[-1].append(m.start())
            if kind == "endif":
                arms = stack.pop()
                spans = list(zip(arms, arms[1:]))
                if any(_balance(code[a:b]) != (0, 0) for a, b in spans):
                    drop += spans[1:]
    for a, b in drop:
        code = code[:a] + spaces(code[a:b]) + code[b:]
    return code


def _parse_header(header, in_class, tail):
    """(root, offset of `header` in the parsed text) of a header completed by `tail`, in a class body when `in_class`."""
    lead = "struct S{" if in_class else ""
    masked = _NOT_NEEDED.sub(lambda m: " " * len(m.group()), header)
    data = (lead + masked + tail + ("};" if in_class else "")).encode("utf-8")
    return parse_bytes(data).root_node, len(lead), len((lead + masked).encode("utf-8"))


def spelled(node):
    """The text of a name without its whitespace: `cFoo<A, B>::operator ==` -> `cFoo<A,B>::operator==`."""
    return re.sub(r"\s+", "", text_of(node))


def without_template_args(name):
    """A spelled name without the template arguments at its end and without a scope that has some: `n::cFoo<A>::Get` and
    `Get<B>` -> `Get`, `n::cFoo::Get` as it is. Status rows spell such scopes in several ways, so the tools that match
    names against them leave them out."""
    head, op = (name, "") if "operator" not in name else (name[:name.rindex("operator")], name[name.rindex("operator"):])
    depth, cut, end = 0, 0, len(head)
    for i, c in enumerate(head):
        if c == "<":
            end = i if depth == 0 else end
            depth += 1
        elif c == ">":
            depth -= 1
            if depth == 0 and head.startswith("::", i + 1):
                cut, end = i + 3, len(head)
    return head[cut:end] + op


def function_name(declarator):
    """The name a function's declarator declares, as spelled (`a::B<int>::~B`, `operator()`), or "" when it declares no
    function (a variable, a pointer to a function)."""
    node = declarator
    while node is not None:
        kind = node.type
        if kind == "function_declarator":
            inner = node.child_by_field_name("declarator")
            if inner is None:
                return ""
            if inner.type != "parenthesized_declarator":
                return spelled(inner)
            node = inner  # `(*Get(int a))(float)`: a function giving a function pointer; `(*mFn)(int)` ends with ""
        elif kind == "operator_cast":
            words = [c for c in node.children if c.type == "type_qualifier"] + [node.child_by_field_name("type")]
            return "operator" + "".join(map(spelled, words)) + _pointers(node.child_by_field_name("declarator"))
        elif kind == "qualified_identifier":
            name = node.child_by_field_name("name")
            inner = function_name(name)
            scope = node.child_by_field_name("scope")
            return f"{spelled(scope) if scope is not None else ''}::{inner}" if inner else ""
        else:
            node = (node.child_by_field_name("declarator")
                    or next((c for c in node.named_children if c.type.endswith("declarator")), None))
    return ""


def _pointers(declarator):
    """The `*` / `&` a conversion operator's type ends in: `operator T *()`."""
    out = ""
    while declarator is not None and declarator.type != "abstract_function_declarator":
        out += "".join(c.type for c in declarator.children if c.type in ("*", "&", "&&"))
        declarator = (declarator.child_by_field_name("declarator")
                      or next((c for c in declarator.named_children if c.type.endswith("declarator")), None))
    return out


def base_classes(node):
    """The names of a class node's bases without template arguments, in order: `a::B<int>` -> `a::B`."""
    clause = next((c for c in node.children if c.type == "base_class_clause"), None)
    return tuple(name for name in map(_plain_name, named(clause)) if name) if clause is not None else ()


def _plain_name(node):
    if node.type == "qualified_identifier":
        scope = node.child_by_field_name("scope")
        parts = [_plain_name(scope)] if scope is not None else []
        return "::".join(p for p in (*parts, _plain_name(node.child_by_field_name("name"))) if p)
    if node.type == "template_type":
        return _plain_name(node.child_by_field_name("name"))
    return text_of(node) if node.type in ("type_identifier", "namespace_identifier", "identifier") else ""


@lru_cache(maxsize=1 << 16)
def header_opens(header, in_class=False):
    """(kind, name, base classes) of the brace block after `header` (blanked text): "namespace", "linkage" (extern "C"),
    "class", "union", "function", "lambda" (a variable's initialiser: the variable's name), "macro" (`TEST(a, 1) {`: the
    macro's name) or "other" (an initialiser, an enum)."""
    header = _after_macro_calls(header)
    found = _header_opens(header, in_class)
    if found[0] == "other" and "(" in header:
        rest = _MACRO_NAME.sub("", header)
        if rest != header:
            return header_opens(rest, in_class)
    return found


def _after_macro_calls(header):
    """`header` without the macro calls before its declaration: `NOT_CALLED("Get", 3) NOT_CALLED("Set", 4) void Put(int x)`
    -> `void Put(int x)`. A header that is one macro call, or a constructor named like a macro, stays."""
    while (m := _MACRO_CALL.match(header)) is not None:
        depth = 0
        end = m.end()
        for paren in _PARENS.finditer(header, end - 1):
            depth += 1 if paren.group() == "(" else -1
            if depth == 0:
                end = paren.end()
                break
        if depth or not _DECLARATION_START.match(header, end):
            break
        header = header[end:]
    return header


def _header_opens(header, in_class):
    root, _, brace = _parse_header(header, in_class, "{}")
    token = root.descendant_for_byte_range(brace, brace + 1)
    body = token.parent if token is not None and token.type == "{" else None
    if body is None:
        return "other", "", ()
    owner = body.parent
    if body.type == "field_declaration_list" and owner.type in CLASS_NODES:
        name = owner.child_by_field_name("name")
        return CLASS_NODES[owner.type], _plain_name(name) if name is not None else "", base_classes(owner)
    if body.type == "declaration_list":
        name = owner.child_by_field_name("name")
        if owner.type == "linkage_specification":
            return "linkage", "", ()
        return "namespace", spelled(name) if name is not None else "", ()
    if body.type == "compound_statement":
        if owner.type == "lambda_expression":
            var = next((up for up in ancestors(owner) if up.type in ("init_declarator", "field_declaration")), None)
            names = walk(var.child_by_field_name("declarator")) if var is not None else ()
            return "lambda", next((text_of(n) for n in names if n.type.endswith("identifier")), ""), ()
        if owner.type == "function_definition":
            name = function_name(owner.child_by_field_name("declarator"))
            return ("function", name, ()) if name not in ("", "catch") else ("other", "", ())
        before = body.prev_named_sibling
        # The missing `;` may be put right or not.
        if before is not None and before.type in ("expression_statement", "ERROR") and named(before):
            call = named(before)[0]
            if call.type == "call_expression" and call_name(call) not in ("", "catch"):
                return "macro", call_name(call), ()
    return "other", "", ()


def outline(text, code=None):
    """[Scope] of the namespaces, classes and functions of `text` in source order, and the `;` declarations of its classes
    (kind "member", open None, close the `;`). See header_opens for the other kinds; `start` is where the header's text
    starts, after any macro calls without a `;` before it, `open` and `close` are its braces, `parent` is the index of the
    enclosing scope or None. Functions are not entered: a local class or a lambda belongs to its function. `code` is
    blank_code(text) if the caller has it."""
    code = first_arms(text, blank_code(text) if code is None else code).replace("\ufeff", " ")
    pairs = match_braces(code)
    out = []

    def add(kind, name, seg, open_, close, parent, bases=()):
        header = code[seg:close if open_ is None else open_]
        out.append(Scope(kind, name, seg + len(header) - len(header.lstrip()), open_, close, parent, bases))

    def scan(at, end, parent):
        in_class = parent is not None and out[parent].kind in ("class", "union")
        seg, depth = at, 0  # seg: where the current declaration starts; depth: open parentheses
        while True:
            m = _BRACKETS.search(code, at, end)
            if m is None:
                return
            c, i, at = m.group(), m.start(), m.end()
            if c == "(":
                depth += 1
            elif c == ")":
                depth = max(0, depth - 1)
            elif c == ";" and depth == 0:
                if in_class and code[seg:i].strip():
                    add("member", "", seg, None, i, parent)
                seg = at
            elif c == "}":  # stray
                seg, depth = at, 0
            elif c == "{":
                close = pairs.get(i)
                if close is None:  # never closed: look for what is whole inside
                    seg, depth = at, 0
                    continue
                at = close + 1
                if depth or _AFTER_INITIALISER.match(code, at):
                    continue  # `f([] { ... })`; the `x{1}` of `A() : x{1}, y{2} {`
                seg = i - len(_after_macro_calls(code[seg:i].lstrip()))
                kind, name, bases = header_opens(code[seg:i].strip(), in_class)
                add(kind, name, seg, i, close, parent, bases)
                if kind in ("namespace", "linkage", "class", "union"):
                    scan(i + 1, close, len(out) - 1)
                seg = at

    scan(0, len(code), None)
    return out


_AFTER_INITIALISER = re.compile(r"\s*[,{]")


Member = namedtuple("Member", "name virtual static")  # virtual: said so by `virtual`, `override` or `final`


@lru_cache(maxsize=1 << 16)
def member_function(header, body=False):
    """The Member a class member's blanked declaration (without its `;` or body) declares, or None for a field, a type, a
    friend, a using or a pointer to a function."""
    if "(" not in header:
        return None
    header = _after_macro_calls(header)
    rest = _MACRO_NAME.sub("", header)
    return _member_function(header, body) or (member_function(rest, body) if rest != header else None)


def _member_function(header, body):
    root, _, _ = _parse_header(header, True, "{}" if body else ";")
    fields = next((n for n in walk(root) if n.type == "field_declaration_list"), None)
    for node in named(fields) if fields is not None else ():
        while node.type == "template_declaration":
            node = named(node)[-1]
        if node.type not in ("field_declaration", "declaration", "function_definition"):
            continue
        name = function_name(node.child_by_field_name("declarator"))
        if name:
            words = {text_of(n) for n in walk(node, skip=("compound_statement", "field_initializer_list", "parameter_list"))
                     if n.type in ("virtual", "virtual_specifier", "storage_class_specifier")}
            static = "static" in words
            return Member(name, not static and bool(words & {"virtual", "override", "final"}), static)
    return None


# ---------------------------------------------------------------- one function at a time

def after_access_labels(code, start):
    """The offset after the `public:` labels at `start` of blanked `code` (a scope's `start` is before them)."""
    return _ACCESS_LABELS.match(code, start).end()


def enclosing_scopes(scopes, pos):
    """The scopes of an outline() whose braces hold offset `pos`, outermost first."""
    return [s for s in scopes if s.open is not None and s.open < pos <= s.close]


_MACRO = re.compile(r"^[ \t]*#[ \t]*define[ \t]+\w+(?:\([^)]*\))?(?P<body>(?:\\\r?\n|[^\n])*)", re.M)
_CONTINUATION = re.compile(r"\\(?=\r?\n)")


def macro_bodies(text):
    """[(start, end)] of what the macros of `text` expand to."""
    return [m.span("body") for m in _MACRO.finditer(text)]


class Piece:
    """A part of a text (a function, a macro's body) parsed on its own, so that nothing the grammar can't read outside it
    matters; offsets are the whole text's."""

    def __init__(self, text, start, end):
        self.src, self.start = parse_cpp(_CONTINUATION.sub(" ", text[start:end])), start

    def node_at(self, start, end):
        return self.src.node_at(start - self.start, end - self.start)

    def pos(self, node):
        return self.start + self.src.span(node)[0]


def nodes(root, *kinds):
    """The nodes of these types under `root`, in source order (much faster than walk() for a rare type)."""
    found = QueryCursor(_kinds_query(kinds)).captures(root)
    return sorted(found.get("n", ()), key=lambda n: (n.start_byte, -n.end_byte))


@lru_cache(maxsize=None)
def _kinds_query(kinds):
    return tree_sitter.Query(LANGUAGE, "[" + " ".join(f"({k})" for k in kinds) + "] @n")


def declared_name(declarator):
    """(name, what is around it) of a variable's declarator: `*p` -> ("p", "*"), `buf[4]` -> ("buf", "[]")."""
    around = ""
    while declarator is not None:
        kind = declarator.type
        if kind in ("identifier", "field_identifier"):
            return text_of(declarator), around
        if kind in ("pointer_declarator", "reference_declarator"):
            around += declarator.children[0].type
        elif kind == "array_declarator":
            around += "[]"
        elif kind == "function_declarator":
            around += "()"
        elif kind not in ("init_declarator", "parenthesized_declarator", "attributed_declarator"):
            return "", around
        declarator = (declarator.child_by_field_name("declarator")
                      or next((c for c in declarator.named_children if c.type.endswith(("declarator", "identifier"))), None))
    return "", around


_DECLARATIONS = ("declaration", "parameter_declaration", "optional_parameter_declaration", "for_range_loop",
                 "field_declaration")


def declared_types(node):
    """[(name, type with its qualifiers, declarator's `*` / `&` / `[]`)] that a declaration, parameter or range-for
    declares: `const char *p, q;` -> [("p", "const char", "*"), ("q", "const char", "")]."""
    kind = node.child_by_field_name("type")
    if kind is None:
        return []
    words = [text_of(c) for c in node.children if c.type == "type_qualifier"] + [text_of(kind)]
    names = [declared_name(d) for d in node.children_by_field_name("declarator")]
    return [(name, " ".join(words), around) for name, around in names if name]


def local_type(node, name):
    """(type, `*` / `&` / `[]`) of the nearest declaration of `name` that `node` sees inside its parsed text, or None."""
    for up in (node, *ancestors(node)):
        if up.type == "for_range_loop":
            found = declared_types(up)
        else:
            before = [c for c in up.children if c.start_byte < node.start_byte]
            if up.type in ("function_definition", "lambda_expression"):
                before = [p for c in before for p in nodes(c, "parameter_declaration", "optional_parameter_declaration")]
            elif up.type in ("for_statement", "if_statement", "while_statement", "switch_statement"):
                before = [d for c in before if c.type in ("declaration", "init_statement", "condition_clause")
                          for d in nodes(c, "declaration")]
            found = [d for c in before if c.type in _DECLARATIONS for d in declared_types(c)]
        for found_name, words, around in reversed(found):
            if found_name == name:
                return words, around
    return None


def pointer_depth(type_descriptor):
    """How many `*` end a type: 2 for `const cFoo *const *`, 0 for `cFoo *&` and for a pointer to a function."""
    depth, node = 0, type_descriptor.child_by_field_name("declarator")
    while node is not None and node.type == "abstract_pointer_declarator":
        depth, node = depth + 1, node.child_by_field_name("declarator")
    return depth if node is None else 0
