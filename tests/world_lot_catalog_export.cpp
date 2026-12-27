// cTSLotCatalog differential tests of the lot export: AddNeighborhoodLot (0x4c1240) and WriteLotPackage (0x4c20e0).
// Side 0 is the original, side 1 our class, side 2 the hook adapter. The persist system, the COM registry, the globals
// and every object they hand out are svcfx fakes that log their calls (keys, strings and segment lists by contents);
// draws decide every answer, alike on both sides. The catalogue's own virtual operations (CopyLotToPackage,
// CopyFamilyToPackage, GetFreePackageName, GetCharacterName), which have their own tests, are stand-ins that log their
// arguments; AddLotPackage and PostCatalogMessage run for real on each side.
// Narrowings: the original dereferences these unchecked, so no run answers null: the family manager, the neighbour
// manager, each neighbour, the object definition table, a selector's source file and a character's opened segment.
// The messages are compared by type and reference count. Heap blocks of the std containers are not compared (the retired
// list is local to the function).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/GameAllocator.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSLotCatalog.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace lotexport_test {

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
using RawList = std::vector<void *, GZServiceAllocator<void *>>;

enum : unsigned {
    kSys = 0, kCom, kGlobals, kHood, kLot, kFamilies, kFamily, kNeighbors, kNeighbor, kDefs, kSelector, kSource,
    kPackage, kCharacter, kSaveInfo, kTrans, kSegment, kManager, kFile, kRecord, kInfo, kSerial,
};
constexpr uint32_t kEvKey = 0x6b650000, kEvText = 0x74780000, kEvList = 0x6c690000, kEvOwn = 0x6f770000;

std::mt19937 gDraw;
uint32_t Draw(uint32_t n) { return uint32_t(gDraw() % n); }

uint32_t Norm(const void *p) { return svcfx::Norm(P(p)); }

void LogKey(uint32_t at)
{
    const auto *k = reinterpret_cast<const cGZPersistResourceKey *>(uintptr_t(at));
    Ev(kEvKey);
    Ev(k->type);
    Ev(k->group);
    Ev(k->instance);
    Ev(k->resource);
}
void LogChars(const char *text)
{
    Ev(kEvText);
    Ev(uint32_t(std::strlen(text)));
    for (const char *p = text; *p; ++p) Ev(uint8_t(*p));
}
void LogString(const cIGZString *s) { LogChars(static_cast<const cRZString *>(s)->mString.c_str()); }
void LogString(uint32_t at) { LogChars(reinterpret_cast<const cRZString *>(uintptr_t(at))->mString.c_str()); }
void LogSegments(uint32_t at)
{
    const auto *list = reinterpret_cast<const RawList *>(uintptr_t(at));
    Ev(kEvList);
    Ev(uint32_t(list->size()));
    for (void *segment : *list) Ev(Norm(segment));
}

uint32_t Hand(unsigned target, uint32_t out, uint32_t failOneIn)
{
    if (Draw(failOneIn) == 0) return 0;
    Obj &o = F(target);
    ++o.refs;
    *reinterpret_cast<void **>(uintptr_t(out)) = &o;
    return 1;
}
constexpr uint32_t kAlways = 0x7fffffff;

// ---- the persist system ----

uint32_t Manager(Obj *, uint32_t *) { return P(&F(kManager)); }
uint32_t GroupOfChars(Obj *, uint32_t *a)
{
    LogChars(reinterpret_cast<const char *>(uintptr_t(a[0])));
    return 0x100 + Draw(3);
}
uint32_t GroupOfPath(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return 0x100 + Draw(3);
}
uint32_t DeleteKey(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return 1;
}
uint32_t OpenSegment(Obj *, uint32_t *a) // (iid, out, mode, folder, name, create, share)
{
    LogString(a[3]);
    LogString(a[4]);
    const char *name = reinterpret_cast<const cRZString *>(uintptr_t(a[4]))->mString.c_str();
    if (name[0] == '#') return Hand(kCharacter, a[1], kAlways) ? 0 : 1;
    return Hand(kPackage, a[1], 6) ? 0 : 0x80004005;
}
uint32_t Flushes(Obj *, uint32_t *a)
{
    LogSegments(a[0]);
    return 1;
}
uint32_t Commits(Obj *, uint32_t *a) // (segments, guard)
{
    LogSegments(a[0]);
    return 1;
}
uint32_t SegmentsOfGroup(Obj *, uint32_t *a) // (group, out)
{
    auto *segments = reinterpret_cast<SegmentList *>(uintptr_t(a[1]));
    for (uint32_t i = 0, n = Draw(3); i < n; ++i)
        segments->emplace_back(static_cast<cIGZUnknown *>(static_cast<void *>(&F(kSegment))));
    return 0;
}
uint32_t OpenRecord(Obj *, uint32_t *a) { return Hand(kRecord, a[4], 8); } // (file, type, instance, iid, out, status)

// ---- the globals and what they hand out ----

bool gNoFamily;
uint32_t Hood(Obj *, uint32_t *) { return P(&F(kHood)); }
uint32_t Families(Obj *, uint32_t *) { return P(&F(kFamilies)); }
uint32_t Neighbors(Obj *, uint32_t *) { return P(&F(kNeighbors)); }
uint32_t Defs(Obj *, uint32_t *) { return P(&F(kDefs)); }
uint32_t Lot(Obj *, uint32_t *) { return Draw(8) ? P(&F(kLot)) : 0; }
uint32_t Info(Obj *, uint32_t *) { return Draw(4) ? P(&F(kInfo)) : 0; }
cRZString *gLotFile;
uint32_t LotFile(Obj *, uint32_t *) { return P(gLotFile); }
uint32_t LotNumber(Obj *, uint32_t *) { return 3 + Draw(3); }
uint32_t FindFamily(Obj *, uint32_t *) { return gNoFamily ? 0 : P(&F(kFamily)); }
// -1 too: the member attribute is sign-extended before the comparison.
uint32_t FamilyId(Obj *, uint32_t *) { return Draw(3) ? 41 : Draw(2) ? 40 : 0xffffffff; }
uint32_t Neighbor(Obj *, uint32_t *) { return P(&F(kNeighbor)); }
uint32_t NeighborId(Obj *, uint32_t *) { return 0x7fff0000 | (Draw(3) ? 20 + Draw(4) : 0x8001); }
uint32_t Guid(Obj *, uint32_t *) { return 0x1000 + Draw(4); }
uint32_t Attribute(Obj *, uint32_t *) { return 0x12340000 | (Draw(2) ? 41 : Draw(2) ? 0xffff : 40); }
uint32_t FindSelector(Obj *, uint32_t *) { return Draw(6) ? P(&F(kSelector)) : 0; }
uint32_t Closed(Obj *, uint32_t *) { return Draw(5) ? 0x100 : 1; }
uint32_t SourceRef(Obj *, uint32_t *) { return P(&F(kSource)); }
uint32_t SourceGroup(Obj *, uint32_t *) { return 0x300 + Draw(3); }
uint32_t SourcePath(Obj *, uint32_t *a)
{
    reinterpret_cast<cIGZString *>(uintptr_t(a[0]))->FromChar("Q:\\characters\\c.package");
    return 0;
}
uint32_t KeyTranslation(Obj *, uint32_t *) { return P(&F(kTrans)) + 4; }
uint32_t Resources(Obj *, uint32_t *a)
{
    LogSegments(a[0]);
    return 1;
}
uint32_t ClassObject(Obj *, uint32_t *a) // (class, iid, out)
{
    switch (a[0]) {
    case 0xcdcbe0e3: return Hand(kSaveInfo, a[2], 5);
    case 0xedbf32a7: return Hand(kTrans, a[2], 12);
    case 0x0b54e37d: return Hand(kFile, a[2], 10);
    case 0x6c589723: return Hand(kInfo, a[2], 10);
    default: return 0;
    }
}
uint32_t BindFile(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return Draw(10) ? 0 : 0x80004005;
}
uint32_t Serializable(Obj *, uint32_t *) { return P(&F(kSerial)); }
uint32_t Reads(Obj *, uint32_t *) { return Draw(8) ? 1 : 0; }
uint32_t PackedGroup(Obj *, uint32_t *) { return Draw(2) ? 0x12345 : 0xfffe; }

void ConfigureFakes()
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kCom;
    Obj &sys = F(kSys);
    sys.Set(3, 0, 0, &Manager);
    sys.Set(5, "pdxdd", 0u);
    sys.Set(10, "x", 0, &GroupOfChars);
    sys.Set(11, "x", 0, &GroupOfPath);
    sys.Set(14, "d", 0, &PackedGroup);
    sys.Set(17, "x", 0, &DeleteKey);
    sys.Set(22, "dxdxxdd", 0, &OpenSegment);
    sys.Set(36, "pdd", 0u);
    sys.Set(38, "pppd", 1u);
    sys.Set(45, "p", 1u);
    sys.Set(48, "dx", 0, &SegmentsOfGroup);
    sys.Set(49, "x", 0, &Flushes);
    sys.Set(50, "xd", 0, &Commits);
    sys.Set(52, 0u);
    sys.Set(53, 0u);
    sys.Set(69, "pdddxd", 0, &OpenRecord);
    F(kCom).Set(3, "ddx", 0, &ClassObject);
    Obj &globals = F(kGlobals);
    globals.Set(6, 0, 0, &Hood);
    globals.Set(9, 0, 0, &Families);
    globals.Set(10, 0, 0, &Neighbors);
    globals.Set(24, 0, 0, &Defs);
    F(kHood).Set(57, "d", 0, &Lot);
    F(kLot).Set(4, 0, 0, &Info);
    F(kLot).Set(8, 0, 0, &LotFile);
    F(kLot).Set(18, 0, 0, &LotNumber);
    F(kFamilies).Set(10, "d", 0, &FindFamily);
    F(kFamilies).Set(14, "p", 1u);
    F(kFamily).Set(41, 0, 0, &FamilyId);
    F(kFamily).Set(43, "d");
    F(kNeighbors).Set(16, "dd", 0, &Neighbor);
    F(kNeighbors).Set(22, "pd", 1u);
    F(kNeighbors).Set(23, "xd", 0, &Resources);
    F(kNeighbor).Set(8, 0, 0, &NeighborId);
    F(kNeighbor).Set(15, 0, 0, &Guid);
    F(kNeighbor).Set(16, "d", 0, &Attribute);
    F(kDefs).Set(14, "d", 0, &FindSelector);
    F(kSelector).Set(39, 0, 0, &Closed);
    F(kSelector).Set(67, 0, 0, &SourceRef);
    F(kSource).Set(11, 0, 0, &SourceGroup);
    F(kSource).Set(12, "x", 0, &SourcePath);
    F(kCharacter).Set(4, 0u);
    F(kCharacter).Set(10, 0u);
    F(kSaveInfo).Set(3, 0u);
    F(kSaveInfo).Set(10, "dd", 1u);
    F(kTrans).Set(3, 0, 0, &KeyTranslation);
    F(kTrans).Set(4, "dd");
    F(kManager).Set(30, "p", 1u);
    F(kFile).Set(6, "xd", 0, &BindFile);
    F(kInfo).Set(37, 0, 0, &Serializable);
    F(kSerial).Set(4, "p", 0, &Reads);
}

// ---- stand-ins ----

uint8_t __cdecl StandOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Ev(0x1d0c00);
    Ev(id);
    Ev(a * 100 + b * 10 + uint32_t(mask + 1));
    out->FromChar("Q:\\lots\\");
    return 1;
}
uint8_t __cdecl StandEnsure(cRZString *path)
{
    Ev(0x1c5031);
    LogString(P(path));
    return 1;
}
cRZString *__cdecl StandSprintf(cRZString *self, const char *fmt, ...)
{
    char text[256];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    self->mString = text;
    return self;
}
void *__cdecl StandUIServices() { return nullptr; }
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
bool __fastcall StandPost(void *, void *, cIGZMessage2 *message, bool urgent)
{
    message->AddRef();
    const uint32_t refs = message->Release();
    Ev(message->GetType());
    Ev(refs * 2 + urgent);
    return true;
}

// The constant prefix string the image's static initialiser builds at 0x10134e4.
struct PrefixString {
    uint8_t saved[sizeof(cRZString)];
    cRZString *at;
    explicit PrefixString(difftest::Context &ctx) : at(ctx.image.At<cRZString>(0x10134e4))
    {
        std::memcpy(saved, at, sizeof(saved));
        ::new (at) cRZString("cx_");
    }
    ~PrefixString()
    {
        at->~cRZString();
        std::memcpy(static_cast<void *>(at), saved, sizeof(saved));
    }
};

// ---- the catalogue ----

struct Built : Catalog {
    void GetFreePackageName(cIGZString *name, int32_t *number) override
    {
        Ev(kEvOwn + 11);
        Ev(uint32_t(*number));
        name->FromChar("cx_00000007");
        if (Draw(5)) *number = 7;
    }
    void GetCharacterName(cIGZString *character, uint32_t id, cIGZString *out) override
    {
        Ev(kEvOwn + 12);
        LogString(character);
        Ev(id);
        char text[32];
        std::snprintf(text, sizeof(text), "#%u", id);
        out->FromChar(text);
    }
    bool CopyLotToPackage(uint32_t lotNumber, uint32_t sourceGroup, uint32_t packageGroup,
                          ifaces::cIGZPersistDBSegment *package) override
    {
        Ev(kEvOwn + 13);
        Ev(lotNumber);
        Ev(sourceGroup);
        Ev(packageGroup);
        Ev(Norm(package));
        return Draw(2) != 0;
    }
    bool CopyFamilyToPackage(uint32_t familyId, uint32_t sourceGroup, uint32_t packageGroup,
                             ifaces::cIGZPersistDBSegment *package, IdList *ids, IdList *resolved) override
    {
        Ev(kEvOwn + 14);
        Ev(familyId);
        Ev(sourceGroup);
        Ev(packageGroup);
        Ev(Norm(package));
        Ev(uint32_t(ids->size() * 100 + resolved->size()));
        for (uint32_t i = 0, n = Draw(4); i < n; ++i) ids->push_back(12 + Draw(5));
        // Members: some of the ids NeighborId answers, a negative one among them.
        for (uint32_t id : {20u, 21u, 22u, 23u, 0xffff8001u})
            if (Draw(2)) resolved->push_back(id);
        return Draw(2) != 0;
    }
};

enum class Op { Add, Write };

Blob RunSide(difftest::Context &ctx, Op op, uint32_t seed, int side)
{
    ConfigureFakes();
    std::mt19937 r(seed * 13 + 1);
    gNoFamily = r() % 5 == 0;
    cRZString lotFile("Q:\\lots\\N001_Lot3.package");
    gLotFile = &lotFile;
    Built catalog;
    if (r() % 6 == 0) { // the number the export takes is already listed: the package does not list
        cRZAutoRefCount<cITSLotCatalogEntry> entry(new cTSLotCatalogEntry);
        entry->SetLotId(7);
        catalog.mLots.push_back(entry);
    }
    const uint32_t lotNumber = r() % 2 ? 7 : r() % 6;
    cRZString packageName("cx_00000009");
    gDraw.seed(seed * 17 + 5);
    svcfx::gEv.clear();

    uint32_t result = 0;
    Face *face = &catalog;
    if (op == Op::Add) {
        if (side == 0)
            result = ctx.Original<bool(__thiscall *)(void *, uint32_t)>(0x4c1240)(face, lotNumber);
        else if (side == 1)
            result = catalog.AddNeighborhoodLot(lotNumber);
        else
            result = CA::AddNeighborhoodLot(face, nullptr, lotNumber);
    } else {
        auto *lot = static_cast<ifaces::cITSLotInfo *>(static_cast<void *>(&F(kLot)));
        if (side == 0)
            ctx.Original<void(__thiscall *)(void *, void *, cRZString *)>(0x4c20e0)(&catalog, lot, &packageName);
        else if (side == 1)
            catalog.WriteLotPackage(lot, &packageName);
        else
            CA::WriteLotPackage(&catalog, nullptr, lot, &packageName);
    }

    Blob b{result & 0xff};
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    b.push_back(uint32_t(catalog.mLots.size()));
    for (const auto &e : catalog.mLots)
        b.insert(b.end(), {e->GetLotId(), uint32_t(e->GetIndex()), e->GetSortRank(), Norm(e->GetBaseLotInfo())});
    svcfx::CaptureFakes(b);
    catalog.mLots.clear();
    catalog.mSecondLots.clear();
    return b;
}

void Run(difftest::Context &ctx, Op op, const char *what, uint32_t seeds)
{
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kSys));
    globals.Set(0x10cc288, &F(kGlobals)); // the TS globals' cache (TSGlobals, 0x20ddfb)
    void *vtable[14] = {};
    vtable[4] = reinterpret_cast<void *>(&StandPost);
    void **server = vtable;
    globals.Set(svcfx::kMessageServerCell, &server);
    PrefixString prefix(ctx);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::StandIn option(0x1d0c00, &appinit::GetAppOptionText, &StandOption);
    shape::StandIn ensure(0x1c5031, &folders::EnsureDirectory, &StandEnsure);
    shape::StandIn ui(0x20e031, &GetUIServiceManager, &StandUIServices);
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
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

} // namespace lotexport_test

DIFF_TEST(LotCatalog_AddNeighborhoodLot, 0x4c1240)
{
    using namespace lotexport_test;
    Run(ctx, Op::Add, "AddNeighborhoodLot", 1500);
}

DIFF_TEST(LotCatalog_WriteLotPackage, 0x4c20e0)
{
    using namespace lotexport_test;
    Run(ctx, Op::Write, "WriteLotPackage", 3000);
}
