#pragma once
// The world of the memory cluster's tests (tests/ts_memory_records.cpp: cTSMemoryDefinition and cTSMemoryInstance;
// tests/ts_memory_simulator.cpp): recording fakes for the globals, the object folder, the selectors and their definitions,
// the catalog resource, the neighbor, the behavior constants and the person, and each class's two tables by side.
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "shape.h"
#include "ts/cTSMemoryDefinition.h"
#include "ts/cTSMemoryInstance.h"
#include "ts/cTSPerson.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstring>
#include <initializer_list>
#include <iterator>
#include <random>
#include <string>
#include <vector>

namespace memfx {
using namespace svcfx;
using Definition = cTSMemoryDefinition;
using Instance = cTSMemoryInstance;

// ---- a class's two tables, by side ----

constexpr uint32_t kFaces[] = {0, 8};
template <class T, unsigned Face> const void *OurTable() { return shape::Ours<T>(kFaces).face[Face]; }

struct ClassTables {
    uint32_t rva[2];
    unsigned slots[2];
    const void *(*ours[2])();
};
constexpr ClassTables kDefinition = {
    {Definition::kVTable, Definition::kDefinitionVTable}, {6, 11}, {&OurTable<Definition, 0>, &OurTable<Definition, 1>}};
constexpr ClassTables kInstance = {
    {Instance::kVTable, Instance::kInstanceVTable}, {6, 18}, {&OurTable<Instance, 0>, &OurTable<Instance, 1>}};

inline void *const *TableOf(const ClassTables &c, int side, unsigned face)
{
    return side ? static_cast<void *const *>(c.ours[face]()) : shape::GameVTable(c.rva[face]);
}
inline char *At(void *object, int32_t offset) { return static_cast<char *>(object) + offset; }

// The copies an object carries while its slots are tested: AddRef (either face) and the deleting destructor log.
enum : uint32_t { evAddRef = 0xad00, evDelete };
inline void *gCopy[2][18];
inline void *const *gPristine[2];
template <unsigned Face> uint32_t __fastcall LogAddRef(void *t, void *)
{
    Ev(evAddRef + (Face << 4));
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>(gPristine[Face][1])(t);
}
inline void *__fastcall LogDelete(void *t, void *, uint32_t flags)
{
    Ev(evDelete);
    Ev(flags);
    return t;
}
inline void Dress(const ClassTables &c, void *object, int side)
{
    for (unsigned f = 0; f < 2; ++f) {
        gPristine[f] = TableOf(c, side, f);
        std::memcpy(gCopy[f], gPristine[f], c.slots[f] * sizeof(void *));
        shape::VTableAt(object, kFaces[f]) = gCopy[f];
    }
    gCopy[0][1] = reinterpret_cast<void *>(&LogAddRef<0>);
    gCopy[1][1] = reinterpret_cast<void *>(&LogAddRef<1>);
    gCopy[0][3] = reinterpret_cast<void *>(&LogDelete);
}
template <class R, class... A> R Call(const ClassTables &c, int side, void *object, unsigned face, unsigned slot, A... args)
{
    return reinterpret_cast<R(__thiscall *)(void *, A...)>(TableOf(c, side, face)[slot])(At(object, int32_t(kFaces[face])), args...);
}
inline void Free(const ClassTables &c, void *object, int side)
{
    for (unsigned f = 0; f < 2; ++f) shape::VTableAt(object, kFaces[f]) = const_cast<void **>(TableOf(c, side, f));
    Call<void *>(c, side, object, 0, 3, 1u);
}
inline void CheckSlots(difftest::Context &ctx, const ClassTables &c, unsigned face, std::initializer_list<uint32_t> rvas)
{
    unsigned slot = 0;
    for (const uint32_t rva : rvas) {
        if (TableOf(c, 0, face)[slot] != GameAddress<void>(rva)) ctx.Fail("face %u slot %u does not hold %x", face, slot, rva);
        ++slot;
    }
}

// ---- comparing ----

inline bool SameBlob(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    if (a == b) return true;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    ctx.Fail("%s seed %u differs at word %zu (original %x, replacement %x; sizes %zu/%zu)", what, seed, at,
             at < a.size() ? a[at] : 0xdeadbeef, at < b.size() ? b[at] : 0xdeadbeef, a.size(), b.size());
    return false;
}
inline void AddFrees(Blob &b, const difftest::FreeRecorder &rec)
{
    size_t sizes[32];
    const size_t n = rec.SortedSizes(sizes, std::size(sizes));
    b.push_back(uint32_t(rec.Count()));
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
}
inline void AddText(Blob &b, const std::string &s)
{
    b.push_back(uint32_t(s.size()));
    for (const char c : s) b.push_back(uint8_t(c));
}
inline cRZString &StringAt(void *object, uint32_t offset) { return *reinterpret_cast<cRZString *>(At(object, int32_t(offset))); }
inline void AddString(Blob &b, void *object, uint32_t offset, int side)
{
    const cRZString &s = StringAt(object, offset);
    b.push_back(vtpair::IsTableOf(shape::Word(&s, 0), side ? vtpair::Side::Ours : vtpair::Side::Original, cRZString::kVTable));
    b.push_back(s.mRefCount);
    AddText(b, s.mString.c_str());
}

// A deleting destructor's flags: bit 0 frees, bit 2 (which no caller sets) is left out.
inline uint32_t DrawFlags(std::mt19937 &r)
{
    const uint32_t pick = r() % 4; // no bit, bit 0 alone, or any others beside it
    return pick < 2 ? pick : (r() & ~5u) | (pick & 1);
}
// A count at rest, on the edges Release and RemoveRef look at.
inline uint32_t DrawCount(std::mt19937 &r)
{
    static const uint32_t counts[] = {0, 1, 2, 3, 0x7fffffff, 0x80000000, 0xffffffff};
    return counts[r() % std::size(counts)];
}
inline void SetCount(void *object, uint32_t count) { std::memcpy(At(object, 4), &count, 4); }
inline uint32_t DrawIid(std::mt19937 &r, uint32_t iid)
{
    const uint32_t iids[] = {iid, iid, 1, 1, 0, 2, iid + 1, iid - 1, 0xffffffff};
    return iids[r() % std::size(iids)];
}
// QueryInterface's answer, with the out word as the face it is.
inline void CallQueryInterface(Blob &b, const ClassTables &c, int side, void *object, unsigned face, uint32_t iid, bool nullOut)
{
    void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
    b.push_back(Call<bool>(c, side, object, face, 0, iid, nullOut ? nullptr : &out));
    b.push_back(out == object ? 1 : out == At(object, 8) ? 8 : P(out));
}

// ---- the fakes ----

enum : unsigned {
    fGlobals,
    fFolder,
    fNeighbors,
    fNeighbor,
    fObjects,                    // four selectors
    fDefinitions = fObjects + 4, // and their definitions
    fFile = fDefinitions + 4,
    fBehavior,
    fConstants,
    fFramework,
    fCatalog,
    fMemoryDefinition, // a cITSMemoryDefinition for SetDefinition
    fList,
};
constexpr unsigned kObjects = 4;
inline std::string gCatalogNames[kObjects], gCatalogTexts[kObjects];
inline std::string gResourceTexts[2][2]; // the catalog resource's name and description, by string set
inline unsigned gStringSet;
inline uint32_t gInitAnswer[2];
inline bool gHasClass;

inline std::string DrawText(std::mt19937 &r)
{
    static const char *const texts[] = {"", "a", "Met", "First Kiss", "a text that goes well past the short string's buffer"};
    return texts[r() % std::size(texts)];
}
// A catalog name: "$Subject" only in front, for a name with one further in is replaced without end; constants anywhere.
inline std::string DrawObjectName(std::mt19937 &r)
{
    static const char *const names[] = {"", "Bella", "$Subject", "$Subject again", "$Constant:1:2", "Mr $Constant:1:0",
                                        "a name that goes well past the short string's buffer"};
    return names[r() % std::size(names)];
}
inline std::string DrawTokenText(std::mt19937 &r)
{
    static const char *const pieces[] = {"$Subject", "$subject", "$SUBJECT", "$Constant:1:2", "$Constant:4097:0", "$constant:1:7",
                                         "$Constant", "$Constant:2:1", "$Constant:1", "$Constant:1:8", "$Constant:3:0", " ", "met ",
                                         "$", "x"};
    std::string s;
    for (unsigned n = r() % 6; n; --n) s += pieces[r() % std::size(pieces)];
    return s;
}

namespace detail {
inline uint32_t PutText(uint32_t out, const std::string &text)
{
    reinterpret_cast<cRZString *>(out)->mString = text.c_str();
    return fuzz::DirtyBool(true);
}
inline unsigned ObjectOf(const Obj *self) { return self->id - 200 - fObjects; }
// The folder knows the low bytes 0 to 3, so an object has more than one id.
inline uint32_t FindObject(Obj *, uint32_t *a)
{
    const uint32_t low = a[0] & 0xff;
    return low < kObjects ? P(&F(fObjects + low)) : 0;
}
inline uint32_t DefinitionField(Obj *self, uint32_t *a)
{
    switch (a[0]) {
    case 9: return self->value[0];
    case 0x20: return self->value[1];
    case 0x21: return self->value[2];
    case 0x29: return self->value[3];
    default: return 0x7777;
    }
}
inline uint32_t ObjectName(Obj *self, uint32_t *a) { return PutText(a[0], gCatalogNames[ObjectOf(self)]); }
inline uint32_t ObjectText(Obj *self, uint32_t *a) { return PutText(a[0], gCatalogTexts[ObjectOf(self)]); }
inline uint32_t ClassObject(Obj *, uint32_t *a)
{
    if (gHasClass) *static_cast<void **>(reinterpret_cast<void *>(a[2])) = &F(fCatalog), ++F(fCatalog).refs;
    return fuzz::DirtyBool(gHasClass, a[0]);
}
inline uint32_t ResourceInit(Obj *self, uint32_t *a)
{
    gStringSet = (a[1] - self->value[0]) & 1;
    return gInitAnswer[gStringSet];
}
inline uint32_t ResourceName(Obj *, uint32_t *a) { return PutText(a[0], gResourceTexts[gStringSet][0]); }
inline uint32_t ResourceDescription(Obj *, uint32_t *a) { return PutText(a[0], gResourceTexts[gStringSet][1]); }
// The constant tables 1 and 0x1001, 8 constants each; no other is there (the out word is left alone).
inline uint32_t Constants(Obj *, uint32_t *a)
{
    const bool found = a[0] == 1 || a[0] == 0x1001;
    if (found) *static_cast<void **>(reinterpret_cast<void *>(a[2])) = &F(fConstants), ++F(fConstants).refs;
    return fuzz::DirtyBool(found, a[0]);
}
inline uint32_t Constant(Obj *, uint32_t *a) { return 0x5a5a0000u | uint16_t(a[0] * 0x3001 - 5); }
} // namespace detail

inline void LayWorld(std::mt19937 &r)
{
    ResetAll();
    F(fGlobals).Set(10, "", r() % 8 ? &F(fNeighbors) : nullptr);
    F(fGlobals).Set(24, "", &F(fFolder));
    F(fFolder).Set(14, "d", 0, &detail::FindObject);
    F(fNeighbors).Set(17, "d", r() % 6 ? &F(fNeighbor) : nullptr);
    static const uint32_t genders[] = {0, 1, 1, 2, 0x101};
    F(fNeighbor).Set(16, "d", 0x77770000u | genders[r() % std::size(genders)]);
    const bool hasFile = r() % 8 != 0;
    for (unsigned i = 0; i < kObjects; ++i) {
        gCatalogNames[i] = DrawObjectName(r);
        gCatalogTexts[i] = DrawText(r);
        Obj &s = F(fObjects + i), &d = F(fDefinitions + i);
        s.Set(4, "", r() % 12 ? &d : nullptr);
        s.Set(18, "", r() % 5 ? &F(fBehavior) : nullptr);
        s.Set(28, "", 0x100 + i);
        s.Set(38, "", fuzz::DirtyBool(r() % 3 != 0, i));
        s.Set(49, "p", 0, &detail::ObjectName);
        s.Set(53, "p", 0, &detail::ObjectText);
        s.Set(67, "", hasFile ? &F(fFile) : nullptr);
        d.Set(3, "d", 0, &detail::DefinitionField);
        d.Values("dddd");
        d.value[0] = r() % 5 ? 0xf : r() % 0x12;
        d.value[1] = r();
        d.value[2] = r() % 4 ? r() % 3 : r();
        d.value[3] = r() % 4 == 0 ? 0xffffu : r(); // the string set's number is its low half
    }
    F(fFile).Set(11, "", 0x7f000000 | (r() & 0xffff));
    F(fBehavior).Set(29, "ddp", 0, &detail::Constants);
    F(fConstants).Set(9, "", 8);
    F(fConstants).Set(11, "d", 0, &detail::Constant);
    gFrameworkIndex = fFramework;
    F(fFramework).Set(3, "ddp", 0, &detail::ClassObject);
    gHasClass = r() % 6 != 0;
    Obj &c = F(fCatalog);
    c.Values("d");
    c.Set(3, "pdd", 0, &detail::ResourceInit);
    c.Set(5, "p", 0, &detail::ResourceName);
    c.Set(9, "p", 0, &detail::ResourceDescription);
    for (auto &set : gResourceTexts)
        for (std::string &text : set) text = r() % 3 ? DrawText(r) : "";
    for (uint32_t &answer : gInitAnswer) answer = r() % 4 ? 0 : 0x80000000u | r();
}

// The person: their memories (slot 143, past the fakes' slots) and person data 0x2e.
inline std::vector<MoodEntry> gRecords;
struct Person {
    void **vt;
    int32_t refs;
    uint32_t data;
    void *table[160];
};
inline Person gPerson;
namespace detail {
inline uint32_t __fastcall PersonAddRef(Person *p, void *) { return Ev(0x9e001), uint32_t(++p->refs); }
inline uint32_t __fastcall PersonRelease(Person *p, void *) { return Ev(0x9e002), uint32_t(--p->refs); }
inline uint32_t __fastcall PersonData(Person *p, void *, uint32_t index, uint32_t flag)
{
    Ev(0x9e010), Ev(index), Ev(flag);
    return 0x33330000u | (p->data & 0xffff);
}
inline void __fastcall PersonMemories(Person *, void *, MoodEntryVector *out)
{
    Ev(0x9e143);
    out->assign(gRecords.begin(), gRecords.end());
}
} // namespace detail
inline void LayPerson(std::mt19937 &r)
{
    static const uint32_t data[] = {0, 1, 2, 0xffff, 0x8000};
    gPerson = {};
    gPerson.vt = gPerson.table;
    gPerson.refs = 500;
    gPerson.data = data[r() % std::size(data)];
    gPerson.table[1] = reinterpret_cast<void *>(&detail::PersonAddRef);
    gPerson.table[2] = reinterpret_cast<void *>(&detail::PersonRelease);
    gPerson.table[10] = reinterpret_cast<void *>(&detail::PersonData);
    gPerson.table[143] = reinterpret_cast<void *>(&detail::PersonMemories);
    AddRange(&gPerson, sizeof gPerson, 0x21000000);
}
inline cITSPerson *ThePerson() { return reinterpret_cast<cITSPerson *>(&gPerson); }

inline MoodEntry DrawRecord(std::mt19937 &r)
{
    static const uint32_t masks[] = {0, 1, 2, 0xffffffff, 0xffff, 0xffff8000};
    MoodEntry m;
    m.mUnidentified00 = r() % 8 ? 0x100 + r() % (kObjects + 1) + (r() % 4 << 12) : r();
    m.mUnidentified04 = r() % 8 ? 0x100 + r() % (kObjects + 1) : r();
    m.mUnidentified08 = r() % 8 ? r() % 8 : r();
    m.mScore = int32_t(r());
    m.mBonus = int32_t(r());
    m.mUnidentified14 = r();
    m.mMask = masks[r() % std::size(masks)];
    return m;
}

// ---- what the objects hold ----

constexpr uint32_t kDefinitionStrings[] = {0x14, 0x34, 0x54, 0x74, 0x94, 0xb4};

// `values`: also what the constructor leaves for Load.
inline void CaptureDefinition(Blob &b, void *d, int side, bool values)
{
    b.push_back(shape::Word(d, 4));
    for (const uint32_t offset : kDefinitionStrings) AddString(b, d, offset, side);
    for (uint32_t offset = 0xd4; offset < 0xe4; offset += 4) b.push_back(shape::Word(d, offset));
    if (!values) return;
    b.insert(b.end(), {shape::Word(d, 0x0c), uint8_t(*At(d, 0x10)), uint8_t(*At(d, 0x11))});
}
// `values`: also what the constructor leaves for Init. Without `definition`, the definition is only compared for being set
// (an object of the side's own).
inline void CaptureInstance(Blob &b, void *t, int side, bool values, bool definition = true)
{
    b.push_back(shape::Word(t, 4));
    if (values) {
        for (uint32_t offset = 0x0c; offset < 0x28; offset += 4) b.push_back(shape::Word(t, offset));
        for (int32_t offset = 0x28; offset < 0x2b; ++offset) b.push_back(uint8_t(*At(t, offset)));
    }
    AddString(b, t, 0x2c, side);
    AddString(b, t, 0x4c, side);
    for (uint32_t offset = 0x6c; offset < 0x78; offset += 4) b.push_back(Norm(shape::Word(t, offset)));
    b.push_back(definition ? Norm(shape::Word(t, 0x78)) : shape::Word(t, 0x78) != 0);
}

} // namespace memfx
