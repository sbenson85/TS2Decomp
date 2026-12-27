"""Standard mutants for a source file: the kinds the coordinator's merge mutants keep finding test gaps with.

    tools/py -I tools/mutgen.py --diff main --out build/gen1.json          # every src/ file changed against main
    tools/py -I tools/mutgen.py src/sg/cFoo.cpp [more files] --diff main --out build/gen1.json
    tools/py -I tools/mutgen.py src/sg/cFoo.cpp --function cFoo::Read --full --out build/gen2.json     # after a real gap
    tools/py -I tools/mutgen.py --diff MERGE^1 --draw-omitted 6 --draw-seed MERGE --exclude LANE_STAMP --out x.json

Writes a mutants file for tools/mutate.py (every `old` occurs exactly once in its file).

The light list is the default (Option A', notes/decisions.md 2026-12-25): the tool, not the lane, picks one to four of the
candidates of each nontrivial function, by how many it has there:
  1 to 4 candidates    1: a drop, else an exit, else a bound, else what there is
  5 to 8               2: a drop, and an exit or bound
  over 8               4: a drop, an exit, a bound, and a swap or literal
  over 30              the same, and every other drop and exit
Within a kind the pick follows a hash of the file, the function and the mutant, so the same source gives the same list, and an
edit elsewhere in the file changes no pick. A mutant that can share a build comes before one that needs its own. Left out:
functions evidence.py calls trivial (getters, plain forwarders), hook adapters, and min / max operands exchanged on integers. A
nontrivial function without any candidate is named: write its mutant by hand. Don't edit the list; when a survivor was a real
test gap, run every mutant of that function (`--function Q --full`), or of the file when the fault was in a shared fixture.
`--full` keeps every candidate: for saves and loading, simulation, parsers, and unfamiliar ABI or ownership. `--max N` with it
samples evenly over the kinds and the file.
`--draw-omitted N` is the coordinator's check of a light list: N mutants the light list leaves out, one per function while there
are enough functions. `--draw-seed S` orders them (the merge's SHA, so that no lane can tell them beforehand; the same seed gives
the same draw), `--exclude F` leaves out what the lane ran all the same: a mutant list, or its worktree's
build/.mutate-stamp.json. Give the files and --diff as the lane did (after a merge: --diff <merge>^1).

The kinds:
  swap    two neighbouring statements of one block exchanged (call against call, store against call, two stores of which
          one reads the other): a test that compares results but not the order of calls and stores passes these. A
          declaration, control statement or directive between them bars it (mutate_schemata.py can't wrap a declaration),
          and so does commuting: two plain stores (`lhs = rhs;` to a local, member or array element, no call in either
          but the pure float helpers AddS / MulS / ... / MinSS and casts) to locations that can't alias, neither reading
          the other's target: always equivalent, lanes 261116*
  drop    a call statement removed (clear / Reset / Release / Unlock and every other bare call), or a store through a
          member or pointer removed
  exit    an early exit removed (the `return`, `continue` or `break` of an `if` with nothing else in it)
  bound   a comparison's boundary moved (`<` / `<=`, `>` / `>=`) or `&&` / `||` exchanged in a condition
  literal an index, shift, factor or divisor literal off by one
  float   a float sum re-associated (`(a + b) + c` -> `a + (b + c)`), min / max operands exchanged
The file is parsed (tools/cpp_ast.py), so a statement or condition may span lines, and comments, strings, types and
array sizes are left alone. These are proposals, not a quota: a mutant that cannot change behaviour (the two statements
commute, the dropped call has no effect in any reachable world) is explained as equivalent in the status note, like any
survivor; add your own for what the generator cannot see (each index and stride term, each vtable slot number, each
constant). `--diff BASE` keeps the mutants on lines the working tree adds against BASE (a lane: `--diff main`);
`--lines A-B` on a line range, `--function Q[,Q2]` those in the functions so named (`cFoo::Read` or `Read`). Without files, `--diff BASE` takes every src/ .cpp and header the working tree changed against
BASE (src/hook/ left out); a header that more than 100 .cpp files depend on is then skipped with a notice, since each of its
mutants rebuilds them all twice: name it, or pass `--allow-wide-headers`, to mutate it all the same. `--list` prints them instead of writing.
Each mutant also says what it is, for the stamp and the ledgers: "operator" (the kind), "subtype" (SUBTYPES), "display"
(`<file stem>-gen-<kind>-L<line>`: names alone repeat between files), "body" ({"qual", "lines"} of the function around it),
"operands" of a float mutant (float, integral or unknown) and "screen_labels".
screen_labels (only with --full): which of four sampling policies (SCREEN_POLICIES) would have run the mutant in its first
round. The screen they were for is retired: the light list replaced it (notes/decisions.md, 2026-12-25). They stay as data for
`mutant_audit.py screen-report` on the lanes that have them, and change nothing. They follow from a seed (`--screen-seed`, else the one locked in this checkout's stamp, else a new random one) and the list; mutate.py
locks the seed in the stamp before anything is built and labels the list as frozen or run, a mutant's first label staying.
A mutant that does not build is reported by mutate.py as invalid and costs one build; the generator can't rule them out.
"""
import argparse
import hashlib
import json
import re
import secrets
import subprocess
import sys
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cpp_ast  # noqa: E402
import cppblocks  # noqa: E402
import evidence  # noqa: E402

KINDS = ("swap", "drop", "exit", "bound", "literal", "float")
SUBTYPES = ("swap", "drop-call", "drop-store", "exit-return", "exit-continue", "exit-break", "bound-cmp", "bound-logic",
            "literal-index", "literal-scale", "float-assoc", "float-minmax")
# The sampling policies the labels are for. "init" is the first round; the `expand` ones would run a body's other mutants
# once one of its first round isn't killed by a failed comparison (mutant_audit.py screen-report).
SCREEN_POLICIES = ("four_then_expand_init", "eight_then_expand_init", "tiers_init", "tiers_then_expand_init")
SCREEN_ROUND = ("bound", "exit", "drop", "literal", "swap", "float")
MINMAX = re.compile(r"(?:(?<![A-Za-z])(?:min|max)|M(?:in|ax))(?:imum)?(?![a-z])")
# Calls that read only their arguments and write nothing: the float helpers of src/ (SSE-order arithmetic, min / max),
# conversions and a few of std's. Any other call keeps a swap (it could read or write the other statement's target).
PURE_CALLS = {"AddS", "SubS", "MulS", "DivS", "AddSs", "SubSs", "MulSs", "DivSs", "MinS", "MaxS", "MinSS", "MaxSS",
              "SseAdd", "SseSub", "SseMul", "SseDiv", "FromBits", "ToBits",
              "float", "double", "int", "unsigned", "bool",
              "char", "short", "long", "int8_t", "uint8_t", "int16_t", "uint16_t", "int32_t", "uint32_t", "int64_t",
              "uint64_t", "size_t", "uintptr_t", "intptr_t",
              "move", "forward", "min", "max", "abs", "fabs", "sqrt", "sqrtf", "floor", "ceil", "addressof"}
BOUNDS = {"<": "<=", "<=": "<", ">": ">=", ">=": ">", "&&": "||", "||": "&&"}
SCALES = {"<<", ">>", "*", "/", "%"}
EXITS = {"return_statement", "continue_statement", "break_statement"}
# Parts with no run-time behaviour of their own: types, compile-time checks, array sizes, sizeof.
NOT_CODE = {"comment", "static_assert_declaration", "template_argument_list", "template_parameter_list", "type_descriptor",
            "sizeof_expression", "alignof_expression", "enumerator_list", "parameter_list", "attribute_declaration"}
PREPROC_BLOCKS = {"preproc_if", "preproc_ifdef", "preproc_elif", "preproc_elifdef", "preproc_else"}
DELETED = re.compile(r"=\s*delete\s*;$")


def is_call(node):
    """A call_expression that is not a cast (the grammar has `static_cast<T>(x)` as a call)."""
    return node.type == "call_expression" and cpp_ast.cast_type(node) is None


def has_effect(node):
    """Whether evaluating `node` could do more than compute a value: some call but the known pure ones, new or delete."""
    for n in cpp_ast.walk(node):
        if n.type in ("new_expression", "delete_expression"):
            return True
        if is_call(n):
            method = n.child_by_field_name("function").type == "field_expression"
            name = cpp_ast.call_name(n)
            if method or not (name in PURE_CALLS or re.match(r"(?:Min|Max)", name)):
                return True
    return False


def expression_of(stmt):
    """The expression of an expression_statement (None for `;` and other statements)."""
    parts = cpp_ast.named(stmt) if stmt.type == "expression_statement" else []
    return parts[0] if parts else None


def is_whole(stmt):
    """Whether the parser found the statement's own end (a macro used without `;` runs into the next line)."""
    last = stmt.children[-1] if stmt.children else None
    return last is not None and last.type == ";" and not last.is_missing


def root_of(node):
    """The identifier a local, member or array element expression starts from (`a` of `a[i].x`, `mX` of `this->mX`);
    None for a dereference, a call or anything else, which could name any storage."""
    while node is not None:
        node = cpp_ast.unwrap(node)
        if node.type in ("identifier", "qualified_identifier"):
            return node
        if node.type not in ("field_expression", "subscript_expression"):
            return None
        inner = node.child_by_field_name("argument")
        if inner is not None and inner.type == "this" and node.type == "field_expression":
            return node.child_by_field_name("field")
        node = inner
    return None


def path_of(root):
    """The access path after a root identifier: [("[]", index text), (".", member) or ("->", member)]."""
    out, cur = [], root
    if root.type == "field_identifier":  # `this->mX`: the member is the root
        cur = root.parent
    while cur.parent is not None:
        up = cur.parent
        if up.type == "parenthesized_expression":
            cur = up
            continue
        if up.child_by_field_name("argument") != cur:
            break
        if up.type == "subscript_expression":
            out.append(("[]", cpp_ast.text_of(up.child_by_field_name("indices"))[1:-1].strip()))
        elif up.type == "field_expression":
            if up.parent.type == "call_expression" and up.parent.child_by_field_name("function") == up:
                break  # `.Get(`: a call, not a member
            out.append((cpp_ast.text_of(up.child_by_field_name("operator")), cpp_ast.text_of(up.child_by_field_name("field"))))
        else:
            break
        cur = up
    return out


def location(root):
    return cpp_ast.text_of(root), path_of(root)


def overlap(p, q):
    """Could two access paths from the same root name the same or overlapping storage: equal as far as the shorter
    goes, or differing first at an index that isn't a literal on both sides."""
    for x, y in zip(p, q):
        if x == y:
            continue
        if x[0] == "[]" and y[0] == "[]":
            return not (x[1].isdigit() and y[1].isdigit())
        return x[0] == "->" or y[0] == "->"  # different members of one object are disjoint; through a pointer, not sure
    return True


def plain_store(stmt):
    """(root name, access path) of the target when `stmt` is a simple assignment `lhs = rhs;` to a local, member or
    array element, or a declaration `T name = rhs;`, whose right side only computes a value; else None."""
    if stmt.type == "declaration":
        inits = [c for c in stmt.named_children if c.type == "init_declarator"]
        if len(inits) != 1:
            return None
        target, rhs = inits[0].child_by_field_name("declarator"), inits[0].child_by_field_name("value")
        while target is not None and target.type in ("pointer_declarator", "reference_declarator"):
            target = cpp_ast.named(target)[-1]
        if target is None or target.type != "identifier" or rhs is None or rhs.type in ("argument_list", "initializer_list"):
            return None  # constructor arguments, braces: could call anything
        root, path = target, []
    else:
        e = expression_of(stmt)
        if e is None or e.type != "assignment_expression" or cpp_ast.text_of(e.child_by_field_name("operator")) != "=":
            return None  # no assignment, or a compound one (reads its target)
        root, rhs = root_of(e.child_by_field_name("left")), e.child_by_field_name("right")
        if root is None:
            return None  # a store through a dereference or a call: could alias anything
        path = path_of(root)
    if has_effect(rhs) or any(n.type in ("update_expression", "assignment_expression", "throw_statement", "lambda_expression")
                              or (n.type == "pointer_expression" and n.children[0].type == "*") for n in cpp_ast.walk(rhs)):
        return None
    return cpp_ast.text_of(root), path


def reads(stmt, target):
    """Could `stmt` read, write or index by any part of `target`'s storage: some use of its root variable with a path
    that overlaps the target's (a whole-variable use overlaps everything)."""
    for n in cpp_ast.walk(stmt):
        rooted = n.type in ("identifier", "qualified_identifier") or (
            n.type == "field_identifier" and n.parent.type == "field_expression"
            and n.parent.child_by_field_name("argument").type == "this")
        if rooted and cpp_ast.text_of(n) == target[0] and overlap(path_of(n), target[1]):
            return True
    return False


def may_alias(a, b):
    """Two targets that could be one location: one root with overlapping paths, or the same member name with a pointer
    on either side (`p->x` against `q->x` or `mX` against `p->mX`)."""
    if a[0] == b[0]:
        return overlap(a[1], b[1])

    def last(loc):
        return loc[0] if not loc[1] else None if loc[1][-1][0] == "[]" else loc[1][-1][1]
    return last(a) is not None and last(a) == last(b) and any(op == "->" for op, _ in a[1] + b[1])


def commute(s1, s2):
    """True when two adjacent statements are plain stores to different locations that neither reads, so swapping them
    can't change behaviour (an equivalent mutant: noise)."""
    a, b = plain_store(s1), plain_store(s2)
    return bool(a and b) and not may_alias(a, b) and not reads(s2, a) and not reads(s1, b)


def commuting_stores(c1, c2):
    """commute() of two statements given as text; two `= delete;` declarations commute too."""
    if DELETED.search(c1) and DELETED.search(c2):
        return True
    body = cpp_ast.parse_cpp(f"void f() {{ {c1} {c2} }}").root.children[0].child_by_field_name("body")
    return commute(*cpp_ast.named(body))


def stores_outside(stmt, locals_too=False):
    """Whether an expression statement assigns through a pointer or to a member (`*p = `, `p->x = `, `mX[i] = `): a
    store that outlives the function. locals_too also takes a member of a local object (`out.x = `)."""
    e = expression_of(stmt)
    if e is None or e.type != "assignment_expression":
        return False
    left = e.child_by_field_name("left")
    if any(n.type == "pointer_expression" for n in cpp_ast.walk(left)):
        return True
    root = root_of(left)
    if root is None:
        return True  # through a call's result
    if re.match(r"m[A-Z]", cpp_ast.text_of(root)):
        return True
    return any(op == "->" or (locals_too and op == ".") for op, _ in path_of(root))


def order_shows(s1, s2):
    """Whether exchanging two expression statements could be seen: two calls, a call against a store that outlives the
    function, or two stores of which one reads or overwrites the other's target."""
    if commute(s1, s2) or cpp_ast.text_of(s1) == cpp_ast.text_of(s2):
        return False
    e1, e2 = has_effect(s1), has_effect(s2)
    if (e1 and e2) or (e1 and stores_outside(s2)) or (stores_outside(s1) and e2):
        return True
    a, b = plain_store(s1), plain_store(s2)
    return bool(a and b) and (reads(s2, a) or reads(s1, b))


def droppable(stmt):
    """What removing an expression statement would remove ("call" or "store"), None when it isn't offered."""
    e = expression_of(stmt)
    if e is None or not is_whole(stmt):
        return None
    if e.type == "assignment_expression":
        return "store" if stores_outside(stmt, locals_too=True) else None
    while cpp_ast.cast_type(e) is not None:  # `(void)Foo();`
        e = e.child_by_field_name("value") if e.type == "cast_expression" else (cpp_ast.call_args(e) or [None])[0]
        if e is None:
            return None
    return "call" if is_call(e) and not cpp_ast.call_name(e).startswith(("TS2_", "DIFF_TEST")) else None


def exit_of(node):
    """The part of an `if` without `else` to replace by `;` so that its early exit is gone, None when it has no such
    exit: the whole `if (c) return x;`, or just the exit statement of `if (c) { return x; }` and `if (T *p = f()) ...`
    (mutate_schemata.py wraps one simple statement, not a block or a declaration)."""
    if node.child_by_field_name("alternative") is not None:
        return None
    body, cond = node.child_by_field_name("consequence"), node.child_by_field_name("condition")
    if body is None or cond is None:
        return None
    if body.type == "compound_statement":
        inside = cpp_ast.named(body)
        return inside[0] if len(inside) == 1 and inside[0].type in EXITS and is_whole(inside[0]) else None
    if body.type not in EXITS or not is_whole(body):
        return None
    value = cond.child_by_field_name("value")
    declares = value is None or value.type == "declaration" or cond.child_by_field_name("initializer") is not None
    return body if declares else node


def next_literal(node, floats=False):
    """(literal, the literal plus one) for a plain decimal integer (`3`, `3u`), with `floats` also for `0.5f`; None for
    any other node."""
    pattern = r"(\d+)((?:\.\d*)?[fFlL]?|[uUlL]*)" if floats else r"(\d+)([uUlL]*)"
    m = re.fullmatch(pattern, cpp_ast.text_of(node)) if node is not None and node.type == "number_literal" else None
    return (m.group(), str(int(m.group(1)) + 1) + m.group(2)) if m else None


def is_sum(node):
    return node.type == "binary_expression" and cpp_ast.text_of(node.child_by_field_name("operator")) == "+"


def candidates(src):
    """(kind, start, end, replacement, note) for every mutant the file offers: src.text[start:end] is a statement, two
    adjacent statements, or a part of one expression."""
    out = []

    def add(kind, first, last, new, note):
        start, end = src.byte_to_char(first.start_byte), src.byte_to_char(last.end_byte)
        out.append((kind, start, end, new, note))

    def text(node):  # from the real text: calling conventions are blank in the tree's
        start, end = src.span(node)
        return src.text[start:end]

    def statements(block):
        """swap: neighbours in one block, a declaration, a control statement or a directive between them bars it."""
        kids = cpp_ast.named(block)
        for one, two in zip(kids, kids[1:]):
            if one.type == two.type == "expression_statement" and is_whole(one) and is_whole(two) and order_shows(one, two):
                between = src.text[src.span(one)[1]:src.span(two)[0]]
                add("swap", one, two, text(two) + between + text(one), "swapped with the next statement")

    # (node, inside a function body or constructor initialiser, inside a condition, literals offered)
    stack = [(src.root, False, False, True)]
    while stack:
        node, code, cond, literals = stack.pop()
        kind = node.type
        if kind in NOT_CODE or (cpp_ast.is_preproc(node) and kind not in PREPROC_BLOCKS):
            continue
        skipped = None  # a child with no run-time behaviour
        condition = None
        if kind == "compound_statement":
            code, cond, literals = True, False, True
        elif kind == "field_initializer_list":
            code = True
        elif kind in PREPROC_BLOCKS:
            skipped = node.child_by_field_name("condition") or node.child_by_field_name("name")
        elif kind == "case_statement":
            skipped = node.child_by_field_name("value")
        elif kind == "array_declarator":
            skipped = node.child_by_field_name("size")
        elif kind == "declaration" and any(c.type == "type_qualifier" and c.text == b"constexpr" for c in node.children):
            literals = False
        elif kind in ("if_statement", "while_statement", "do_statement", "for_statement", "conditional_expression"):
            condition = node.child_by_field_name("condition")
            if any(c.type == "constexpr" for c in node.children):
                skipped = condition  # `if constexpr`: decided when compiling
        if code:
            if kind in ("compound_statement", "case_statement"):
                statements(node)
            elif kind == "if_statement":
                gone = exit_of(node)
                if gone is not None:
                    add("exit", gone, gone, ";", "early exit removed")
            elif kind == "expression_statement":
                what = droppable(node)
                if what:
                    add("drop", node, node, ";", f"{what} removed")
            elif kind == "binary_expression":
                op, left, right = (node.child_by_field_name(f) for f in ("operator", "left", "right"))
                sign = cpp_ast.text_of(op)
                if cond and sign in BOUNDS:
                    add("bound", op, op, BOUNDS[sign], f"`{sign}` -> `{BOUNDS[sign]}`")
                value = next_literal(right, floats=True) if literals and sign in SCALES else None
                if value:
                    add("literal", right, right, value[1], f"`{sign}{value[0]}` -> {value[1]}")
                inner = cpp_ast.unwrap(left)
                if sign == "+" and inner != left and is_sum(inner):
                    a, b = inner.child_by_field_name("left"), inner.child_by_field_name("right")
                    if not any(next_literal(x) for x in (a, b, right)):  # skip sums carrying an integer literal operand
                        add("float", node, node, f"{text(a)} + ({text(b)} + {text(right)})", "sum re-associated")
            elif kind == "subscript_expression" and literals:
                index = cpp_ast.named(node.child_by_field_name("indices"))
                value = next_literal(index[0]) if len(index) == 1 else None
                if value:
                    add("literal", index[0], index[0], value[1], f"`[{value[0]}` -> {value[1]}")
            elif kind == "call_expression" and MINMAX.search(cpp_ast.call_name(node)):
                args = cpp_ast.call_args(node)
                if len(args) == 2 and text(args[0]) != text(args[1]):
                    between = src.text[src.span(args[0])[1]:src.span(args[1])[0]]
                    add("float", args[0], args[1], text(args[1]) + between + text(args[0]),
                        f"{cpp_ast.call_name(node)} operands exchanged")
        for child in node.named_children:
            if child != skipped:
                stack.append((child, code, cond or child == condition, literals))
    order = {k: n for n, k in enumerate(KINDS)}
    return sorted(out, key=lambda c: (src.row_of(c[1]), order[c[0]], c[1]))


def unique_block(src, start, end, new):
    """(old, new) for text[start:end] replaced by `new`, widened to whole lines and then by neighbouring lines until old
    occurs once in the file; None if never."""
    text = src.text
    first, last = src.row_of(start), src.row_of(end)
    rows = src.row_of(len(text))
    for _ in range(6):
        a, b = src.line_span(first, last)
        if text.count(text[a:b]) == 1:
            return text[a:b], text[a:start] + new + text[end:b]
        if first > 0:
            first -= 1
        a, b = src.line_span(first, last)
        if text.count(text[a:b]) != 1 and last < rows:
            last += 1
    return None


def added_lines(path, base, root=None):
    """1-based numbers of the lines the working tree adds to `path` against `base` (every line of a new file)."""
    r = subprocess.run(["git", "diff", "-U0", base, "--", str(path)], capture_output=True, text=True, cwd=root or ROOT)
    if r.returncode not in (0, 1):
        raise SystemExit(f"git diff {base} -- {path} failed: {r.stderr.strip()}")
    out = set()
    for m in re.finditer(r"^@@ -\d+(?:,\d+)? \+(\d+)(?:,(\d+))? @@", r.stdout, re.M):
        start, count = int(m.group(1)), int(m.group(2) or 1)
        out.update(range(start, start + count))
    return out


def body_of(text, offset):
    """{"qual", "lines": [first, last]} of the function around text[offset], None outside one; with "overload" (1, 2, ...)
    for a later function of the same name in the file."""
    blocks = cppblocks.blocks(text)
    block = cppblocks.enclosing(blocks, offset)
    if block is None:
        return None
    earlier = sum(b.qual == block.qual and b.start < block.start for b in blocks)
    return {"qual": block.qual, "lines": [text.count("\n", 0, block.start) + 1, text.count("\n", 0, block.close) + 1],
            **({"overload": earlier} if earlier else {})}


def body_key(m):
    """What tells the function bodies of mutant records apart, also after the lines above them changed."""
    body = m.get("body") or {}
    return m["file"], body.get("qual"), body.get("overload", 0)


def subtype_of(kind, old, new, note):
    """One of SUBTYPES for a candidate: `old` is the replaced part alone."""
    if kind == "drop":
        return "drop-store" if note.startswith("store") else "drop-call"
    if kind == "exit":
        return "exit-" + re.search(r"\b(return|continue|break)\b", old).group(1)
    if kind == "bound":
        return "bound-logic" if new in ("&&", "||") else "bound-cmp"
    if kind == "literal":
        return "literal-index" if note.startswith("`[") else "literal-scale"
    if kind == "float":
        return "float-assoc" if note.startswith("sum") else "float-minmax"
    return kind


_FLOAT_WORD = re.compile(r"\b(?:float|double)\b|\b(?:Add|Sub|Mul|Div|Min|Max)S[sS]?\(|(?<![\w.])(?:\d+\.\d*|\.\d+)(?:[eE][+-]?\d+)?f?\b")
_INTEGRAL = r"(?:std::)?(?:u?int(?:8|16|32|64)?_t|size_t|ptrdiff_t|int|unsigned|long|short|char)"


def operands_of(expression, body):
    """float, integral or unknown: what the operands of a float mutant are, by the words of the expression and the types
    the function's text declares its names with."""
    names = set(re.findall(r"(?<![\w.>:])[A-Za-z_]\w*(?!\w*\s*(?:\(|::|<))", expression))
    declared = lambda kind, name: re.search(rf"\b{kind}\s+(?:const\s+)?[&]?{re.escape(name)}\b", body)  # noqa: E731
    if _FLOAT_WORD.search(expression) or any(declared("(?:float|double)", n) for n in names):
        return "float"
    # Only when nothing is left open: a member, a call or an undeclared name could be a float.
    if names and not re.search(r"\(|->|\.", expression) and all(declared(_INTEGRAL, n) for n in names):
        return "integral"
    return "unknown"


def screen_labels(mutants, seed, earlier=()):
    """{(file, id): {policy: whether its first round has the mutant}} for generated mutants, as dicts with "file", "id",
    "operator", "body" and "operands". Per function body and operator the order is by a hash of the seed and the id, so it
    depends on neither the list's order nor any result. earlier: labelled mutants (with "screen_labels") of the same
    bodies, whose picks count against each body's share."""
    out, bodies = {}, {}
    for m in mutants:
        bodies.setdefault(body_key(m), {}).setdefault(m["operator"], []).append(m)
        out[(m["file"], m["id"])] = dict.fromkeys(SCREEN_POLICIES, False)
    taken = {}
    for m in earlier:
        taken.setdefault(body_key(m), []).append(m)
    for where, by_operator in bodies.items():
        for ms in by_operator.values():
            ms.sort(key=lambda m: hashlib.sha256(f"{seed} {m['file']} {m['id']}".encode()).hexdigest())
        had = taken.get(where, [])

        def picked(policy, *operators):
            return sum(m["screen_labels"].get(policy, False) and (not operators or m["operator"] in operators) for m in had)

        longest = max(map(len, by_operator.values()))
        in_turn = [by_operator[op][n] for n in range(longest) for op in SCREEN_ROUND if n < len(by_operator.get(op, ()))]
        for policy, most in (("four_then_expand_init", 4), ("eight_then_expand_init", 8)):
            for m in in_turn[:max(0, most - picked(policy))]:
                out[(m["file"], m["id"])][policy] = True
        first = [*by_operator.get("drop", []), *by_operator.get("exit", []),
                 *[m for m in in_turn if m["operator"] in ("bound", "literal")][:max(0, 2 - picked("tiers_init", "bound", "literal"))],
                 *by_operator.get("swap", [])[:max(0, 1 - picked("tiers_init", "swap"))],
                 *[m for m in by_operator.get("float", []) if m.get("operands") != "integral"]]
        for m in first:
            out[(m["file"], m["id"])].update(tiers_init=True, tiers_then_expand_init=True)
    return out


LIGHT_TIERS = ((4, 1), (8, 2), (float("inf"), 4))  # candidates in a function up to -> picks
LIGHT_ALL_ABOVE = 30  # above so many candidates every drop and exit is picked besides
HIGH_RISK = re.compile(r"(?:Read|Write|Load|Save|Parse|Serialize|Unpack|Decode)(?![a-z])[^:]*$")  # in a function's own name


def pick_key(m, seed=""):
    """Where a mutant stands in the order it is picked in: a hash of the file, the function and the mutant itself."""
    file, qual, overload = body_key(m)
    return hashlib.sha256("\0".join([seed, file, str(qual), str(overload), m["old"], m["new"]]).encode()).hexdigest()


def light_picks(ms):
    """The light list's share of one function's candidates `ms` (the module's docstring): deterministic, whatever their order."""
    never = [m for m in ms if m.get("operands") == "integral" and m["subtype"] == "float-minmax"]  # equivalent
    ms = [m for m in ms if m not in never]
    by = {}
    for m in sorted(ms, key=lambda m: (not m.get("shares_build", True), pick_key(m))):
        by.setdefault(m["operator"], []).append(m)
    count = next(n for most, n in LIGHT_TIERS if len(ms) <= most)
    out = []

    def take(*operators):
        """The first mutant left of the first operator that has one."""
        if len(out) < count:
            out.extend(next(([m] for op in operators for m in by.get(op, ()) if m not in out), []))

    if count == 1:
        take("drop", "exit", "bound", *KINDS)
    elif count == 2:
        take("drop")
        take("exit", "bound")
    else:
        for operators in (("drop",), ("exit",), ("bound",), ("swap", "literal")):
            take(*operators)
    while len(out) < min(count, len(ms)):  # a function without one of those kinds: its share stays the same
        have = [m["operator"] for m in out]
        take(*sorted(SCREEN_ROUND, key=have.count))
    if len(ms) > LIGHT_ALL_ABOVE:
        out += [m for op in ("drop", "exit") for m in by.get(op, ()) if m not in out]
    return out


def by_body(muts):
    out = {}
    for m in muts:
        out.setdefault(body_key(m), []).append(m)
    return out


def light_list(muts, skipped=()):
    """The light list of generated mutants, in their order. skipped: the body_key()s of functions that need none."""
    chosen = {id(m) for where, ms in by_body(muts).items() if where not in skipped for m in light_picks(ms)}
    return [m for m in muts if id(m) in chosen]


def draw_omitted(muts, light, count, seed, exclude=()):
    """(at most `count` of `muts` that are neither in `light` nor in `exclude`, how many there were to draw from). exclude:
    (file, mutant id) pairs. Those that share a build come first, and no function has a second one while another has none."""
    out_of_reach = {id(m) for m in light}
    named = lambda m: (m["file"], evidence.mutant_id(m["file"], [[m["old"], m["new"]]]))  # noqa: E731
    pool = [m for m in muts if id(m) not in out_of_reach and named(m) not in exclude
            and not (m.get("operands") == "integral" and m["subtype"] == "float-minmax")]
    turn = {}
    for ms in by_body(pool).values():
        for n, m in enumerate(sorted(ms, key=lambda m: (not m.get("shares_build", True), pick_key(m, seed)))):
            turn[id(m)] = n
    drawn = sorted(pool, key=lambda m: (turn[id(m)], not m.get("shares_build", True), pick_key(m, seed)))[:count]
    return sorted(drawn, key=lambda m: (m["file"], m["line"])), len(pool)


def excluded_ids(path):
    """The (file, id) pairs of a mutant list, or of every mutant a mutation stamp has run or planned."""
    data = json.loads(Path(path).read_text(encoding="utf-8-sig"))
    if isinstance(data, dict):
        return {(m["file"], m["id"]) for part in (data.get("runs", []), data.get("plans", [])) for r in part
                for m in r.get("mutants") or []}
    return {(evidence.norm_manifest(m["file"]), evidence.mutant_id(evidence.norm_manifest(m["file"]), [
        [e["old"], e["new"]] for e in (m["edits"] if "edits" in m else [m])])) for m in data}


def function_kinds(rel, text, keep=None):
    """(the body_key()s of the hook adapters in a file, those of the trivial functions, those of the others that touch the
    lines `keep`), by the rules evidence.py asks for mutants with."""
    text = text.replace("\r\n", "\n")
    blanked = cppblocks.blank(text)
    spans = evidence._adapter_namespace_spans(blanked)
    adapters, trivial, rest, earlier = set(), set(), set(), {}
    blocks = cppblocks.blocks(text)
    for block in sorted(blocks, key=lambda b: b.start):
        n = earlier[block.qual] = earlier.get(block.qual, -1) + 1
        if block.kind != "function" or cppblocks.enclosing(blocks, block.start) is not block:  # a lambda is its function's
            continue
        where = (rel, block.qual, n)
        if evidence.is_adapter_block(text, block, blanked=blanked, ns_spans=spans):
            adapters.add(where)
        elif evidence.is_trivial_body(text, block, blanked=blanked):
            trivial.add(where)
        else:
            first, last = text.count("\n", 0, block.start) + 1, text.count("\n", 0, block.close) + 1
            if keep is None or any(first <= n <= last for n in keep):
                rest.add(where)
    return adapters, trivial, rest


def mark_builds(text, rel, muts):
    """Set "shares_build" of a file's mutants: whether mutate.py can run them in one build with others."""
    import mutate  # it imports this module
    import mutate_schemata
    text = text.replace("\r\n", "\n")
    named = mutate.named_in_headers(rel)
    for m in muts:
        m["shares_build"] = rel.startswith("src/") and rel.endswith(".cpp") and \
            mutate_schemata.plan_mutant_form(text, [(m["old"], m["new"])], 1, named) is not None
    return muts


def in_functions(m, names):
    qual = (m.get("body") or {}).get("qual") or ""
    return any(qual == n or qual.endswith("::" + n) for n in names)


def label(muts, seed):
    """Set "screen_labels" and "screen_seed" of generated mutants (dicts of generate(), of one or more files)."""
    named = [{**m, "id": evidence.mutant_id(m["file"], [[m["old"], m["new"]]])} for m in muts]
    labels = screen_labels(named, seed)
    for m, n in zip(muts, named):
        m.update(screen_labels=labels[(n["file"], n["id"])], screen_seed=seed)
    return muts


def locked_seed(root):
    """The screen seed in the stamp of the checkout at `root`, None before a first freeze or run."""
    try:
        return ((evidence.load(root) or {}).get("screen") or {}).get("seed")
    except (OSError, ValueError):
        return None


def sample(muts, limit):
    """At most `limit` mutants: the kinds in turn, each kind's taken evenly over the file."""
    if not limit or len(muts) <= limit:
        return muts
    by_kind = {k: [m for m in muts if m["kind"] == k] for k in KINDS}
    share = {k: 0 for k in KINDS}
    left = limit
    while left:
        moved = False
        for k in KINDS:
            if left and share[k] < len(by_kind[k]):
                share[k] += 1
                left -= 1
                moved = True
        if not moved:
            break
    out = []
    for k in KINDS:
        v, n = by_kind[k], share[k]
        out += [v[(j * len(v)) // n] for j in range(n)] if n else []
    return sorted(out, key=lambda m: (m["file"], m["line"]))


def generate(rel, text, kinds=KINDS, keep=None):
    """The mutants of a file as mutate.py's dicts (plus kind, line, note and METADATA but the labels); keep: only those
    touching these lines."""
    src = cpp_ast.parse_cpp(text.replace("\r\n", "\n"))
    muts, seen = [], set()
    for kind, start, end, new, note in candidates(src):
        line = src.row_of(start) + 1
        if kind not in kinds or (keep is not None and not any(n in keep for n in range(line, src.row_of(end) + 2))):
            continue
        block = unique_block(src, start, end, new)
        if block is None or block in seen or block[0] == block[1]:
            continue
        seen.add(block)
        k = sum(1 for m in muts if m["kind"] == kind and m["line"] == line)
        name = f"gen-{kind}-L{line}" + (f"-{k + 1}" if k else "")
        old, body = src.text[start:end], body_of(src.text, start)
        more = {}
        if kind == "float":
            a, b = body["lines"] if body else (line, line)
            more["operands"] = operands_of(old, "\n".join(src.text.split("\n")[a - 1:b]))
        muts.append({"name": name, "file": rel, "old": block[0], "new": block[1], "kind": kind, "line": line, "note": note,
                     "display": f"{Path(rel).stem}-{name}", "operator": kind, "subtype": subtype_of(kind, old, new, note),
                     "body": body, **more})
    return muts


METADATA = ("display", "operator", "subtype", "body", "operands", "screen_labels", "screen_seed")


def changed_sources(root, base):
    """(merge base, files, the untracked ones among them): the src/ .cpp files and headers the working tree adds or changes
    since it left BASE."""
    def git(*args):
        return subprocess.run(["git", "-c", "core.quotePath=false", "-C", str(root), *args], capture_output=True, text=True,
                              encoding="utf-8", check=True).stdout.splitlines()
    start = git("merge-base", base, "HEAD")[0]
    new = set(git("ls-files", "--others", "--exclude-standard", "--", "src"))
    names = {*git("diff", "--name-only", "--diff-filter=d", start, "--", "src"), *new}
    names = sorted(n for n in names if n.endswith((".cpp", ".h", ".hpp", ".inl")) and not n.startswith("src/hook/"))
    return start, names, new


def without_wide_headers(root, files):
    """(files, notices): the files without the headers above mutate.py's fanout limit, and a line for each of those."""
    import mutate  # it imports this module
    headers = [f for f in files if f.lower().endswith(mutate.HEADER_SUFFIXES)]
    counts = mutate.header_fanout(root, headers) if headers else {}
    wide = {h: n for h, (n, _) in counts.items() if n > mutate.HEADER_FANOUT_HIGH}
    return [f for f in files if f not in wide], [
        f"mutgen: skipped {h}: {n} dependent .cpp files (over {mutate.HEADER_FANOUT_HIGH}); name it or pass --allow-wide-headers"
        for h, n in sorted(wide.items())]


def changed_light_list(root, base):
    """The light list of `mutgen.py --diff BASE` for the checkout at `root`: what review_packet.py holds a plan against."""
    root = Path(root).resolve()
    start, files, untracked = changed_sources(root, base)
    muts, skipped = [], set()
    for rel in without_wide_headers(root, files)[0]:
        text = (root / rel).read_text(encoding="utf-8")
        keep = None if rel in untracked else added_lines(root / rel, start, root)
        made = mark_builds(text, rel, generate(rel, text, keep=keep))
        adapters, trivial, _ = function_kinds(rel, text, keep)
        muts += [m for m in made if body_key(m) not in adapters]
        skipped |= trivial
    return light_list(muts, skipped)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("files", nargs="*", help="source files (repo-relative); none with --diff: those changed against BASE")
    ap.add_argument("--diff", metavar="BASE", help="only lines the working tree adds against BASE (e.g. main)")
    ap.add_argument("--lines", metavar="A-B", help="only this 1-based line range (one file)")
    ap.add_argument("--kinds", default=",".join(KINDS), help="comma list of: " + ", ".join(KINDS))
    ap.add_argument("--function", metavar="Q[,Q2]", help="only the mutants in these functions (`cFoo::Read` or `Read`)")
    ap.add_argument("--full", action="store_true",
                    help="every candidate, not the light list: saves and loading, simulation, parsers, unfamiliar ABI, and the "
                         "function or file where a survivor was a real test gap")
    ap.add_argument("--max", type=int, default=0, help="with --full: mutants at most, sampled evenly (0 = all)")
    ap.add_argument("--draw-omitted", "--coordinator-draw", type=int, metavar="N",
                    help="N mutants the light list leaves out, for the coordinator's check of a merge")
    ap.add_argument("--draw-seed", default="", help="with --draw-omitted: what orders the draw (the merge's SHA)")
    ap.add_argument("--exclude", action="append", default=[], metavar="F",
                    help="with --draw-omitted: also leave out the mutants of this list or mutation stamp")
    ap.add_argument("--out", help="the mutants file to write (for tools/mutate.py)")
    ap.add_argument("--list", action="store_true", help="print the mutants, one line each")
    ap.add_argument("--allow-wide-headers", action="store_true",
                    help="without files: also mutate changed headers that more than 100 .cpp files depend on")
    ap.add_argument("--screen-seed", help="the seed of screen_labels (default: the stamp's locked one, else random)")
    a = ap.parse_args()
    kinds = [k for k in a.kinds.split(",") if k]
    bad = [k for k in kinds if k not in KINDS]
    if bad:
        ap.error(f"unknown kind(s) {', '.join(bad)}")
    if not a.out and not a.list:
        ap.error("give --out FILE or --list")
    if a.max and not a.full:
        ap.error("--max samples a --full list; the light list has its own size")
    if a.full and a.draw_omitted is not None:
        ap.error("--draw-omitted draws from what the light list leaves out: not with --full")
    if a.draw_omitted is not None and a.draw_omitted < 1:
        ap.error("--draw-omitted needs a number above 0")
    if a.draw_omitted is None and (a.exclude or a.draw_seed):
        ap.error("--exclude and --draw-seed go with --draw-omitted")
    try:
        exclude = set().union(*map(excluded_ids, a.exclude))
    except (OSError, ValueError, KeyError, TypeError) as e:
        ap.error(f"can't read the mutants to exclude: {type(e).__name__}: {e}")
    base, untracked = a.diff, set()
    if not a.files:
        if not a.diff or a.lines:
            ap.error("name source files, or give --diff BASE alone for those changed against it")
        try:
            base, a.files, untracked = changed_sources(Path.cwd(), a.diff)
        except (subprocess.CalledProcessError, IndexError) as e:
            ap.error(f"can't tell what changed against {a.diff}: {str(getattr(e, 'stderr', '') or e).strip()}")
        if not a.allow_wide_headers:
            a.files, notices = without_wide_headers(Path.cwd(), a.files)
            for line in notices:
                print(line)
        print(f"mutgen: {len(a.files)} file(s) changed against {a.diff}: {', '.join(a.files[:6])}"
              + (f" (+{len(a.files) - 6})" if len(a.files) > 6 else ""))
    functions = [q.strip() for q in (a.function or "").split(",") if q.strip()]
    muts, adapters, trivial, others = [], set(), set(), set()
    for f in a.files:
        path = Path(f) if Path(f).is_absolute() else Path.cwd() / f
        rel = path.resolve().relative_to(Path.cwd().resolve()).as_posix()
        keep = None
        if a.diff and f not in untracked:  # git diff knows no lines of an untracked file: all are new
            keep = added_lines(path, base)
        if a.lines:
            lo, hi = (int(x) for x in a.lines.split("-"))
            keep = set(range(lo, hi + 1)) & keep if keep is not None else set(range(lo, hi + 1))
        text = path.read_text(encoding="utf-8")
        made = generate(rel, text, kinds, keep)
        if functions:
            made = [m for m in made if in_functions(m, functions)]
        if not a.full:
            mark_builds(text, rel, made)
            for known, found in zip((adapters, trivial, others), function_kinds(rel, text, keep)):
                known |= found
        muts += made
    if functions and not muts:
        ap.error(f"no mutant in a function named {', '.join(functions)}")
    total, notes = len(muts), []
    if a.full:
        muts = label(sample(muts, a.max), a.screen_seed or locked_seed(Path.cwd()) or secrets.token_hex(8))
        what = f"{len(muts)} mutants" + (f" of {total} possible (--max {a.max})" if total > len(muts) else "")
    else:
        muts = [m for m in muts if body_key(m) not in adapters]  # mutate.py refuses one no test reaches; never evidence
        light = light_list(muts, trivial)
        if a.draw_omitted is not None:
            muts, pool = draw_omitted(muts, light, a.draw_omitted, a.draw_seed, exclude)
            what = f"{len(muts)} mutants drawn from {pool} the light list leaves out"
            if len(muts) < a.draw_omitted:
                notes.append(f"mutgen: only {len(muts)} of the {a.draw_omitted} asked for: there are no more to draw")
        else:
            muts = light
            what = f"light list: {len(muts)} mutants of {total} possible in {len(by_body(muts))} function(s)"
            have = set(by_body(muts))
            bare = sorted(q or "?" for f, q, n in others if (f, q, n) not in have and not (
                functions and not in_functions({"body": {"qual": q}}, functions)))
            if bare and set(kinds) == set(KINDS):
                notes.append(f"mutgen: {len(bare)} nontrivial function(s) without a candidate, write one by hand for each that is "
                             f"newly verified: {', '.join(bare)}")
            risky = sorted({q for _, q, _ in have if q and HIGH_RISK.search(q)})
            if risky:
                notes.append(f"mutgen: {len(risky)} function(s) look like saving, loading or parsing; take those with --full: "
                             + ", ".join(risky))
    counts = ", ".join(f"{k} {sum(1 for m in muts if m['kind'] == k)}" for k in KINDS if any(m["kind"] == k for m in muts))
    if a.list:
        for m in muts:
            print(f"{m['file']}:{m['line']}  {m['name']}  {m['note']}")
    if a.out:
        Path(a.out).parent.mkdir(parents=True, exist_ok=True)
        Path(a.out).write_text(json.dumps([{k: m[k] for k in ("name", "file", "old", "new", *METADATA) if k in m} for m in muts], indent=1),
                               encoding="utf-8", newline="\n")
    for line in notes:
        print(line)
    print(what + (f": {counts}" if counts else "") + (f" -> {a.out}" if a.out else ""))
    return 0


if __name__ == "__main__":
    sys.exit(main())
