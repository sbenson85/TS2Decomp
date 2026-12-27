"""The pointer / 32-bit word conversions of shape.py's `ptrword` column that its pattern can't tell by their spelling
(lanes 261222zl and 261222zm: a conversion respelled until the count was 0):

  std::bit_cast<uint32_t>(p), <int32_t>        when p is a pointer; the bits of a float are no finding
  reinterpret_cast<uintptr_t>(p), and the same as std::bit_cast<uintptr_t>(p)
                                               when the whole value ends in a 32-bit word: a uint32_t / int32_t that is
                                               initialised, assigned or returned, a parameter declared so, or a cast, also
                                               by way of a uintptr_t local

Address arithmetic, comparisons, hashes and values that stay uintptr_t are no findings. Every finding needs evidence: the
operand's type from the parse tree (locals, parameters), from a declaration in the file or in a header it includes
(members, return types), or from its form (`this`, `&x`, a cast to a pointer, `ref.Get()`). What shows none is left out."""
import re

import cpp_ast

CANDIDATE = re.compile(r"\b(?:(?:std::)?bit_cast<\s*(?:std::)?u?int(?:32|ptr)_t\s*>|"
                       r"reinterpret_cast<\s*(?:std::)?u?intptr_t\s*>)\s*\(")
WORD = re.compile(r"(?:std::)?u?int32_t$")
ADDRESS = re.compile(r"(?:(?:std::)?u?intptr_t|(?:std::)?size_t|auto)$")
HANDLES = re.compile(r"(?:const\s+)?(?:H(?:WND|MODULE|INSTANCE|ANDLE|DC|ICON|CURSOR|MENU|RGN|FONT)|LP\w+|PV\w+)$")
POINTER_GETTERS = {"Get", "get", "data", "Data", "c_str", "ToChar", "to_address", "addressof"}


def _plain(words):
    """A declared type without its qualifiers: `const uint32_t` -> `uint32_t`."""
    return re.sub(r"\b(?:const|constexpr|static|volatile|mutable|inline)\b", " ", words).strip()


class File:
    """One file's text, parsed, and the headers it includes, read only when a name isn't declared in the file."""

    def __init__(self, text, included):
        self.src, self._included, self._texts = cpp_ast.parse_cpp(text), included, None

    def texts(self):
        if self._texts is None:
            self._texts = [self.src.text, *self._included()]
        return self._texts

    def declared_pointer(self, name, call=False):
        """Whether a declaration line makes `name` a pointer: `cFoo *mName;`, or with `call` `cFoo *Name(...)`."""
        after = r"\s*\(" if call else r"\s*(?:[;={\[,]|$)"
        pat = re.compile(r"^[ \t]*(?:(?:const|mutable|static|virtual|inline|extern)\s+)*[\w:]+(?:<[^;(){}]*>)?\s*(?:const\s*)?"
                         rf"\*+\s*(?:const\s+)?(?:\w+::)*{re.escape(name)}\b{after}", re.M)
        return any(name in t and pat.search(t) for t in self.texts())

    def declared_word(self, name):
        pat = re.compile(rf"\b(?:std::)?u?int32_t\s+{re.escape(name)}\s*(?:[;={{,]|$)", re.M)
        return any(name in t and pat.search(t) for t in self.texts())

    def word_parameter(self, function, index):
        """Whether a declaration of `function` has a 32-bit word as its parameter `index`."""
        pat = re.compile(rf"\b{re.escape(function)}\s*\(((?:[^;{{}}()]|\([^()]*\))*)\)")
        for text in self.texts():
            for m in pat.finditer(text) if function in text else ():
                params = re.split(r",(?![^<(]*[>)])", cpp_ast.blank_literals(m.group(1)))
                if index < len(params) and re.match(r"\s*(?:const\s+)?(?:std::)?u?int32_t\b[^*&]*$", params[index]):
                    return True
        return False

    def is_pointer(self, node):
        node = cpp_ast.unwrap(node)
        if node is None:
            return False
        kind = node.type
        if kind in ("this", "null", "nullptr"):
            return True
        if kind == "pointer_expression":
            inner = cpp_ast.unwrap(node.child_by_field_name("argument"))
            if cpp_ast.text_of(node).startswith("&"):
                return True
            seen = cpp_ast.local_type(node, cpp_ast.base_name(inner)) if inner is not None else None
            return seen is not None and seen[1].count("*") > 1
        cast = cpp_ast.cast_type(node)
        if cast is not None:
            return cast.rstrip().endswith("*") or bool(HANDLES.match(cast.strip()))
        if kind == "conditional_expression":
            return any(self.is_pointer(node.child_by_field_name(f)) for f in ("consequence", "alternative"))
        if kind == "call_expression":
            name = cpp_ast.call_name(node)
            return bool(name) and (name in POINTER_GETTERS or self.declared_pointer(name, call=True))
        if kind == "identifier":
            seen = cpp_ast.local_type(node, cpp_ast.text_of(node))
            if seen is not None:
                return "*" in seen[1] or "[]" in seen[1] or bool(HANDLES.match(seen[0]))
        if kind in ("identifier", "field_expression", "qualified_identifier"):
            return self.declared_pointer(cpp_ast.base_name(node))
        return False

    def ends_in_word(self, node, unsure, followed=False):
        """Whether the whole value of `node` becomes a 32-bit word. `unsure`: the answer where nothing says what it
        becomes; `followed`: it is a local's use already."""
        up = node.parent
        while up is not None and (up.type in ("parenthesized_expression", "init_statement", "condition_clause")
                                  or up.type == "conditional_expression" and up.child_by_field_name("condition") != node):
            node, up = up, up.parent
        if up is None or up.type == "binary_expression":
            return False
        if up.type == "init_declarator":
            name, around = cpp_ast.declared_name(up)
            kind = up.parent.child_by_field_name("type") if up.parent is not None else None
            return self._becomes(up, name, _plain(cpp_ast.text_of(kind)) if kind is not None and not around else "",
                                 followed)
        if up.type == "assignment_expression":
            left = up.child_by_field_name("left")
            if left == node or cpp_ast.text_of(up.child_by_field_name("operator")) != "=":
                return False
            name = cpp_ast.base_name(left)
            seen = cpp_ast.local_type(up, name) if left.type == "identifier" else None
            if seen is not None:
                return bool(WORD.match(_plain(seen[0]))) and not seen[1]
            return bool(name) and self.declared_word(name)
        if up.type == "return_statement":
            fn = next((a for a in cpp_ast.ancestors(up) if a.type in ("function_definition", "lambda_expression")), None)
            kind = fn.child_by_field_name("type") if fn is not None else None
            declarator = fn.child_by_field_name("declarator") if fn is not None else None
            return (kind is not None and bool(WORD.match(cpp_ast.text_of(kind)))
                    and (declarator is None or declarator.type == "function_declarator"))
        if up.type in ("argument_list", "initializer_list"):
            call = up.parent
            if call is None:
                return False
            if call.type == "init_declarator" and len(cpp_ast.named(up)) == 1:  # uint32_t word{...}, word(...)
                name, around = cpp_ast.declared_name(call)
                kind = call.parent.child_by_field_name("type")
                words = _plain(cpp_ast.text_of(kind)) if kind is not None and not around else ""
                if WORD.match(words) or ADDRESS.match(words):
                    return self._becomes(call, name, words, followed)
            cast = cpp_ast.cast_type(call)
            if cast is not None:  # `static_cast<uint32_t>(last) - static_cast<uint32_t>(first)` of two locals is a distance
                return bool(WORD.match(cast.strip())) and not (
                    followed and call.parent is not None and call.parent.type == "binary_expression")
            to = call.child_by_field_name("function") or call.child_by_field_name("type")
            if to is not None and WORD.match(cpp_ast.text_of(to)):  # uint32_t(...), uint32_t{...}
                return True
            if call.type == "call_expression" and up.type == "argument_list":
                index = next((i for i, a in enumerate(cpp_ast.named(up)) if a == node), None)
                name = cpp_ast.call_name(call)
                if index is not None and name and self.word_parameter(name, index):
                    return True
            return unsure
        if up.type == "cast_expression":
            to = up.child_by_field_name("type")
            if to is not None and WORD.match(_plain(cpp_ast.text_of(to))):
                return True
        return unsure and up.type != "update_expression"

    def _becomes(self, declarator, name, words, followed):
        """A variable of type `words` that takes the value: a word, or an address that a later use makes one."""
        if WORD.match(words):
            return True
        if followed or not name or not ADDRESS.match(words):
            return False
        block = next((a for a in cpp_ast.ancestors(declarator)
                      if a.type in ("compound_statement", "for_statement", "if_statement")), None)
        if block is None:
            return False
        return any(n.start_byte > declarator.end_byte and cpp_ast.text_of(n) == name and self.ends_in_word(n, False, True)
                   for n in cpp_ast.nodes(block, "identifier"))


def hidden(code, text, included=lambda: ()):
    """[position] of the conversions in `text` that only their operands or uses show. `code` is `text` with comments and
    literals blanked; `included` gives the texts of its headers when they are needed."""
    found = [m for m in CANDIDATE.finditer(code)]
    if not found:
        return []
    file, out = File(text, included), []
    for m in found:
        node = file.src.node_at(m.start(), m.end())
        while node is not None and not (node.type == "call_expression" and cpp_ast.cast_type(node) is not None):
            node = node.parent
        args = cpp_ast.call_args(node) if node is not None else []
        if len(args) != 1 or file.src.span(node)[0] != m.start():
            continue  # in a macro or a part the parser couldn't read
        bits = "bit_cast" in m.group()
        if WORD.match(cpp_ast.cast_type(node).strip()):
            if file.is_pointer(args[0]):
                out.append(m.start())
        elif file.ends_in_word(node, unsure=bits and file.is_pointer(args[0])):
            out.append(m.start())
    return out
