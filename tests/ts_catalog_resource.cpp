// Differential tests for cTSCatalogResource (src/ts/cTSCatalogResource.h): Create, the deleting destructor and every slot, each
// through the side's own vtable (tests/ts_resource_faces.h).
//
// Fakes (tests/ts_services_fixture.h): the framework (services and class objects), the persist system, the string set and its
// persist resource, the language manager, the object file and its record. Compared: the results, the out words, the object
// (count, its three strings with their counts and texts, null ones too), every call on the fakes with the texts and keys they
// were given, the calls the object makes to itself, the fakes' reference counts, and the heap blocks freed and left.
//
// Results are compared at the width of their type (a bool in al).
//
// Narrowings (demands beyond what the game relies on, docs/verification.md):
// - 0x1efd10 (Create): allocation failure is not injected, so its null return (0x1efd44) is not compared.
// - 0x1efc80 (the deleting destructor): the fields of an object destroyed but not freed are not compared; its caller,
//   Release, passes 1 and frees it (0x1efcda tests the flag).
// - 0x1eff40 (Init): the record always has data, since the original measures it whatever GetData answered (0x1f0123 reads
//   through the null); there is always a framework, since a null one leaves the persist system null, which 0x1f0045 reads.
// - 0x1f0230 (Save): there is always a framework, for the same reason (0x1f0286 and 0x1f0447 skip the lookup alone).
#include "ts_resource_faces.h"

#include "rz/cRZLanguageManager.h"
#include "ts/cTSCatalogResource.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSStringSet.h"

namespace {
using namespace resfx;
using svcfx::F;
using Catalog = cTSCatalogResource;

Face<0x30> &CatalogFace()
{
    static Face<0x30> face(Catalog::kVTable, {2, 0, 0, 3, 2, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1});
    if (!face.OursTable()) {
        Catalog *probe = Catalog::Create();
        face.SetOurs(shape::VTableAt(probe, 0));
        delete probe;
    }
    return face;
}
const vtpair::Entry kCatalogPairs[] = {
    {"cTSCatalogResource", Catalog::kVTable, [] { return static_cast<const void *>(CatalogFace().OursTable()); }},
};
REGISTER_VT_PAIRS(kCatalogPairs);

enum : unsigned { kFramework, kPersist, kStrings, kStringsResource, kLanguages, kFile, kRecord };

struct Script {
    bool hasRecord, hasStrings;
    uint32_t language, commit, group;
    std::string text[4]; // by string index
    std::vector<char> data;
    uint32_t dataSize;
};
Script gScript;

void HandOut(uint32_t out, unsigned fake)
{
    *OutArg<void *>(out) = &F(fake);
    ++F(fake).refs;
}
uint32_t GetSystemService(svcfx::Obj *, uint32_t *a)
{
    if (a[0] == 0x056b906e && a[1] == 0x9af5e924) HandOut(a[2], kPersist);
    else if (a[0] == cRZLanguageManager::kServiceId && a[1] == cIGZLanguageManager::kIid) HandOut(a[2], kLanguages);
    else return 0;
    return 1;
}
uint32_t GetClassObject(svcfx::Obj *, uint32_t *a)
{
    HandOut(a[2], kStrings);
    return 1;
}
uint32_t FindResource(svcfx::Obj *, uint32_t *a)
{
    for (unsigned i = 0; i < 4; ++i) Ev(PtrArg<uint32_t>(a[0])[i]);
    if (gScript.hasStrings) HandOut(a[2], kStrings);
    return 0xabcd00u | uint32_t(gScript.hasStrings);
}
uint32_t SetKey(svcfx::Obj *, uint32_t *a)
{
    for (unsigned i = 0; i < 4; ++i) Ev(PtrArg<uint32_t>(a[0])[i]);
    return 1;
}
uint32_t GetStringInto(svcfx::Obj *, uint32_t *a)
{
    EvText(PtrArg<cIGZString>(a[0]));
    OutArg<cIGZString>(a[0])->FromChar(gScript.text[a[1] & 3].c_str());
    return 1;
}
uint32_t SetString(svcfx::Obj *, uint32_t *a)
{
    EvText(PtrArg<cIGZString>(a[0]));
    return 0;
}
uint32_t OpenRecord(svcfx::Obj *, uint32_t *a)
{
    if (gScript.hasRecord) HandOut(a[2], kRecord);
    return 0xabcd00u | uint32_t(gScript.hasRecord);
}

void SetUp(std::mt19937 &r)
{
    svcfx::ResetAll();
    gScript.hasRecord = r() % 2;
    gScript.hasStrings = r() % 3 != 0;
    gScript.language = r() % 2 ? 1 : r() % 4;
    gScript.commit = r() % 2 ? 0 : r();
    gScript.group = r();
    for (std::string &t : gScript.text) t = Text(r, 40);
    // The record: the description, its NUL, then (or not) the name; the size may end at, before or after that NUL.
    const std::string first = Text(r, 30), second = Text(r, 30);
    gScript.data.assign(first.begin(), first.end());
    gScript.data.push_back('\0');
    gScript.data.insert(gScript.data.end(), second.begin(), second.end());
    gScript.data.push_back('\0');
    const uint32_t end = uint32_t(first.size()) + 1;
    const uint32_t sizes[] = {end - 1, end, end + 1, uint32_t(gScript.data.size())};
    gScript.dataSize = sizes[r() % 4];

    F(kFramework).Set(3, "ddp", 0, &GetClassObject);
    F(kFramework).Set(5, "ddp", 0, &GetSystemService);
    F(kPersist).Set(5, "pdpdd", 0, &FindResource);
    F(kStrings).Set(3, "", &F(kStringsResource));
    F(kStrings).Set(7, "pdd", 0, &GetStringInto);
    F(kStrings).Set(10, "pdd", 0, &SetString);
    F(kStrings).Set(21, "", gScript.commit);
    F(kStringsResource).Set(4, "p", 0, &SetKey);
    F(kLanguages).Set(7, "", gScript.language);
    F(kFile).Set(11, "", gScript.group);
    F(kFile).Set(19, "ddp", 0, &OpenRecord);
    F(kFile).Set(29, "p", 0x77);
    F(kRecord).Set(9, "", gScript.data.data());
    F(kRecord).Set(10, "", gScript.dataSize);
}

Catalog *New(difftest::Context &ctx, int side)
{
    return side ? Catalog::Create() : ctx.Original<Catalog *(__cdecl *)()>(0x1efd10)();
}
void Free(Catalog *t)
{
    shape::VTableAt(t, 0) = const_cast<void **>(CatalogFace().OursTable());
    delete t;
}
cRZString *StringOf(const cRZAutoRefCount<cIGZString> &ref) { return static_cast<cRZString *>(ref.Get()); }

void Lay(Catalog *t, std::mt19937 &r)
{
    static const uint32_t refs[] = {0, 1, 2, 3, 0xffffffffu};
    t->mRefCount = refs[r() % 5];
    for (auto *ref : {&t->mName, &t->mFamilyName, &t->mDescription}) {
        StringOf(*ref)->mString = Text(r, 40);
        if (r() % 6 == 0) *ref = nullptr;
    }
}
void Capture(Blob &b, const Catalog *t)
{
    b.push_back(CatalogFace().Code(shape::Word(t, 0)));
    b.push_back(t->mRefCount);
    for (const auto *ref : {&t->mName, &t->mFamilyName, &t->mDescription}) {
        b.push_back(ref->Get() != nullptr);
        if (ref->Get()) AddString(b, *StringOf(*ref));
    }
}
} // namespace

DIFF_TEST(TSCatalogResource_Create, 0x1efd10)
{
    CatalogFace(); // learnt before any recorder runs
    Blob blobs[2];
    for (int side = 0; side < 2; ++side) {
        DirtyHeap(Catalog::kSize);
        HeapWatch made;
        Catalog *t = New(ctx, side);
        made.Stop();
        Blob &b = blobs[side];
        made.Add(b);
        if (t) Capture(b, t), Free(t);
    }
    Same(ctx, blobs[0], blobs[1], "Create", 0);
    ++ctx.cases;
    if (blobs[0].size() < 10) ctx.Fail("nothing was created");
}

// Slot 14 (0x1efc80): the strings released, the block freed by bit 0.
DIFF_TEST(TSCatalogResource_DeletingDestructor, 0x1efc80)
{
    CatalogFace().Expect(ctx, 14, 0x1efc80);
    for (uint32_t seed = 0; seed < 100; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r = Rng(seed, 3);
            Catalog *t = New(ctx, side);
            Lay(t, r);
            // A string somebody else holds outlives the object.
            cRZAutoRefCount<cIGZString> held(seed % 3 == 0 ? t->mName.Get() : nullptr);
            const uint32_t flags = seed & 1;
            HeapWatch heap;
            void *res = Slot<void *(__thiscall *)(void *, uint32_t)>(CatalogFace().Table(side), 14)(t, flags);
            heap.Stop();
            Blob &b = blobs[side];
            b.push_back(res == t);
            b.push_back(heap.frees.Freed(t));
            heap.Add(b);
            if (held) AddString(b, *StringOf(held));
            if (!flags) ::operator delete(t);
        }
        if (!Same(ctx, blobs[0], blobs[1], "DeletingDestructor", seed)) return;
    }
}

DIFF_TEST(TSCatalogResource_Slots, 0x1eff40)
{
    const uint32_t rvas[] = {0x1f01e0, 0x148fb0, 0x1f0210, 0x1eff40, 0x1f0230, 0x1efec0, 0x1efee0, 0x1eff00,
                             0x1eff20, 0x1efe80, 0x1efea0, 0x1f0650, 0x1f0670, 0x1f0630};
    static const uint32_t iids[] = {0, 1, 2, Catalog::kIid, Catalog::kIid - 1, Catalog::kIid + 1};
    svcfx::gEv.reserve(1 << 14);
    svcfx::Globals globals;
    const Face<0x30> &face = CatalogFace();
    unsigned recordsRead = 0, saves = 0;
    for (unsigned slot = 0; slot < std::size(rvas); ++slot) {
        face.Expect(ctx, slot, rvas[slot]);
        const uint32_t cases = slot == 3 || slot == 4 ? 600 : 100;
        for (uint32_t k = 0; k < cases; ++k) {
            const uint32_t seed = slot * 1000 + k;
            Blob blobs[2];
            for (int side = 0; side < 2; ++side) {
                ctx.Mark(side ? "ours" : "original");
                std::mt19937 r = Rng(seed, 11);
                SetUp(r);
                if (side == 0) globals.Set(0x10c9378, &F(kFramework));
                Catalog *t = New(ctx, side);
                Lay(t, r);
                face.Dress(t, 0, side);
                const uint32_t iid = iids[r() % std::size(iids)], id = r() % 2 ? r() : r() & 0xffff;
                cRZString text(Text(r, 40));
                void *out = reinterpret_cast<void *>(0x5e5e5e5e);
                const bool nullOut = r() % 5 == 0;
                auto *file = reinterpret_cast<cITSObjectFileRef *>(&F(kFile));
                void *const *table = face.Table(side);
                uint32_t res = 0;
                HeapWatch heap;
                switch (slot) {
                case 0: res = Slot<bool(__thiscall *)(Catalog *, uint32_t, void **)>(table, 0)(t, iid, &out); break;
                case 1:
                case 2: res = Slot<uint32_t(__thiscall *)(Catalog *)>(table, slot)(t); break;
                case 3: res = uint32_t(Slot<int32_t(__thiscall *)(Catalog *, cITSObjectFileRef *, uint32_t, uint32_t)>(table, 3)(t, file, id, k & 1)); break;
                case 4: res = uint32_t(Slot<int32_t(__thiscall *)(Catalog *, cITSObjectFileRef *, uint32_t)>(table, 4)(t, file, id)); break;
                case 6:
                case 8:
                case 10: res = Slot<bool(__thiscall *)(Catalog *, void **)>(table, slot)(t, nullOut ? nullptr : &out); break;
                default: res = Slot<bool(__thiscall *)(Catalog *, cIGZString *)>(table, slot)(t, &text); break;
                }
                heap.Stop();
                const bool freed = heap.frees.Freed(t);
                Blob &b = blobs[side];
                b.push_back(res);
                b.push_back(freed);
                heap.Add(b);
                AddString(b, text);
                if (slot == 0) b.push_back(Where(out, t, Catalog::kSize));
                else b.push_back(out == t->mName.Get() ? 0xa1 : out == t->mFamilyName.Get() ? 0xa2 : out == t->mDescription.Get() ? 0xa3 : shape::P(out));
                if (!freed) Capture(b, t);
                svcfx::CaptureFakes(b);
                b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
                if (side == 0 && slot == 3) recordsRead += gScript.hasRecord;
                if (side == 0 && slot == 4) saves += gScript.commit == 0 && gScript.hasRecord;
                if (freed) continue;
                if (slot >= 6 && slot <= 10 && !(slot & 1) && res && out != reinterpret_cast<void *>(0x5e5e5e5e))
                    static_cast<cIGZString *>(out)->Release();
                Free(t);
            }
            if (!Same(ctx, blobs[0], blobs[1], "Slots", seed)) return;
        }
    }
    ctx.cases += 2;
    if (!recordsRead || !saves) ctx.Fail("no record read (%u) or no old record deleted (%u)", recordsRead, saves);
}
