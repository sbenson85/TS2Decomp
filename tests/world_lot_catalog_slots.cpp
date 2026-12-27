// cTSLotCatalog differential tests of the interface operations that fill a lot package: CopyLotToPackage (0x4c31e0) and
// CopyFamilyToPackage (0x4c2c40). Side 0 is the original, side 1 our class, side 2 the hook adapter; neither function
// reads the catalogue. The persist system, the COM registry, the globals and every object they hand out are svcfx fakes
// that log their calls (keys, strings and the stream's metadata variant by contents); draws decide every answer, alike on
// both sides. Out lists, reference counts and results are compared.
// Narrowings (the original dereferences these unchecked, so no run answers null): the neighbourhood's lot; the string set
// class and its persist resource; CopyFamilyToPackage's importer and two context classes, its neighbour manager and its
// UI thumbnail service once asked for a second time. The globals' neighbourhood, family manager, neighbour manager and
// data sources answer the same within a seed. The metadata variant the game allocates is compared by value, type and
// reference count, not by its vtable or padding, and the test frees it.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "gz/cGZPersistResourceManager.h"
#include "rz/GameAllocator.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSLotCatalog.h"

#include <cstring>
#include <random>
#include <vector>

namespace lotslots_test {

using Catalog = cTSLotCatalog;
using CA = cTSLotCatalogAdapters;
using Face = cITSLotCatalog;
using IdList = Face::IdList;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

using SegmentList = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;

// Fakes both operations use, then each one's own.
enum : unsigned { kSys = 0, kCom, kGlobals, kHood, kPackage, kFirstOwn };
enum : unsigned { // CopyLotToPackage
    kTrans = kFirstOwn, kLot, kInfo, kSerial, kSegment, kFile, kCommitRecord, kOStream, kTexts, kTextResource,
    kInventory, kDbRecord, kStream,
};
enum : unsigned { // CopyFamilyToPackage
    kManager = kFirstOwn, kFamilies, kFamily, kUI, kThumbs, kImage, kFactory, kResource, kBuffer, kRecord, kImporter,
    kNeighborContext, kFamilyContext, kNeighbors, kNeighbor, kUnidentified84, kGenetic, kContainer,
};
constexpr uint32_t kEvKey = 0x6b650000, kEvText = 0x74780000, kEvVariant = 0x76610000;

std::mt19937 gDraw;
uint32_t Draw(uint32_t n) { return uint32_t(gDraw() % n); }
bool Yes(uint32_t noOneIn) { return Draw(noOneIn) != 0; }
// A byte answer: al alone counts, so a "no" now and then has bits above it.
uint32_t Answer(uint32_t noOneIn) { return Yes(noOneIn) ? 0x101 : 0x200; }

// The answers fixed for a seed.
struct Seed {
    bool hood, families, neighbors, unidentified84, genetic, ui, thumbs;
} gSeed;

void LogKey(uint32_t at)
{
    const auto *k = reinterpret_cast<const cGZPersistResourceKey *>(uintptr_t(at));
    Ev(kEvKey);
    Ev(k->type);
    Ev(k->group);
    Ev(k->instance);
    Ev(k->resource);
}
void LogString(uint32_t at)
{
    const char *text = reinterpret_cast<const cRZString *>(uintptr_t(at))->mString.c_str();
    Ev(kEvText);
    Ev(uint32_t(std::strlen(text)));
    for (const char *p = text; *p; ++p) Ev(uint8_t(*p));
}

// Hands `target` out through *out (counted) unless the draw says no.
uint32_t Hand(unsigned target, uint32_t out, uint32_t noOneIn)
{
    if (!Yes(noOneIn)) return 0;
    Obj &o = F(target);
    ++o.refs;
    *reinterpret_cast<void **>(uintptr_t(out)) = &o;
    return 1;
}

// ---- shared ----

uint32_t Hood(Obj *, uint32_t *) { return gSeed.hood ? P(&F(kHood)) : 0; }

// ---- CopyLotToPackage ----

cRZString gTexts[3];

uint32_t LotClass(Obj *, uint32_t *a) // (class, iid, out)
{
    switch (a[0]) {
    case 0xedbf32a7: return Hand(kTrans, a[2], 8);
    case 0xdb4cb0f9: return Hand(kTexts, a[2], 0x7fffffff);
    default: return Hand(kFile, a[2], 6);
    }
}
uint32_t KeyTranslation(Obj *, uint32_t *) { return P(&F(kCommitRecord)) + 4; }
uint32_t Lot(Obj *, uint32_t *) { return P(&F(kLot)); }
uint32_t Info(Obj *, uint32_t *) { return Yes(8) ? P(&F(kInfo)) : 0; }
uint32_t LotFile(Obj *, uint32_t *) { return P(&gTexts[0]); }
uint32_t GroupOfPath(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return 0x100 + Draw(3);
}
uint32_t SegmentsOfGroup(Obj *, uint32_t *a) // (group, out)
{
    auto *segments = reinterpret_cast<SegmentList *>(uintptr_t(a[1]));
    for (uint32_t i = 0, n = Draw(4); i < n; ++i)
        segments->emplace_back(static_cast<cIGZUnknown *>(static_cast<void *>(&F(kSegment))));
    return 0;
}
uint32_t CopySegment(Obj *, uint32_t *) { return Answer(4); }
uint32_t PackagePath(Obj *, uint32_t *a)
{
    reinterpret_cast<cIGZString *>(uintptr_t(a[0]))->FromChar("Q:\\lots\\p.package");
    return 0;
}
uint32_t BindFile(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return Yes(5) ? 0 : 0x80004005;
}
uint32_t CreateRecord(Obj *, uint32_t *a) { return Hand(kCommitRecord, a[1], 5); } // (iid, out)
uint32_t Serializable(Obj *, uint32_t *) { return P(&F(kSerial)); }
uint32_t GetResource(Obj *, uint32_t *a) // (key, iid, out, 0, 0)
{
    LogKey(a[0]);
    return Hand(kTexts, a[2], 2);
}
uint32_t SetKeyArgument(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return 1;
}
uint32_t Text(Obj *, uint32_t *) { return P(&gTexts[1 + Draw(2)]); }
uint32_t SetText(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return 1;
}
uint32_t Inventory(Obj *, uint32_t *) { return Yes(4) ? P(&F(kInventory)) : 0; }
uint32_t OpenInventory(Obj *, uint32_t *a) // (key, out, mode)
{
    LogKey(a[0]);
    return Hand(kDbRecord, a[1], 5);
}
uint32_t QueryStream(Obj *, uint32_t *a) { return Hand(kStream, a[1], 5); } // (iid, out)
uint32_t Metadata(Obj *, uint32_t *a)
{
    auto *variant = reinterpret_cast<uint8_t *>(uintptr_t(a[0]));
    uint32_t value, tags; // +4 the value, +0xc the reference count and the type
    std::memcpy(&value, variant + 4, 4);
    std::memcpy(&tags, variant + 0xc, 4);
    Ev(kEvVariant);
    Ev(value);
    Ev(tags);
    ::operator delete(variant);
    return 1;
}
uint32_t WriteInventory(Obj *, uint32_t *) { return Answer(4); }

void ConfigureLot()
{
    Obj &sys = F(kSys);
    sys.Set(5, "xdxdd", 0, &GetResource);
    sys.Set(11, "x", 0, &GroupOfPath);
    sys.Set(38, "pppd", 0, &CopySegment);
    sys.Set(48, "dx", 0, &SegmentsOfGroup);
    sys.Set(52, 0u);
    sys.Set(53, 0u);
    sys.Set(70, "dx", 0, &CreateRecord);
    sys.Set(71, "ppddd", 1u);
    F(kCom).Set(3, "ddx", 0, &LotClass);
    F(kGlobals).Set(6, 0, 0, &Hood);
    F(kHood).Set(37, "d", 0, &Inventory);
    F(kHood).Set(57, "d", 0, &Lot);
    F(kTrans).Set(3, 0, 0, &KeyTranslation);
    F(kTrans).Set(4, "dd");
    F(kLot).Set(4, 0, 0, &Info);
    F(kLot).Set(8, 0, 0, &LotFile);
    F(kInfo).Set(19, 0, 0, &Text);
    F(kInfo).Set(21, 0, 0, &Text);
    F(kInfo).Set(37, 0, 0, &Serializable);
    F(kSerial).Set(3, "p", 1u);
    F(kPackage).Set(11, "x", 0, &PackagePath);
    F(kPackage).Set(22, "xxd", 0, &OpenInventory);
    F(kPackage).Set(24, "p", 1u);
    F(kFile).Set(6, "xd", 0, &BindFile);
    F(kCommitRecord).Set(3, 0, &F(kOStream));
    F(kTexts).Set(3, 0, &F(kTextResource));
    F(kTexts).Set(10, "xdd", 0, &SetText);
    F(kTexts).Set(21, 0, 1u);
    F(kTextResource).Set(4, "x", 0, &SetKeyArgument);
    F(kDbRecord).Set(0, "dx", 0, &QueryStream);
    F(kStream).Set(9, "d", 1u);
    F(kStream).Set(19, "x", 0, &Metadata);
    F(kInventory).Set(3, "p", 0, &WriteInventory);
}

// ---- CopyFamilyToPackage ----

uint32_t FamilyClass(Obj *, uint32_t *a) // (class, iid, out)
{
    const unsigned target = a[0] == 0x4db5c310 ? kImporter : a[0] == 0x6db6f410 ? kFamilyContext : kNeighborContext;
    return Hand(target, a[2], 0x7fffffff);
}
uint32_t FamilyManager(Obj *, uint32_t *) { return gSeed.families ? P(&F(kFamilies)) : 0; }
uint32_t NeighborManager(Obj *, uint32_t *) { return gSeed.neighbors ? P(&F(kNeighbors)) : 0; }
uint32_t Unidentified84(Obj *, uint32_t *) { return gSeed.unidentified84 ? P(&F(kUnidentified84)) : 0; }
uint32_t Genetic(Obj *, uint32_t *) { return gSeed.genetic ? P(&F(kGenetic)) : 0; }
uint32_t Family(Obj *, uint32_t *) { return Yes(8) ? P(&F(kFamily)) : 0; }
uint32_t Thumbs(Obj *, uint32_t *) { return gSeed.thumbs ? P(&F(kThumbs)) : 0; }
uint32_t FamilyThumbnail(Obj *, uint32_t *a) { return Hand(kImage, a[2], 4); } // (family, iid, out)
uint32_t ResourceManager(Obj *, uint32_t *) { return P(&F(kManager)); }
uint32_t FindFactory(Obj *, uint32_t *a) { return Hand(kFactory, a[1], 6); }   // (type, out)
uint32_t CreateInstance(Obj *, uint32_t *a) { return Hand(kResource, a[2], 6); } // (type, iid, out, flags, 0)
uint32_t ResourceKey(Obj *, uint32_t *a)
{
    // The out key is filled with the resource's own, which the new record takes.
    auto *k = reinterpret_cast<cGZPersistResourceKey *>(uintptr_t(a[0]));
    k->instance += 1;
    return a[0];
}
uint32_t QueryResource(Obj *, uint32_t *a) { return Hand(kBuffer, a[1], 5); } // (iid, out)
uint32_t NewRecord(Obj *, uint32_t *a) // (key, out)
{
    LogKey(a[0]);
    return Hand(kRecord, a[1], 5);
}
uint32_t WriteResource(Obj *, uint32_t *) { return Answer(4); }
uint32_t FamilyId(Obj *, uint32_t *) { return 40 + Draw(3); }
uint32_t MemberCount(Obj *, uint32_t *) { return Draw(5); }
uint32_t MemberId(Obj *, uint32_t *a) { return 10 + a[0]; }
uint32_t Neighbor(Obj *, uint32_t *) { return Yes(4) ? P(&F(kNeighbor)) : 0; }
uint32_t NeighborId(Obj *, uint32_t *) { return 0x7fff0000 | (Draw(2) ? 0x8001 : 20 + Draw(4)); }
uint32_t Resolved16(Obj *, uint32_t *a)
{
    Ev(a[0]); // the whole slot: the caller sign-extends the int16
    return 0;
}
uint32_t QueryContainer(Obj *, uint32_t *a) { return Hand(kContainer, a[1], 4); } // (iid, out)
uint32_t Export(Obj *, uint32_t *) { return Answer(4); }
uint32_t CopyAll(Obj *, uint32_t *a)
{
    auto *ids = reinterpret_cast<IdList *>(uintptr_t(a[0]));
    for (uint32_t i = 0, n = Draw(5); i < n; ++i) ids->push_back(12 + Draw(5));
    return 0;
}
uint32_t IsResolved(Obj *, uint32_t *) { return Answer(2); }

void *__cdecl StandUIServices()
{
    Ev(0x20e031);
    return gSeed.ui ? &F(kUI) : nullptr;
}

void ConfigureFamily()
{
    F(kSys).Set(3, 0, 0, &ResourceManager);
    F(kCom).Set(3, "ddx", 0, &FamilyClass);
    Obj &globals = F(kGlobals);
    globals.Set(6, 0, 0, &Hood);
    globals.Set(9, 0, 0, &FamilyManager);
    globals.Set(10, 0, 0, &NeighborManager);
    globals.Set(28, 0, 0, &Genetic);
    globals.Set(29, 0, 0, &Unidentified84);
    F(kFamilies).Set(0, "dx", 0, &QueryContainer);
    F(kFamilies).Set(11, "d", 0, &Family);
    F(kNeighbors).Set(0, "dx", 0, &QueryContainer);
    F(kNeighbors).Set(17, "d", 0, &Neighbor);
    F(kUnidentified84).Set(0, "dx", 0, &QueryContainer);
    F(kGenetic).Set(0, "dx", 0, &QueryContainer);
    F(kNeighbor).Set(8, 0, 0, &NeighborId);
    F(kFamily).Set(24, "d", 0, &MemberCount);
    F(kFamily).Set(27, "d", 0, &MemberId);
    F(kFamily).Set(41, 0, 0, &FamilyId);
    F(kUI).Set(4, 0, 0, &Thumbs);
    F(kThumbs).Set(7, "ddx", 0, &FamilyThumbnail);
    F(kManager).Set(22, "dx", 0, &FindFactory);
    F(kFactory).Set(4, "ddxdd", 0, &CreateInstance);
    F(kFactory).Set(6, "pp", 0, &WriteResource);
    F(kResource).Set(0, "dx", 0, &QueryResource);
    F(kResource).Set(3, "x", 0, &ResourceKey);
    F(kResource).Set(4, "x", 0, &SetKeyArgument);
    F(kBuffer).Set(5, "p", 1u);
    F(kPackage).Set(23, "xx", 0, &NewRecord);
    F(kPackage).Set(24, "p", 1u);
    F(kImporter).Set(5, "p", 0, &Export);
    for (unsigned i : {unsigned(kNeighborContext), unsigned(kFamilyContext)}) {
        F(i).Set(13, "p");
        F(i).Set(15, "d");
        F(i).Set(16, "p");
        F(i).Set(22, "d");
    }
    F(kNeighborContext).Set(24, "x", 0, &Resolved16);
    F(kNeighborContext).Set(27, "d", 0, &IsResolved);
    F(kNeighborContext).Set(30, "x", 0, &CopyAll);
}

// ---- the catalogue and the runs ----

struct Built : Catalog {
};

enum class Op { CopyLot, CopyFamily };

Blob RunSide(difftest::Context &ctx, Op op, uint32_t seed, int side)
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kCom;
    std::mt19937 r(seed * 13 + 1);
    gSeed.hood = r() % 10 != 0;
    gSeed.families = r() % 8 != 0;
    gSeed.neighbors = true;
    gSeed.unidentified84 = r() % 4 != 0;
    gSeed.genetic = r() % 4 != 0;
    gSeed.ui = r() % 6 != 0;
    gSeed.thumbs = r() % 5 != 0;
    gTexts[0].FromChar("Q:\\lots\\old.package");
    gTexts[1].FromChar("Name");
    gTexts[2].FromChar("");
    op == Op::CopyLot ? ConfigureLot() : ConfigureFamily();
    const uint32_t lot = r() % 8, source = 0x100 + r() % 3, group = 0x200 + r() % 3;
    void *package = r() % 8 ? &F(kPackage) : nullptr;
    auto *segment = static_cast<ifaces::cIGZPersistDBSegment *>(package);
    Built catalog;
    Face *face = &catalog;
    IdList ids, resolved;
    if (r() % 2) ids.push_back(7), resolved.push_back(8);
    gDraw.seed(seed * 17 + 5);

    uint32_t result = 0;
    if (op == Op::CopyLot) {
        if (side == 0)
            result = ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, void *)>(0x4c31e0)(
                face, lot, source, group, package);
        else if (side == 1)
            result = catalog.CopyLotToPackage(lot, source, group, segment);
        else
            result = CA::CopyLotToPackage(face, nullptr, lot, source, group, segment);
    } else {
        if (side == 0)
            result = ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, void *, IdList *, IdList *)>(
                0x4c2c40)(face, lot, source, group, package, &ids, &resolved);
        else if (side == 1)
            result = catalog.CopyFamilyToPackage(lot, source, group, segment, &ids, &resolved);
        else
            result = CA::CopyFamilyToPackage(face, nullptr, lot, source, group, segment, &ids, &resolved);
    }

    Blob b{result & 0xff};
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    b.push_back(uint32_t(ids.size()));
    b.insert(b.end(), ids.begin(), ids.end());
    b.push_back(uint32_t(resolved.size()));
    b.insert(b.end(), resolved.begin(), resolved.end());
    svcfx::CaptureFakes(b);
    return b;
}

void Run(difftest::Context &ctx, Op op, const char *what, uint32_t seeds)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kSys));
    globals.Set(0x10cc288, &F(kGlobals)); // the TS globals' cache (TSGlobals, 0x20ddfb)
    shape::StandIn ui(0x20e031, &GetUIServiceManager, &StandUIServices);
    for (uint32_t seed = 0; seed < seeds; ++seed) {
        const Blob original = RunSide(ctx, op, seed, 0);
        for (int side = 1; side < 3; ++side) {
            const Blob ours = RunSide(ctx, op, seed, side);
            if (!svcfx::Same(ctx, original, ours, what, seed) && ctx.failures.size() <= 3) {
                size_t i = 0;
                while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
                fprintf(stderr, "%s seed %u side %d: first difference at %zu\n", what, seed, side, i);
                for (size_t k = i > 24 ? i - 24 : 0; k < i + 8 && k < original.size() && k < ours.size(); ++k)
                    fprintf(stderr, "%5zu %08x %08x\n", k, original[k], ours[k]);
            }
        }
    }
}

} // namespace lotslots_test

DIFF_TEST(LotCatalog_CopyLotToPackage, 0x4c31e0)
{
    using namespace lotslots_test;
    Run(ctx, Op::CopyLot, "CopyLotToPackage", 2000);
}

DIFF_TEST(LotCatalog_CopyFamilyToPackage, 0x4c2c40)
{
    using namespace lotslots_test;
    Run(ctx, Op::CopyFamily, "CopyFamilyToPackage", 2000);
}
