// cTSLotCatalog differential tests of the import of a lot's family: ImportLotFamily (0x4c4ed0) and the key filter it
// hands the lot's file (0x4c4660). Side 0 is the original, side 1 our class, side 2 the hook adapter. The globals, the
// persist system, the COM registry, the lot's file, the managers, the import records, families, neighbours and
// selectors are svcfx fakes that log their calls (keys and strings by contents); draws decide every answer, alike on
// both sides. GetCharacterName is a logging override (tested in world_lot_catalog_ops.cpp); the GUID translation's
// read and write (0xc0b669, 0xc0b7e4) are stand-ins that log its pairs.
// Narrowings (the original dereferences these unchecked, so no run answers null or nothing): the new family
// CreateFamily hands out, the importer, both import records, the family's first listed id (0x4c4ed0 reads it without a
// size check), the package's family resource, the object file ref, and the neighbour import record's and kept record's
// resource faces. The third byte-sized `visited` word of a GUID pair is not compared (both leave padding).
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "ts/ObjectSaveTypeTable.h"
#include "ts/cTSLotCatalog.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <random>
#include <set>
#include <vector>

namespace lotfamily_test {

using Catalog = cTSLotCatalog;
using Face = cITSLotCatalog;
using CA = cTSLotCatalogAdapters;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

using KeyList = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;
using IdList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
using AdoptedSet = std::set<cIGZUnknown *, std::less<cIGZUnknown *>, GZServiceAllocator<cIGZUnknown *>>;

enum : unsigned {
    kSys, kCom, kGlobals, kHood, kFamilies, kDefs, kNeighbors, kImporter, kFamCtx, kNbrCtx, kKeptCtx, kFamily,
    kNewFamily, kShared, kLoaded, kClone, kNeighbor, kRecord, kPackage, kRef, kMisc, kLot, kMgr, kRes,
};
constexpr uint32_t kEvKey = 0x6b650000, kEvText = 0x74780000;

std::mt19937 gDraw;
uint32_t Draw(uint32_t n) { return uint32_t(gDraw() % n); }
uint32_t gMissing;     // the global (by slot) that is null this run, or 0
uint32_t gListed;      // how often the family record listed its ids
uint32_t gResource;    // whose resource face kRes stands for
uint32_t gFamilyId;    // the package family's id
bool gNoKeys;

void LogKey(const void *at)
{
    const auto *k = static_cast<const cGZPersistResourceKey *>(at);
    Ev(kEvKey);
    Ev(k->type);
    Ev(k->group);
    Ev(k->instance);
    Ev(k->resource);
}
template <class T> T *Ptr(uint32_t at) { return reinterpret_cast<T *>(uintptr_t(at)); }
void LogChars(const char *text)
{
    Ev(kEvText);
    Ev(uint32_t(std::strlen(text)));
    for (const char *p = text; *p; ++p) Ev(uint8_t(*p));
}
void LogString(uint32_t at) { LogChars(Ptr<const cRZString>(at)->mString.c_str()); }

uint32_t Hand(unsigned target, uint32_t out, uint32_t failOneIn)
{
    if (failOneIn && Draw(failOneIn) == 0) return 0;
    Obj &o = F(target);
    ++o.refs;
    *Ptr<void *>(out) = &o;
    return 1;
}
uint32_t Guid() { return 20 + Draw(6); }

// ---- the globals ----

template <unsigned Target, uint32_t Slot> uint32_t Global(Obj *, uint32_t *)
{
    return gMissing == Slot ? 0 : P(&F(Target));
}
// The two optional tables: there or not for a whole run (each is asked for twice).
bool gOptional[2];
template <unsigned Index> uint32_t Optional(Obj *, uint32_t *) { return gOptional[Index] ? P(&F(kHood)) : 0; }
// The data container face (QueryInterface) of a table.
uint32_t Container(Obj *self, uint32_t *a) // (iid, out)
{
    if (Draw(4) == 0) return 0;
    ++self->refs;
    *Ptr<void *>(a[1]) = self;
    return 1;
}

// ---- the persist system and the resource manager ----

uint32_t ListKeys(Obj *, uint32_t *a) // (keys, group, type)
{
    auto *keys = Ptr<KeyList>(a[0]);
    const unsigned n = gNoKeys ? 0 : 1 + Draw(2);
    for (unsigned i = 0; i < n; ++i) keys->push_back({a[2], a[1] + Draw(2), 0x40 + Draw(4), Draw(2)});
    return n;
}
uint32_t GetResource(Obj *, uint32_t *a) // (key, iid, out, 0, 0)
{
    LogKey(Ptr<void>(a[0]));
    if (a[1] != 0x3b43bf8a) return Hand(kFamily, a[2], 0);
    return Hand(kRecord, a[2], 3);
}
uint32_t OpenSegment(Obj *, uint32_t *a) // (iid, out, mode, folder, file, create, share)
{
    LogString(a[3]);
    LogString(a[4]);
    return 0x5a5a00 | Hand(kPackage, a[1], 6); // the answer is a byte: the upper ones are whatever eax held
}
uint32_t ReleaseSegments(Obj *, uint32_t *a) // (file, flag)
{
    LogString(a[0]);
    return 1;
}
uint32_t Manager(Obj *, uint32_t *) { return P(&F(kMgr)); }
uint32_t FindKept(Obj *, uint32_t *a) // (key, iid, out, 0, 0)
{
    LogKey(Ptr<void>(a[0]));
    return Hand(kKeptCtx, a[2], 3);
}
uint32_t KeyArgument(Obj *, uint32_t *a)
{
    LogKey(Ptr<void>(a[0]));
    return 1;
}

// ---- COM ----

uint32_t ClassObject(Obj *, uint32_t *a) // (class, iid, out)
{
    switch (a[0]) {
    case 0x4db5c310: return Hand(kImporter, a[2], 0);
    case 0xcdcbe0e3: return Hand(kRef, a[2], 4); // save info
    case 0x0b54e37d: return Hand(kRef, a[2], 0); // object file ref
    default: Ev(0xbad); return 0;
    }
}
uint32_t ReadRecord(Obj *, uint32_t *a) // (segment, class, iid, out)
{
    return Hand(a[1] == 0x6db6f410 ? kFamCtx : kNbrCtx, a[3], 0);
}

// ---- the import records and their resource faces ----

uint32_t ListedIds(Obj *, uint32_t *a)
{
    auto *ids = Ptr<IdList>(a[0]);
    const unsigned n = gListed++ == 0 ? 1 + Draw(2) : Draw(3);
    for (unsigned i = 0; i < n; ++i) ids->push_back(0x300 + Draw(4));
    return 0;
}
uint32_t AllIds(Obj *, uint32_t *a)
{
    auto *ids = Ptr<IdList>(a[0]);
    const unsigned n = Draw(4);
    for (unsigned i = 0; i < n; ++i) ids->push_back(Draw(5) ? 12 + Draw(5) : 0xfffffff0 + Draw(3));
    return 0;
}
uint32_t SourceKey(Obj *, uint32_t *) { return Draw(3) ? Guid() : 0xffffffff; }
uint32_t Mapped(Obj *, uint32_t *a) // (id, out): sometimes unknown, leaving *out
{
    if (Draw(4) == 0) return 0;
    *Ptr<uint32_t>(a[1]) = 0x500 + Draw(6);
    return 1;
}
uint32_t Resolved(Obj *, uint32_t *) { return Draw(2) ? 0x101 : 0x200; } // al alone is the answer
uint32_t ResourceFace(Obj *self, uint32_t *)
{
    gResource = self->id;
    return P(&F(kRes));
}
uint32_t GetKey(Obj *, uint32_t *a)
{
    *Ptr<cGZPersistResourceKey>(a[0]) = {0x700 + gResource, 0x701, 0x702 + gResource, 0x703};
    Ev(gResource);
    return a[0];
}
uint32_t SetKey(Obj *, uint32_t *a)
{
    Ev(gResource);
    LogKey(Ptr<void>(a[0]));
    return 1;
}

// ---- families ----

uint32_t CreateFamily(Obj *, uint32_t *a) // (out, flag)
{
    Hand(kNewFamily, a[0], 0);
    return 1;
}
uint32_t MemberCount(Obj *, uint32_t *) { return Draw(4); }
uint32_t MemberId(Obj *, uint32_t *) { return Guid(); }
uint32_t FamilyId(Obj *, uint32_t *) { return gFamilyId; }
uint32_t NewMemberCount(Obj *, uint32_t *) { return Draw(5); }
uint32_t gMemberId;
uint32_t MemberSlot(Obj *, uint32_t *)
{
    gMemberId = Guid();
    return Draw(5) ? P(&gMemberId) : 0;
}

// ---- definitions, selectors and neighbours ----

uint32_t FindRecord(Obj *, uint32_t *) { return Draw(3) ? P(&F(kShared)) : 0; }
uint32_t Closed(Obj *, uint32_t *) { return Draw(3) == 0 ? 1 : 0; }
uint32_t SharedSource(Obj *, uint32_t *) { return Draw(4) ? P(&F(kRef)) : 0; }
uint32_t RefGroup(Obj *, uint32_t *) { return Draw(4) ? 0x880 + Draw(3) : 0; }
uint32_t Adopt(Obj *, uint32_t *a) // (group as a pointer, set or null, flag)
{
    Ev(a[0]);
    Ev(a[1] != 0);
    if (!a[1]) return 0;
    auto *adopted = Ptr<AdoptedSet>(a[1]);
    Ev(uint32_t(adopted->size()));
    const uint32_t draw = Draw(6);
    if (draw == 0) return 0;
    adopted->insert(draw == 1 ? nullptr : reinterpret_cast<cIGZUnknown *>(&F(kLoaded)));
    return 0;
}
uint32_t FindNeighbor(Obj *, uint32_t *) { return Draw(4) ? P(&F(kNeighbor)) : 0; }
uint32_t CreateNeighbor(Obj *, uint32_t *a) { return Hand(kNeighbor, a[0], 5); }
uint32_t PersonData(Obj *, uint32_t *) { return P(&F(kClone)); }
uint32_t NeighborId(Obj *self, uint32_t *) { return Draw(4) ? self->id + Draw(3) : 0x8000 + Draw(3); }
uint32_t Attribute(Obj *, uint32_t *) { return Draw(3) ? gFamilyId & 0xffff : Draw(3); }
uint32_t Pet(Obj *, uint32_t *) { return Draw(2); }
uint32_t Guid_(Obj *self, uint32_t *) { return 0x900 + self->id + Draw(3); }
uint32_t NameOut(Obj *, uint32_t *a)
{
    Ptr<cIGZString>(a[0])->FromChar(Draw(2) ? "Ann" : "");
    return 1;
}
uint32_t CatalogNameOut(Obj *, uint32_t *a)
{
    Ptr<cIGZString>(a[0])->FromChar(Draw(2) ? "Lee" : "Smith");
    return 1;
}
uint32_t NameText(Obj *, uint32_t *a)
{
    LogChars(Ptr<const char>(a[0]));
    return 0;
}
uint32_t CatalogResource(Obj *, uint32_t *) { return P(&F(kMisc)); }
uint32_t Definition(Obj *, uint32_t *) { return P(&F(kMisc)); }
uint32_t CloneSource(Obj *, uint32_t *) { return P(&F(kRef)); }
uint32_t Field(Obj *, uint32_t *) { return 0x30 + Draw(4); }

// ---- the lot's file ----

uint32_t Segment(Obj *, uint32_t *) { return P(&F(kLot)); }
// Logs what the filter takes and hands the list a key of the file's own.
uint32_t FileKeys(Obj *, uint32_t *a) // (list, filter)
{
    auto *keys = Ptr<KeyList>(a[0]);
    for (const auto &key : *keys) LogKey(&key);
    auto *filter = Ptr<cIGZPersistResourceKeyFilter>(a[1]);
    for (uint32_t type : {0x46414d49u, 0x8c870733u, 0x3053cf74u, 0x12345678u}) {
        const uint32_t sample[4] = {type, 1, 2, 0xaace2efb};
        Ev(filter->IsKeyIncluded(sample));
    }
    if (Draw(3)) keys->push_back({0x2c310f46, 0x55, Draw(9), 0});
    return 0;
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
uint32_t __cdecl StandOptionSet(uint32_t index)
{
    Ev(0xb394b0);
    Ev(index);
    return Draw(3) == 0 ? 1 : 0;
}
void LogTranslation(uint32_t what, const GUIDTranslation *translation, void *fileRef)
{
    Ev(what);
    Ev(svcfx::Norm(P(fileRef)));
    Ev(translation->mRefCount);
    Ev(uint32_t(translation->mPairs.size()));
    for (const GUIDPair &pair : translation->mPairs) Ev(pair.from), Ev(pair.to);
}
void __fastcall StandRead(GUIDTranslation *translation, void *, void *fileRef)
{
    LogTranslation(0xc0b669, translation, fileRef);
    if (Draw(2)) translation->mPairs.push_back(GUIDPair{Draw(9), Draw(9), 0});
}
void __fastcall StandWrite(GUIDTranslation *translation, void *, void *fileRef)
{
    LogTranslation(0xc0b7e4, translation, fileRef);
}
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

struct Built : Catalog {
    void GetCharacterName(cIGZString *package, uint32_t id, cIGZString *out) override
    {
        Ev(0x4c3c60);
        LogChars(package->ToChar());
        Ev(id);
        char text[32];
        std::snprintf(text, sizeof(text), "Char%u", id);
        out->FromChar(text);
    }
};

void ConfigureFakes()
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kCom;
    Obj &globals = F(kGlobals);
    globals.Set(6, 0, 0, &Global<kHood, 6>);
    globals.Set(9, 0, 0, &Global<kFamilies, 9>);
    globals.Set(10, 0, 0, &Global<kNeighbors, 10>);
    globals.Set(24, 0, 0, &Global<kDefs, 24>);
    globals.Set(28, 0, 0, &Optional<0>);
    globals.Set(29, 0, 0, &Optional<1>);
    for (unsigned table : {unsigned(kHood), unsigned(kFamilies), unsigned(kNeighbors)})
        F(table).Set(0, "dx", 0, &Container);

    Obj &sys = F(kSys);
    sys.Set(3, 0, 0, &Manager);
    sys.Set(5, "xdxdd", 0, &GetResource);
    sys.Set(16, "pp", 1u);
    sys.Set(22, "dxdxxdd", 0, &OpenSegment);
    sys.Set(25, "xd", 0, &ReleaseSegments);
    sys.Set(36, "xdd", 0, &ListKeys);
    F(kMgr).Set(3, "xdxdd", 0, &FindKept);
    F(kMgr).Set(10, "x", 0, &KeyArgument);
    F(kCom).Set(3, "ddx", 0, &ClassObject);

    F(kImporter).Set(3, "pddx", 0, &ReadRecord);
    F(kImporter).Set(4, "p", 1u);
    F(kFamCtx).Set(16, "p");
    F(kFamCtx).Set(21, 0, 0, &ResourceFace);
    F(kFamCtx).Set(22, "d");
    F(kFamCtx).Set(23, "x", 0, &ListedIds);
    F(kFamCtx).Set(24, "dd");
    F(kFamCtx).Set(26, "p");
    for (unsigned context : {unsigned(kNbrCtx), unsigned(kKeptCtx)}) {
        Obj &c = F(context);
        c.Set(16, "p");
        c.Set(21, 0, 0, &ResourceFace);
        c.Set(27, "d", 0, &Resolved);
        c.Set(30, "x", 0, &AllIds);
        c.Set(31, "dd");
        c.Set(32, "dx", 0, &Mapped);
        c.Set(33, "d", 0, &SourceKey);
        c.Set(35, "dd");
        c.Set(36, "dx", 0, &Mapped);
    }
    F(kRes).Set(3, "x", 0, &GetKey);
    F(kRes).Set(4, "x", 0, &SetKey);

    F(kFamilies).Set(13, "xd", 0, &CreateFamily);
    F(kFamilies).Set(17, "ppd", 1u);
    F(kFamilies).Set(18, "pd", 1u);
    F(kFamily).Set(24, "d", 0, &MemberCount);
    F(kFamily).Set(27, "d", 0, &MemberId);
    F(kFamily).Set(32, "dd", 1u);
    F(kFamily).Set(36, 0, 1u);
    F(kFamily).Set(41, 0, 0, &FamilyId);
    F(kNewFamily).Set(24, "d", 0, &NewMemberCount);
    F(kNewFamily).Set(26, "d", 0, &MemberSlot);
    F(kNewFamily).Set(41, 0, 0x777u);

    F(kDefs).Set(14, "d", 0, &FindRecord);
    F(kDefs).Set(25, "xxd", 0, &Adopt);
    F(kDefs).Set(27, "p", 1u);
    F(kShared).Set(39, 0, 0, &Closed);
    F(kShared).Set(67, 0, 0, &SharedSource);
    F(kLoaded).Set(28, 0, 0, &Guid_);
    Obj &clone = F(kClone);
    clone.Set(3, 0u);
    clone.Set(4, 0, 0, &Definition);
    clone.Set(9, "x", 0, &NameText);
    clone.Set(24, "x", 0, &NameOut);
    clone.Set(28, 0, 0, &Guid_);
    clone.Set(49, "x", 0, &CatalogNameOut);
    clone.Set(54, 0, 0, &CatalogResource);
    clone.Set(67, 0, 0, &CloneSource);
    F(kMisc).Set(3, "d", 0, &Field);
    F(kMisc).Set(4, "pd");
    F(kRef).Set(3, 0u);
    F(kRef).Set(5, "dd");
    F(kRef).Set(10, "dd", 1u);
    F(kRef).Set(11, 0, 0, &RefGroup);

    F(kNeighbors).Set(17, "d", 0, &FindNeighbor);
    F(kNeighbors).Set(20, "xdddd", 0, &CreateNeighbor);
    F(kNeighbors).Set(21, "p");
    F(kNeighbors).Set(22, "pd");
    for (unsigned neighbor : {unsigned(kNeighbor), unsigned(kRecord)}) {
        Obj &n = F(neighbor);
        n.Set(5, 0, 0xaabbccddu);
        n.Set(8, 0, 0, &NeighborId);
        n.Set(10, 0, 0, &PersonData);
        n.Set(16, "d", 0, &Attribute);
        n.Set(17, "dd");
        n.Set(23, 0, 0, &Pet);
    }

    F(kPackage).Set(4, 0, 0x999u);
    F(kLot).Set(3, 0, 0, &Segment);
    F(kLot).Set(19, "xx", 0, &FileKeys);
    F(kLot).Set(26, "x", 0, &KeyArgument);
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, int side)
{
    ConfigureFakes();
    std::mt19937 r(seed * 23 + 7);
    static constexpr uint32_t kGlobalSlots[] = {6, 9, 10, 24};
    gMissing = r() % 12 == 0 ? kGlobalSlots[r() % 4] : 0;
    gNoKeys = r() % 12 == 0;
    // Family ids a neighbour's 16-bit attribute can name, one of them only when sign-extended.
    static constexpr uint32_t kFamilyIds[] = {0, 7, 0xfffffff0, 0x8001, 1};
    gFamilyId = kFamilyIds[r() % 5];
    for (bool &there : gOptional) there = r() % 3 != 0;
    gListed = 0;
    gResource = 0;
    Built catalog;
    cRZAutoRefCount<cITSLotCatalogEntry> entry(new cTSLotCatalogEntry);
    entry->SetLotId(r() % 3 ? r() % 100 : 123456);
    const uint32_t lotGroup = 0x4000 + r() % 4;
    gDraw.seed(seed * 29 + 11);
    svcfx::gEv.clear();

    auto *lotFile = reinterpret_cast<ifaces::cITSPersistDBSegmentWithRollback *>(&F(kLot));
    cITSFamily *family = nullptr;
    bool result;
    if (side == 0)
        result = ctx.Original<bool(__thiscall *)(void *, void *, void *, uint32_t, void *)>(0x4c4ed0)(
            &catalog, entry.Get(), lotFile, lotGroup, &family);
    else if (side == 1)
        result = catalog.ImportLotFamily(entry.Get(), lotFile, lotGroup, &family);
    else
        result = CA::ImportLotFamily(&catalog, nullptr, entry.Get(), lotFile, lotGroup, &family);

    Blob b{result, svcfx::Norm(P(family))};
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::CaptureFakes(b);
    return b;
}

} // namespace lotfamily_test

DIFF_TEST(LotCatalog_ImportLotFamily, 0x4c4ed0)
{
    using namespace lotfamily_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kSys));
    globals.Set(0x10cc288, &F(kGlobals)); // the TS globals' cache (TSGlobals, 0x20ddfb)
    // The constant prefix string the image's static initialiser builds at 0x10134e4.
    cRZString *prefix = ctx.image.At<cRZString>(0x10134e4);
    uint8_t saved[sizeof(cRZString)];
    std::memcpy(saved, prefix, sizeof(saved));
    ::new (prefix) cRZString("cx_");
    {
        shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
        shape::StandIn option(0x1d0c00, &appinit::GetAppOptionText, &StandOption);
        shape::StandIn optionSet(0xb394b0, &appinit::IsOptionSet, &StandOptionSet);
        shape::StandIn read(0xc0b669, &GUIDTranslation::ReadFrom, &StandRead);
        shape::StandIn write(0xc0b7e4, &GUIDTranslation::WriteTo, &StandWrite);
        shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
        shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
        for (uint32_t seed = 0; seed < 3000 && ctx.failures.empty(); ++seed) {
            const Blob original = RunSide(ctx, seed, 0);
            for (int side = 1; side < 3; ++side) {
                const Blob ours = RunSide(ctx, seed, side);
                if (!svcfx::Same(ctx, original, ours, "ImportLotFamily", seed) && ctx.failures.size() <= 3) {
                    size_t i = 0;
                    while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
                    fprintf(stderr, "seed %u side %d: first difference at %zu of %zu/%zu\n", seed, side, i,
                            original.size(), ours.size());
                    for (size_t k = i > 40 ? i - 40 : 0; k < i + 16 && k < original.size() && k < ours.size(); ++k)
                        fprintf(stderr, "%5zu %08x %08x\n", k, original[k], ours[k]);
                }
            }
        }
    }
    reinterpret_cast<cRZString *>(prefix)->~cRZString();
    std::memcpy(prefix, saved, sizeof(saved));
}

DIFF_TEST(LotCatalog_ResourceFilter, 0x4c4660)
{
    using namespace lotfamily_test;
    static constexpr uint32_t kTypes[] = {0x8c870733, 0x2c310f46, 0xaace2efb, 0xcdb8bdc4, 0x46414d49, 0x3053cf74};
    const auto original = ctx.Original<bool(__thiscall *)(void *, const uint32_t *)>(0x4c4660);
    cTSLotResourceFilter filter;
    std::mt19937 r(41);
    for (uint32_t i = 0; i < 4000 && ctx.failures.empty(); ++i) {
        uint32_t key[4] = {kTypes[r() % 6], r(), r(), r() % 2 ? 0xaace2efb : r()};
        if (r() % 3 == 0) key[0] += r() % 3 - 1;
        if (r() % 5 == 0) key[3] += r() % 3 - 1;
        const bool expected = original(&filter, key);
        if (filter.IsKeyIncluded(key) != expected ||
            cTSLotResourceFilterAdapters::IsKeyIncluded(&filter, nullptr, key) != expected)
            ctx.Fail("IsKeyIncluded differs for type %08x resource %08x", key[0], key[3]);
    }
}
