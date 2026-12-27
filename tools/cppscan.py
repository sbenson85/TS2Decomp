#!/usr/bin/env python3
"""Small C++ source scanning helpers shared by the source gates. These work on text, but not with the standard library
alone: strip_comments() uses the lexer in tools/cpp_ast.py, which imports tree-sitter, so run them with tools/py. The old
COMMENT_OR_STRING and COMMENT_OR_LITERAL patterns are gone (nothing used them outside this file): call strip_comments()."""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import cpp_ast  # noqa: E402


def strip_comments(text, keep_strings=False, char_literals=False):
    """`text` with comments and string literals blanked (newlines kept, so offsets and line numbers hold).
    keep_strings blanks only the comments; char_literals blanks character literals too."""
    return cpp_ast.blank_literals(text, strings=not keep_strings, chars=char_literals and not keep_strings)


def balanced(code, open_pos):
    """The index just past the parenthesis matching code[open_pos] == '(' (or len(code)). `code` has its comments and
    literals blanked."""
    depth = 0
    for i in range(open_pos, len(code)):
        if code[i] == "(":
            depth += 1
        elif code[i] == ")":
            depth -= 1
            if depth == 0:
                return i + 1
    return len(code)


def split_args(text, opens="([{", closes=")]}"):
    """The comma-separated parts of an argument list (the text between its brackets), stripped; commas inside `opens`
    brackets don't split. Pass opens="(<", closes=")>" for template arguments."""
    out, depth, start = [], 0, 0
    for i, c in enumerate(text):
        if c in opens:
            depth += 1
        elif c in closes:
            depth -= 1
        elif c == "," and depth == 0:
            out.append(text[start:i].strip())
            start = i + 1
    out.append(text[start:].strip())
    return out
