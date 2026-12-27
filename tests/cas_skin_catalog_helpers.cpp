// Differential tests for nTSCASCore::cTSSkinCatalog's filing and reading members (lane 261221y;
// src/cas/cTSSkinCatalogHelpers.cpp):
//   0xb742b0 / 0xb74690 / 0xb73ba0 / 0xb747c0 / 0xb73cd0 / 0xb73e00 / 0xb73a70 / 0xb736e0 / 0xb73940 / 0xb73810
//             cTSSkinCatalog::InsertType1 .. InsertType10
//   0xb7b2d0  cTSSkinCatalog::LoadSource
//   0xb79f50  cTSSkinCatalog::IndexOfSourceNamed
//   0xb8feb0  DeleteUnusedKeyList
//   0xb7b970 / 0xb7ac80 / 0xb72f50  cSkinBaseFilter::QueryInterface, IsKeyIncluded, deleting destructor
//
// Both sides run on a catalog our constructor built (the original's maps are the same MSVC 14.40 std::map), with the
// game's operator new / delete sent to ours, so either side's nodes may be freed by the other's code. Entries, resources,
// sources, the persist system, its manager and the content registry are recording fakes. LoadSource runs the real insert
// members of its own side. Compared: the result, the call log (keys and paths by content), every map in order, the
// loaded count and every fake's reference count.
//
// Narrowed to states the game reaches: a valid skin resource answers its own type's interface (so an entry handed to
// InsertTypeN is never null; neither side checks), and the framework and the content registry exist.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "cas/cTSSkinCatalog.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistResourceKeyList.h"
#include "rz/cRZString.h"

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace skincat_helpers_test {

using namespace nTSCASCore;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

constexpr uint32_t kCatalogTag = 0x7d000000;
constexpr uint32_t kFrameworkCell = 0x10c9378;
constexpr uint32_t kBinPersistCell = 0x10fc684;

constexpr uint32_t kResourceTypes[10] = {0xebcf3e27, 0x4c158081, 0x8c1580b5, 0x2c1fd8a1, 0x0c1fe246,
                                         0x6c93b566, 0x8c93bf6c, 0x8c93e35c, 0x0c93e3de, 0xd1954460};
constexpr uint32_t kKeyListType = 0xac506764;
constexpr uint32_t kInserts[10] = {0xb742b0, 0xb74690, 0xb73ba0, 0xb747c0, 0xb73cd0,
                                   0xb73e00, 0xb73a70, 0xb736e0, 0xb73940, 0xb73810};

// Entry i answers resource i (slot 3); resource i answers its key, type, product and parts from gRes[i].
constexpr unsigned kItems = 6;
enum : unsigned { kFw = 0, kPersist, kManager, kRegistry, kSource, kSource1, kSource2, kSource3,
                  kEntry0, kResource0 = kEntry0 + kItems, kFaceA = kResource0 + kItems, kFaceB, kFaceC };

struct Resource {
    SkinKey key;
    uint32_t type;
    uint32_t product;
    uint32_t parts;
};
struct Script {
    Resource res[kItems];
    std::vector<cGZPersistResourceKey> list;    // what a segment's GetResourceKeyList appends
    std::vector<uint32_t> got;                  // GetResource's answer, by call
    unsigned gets = 0;                          // GetResource calls so far
    uint32_t known = 0;                         // the registry's answer
    uint16_t product = 0;                       // and its product
    uint32_t faces[3]{};                        // DeleteUnusedKeyList's three QueryInterface answers
    uint32_t deleted = 0;                       // DeleteResource's answer
    std::string paths[4];                       // the sources'
};
Script gS;

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

unsigned IndexOf(const Obj *self) { return unsigned(self - &F(0)); }
void *Ptr(uint32_t at) { return reinterpret_cast<void *>(uintptr_t(at)); }
void Give(uint32_t at, unsigned fake)
{
    ++F(fake).refs;
    *static_cast<void **>(Ptr(at)) = &F(fake);
}
void LogKey(uint32_t at)
{
    uint32_t words[4];
    std::memcpy(words, Ptr(at), sizeof(words));
    for (uint32_t w : words) Ev(w);
}
void LogString(const std::string &s)
{
    Ev(uint32_t(s.size()));
    for (char c : s) Ev(uint8_t(c));
}

// ---- fake slots ----

uint32_t ResourceGetKey(Obj *self, uint32_t *a)
{
    std::memcpy(Ptr(a[0]), &gS.res[IndexOf(self) - kResource0].key, sizeof(SkinKey));
    return a[0];
}
uint32_t ResourceQuery(Obj *self, uint32_t *a)
{
    Give(a[1], IndexOf(self) - kResource0 + kEntry0);
    return 1;
}
uint32_t ResourceSetProduct(Obj *, uint32_t *a)
{
    Ev(a[0] & 0xffff); // the original pushes the whole word the 16-bit product sits in
    return 0;
}
uint32_t SourceGetPath(Obj *self, uint32_t *a)
{
    static_cast<cRZString *>(Ptr(a[0]))->mString.assign(gS.paths[IndexOf(self) - kSource]);
    return 1;
}
uint32_t FrameworkGetService(Obj *, uint32_t *a)
{
    Give(a[2], kRegistry);
    return 1;
}
uint32_t RegistryFind(Obj *, uint32_t *a)
{
    LogString(static_cast<const cRZString *>(Ptr(a[0]))->mString);
    if (gS.known & 0xff) std::memcpy(Ptr(a[1]), &gS.product, sizeof(gS.product));
    return gS.known;
}

// The source's slot 19: tries the filter it is handed (its count, and every key type it takes), then appends the list.
uint32_t SourceGetKeys(Obj *, uint32_t *a)
{
    if (auto *filter = static_cast<cIGZPersistResourceKeyFilter *>(Ptr(a[1]))) {
        Ev(static_cast<cSkinBaseFilter *>(filter)->mRefCount);
        for (uint32_t type : kResourceTypes) Ev(filter->IsKeyIncluded(&type));
    } else {
        Ev(0);
    }
    auto *out = static_cast<cIGZPersistResourceKeyList *>(Ptr(a[0]));
    Ev(uint32_t(out->size()));
    for (const cGZPersistResourceKey &key : gS.list) out->push_back(key);
    return uint32_t(gS.list.size());
}

// GetResource of the manager (slot 3) and the persist system (slot 5): the next answer; a success hands out a resource.
uint32_t GetResource(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    const unsigned call = gS.gets++;
    const uint32_t result = gS.got[call % gS.got.size()];
    if (result & 0xff) Give(a[2], kResource0 + call % kItems);
    return result;
}

// A resource asked for the faces DeleteUnusedKeyList looks for.
uint32_t QueryFace(Obj *, uint32_t *a)
{
    static const uint32_t kIids[3] = {0xb1096a8c, 0x0c560f33, 0x6c4f3599};
    for (unsigned i = 0; i < 3; ++i) {
        if (a[0] != kIids[i]) continue;
        if (gS.faces[i] & 0xff) Give(a[1], kFaceA + i);
        return gS.faces[i];
    }
    return 0;
}
uint32_t DeleteResource(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return gS.deleted;
}

void SetupFakes()
{
    svcfx::ResetAll();
    F(kFw).Set(5, "ddp", 0, &FrameworkGetService);
    F(kPersist).Set(3, 0, &F(kManager));
    F(kPersist).Set(5, "xdpdd", 0, &GetResource); // the key: logged by content
    F(kPersist).Set(17, "x", 0, &DeleteResource); // the key: logged by content
    F(kManager).Set(3, "xdpdd", 0, &GetResource); // the key: logged by content
    F(kRegistry).Set(14, "pp", 0, &RegistryFind);
    for (unsigned i = 0; i < 4; ++i) F(kSource + i).Set(11, "p", 0, &SourceGetPath);
    F(kSource).Set(19, "px", 0, &SourceGetKeys); // the filter: a heap object, tried and described by the custom
    for (unsigned i = 0; i < kItems; ++i) {
        F(kEntry0 + i).Set(3, 0, &F(kResource0 + i));
        Obj &resource = F(kResource0 + i);
        resource.Set(0, "dp", 0, &ResourceQuery);
        resource.Set(3, "p", 0, &ResourceGetKey);
        resource.Set(12, 0, gS.res[i].type);
        resource.Set(15, 0, gS.res[i].product);
        resource.Set(22, 0, gS.res[i].parts);
        resource.Set(27, "x", 0, &ResourceSetProduct); // logged as its low 16 bits
    }
}

// Few keys, so that they meet; each word is drawn on its own, so keys differ in any one word.
SkinKey DrawKey(std::mt19937 &r)
{
    return {kResourceTypes[r() % 2], uint32_t(r() % 2), 0x100u + uint32_t(r() % 2), uint32_t(r() % 2)};
}
void DrawResources(std::mt19937 &r)
{
    static const uint32_t kParts[] = {0, 1, 1u << 13, 1u << 14, 0x3fff, 0xffffffffu, 0x2001};
    static const uint32_t kProducts[] = {0xffff, 0xabcdffff, 0, 5, 0xfffe};
    for (Resource &res : gS.res) {
        res.key = DrawKey(r);
        res.type = r() % 8 ? 1 + r() % 10 : (r() % 2 ? 0 : 11 + r() % 2);
        res.product = kProducts[r() % 5];
        res.parts = r() % 3 ? kParts[r() % 7] : uint32_t(r());
    }
}

// ---- the catalog ----

struct Catalog {
    cTSSkinCatalog *self = new cTSSkinCatalog;
    explicit Catalog(uint32_t loadedCount) // the constructor leaves mLoadedCount as the memory held it
    {
        self->mLoadedCount = loadedCount;
        svcfx::AddRange(self, sizeof(*self), kCatalogTag);
    }
    ~Catalog() { delete self; }
    Catalog(const Catalog &) = delete;
    Catalog &operator=(const Catalog &) = delete;
};

void DumpMap(Blob &b, const SkinEntryMap &map)
{
    b.push_back(uint32_t(map.size()));
    for (const auto &[key, entry] : map) {
        b.insert(b.end(), {key.type, key.group, key.instance, key.resource});
        b.push_back(svcfx::Norm(P(entry.Get())));
    }
}
void Dump(Blob &b, const cTSSkinCatalog &c)
{
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    for (const SkinEntryMap *map : {&c.mType1, &c.mType2, &c.mType3, &c.mType4, &c.mType5, &c.mType6, &c.mType7, &c.mType8,
                                    &c.mType9, &c.mType10})
        DumpMap(b, *map);
    b.push_back(uint32_t(c.mType1Groups.size()));
    for (const auto &[bit, group] : c.mType1Groups) {
        b.push_back(bit);
        DumpMap(b, group);
    }
    b.push_back(c.mLoadedCount);
    b.push_back(uint32_t(c.mLoaded));
    b.push_back(uint32_t(c.mCurrent));
    b.push_back(uint32_t(c.mSources.size()));
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
}

template <class Entry> Entry *As(unsigned fake) { return reinterpret_cast<Entry *>(&F(fake)); }

void InsertOurs(cTSSkinCatalog &c, unsigned type, unsigned e)
{
    switch (type) {
    case 1: c.InsertType1(As<cITSSkinEntry>(e)); break;
    case 2: c.InsertType2(As<cITSSkinToneEntry>(e)); break;
    case 3: c.InsertType3(As<cITSHairToneEntry>(e)); break;
    case 4: c.InsertType4(As<cITSTextureOverlayEntry>(e)); break;
    case 5: c.InsertType5(As<cITSMeshOverlayEntry>(e)); break;
    case 6: c.InsertType6(As<cITSPartNeutralEntry>(e)); break;
    case 7: c.InsertType7(As<cITSPartRegionMaskEntry>(e)); break;
    case 8: c.InsertType8(As<cITSPartArchetypeEntry>(e)); break;
    case 9: c.InsertType9(As<cITSPartModifierEntry>(e)); break;
    case 10: c.InsertType10(As<cITSPartBodyOptionEntry>(e)); break;
    }
}

// Twelve entries filed in one type's map: new keys, the same entry again, another entry over a held key.
Blob RunInsert(difftest::Context &ctx, unsigned type, uint32_t seed, bool ours)
{
    std::mt19937 r(seed * 97 + type);
    gS = Script{};
    DrawResources(r);
    SetupFakes();
    Blob b;
    {
        difftest::AllocationCounter ac;
        {
            Catalog catalog(seed);
            svcfx::gEv.clear();
            for (int step = 0; step < 12; ++step) {
                const unsigned entry = kEntry0 + r() % kItems;
                if (step % 4 == 3) gS.res[r() % kItems].key = DrawKey(r); // an entry already filed moves to another key
                if (ours) InsertOurs(*catalog.self, type, entry);
                else ctx.Original<void(__thiscall *)(void *, void *)>(kInserts[type - 1])(catalog.self, &F(entry));
                Dump(b, *catalog.self);
            }
        }
        b.push_back(uint32_t(ac.Blocks()));
    }
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    return b;
}

Blob RunLoadSource(difftest::Context &ctx, uint32_t seed, bool ours)
{
    std::mt19937 r(seed * 131 + 7);
    gS = Script{};
    DrawResources(r);
    static const uint32_t kGot[] = {1, 0x201, 1, 0x100, 1, 0};
    const unsigned keys = seed % 8 == 0 ? 0 : 1 + r() % 9;
    for (unsigned i = 0; i < keys; ++i) {
        const SkinKey key = DrawKey(r);
        gS.list.push_back({key.type, key.group, key.instance + i, key.resource});
        gS.got.push_back(kGot[r() % 6]);
    }
    static const uint32_t kKnown[] = {0, 1, 0x100, 0x301};
    gS.known = kKnown[r() % 4];
    gS.product = uint16_t(r());
    gS.paths[0] = r() % 2 ? "C:/a.package" : "C:/a much longer folder name/another/file.package";
    SetupFakes();
    Blob b;
    {
        difftest::AllocationCounter ac;
        {
            Catalog catalog(seed);
            svcfx::gEv.clear();
            void *source = seed % 16 == 5 ? nullptr : &F(kSource);
            for (int pass = 0; pass < 2; ++pass) { // the second over filled maps
                const uint32_t loaded =
                    ours ? uint32_t(catalog.self->LoadSource(static_cast<cIGZPersistDBSegment *>(source)))
                         : ctx.Original<uint32_t(__thiscall *)(void *, void *)>(0xb7b2d0)(catalog.self, source) & 0xff;
                b.push_back(loaded);
                Dump(b, *catalog.self);
            }
        }
        b.push_back(uint32_t(ac.Blocks()));
    }
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    return b;
}

Blob RunIndexOf(difftest::Context &ctx, uint32_t seed, bool ours)
{
    static const char *const kPaths[] = {"", "C:/Skins/a.package", "c:/skins/A.PACKAGE", "C:/Skins/ab.package",
                                         "C:/a much longer folder name/another/file.package"};
    std::mt19937 r(seed * 29 + 3);
    gS = Script{};
    for (std::string &path : gS.paths) path = kPaths[r() % 5];
    SetupFakes();
    Blob b;
    {
        difftest::AllocationCounter ac;
        {
            Catalog catalog(seed);
            for (unsigned i = 0; i < seed % 5; ++i)
                catalog.self->mSources.push_back(SkinRef(reinterpret_cast<cIGZUnknown *>(&F(kSource + i))));
            svcfx::gEv.clear();
            for (const char *name : {static_cast<const char *>(nullptr), kPaths[0], kPaths[1], kPaths[2], kPaths[3], kPaths[4],
                                     "C:/Skins/", "nowhere"}) {
                b.push_back(uint32_t(ours ? catalog.self->IndexOfSourceNamed(name)
                                          : ctx.Original<int32_t(__thiscall *)(void *, const char *)>(0xb79f50)(catalog.self, name)));
                Dump(b, *catalog.self);
            }
        }
        b.push_back(uint32_t(ac.Blocks()));
    }
    return b;
}

Blob RunDeleteKeyList(difftest::Context &ctx, uint32_t seed, bool ours)
{
    std::mt19937 r(seed * 61 + 11);
    static const uint32_t kAnswers[] = {0, 0x100, 1, 0x301};
    gS = Script{};
    SkinKey key = DrawKey(r);
    if (seed % 7 == 0) key.instance = 0x486d;
    const unsigned keys = r() % 6;
    for (unsigned i = 0; i < keys; ++i) {
        cGZPersistResourceKey other{key.type, key.group, key.instance, key.resource};
        static const uint32_t kOther[] = {kResourceTypes[4], kKeyListType, kResourceTypes[5]};
        if (r() % 4) other.type = kOther[r() % 3];
        switch (r() % 6) { // mostly the same place; else one word elsewhere
        case 0: ++other.group; break;
        case 1: ++other.instance; break;
        case 2: ++other.resource; break;
        }
        gS.list.push_back(other);
    }
    for (unsigned i = 0; i < 6; ++i) gS.got.push_back(kAnswers[r() % 4]);
    const unsigned used = r() % 6; // one of the three faces answers, or none does
    for (unsigned i = 0; i < 3; ++i) gS.faces[i] = i == used ? kAnswers[2 + r() % 2] : kAnswers[r() % 2];
    gS.deleted = kAnswers[r() % 4];
    SetupFakes();
    for (unsigned i = 0; i < kItems; ++i) F(kResource0 + i).Set(0, "dp", 0, &QueryFace);
    svcfx::gEv.clear();
    void *segment = seed % 16 == 5 ? nullptr : &F(kSource);
    difftest::AllocationCounter ac;
    const uint32_t result = ours ? DeleteUnusedKeyList(static_cast<cIGZPersistDBSegment *>(segment), key)
                                 : ctx.Original<uint32_t(__cdecl *)(void *, const SkinKey *)>(0xb8feb0)(segment, &key) & 0xff;
    Blob b = svcfx::gEv;
    b.push_back(result);
    b.push_back(uint32_t(ac.Blocks()));
    for (unsigned i = 0; i < svcfx::kFakes; ++i) b.push_back(uint32_t(F(i).refs));
    return b;
}

// The game's image as this file needs it: its heap calls on ours, the services' cells on the fakes.
struct World {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    World()
    {
        globals.Set(kFrameworkCell, &F(kFw));
        globals.Set(svcfx::kPersistCell, &F(kPersist));
        globals.Set(kBinPersistCell, &F(kPersist));
    }
};

template <unsigned Type> void InsertTest(difftest::Context &ctx)
{
    World world;
    for (uint32_t seed = 0; seed < 60; ++seed)
        svcfx::Same(ctx, RunInsert(ctx, Type, seed, false), RunInsert(ctx, Type, seed, true), "insert", seed);
}

} // namespace skincat_helpers_test

using namespace skincat_helpers_test;

DIFF_TEST(SkinCatalog_InsertType1, 0xb742b0) { InsertTest<1>(ctx); }
DIFF_TEST(SkinCatalog_InsertType2, 0xb74690) { InsertTest<2>(ctx); }
DIFF_TEST(SkinCatalog_InsertType3, 0xb73ba0) { InsertTest<3>(ctx); }
DIFF_TEST(SkinCatalog_InsertType4, 0xb747c0) { InsertTest<4>(ctx); }
DIFF_TEST(SkinCatalog_InsertType5, 0xb73cd0) { InsertTest<5>(ctx); }
DIFF_TEST(SkinCatalog_InsertType6, 0xb73e00) { InsertTest<6>(ctx); }
DIFF_TEST(SkinCatalog_InsertType7, 0xb73a70) { InsertTest<7>(ctx); }
DIFF_TEST(SkinCatalog_InsertType8, 0xb736e0) { InsertTest<8>(ctx); }
DIFF_TEST(SkinCatalog_InsertType9, 0xb73940) { InsertTest<9>(ctx); }
DIFF_TEST(SkinCatalog_InsertType10, 0xb73810) { InsertTest<10>(ctx); }

DIFF_TEST(SkinCatalog_LoadSource, 0xb7b2d0)
{
    World world;
    for (uint32_t seed = 0; seed < 400; ++seed)
        svcfx::Same(ctx, RunLoadSource(ctx, seed, false), RunLoadSource(ctx, seed, true), "LoadSource", seed);
}

DIFF_TEST(SkinCatalog_IndexOfSourceNamed, 0xb79f50)
{
    World world;
    for (uint32_t seed = 0; seed < 100; ++seed)
        svcfx::Same(ctx, RunIndexOf(ctx, seed, false), RunIndexOf(ctx, seed, true), "IndexOfSourceNamed", seed);
}

DIFF_TEST(SkinCatalog_DeleteUnusedKeyList, 0xb8feb0)
{
    World world;
    for (uint32_t seed = 0; seed < 800; ++seed)
        svcfx::Same(ctx, RunDeleteKeyList(ctx, seed, false), RunDeleteKeyList(ctx, seed, true), "DeleteUnusedKeyList", seed);
}

// The filter on its own: the original's object (its vtable, 0xe8a688, as LoadSource builds it) and ours, each through its
// own vtable to its deletion.
DIFF_TEST(SkinCatalog_SkinBaseFilter, 0xb7ac80)
{
    auto run = [&](cIGZPersistResourceKeyFilter *filter) {
        shape::DeleteRecorder deletes;
        const auto count = [&] { return static_cast<cSkinBaseFilter *>(filter)->mRefCount; };
        Blob b;
        for (uint32_t iid : {1u, 0x8865cd89u, 0u, 2u, 0x8865cd88u}) {
            void *out = nullptr;
            b.push_back(filter->QueryInterface(iid, &out));
            b.push_back(out == filter ? 1 : out ? 2 : 0);
            b.push_back(count());
        }
        b.push_back(filter->AddRef());
        for (uint32_t type : kResourceTypes) {
            for (uint32_t probe : {type, type - 1, type + 1, type ^ 0x80000000u}) {
                const uint32_t key[4] = {probe, 1, 2, 3};
                b.push_back(filter->IsKeyIncluded(key));
            }
        }
        for (uint32_t type : {0u, kKeyListType, 0xffffffffu}) b.push_back(filter->IsKeyIncluded(&type));
        while (deletes.Count() == 0) {
            deletes.Begin();
            const uint32_t left = filter->Release();
            deletes.End();
            b.push_back(left);
            b.push_back(uint32_t(deletes.Count()));
        }
        b.push_back(deletes.Is(0, filter, sizeof(cSkinBaseFilter)));
        return b;
    };
    struct Words {
        void **vtable;
        uint32_t count;
    };
    auto *original = ::new (::operator new(sizeof(Words))) Words{shape::GameVTable(cSkinBaseFilter::kVTable), 0};
    svcfx::Same(ctx, run(reinterpret_cast<cIGZPersistResourceKeyFilter *>(original)), run(new cSkinBaseFilter), "filter", 0);
}
