"""tools/shape.py's vtstore column: hand-stored vtable / vbtable / vtordisp words."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import shape  # noqa: E402


def count(text):
    return shape.vt_stores(shape.strip(text))


class VtStore(unittest.TestCase):
    def test_hand_built_stores_are_counted(self):
        self.assertEqual(count("StoreWord(obj, Word(kVTable));"), 1)
        self.assertEqual(count("StoreWord(obj + 4, Word(Class::kVbTable));"), 1)
        self.assertEqual(count("PutP(gSelf + f, GameAddress<void>(kEvFaceVbt));"), 1)
        self.assertEqual(count("*reinterpret_cast<const void **>(obj) = GameAddress<void>(kVTable);"), 1)
        self.assertEqual(count("self->mVtordisp = vtordisp;"), 1)
        self.assertEqual(count("words[3] = kVTableFace;"), 1)
        self.assertEqual(count("mVTable = GameAddress<const void>(kVTable);"), 1)
        self.assertEqual(count("x = kVTable;"), 0)

    def test_hook_shaped_classes_are_counted_whatever_the_right_side_is_called(self):
        # Outside review 2026-12-01: these scored 0 and eight hook-shaped classes sat in the strict core.
        self.assertEqual(count("mVTable = &ts2_rva_d9b644;"), 1)
        self.assertEqual(count("self->mVTableSer = &ts2_rva_da2b4c;"), 1)
        self.assertEqual(count("cRZLock() : mVTable(&ts2_rva_d9b644), mCount(0) {}"), 1)
        self.assertEqual(count("struct S {\n    const void *mVTable;   // +0\n    int mCount;\n};"), 1)
        self.assertEqual(count("class C : public cIGZUnknown {\n    virtual void F();\n    int mCount;\n};"), 0)
        self.assertEqual(count("mTable = &ts2_rva_d9b644;"), 0)

    def test_declarations_reads_and_comments_are_not(self):
        self.assertEqual(count("constexpr uint32_t kVTable = 0xe657a8;"), 0)
        self.assertEqual(count("const int32_t *const vbtable = VbTable(self);"), 0)
        self.assertEqual(count("void *face = Bytes(o) + VbTableAt(o)[2];"), 0)
        self.assertEqual(count("if (vt == kVTable) return 1;"), 0)
        self.assertEqual(count("// StoreWord(obj, Word(kVTable));\n#include \"game/vtable.h\""), 0)
        self.assertEqual(count("StoreWord(obj, 0x34, value);"), 0)
        self.assertEqual(count("class cActiveAnimEvent : public virtual cIActiveAnimEvent, public cActiveAnim {};"), 0)


if __name__ == "__main__":
    unittest.main()
