// Differential tests for cTSTreeConstants (src/ts/cTSTreeConstants.h) and the cTSTreeConstant it keeps
// (src/ts/cTSTreeConstant.h): Create, the deleting destructors and every slot of the three vtables, each through the side's own
// table (tests/ts_resource_faces.h). The constants of a table are the side's own (made by its AddConstant), then laid from
// a seed; half the cases dress them too, so the calls a table makes on them are compared.
//
// Fakes (tests/ts_services_fixture.h): the streams, the persist system, the resource cache behind the cell 0x10cc290 with its
// 'BCON', both resource managers, the object file and its record. Compared: the results, the out words, the whole object (count,
// key, file, instance, flag, name, constants and sorted list by identity), every call on the fakes with the keys, texts and
// numbers they were given, the values written into the record, the metadata variant, the calls an object makes to itself, the
// fakes' reference counts, the heap blocks freed
// and left, and the capacity of the sorted list, whose storage is the game's allocator service's (svcfx::AllocatorScope).
//
// Results are compared at the width of their type (a bool in al).
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// - 0x44c3c0 (Create): allocation failure is not injected, so its null return (0x44c3f4) is not compared.
// - 0x44bfd0 (AddConstant): allocation failure is not injected (0x44c060 goes on with a null constant and writes through it).
// - 0x44caa0 (cTSTreeConstants::Read): the stream's reads always succeed: after a failed one the original goes on with
//   uninitialised locals (the version at 0x44cafe, the count at 0x44cb30), where ours has zeros.
// - 0x44c970 (cTSTreeConstant::Read): the same (the first word at 0x44c9b4, the range byte at 0x44ca52).
// - 0x44cd40 (SaveTo): the file is never null: 0x44cd9b calls through it unchecked.
// - 0x44bf30, 0x44be70 (the deleting destructors): the fields of an object destroyed but not freed are not compared; their
//   callers, the Releases, pass 1 and free it (0x44bfa0 and 0x44bef9 test the flag).
#include "ts_resource_faces.h"

#include "rz/cIGZVariant.h"
#include "rz/cRZVariant.h"
#include "ts/cTSTreeConstants.h"

namespace {
using namespace resfx;
using svcfx::F;
using Table = cTSTreeConstants;
using Constant = cTSTreeConstant;

struct Faces {
    Face<0x10> table{Table::kVTable, {2, 0, 0, 1, 1, 0, 1, 1, 1, 1, 2, 0, 2, 0, 0, 0, 0, 1, 1, 2, 0, 0, 1, 0, 1}};
    Face<0x14> persist{Table::kPersistVTable, {2, 0, 0, 1, 1, 0, 0, 0, 1, 1, 1, 0}};
    Face<0x18> constant{Constant::kVTable, {2, 0, 0, 1, 1, 0, 0, 0, 0, 0, 0, 1, 1, 0, 1, 2, 2, 1, 1, 1}};
};
const Faces &TheFaces()
{
    static Faces f;
    if (!f.table.OursTable()) {
        Table *probe = Table::Create();
        f.persist.SetOurs(shape::VTableAt(probe, 4));
        probe->AddConstant();
        f.constant.SetOurs(shape::VTableAt(probe->GetConstant(0), 0));
        f.table.SetOurs(shape::VTableAt(probe, 0));
        delete probe;
    }
    return f;
}
const vtpair::Entry kTreePairs[] = {
    {"cTSTreeConstants", Table::kVTable, [] { return static_cast<const void *>(TheFaces().table.OursTable()); }},
    {"cTSTreeConstants+4", Table::kPersistVTable, [] { return static_cast<const void *>(TheFaces().persist.OursTable()); }},
    {"cTSTreeConstant", Constant::kVTable, [] { return static_cast<const void *>(TheFaces().constant.OursTable()); }},
};
REGISTER_VT_PAIRS(kTreePairs);

enum : unsigned { kIn, kOut, kRecord, kPersist, kManager, kCachedManager, kCache, kValues, kFile, kOldFile };
constexpr uint32_t kTagTable = 0x71000000, kTagOther = 0x72000000;

// ---- the fakes ----

struct Script {
    std::mt19937 stream;
    uint32_t version;
    int32_t count;
    unsigned words; // GetUint32 calls so far (of a table's Read)
    bool tableHeader;
    bool hasRecordInterface, hasValues, hasRecord, canCreateRecord;
    std::string valuesName;
    uint32_t valueSalt;
    cIGZVariant *metadata;
    uint16_t data[200];
};
Script gScript;

void HandOut(uint32_t out, unsigned fake)
{
    *OutArg<void *>(out) = &F(fake);
    ++F(fake).refs;
}
uint32_t Bool(bool value) { return 0xabcd00u | uint32_t(value); } // the rest of eax is not the caller's to read
void EvKey(uint32_t key)
{
    for (unsigned i = 0; i < 4; ++i) Ev(PtrArg<uint32_t>(key)[i]);
}
uint32_t LogKey(svcfx::Obj *, uint32_t *a) { return EvKey(a[0]), 1; }
uint32_t LogText(svcfx::Obj *, uint32_t *a) { return EvText(PtrArg<cIGZString>(a[0])), 1; }
uint32_t LogByte(svcfx::Obj *, uint32_t *a) { return Ev(a[0] & 0xff), 1; }
uint32_t LogHalf(svcfx::Obj *, uint32_t *a) { return Ev(a[0] & 0xffff), 1; }
uint32_t TakeMetadata(svcfx::Obj *, uint32_t *a)
{
    gScript.metadata = OutArg<cIGZVariant>(a[0]);
    Ev(gScript.metadata->GetType());
    Ev(*gScript.metadata->AsUint32Ref());
    return 0;
}
uint32_t GiveMetadata(svcfx::Obj *, uint32_t *) { return shape::P(gScript.metadata); }
uint32_t ReadByte(svcfx::Obj *, uint32_t *a)
{
    static const uint8_t bytes[] = {0, 1, 2, 0x80};
    *OutArg<uint8_t>(a[0]) = bytes[gScript.stream() % 4];
    return 1;
}
uint32_t ReadHalf(svcfx::Obj *, uint32_t *a) { return *OutArg<uint16_t>(a[0]) = uint16_t(gScript.stream()), 1; }
uint32_t ReadWord(svcfx::Obj *, uint32_t *a)
{
    const uint32_t word = gScript.stream() % 3 ? gScript.stream() % 3 : gScript.stream();
    *OutArg<uint32_t>(a[0]) = gScript.tableHeader && gScript.words == 1 ? gScript.version : word;
    ++gScript.words;
    return 1;
}
uint32_t ReadCount(svcfx::Obj *, uint32_t *a) { return *OutArg<int32_t>(a[0]) = gScript.count, 1; }
uint32_t ReadText(svcfx::Obj *, uint32_t *a)
{
    EvText(PtrArg<cIGZString>(a[0]));
    OutArg<cIGZString>(a[0])->FromChar(Text(gScript.stream, 30).c_str());
    return 1;
}
uint32_t AskStream(svcfx::Obj *, uint32_t *a)
{
    if (gScript.hasRecordInterface) HandOut(a[1], kRecord);
    return Bool(gScript.hasRecordInterface);
}
uint32_t FindValues(svcfx::Obj *, uint32_t *a)
{
    EvKey(a[0]);
    if (gScript.hasValues) HandOut(a[2], kValues);
    return Bool(gScript.hasValues);
}
uint32_t ValuesName(svcfx::Obj *, uint32_t *a) { return OutArg<cIGZString>(a[0])->FromChar(gScript.valuesName.c_str()), 1; }
uint32_t ValuesConstant(svcfx::Obj *, uint32_t *a) { return a[0] * 2654435761u ^ gScript.valueSalt; }
uint32_t OpenRecord(svcfx::Obj *, uint32_t *a)
{
    if (gScript.hasRecord) HandOut(a[2], kRecord);
    return Bool(gScript.hasRecord);
}
uint32_t CreateRecord(svcfx::Obj *, uint32_t *a)
{
    if (gScript.canCreateRecord) HandOut(a[1], kRecord);
    return Bool(gScript.canCreateRecord);
}
uint32_t gAddResult;
uint32_t AddRecord(svcfx::Obj *, uint32_t *a) { return EvText(PtrArg<cIGZString>(a[3])), gAddResult; }

uint32_t Status(std::mt19937 &r) { return r() % 3 ? 0 : r() % 2 ? 0xffffffffu : r(); }

void SetUp(std::mt19937 &r)
{
    static const uint32_t versions[] = {0, 1, 2, 0x3e, 0x3f, 0x40, 0x55, 0xffffffffu};
    svcfx::ResetAll();
    gScript.stream.seed(r());
    gScript.version = r() % 2 ? 0x55 : versions[r() % std::size(versions)];
    gScript.count = r() % 5 == 0 ? -int32_t(r() % 3) : int32_t(r() % 20);
    gScript.words = 0;
    gScript.tableHeader = true;
    gScript.hasRecordInterface = r() % 4 != 0;
    gScript.hasValues = r() % 4 != 0;
    gScript.hasRecord = r() % 2;
    gScript.canCreateRecord = r() % 4 != 0;
    gScript.valuesName = Text(r, 40);
    gScript.valueSalt = r();
    gScript.metadata = nullptr;
    std::memset(gScript.data, 0x5a, sizeof gScript.data);
    gAddResult = Status(r);

    const uint32_t error = 0xabcd00u | (r() % 3 ? 0 : r() % 2 ? 1 : 0x80);
    F(kOut).Set(5, "x", 0, &LogByte); // the numbers at their width: the callers push whole registers
    F(kOut).Set(6, "x", 0, &LogHalf);
    F(kOut).Set(9, "d", 1);
    F(kOut).Set(15, "x", 0, &LogText); // a string by its text
    F(kOut).Set(18, "", error);
    F(kOut).Set(19, "x", 0, &TakeMetadata); // the variant by its value
    F(kIn).Set(0, "dp", 0, &AskStream);
    F(kIn).Set(5, "p", 0, &ReadByte);
    F(kIn).Set(6, "x", 0, &ReadHalf); // the fields read into show in the object
    F(kIn).Set(8, "p", 0, &ReadCount);
    F(kIn).Set(9, "p", 0, &ReadWord);
    F(kIn).Set(15, "x", 0, &ReadText);
    F(kIn).Set(18, "", error);
    F(kIn).Set(19, "x", 0, &TakeMetadata);
    F(kIn).Set(20, "", 0u, &GiveMetadata);
    F(kRecord).Set(9, "", gScript.data);
    F(kRecord).Set(14, "d");
    F(kRecord).Set(20, "x", 0, &ReadText);
    F(kPersist).Set(3, "", &F(kManager));
    F(kPersist).Set(70, "dp", 0, &CreateRecord);
    F(kPersist).Set(72, "ppd", Status(r));
    F(kPersist).Set(73, "ppdd", Status(r));
    F(kManager).Set(10, "p", 0, &LogKey);
    F(kCachedManager).Set(10, "p", 0, &LogKey);
    F(kCache).Set(72, "pdp", 0, &FindValues);
    F(kValues).Set(7, "", 0xabcd00u | (r() % 2 ? 1 : 0));
    F(kValues).Set(11, "d", 0, &ValuesConstant);
    F(kValues).Set(13, "p", 0, &ValuesName);
    F(kFile).Set(11, "", r());
    F(kFile).Set(19, "ddp", 0, &OpenRecord);
    F(kFile).Set(27, "pddxd", 0, &AddRecord); // the name by its text
    F(kFile).Set(28, "p", Status(r));
    F(kOldFile) = F(kFile);
    F(kOldFile).vt = F(kOldFile).table;
    F(kOldFile).id = 200 + kOldFile;
}
void FreeMetadata()
{
    if (!gScript.metadata) return;
    gScript.metadata->AddRef();
    gScript.metadata->Release();
    gScript.metadata = nullptr;
}
void PlugIn(svcfx::Globals &globals)
{
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    globals.Set(0x10cc290, &F(kCache));
    globals.Set(0x10cc2d8, &F(kCachedManager));
}

// ---- the objects ----

Table *New(difftest::Context &ctx, int side)
{
    return side ? Table::Create() : ctx.Original<Table *(__cdecl *)()>(0x44c3c0)();
}
void Free(Table *t)
{
    shape::VTableAt(t, 0) = const_cast<void **>(TheFaces().table.OursTable());
    shape::VTableAt(t, 4) = const_cast<void **>(TheFaces().persist.OursTable());
    delete t;
}
void LayConstant(Constant &c, std::mt19937 &r)
{
    c.mIndex = r() % 4 ? c.mIndex : int32_t(r());
    c.mInUse = r() % 3 ? 1 : r() % 2 ? 0 : r();
    c.mOrder = r() % 8 ? int32_t(r() % 12) - 1 : int32_t(r() | 1u) / 2;
    c.mHasRange = r() % 2;
    c.mRangeLow = int16_t(r());
    c.mRangeHigh = int16_t(r());
    c.mValue = int16_t(r());
    c.mName.mString = Text(r, 40);
    c.mDescription.mString = Text(r, 40);
}
void AddConstants(Table *t, int side, unsigned count)
{
    for (unsigned i = 0; i < count; ++i) Slot<int32_t(__thiscall *)(Table *)>(TheFaces().table.Table(side), 16)(t);
}
void Lay(Table *t, int side, std::mt19937 &r, unsigned most = 12)
{
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu, 0x80000000u};
    AddConstants(t, side, r() % 4 == 0 ? 0 : r() % (most + 1));
    for (auto &c : t->mConstants) LayConstant(*c.Get(), r);
    if (r() % 3 == 0)
        for (auto &c : t->mConstants)
            if (r() % 2) t->mSorted.push_back(cRZAutoRefCount<cITSTreeConstant>(c.Get()));
    t->mRefCount = refs[r() % 6];
    t->mKey = {r(), r(), r(), r()};
    if (r() % 3) t->mFile = reinterpret_cast<cITSObjectFileRef *>(&F(r() % 2 ? kFile : kOldFile));
    t->mInstance = uint16_t(r());
    t->mFlag = r() % 2 ? uint8_t(r()) : 0;
    t->mName->mString = Text(r, 40);
}
void Dress(Table *t, int side)
{
    TheFaces().table.Dress(t, 0, side);
    TheFaces().persist.Dress(t, 4, side);
}
void DressConstants(Table *t, int side)
{
    for (auto &c : t->mConstants) TheFaces().constant.Dress(c.Get(), 0, side);
}

void Capture(Blob &b, const Constant &c)
{
    b.insert(b.end(), {TheFaces().constant.Code(shape::Word(&c, 0)), c.mRefCount, uint32_t(c.mIndex), c.mInUse, uint32_t(c.mOrder),
                       *reinterpret_cast<const uint8_t *>(&c.mHasRange), uint16_t(c.mRangeLow), uint16_t(c.mRangeHigh), uint16_t(c.mValue)});
    AddString(b, c.mName);
    AddString(b, c.mDescription);
}
uint32_t IndexOf(const Table *t, const void *constant)
{
    for (size_t i = 0; i < t->mConstants.size(); ++i)
        if (t->mConstants[i].Get() == constant) return uint32_t(i);
    return constant ? 0xbadbad : 0xffffffffu;
}
void Capture(Blob &b, const Table *t)
{
    b.insert(b.end(), {TheFaces().table.Code(shape::Word(t, 0)), TheFaces().persist.Code(shape::Word(t, 4)), t->mRefCount, t->mKey.type,
                       t->mKey.group, t->mKey.instance, t->mKey.resource, svcfx::Norm(shape::P(t->mFile.Get())), t->mInstance, t->mFlag});
    AddString(b, *t->mName.Get());
    b.push_back(uint32_t(t->mConstants.size()));
    for (const auto &c : t->mConstants) Capture(b, *c.Get());
    b.push_back(uint32_t(t->mSorted.size()));
    b.push_back(uint32_t(t->mSorted.capacity()));
    for (const auto &c : t->mSorted) b.push_back(IndexOf(t, c.Get()));
}
// What the fakes saw and hold, at the end of a side.
void CaptureWorld(Blob &b)
{
    svcfx::CaptureFakes(b);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (uint16_t half : gScript.data) b.push_back(half);
    FreeMetadata();
}

int32_t PickIndex(std::mt19937 &r, const Table *t)
{
    const auto count = int32_t(t->mConstants.size());
    switch (r() % 6) {
    case 0: return r() % 2 ? -1 : int32_t(0x80000000u);
    case 1: return count;
    case 2: return count - 1;
    default: return count ? int32_t(r() % count) : 0;
    }
}
} // namespace

DIFF_TEST(TSTreeConstants_Create, 0x44c3c0)
{
    svcfx::AllocatorScope service;
    TheFaces(); // learnt before any recorder runs
    Blob blobs[2];
    svcfx::ResetAll();
    for (int side = 0; side < 2; ++side) {
        DirtyHeap(Table::kSize);
        HeapWatch heap;
        Table *t = New(ctx, side);
        heap.Stop();
        Blob &b = blobs[side];
        heap.Add(b);
        if (t) Capture(b, t), Free(t);
    }
    Same(ctx, blobs[0], blobs[1], "Create", 0);
    ++ctx.cases;
    if (blobs[0].size() < 10) ctx.Fail("nothing was created");
}

// Slot 24 (0x44bf30): the constants, the sorted list, the name and the file let go, the block freed by bit 0.
DIFF_TEST(TSTreeConstants_DeletingDestructor, 0x44bf30)
{
    svcfx::AllocatorScope service; // the sorted list's
    svcfx::gEv.reserve(1 << 16);
    TheFaces().table.Expect(ctx, 24, 0x44bf30);
    for (uint32_t seed = 0; seed < 200; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r = Rng(seed, 3);
            SetUp(r);
            Table *t = New(ctx, side);
            Lay(t, side, r);
            cRZAutoRefCount<Constant> held(t->mConstants.empty() ? nullptr : t->mConstants.back().Get()); // outlives the table
            if (seed & 2) DressConstants(t, side);
            const uint32_t flags = seed & 1;
            svcfx::gEv.clear();
            HeapWatch heap;
            void *res = Slot<void *(__thiscall *)(void *, uint32_t)>(TheFaces().table.Table(side), 24)(t, flags);
            heap.Stop();
            Blob &b = blobs[side];
            b.push_back(res == t);
            b.push_back(heap.frees.Freed(t));
            heap.Add(b);
            if (held) Capture(b, *held.Get());
            CaptureWorld(b);
            if (!flags) ::operator delete(t);
        }
        if (!Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

DIFF_TEST(TSTreeConstants_Slots, 0x44bfd0)
{
    const uint32_t rvas[] = {0x44c910, 0x145260, 0x44cc80, 0x44d0d0, 0x44caa0, 0x44c510, 0x44c2d0, 0x44c1d0,
                             0x44c550, 0x44cfd0, 0x44c6d0, 0x44cf80, 0x44cd40, 0x147d00, 0x41c600, 0x44c3b0,
                             0x44bfd0, 0x44cca0, 0x44c570, 0x44d010, 0x44c5d0, 0x44c530, 0x44cfc0, 0x1c04e0};
    static const uint32_t iids[] = {0, 1, 2, Table::kIid, Table::kIid - 1, Table::kPersistIid, Table::kPersistIid + 1};
    svcfx::gEv.reserve(1 << 16);
    svcfx::gRanges.reserve(64);
    svcfx::AllocatorScope service;
    svcfx::Globals globals;
    PlugIn(globals);
    const Face<0x10> &face = TheFaces().table;
    unsigned loaded = 0, saved = 0, longSorts = 0;
    for (unsigned slot = 0; slot < std::size(rvas); ++slot) {
        face.Expect(ctx, slot, rvas[slot]);
        const uint32_t cases = slot == 1 || slot == 5 || slot == 21 || slot == 22 || slot == 23 || (slot >= 13 && slot <= 15) ? 40 : 300;
        for (uint32_t k = 0; k < cases; ++k) {
            const uint32_t seed = slot * 1000 + k;
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r = Rng(seed, 11);
                SetUp(r);
                Table *t = New(ctx, side), *other = nullptr;
                Lay(t, side, r, slot == 20 ? 70 : 12);
                if (slot == 20 && k % 4) t->mSorted.clear();
                if (slot == 6 || slot == 7) Lay(other = New(ctx, side), side, r);
                Dress(t, side);
                if (other) Dress(other, side);
                if (k & 1) {
                    DressConstants(t, side);
                    if (other) DressConstants(other, side);
                }
                svcfx::AddRange(t, Table::kSize, kTagTable);
                if (other) svcfx::AddRange(other, Table::kSize, kTagOther);
                const uint32_t iid = iids[r() % std::size(iids)], instance = r();
                const int32_t first = PickIndex(r, t), second = PickIndex(r, t);
                auto *const file = reinterpret_cast<cITSObjectFileRef *>(r() % 8 || slot == 12 ? &F(kFile) : nullptr);
                cRZString text(Text(r, 40));
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                void *const *table = face.Table(side);
                uint32_t res = 0;
                svcfx::gEv.clear();
                HeapWatch heap;
                switch (slot) {
                case 0: res = Slot<bool(__thiscall *)(Table *, uint32_t, void **)>(table, 0)(t, iid, &out); break;
                case 3: res = Slot<bool(__thiscall *)(Table *, void *)>(table, 3)(t, &F(kOut)); break;
                case 4: res = Slot<bool(__thiscall *)(Table *, void *)>(table, 4)(t, &F(kIn)); break;
                case 6:
                case 7: Slot<void(__thiscall *)(Table *, cITSTreeConstants *)>(table, slot)(t, other); break;
                case 8:
                case 9: Slot<void(__thiscall *)(Table *, cIGZString *)>(table, slot)(t, &text); break;
                case 10:
                case 12: res = uint32_t(Slot<int32_t(__thiscall *)(Table *, cITSObjectFileRef *, uint32_t)>(table, slot)(t, file, instance)); break;
                case 13: res = svcfx::Norm(Slot<uint32_t(__thiscall *)(Table *)>(table, 13)(t)); break;
                case 14: res = Slot<uint16_t(__thiscall *)(Table *)>(table, 14)(t); break;
                case 17: Slot<void(__thiscall *)(Table *, int32_t)>(table, 17)(t, first); break;
                case 18: res = IndexOf(t, Slot<void *(__thiscall *)(Table *, int32_t)>(table, 18)(t, first)); break;
                case 19: Slot<void(__thiscall *)(Table *, int32_t, int32_t)>(table, 19)(t, first, second); break;
                case 20: res = Slot<const void *(__thiscall *)(Table *)>(table, 20)(t) == &t->mSorted; break;
                case 21: res = Slot<uint8_t(__thiscall *)(Table *)>(table, 21)(t); break;
                case 22: Slot<void(__thiscall *)(Table *, uint32_t)>(table, 22)(t, instance); break;
                case 23: res = Where(Slot<void *(__thiscall *)(Table *)>(table, 23)(t), t, Table::kSize); break;
                default: res = Slot<uint32_t(__thiscall *)(Table *)>(table, slot)(t); break; // 1, 2, 5, 11, 15, 16
                }
                heap.Stop();
                const bool freed = heap.frees.Freed(t);
                Blob &b = blobs[side];
                b.push_back(res);
                b.push_back(freed);
                b.push_back(Where(out, t, Table::kSize));
                heap.Add(b);
                AddString(b, text);
                if (!freed) Capture(b, t);
                if (other) Capture(b, other);
                if (side == 0) {
                    loaded += slot == 10 && file && res == 0 && gScript.hasValues && !t->mConstants.empty();
                    saved += slot == 12 && res == 0 && gScript.data[0] != 0x5a5a;
                    longSorts += slot == 20 && t->mSorted.size() > 32; // past std::sort's insertion sort
                }
                CaptureWorld(b);
                if (!freed) Free(t);
                if (other) Free(other);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Slots", seed)) return;
        }
    }
    ctx.cases += 3;
    if (!loaded || !saved || !longSorts) ctx.Fail("loaded %u, saved %u, long sorts %u", loaded, saved, longSorts);
}

// The +4 face (cIGZPersistResource), with `this` the +4 address.
DIFF_TEST(TSTreeConstants_PersistSlots, 0x44c959)
{
    const uint32_t rvas[] = {0x44c959, 0x1448e9, 0x44cc97, 0x1ebbd0, 0x1eec50, 0x46390,
                             0x145770, 0x149cf0, 0x1eefc0, 0x1eeb70, 0x1eec40, 0x147a30};
    svcfx::AllocatorScope service;
    svcfx::gEv.reserve(1 << 16);
    const Face<0x14> &face = TheFaces().persist;
    for (unsigned slot = 0; slot < std::size(rvas); ++slot) {
        face.Expect(ctx, slot, rvas[slot]);
        for (uint32_t k = 0; k < 80; ++k) {
            const uint32_t seed = slot * 1000 + k;
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r = Rng(seed, 17);
                SetUp(r);
                Table *t = New(ctx, side);
                Lay(t, side, r);
                Dress(t, side);
                auto *const self = reinterpret_cast<char *>(t) + 4;
                const uint32_t iid = r() % 3 ? (r() % 2 ? 1u : Table::kPersistIid) : r() % 2 ? Table::kIid : r();
                const uint32_t value = r();
                const cGZPersistResourceKey key{r(), r(), r(), r()};
                cGZPersistResourceKey got{1, 2, 3, 4};
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                void *const *table = face.Table(side);
                uint32_t res = 0;
                svcfx::gEv.clear();
                HeapWatch heap;
                switch (slot) {
                case 0: res = Slot<bool(__thiscall *)(char *, uint32_t, void **)>(table, 0)(self, iid, &out); break;
                case 3: res = Slot<void *(__thiscall *)(char *, cGZPersistResourceKey *)>(table, 3)(self, &got) == &got; break;
                case 4: res = Slot<bool(__thiscall *)(char *, const cGZPersistResourceKey *)>(table, 4)(self, &key); break;
                case 8:
                case 9:
                case 10: res = Slot<bool(__thiscall *)(char *, uint32_t)>(table, slot)(self, value); break;
                default: res = Slot<uint32_t(__thiscall *)(char *)>(table, slot)(self); break;
                }
                heap.Stop();
                const bool freed = heap.frees.Freed(t);
                Blob &b = blobs[side];
                b.insert(b.end(), {res, uint32_t(freed), Where(out, t, Table::kSize), got.type, got.group, got.instance, got.resource});
                heap.Add(b);
                if (!freed) Capture(b, t);
                CaptureWorld(b);
                if (!freed) Free(t);
            }
            if (!Same(ctx, blobs[0], blobs[1], "PersistSlots", seed)) return;
        }
    }
}

// ---- cTSTreeConstant ----

namespace {
// One the side's table made, with one reference, ours to give back.
Constant *NewConstant(difftest::Context &ctx, int side)
{
    Table *t = New(ctx, side);
    AddConstants(t, side, 1);
    Constant *c = t->mConstants[0].Get();
    c->AddRef();
    Free(t);
    return c;
}
void Free(Constant *c)
{
    shape::VTableAt(c, 0) = const_cast<void **>(TheFaces().constant.OursTable());
    delete c;
}
} // namespace

DIFF_TEST(TSTreeConstant_Slots, 0x44c970)
{
    const uint32_t rvas[] = {0x44c8e0, 0x148fb0, 0x44cc60, 0x44d060, 0x44c970, 0x6c6b0,  0x46390,  0x175a90, 0x149cf0, 0x44c540,
                             0x44c520, 0x3c7ca0, 0x44cfa0, 0x44c6c0, 0x44d000, 0x44c5a0, 0x44cfe0, 0x44cfb0, 0x44c220, 0x44be70};
    static const uint32_t iids[] = {0, 1, 2, Constant::kIid, Constant::kIid - 1, Constant::kIid + 1};
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu};
    svcfx::AllocatorScope service;
    svcfx::gEv.reserve(1 << 16);
    const Face<0x18> &face = TheFaces().constant;
    unsigned oldForms = 0;
    for (unsigned slot = 0; slot < std::size(rvas); ++slot) {
        face.Expect(ctx, slot, rvas[slot]);
        const uint32_t cases = slot == 4 || slot == 18 ? 400 : 60;
        for (uint32_t k = 0; k < cases; ++k) {
            const uint32_t seed = slot * 1000 + k;
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r = Rng(seed, 23);
                SetUp(r);
                gScript.tableHeader = false;
                cRZVariant version(gScript.version);
                gScript.metadata = &version;
                Constant *c = NewConstant(ctx, side), *other = slot == 18 && r() % 6 ? NewConstant(ctx, side) : nullptr;
                LayConstant(*c, r);
                c->mRefCount = refs[r() % 5];
                if (other) LayConstant(*other, r);
                face.Dress(c, 0, side);
                if (other) face.Dress(other, 0, side);
                const uint32_t iid = iids[r() % std::size(iids)], value = r(), second = r(), flags = k & 1;
                const std::string text = Text(r, 40);
                int16_t low = 0x1234, high = 0x5678;
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                void *const *table = face.Table(side);
                uint32_t res = 0;
                svcfx::gEv.clear();
                HeapWatch heap;
                switch (slot) {
                case 0: res = Slot<bool(__thiscall *)(Constant *, uint32_t, void **)>(table, 0)(c, iid, &out); break;
                case 3: res = Slot<bool(__thiscall *)(Constant *, void *)>(table, 3)(c, &F(kOut)); break;
                case 4: res = Slot<bool(__thiscall *)(Constant *, void *)>(table, 4)(c, &F(kIn)); break;
                case 7: res = Slot<bool(__thiscall *)(Constant *)>(table, 7)(c); break;
                case 9:
                case 10: res = Where(Slot<void *(__thiscall *)(Constant *)>(table, slot)(c), c, Constant::kSize); break;
                case 11:
                case 12: Slot<void(__thiscall *)(Constant *, const char *)>(table, slot)(c, text.c_str()); break;
                case 13: res = Slot<uint16_t(__thiscall *)(Constant *)>(table, 13)(c); break;
                case 14: Slot<void(__thiscall *)(Constant *, uint32_t)>(table, 14)(c, value); break;
                case 15: res = Slot<bool(__thiscall *)(Constant *, int16_t *, int16_t *)>(table, 15)(c, &low, &high); break;
                case 16: Slot<void(__thiscall *)(Constant *, uint32_t, uint32_t)>(table, 16)(c, value, second); break;
                case 17: Slot<void(__thiscall *)(Constant *, uint32_t)>(table, 17)(c, flags); break;
                case 18: Slot<void(__thiscall *)(Constant *, Constant *)>(table, 18)(c, other); break;
                case 19: res = Slot<void *(__thiscall *)(Constant *, uint32_t)>(table, 19)(c, flags) == c; break;
                default: res = Slot<uint32_t(__thiscall *)(Constant *)>(table, slot)(c); break; // 1, 2, 5, 6, 8
                }
                heap.Stop();
                gScript.metadata = nullptr;
                const bool freed = heap.frees.Freed(c);
                Blob &b = blobs[side];
                b.insert(b.end(), {res, uint32_t(freed), Where(out, c, Constant::kSize), uint16_t(low), uint16_t(high)});
                heap.Add(b);
                const bool destroyed = slot == 19;
                if (!freed && !destroyed) Capture(b, *c);
                if (other) Capture(b, *other);
                if (side == 0) oldForms += slot == 4 && gScript.version == 0;
                CaptureWorld(b);
                if (destroyed && !freed) ::operator delete(c);
                else if (!freed) Free(c);
                if (other) Free(other);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Constant slots", seed)) return;
        }
    }
    ++ctx.cases;
    if (!oldForms) ctx.Fail("no version 0 constant was read");
}
