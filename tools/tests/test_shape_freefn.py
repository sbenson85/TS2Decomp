"""shape.py's freefn counter: methods written as free functions taking the object first."""
import re
import sys
import unittest
from pathlib import Path
from unittest import mock

sys.path.insert(0, str(Path(__file__).resolve().parents[1]))
import shape  # noqa: E402


def count(code):
    return shape.free_fns(shape.strip(code))


class FreeFn(unittest.TestCase):
    def test_counts_definitions_with_an_object_parameter(self):
        assert count("uint32_t GetCount(void *self) {\n    return 1;\n}\n") == 1
        assert count("static void Reset(cFoo *object, int a)\n{\n}\n") == 1
        assert count("void __fastcall SetA(Thing *thing, void *, void *service) {\n}\n") == 1
        assert count("int Sum(const Members *self,\n        int a,\n        int b) {\n}\n") == 1

    def test_leaves_members_declarations_and_calls(self):
        assert count("uint32_t cFoo::GetCount(void *object) {\n    return 1;\n}\n") == 0
        assert count("uint32_t GetCount(void *self);\n") == 0
        assert count("void F(int a) {\n    if (Check(self)) {\n    }\n    return G(object);\n}\n") == 0
        assert count("void Copy(const char *text, void *out) {\n}\n") == 0
        assert count("void __cdecl Free(void *block, void *) {\n}\n") == 0
        assert count("// void Old(void *self) {\n") == 0

    def test_methods_inside_class_bodies_are_not_free_functions(self):
        # CountedRef<T>::Assign(T *object) and friends: an ordinary member with a parameter named `object`.
        assert count("template <class T> struct CountedRef {\n    void Assign(T *object) {\n        p = object;\n    }\n"
                     "    T *p;\n};\n") == 0
        assert count("class cList {\n  public:\n    void Adopt(cFoo *object)\n    {\n    }\n};\n") == 0
        assert count("struct __declspec(align(4)) S {\n    int Get(S *self) { return 1; }\n};\n") == 0
        # Static and friend functions of a class are free functions in all but spelling; a function after the class,
        # or inside a member's own body, is judged on its own.
        assert count("struct S {\n    static void Reset(S *self) {\n    }\n};\n") == 1
        assert count("struct S {\n    friend void Reset(S *self) {\n    }\n};\n") == 1
        assert count("struct S {\n    int x;\n};\nvoid Reset(S *self) {\n}\n") == 1
        assert count("struct S Make(int a) {\n}\nvoid Reset(S *self) {\n}\n") == 1

    def test_stdcall_c_table_callbacks_are_exempt(self):
        table = "Row rows[] = {&Open, &gimex::FreeInstance};\n"
        assert count("int32_t __stdcall FreeInstance(Instance *instance) {\n}\n" + table) == 0
        # Cross-file qualified C table callback (e.g. Gimex.size.cpp storing &bmp::GetInfo for GimexBmp.size.cpp).
        assert shape.free_fns(shape.strip("int32_t __stdcall GetInfo(Instance *instance) {\n}\n"),
                              frozenset({"GetInfo"})) == 0
        assert shape.free_fns(shape.strip("int32_t GetInfo(Instance *instance) {\n}\n"),
                              frozenset({"GetInfo"})) == 1
        # Without its address taken, or not __stdcall, or only called, it still counts.
        assert count("int32_t __stdcall FreeInstance(Instance *instance) {\n}\n") == 1
        assert count("int32_t FreeInstance(Instance *instance) {\n}\n" + table) == 1
        assert count("int32_t __stdcall FreeInstance(Instance *instance) {\n}\n"
                     "int x = Run(&Close, FreeInstance(nullptr));\n") == 1

    def test_static_fastcall_forwarders_in_adapters_scopes_are_exempt(self):
        fwd = "    static void __fastcall Reset(cFoo *self, void *) { self->Reset(); }\n"
        assert count("struct cFooAdapters {\n" + fwd + "};\n") == 0
        assert count("template <class T> struct cBarAdapters : Base {\n" + fwd + "};\n") == 0
        assert count("namespace cFooAdapters {\nvoid __fastcall Reset(cFoo *self, void *) {\n}\n}\n") == 0
        # Outside an Adapters scope, non-static in a struct, or not __fastcall, it still counts.
        assert count("struct cFooHelpers {\n" + fwd + "};\n") == 1
        assert count("struct cFooAdapters {\n    void __fastcall Reset(cFoo *self, void *) {\n    }\n};\n") == 1
        assert count("struct cFooAdapters {\n    static void Reset(cFoo *self) {\n    }\n};\n") == 1
        assert count("struct cFooAdapters {\n};\n" + fwd) == 1

    def test_attributed_definitions_stay_uncounted(self):
        # Seen by the parser, left out on purpose so that Clean & image-free doesn't move (shape.UNCOUNTED_HEAD).
        heads = ("[[msvc::forceinline_calls]] void __fastcall Destroy(T *self, void *) {\n}\n",
                 "__declspec(noinline) void __cdecl Collect(cFoo *object, int *out) {\n}\n",
                 "template <void (cFoo::*Pass)()> void Each(void *object) {\n}\n",
                 "template <class T, class... A> T Get(void *object, A... a) {\n}\n")
        for code in heads:
            assert count(code) == 0, code
            with mock.patch.object(shape, "UNCOUNTED_HEAD", re.compile(r"(?!)")):
                assert count(code) == 1, code
        assert count("template <void (cFoo::*Pass)()>\nvoid Each(void *object) {\n}\n") == 1  # the head on its own line

    def test_function_pointer_parameters(self):
        assert count("void Each(void *self, void (*visit)(int)) {\n}\n") == 1
        assert count("void Each(void *self, void (*visit)(int));\n") == 0

    def test_nested_scopes(self):
        assert count("struct S {\n    template <class T> void Take(T *object) {\n    }\n};\n") == 0
        assert count("namespace a { namespace cFooAdapters {\nvoid __fastcall Reset(cFoo *self, void *) {\n}\n} }\n") == 0


if __name__ == "__main__":
    unittest.main()
