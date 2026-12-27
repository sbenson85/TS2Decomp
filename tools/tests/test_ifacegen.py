#!/usr/bin/env python3
"""Tests for tools/ifacegen.py: aliases (alias_of), duplicate-interface warnings, refusals, Stub headers. Run:

  tools/py -I tools/tests/test_ifacegen.py
"""
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

TOOLS = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(TOOLS))
import ifacegen  # noqa: E402

failures = []


def check(cond, what):
    print(("ok   " if cond else "FAIL ") + what)
    if not cond:
        failures.append(what)


def fact(iface, slot, name, ret="u32", params=(), **kw):
    return dict({"iface": iface, "slot": slot, "name": name, "ret": ret, "params": list(params), "_where": f"t.jsonl:{slot}"}, **kw)


CLASSES = {"cGZCOM": {0: 8}, "cTSThing": {0: 10}, "cITSBase": {0: 6}}


def test_aliases():
    facts = [fact("cIGZCOM", 3, "GetClassObject", class_="x"),
             fact("cIGZCOM", 4, "CreateInstance"),
             {"iface": "NbrFramework", "alias_of": "cIGZCOM", "source": "merged", "_where": "t.jsonl:9"},
             fact("User", 0, "GetFramework", ret="NbrFramework*"),
             fact("User", 1, "Take", ret="void", params=[{"type": "NbrFramework*", "name": "fw"}])]
    for f in facts:
        f.pop("class_", None)
    check(ifacegen.check(facts, CLASSES) == [], "an alias line passes --check")
    out = ifacegen.build(facts, CLASSES)
    check("using NbrFramework = cIGZCOM;" in out["NbrFramework"] and '#include "ifaces/cIGZCOM.h"' in out["NbrFramework"],
          "the alias header is a using declaration over the target's header")
    check("virtual cIGZCOM * GetFramework() = 0;" in out["User"] and "virtual void Take(cIGZCOM *fw) = 0;" in out["User"],
          "a type naming the alias means the target")
    check("class cIGZCOM;" in out["User"] and "class NbrFramework;" not in out["User"], "forward declarations name the target")
    bad = facts + [fact("NbrFramework", 5, "Leftover")]
    check(any("still has facts" in e for e in ifacegen.check(bad, CLASSES)), "an alias with facts of its own is an error")
    chain = facts + [{"iface": "ComFramework", "alias_of": "NbrFramework", "_where": "t.jsonl:10"}]
    check(any("itself an alias" in e for e in ifacegen.check(chain, CLASSES)), "an alias of an alias is an error")
    dangling = [{"iface": "Old", "alias_of": "Nowhere", "_where": "t.jsonl:1"}]
    check(any("has no facts" in e for e in ifacegen.check(dangling, CLASSES)), "an alias of an unknown interface is an error")
    extra = facts + [{"iface": "Other", "alias_of": "cIGZCOM", "slot": 3, "_where": "t.jsonl:11"}]
    check(any("only iface and alias_of" in e for e in ifacegen.check(extra, CLASSES)), "an alias line with a slot is an error")
    # extends through an alias
    ext = [fact("cITSBase", 0, "Q", **{"class": "cITSBase"}), {"iface": "BaseOld", "alias_of": "cITSBase", "_where": "t.jsonl:2"},
           {"iface": "Derived", "extends": "BaseOld", "_where": "t.jsonl:3"}, fact("Derived", 7, "More")]
    out = ifacegen.build(ext, CLASSES)
    check("class Derived : public cITSBase" in out["Derived"], "extends of an alias derives from the target")
    tmp = Path(tempfile.mkdtemp(prefix="cm-ifacegen-"))
    (tmp / "src").mkdir()
    (tmp / "src" / "a.h").write_text("namespace ifaces {\nclass NbrFramework;\nclass cIGZCOM;\n}\n", encoding="utf-8")
    fd = ifacegen.forward_declared_aliases(ifacegen.aliases_of(facts), tmp / "src")
    check(len(fd) == 1 and fd[0].startswith("src/a.h:2:") and "class cIGZCOM;" in fd[0], "a forward declaration of an alias is named")
    shutil.rmtree(tmp)


def test_duplicate_warnings():
    t = {"class": "cTSThing"}
    facts = [fact("GscContext", 3, "A", **t), fact("TokenSingleton", 4, "B", **t)]
    w = ifacegen.duplicate_warnings(facts)
    check(len(w) == 1 and "GscContext" in w[0] and "TokenSingleton" in w[0], "two unrelated interfaces on one vtable are reported")
    chain = [fact("cITSBase", 3, "A", **t), fact("cITSDerived", 7, "B", **t), {"iface": "cITSDerived", "extends": "cITSBase"}]
    check(ifacegen.duplicate_warnings(chain) == [], "base and derived interfaces on one vtable are not")
    same = [fact("NbrInStream", s, n) for s, n in ((5, "GetUint8"), (8, "GetSint32"), (9, "GetUint32"))] + \
           [fact("FamilyInStream", s, n) for s, n in ((5, "GetUint8"), (8, "GetSint32"), (9, "GetUint32"))]
    w = ifacegen.duplicate_warnings(same)
    check(len(w) == 1 and "3 slots alike" in w[0], "interfaces naming three slots alike are reported")
    check(ifacegen.duplicate_warnings(same, {"NbrInStream", "FamilyInStream"}) == [], "unless both are RTTI names")
    iunk = [fact(i, s, n) for i in ("X", "Y") for s, n in ((0, "QueryInterface"), (1, "AddRef"), (2, "Release"))]
    check(ifacegen.duplicate_warnings(iunk) == [], "IUnknown's three slots don't count")


def test_real_db():
    db = TOOLS.parent / "db"
    facts = ifacegen.load(db)
    classes = ifacegen.load_classes(db)
    check(ifacegen.check(facts, classes) == [], "db/methods passes --check")
    check(len(ifacegen.build(facts, classes)) > 100, "db/methods builds")


def code(text):
    """A header without its // comments."""
    return "\n".join(l for l in text.split("\n") if not l.lstrip().startswith("//"))


def stub_slots(text):
    """The overridden slot names of a Stub header, in order."""
    return re.findall(r"(\w+)\([^()]*\) override \{ StubUnasked", text)


def test_stubs():
    base_t = {"class": "cITSBase"}
    facts = [fact("cITSBase", 1, "Ping", ret="void", **base_t),
             fact("cITSBase", 4, "Name", ret="void", cpp_ret="const char *", **base_t),  # slots 0, 2, 3 are placeholders
             {"iface": "cITSDerived", "extends": "cITSBase", "_where": "t.jsonl:20"},
             fact("cITSDerived", 7, "Make", ret="cITSBase*", params=[{"type": "u32", "name": "n"}, {"type": "f32*", "name": "p"}]),
             fact("cITSDerived", 9, "Key", ret="void", cpp_ret="struct KeyVal", params=[{"type": "u8", "name": "x", "cpp": "const struct KeyVal &"}]),
             {"iface": "OldBase", "alias_of": "cITSBase", "_where": "t.jsonl:30"}]
    check(ifacegen.check(facts, CLASSES) == [], "the stub fixture passes --check")
    plain, stubs = ifacegen.build(facts, CLASSES), ifacegen.build_stubs(facts, CLASSES)
    check(set(stubs) == {"cITSBaseStub", "cITSDerivedStub", "OldBaseStub"}, "one Stub header per interface and alias")
    b, d = stubs["cITSBaseStub"], stubs["cITSDerivedStub"]
    check('#include "ifaces/cITSBase.h"' in b and "template <class Derived> class cITSBaseStub : public cITSBase {" in b,
          "a stub is a CRTP class over its interface's header")
    check(stub_slots(b) == ["vf0_cITSBase", "Ping", "vf2_cITSBase", "vf3_cITSBase", "Name", "vf5_cITSBase"], "gaps get placeholder overrides, in slot order")
    check('void Ping() override { StubUnasked("cITSBase", "Ping"); }' in b, "a void slot calls the hook with interface and slot names")
    check("const char * Name() override" in b and "virtual" not in code(b), "a return type is spelled as in the interface; nothing is virtual")
    check("class cITSDerivedStub : public cITSDerived" in d and '#include "ifaces/cITSDerived.h"' in d, "a derived stub derives from the derived interface")
    check(stub_slots(d)[:6] == ["vf0_cITSBase", "Ping", "vf2_cITSBase", "vf3_cITSBase", "Name", "vf5_cITSBase"] and
          stub_slots(d)[6:] == ["vf6_cITSDerived", "Make", "vf8_cITSDerived", "Key"],
          "the base is padded to its full vtable (6 slots), so the derived slots line up")
    check('StubUnasked("cITSBase", "Ping")' in d and 'StubUnasked("cITSDerived", "Make")' in d, "inherited slots name their declaring interface")
    check("cITSBase * Make(uint32_t, float *) override" in d, "parameters are types only (no unused-name warnings); pointers keep their spelling")
    check("::KeyVal Key(const ::KeyVal &) override" in d, "project struct types are spelled at global scope")
    check("virtual" not in code(d) and "= 0" not in d, "a stub declares no virtual member, so the vtable keeps the game's layout")
    for text in stubs.values():
        check(text.count("[[noreturn]] void StubUnasked") == 1 or "using " in text, "the hook helper is a [[noreturn]] non-virtual (zero extra slots)")
    check(stubs["OldBaseStub"].count("using OldBaseStub = cITSBaseStub<Derived>") == 1 and
          '#include "ifaces/cITSBaseStub.h"' in stubs["OldBaseStub"], "an alias gets an alias template over the target's stub")
    check(all(f"ifaces/{n}" not in plain[i] for i in plain for n in ("cITSBaseStub", "cITSDerivedStub")), "the plain headers never mention stubs")
    for name, text in stubs.items():
        check(text.startswith("// Generated by tools/ifacegen.py"), f"{name} is marked generated")


def test_stub_files():
    tmp = Path(tempfile.mkdtemp(prefix="cm-ifacegen-"))
    try:
        (tmp / "Gone.h").write_text("x", encoding="utf-8")
        (tmp / "GoneStub.h").write_text("x", encoding="utf-8")
        r = subprocess.run([sys.executable, "-I", str(TOOLS / "ifacegen.py"), "--db", str(TOOLS.parent / "db"), "--out", str(tmp)],
                           capture_output=True, text=True)
        check(r.returncode == 0, "ifacegen writes the live db's headers")
        stubs = sorted(p.name for p in tmp.glob("*Stub.h"))
        plain = sorted(p.stem for p in tmp.glob("*.h") if not p.name.endswith("Stub.h") and p.name != "ifaces.h")
        check(not (tmp / "Gone.h").exists() and not (tmp / "GoneStub.h").exists(), "stale plain and Stub headers are removed")
        check(len(stubs) == len(plain) and len(plain) > 100, "every live interface has a Stub header")
        check("Stub.h" not in (tmp / "ifaces.h").read_text(encoding="utf-8"), "ifaces.h doesn't include stubs (callers pay nothing)")
        for stub in ("cTSObjectStub.h", "GscObjectTableStub.h", "cTSPersonStub.h"):
            text = (tmp / stub).read_text(encoding="utf-8") if (tmp / stub).exists() else ""
            check(bool(text) and "virtual" not in code(text) and text.count("{") == text.count("}") and text.count("(") == text.count(")"),
                  f"live {stub} is non-virtual with balanced braces")
        # every stub overrides exactly the slots of its interface chain, adds no virtual, and has one hook
        for stub in sorted(tmp.glob("*Stub.h")):
            text = stub.read_text(encoding="utf-8")
            if "using " in text:
                continue
            if "virtual" in code(text) or "= 0" in text or text.count("[[noreturn]] void StubUnasked") != 1:
                check(False, f"{stub.name} adds a virtual member or lacks its single [[noreturn]] hook")
            iface = stub.name[:-len("Stub.h")]
            base = (tmp / f"{iface}.h").read_text(encoding="utf-8")
            own = len(re.findall(r"^\s+virtual .*= 0;$", base, re.M))
            m = re.search(r"class \w+ : public (\w+)", base)
            inherited = 0
            while m:
                parent = (tmp / f"{m.group(1)}.h").read_text(encoding="utf-8")
                inherited += len(re.findall(r"^\s+virtual .*= 0;$", parent, re.M))
                m = re.search(r"class \w+ : public (\w+)", parent)
            check(len(stub_slots(text)) == own + inherited, f"{stub.name} overrides every slot of its chain ({own + inherited})")
    finally:
        shutil.rmtree(tmp)


def main():
    test_aliases()
    test_duplicate_warnings()
    test_stubs()
    test_stub_files()
    test_real_db()
    print("FAILED: " + "; ".join(failures) if failures else "all passed")
    return 1 if failures else 0


if __name__ == "__main__":
    sys.exit(main())
