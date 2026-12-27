"""tools/shape.py's offset column: hex-literal and named-constant offset accesses."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import shape  # noqa: E402


def count(text):
    return len(shape.offset_hits(shape.strip(text), text))


class OffsetAccess(unittest.TestCase):
    def test_hex_literal_offset_calls_are_counted(self):
        self.assertEqual(count("At<uint32_t>(self, 0x34) = 1;"), 1)
        self.assertEqual(count("FieldAt<uint8_t>(obj, 0x10);"), 1)
        self.assertEqual(count("StoreWord(p, 0x10, v);"), 1)
        self.assertEqual(count("Field<int32_t>(Bytes(self), 0x8);"), 1)
        self.assertEqual(count("*reinterpret_cast<uint32_t *>(base + 0x20) = 0;"), 1)

    def test_named_constant_offset_calls_are_counted(self):
        self.assertEqual(count("At<uint8_t>(self, kBaseBuiltOffset) = 1;"), 1)
        self.assertEqual(count("FieldAt<uint32_t>(obj, kLoadedField);"), 1)
        self.assertEqual(count("Field<int32_t>(properties, kPropDibWidth) = w;"), 1)
        self.assertEqual(count("At<void>(extension, nGZSceneGraph::cExtension::kBehaviorOffset);"), 1)
        self.assertEqual(count("At<uint8_t>(self, kBaseOffset + 4);"), 1)
        self.assertEqual(count("At<uint8_t>(self, kBaseOffset + 0x10);"), 1)
        self.assertEqual(count("PtrAt<void *>(self, kPtrField);"), 1)
        self.assertEqual(count("RefAt<int>(self, offset);"), 1)

    def test_non_offset_calls_and_declarations_are_not_counted(self):
        self.assertEqual(count("template <typename T> T &FieldAt(const void *self, uint32_t offset) { return *p; }"), 0)
        self.assertEqual(count("template <class T> T *At(void *face, uint32_t offset) { return nullptr; }"), 0)
        self.assertEqual(count("StoreWord(row + i * sizeof value, value);"), 0)
        self.assertEqual(count("PutWord(out, value, false);"), 0)
        self.assertEqual(count("ReadWord(record + kAttributeOffset, kAttributeBytes, platform);"), 0)
        self.assertEqual(count("RawSlot<void>(self, 0x10);"), 0)
        self.assertEqual(count("GameAddress<void>(kVTable);"), 0)
        self.assertEqual(count("// At<uint8_t>(self, kBaseBuiltOffset);"), 0)
        self.assertEqual(count('const char *s = "At<uint8_t>(self, kBaseBuiltOffset)";'), 0)

    def test_arguments_that_are_no_object_are_not_counted(self):
        self.assertEqual(count("void F() { white = gfx.Get()->ConvertRGBToNative(0xff, 0xff, 0xff); }"), 0)
        self.assertEqual(count("void F() { service->Request(object, 0x10); }"), 0)  # a method, not an accessor
        self.assertEqual(count("void F() { SetVersionRange(1, 0x16); }"), 0)
        self.assertEqual(count("void F() { Log(kAudioChannel, 0x147, 2); }"), 0)
        self.assertEqual(count('void F() { Log("text", 0x147); }'), 0)
        self.assertEqual(count("void F() { SetWord(f.Get(), 0x54, 1); }"), 1)
        self.assertEqual(count("void F() { SetWord(this, 0x54, 1); }"), 1)

    def test_only_a_step_from_a_pointer_is_a_sum(self):
        # One statement holding a cast and, elsewhere, `number + 0xNN)`: the old text pattern ran the two together.
        self.assertEqual(count("void F() { if (IsSet(static_cast<uint32_t>(bit)) != 0) { t = uint32_t(bit + 0x1000); } }"), 0)
        self.assertEqual(count("void F() { id = static_cast<uint32_t>(bit + 0x1000); }"), 0)
        self.assertEqual(count("void F() { Reset(reinterpret_cast<uint8_t *>(this) + 0x13c); }"), 1)
        self.assertEqual(count("void F() { new (static_cast<char *>(memory) + 0x10) std::string(); }"), 1)
        self.assertEqual(count("void F() { x = reinterpret_cast<int *>(entry + i * 4 + 0x18); }"), 1)
        self.assertEqual(count("void F() { x = reinterpret_cast<int &>(*(entry + 0x18)); }"), 1)


if __name__ == "__main__":
    unittest.main()
