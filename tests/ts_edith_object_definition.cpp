// Differential tests for cEdithObjectDefinition and cTSPersistResourceT<cEdithObjectDefinition, 'OBJD'>
// (src/ts/cEdithObjectDefinition.h): the constructor, the persist factory, both deleting destructors, and every slot of the
// definition's table (0xdc3b30) and of the persist object's three (0xdc2d00, 0xdc2d54 at +0x128, 0xdc2d88 at +0x12c).
//
// The original side's objects come from the original constructor 0x41b380 (a definition alone) or factory 0x416180 (the
// persist object), ours from our class or our Create (docs/standalone-shape.md, "Tests"), with the same seeded fields, name
// and count laid over both. Every function is called through its side's pristine table, in the slot where the game's holds
// it. The object carries a copy of its table in which the slots the bodies call on themselves (1 AddRef, 3 GetField, 4
// TryGetField, 6 SetField, 7 GetFieldAddress, 8 IsSingleTile, 19 the deleting destructor) log; all but the last go on to the
// side's own body, so a self-call that skips the vtable shows as a missing event. Compared: the result, the out words, the
// whole object (fields, wide pointers as offsets, the name's text, the count, the key), the event log, the streams' logs and
// the frees.
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// 0x41b790 is given a stream that answers every read: 0x41b7dc hands it an unset local for the version, ours 0.
// 0x41b970 hands the stream a copy of the name (0x41bac2), ours the name itself: the text is compared, not the address.
// 0x416180: allocation failure is not injected.
#include "difftest.h"
#include "free_recorder.h"
#include "fuzz_helpers.h"
#include "game/game.h"
#include "shape.h"
#include "stream_script_fakes.h"
#include "ts/cEdithObjectDefinition.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include <cstring>
#include <initializer_list>
#include <iterator>
#include <new>
#include <random>
#include <string>
#include <vector>

using namespace svcfx;

namespace {
using Def = cEdithObjectDefinition;
using PDef = cTSPersistObjectDefinition;
constexpr unsigned kDefinitionSlots = 20;

constexpr uint32_t kDefinitionFace[] = {0};
constexpr uint32_t kPersistFaces[] = {0, 0x128, 0x12c};
const void *OurDefinitionTable() { return shape::Ours<Def>(kDefinitionFace).face[0]; }
template <unsigned Face> const void *OurPersistTable() { return shape::Ours<PDef>(kPersistFaces).face[Face]; }
const vtpair::Entry kPairs[] = {
    {"cEdithObjectDefinition", Def::kOriginalVTable, &OurDefinitionTable},
    {"cTSPersistObjectDefinition", PDef::kOriginalVTable, &OurPersistTable<0>},
    {"cTSPersistObjectDefinition +0x128", PDef::kOriginalPersistVTable, &OurPersistTable<1>},
    {"cTSPersistObjectDefinition +0x12c", PDef::kOriginalSerializableVTable, &OurPersistTable<2>},
};
REGISTER_VT_PAIRS(kPairs);

// What a test builds: the definition alone, or the persist object (whose first face has the definition's slots).
enum Kind { kAlone, kPersist };
struct Table {
    uint32_t rva;
    unsigned slots;
    const void *(*ours)();
};
constexpr Table kTables[2][3] = {
    {{Def::kOriginalVTable, kDefinitionSlots, &OurDefinitionTable}},
    {{PDef::kOriginalVTable, kDefinitionSlots, &OurPersistTable<0>},
     {PDef::kOriginalPersistVTable, 12, &OurPersistTable<1>},
     {PDef::kOriginalSerializableVTable, 6, &OurPersistTable<2>}}};
unsigned Faces(Kind kind) { return kind == kPersist ? 3 : 1; }
void *const *TableOf(Kind kind, int side, unsigned face)
{
    const Table &t = kTables[kind][face];
    return side ? static_cast<void *const *>(t.ours()) : shape::GameVTable(t.rva);
}
void CheckSlots(difftest::Context &ctx, Kind kind, unsigned face, std::initializer_list<uint32_t> rvas)
{
    unsigned slot = 0;
    for (const uint32_t rva : rvas) {
        if (TableOf(kind, 0, face)[slot] != GameAddress<void>(rva)) ctx.Fail("face %u slot %u does not hold %x", face, slot, rva);
        ++slot;
    }
}

// The definition's slot bodies: the persist object has its own at 0 to 2 and 16 to 19.
constexpr uint32_t kDefinitionRvas[] = {0x41b760, 0x41b5a0, 0x41b8f0, 0x41b670, 0x41b690, 0x41b6e0, 0x41b910,
                                        0x41b5b0, 0x416360, 0x416340, 0x41b700, 0x41b740, 0x416330, 0x416170,
                                        0x41b720, 0x41b960, 0x41b970, 0x41b790, 0x1cc670, 0x41b510};

// The word pairs the constructor 0x41b380 points the wide fields at (wide index order).
const uint32_t kPairFields[Def::kWideFieldCount] = {0, 0xe, 0x46, 0x48, 0x5c, 0x15, 0x17, 0x1d, 0x34, 0x40};

// ---- the object ----

char *At(void *object, uint32_t offset) { return static_cast<char *>(object) + offset; }

enum : uint32_t { evAddRef = 0xad00, evGetField, evTryGetField, evSetField, evGetFieldAddress, evIsSingleTile, evDelete };
void *gCopy[kDefinitionSlots];
void *const *gPristine;

uint32_t __fastcall LogAddRef(void *d, void *)
{
    Ev(evAddRef);
    return reinterpret_cast<uint32_t(__thiscall *)(void *)>(gPristine[1])(d);
}
int32_t __fastcall LogGetField(void *d, void *, uint32_t index)
{
    Ev(evGetField), Ev(index);
    return reinterpret_cast<int32_t(__thiscall *)(void *, uint32_t)>(gPristine[3])(d, index);
}
bool __fastcall LogTryGetField(void *d, void *, uint32_t index, int32_t *out)
{
    Ev(evTryGetField), Ev(index);
    return reinterpret_cast<bool(__thiscall *)(void *, uint32_t, int32_t *)>(gPristine[4])(d, index, out);
}
bool __fastcall LogSetField(void *d, void *, uint32_t index, int32_t value)
{
    Ev(evSetField), Ev(index), Ev(uint32_t(value));
    return reinterpret_cast<bool(__thiscall *)(void *, uint32_t, int32_t)>(gPristine[6])(d, index, value);
}
void *__fastcall LogGetFieldAddress(void *d, void *, uint32_t index)
{
    Ev(evGetFieldAddress), Ev(index);
    return reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(gPristine[7])(d, index);
}
bool __fastcall LogIsSingleTile(void *d, void *)
{
    Ev(evIsSingleTile);
    return reinterpret_cast<bool(__thiscall *)(void *)>(gPristine[8])(d);
}
void *__fastcall LogDelete(void *d, void *, uint32_t flags)
{
    Ev(evDelete), Ev(flags);
    return d;
}

void *NewObject(difftest::Context &ctx, int side, Kind kind)
{
    if (kind == kAlone) {
        if (side) return new Def;
        void *const block = ::operator new(Def::kSize);
        std::memset(block, 0x5a, Def::kSize);
        return ctx.Original<void *(__thiscall *)(void *)>(0x41b380)(block);
    }
    void *out = nullptr;
    if (side) PDef::Create(1, &out);
    else ctx.Original<bool(__cdecl *)(uint32_t, void **)>(0x416180)(1, &out);
    return out;
}
void Dress(void *d, int side, Kind kind)
{
    gPristine = TableOf(kind, side, 0);
    std::memcpy(gCopy, gPristine, sizeof gCopy);
    gCopy[1] = reinterpret_cast<void *>(&LogAddRef);
    gCopy[3] = reinterpret_cast<void *>(&LogGetField);
    gCopy[4] = reinterpret_cast<void *>(&LogTryGetField);
    gCopy[6] = reinterpret_cast<void *>(&LogSetField);
    gCopy[7] = reinterpret_cast<void *>(&LogGetFieldAddress);
    gCopy[8] = reinterpret_cast<void *>(&LogIsSingleTile);
    gCopy[19] = reinterpret_cast<void *>(&LogDelete);
    shape::VTableAt(d, 0) = gCopy;
}
void FreeObject(void *d, int side, Kind kind)
{
    void *const *const table = TableOf(kind, side, 0);
    shape::VTableAt(d, 0) = const_cast<void **>(table);
    reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(table[19])(d, 1);
}

std::string Text(std::mt19937 &r)
{
    static const char *const texts[] = {"", "a", "Chair - Dining", "0123456789abcdef", "a longer name past the short buffer"};
    std::string s = texts[r() % std::size(texts)];
    if (r() % 4 == 0) s += char('A' + r() % 26);
    return s;
}
int16_t Word(std::mt19937 &r)
{
    static const int16_t words[] = {0, 1, -1, 2, 0x7fff, -0x8000, 0xff, 0x100, 0x1ff, -0x100, -0xff};
    return r() % 2 ? words[r() % std::size(words)] : int16_t(r());
}

// Seeded fields, name, count and key over what the constructor left (the wide pointers stay the constructor's).
void Lay(void *object, Kind kind, std::mt19937 &r)
{
    Def *const d = static_cast<Def *>(object);
    for (int16_t &w : d->mWordFields) w = Word(r);
    d->mName.mString = Text(r).c_str();
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u};
    d->mRefCount = r() % 3 ? refs[r() % std::size(refs)] : r();
    const cGZPersistResourceKey key{r(), r(), r(), r()};
    if (kind == kPersist) std::memcpy(At(object, 0x130), &key, sizeof key);
}

uint32_t Where(const void *p, const void *object, Kind kind)
{
    const auto *const c = static_cast<const char *>(p), *const start = static_cast<const char *>(object);
    return c >= start && c < start + (kind == kPersist ? PDef::kSize : Def::kSize) ? 0xa000 + uint32_t(c - start) : shape::P(p);
}
void AddText(Blob &b, const char *text)
{
    b.push_back(uint32_t(std::strlen(text)));
    for (; *text; ++text) b.push_back(uint8_t(*text));
}
void Capture(Blob &b, void *object, Kind kind, int side)
{
    const Def *const d = static_cast<const Def *>(object);
    for (unsigned f = 0; f < Faces(kind); ++f) {
        const void *const table = shape::VTableAt(object, kPersistFaces[f]);
        b.push_back(table == gCopy ? 2 : table == TableOf(kind, side, f));
    }
    for (int16_t w : d->mWordFields) b.push_back(uint16_t(w));
    for (int32_t *p : d->mWideFields) b.push_back(Where(p, object, kind));
    AddText(b, d->mName.ToChar());
    b.push_back(d->mRefCount);
    if (kind == kPersist)
        for (uint32_t offset = 0x130; offset < 0x140; offset += 4) b.push_back(shape::Word(object, offset));
}

bool SameBlob(difftest::Context &ctx, const Blob &a, const Blob &b, const char *what, uint32_t seed)
{
    ++ctx.cases;
    size_t at = 0;
    while (at < a.size() && at < b.size() && a[at] == b[at]) ++at;
    if (at == a.size() && at == b.size()) return true;
    ctx.Fail("%s seed %u differs at word %zu (original %x, replacement %x; sizes %zu/%zu)", what, seed, at,
        at < a.size() ? a[at] : 0xdeadbeef, at < b.size() ? b[at] : 0xdeadbeef, a.size(), b.size());
    return false;
}
void AddFrees(Blob &b, const difftest::FreeRecorder &rec)
{
    size_t sizes[8];
    const size_t n = rec.SortedSizes(sizes, std::size(sizes));
    b.push_back(uint32_t(rec.Count()));
    for (size_t i = 0; i < n; ++i) b.push_back(uint32_t(sizes[i]));
}

// An index on the boundaries: each word field's edge, the jump table's cases, the wide range's edges, and beyond.
uint32_t PickIndex(std::mt19937 &r)
{
    static const uint32_t planted[] = {0,    1,    2,    0xa,  0xb,  0xe,  0xf,  0x15, 0x16, 0x17, 0x18, 0x1d,
                                       0x1e, 0x34, 0x35, 0x40, 0x41, 0x46, 0x47, 0x48, 0x49, 0x5b, 0x5c, 0x5d,
                                       0x5e, 0x6b, 0x6c, 0x6d, 0xc8, 0xc9, 0xca, 0xd1, 0xd2, 0xd3, 0x100,
                                       0x7fffffffu, 0x80000000u, 0xffffffffu, 0xffffff37u};
    switch (r() % 4) {
    case 0: return r() % 0x6c;
    case 1: return 0xc9 + r() % 10;
    case 2: return r() % 3 ? r() % 0xe0 : r();
    default: return planted[r() % std::size(planted)];
    }
}
uint32_t PickIid(std::mt19937 &r)
{
    static const uint32_t iids[] = {0, 1, 2, Def::kInterfaceId, Def::kInterfaceId - 1, Def::kInterfaceId + 1,
                                    PDef::kPersistResourceIid, PDef::kPersistResourceIid - 1, PDef::kPersistResourceIid + 1,
                                    PDef::kSerializableIid, PDef::kSerializableIid - 1, PDef::kSerializableIid + 1, 0xffffffffu};
    return iids[r() % std::size(iids)];
}

// ---- the record's streams ----

// F(0) as a cIGZOStream: the slots Write uses.
uint32_t PutByte(Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 1; }
uint32_t PutBytes(Obj *, uint32_t *a)
{
    for (uint32_t i = 0; i < a[1] && i < 0x200; ++i) Ev(reinterpret_cast<const uint8_t *>(a[0])[i]);
    return a[1];
}
uint32_t PutString(Obj *, uint32_t *a)
{
    const std::string &text = reinterpret_cast<const cRZString *>(a[0])->mString;
    Ev(uint32_t(text.size()));
    for (const char c : text) Ev(uint8_t(c));
    return 1;
}
Obj &OutStream()
{
    Obj &s = F(0);
    s.Set(5, "x", 0, &PutByte);   // the low byte
    s.Set(8, "d", 1);
    s.Set(15, "x", 0, &PutString); // its text
    s.Set(17, "xd", 0, &PutBytes); // what is there
    return s;
}

// The name's bytes (ended inside the field, at its last byte, or not at all), the version, the fields.
void LayRecord(streamfx::InStream &s, std::mt19937 &r, int32_t version)
{
    static const unsigned lengths[] = {0, 1, 15, 16, 0x3e, 0x3f, 0x40};
    const unsigned length = r() % 3 ? lengths[r() % std::size(lengths)] : r() % 0x41;
    for (unsigned i = 0; i < Def::kRecordNameBytes; ++i)
        s.script.push_back(i < length ? 'a' + r() % 26 : i == length ? 0 : r() % 0x100);
    s.script.push_back(uint32_t(version));
    for (unsigned i = 0; i < 0xd4; ++i) s.script.push_back(r() % 0x100);
}
} // namespace

// 0x41b380: the fields 0, the wide pointers at their pairs, no name.
DIFF_TEST(EdithObjectDefinition_Constructor, 0x41b380)
{
    AllocatorScope allocator;
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        ctx.Mark(side ? "ours" : "original");
        void *const d = NewObject(ctx, side, kAlone);
        Capture(blobs[side], d, kAlone, side);
        for (uint32_t i = 0; i < Def::kWideFieldCount; ++i)
            if (reinterpret_cast<int16_t *>(static_cast<Def *>(d)->mWideFields[i]) != &static_cast<Def *>(d)->mWordFields[kPairFields[i]])
                ctx.Fail("side %d: wide field %u is not the pair at %x", side, i, kPairFields[i]);
        FreeObject(d, side, kAlone);
    }
    if (blobs[0][0] != 1) ctx.Fail("the original's table is not %x", Def::kOriginalVTable);
    SameBlob(ctx, blobs[0], blobs[1], "Constructor", 0);
}

// 0x416180: a new persist object asked for an interface; freed again when it has none.
DIFF_TEST(EdithObjectDefinition_PersistCreate, 0x416180)
{
    AllocatorScope allocator;
    uint64_t made = 0, refused = 0;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 29);
            const uint32_t iid = PickIid(r);
            void *out = reinterpret_cast<void *>(uintptr_t(0x5e5e5e5e));
            void **const slot = &out;
            difftest::FreeRecorder rec;
            const bool result = side ? PDef::Create(iid, slot) : ctx.Original<bool(__cdecl *)(uint32_t, void **)>(0x416180)(iid, slot);
            rec.Stop();
            Blob &b = blobs[side];
            b.push_back(result);
            AddFrees(b, rec);
            if (!side) ++(result ? made : refused);
            if (!result) {
                b.push_back(shape::P(out));
                continue;
            }
            const uint32_t face = iid == PDef::kPersistResourceIid ? 0x128 : iid == PDef::kSerializableIid ? 0x12c : 0;
            void *const d = static_cast<char *>(out) - face;
            Capture(b, d, kPersist, side);
            for (unsigned f = 0; f < 3; ++f)
                if (shape::VTableAt(d, kPersistFaces[f]) != TableOf(kPersist, side, f)) return ctx.Fail("face %u has another table", f);
            FreeObject(d, side, kPersist);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "PersistCreate", seed)) return;
    }
    fuzz::RequireOccurred(ctx, "an object was made", made, 50);
    fuzz::RequireOccurred(ctx, "an interface was refused", refused, 50);
}

// 0x41b510 (the destructor 0x41b4a0) and 0x4160e0, slot 19: the name and the block freed.
static void TestDestructor(difftest::Context &ctx, Kind kind)
{
    AllocatorScope allocator;
    for (const uint32_t seed : fuzz::Seeds(200)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 31);
            void *const d = NewObject(ctx, side, kind);
            Lay(d, kind, r);
            const uint32_t pick = r() % 4; // no bit, bit 0 alone, or any others beside it
            const uint32_t flags = pick < 2 ? pick : (r() & ~5u) | (pick & 1);
            difftest::FreeRecorder rec;
            void *const result = reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(TableOf(kind, side, 0)[19])(d, flags);
            rec.Stop();
            Blob &b = blobs[side];
            b = {result == d, rec.Freed(d)};
            AddFrees(b, rec);
            if (!rec.Freed(d)) ::operator delete(d);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}
DIFF_TEST(EdithObjectDefinition_DeletingDestructor, 0x41b510) { TestDestructor(ctx, kAlone); }
DIFF_TEST(EdithObjectDefinition_PersistDeletingDestructor, 0x4160e0) { TestDestructor(ctx, kPersist); }

// Slots 0-15 and 18 of 0xdc3b30, each on a seeded object.
DIFF_TEST(EdithObjectDefinition_Slots, 0x41b670)
{
    AllocatorScope allocator;
    for (unsigned slot = 0; slot < kDefinitionSlots; ++slot) {
        const uint32_t rva = kDefinitionRvas[slot];
        if (TableOf(kAlone, 0, 0)[slot] != GameAddress<void>(rva)) ctx.Fail("slot %u does not hold %x", slot, rva);
        if (slot >= 3 && slot < 16 && TableOf(kPersist, 0, 0)[slot] != GameAddress<void>(rva)) ctx.Fail("persist slot %u differs", slot);
    }
    static const unsigned slots[] = {0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 18};
    gEv.reserve(256);
    for (const uint32_t seed : fuzz::Seeds(400 * std::size(slots))) {
        const unsigned slot = slots[seed % std::size(slots)];
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 17);
            void *const d = NewObject(ctx, side, kAlone);
            Lay(d, kAlone, r);
            Dress(d, side, kAlone);
            void *const fn = TableOf(kAlone, side, 0)[slot];
            const uint32_t index = PickIndex(r);
            const uint32_t iid = PickIid(r);
            const int32_t value = r() % 3 ? int32_t(r()) : Word(r);
            const int32_t high = r() % 2 ? Word(r) : int32_t(r()), low = r() % 2 ? Word(r) : int32_t(r());
            cRZString other;
            other.mString = Text(r).c_str();
            void *out = reinterpret_cast<void *>(0x5e5e5e5e);
            int32_t outA = 0x5e5e5e5e, outB = 0x5f5f5f5f;
            gEv.clear();
            Blob &b = blobs[side];
            uint32_t res = 0;
            difftest::FreeRecorder rec;
            switch (slot) {
            case 0: res = reinterpret_cast<bool(__thiscall *)(void *, uint32_t, void **)>(fn)(d, iid, &out); break;
            case 1:
            case 2:
            case 18: res = reinterpret_cast<uint32_t(__thiscall *)(void *)>(fn)(d); break;
            case 3:
            case 5: res = reinterpret_cast<int32_t(__thiscall *)(void *, uint32_t)>(fn)(d, index); break;
            case 4: res = reinterpret_cast<bool(__thiscall *)(void *, uint32_t, int32_t *)>(fn)(d, index, &outA); break;
            case 6: res = reinterpret_cast<bool(__thiscall *)(void *, uint32_t, int32_t)>(fn)(d, index, value); break;
            case 7: res = Where(reinterpret_cast<void *(__thiscall *)(void *, uint32_t)>(fn)(d, index), d, kAlone); break;
            case 10: reinterpret_cast<void(__thiscall *)(void *, int32_t *, int32_t *)>(fn)(d, &outA, &outB); break;
            case 11: res = reinterpret_cast<int32_t(__thiscall *)(void *, int32_t, int32_t)>(fn)(d, high, low); break;
            case 14: res = reinterpret_cast<bool(__thiscall *)(void *, cRZString *)>(fn)(d, &other); break;
            case 15: reinterpret_cast<void(__thiscall *)(void *, const cRZString *)>(fn)(d, &other); break;
            default: res = reinterpret_cast<bool(__thiscall *)(void *)>(fn)(d); break;
            }
            rec.Stop();
            b.insert(b.end(), {res, Where(out, d, kAlone), uint32_t(outA), uint32_t(outB)});
            AddText(b, other.ToChar());
            Capture(b, d, kAlone, side);
            AddFrees(b, rec);
            b.insert(b.end(), gEv.begin(), gEv.end());
            FreeObject(d, side, kAlone);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Slots", seed)) return;
    }
}

// 0x41b970 (slot 16), and through the persist object's faces 0x4165b0 (+0) and 0x4165b5 (+0x12c slot 3).
DIFF_TEST(EdithObjectDefinition_Write, 0x41b970)
{
    AllocatorScope allocator;
    for (const uint32_t seed : fuzz::Seeds(600)) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 37);
            const Kind kind = seed % 3 ? kPersist : kAlone;
            const unsigned face = seed % 3 == 2 ? 2 : 0;
            ResetAll();
            void *const d = NewObject(ctx, side, kind);
            Lay(d, kind, r);
            // Names about the record's 0x40 bytes.
            if (r() % 2) static_cast<Def *>(d)->mName.mString = std::string(0x3e + r() % 5, 'n').c_str();
            Dress(d, side, kind);
            gEv.clear();
            Blob &b = blobs[side];
            void *const fn = TableOf(kind, side, face)[face ? 3 : 16];
            b.push_back(reinterpret_cast<bool(__thiscall *)(void *, void *)>(fn)(At(d, kPersistFaces[face]), &OutStream()));
            Capture(b, d, kind, side);
            b.insert(b.end(), gEv.begin(), gEv.end());
            FreeObject(d, side, kind);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Write", seed)) return;
    }
}

// 0x41b790 (slot 17), and through the persist object's faces 0x416500 (+0) and 0x416505 (+0x12c slot 4).
DIFF_TEST(EdithObjectDefinition_Read, 0x41b790)
{
    AllocatorScope allocator;
    static const int32_t versions[] = {0x88, 0x89, 0x8a, 0x8b, 0x8c, 0x8d, 0x87, 0x8e, 0, -1, INT32_MIN, INT32_MAX, 0x18d};
    for (const uint32_t seed : fuzz::Seeds(100 * std::size(versions))) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 41);
            const Kind kind = r() % 3 ? kPersist : kAlone;
            const unsigned face = kind == kPersist && r() % 2 ? 2 : 0;
            void *const d = NewObject(ctx, side, kind);
            Lay(d, kind, r);
            Dress(d, side, kind);
            streamfx::InStream stream;
            LayRecord(stream, r, versions[seed % std::size(versions)]);
            gEv.clear();
            Blob &b = blobs[side];
            void *const fn = TableOf(kind, side, face)[face ? 4 : 17];
            b.push_back(
                reinterpret_cast<bool(__thiscall *)(void *, ifaces::cIGZIStream *)>(fn)(At(d, kPersistFaces[face]), &stream));
            Capture(b, d, kind, side);
            b.insert(b.end(), gEv.begin(), gEv.end());
            b.insert(b.end(), stream.log.begin(), stream.log.end());
            FreeObject(d, side, kind);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "Read", seed)) return;
    }
}

// The persist object's own slots: QueryInterface, AddRef, Release and GetRefCount on each face that has them (0x4164a0,
// 0x416150, 0x416510, 0x416290 and their adjusted entries), the key's accessors and the class id.
DIFF_TEST(EdithObjectDefinition_PersistQueryInterface, 0x4164a0)
{
    AllocatorScope allocator;
    CheckSlots(ctx, kPersist, 1,
               {0x4164e3, 0x416155, 0x416515, 0x1ebbd0, 0x1eec50, 0x46390, 0x145770, 0x149cf0, 0x1eefc0, 0x1eeb70, 0x1eec40, 0x416295});
    CheckSlots(ctx, kPersist, 2, {0x4164ee, 0x416160, 0x416520, 0x4165b5, 0x416505, 0x416280});
    if (TableOf(kPersist, 0, 0)[0] != GameAddress<void>(0x4164a0)) ctx.Fail("0xdc2d00 slot 0 does not hold 0x4164a0");
    struct Slot {
        unsigned face, slot;
    };
    static const Slot slots[] = {{0, 0}, {0, 0}, {1, 0}, {2, 0}, {0, 1}, {1, 1}, {2, 1}, {0, 2}, {1, 2}, {2, 2},  {0, 18},
                                 {1, 3}, {1, 4}, {1, 5}, {1, 6}, {1, 7}, {1, 8}, {1, 9}, {1, 10}, {1, 11}, {2, 5}};
    gEv.reserve(256);
    for (const uint32_t seed : fuzz::Seeds(100 * std::size(slots))) {
        const Slot s = slots[seed % std::size(slots)];
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            ctx.Mark(side ? "ours" : "original");
            std::mt19937 r(seed * 2654435761u + 23);
            void *const d = NewObject(ctx, side, kPersist);
            Lay(d, kPersist, r);
            Dress(d, side, kPersist);
            void *const fn = TableOf(kPersist, side, s.face)[s.slot];
            void *const self = At(d, kPersistFaces[s.face]);
            const uint32_t iid = r() % 5 ? PickIid(r) : r(), value = r();
            cGZPersistResourceKey key{r(), r(), r(), r()};
            void *out = reinterpret_cast<void *>(0x5e5e5e5e);
            gEv.clear();
            Blob &b = blobs[side];
            uint32_t res = 0;
            difftest::FreeRecorder rec;
            if (s.slot == 0) {
                res = reinterpret_cast<bool(__thiscall *)(void *, uint32_t, void **)>(fn)(self, iid, &out);
            } else if (s.face == 1 && s.slot == 3) {
                cGZPersistResourceKey got{0x11111111, 0x22222222, 0x33333333, 0x44444444};
                void *const answer = reinterpret_cast<void *(__thiscall *)(void *, cGZPersistResourceKey *)>(fn)(self, &got);
                b.insert(b.end(), {uint32_t(answer == &got), got.type, got.group, got.instance, got.resource});
            } else if (s.face == 1 && s.slot == 4) {
                res = reinterpret_cast<bool(__thiscall *)(void *, const cGZPersistResourceKey *)>(fn)(self, &key);
            } else if (s.face == 1 && s.slot >= 8 && s.slot <= 10) {
                res = reinterpret_cast<bool(__thiscall *)(void *, uint32_t)>(fn)(self, value);
            } else {
                res = reinterpret_cast<uint32_t(__thiscall *)(void *)>(fn)(self);
            }
            rec.Stop();
            b.insert(b.end(), {res, Where(out, d, kPersist)});
            Capture(b, d, kPersist, side);
            AddFrees(b, rec);
            b.insert(b.end(), gEv.begin(), gEv.end());
            FreeObject(d, side, kPersist);
        }
        if (!SameBlob(ctx, blobs[0], blobs[1], "PersistSlots", seed)) return;
    }
}
