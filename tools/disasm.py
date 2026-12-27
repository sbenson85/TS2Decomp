"""Disassembly of functions in the original image, by RVA (or a class's vtable slots by number): tools/classinfo.py
--disasm under a name lanes look for.

    tools/py -I tools/disasm.py 0x1ad035 0x1ad100     # functions by RVA (call and jump targets named)
    tools/py -I tools/disasm.py cRZString 12          # slot 12 of the class's primary vtable

Continues past Ghidra's function size up to the next ret/jmp and marks where the size ended. Addresses in the listing
are RVAs; a memory operand shows a VA (image base + RVA): read a constant there with
`tools/py -I tools/classinfo.py --consts <VA or RVA> [count] [--as f32|f64|u32|...]`.
"""
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))
import classinfo  # noqa: E402


def main(argv):
    if not argv or argv[0] in ("-h", "--help"):
        print(__doc__)
        return 0 if argv else 2
    numeric = argv[0].lower().startswith("0x") or argv[0].isdigit()
    targets = argv if numeric else argv[1:]
    if not targets:
        print("give RVAs (0x...) or a class and slot numbers", file=sys.stderr)
        return 2
    sys.argv = ["classinfo.py"] + ([] if numeric else [argv[0]]) + ["--disasm"] + targets
    classinfo.main()
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
