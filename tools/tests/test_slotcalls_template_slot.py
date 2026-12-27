"""tools/slotcalls.py: a local helper called with the slot as its first template argument is a slot call."""
import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent.parent))
import slotcalls  # noqa: E402


class TemplateSlot(unittest.TestCase):
    def slots(self, text, consts=None):
        return [c["slot"] for c in slotcalls.find_calls(text, consts or {})]

    def test_slot_as_first_template_argument(self):
        self.assertEqual(self.slots("x = Call<kLotSizeSlot, void>(sizes, &a, &b);", {"kLotSizeSlot": 9}), [9])
        self.assertEqual(self.slots("x = Call<kElsewhereSlot, void *>(lot);"), [-1])
        self.assertEqual(self.slots("x = Call<12>(lot);"), [12])

    def test_the_usual_forms_are_unchanged(self):
        self.assertEqual(self.slots("x = Call<void>(lot, 7, a);"), [7])
        self.assertEqual(self.slots("x = Call<uint8_t>(MakeThing(a, b));"), [])


if __name__ == "__main__":
    unittest.main()
