"""Unit tests for tools/sweep_holders.py: the safe rewrites and the cases it must leave alone.

  tools/py -I -m unittest discover -s tools/tests -p test_sweep_holders.py
"""
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import sweep_holders as S  # noqa: E402


def run(text, kinds=("msg2std", "rzstring", "rzfilename", "autoref"), matched=None, path="src/x.cpp"):
    """(sites, text after applying every rewrite, repeated until none is left, as --apply does)."""
    sites = S.scan_file(path, text, set(kinds), matched or {})
    new = text
    for _ in range(8):
        chosen = S.disjoint([s for s in S.scan_file(path, new, set(kinds), matched or {}) if s.action == "rewrite"])
        if not chosen:
            break
        new = S.apply_edits(new, [e for s in chosen for e in s.edits])
    return sites, new


def actions(sites):
    return [(s.kind, s.action) for s in sites]


class Msg2Std(unittest.TestCase):
    def test_ternary_block(self):
        src = ("cIGZMessage2Standard *NewMessage()\n{\n"
               "    void *const memory = RZMemory::Malloc(cRZMessage2Standard::kSize);\n"
               "    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(\n"
               "        memory ? static_cast<cRZMessage2Standard *>(memory)->Construct() : nullptr);\n"
               "    if (message) message->AddRef();\n    return message;\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("msg2std", "rewrite")])
        self.assertIn("    auto *const message = reinterpret_cast<cIGZMessage2Standard *>(new cRZMessage2Standard);\n", new)
        self.assertNotIn("Malloc", new)
        self.assertNotIn("memory", new)

    def test_typed_block_and_cast_inside_ternary(self):
        src = ("void F()\n{\n"
               "    auto *const block = static_cast<cRZMessage2Standard *>(RZMemory::Malloc(0x2c));\n"
               "    cRZMessage2Standard *const message = block ? block->Construct() : nullptr;\n"
               "    Use(message);\n}\n"
               "bool G()\n{\n"
               "    void *const memory = RZMemory::Malloc(0x2c);\n"
               "    cIGZUnknown *const message =\n"
               "        memory ? reinterpret_cast<cIGZUnknown *>(static_cast<cRZMessage2Standard *>(memory)->Construct()) : nullptr;\n"
               "    return message != nullptr;\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("msg2std", "rewrite")] * 2)
        self.assertIn("    cRZMessage2Standard *const message = new cRZMessage2Standard;\n", new)
        self.assertIn("    cIGZUnknown *const message = reinterpret_cast<cIGZUnknown *>(new cRZMessage2Standard);\n", new)

    def test_block_used_again_is_skipped(self):
        src = ("void F()\n{\n"
               "    void *const memory = RZMemory::Malloc(0x2c);\n"
               "    void *message = memory ? static_cast<cRZMessage2Standard *>(memory)->Construct() : nullptr;\n"
               "    Log(memory);\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("msg2std", "skip")])
        self.assertIn("used after", sites[0].reason)
        self.assertEqual(new, src)

    def test_null_check_kept_by_new(self):
        # The if-init form: the target must be known null first; it then reads as one declaration.
        src = ("void F()\n{\n"
               "    cIGZUnknown *message = nullptr; // a message\n"
               "    if (void *const memory = RZMemory::Malloc(0x2c))\n"
               "        message = reinterpret_cast<cIGZUnknown *>(static_cast<cRZMessage2Standard *>(memory)->Construct());\n"
               "    if (message) message->AddRef();\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("msg2std", "rewrite")])
        self.assertIn("    cIGZUnknown *message = reinterpret_cast<cIGZUnknown *>(new cRZMessage2Standard); // a message\n",
                      new)
        self.assertIn("if (message) message->AddRef();", new)  # the original's null test stays

    def test_conditional_construct_into_unknown_target_is_skipped(self):
        # Not known null: the original leaves the old value when Malloc fails, `x = new` would store null.
        src = ("void cFoo::Bar()\n{\n"
               "    if (void *memory = RZMemory::Malloc(0x2c)) mMessage = static_cast<cRZMessage2Standard *>(memory)->Construct();\n"
               "}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("msg2std", "skip")])
        self.assertIn("not known to be null", sites[0].reason)
        self.assertEqual(new, src)

    def test_conditional_construct_assigned_between_is_skipped(self):
        src = ("void F()\n{\n    void *message = nullptr;\n    message = Other();\n"
               "    if (void *memory = RZMemory::Malloc(0x2c)) message = static_cast<cRZMessage2Standard *>(memory)->Construct();\n"
               "}\n")
        sites, _ = run(src)
        self.assertEqual(actions(sites), [("msg2std", "skip")])

    def test_member_in_constructor_with_null_default(self):
        src = ("struct Holder {\n    void *mMessage = nullptr;\n\n    Holder() : mServer(Get())\n    {\n"
               "        if (void *memory = RZMemory::Malloc(0x2c)) mMessage = static_cast<cRZMessage2Standard *>(memory)->Construct();\n"
               "    }\n};\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("msg2std", "rewrite")])
        self.assertIn("        mMessage = new cRZMessage2Standard;\n", new)

    def test_helper_on_raw_memory_is_skipped(self):
        src = ("void *ConstructMessage(void *memory) { return static_cast<cRZMessage2Standard *>(memory)->Construct(); }\n")
        sites, _ = run(src)
        self.assertEqual(actions(sites), [("msg2std", "skip")])

    def test_matched_function_is_skipped(self):
        src = ("void *cFoo::Make()\n{\n    void *const memory = RZMemory::Malloc(0x2c);\n"
               "    return memory ? static_cast<cRZMessage2Standard *>(memory)->Construct() : nullptr;\n}\n")
        sites, new = run(src, matched={"src/x.cpp": ["cFoo::Make"]})
        self.assertEqual(actions(sites), [("msg2std", "skip")])
        self.assertIn("verify: match", sites[0].reason)
        self.assertEqual(new, src)
        sites, new = run(src, matched={"src/x.cpp": ["cFoo::Other"]})
        self.assertEqual(actions(sites), [("msg2std", "rewrite")])
        self.assertIn("return new cRZMessage2Standard;", new)


RAW = ("uint32_t Copy(char *buffer)\n{\n"
       "    alignas(cRZString) char storage[sizeof(cRZString)];\n"
       "    auto *path = reinterpret_cast<cRZString *>(storage);\n"
       "    path->Construct();\n"
       "    GetModulePath(path->AsInterface());\n"
       "    Fill(path, *path);\n"
       "    uint32_t size = static_cast<uint32_t>(path->mString.size()); // the length\n"
       "    path->Destruct();\n"
       "    return size;\n}\n")


class RawString(unittest.TestCase):
    def test_safe_rewrite(self):
        sites, new = run(RAW)
        self.assertEqual(actions(sites), [("rzstring", "rewrite")])
        self.assertEqual(new, "uint32_t Copy(char *buffer)\n{\n"
                              "    cRZString path;\n"
                              "    GetModulePath(path.AsInterface());\n"
                              "    Fill(&path, path);\n"
                              "    uint32_t size = static_cast<uint32_t>(path.mString.size()); // the length\n"
                              "    return size;\n}\n")

    def test_copy_construct_defaults_dropped(self):
        src = RAW.replace("path->Construct();", "path->Construct(*other, 0, std::string::npos);")
        _, new = run(src)
        self.assertIn("    cRZString path(*other);\n", new)
        src = RAW.replace("path->Construct();", "path->Construct(*other, 2, 5);")
        _, new = run(src)
        self.assertIn("    cRZString path(*other, 2, 5);\n", new)

    def test_one_argument_overload_is_skipped_unless_text(self):
        sites, _ = run(RAW.replace("path->Construct();", "path->Construct(*other);"))
        self.assertEqual(actions(sites), [("rzstring", "skip")])
        self.assertIn("one-argument", sites[0].reason)
        _, new = run(RAW.replace("path->Construct();", 'path->Construct("abc");'))
        self.assertIn('    cRZString path("abc");\n', new)

    def test_early_return_with_destruct(self):
        src = ("bool F()\n{\n    alignas(cRZString) char s[sizeof(cRZString)];\n"
               "    auto *t = reinterpret_cast<cRZString *>(s);\n    t->Construct();\n"
               "    if (!Read(t)) {\n        t->Destruct();\n        return false;\n    }\n"
               "    Use(t);\n    t->Destruct();\n    return true;\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("rzstring", "rewrite")])
        self.assertIn("    if (!Read(&t)) {\n        return false;\n    }\n    Use(&t);\n    return true;\n", new)

    def test_return_without_destruct_is_skipped(self):
        src = ("bool F()\n{\n    alignas(cRZString) char s[sizeof(cRZString)];\n"
               "    auto *t = reinterpret_cast<cRZString *>(s);\n    t->Construct();\n"
               "    if (!Read(t)) return false;\n    t->Destruct();\n    return true;\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("rzstring", "skip")])
        self.assertIn("leaks", sites[0].reason)
        self.assertEqual(new, src)

    def test_null_check_on_pointer_is_skipped(self):
        sites, _ = run(RAW.replace("    Fill(path, *path);\n", "    if (path) Fill(path, *path);\n"))
        self.assertEqual(actions(sites), [("rzstring", "skip")])

    def test_conditional_construct_is_skipped(self):
        src = RAW.replace("    path->Construct();\n", "    if (want)\n        path->Construct();\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("rzstring", "skip")])
        self.assertEqual(new, src)

    def test_union_and_member_storage_are_skipped(self):
        for opener in ("union Raw {", "struct Holder {"):
            src = (f"{opener}\n    alignas(cRZString) char mName[sizeof(cRZString)];\n    int x;\n}};\n")
            sites, new = run(src)
            self.assertEqual(actions(sites), [("rzstring", "skip")], opener)
            self.assertIn("member storage", sites[0].reason)
            self.assertEqual(new, src)

    def test_order_sensitive_destructors_are_skipped(self):
        # Two raw objects in one scope destroyed first-built-first: as locals they would die in reverse order.
        src = ("void F()\n{\n"
               "    alignas(cRZString) char a[sizeof(cRZString)];\n    auto *x = reinterpret_cast<cRZString *>(a);\n"
               "    alignas(cRZString) char b[sizeof(cRZString)];\n    auto *y = reinterpret_cast<cRZString *>(b);\n"
               "    x->Construct();\n    y->Construct();\n    Use(x, y);\n    x->Destruct();\n    y->Destruct();\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("rzstring", "skip")] * 2)
        self.assertIn("destruction order", sites[0].reason)
        self.assertEqual(new, src)

    def test_code_after_destruct_is_skipped(self):
        src = RAW.replace("    path->Destruct();\n    return size;\n", "    path->Destruct();\n    Log(size);\n    return size;\n")
        sites, _ = run(src)
        self.assertEqual(actions(sites), [("rzstring", "skip")])
        self.assertIn("after the last Destruct", sites[0].reason)

    def test_never_destroyed_and_member_destructor_are_skipped(self):
        sites, _ = run(RAW.replace("    path->Destruct();\n", ""))
        self.assertIn("never destroyed", sites[0].reason)
        sites, _ = run(RAW.replace("path->Destruct();", "path->mString.~basic_string();"))
        self.assertEqual(actions(sites), [("rzstring", "skip")])

    def test_loop_control_and_switch_are_skipped(self):
        sites, _ = run(RAW.replace("    Fill(path, *path);\n", "    for (;;) { if (Fill(path)) break; }\n"))
        self.assertIn("break", sites[0].reason)
        src = ("void F(int k)\n{\n    switch (k) {\n    case 1:\n"
               "    alignas(cRZString) char s[sizeof(cRZString)];\n    auto *t = reinterpret_cast<cRZString *>(s);\n"
               "    t->Construct();\n    Use(t);\n    t->Destruct();\n    }\n}\n")
        sites, _ = run(src)
        self.assertEqual(actions(sites), [("rzstring", "skip")])

    def test_storage_passed_to_callee_is_skipped(self):
        src = ("void F()\n{\n    alignas(cRZString) char s[sizeof(cRZString)];\n    BuildName(s);\n"
               "    reinterpret_cast<cRZString *>(s)->Destruct();\n}\n")
        sites, _ = run(src)
        self.assertEqual(actions(sites), [("rzstring", "skip")])

    def test_nested_objects_rewrite_in_passes(self):
        src = ("void F()\n{\n    alignas(cRZString) char a[sizeof(cRZString)];\n    auto *d = reinterpret_cast<cRZString *>(a);\n"
               "    d->Construct();\n    if (Bad(d)) {\n"
               "        alignas(cRZString) char b[sizeof(cRZString)];\n        auto *m = reinterpret_cast<cRZString *>(b);\n"
               "        m->Construct();\n        Join(m->AsInterface(), d->AsInterface());\n        m->Destruct();\n    }\n"
               "    Use(d->mString.c_str());\n    d->Destruct();\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("rzstring", "rewrite")] * 2)
        self.assertEqual(new, "void F()\n{\n    cRZString d;\n    if (Bad(&d)) {\n        cRZString m;\n"
                              "        Join(m.AsInterface(), d.AsInterface());\n    }\n    Use(d.mString.c_str());\n}\n")

    def test_comments_and_strings_untouched(self):
        src = RAW.replace("    Fill(path, *path);\n", '    Log("path->x"); // path->Destruct() later\n')
        _, new = run(src)
        self.assertIn('    Log("path->x"); // path->Destruct() later\n', new)


class RawFileName(unittest.TestCase):
    def test_pointer_and_address_arguments(self):
        src = ("void F(const cRZString *path, Lib &lib)\n{\n"
               "    alignas(cRZFileName) unsigned char bytes[sizeof(cRZFileName)];\n"
               "    cRZFileName *const name = reinterpret_cast<cRZFileName *>(bytes);\n"
               "    name->Construct(path);\n    Use(*name->GetName());\n    name->Destruct();\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("rzfilename", "rewrite")])
        self.assertIn("    cRZFileName name(*path);\n    Use(*name.GetName());\n}\n", new)
        _, new = run(src.replace("name->Construct(path);", "name->Construct(&lib.mPath);"))
        self.assertIn("    cRZFileName name(lib.mPath);\n", new)
        _, new = run(src.replace("name->Construct(path);", "name->ConstructEmpty();"))
        self.assertIn("    cRZFileName name;\n", new)


class AutoRef(unittest.TestCase):
    def test_inventory_only(self):
        src = ("void F(void *self)\n{\n    RZAutoRef held{Get()};\n"
               "    reinterpret_cast<RZAutoRef *>(Field(self))->Reset();\n    RZRefField<0x10>::ReleaseRef(self);\n}\n")
        sites, new = run(src)
        self.assertEqual(actions(sites), [("autoref", "inventory")] * 3)
        self.assertEqual(new, src)


class Driver(unittest.TestCase):
    def test_dry_run_leaves_files_and_apply_keeps_crlf(self):
        with tempfile.TemporaryDirectory() as d:
            root = Path(d)
            (root / "src").mkdir()
            (root / "db/status").mkdir(parents=True)
            f = root / "src/a.cpp"
            f.write_bytes(RAW.replace("\n", "\r\n").encode())
            before = f.read_bytes()
            self.assertEqual(S.main(["--root", d, "--kind", "rzstring"]), 0)
            self.assertEqual(f.read_bytes(), before)
            self.assertEqual(S.main(["--root", d, "--apply", "--kind", "rzstring"]), 0)
            after = f.read_bytes().decode()
            self.assertIn("    cRZString path;\r\n", after)
            self.assertNotIn("\n", after.replace("\r\n", ""))

    def test_unknown_kind(self):
        self.assertEqual(S.main(["--kind", "nope"]), 2)

    def test_matched_rows_read_from_status(self):
        with tempfile.TemporaryDirectory() as d:
            (Path(d) / "db/status").mkdir(parents=True)
            (Path(d) / "db/status/g.jsonl").write_text(
                '{"rva": "0x1", "name": "cFoo::Make (inline)", "src": "src/x.cpp", "verify":"match"}\n'
                '{"rva": "0x2", "name": "cFoo::Other", "src": "src/x.cpp", "verify": "difftest"}\n', encoding="utf-8")
            self.assertEqual(dict(S.matched_rows(d)), {"src/x.cpp": ["cFoo::Make"]})


if __name__ == "__main__":
    unittest.main()
