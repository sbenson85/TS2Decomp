"""Mutant schemata for tools/mutate.py: rewrite eligible `.cpp` mutants into runtime branches so one build serves many.

Uses tools/cpp_ast.py (tree-sitter-cpp) to locate the exact AST construct enclosing each mutant edit, so strings,
character literals, comments, templates, `for` headers, constructor initializers, local initializers, and 2-statement
swaps are handled accurately without ad-hoc regex parsing.

A schemata build contains every eligible mutant k of a file at once, each behind `ts2_active_mutant_id == k`; the
difftest runner (harness/main.cpp) defines the id (0 = the unmutated code; `TS2_MUTANT_ID` / `--mutant-id`).
The rewrite is still conservative: whatever is at class scope, inside preprocessor directives, touches declarations or
references in a way no form below covers, or fails an AST re-parse stays in mutate.py's classic queue (why_classic says why).

The first AST rewrite forms (`plan_edit`):
  condition    the edit lies inside the boolean expression of `if (...)`, `while (...)`, `do ... while (...)`, or the
               condition clause of `for (init; COND; update)`: rewritten to
               `((ID == k) ? static_cast<bool>(new) : static_cast<bool>(old))`;
  initializer  the edit lies inside the RHS value expression of a non-static local `init_declarator` of a named scalar or
               pointer type T (or inside the one argument of a data member's constructor `field_initializer`, whose T is
               `decltype(mFoo)`): rewritten to `((ID == k) ? ts2_as<T>(new) : ts2_as<T>(old))`;
  statement    the edit lies inside one simple, declaration-free statement (expression/return/break/continue/throw, or
               an unbraced `if` without `else`): rewritten to `if (ID == k) { new } else { old }` (wrapped in `{ ... }`
               when the parent is an unbraced `if`/`else`/`for`/`while` body);
  stmt_slice   the edit spans a contiguous slice of simple, declaration-free sibling statements inside one
               `compound_statement` (e.g. a `mutgen.py` 2-statement swap): rewritten to
               `if (ID == k) { new } else { old }`.

The two branches of `c ? new : old` have one common type, so a bare ternary can change what either branch means, the
unmutated one included: with `auto x = 1u` mutated to `1` both give an unsigned x, and the mutant "survives" though alone
it would pick another overload. So every ternary here converts each branch on its own to the type the original
initialisation or condition gives it, by the same implicit conversion, and an expression whose type nobody names (`auto`,
a base class's or class member's constructor argument, a class-type local) stays classic. Where the text can't tell a
class from an enum or a typedef, `ts2_as` refuses the class: that is a compile error on the mutant's own line, and
`blame` sends just that mutant to the classic queue. The statement forms keep whole statements apart and mix no types.

Later forms (NEW_FORMS; `mutate.py --schemata-crosscheck` runs a sample of them again as classic builds), each tried only
when none above fits, each only where the code runs in a function that isn't constexpr (_runtime_use):
  cond_declaration  the initialiser in `if (T *p = ...)` / `while (T x = ...)` with T a named scalar or pointer: as initializer
  cast_argument     inside the argument of a named cast (`auto *p = static_cast<T *>(...)`), which gives both branches its type
  literal           one literal replaced by another of the same type (`true`, `3u`, `0.5f`, a string of the same length)
  case_slice        stmt_slice among the statements after a `case` label
  constant          the value of a `const` scalar, string or table with constant initialisation (`constexpr T kFoo = 5;` in a
                    namespace, a `static const` local). The declaration stays as it is and a second constant
                    `constexpr decltype(kFoo) ts2_m<k>_kFoo = <new>;` follows it; every use of kFoo becomes
                    `((ID == k) ? ts2_m<k>_kFoo : kFoo)`: two lvalues of one type, so an lvalue of that type
  enumerator        an enumerator's literal value: every use becomes `((ID == k) ? static_cast<decltype(kFoo)>(<new>) : kFoo)`
Static storage is never initialised by a branch: it is filled before the runner sets the id, so the mutant would vanish.
Both constants of the `constant` form are filled unconditionally, and only the uses, which run later, choose. That needs
every use to be one that runs (_runtime_use): one in a case label, an array size, a template argument, a static_assert, a
constexpr function or another constant keeps the mutant classic, as does a constant a header names (`shared`).

Pure functions on text (no files), so tests/ can check them; mutate.py owns the build, the runs and the restore.
"""
import os
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
from cpp_ast import (blank_literals, cast_type, enclosing_node, has_preproc_or_error, is_preproc, parse_bytes,  # noqa: E402
                     parse_cpp, walk)

ID = "ts2_active_mutant_id"
# One line, so the file's other lines keep their distance. ts2_as<T>(e) is e converted as in `T x = e;`, for no class.
DECL = (f'extern "C" int {ID}; template <class T> requires(!__is_class(T) && !__is_union(T)) '
        "__forceinline T ts2_as(T value) { return value; }\n")

_SIMPLE_STMT_TYPES = {
    "expression_statement",
    "return_statement",
    "break_statement",
    "continue_statement",
    "throw_statement",
}
NEW_FORMS = ("cond_declaration", "cast_argument", "literal", "case_slice", "constant", "enumerator")
_BLOCK_OWNERS = {"compound_statement", "case_statement"}
_SINGLE_BODY_OWNERS = {"if_statement", "else_clause", "for_statement", "for_range_loop", "while_statement", "do_statement"}
_DISALLOWED_EXPR_TYPES = {
    "declaration",
    "initializer_list",
    "compound_literal_expression",
    "comma_expression",
    "lambda_expression",
}
_DISALLOWED_DECL_QUALIFIERS = {"static", "constinit", "consteval", "extern", "thread_local", "typedef"}


def _contains_comment(text_piece):
    return "//" in text_piece


def _in_function(node):
    cur = node
    while cur is not None:
        if cur.type == "function_definition":
            return True
        cur = cur.parent
    return False


def _in_forbidden_ancestor(node):
    cur = node
    while cur is not None:
        if is_preproc(cur) or cur.type in ("comment", "ERROR"):
            return True
        cur = cur.parent
    return False


def _is_simple_stmt(node):
    """True when `node` is a single declaration-free statement safe to wrap in `if (ID == k) { ... } else { ... }`."""
    if has_preproc_or_error(node):
        return False
    if node.type in _SIMPLE_STMT_TYPES:
        return True
    if node.type == "if_statement":
        if node.child_by_field_name("alternative") is not None:
            return False
        cond = node.child_by_field_name("condition")
        if cond is not None and _cond_has_decl(cond):
            return False
        cons = node.child_by_field_name("consequence")
        return cons is not None and cons.type in _SIMPLE_STMT_TYPES and not has_preproc_or_error(cons)
    return False


def _cond_has_decl(cond_clause):
    val = cond_clause.child_by_field_name("value")
    return val is None or val.type == "declaration"


def _decl_is_local_value(decl_node):
    """True when a local `declaration` is non-static, non-constexpr, inside a function body."""
    if decl_node.type != "declaration" or has_preproc_or_error(decl_node):
        return False
    if decl_node.parent is None or decl_node.parent.type not in ("compound_statement", "for_statement", "case_statement"):
        return False
    if not _in_function(decl_node):
        return False
    for child in decl_node.children:
        if child.type in ("storage_class_specifier", "type_qualifier"):
            tok = child.text.decode("utf-8", errors="replace").strip()
            if tok in _DISALLOWED_DECL_QUALIFIERS:
                return False
    return True


_CLASS_NAME = re.compile(r"(?:\w+::)*(?:c[A-Z]\w*|string|string_view|wstring)$")  # a class of ours: never a scalar
_DATA_MEMBER = re.compile(r"m[A-Z0-9_]\w*$")


def _scalar_type(decl, declarator):
    """The type a local's initialiser is converted to (`uint32_t`, `const char *`), or None when the declaration doesn't
    name a scalar or pointer type: `auto`, a class or template, an array, a reference."""
    kind = decl.child_by_field_name("type")
    if kind is None or kind.type not in ("primitive_type", "sized_type_specifier", "type_identifier", "qualified_identifier"):
        return None
    name, stars = " ".join(kind.text.decode("utf-8").split()), 0
    while declarator is not None and declarator.type == "pointer_declarator":
        stars += 1
        declarator = declarator.child_by_field_name("declarator")
    if declarator is None or declarator.type != "identifier" or "decltype" in name or name == "auto":
        return None
    if not stars:
        return None if "<" in name or _CLASS_NAME.match(name) else name
    # `constexpr` and a `const` after the `*` are the variable's own.
    quals = [c.text.decode("utf-8") for c in decl.children if c.type == "type_qualifier"]
    return " ".join([q for q in quals if q in ("const", "volatile")] + [name, "*" * stars])


def _branches(k, new, old, convert):
    """`new` or `old`, each converted on its own by `convert` (`static_cast<bool>`, `ts2_as<T>`), or None when the text
    can't stand in one."""
    if not _valid_expr_snippet(old) or not _valid_expr_snippet(new) or _contains_comment(new.splitlines()[-1]):
        return None
    return f"(({ID} == {k}) ? {convert}({new}) : {convert}({old}))"


def _valid_expr_snippet(expr_text):
    """Verify `expr_text` parses cleanly as a C++ expression with no errors or preprocessor lines."""
    s = expr_text.strip()
    if not s or "#" in s:
        return False
    tree = parse_bytes(f"void __ts2_chk() {{ (void)({s}); }}\n".encode("utf-8"))
    return not tree.root_node.has_error


def _valid_stmts_snippet(stmts_text):
    """Verify `stmts_text` parses cleanly as 0+ simple, declaration-free statements inside a block."""
    s = stmts_text.strip()
    if "#" in s:
        return False
    if not s or s == ";":
        return True
    tree = parse_bytes(f"void __ts2_chk() {{\n{s}\n}}\n".encode("utf-8"))
    if tree.root_node.has_error:
        return False
    fn = next((c for c in tree.root_node.children if c.type == "function_definition"), None)
    if fn is None:
        return False
    body = fn.child_by_field_name("body")
    if body is None or body.type != "compound_statement":
        return False
    stmts = [c for c in body.named_children if c.type != "comment"]
    if not stmts:
        return True
    return all(_is_simple_stmt(c) for c in stmts)


def _format_if_else(k, new_body, old_body, wrap_braces=False):
    nb = new_body.strip() or ";"
    ob = old_body.strip() or ";"
    if _contains_comment(nb) or "\n" in nb:
        nb_part = f"\n{nb}\n"
    else:
        nb_part = f" {nb} "
    if _contains_comment(ob) or "\n" in ob:
        ob_part = f"\n{ob}\n"
    else:
        ob_part = f" {ob} "
    out = f"if ({ID} == {k}) {{{nb_part}}} else {{{ob_part}}}"
    return f"{{ {out} }}" if wrap_braces else out


def _trim_span_bytes(data, bs, be):
    """Shrink [bs, be) inward past pure ASCII whitespace (when bs < be) so the AST lookup lands on real tokens."""
    s, e = bs, be
    while s < e and data[s:s + 1] in (b" ", b"\t", b"\r", b"\n"):
        s += 1
    while e > s and data[e - 1:e] in (b" ", b"\t", b"\r", b"\n"):
        e -= 1
    return (s, e) if s < e else (bs, be)


def _try_condition(data, node, bs, be, new_bytes, k):
    """Form A: boolean condition of `if`, `while`, `do-while`, or `for`."""
    cur = node
    while cur is not None:
        if cur.type == "condition_clause":
            parent = cur.parent
            if parent is None or parent.type not in ("if_statement", "while_statement", "do_statement"):
                return None
            if has_preproc_or_error(cur) or _cond_has_decl(cur):
                return None
            val = cur.child_by_field_name("value")
            if val is None or not (val.start_byte <= bs and be <= val.end_byte):
                return None
            old_b = data[val.start_byte:val.end_byte]
            new_b = data[val.start_byte:bs] + new_bytes + data[be:val.end_byte]
            branches = _branches(k, new_b.decode("utf-8"), old_b.decode("utf-8"), "static_cast<bool>")
            return (val.start_byte, val.end_byte, branches) if branches else None
        if cur.type == "for_statement":
            cond = cur.child_by_field_name("condition")
            if cond is not None and cond.start_byte <= bs and be <= cond.end_byte and not has_preproc_or_error(cond):
                old_b = data[cond.start_byte:cond.end_byte]
                new_b = data[cond.start_byte:bs] + new_bytes + data[be:cond.end_byte]
                branches = _branches(k, new_b.decode("utf-8"), old_b.decode("utf-8"), "static_cast<bool>")
                return (cond.start_byte, cond.end_byte, branches) if branches else None
        cur = cur.parent
    return None


def _only_argument(node):
    """The expression in a parenthesised argument list of one, None for any other list; another node as it is."""
    if node is None or node.type != "argument_list":
        return node
    inner = [c for c in node.named_children if c.type != "comment"]
    return inner[0] if len(inner) == 1 else None


def _try_initializer(data, node, bs, be, new_bytes, k):
    """Form B: RHS expression of a local `init_declarator` or a single ctor `field_initializer` argument."""
    cur = node
    while cur is not None:
        if cur.type == "init_declarator":
            decl = cur.parent
            if decl is None or not _decl_is_local_value(decl):
                return None
            kind = _scalar_type(decl, cur.child_by_field_name("declarator"))
            if kind is None:
                return None
            val = _only_argument(cur.child_by_field_name("value"))  # `int x(1);`
            if val is None or val.type in _DISALLOWED_EXPR_TYPES or has_preproc_or_error(val):
                return None
            if not (val.start_byte <= bs and be <= val.end_byte):
                return None
            old_s = data[val.start_byte:val.end_byte].decode("utf-8")
            new_s = (data[val.start_byte:bs] + new_bytes + data[be:val.end_byte]).decode("utf-8")
            ternary = _branches(k, new_s, old_s, f"ts2_as<{kind}>")
            if ternary is None:
                return None
            # Local `constexpr` inside a function becomes `const` so the runtime ternary compiles; if the variable is
            # used in a `case` or `static_assert`, compile-error blame moves just this mutant back to classic.
            cx = next((c for c in decl.children if c.type == "type_qualifier" and c.text == b"constexpr"), None)
            if cx is not None:
                pre = data[decl.start_byte:cx.start_byte].decode("utf-8")
                mid = data[cx.end_byte:val.start_byte].decode("utf-8")
                post = data[val.end_byte:decl.end_byte].decode("utf-8")
                return decl.start_byte, decl.end_byte, f"{pre}const{mid}{ternary}{post}"
            return val.start_byte, val.end_byte, ternary
        if cur.type == "field_initializer":
            if has_preproc_or_error(cur):
                return None
            name = cur.named_children[0].text.decode("utf-8")
            arg = _only_argument(next((c for c in cur.children if c.type == "argument_list"), None))
            if not _DATA_MEMBER.match(name) or arg is None or not (arg.start_byte <= bs and be <= arg.end_byte):
                return None  # a base class, or a class member with several arguments
            if arg.type in _DISALLOWED_EXPR_TYPES or has_preproc_or_error(arg):
                return None
            old_s = data[arg.start_byte:arg.end_byte].decode("utf-8")
            new_s = (data[arg.start_byte:bs] + new_bytes + data[be:arg.end_byte]).decode("utf-8")
            ternary = _branches(k, new_s, old_s, f"ts2_as<decltype({name})>")
            return (arg.start_byte, arg.end_byte, ternary) if ternary else None
        cur = cur.parent
    return None


def _try_statement(data, node, bs, be, new_bytes, k):
    """Form C: one simple statement (including unbraced `if (c) <simple>;` or single-statement body)."""
    cur = node
    while cur is not None:
        if cur.type in _SIMPLE_STMT_TYPES or cur.type == "if_statement":
            parent = cur.parent
            if parent is None:
                return None
            # For an unbraced `if (a) return 5;` (no else), prefer wrapping the outer `if_statement` when we're in its
            # consequence and the edit isn't just a condition edit (already checked by _try_condition).
            if (cur.type in _SIMPLE_STMT_TYPES and parent.type == "if_statement"
                    and parent.child_by_field_name("consequence") == cur
                    and parent.child_by_field_name("alternative") is None
                    and _is_simple_stmt(parent)):
                cur = parent
                parent = cur.parent
            if not _is_simple_stmt(cur):
                return None
            if not (cur.start_byte <= bs and be <= cur.end_byte):
                return None
            if parent.type not in _BLOCK_OWNERS and parent.type not in _SINGLE_BODY_OWNERS:
                return None
            if not _in_function(cur):
                return None
            old_s = data[cur.start_byte:cur.end_byte].decode("utf-8")
            new_s = (data[cur.start_byte:bs] + new_bytes + data[be:cur.end_byte]).decode("utf-8")
            if not _valid_stmts_snippet(new_s):
                return None
            # An unbraced body of `if`/`else`/`for`/`while` needs `{ ... }` around `if (ID == k) ... else ...`
            # (avoiding any dangling-else or loop-body ambiguity).
            wrap_braces = parent.type in _SINGLE_BODY_OWNERS
            return cur.start_byte, cur.end_byte, _format_if_else(k, new_s, old_s, wrap_braces=wrap_braces)
        if cur.type == "compound_statement":
            break
        cur = cur.parent
    return None


def _try_stmt_slice(data, node, bs, be, new_bytes, k, owner="compound_statement"):
    """Form D: contiguous slice of simple declaration-free sibling statements inside one `compound_statement`, or with
    `owner` "case_statement" among those after a `case` label."""
    if node.type != owner or not _in_function(node):
        return None
    label = node.child_by_field_name("value")
    children = [c for c in node.named_children if c.type != "comment" and c != label]
    hit = [c for c in children if c.end_byte > bs and c.start_byte < be]
    if not hit:
        return None
    first, last = hit[0], hit[-1]
    i0, i1 = children.index(first), children.index(last)
    slice_nodes = children[i0:i1 + 1]
    if not all(_is_simple_stmt(c) for c in slice_nodes):
        return None
    # Allow trailing/leading comment siblings inside [bs, be) when the mutant deletes/replaces a line that carried one.
    eff_bs, eff_be = bs, be
    if eff_bs < first.start_byte:
        between = [c for c in node.children if c.end_byte > eff_bs and c.start_byte < first.start_byte]
        if all(c.type == "comment" for c in between):
            eff_bs = first.start_byte
        else:
            return None
    if eff_be > last.end_byte:
        between = [c for c in node.children if c.start_byte >= last.end_byte and c.start_byte < eff_be]
        if all(c.type == "comment" for c in between):
            # Include the trailing comment span cleanly in old_s/new_s (or drop it on statement deletion).
            end_byte = eff_be
            if not new_bytes.strip() or new_bytes.strip() == b";":
                eff_be = last.end_byte
                end_byte = last.end_byte
        else:
            return None
    else:
        end_byte = last.end_byte
    # Reject preprocessor directives nested between sibling statements.
    for raw in node.children:
        if raw.start_byte >= first.start_byte and raw.end_byte <= end_byte and is_preproc(raw):
            return None
    old_s = data[first.start_byte:end_byte].decode("utf-8")
    new_s = (data[first.start_byte:eff_bs] + new_bytes + data[eff_be:end_byte]).decode("utf-8")
    if not _valid_stmts_snippet(new_s):
        return None
    return first.start_byte, end_byte, _format_if_else(k, new_s, old_s, wrap_braces=False)


# Where an expression is needed when compiling, or is no value at all: a runtime branch can't stand there.
_NOT_RUNTIME = {"template_argument_list", "template_parameter_list", "parameter_list", "array_declarator", "abstract_array_declarator",
                "static_assert_declaration", "sizeof_expression", "alignof_expression", "decltype", "noexcept", "enumerator_list",
                "attribute_declaration", "attribute_specifier", "alignas_qualifier", "bitfield_clause", "requires_clause",
                "concept_definition", "type_descriptor", "ERROR"}
_CONSTANT_QUALIFIERS = {"constexpr", "consteval", "constinit"}


def _qualifiers(node):
    """The words before a declaration's or function's declarator: `static`, `constexpr`, `const`, ..."""
    return {c.text.decode("utf-8", errors="replace").strip() for c in node.children
            if c.type in ("storage_class_specifier", "type_qualifier")}


def _runtime_use(node):
    """Whether `node` is evaluated when the enclosing function runs (and that function is no constexpr one)."""
    child, cur = node, node.parent
    while cur is not None:
        if cur.type in _NOT_RUNTIME or is_preproc(cur):
            return False
        if cur.type == "case_statement" and cur.child_by_field_name("value") == child:
            return False
        if cur.type == "if_statement" and child.type == "condition_clause" and any(c.type == "constexpr" for c in cur.children):
            return False
        if cur.type == "declaration" and _qualifiers(cur) & (_CONSTANT_QUALIFIERS | {"static", "thread_local", "extern"}):
            return False
        if cur.type in ("field_declaration", "optional_parameter_declaration"):
            return False
        if cur.type == "function_definition":
            return not _qualifiers(cur) & _CONSTANT_QUALIFIERS
        child, cur = cur, cur.parent
    return False


def _select(k, new, old):
    return f"(({ID} == {k}) ? {new} : {old})"


def _try_cond_declaration(data, node, bs, be, new_bytes, k):
    """`if (T *p = <edit>)`: the initialiser of a condition's declaration, whose type is a named scalar or pointer."""
    cur = node
    while cur is not None and cur.type not in ("declaration", "compound_statement", "function_definition"):
        cur = cur.parent
    if cur is None or cur.type != "declaration" or cur.parent is None or cur.parent.type != "condition_clause":
        return None
    val = cur.child_by_field_name("value")
    kind = _scalar_type(cur, cur.child_by_field_name("declarator"))
    if val is None or kind is None or val.type in _DISALLOWED_EXPR_TYPES or has_preproc_or_error(cur):
        return None
    if not (val.start_byte <= bs and be <= val.end_byte) or not _runtime_use(val):
        return None
    old = data[val.start_byte:val.end_byte].decode("utf-8")
    new = (data[val.start_byte:bs] + new_bytes + data[be:val.end_byte]).decode("utf-8")
    branches = _branches(k, new, old, f"ts2_as<{kind}>")
    return (val.start_byte, val.end_byte, branches) if branches else None


def _try_cast_argument(data, node, bs, be, new_bytes, k):
    """Inside the argument of the outermost named cast (`static_cast<T>(<edit>)`): both branches are that cast, so both have
    its type. Not a cast to a class (its constructor could take the argument either way) or a reference."""
    cur, found = node, None
    while cur is not None and cur.type not in ("declaration", "compound_statement", "lambda_expression", "function_definition"):
        if cur.type == "call_expression" and cast_type(cur) is not None:
            args = cur.child_by_field_name("arguments")
            if args is not None and args.start_byte < bs and be < args.end_byte:
                found = cur
        cur = cur.parent
    if found is None or has_preproc_or_error(found) or not _runtime_use(found):
        return None
    kind = found.child_by_field_name("function").text.decode("utf-8").split("<", 1)[-1].rsplit(">", 1)[0].strip()
    if kind.endswith("&") or "decltype" in kind or not kind.endswith("*") and _CLASS_NAME.match(kind):
        return None
    old = data[found.start_byte:found.end_byte].decode("utf-8")
    new = (data[found.start_byte:bs] + new_bytes + data[be:found.end_byte]).decode("utf-8")
    if not _valid_expr_snippet(old) or not _valid_expr_snippet(new) or _contains_comment(new):
        return None
    return found.start_byte, found.end_byte, _select(k, new, old)


_INT = re.compile(r"(0[xX][0-9a-fA-F']+|0[bB][01']+|[0-9][0-9']*)([uUlLzZ]*)$")
_FLOAT = re.compile(r"(?:\d[\d']*\.[\d']*|\.\d[\d']*|\d[\d']*(?=[eE]))(?:[eE][+-]?\d+)?([fFlL]?)$")
_PLAIN_STRING = re.compile(r'((?:u8|u|U|L)?)"([^"\\\n]*)"$')


def _literal_type(text):
    """A key two literals share only when they have one type: (kind, suffix, size class), or None for what isn't known. A
    string's holds its length, which is part of its type."""
    if text in ("true", "false"):
        return ("bool",)
    m = _INT.match(text)
    if m:
        digits = m.group(1).replace("'", "")
        octal = len(digits) > 1 and digits.isdigit() and digits[0] == "0"
        if octal and not re.fullmatch(r"[0-7]+", digits):
            return None
        value = int(digits, 8 if octal else 0)
        size = next((n for n, top in enumerate((0x7fffffff, 0xffffffff, 0x7fffffffffffffff, 0xffffffffffffffff))
                     if value <= top), None)
        # Above INT_MAX a decimal literal takes other types than a hexadecimal one.
        return None if size is None else ("int", m.group(2).lower(), size, bool(size) and digits.isdigit() and not octal)
    m = _FLOAT.match(text)
    if m:
        return ("float", m.group(1).lower())
    m = _PLAIN_STRING.match(text)
    if m:
        if m.group(1) in ("u", "U", "L") and not m.group(2).isascii():
            return None
        return ("string", m.group(1), len(m.group(2).encode("utf-8")))
    m = re.fullmatch(r"((?:u8|u|U|L)?)'[ -&(-\[\]-~]'", text)
    return ("char", m.group(1)) if m else None


def _try_literal(data, node, bs, be, new_bytes, k):
    """One literal replaced by another of the very same type, wherever it is evaluated at run time."""
    if node.type in ("string_content", "character", '"', "'"):
        node = node.parent
    if node.type not in ("number_literal", "true", "false", "string_literal", "char_literal") or not _runtime_use(node):
        return None
    if node.parent.type in ("concatenated_string", "user_defined_literal"):
        return None
    old = data[node.start_byte:node.end_byte].decode("utf-8")
    new = (data[node.start_byte:bs] + new_bytes + data[be:node.end_byte]).decode("utf-8")
    if _literal_type(old) is None or _literal_type(old) != _literal_type(new):
        return None
    return node.start_byte, node.end_byte, _select(k, new, old)


def _names(src):
    """{identifier: its nodes} of a parsed file, kept with it."""
    if not hasattr(src, "names"):
        src.names = {}
        for n in walk(src.root):
            if n.type.endswith("identifier") and n.type != "qualified_identifier":
                src.names.setdefault(n.text, []).append(n)
        src.code = blank_literals(src.text)
    return src.names


def _uses(src, declared):
    """The uses of the constant whose declaration has the identifier `declared`: every other mention of the name in the
    file, or None when one of them isn't plainly a value read at run time."""
    name = declared.text
    nodes = [n for n in _names(src).get(name, []) if n.start_byte != declared.start_byte]
    # Each mention in the code (a macro's body too) must be one the parser saw.
    if len(re.findall(rf"(?<!\w){re.escape(name.decode('utf-8'))}(?!\w)", src.code)) != len(nodes) + 1:
        return None
    for n in nodes:
        up = n.parent
        if n.type != "identifier" or up.type in ("qualified_identifier", "init_declarator", "lambda_capture_specifier") and \
                up.child_by_field_name("value") != n:
            return None
        if up.type.endswith("declarator") and up.type != "init_declarator" or not _runtime_use(n):
            return None
    return nodes or None


def _declared_name(declarator):
    """The identifier a constant's declarator names; None for a function, a reference or a member of a class."""
    while declarator is not None and declarator.type in ("pointer_declarator", "array_declarator"):
        declarator = declarator.child_by_field_name("declarator")
    return declarator if declarator is not None and declarator.type == "identifier" else None


def _is_const_object(decl, declarator):
    """Whether the declared object itself is const without `constexpr`: `const T k`, `const T k[]`, `T *const k`."""
    arrays = declarator
    while arrays.type == "array_declarator":
        arrays = arrays.child_by_field_name("declarator")
    if arrays.type == "pointer_declarator":
        return any(c.type == "type_qualifier" and c.text == b"const" for c in arrays.children)
    return "const" in _qualifiers(decl)


def _elements(value):
    """What an unsized array's length comes from, to compare: the number of elements, or a plain string's length."""
    if value.type == "initializer_list":
        return len([c for c in value.named_children if c.type != "comment"])
    return _literal_type(value.text.decode("utf-8")) if value.type == "string_literal" else None


def _try_constant(src, node, bs, be, new_bytes, k, shared):
    """Form `constant`: [plans], the second constant after the declaration and one choice per use; None when not eligible."""
    data, cur = src.data, node
    while cur is not None and cur.type not in ("init_declarator", "compound_statement", "function_definition"):
        cur = cur.parent
    if cur is None or cur.type != "init_declarator" or cur.parent.type != "declaration":
        return None
    decl, declarator, value = cur.parent, cur.child_by_field_name("declarator"), cur.child_by_field_name("value")
    name = _declared_name(declarator)
    words = _qualifiers(decl)
    local = _in_function(decl)
    kind = decl.child_by_field_name("type")
    if name is None or value is None or value.type == "argument_list" or kind is None or has_preproc_or_error(decl):
        return None
    if not (value.start_byte <= bs and be <= value.end_byte) or kind.text in (b"auto", b"decltype(auto)"):
        return None
    if words & {"extern", "thread_local", "volatile", "inline", "constinit", "mutable"}:
        return None
    if "constexpr" not in words and not (_is_const_object(decl, declarator) and ("static" in words or not local)):
        return None  # a variable, or a local that is filled each time (the initializer form is for that)
    if decl.parent.type not in ("translation_unit", "declaration_list", "compound_statement", "case_statement"):
        return None
    hidden = local or "static" in words or _in_unnamed_namespace(decl)
    text = name.text.decode("utf-8")
    if shared(text) if shared else not hidden:
        return None
    tail = (data[declarator.end_byte:bs] + new_bytes + data[be:cur.end_byte]).decode("utf-8")
    probe = parse_bytes(f"constexpr int ts2_chk[]{tail};\n".encode("utf-8")).root_node
    if probe.has_error or "#" in new_bytes.decode("utf-8") or _contains_comment(tail.splitlines()[-1]):
        return None
    if declarator.type == "array_declarator" and declarator.child_by_field_name("size") is None:
        first = next((n for n in walk(probe) if n.type == "init_declarator"), None)
        if first is None or _elements(value) is None or _elements(first.child_by_field_name("value")) != _elements(value):
            return None  # another length is another type
    uses = _uses(src, name)
    if uses is None:
        return None
    copy = f"ts2_m{k}_{text}"
    how = "constexpr" if "constexpr" in words else "constinit const"
    static = "static " if "static" in words else ""
    out = [(decl.end_byte, decl.end_byte, f" {static}{how} decltype({text}) {copy}{tail};")]
    return out + [(n.start_byte, n.end_byte, _select(k, copy, text)) for n in uses]


def _in_unnamed_namespace(node):
    cur = node.parent
    while cur is not None:
        if cur.type == "namespace_definition" and cur.child_by_field_name("name") is None:
            return True
        cur = cur.parent
    return False


def _signed_literal(text):
    """(minus?, _literal_type) of `5` or `-5`; None for anything else."""
    m = re.fullmatch(r"(-?)\s*(\S+)", text.strip())
    kind = _literal_type(m.group(2)) if m else None
    return (m.group(1), kind) if kind and kind[0] == "int" else None


def _try_enumerator(src, node, bs, be, new_bytes, k, shared):
    """Form `enumerator`: [plans], one choice per use, for the literal value of an unscoped enumerator."""
    cur = node
    while cur is not None and cur.type != "enumerator":
        cur = cur.parent
    if cur is None:
        return None
    name, value, listed = cur.child_by_field_name("name"), cur.child_by_field_name("value"), cur.parent
    owner = listed.parent
    if value is None or owner.type != "enum_specifier" or has_preproc_or_error(owner):
        return None
    if not (value.start_byte <= bs and be <= value.end_byte):
        return None
    after = [c for c in listed.named_children if c.type == "enumerator" and c.start_byte > cur.start_byte]
    if after and after[0].child_by_field_name("value") is None:
        return None  # the next one counts on from this one
    old = _signed_literal(value.text.decode("utf-8"))
    new = (src.data[value.start_byte:bs] + new_bytes + src.data[be:value.end_byte]).decode("utf-8").strip()
    if old is None or _signed_literal(new) != old:  # another size or sign could give the enumeration another type
        return None
    uses = _uses(src, name)
    if uses is None:
        return None
    text = name.text.decode("utf-8")
    if shared and shared(text):
        return None
    kind = f"decltype({text})"
    # With a named underlying type the braces refuse a value it can't hold, as the enumerator itself would.
    value = f"{kind}{{{new}}}" if owner.child_by_field_name("base") is not None else f"static_cast<{kind}>({new})"
    return [(n.start_byte, n.end_byte, _select(k, value, text)) for n in uses]


def _located(text, s, e, new):
    """(Source, node, first byte, last byte, new bytes) of an edit narrowed to what differs; None when nothing does."""
    if s < 0 or e < s or "#" in new:
        return None
    old_slice = text[s:e]
    if old_slice == new:
        return None
    lead, tail = _narrow_diff(old_slice, new)
    s = s + lead
    e = e - tail
    new = new[lead:len(new) - tail]
    src = parse_cpp(text)
    data = src.data
    bs, be = src.char_to_byte(s), src.char_to_byte(e)
    new_bytes = new.encode("utf-8")

    # Trim whitespace-only edges of the edit span when `old` and `new` share no inner tokens (e.g. deleted whole line).
    tbs, tbe = _trim_span_bytes(data, bs, be)
    if tbs != bs or tbe != be:
        # Preserve exact replacement relative to [tbs, tbe) only when leading/trailing bytes match empty or whitespace.
        if new_bytes.strip() == b"":
            bs, be, new_bytes = tbs, tbe, b""
        else:
            lead_w = tbs - bs
            trail_w = be - tbe
            if new_bytes[:lead_w] == data[bs:tbs] and (trail_w == 0 or new_bytes[len(new_bytes) - trail_w:] == data[tbe:be]):
                bs, be = tbs, tbe
                new_bytes = new_bytes[lead_w:len(new_bytes) - trail_w if trail_w else len(new_bytes)]

    node = enclosing_node(src.root, bs, be)
    return None if node is None else (src, node, bs, be, new_bytes)


def plan_edit_form(text, s, e, new, k, shared=None):
    """(form, [(start, end, replacement)]) rewriting text[s:e] -> `new` as a branch on mutant k, or None when not clearly
    eligible. A span may widen beyond [s, e) (the enclosing expression, statement, or statement slice); a constant's are
    elsewhere (its uses)."""
    found = _located(text, s, e, new)
    if found is None or _in_forbidden_ancestor(found[1]):
        return None
    src, node, *edit = found
    data = src.data
    for form, attempt in (
            ("condition", lambda: _try_condition(data, node, *edit, k)),
            ("initializer", lambda: _try_initializer(data, node, *edit, k)),
            ("statement", lambda: _try_statement(data, node, *edit, k)),
            ("stmt_slice", lambda: _try_stmt_slice(data, node, *edit, k)),
            ("cond_declaration", lambda: _try_cond_declaration(data, node, *edit, k)),
            ("cast_argument", lambda: _try_cast_argument(data, node, *edit, k)),
            ("literal", lambda: _try_literal(data, node, *edit, k)),
            ("case_slice", lambda: _try_stmt_slice(data, node, *edit, k, owner="case_statement")),
            ("constant", lambda: _try_constant(src, node, *edit, k, shared)),
            ("enumerator", lambda: _try_enumerator(src, node, *edit, k, shared))):
        plans = attempt()
        if plans:
            plans = plans if isinstance(plans, list) else [plans]
            return form, [(src.byte_to_char(a), src.byte_to_char(b), rep) for a, b, rep in plans]
    return None


def plan_edit(text, s, e, new, k, shared=None):
    """(start, end, replacement) of an edit one rewritten span covers, else None (plan_edit_form gives all spans)."""
    planned = plan_edit_form(text, s, e, new, k, shared)
    return planned[1][0] if planned and len(planned[1]) == 1 else None


def why_classic(text, edits, shared=None):
    """In a few words, why plan_mutant has no form for this mutant."""
    for old, new in edits:
        if not old or text.count(old) != 1 or old == new:
            return "an edit that doesn't match once"
        s = text.find(old)
        if plan_edit_form(text, s, s + len(old), new, 1, shared):
            continue
        found = _located(text, s, s + len(old), new)
        if found is None or _in_forbidden_ancestor(found[1]):
            return "preprocessor line, comment or text the parser can't read"
        cur, inside = found[1], _in_function(found[1])
        while cur is not None:
            if cur.type == "enumerator":
                return "enumerator used in a constant expression, or whose type could change"
            if cur.type in ("field_declaration", "class_specifier", "struct_specifier"):
                return "class member declaration"
            if cur.type in _NOT_RUNTIME or cur.type == "case_statement" and found[1].parent == cur:
                return "constant expression, type or signature"
            if cur.type == "declaration":
                words = _qualifiers(cur)
                if not inside or words & {"static", "constexpr"}:
                    return "static storage: a constant used in a constant expression, another constant or another file"
                return "declaration whose type the text doesn't give"
            if cur.type == "function_definition":
                break
            cur = cur.parent
        return "several statements, a block or a loop header" if inside else "namespace-scope code"
    return "two edits in one statement"


def _narrow_diff(old, new):
    """Trim unchanged prefix/suffix between `old` and `new`, preferring whole-line boundaries when multiline so deleting
    `mCriteria = 0;\\n` before `mSpecies = 0;` does not eat the shared leading `m` and span two statements."""
    if "\n" in old or "\n" in new:
        old_lines = old.splitlines(keepends=True)
        new_lines = new.splitlines(keepends=True)
        l0 = 0
        while l0 < min(len(old_lines), len(new_lines)) and old_lines[l0] == new_lines[l0]:
            l0 += 1
        l1 = 0
        while l1 < min(len(old_lines), len(new_lines)) - l0 and old_lines[-1 - l1] == new_lines[-1 - l1]:
            l1 += 1
        lead_bytes = sum(len(x) for x in old_lines[:l0])
        tail_bytes = sum(len(x) for x in old_lines[len(old_lines) - l1:]) if l1 else 0
        sub_old = old[lead_bytes:len(old) - tail_bytes]
        sub_new = new[lead_bytes:len(new) - tail_bytes]
        if "\n" not in sub_old.rstrip("\r\n") and "\n" not in sub_new.rstrip("\r\n"):
            # Remaining diff is within a single line (or deleting/inserting one whole line): refine within that line
            # only if both sides are non-empty (so deleting a whole line stays whole-line).
            if sub_old.strip() and sub_new.strip():
                a, b = _char_trim(sub_old, sub_new)
                return lead_bytes + a, tail_bytes + b
            return lead_bytes, tail_bytes
        return lead_bytes, tail_bytes
    return _char_trim(old, new)


def _char_trim(old, new):
    lead = 0
    while lead < min(len(old), len(new)) and old[lead] == new[lead]:
        lead += 1
    tail = 0
    while tail < min(len(old), len(new)) - lead and old[len(old) - 1 - tail] == new[len(new) - 1 - tail]:
        tail += 1
    return lead, tail


def plan_mutant_form(text, edits, k, shared=None):
    """(form, [(start, end, replacement)]) for one mutant's edits (each `old` exactly once in text, no two widening to
    overlapping spans), or None when any edit isn't eligible. form: of the edits' the one that came last to this tool
    (NEW_FORMS), so that a mutant is cross-checked when any part of it is new. shared(name): whether a header names this
    constant (it could be declared `extern` there, used by a macro, or hidden by a class member); without it only constants
    with internal linkage by their own words are taken."""
    out, forms = [], []
    for old, new in edits:
        if not old or text.count(old) != 1 or old == new:
            return None
        s = text.find(old)
        lead, tail = _narrow_diff(old, new)
        if lead + tail >= len(old) and len(old) == len(new):
            return None
        planned = plan_edit_form(text, s + lead, s + len(old) - tail, new[lead:len(new) - tail], k, shared)
        if planned is None:
            return None
        forms.append(planned[0])
        out += planned[1]
    if not out or overlaps(out):
        return None
    return next((f for f in forms if f in NEW_FORMS), forms[0]), out


def plan_mutant(text, edits, k, shared=None):
    """The spans of plan_mutant_form, or None."""
    planned = plan_mutant_form(text, edits, k, shared)
    return planned and planned[1]


def overlaps(spans):
    spans = sorted((a, b) for a, b, _ in spans)
    return any(spans[i][1] > spans[i + 1][0] for i in range(len(spans) - 1))


def decl_offset(text, first_plan_start):
    """Where the id's extern declaration goes: after the last `#include` line before the first rewritten span (so a
    precompiled header include stays first), else the top of the file. Always at namespace scope."""
    at = 0
    for m in re.finditer(r"^[ \t]*#[ \t]*include[^\n]*\n", text, re.M):
        if m.end() <= first_plan_start:
            at = m.end()
    return at


def render(text, plans):
    """The text with every plan [(start, end, replacement)] applied (non-overlapping) and the id's declaration added:
    ([(first line, last line) of each plan's replacement, in the plans' start order], new text)."""
    ordered = sorted(plans, key=lambda p: p[0])
    decl_at = decl_offset(text, ordered[0][0]) if ordered else 0
    out, size, at, spans = [], 0, 0, []

    def put(piece):
        nonlocal size
        out.append(piece)
        size += len(piece)

    for a, b, rep in ordered:
        if at <= decl_at <= a:
            put(text[at:decl_at])
            put(DECL)
            at = decl_at
        put(text[at:a])
        spans.append((size, rep))
        put(rep)
        at = b
    put(text[at:])
    result = "".join(out)
    return [(result.count("\n", 0, pos) + 1, result.count("\n", 0, pos) + 1 + rep.count("\n")) for pos, rep in spans], result


def group_rounds(candidates):
    """Split candidates [(index, plans)] into rounds whose plans never overlap within one round: [[(index, plans)]]."""
    rounds = []
    for cand in candidates:
        for rnd in rounds:
            if not overlaps([p for _, plans in rnd for p in plans] + list(cand[1])):
                rnd.append(cand)
                break
        else:
            rounds.append([cand])
    return rounds


_PLACE = r"^\s*(?:\d+>)?\s*(.+?)\((\d+)(?:,\d+)?\)\s*:\s*"
ERROR_LINE = re.compile(_PLACE + r"(?:fatal )?error\b")
NOTE_LINE = re.compile(_PLACE + r"note\b")


def _source_of(name, paths, root):
    """The one of `paths` (absolute) that a compiler diagnostic's path names: absolute, or relative to the checkout or its
    build folder. None for any other file, one with the same base name included."""
    name = name.strip().strip('"').replace("\\", "/")
    tried = [name] if os.path.isabs(name) else [os.path.join(root, name), os.path.join(root, "build", name)]
    tried = {os.path.normcase(os.path.normpath(t)) for t in tried}
    return next((p for p in paths if os.path.normcase(os.path.normpath(p)) in tried), None)


def blame(errors, mapped, root):
    """(blamed, suspects) of a schemata build's compiler errors, each followed by its notes (NOTE_LINE). mapped: {source
    path: [((first, last), mutant)]}, the line ranges each mutant's branches have in the file as built. blamed: the
    mutants whose own range in that very file holds an error, or a note of an error that is in no mutant's range (a
    template in a header instantiated by the mutant; a later use of its local). suspects: the mutants among which the
    cause of the other errors is: a mutated file's own for an error elsewhere in it, else every one (a header, the
    linker)."""

    def place(line, pattern):
        """(path, the mutants whose lines hold the place) of a diagnostic; path None for a file no mutant is in."""
        m = pattern.match(line)
        path = _source_of(m.group(1), mapped, root) if m else None
        if path is None:
            return None, set()
        n = int(m.group(2))
        return path, {mutant for (a, b), mutant in mapped[path] if a <= n <= b}

    everyone = {m for items in mapped.values() for _, m in items}
    blamed, suspects = set(), set()
    at = 0
    while at < len(errors):
        path, hit = place(errors[at], ERROR_LINE)
        at += 1
        noted = set()
        while at < len(errors) and NOTE_LINE.match(errors[at]):
            noted |= place(errors[at], NOTE_LINE)[1]
            at += 1
        blamed |= hit or noted
        if not hit and not noted:
            suspects |= everyone if path is None else {mutant for _, mutant in mapped[path]}
    return blamed, suspects - blamed


def bisect(members, suspects):
    """Two groups of `members` with half of the suspects in each (the others stay with the first)."""
    tried = sorted(set(members) & set(suspects))
    second = set(tried[(len(tried) + 1) // 2:])
    return [m for m in members if m not in second], [m for m in members if m in second]
