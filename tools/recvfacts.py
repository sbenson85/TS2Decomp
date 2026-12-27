#!/usr/bin/env python3
"""Proposed method facts for the slots the slot traces saw called on classes that have no fact there: the scout queue
of `tools/slotrecv.py receivers --summary`, turned into an annotate --apply file and a per-class report.

  tools/py -I tools/recvfacts.py local/slottrace/261130/*.txt --root <tree of the traced commit> \\
      --save-queue local/recvfacts-queue.json --out local/recvfacts.json --report local/recvfacts.txt
  tools/py -I tools/recvfacts.py --queue local/recvfacts-queue.json --top 10 --out local/recvfacts.json

The runs are resolved against this checkout's db/ and the source at --root (the tree the traced build was made from:
the runs' lines are its lines); --save-queue keeps the queue so a rerun skips the 90 s resolve. Per queue entry (the
summary's key: an image class, `Class@face` for a subobject, `ours X{for Base}` for our own class seen as a base's
vtable) and per slot it saw called:

1. placement: the slot goes on the interface that introduces it, never on the derived class. In the chain at that
   face (the class at face 0, its RTTI bases at that offset) the introducer is the shortest table that still holds the
   slot. A hand-written interface in src/ (a `cI*` class whose virtuals carry `// slot N`: tools/factgen.py's
   handwritten) is the declaration already: skipped, convert those calls by that class. Else an existing generated
   interface that spans the slot at that face wins (its facts' class and vtable; an `extends` line starts it after its
   base), the shortest when several do: cEdithMTObject and cTSPerson calls land on cTSObject's facts, not on facts of
   their own. Else a new interface named for the introducer (its bare name), anchored on its own vtable when the
   database has one, else on the class and face seen; a new name that other facts use as a pointer type, or that a
   `using namespace ifaces` file names, is left for a lane (tools/factgen.py's retype_conflicts).
2. an existing fact at that slot is never touched (the queue may predate it). With --redo the lane's own tentative
   recvfacts facts are proposed again (annotate replaces them; confirmed facts and other lanes' stay); resolve the runs
   with --resolve-db <a db/ copy without those facts> so the queue still holds their calls.
3. the bodies: every implementation of the interface at that slot (tools/retwidth.py's method_verdict). The argument
   words are `ret N` / 4 and every body must pop the same N; a word is u32 unless an implementation's entry block reads
   it as a float (f32; a double argument skips the slot). The return is tools/retwidth.py's verdict: a full eax u32,
   al only 0/1 bool, al only a byte u8, nothing void, st0 f32 when every body loads a float (or every traced caller
   stores one), f64 likewise; bodies that leave eax unset beside ones that set it are a stub's garbage (the setting
   bodies decide); mixed or undecided widths skip the slot. A full eax that every traced source call (at --root)
   already declares as a pointer (RawSlot<N, X *>, a function pointer returning X *) is void* instead of u32, so the
   converted calls keep a pointer without a reinterpret_cast.
4. the name: the implementations' database names (db/names.jsonl, then db/status) for that slot when one purpose name
   is unanimous among the classes of the interface's chain (tools/factgen.py's parse_name: placeholders, folded bodies
   named for other classes and destructor spellings aside, which give DeletingDestructor), else the interface's name
   list (db/interface-slots.jsonl) without overload marks, else the placeholder ifacegen already gives an unnamed slot,
   `vf{slot}_{iface}`. A name another slot of the interface already uses falls back to the placeholder.

Facts are tentative, lane 261201b by default, with `source: "recvfacts: ..."` naming the bodies and the trace. The
facts change db/methods, which the build reads (ifacegen runs from CMake): apply them with `tools/ghidra.py annotate
--apply FILE --tentative --lane LANE`, export, then run the full difftest suite.
"""
import argparse
import bisect
import collections
import json
import re
import sys
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parent))

ROOT = Path(__file__).resolve().parent.parent
IDENT = re.compile(r"^[A-Za-z_]\w*$")
FLOAT_OPS = re.compile(r"^(fld|fadd|fsub|fsubr|fmul|fdiv|fdivr|fcom|fcomp|fucom|fucomp|"
                       r"movss|addss|subss|mulss|divss|comiss|ucomiss|cvtss2sd|cvtss2si|cvttss2si|maxss|minss|sqrtss|"
                       r"movsd|addsd|subsd|mulsd|divsd|comisd|ucomisd|cvtsd2ss|cvtsd2si|cvttsd2si)$")
ESP_MEM = re.compile(r"(?P<size>dword|qword) ptr \[(?P<reg>esp|ebp)(?: \+ (?P<off>0x[0-9a-f]+|\d+))?\]")


def bare(name):
    return re.sub(r"<.*", "", name).split("::")[-1] if not name.startswith(".?A") else ""


# ---------------------------------------------------------------- the queue

def queue_from_sites(sites):
    """{key: {"sites": n, "slots": {slot: n}, "faces": [[class, face]], "files": n, "where": {slot: [[file, line, col]]}}}:
    the no-fact sites per class, keyed as tools/slotrecv.py's summary keys its scout queue."""
    q = collections.defaultdict(lambda: {"sites": 0, "slots": collections.Counter(), "faces": set(), "files": set(),
                                         "where": collections.defaultdict(set)})
    for s in sites:
        if s.get("view") or s.get("state") != "no fact":
            continue
        for label in s["classes"]:
            cls, _, face = label.rpartition("@")
            if not face.isdigit():  # no face (a mangled name has @ of its own)
                cls, face = label, "0"
            for name in s["ours"].get(label, [label]):
                e = q[f"ours {name}" if label in s["ours"] else name]
                e["sites"] += 1
                e["slots"][s["slot"]] += 1
                e["faces"].add((cls, int(face or 0)))
                e["files"].add(s["file"])
                e["where"][s["slot"]].add((s["file"], s["line"], s.get("col")))
    out = {}
    for k, e in sorted(q.items(), key=lambda kv: (-kv[1]["sites"], kv[0])):
        out[k] = {"sites": e["sites"], "slots": {str(s): n for s, n in sorted(e["slots"].items())},
                  "faces": sorted([c, f] for c, f in e["faces"]), "files": len(e["files"]),
                  "where": {str(s): sorted([list(w) for w in ws], key=str) for s, ws in sorted(e["where"].items())}}
    return out


def src_results(root, where):
    """[result type or None] the source calls at `where` ([[file, line, col]], the traced tree's lines) say they return
    today (tools/slotsweep.py's span: RawSlot's R, a function-pointer type's result, Call<R>)."""
    import slotcalls
    import slotsweep
    out, memo = [], {}
    for file, line, col in where:
        p = Path(root) / file
        if file not in memo:
            try:
                text = p.read_text(encoding="utf-8", errors="replace")
            except OSError:
                memo[file] = None
                out.append(None)
                continue
            calls = slotcalls.find_calls(text, slotcalls.constants(str(p), text), slotcalls.file_helpers(str(p), text))
            starts = [0] + [i + 1 for i, ch in enumerate(text) if ch == "\n"]
            at = {}
            for c in calls:
                ln = bisect.bisect_right(starts, c["pos"])
                at[(ln, c["pos"] - starts[ln - 1] + 1)] = c
            memo[file] = (text, at)
        if not memo[file]:
            out.append(None)
            continue
        text, at = memo[file]
        c = at.get((line, col)) or next((v for (ln, _), v in at.items() if ln == line), None)
        sp = slotsweep.span(text, c) if c else None
        out.append(sp[1] if sp else None)
    return out


# ---------------------------------------------------------------- placement

class World:
    """The database side: classes, facts (anchors, spans, names), hand-written and blocked interface names."""

    def __init__(self, classes, facts, handwritten=None, ns_idents=frozenset(), names=None, iface_slots=None):
        self.classes = {c["name"]: c for c in classes}
        self.by_bare = collections.defaultdict(list)
        for n in self.classes:
            self.by_bare[bare(n)].append(n)
        self.handwritten = handwritten or {}
        self.ns_idents = ns_idents
        self.names = names or {}
        self.iface_slots = iface_slots or {}
        self.facts = collections.defaultdict(dict)  # iface -> slot -> fact
        self.extends, anchors = {}, collections.defaultdict(collections.Counter)
        self.pointees = set()
        for f in facts:
            if "extends" in f:
                self.extends[f["iface"]] = f["extends"]
                if f.get("class"):
                    anchors[f["iface"]][(f["class"], 0)] += 1
            elif "alias_of" in f:
                self.facts.setdefault(f["iface"], {})
            elif "slot" in f:
                self.facts[f["iface"]][f["slot"]] = f
                anchors[f["iface"]][(f.get("class"), f.get("vtable") or 0)] += 1
                for t in [f.get("ret", "")] + [p["type"] for p in f.get("params", [])]:
                    if t.endswith("*"):
                        self.pointees.add(t[:-1].strip())
        self.anchor = {i: c.most_common(1)[0][0] for i, c in anchors.items()}

    def table(self, cls, face):
        c = self.classes.get(cls)
        vt = next((v for v in (c or {}).get("vftables", []) if (v.get("offset") or 0) == face), None)
        return vt["entries"] if vt else None

    def length(self, name):
        """Slots of class/interface `name`: its own primary vtable, else its shortest implementer's table at it."""
        own = self.table(name, 0)
        if own is not None:
            return len(own)
        best = None
        for c in self.classes.values():
            for b, o in zip(c.get("bases", []), c.get("base_offsets", [])):
                if b == name and o is not None:
                    t = self.table(c["name"], o)
                    if t is not None and (best is None or len(t) < best):
                        best = len(t)
        return best or 0

    def chain(self, cls, face):
        """The class at face 0 and its RTTI bases at `face`, most derived first, each once."""
        c = self.classes.get(cls, {})
        out = [cls] if face == 0 else []
        out += [b for b, o in zip(c.get("bases", []), c.get("base_offsets", [])) if o == face]
        return list(dict.fromkeys(out))

    def covers(self, anchor_cls, anchor_face, cls, face):
        """Whether a table anchored at (anchor_cls, anchor_face) is the table of `cls` seen at `face` (tools/slotrecv.py's
        fits, exact offsets only)."""
        if anchor_cls is None:
            return False
        if anchor_cls == cls and anchor_face == face:
            return True
        c = self.classes.get(cls, {})
        return any(b == anchor_cls and o is not None and o + anchor_face == face
                   for b, o in zip(c.get("bases", []), c.get("base_offsets", [])))

    def span(self, iface):
        """[first, last) slots the generated interface declares: after its `extends` base, up to its anchor's table."""
        a = self.anchor.get(iface)
        if a is None or a[0] is None:
            return None
        t = self.table(*a)
        n = len(t) if t is not None else self.length(a[0])
        base = self.extends.get(iface)
        first = 0
        if base:
            ba = self.anchor.get(base)
            first = (len(self.table(*ba) or ()) if ba and ba[0] else 0) or self.length(base)
        return first, n

    def place(self, cls, face, slot):
        """{iface, class, vtable, new, extends?} for slot `slot` of `cls` at `face`, or {"skip": why}."""
        chain = [t for t in self.chain(cls, face) if t in self.classes]
        holders = [(self.length(t), t) for t in chain]
        holders = [(n, t) for n, t in holders if n > slot]
        if not holders:
            return {"skip": f"no class in the chain of {cls}@{face} holds slot {slot}"}
        n, intro = min(holders, key=lambda h: (h[0], -chain.index(h[1])))
        hand = self.handwritten.get(bare(intro))
        if hand:
            return {"skip": f"{bare(intro)} is declared by hand in {hand}: convert by that class", "hand": bare(intro)}
        spanning = []
        for iface, a in self.anchor.items():
            sp = self.span(iface)
            if sp and sp[0] <= slot < sp[1] and self.covers(a[0], a[1], cls, face):
                spanning.append((sp[1] - sp[0], not iface.startswith("cI"), iface))
        if spanning:
            iface = min(spanning)[2]
            a = self.anchor[iface]
            return {"iface": iface, "class": a[0], "vtable": a[1], "new": False, "intro": intro}
        name = bare(intro)
        if len(self.by_bare.get(name, [])) > 1:
            return {"skip": f"{name} names several classes ({', '.join(sorted(self.by_bare[name]))})"}
        if name in self.facts:
            return {"skip": f"{name} has facts on another table ({self.anchor.get(name)})"}
        if name in self.pointees:
            return {"skip": f"a new interface {name} would retype the {name}* of other facts"}
        if name in self.ns_idents:
            return {"skip": f"a new interface {name} would be ambiguous where src says `using namespace ifaces`"}
        anchor = (intro, 0) if self.table(intro, 0) is not None else (cls, face)
        out = {"iface": name, "class": anchor[0], "vtable": anchor[1], "new": True, "intro": intro}
        # a base at offset 0 of the introducer with a generated interface of its own: the new one extends it
        for b, o in zip(self.classes[intro].get("bases", []), self.classes[intro].get("base_offsets", [])):
            sp = self.span(bare(b)) if o == 0 else None
            if sp and self.anchor[bare(b)][0] == b:
                out["extends"] = bare(b)
                break
        return out


# ---------------------------------------------------------------- the bodies

def arg_floats(ins, entry, words):
    """{word index: "f32" | "f64"}: argument words the entry block (through conditional branches' fall-through, up to
    the first call, jmp or ret) reads with a float instruction, esp tracked over push/pop/sub/add and an ebp frame."""
    out, delta, ebp, pc, seen = {}, 0, None, entry, set()
    while pc in ins and pc not in seen and len(seen) < 400:
        seen.add(pc)
        i = ins[pc]
        m, op = i.mnemonic, i.op_str
        if m in ("call", "jmp", "ret", "retn"):
            break
        if FLOAT_OPS.match(m) and not m.startswith("fi"):
            for x in ESP_MEM.finditer(op):
                off = int(x["off"], 0) if x["off"] else 0
                base = delta if x["reg"] == "esp" else (ebp if ebp is not None else None)
                if base is None:
                    continue
                k = (off - base - 4) // 4 if x["reg"] == "esp" else (off - base - 4) // 4
                if 0 <= k < words and (off - base - 4) % 4 == 0:
                    out[k] = "f64" if x["size"] == "qword" else out.get(k, "f32")
        if m == "push":
            delta += 4
        elif m == "pop":
            delta -= 4
        elif m in ("sub", "add") and op.startswith("esp, "):
            try:
                v = int(op.split(", ")[1], 0)
            except ValueError:
                break
            delta += v if m == "sub" else -v
        elif m == "mov" and op == "ebp, esp":
            ebp = delta
        elif op.startswith("esp") and m not in ("cmp", "test"):
            break
        pc += i.size
    return out


def ret_type(mv):
    """(fact ret, note) from tools/retwidth.py's method_verdict, or (None, why)."""
    bodies = [b for b in mv["bodies"] if b["verdict"] != "noreturn"]
    setting = [b for b in bodies if b["verdict"] != "void"]
    if bodies and not setting:
        return "void", "no body sets eax"
    if not setting:
        return None, "no implementation decoded"
    import retwidth
    v, r = retwidth.join([(b["verdict"], b["range"]) for b in setting])
    note = f"{len(bodies) - len(setting)} stub(s) leave eax unset" if len(setting) < len(bodies) else ""
    if v == "full":
        return "u32", note
    if v == "low":
        return ("bool" if r == "0/1" else "u8"), note
    if v == "x87":
        uses = {c["x87"] for c in mv["callers"]} - {None, "used"}
        if r == "f32" or uses == {"f32"}:
            return "f32", note
        if uses == {"f64"}:
            return "f64", note
        return None, "st0 width undecided (no f32 load in every body, no traced caller stores it)"
    return None, f"return {v}"


def pick_name(world, iface, slot, place, impls, taken):
    """(name, how): a database name unanimous among the interface's classes, else the interface's slot list, else the
    `vf{slot}_{iface}` placeholder."""
    import factgen
    intro = place["intro"]
    family = set(world.chain(place["class"], place["vtable"])) | {intro, place["class"]}
    family_bare = {bare(x) for x in family}
    got = collections.Counter()
    for cls, rva in impls:
        full = world.names.get(rva)
        c, m = factgen.parse_name(full) if full else (None, None)
        if m and c and (bare(c) in family_bare or bare(c) == bare(cls.split("@")[0])) and IDENT.match(m) \
                and m not in factgen.CPP_KEYWORDS:
            got[m] += 1
    names = [n for n in got if not factgen.PLACEHOLDER.match(n)]
    placeholder = f"vf{slot}_{iface}"
    if len(names) == 1 and names[0] not in taken:
        return names[0], "db name"
    listed = (world.iface_slots.get(intro) or world.iface_slots.get(bare(intro)) or [])
    if slot < len(listed):
        n = listed[slot]
        if IDENT.match(n) and not factgen.PLACEHOLDER.match(n) and n not in factgen.CPP_KEYWORDS and n not in taken:
            return n, "interface slot list"
    if len(names) > 1:
        return placeholder, "db names differ: " + ", ".join(sorted(names))
    return placeholder, "no name known"


def propose(world, image, queue, top=10, lane="261201b", only=None, root=None, redo=False):
    """(facts {iface: {slot: fact}}, extends lines [fact], report rows [dict]). `root`: the traced tree, to read what
    the source calls return today (a full dword every one uses as a pointer becomes void*)."""
    import retwidth
    new = collections.defaultdict(dict)
    extends = {}
    rows = []
    mv_memo = {}
    entries = [(k, e) for k, e in queue.items() if k in only] if only else list(queue.items())[:top]
    for key, e in entries:
        row = {"key": key, "sites": e["sites"], "slots": []}
        rows.append(row)
        for slot_s, calls in e["slots"].items():
            slot = int(slot_s)
            for cls, face in e["faces"]:
                if world.table(cls, face) is not None and slot >= len(world.table(cls, face)):
                    continue  # another face of this key
                p = world.place(cls, face, slot)
                item = {"slot": slot, "calls": calls, "seen": f"{cls}@{face}" if face else cls}
                row["slots"].append(item)
                if "skip" in p:
                    item["skip"] = p["skip"]
                    continue
                iface = p["iface"]
                item["iface"] = iface
                old = world.facts.get(iface, {}).get(slot)
                if old is not None and redo and old.get("tentative") and old.get("lane") == lane \
                        and str(old.get("source", "")).startswith("recvfacts:"):
                    old = None  # our own earlier proposal: propose it again (annotate replaces the record)
                if old is not None:
                    item["skip"] = f"already a fact: {iface}::{old['name']}" + \
                                   ("" if old.get("tentative") else " (confirmed)")
                    continue
                if slot in new[iface]:
                    item["name"] = new[iface][slot]["name"]
                    item["same"] = True
                    continue
                k = (iface, slot)
                if k not in mv_memo:
                    # an existing interface: its implementations (by name, else by its facts' anchor); a new one:
                    # every class with the introducer as itself or a base
                    mv_memo[k] = retwidth.method_verdict(image, p["intro"] if p["new"] else iface, slot)
                mv = mv_memo[k]
                pops = [b["pops"] for b in mv["bodies"] if b["verdict"] != "noreturn"]
                if not pops or len(set(map(str, pops))) != 1 or not isinstance(pops[0], int) or pops[0] % 4:
                    item["skip"] = f"ret N differs or unknown ({', '.join(sorted(set(map(str, pops)))) or 'none'})"
                    continue
                words = pops[0] // 4
                ret, note = ret_type(mv)
                if ret is None:
                    item["skip"] = note
                    continue
                if ret == "u32" and root is not None:
                    # a full dword the source already uses as a pointer at every traced call: void*, so the converted
                    # calls keep their pointer without a reinterpret_cast (a dword is a pointer on this target)
                    import slotsweep
                    results = src_results(root, e.get("where", {}).get(slot_s, []))
                    kinds = {slotsweep.kind(t) if t else None for t in results}
                    if kinds == {"p"}:
                        ret, note = "void*", ", ".join(x for x in (note, "the source calls use it as a pointer") if x)
                floats = {}
                for b in mv["bodies"]:
                    try:
                        ins = image.img.instructions(int(b["rva"], 16))
                    except Exception:  # noqa: BLE001 - not code
                        continue
                    for w, t in arg_floats(ins, int(b["rva"], 16), words).items():
                        floats[w] = "f64" if "f64" in (t, floats.get(w)) else t
                if "f64" in floats.values():
                    item["skip"] = "a double argument (two words for one parameter)"
                    continue
                taken = {f["name"] for s, f in world.facts.get(iface, {}).items() if s != slot}
                taken |= {f["name"] for s, f in new[iface].items() if s != slot}
                impls = [(b["classes"][0], int(b["rva"], 16)) for b in mv["bodies"]]
                name, how = pick_name(world, iface, slot, p, impls, taken)
                bodies = ", ".join(sorted({b["rva"] for b in mv["bodies"]})[:4])
                more = len({b["rva"] for b in mv["bodies"]}) - 4
                src = (f"recvfacts: {key} seen at this slot in the slot traces ({calls} call(s)); "
                       f"{len(mv['bodies'])} implementation(s) {bodies}{f' +{more}' if more > 0 else ''}, ret {pops[0]}, "
                       f"returns {ret}{f' ({note})' if note else ''}; name: {how}")
                fact = {"iface": iface, "class": p["class"], "vtable": p["vtable"], "slot": slot, "name": name,
                        "ret": ret, "params": [{"type": floats.get(w, "u32"), "name": f"arg{w + 1}"} for w in range(words)],
                        "source": src, "tentative": True, "lane": lane}
                new[iface][slot] = fact
                item.update(name=name, ret=ret, words=words, how=how)
                if p.get("extends") and iface not in extends:
                    extends[iface] = {"iface": iface, "extends": p["extends"], "class": p["class"],
                                      "source": f"recvfacts: {iface} starts after {p['extends']}'s slots",
                                      "lane": lane}
    return new, list(extends.values()), rows


def facts_file(new, extends, group="RecvFacts"):
    """The annotate --apply file: every proposal in one group (db/methods/<group>.jsonl), so they stay together and
    their provenance is one file."""
    facts = list(extends)
    for iface, slots in sorted(new.items()):
        facts += [slots[s] for s in sorted(slots)]
    return {"methods": {group: facts}}


def print_report(rows, new, out=sys.stdout):
    total = collections.Counter()
    for r in rows:
        made = [i for i in r["slots"] if "ret" in i and not i.get("same")]
        skips = [i for i in r["slots"] if "skip" in i]
        print(f"{r['key']}: {r['sites']} site(s), {len(r['slots'])} slot(s) seen: {len(made)} proposed, "
              f"{len(skips)} skipped", file=out)
        for i in sorted(r["slots"], key=lambda i: i["slot"]):
            if "skip" in i:
                print(f"    - {i['slot']:>3} ({i['seen']}, {i['calls']} call(s)): {i['skip']}", file=out)
                total["skipped: " + re.sub(r"\(.*|:.*|\d+", "", i["skip"]).strip()] += 1
            elif i.get("same"):
                print(f"    = {i['slot']:>3} ({i['seen']}): {i['iface']}::{i['name']} (proposed above)", file=out)
            else:
                print(f"    + {i['slot']:>3} ({i['seen']}, {i['calls']} call(s)): {i['ret']} {i['iface']}::{i['name']}"
                      f"({i['words']} word(s)) [{i['how']}]", file=out)
        total["slots seen"] += len(r["slots"])
    total["facts proposed"] = sum(len(v) for v in new.values())
    total["interfaces"] = len(new)
    print("total: " + ", ".join(f"{k} {v}" for k, v in sorted(total.items())), file=out)


def hand_interfaces(files):
    """{name: header}: src classes that declare pure virtuals (`virtual ... = 0;`): a hand-written interface, whatever
    its slot comments look like (tools/factgen.py's handwritten wants `// slot N`; src/gz/cGZSndSys.h writes `// 7`)."""
    out = {}
    for p, t in files:
        if not p.endswith(".h"):
            continue
        for m in re.finditer(r"\b(?:class|struct)\s+(?:__declspec\s*\([^)]*\)\s*)?([A-Za-z_]\w*)\b[^;{()]*\{", t):
            depth, i = 1, m.end()
            while depth and i < len(t):
                depth += {"{": 1, "}": -1}.get(t[i], 0)
                i += 1
            if re.search(r"\bvirtual\b[^;{}]*=\s*0\s*;", t[m.end():i]):
                out.setdefault(m.group(1), p)
    return out


def load_world(db):
    import arity
    import factgen
    import tsdb
    facts = []
    for p in sorted((Path(db) / "methods").glob("*.jsonl")):
        for line in open(p, encoding="utf-8"):
            if line.strip():
                facts.append(dict(json.loads(line), _file=p.stem))
    files = arity.source_files(ROOT)
    ns_idents = {w for p, t in files if re.search(r"using\s+namespace\s+ifaces\s*;", t)
                 for w in re.findall(r"\b[A-Za-z_]\w*\b", t)}
    names = {int(n["rva"], 16): n["name"] for n in tsdb.jsonl("names.jsonl")}
    for rva, e in tsdb.load_status().items():
        if e.get("name"):
            names.setdefault(int(rva, 16) if isinstance(rva, str) else rva, e["name"])
    iface_slots = {r["interface"]: r["slots"] for r in tsdb.jsonl("interface-slots.jsonl")}
    hand = dict(hand_interfaces(files), **factgen.handwritten(files))
    return World(tsdb.jsonl("classes.jsonl"), facts, hand, ns_idents, names, iface_slots)


def main(argv=None):
    ap = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    ap.add_argument("runs", nargs="*", help="slot trace runs (.txt) to resolve for the queue")
    ap.add_argument("--root", default=str(ROOT), help="the tree the traced build was made from (its source lines)")
    ap.add_argument("--queue", help="a queue saved by --save-queue (instead of runs)")
    ap.add_argument("--save-queue", help="write the queue (JSON) here")
    ap.add_argument("--top", type=int, default=10, help="queue entries to propose for (default 10)")
    ap.add_argument("--only", nargs="*", help="these queue keys only")
    ap.add_argument("--out", help="the annotate --apply facts file")
    ap.add_argument("--report", help="write the per-class report here (default stdout)")
    ap.add_argument("--lane", default="261201b")
    ap.add_argument("--group", default="RecvFacts", help="db/methods group the facts go to (default RecvFacts)")
    ap.add_argument("--redo", action="store_true",
                    help="propose again the slots this lane's own tentative recvfacts facts hold (annotate replaces "
                         "them); resolve the runs with --resolve-db so the queue still holds their calls")
    ap.add_argument("--resolve-db", help="the db/ the runs are resolved against (default this checkout's)")
    args = ap.parse_args(argv)
    if args.queue:
        queue = json.loads(Path(args.queue).read_text(encoding="utf-8"))
    elif args.runs:
        import slotrecv
        db = Path(args.resolve_db) if args.resolve_db else ROOT / "db"
        sites, _, _ = slotrecv.resolve(args.runs, db, root=Path(args.root))
        queue = queue_from_sites(sites)
    else:
        ap.error("give runs or --queue")
    if args.save_queue:
        Path(args.save_queue).write_text(json.dumps(queue, indent=1) + "\n", encoding="utf-8", newline="\n")
    world = load_world(ROOT / "db")
    import retwidth
    image = retwidth.Image()
    new, extends, rows = propose(world, image, queue, args.top, args.lane, set(args.only) if args.only else None,
                                 args.root, args.redo)
    if args.out:
        Path(args.out).write_text(json.dumps(facts_file(new, extends, args.group), indent=1) + "\n", encoding="utf-8",
                                  newline="\n")
    if args.report:
        with open(args.report, "w", encoding="utf-8", newline="\n") as fh:
            print_report(rows, new, fh)
    print_report(rows, new)
    return 0


if __name__ == "__main__":
    sys.exit(main())
