// cTSLotCatalog differential tests of the lot import: CopyPackageToLot (0x4c4020) and PlaceLot (0x4c7a60). Side 0 is
// the original, side 1 our class, side 2 the hook adapter; CopyPackageToLot does not read the catalogue. The lot's
// file, the persist system, the COM registry, the globals, the inventories and every object they hand out are svcfx
// fakes that log their calls (keys, the signature's bytes and the stream's metadata variant by contents); draws
// decide every answer, alike on both sides.
// Narrowings: the TS globals are always there; the neighbourhood answers the same within a seed; the original
// dereferences these unchecked, so no run answers null: the object definition table and the inventory it creates to
// read the package's. The metadata variant the game allocates is compared by value, type and reference count, not by
// its vtable or padding, and the test frees it.
// PlaceLot: its CopyPackageToLot (tested above) is a logging stand-in, as are GetLot's call (then run for real) and
// the family import 0x4c4ed0 (tests/world_lot_catalog_family.cpp); RemoveLot and PostCatalogMessage run for real,
// the message compared by type and reference count. Further narrowings there (unchecked): the lot record it creates
// and the segment it opens are never null.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZMessage2Standard.h"
#include "rz/GameAllocator.h"
#include "rz/cRZString.h"
#include "ts/cTSLotCatalog.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <random>
#include <vector>

namespace lotimport_test {

using Catalog = cTSLotCatalog;
using CA = cTSLotCatalogAdapters;
using Face = cITSLotCatalog;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

using KeyList = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;
using SegmentList = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;

enum : unsigned {
    kSys = 0, kCom, kGlobals, kHood, kDefs, kFile, kTrans, kSegment, kSignature, kRecord, kStream, kInventory,
    kRead, kToken0, kToken1, kToken2,
};
constexpr uint32_t kEvKey = 0x6b650000, kEvText = 0x74780000, kEvVariant = 0x76610000;

std::mt19937 gDraw;
uint32_t Draw(uint32_t n) { return uint32_t(gDraw() % n); }
// A byte answer: al alone counts, so a "no" now and then has bits above it.
uint32_t Answer(uint32_t noOneIn) { return Draw(noOneIn) ? 0x101 : 0x200; }

bool gNoHood;
void *gTokens[4];  // the package inventory's tokens, then its entries
void *gEntries[4];
uint32_t gTokenCount, gEntryCount;

void LogKey(uint32_t at)
{
    const auto *k = reinterpret_cast<const cGZPersistResourceKey *>(uintptr_t(at));
    Ev(kEvKey);
    Ev(k->type);
    Ev(k->group);
    Ev(k->instance);
    Ev(k->resource);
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

uint32_t KeysOfFile(Obj *, uint32_t *a) // (list, filter)
{
    auto *keys = reinterpret_cast<KeyList *>(uintptr_t(a[0]));
    for (uint32_t i = 0, n = Draw(4); i < n; ++i) keys->push_back({0x500 + i, 0x600 + Draw(3), Draw(9), Draw(2)});
    return Draw(3);
}
uint32_t DeleteRecord(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return Answer(3);
}
uint32_t OpenRecord(Obj *, uint32_t *a) // (key, out, mode)
{
    LogKey(a[0]);
    const bool signature = reinterpret_cast<const cGZPersistResourceKey *>(uintptr_t(a[0]))->type == 0x45585069;
    if (!Hand(signature ? kSignature : kRecord, a[1], signature ? 2 : 6)) return 0x200;
    return 0x101;
}
uint32_t CreateRecord(Obj *, uint32_t *a)
{
    LogKey(a[0]);
    return Hand(kSignature, a[1], 4) ? 0x101 : 0x200;
}
uint32_t WriteBytes(Obj *, uint32_t *a) // (data, size)
{
    Ev(kEvText);
    Ev(a[1]);
    const auto *bytes = reinterpret_cast<const uint8_t *>(uintptr_t(a[0]));
    for (uint32_t i = 0; i < a[1] && i < 16; ++i) Ev(bytes[i]);
    return 1;
}
uint32_t SegmentsOfGroup(Obj *, uint32_t *a) // (group, out)
{
    auto *segments = reinterpret_cast<SegmentList *>(uintptr_t(a[1]));
    for (uint32_t i = 0, n = Draw(3); i < n; ++i)
        segments->emplace_back(static_cast<cIGZUnknown *>(static_cast<void *>(&F(kSegment))));
    return 0;
}
uint32_t ClassObject(Obj *, uint32_t *a) // (class, iid, out)
{
    switch (a[0]) {
    case 0xedbf32a7: return Hand(kTrans, a[2], 8);
    case 0x0aba73af: return Hand(kRead, a[2], kAlways);
    default: return 0;
    }
}
uint32_t KeyTranslation(Obj *, uint32_t *) { return P(&F(kTrans)) + 4; }
uint32_t Hood(Obj *, uint32_t *) { return gNoHood ? 0 : P(&F(kHood)); }
uint32_t Defs(Obj *, uint32_t *) { return P(&F(kDefs)); }
uint32_t LotInventory(Obj *, uint32_t *) { return Draw(6) ? P(&F(kInventory)) : 0; }
uint32_t FindObject(Obj *, uint32_t *) { return Draw(3) ? P(&F(kDefs)) : 0; }
uint32_t TokenGuid(Obj *, uint32_t *) { return Draw(3) ? 0x1000 + Draw(4) : 0; }
uint32_t QueryStream(Obj *, uint32_t *a) { return Hand(kStream, a[1], 5); } // (iid, out)
uint32_t StreamVersion(Obj *, uint32_t *a)
{
    auto *version = reinterpret_cast<uint32_t *>(uintptr_t(a[0]));
    Ev(*version);
    if (Draw(2)) *version = 0xc0 + Draw(16);
    return Answer(3);
}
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
uint32_t Reads(Obj *, uint32_t *) { return Answer(3); }
void Out(uint32_t at, void *const *value) { *reinterpret_cast<void *const **>(uintptr_t(at)) = value; }
uint32_t TokensBegin(Obj *, uint32_t *a) { Out(a[0], gTokens); return a[0]; }
uint32_t TokensEnd(Obj *, uint32_t *a) { Out(a[0], gTokens + gTokenCount); return a[0]; }
uint32_t EntriesBegin(Obj *, uint32_t *a) { Out(a[0], gEntries); return a[0]; }
uint32_t EntriesEnd(Obj *, uint32_t *a) { Out(a[0], gEntries + gEntryCount); return a[0]; }

void ConfigureFakes()
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kCom;
    Obj &sys = F(kSys);
    sys.Set(38, "pppd", 1u);
    sys.Set(48, "dx", 0, &SegmentsOfGroup);
    sys.Set(52, 0u);
    sys.Set(53, 0u);
    F(kCom).Set(3, "ddx", 0, &ClassObject);
    F(kGlobals).Set(6, 0, 0, &Hood);
    F(kGlobals).Set(24, 0, 0, &Defs);
    F(kHood).Set(37, "d", 0, &LotInventory);
    F(kDefs).Set(14, "d", 0, &FindObject);
    Obj &file = F(kFile);
    file.Set(10, 0u);
    file.Set(19, "xd", 0, &KeysOfFile);
    file.Set(22, "xxd", 0, &OpenRecord);
    file.Set(23, "xx", 0, &CreateRecord);
    file.Set(24, "p", 1u);
    file.Set(26, "x", 0, &DeleteRecord);
    F(kTrans).Set(3, 0, 0, &KeyTranslation);
    F(kTrans).Set(4, "dd");
    F(kSignature).Set(6, 0u);
    F(kSignature).Set(9, "xd", 0, &WriteBytes);
    F(kRecord).Set(0, "dx", 0, &QueryStream);
    F(kStream).Set(9, "x", 0, &StreamVersion);
    F(kStream).Set(19, "x", 0, &Metadata);
    F(kInventory).Set(9, "d");
    F(kInventory).Set(10, 0u);
    F(kInventory).Set(15, "p");
    F(kInventory).Set(32, "p");
    F(kRead).Set(4, "p", 0, &Reads);
    F(kRead).Set(28, "x", 0, &TokensBegin);
    F(kRead).Set(29, "x", 0, &TokensEnd);
    F(kRead).Set(42, "x", 0, &EntriesBegin);
    F(kRead).Set(43, "x", 0, &EntriesEnd);
    for (unsigned t : {kToken0, kToken1, kToken2}) F(t).Set(6, 0, 0, &TokenGuid);
}

struct Built : Catalog {
};

void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
void *__cdecl GameNew(size_t n) { return ::operator new(n); }

Blob RunSide(difftest::Context &ctx, uint32_t seed, int side)
{
    ConfigureFakes();
    std::mt19937 r(seed * 13 + 1);
    gNoHood = r() % 7 == 0;
    gTokenCount = r() % 4;
    gEntryCount = r() % 4;
    for (uint32_t i = 0; i < 4; ++i) {
        gTokens[i] = &F(kToken0 + r() % 3);
        gEntries[i] = &F(kToken0 + r() % 3);
    }
    Built catalog;
    Face *face = &catalog;
    auto *file = r() % 9 ? static_cast<ifaces::cIGZPersistDBSegment *>(static_cast<void *>(&F(kFile))) : nullptr;
    const uint32_t lotNumber = r() % 40, packageGroup = 0x700 + r() % 3, lotGroup = 0x800 + r() % 3;
    gDraw.seed(seed * 17 + 5);
    svcfx::gEv.clear();

    bool result;
    if (side == 0)
        result = ctx.Original<bool(__thiscall *)(void *, uint32_t, uint32_t, uint32_t, void *)>(0x4c4020)(
            face, lotNumber, packageGroup, lotGroup, file);
    else if (side == 1)
        result = catalog.CopyPackageToLot(lotNumber, packageGroup, lotGroup, file);
    else
        result = CA::CopyPackageToLot(face, nullptr, lotNumber, packageGroup, lotGroup, file);

    Blob b{result};
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::CaptureFakes(b);
    return b;
}

// ---- PlaceLot ----

namespace place {

enum : unsigned { kController = 16, kHoodInfo, kLotInfo, kSeg, kSegFace, kSaveInfo };

void LogString(uint32_t at)
{
    const char *text = reinterpret_cast<const cRZString *>(uintptr_t(at))->mString.c_str();
    Ev(kEvText);
    Ev(uint32_t(std::strlen(text)));
    for (const char *p = text; *p; ++p) Ev(uint8_t(*p));
}
void LogList(uint32_t at)
{
    const auto *list = reinterpret_cast<const std::vector<void *, GZServiceAllocator<void *>> *>(uintptr_t(at));
    Ev(uint32_t(list->size()));
    for (void *item : *list) Ev(svcfx::Norm(P(item)));
}

bool gNoController;
uint32_t Controller(Obj *, uint32_t *) { return gNoController ? 0 : P(&F(kController)); }
uint32_t HoodInfo(Obj *, uint32_t *) { return P(&F(kHoodInfo)); }
uint32_t NextNumber(Obj *, uint32_t *) { return 40 + Draw(5); }
uint32_t Format(Obj *, uint32_t *a) // (out, number, info)
{
    char text[32];
    std::snprintf(text, sizeof(text), "N001_Lot%u.package", a[1]);
    reinterpret_cast<cIGZString *>(uintptr_t(a[0]))->FromChar(text);
    return 1;
}
uint32_t FileName(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return 0;
}
uint32_t GroupOfPath(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return 0x100 + Draw(5);
}
uint32_t OpenSegment(Obj *, uint32_t *a) // (iid, out, mode, folder, name, create, share)
{
    LogString(a[3]);
    LogString(a[4]);
    Hand(kSeg, a[1], kAlways);
    return 0;
}
uint32_t Flush(Obj *, uint32_t *a)
{
    LogList(a[0]);
    Ev(F(kSegFace).refs);
    return 1;
}
uint32_t Commit(Obj *, uint32_t *a)
{
    LogList(a[0]);
    return 1;
}
uint32_t Release_(Obj *, uint32_t *a) // (name, flag)
{
    LogString(a[0]);
    return 1;
}
uint32_t Face_(Obj *, uint32_t *) { return P(&F(kSegFace)); }
uint32_t Classes(Obj *, uint32_t *a) // (class, iid, out)
{
    Ev(a[1]);
    switch (a[0]) {
    case 0x0bf999e7: return Hand(kLotInfo, a[2], kAlways);
    case 0xcdcbe0e3: return Hand(kSaveInfo, a[2], 5);
    default: return 0;
    }
}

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
    char text[64];
    va_list args;
    va_start(args, fmt);
    std::vsnprintf(text, sizeof(text), fmt, args);
    va_end(args);
    self->mString = text;
    return self;
}
bool __fastcall StandPost(void *, void *, cIGZMessage2 *message, bool urgent)
{
    message->AddRef();
    const uint32_t refs = message->Release();
    Ev(message->GetType());
    Ev(refs * 2 + urgent);
    return true;
}
Catalog *gCatalog;
bool __fastcall StandImport(Catalog *self, void *, cITSLotCatalogEntry *entry, void *segment, uint32_t lotGroup,
                            uint32_t argument)
{
    Ev(0x4c4ed0);
    Ev(self == gCatalog);
    Ev(entry->GetLotId());
    Ev(svcfx::Norm(P(segment)));
    Ev(lotGroup);
    Ev(argument);
    return true;
}

struct Placing : Built {
    cITSLotCatalogEntry *GetLot(bool secondList, uint32_t index) override
    {
        Ev(0x609);
        Ev(secondList * 100 + index);
        return Catalog::GetLot(secondList, index);
    }
    bool CopyPackageToLot(uint32_t lotNumber, uint32_t packageGroup, uint32_t lotGroup,
                          ifaces::cIGZPersistDBSegment *lotFile) override
    {
        Ev(0x610);
        Ev(lotNumber);
        Ev(packageGroup);
        Ev(lotGroup);
        Ev(svcfx::Norm(P(lotFile)));
        return Draw(2) != 0;
    }
};

void Configure()
{
    ConfigureFakes();
    Obj &sys = F(kSys);
    sys.Set(11, "x", 0, &GroupOfPath);
    sys.Set(22, "dxdxxdd", 0, &OpenSegment);
    sys.Set(25, "xd", 0, &Release_);
    sys.Set(49, "x", 0, &Flush);
    sys.Set(50, "xd", 0, &Commit);
    F(kCom).Set(3, "ddx", 0, &Classes);
    F(kGlobals).Set(23, 0, 0, &Controller);
    F(kHood).Set(68, 0, 0, &NextNumber);
    F(kHood).Set(69, "xdp", 0, &Format);
    F(kController).Set(6, 0, 0, &HoodInfo);
    F(kLotInfo).Set(6, "x", 0, &FileName);
    F(kLotInfo).Set(17, "d");
    F(kSeg).Set(3, 0, 0, &Face_);
    F(kSaveInfo).Set(3, 0u);
    F(kSaveInfo).Set(10, "dd", 1u);
}

Blob RunSide(difftest::Context &ctx, uint32_t seed, int side)
{
    Configure();
    std::mt19937 r(seed * 19 + 3);
    gNoHood = r() % 10 == 0;
    gNoController = r() % 10 == 0;
    const bool secondList = r() % 3 == 0, keep = r() % 3 == 0, temporary = r() % 3 == 0;
    const uint32_t index = r() % 4, argument = r();
    Placing catalog;
    gCatalog = &catalog;
    for (auto *list : {&catalog.mLots, &catalog.mSecondLots})
        for (uint32_t i = 0, n = r() % 5; i < n; ++i) {
            cRZAutoRefCount<cITSLotCatalogEntry> entry(new cTSLotCatalogEntry);
            entry->SetLotId(100 * (list == &catalog.mSecondLots) + i + 7);
            entry->SetIndex(int32_t(i));
            list->push_back(entry);
        }
    gDraw.seed(seed * 17 + 5);
    svcfx::gEv.clear();

    ifaces::cITSLotInfo *lot = nullptr;
    cITSFamily **familyOut = reinterpret_cast<cITSFamily **>(uintptr_t(argument));
    Face *face = &catalog;
    bool result;
    if (side == 0)
        result = ctx.Original<bool(__thiscall *)(void *, bool, bool, uint32_t, bool, void *, void *)>(0x4c7a60)(
            face, secondList, keep, index, temporary, &lot, familyOut);
    else if (side == 1)
        result = catalog.PlaceLot(secondList, keep, index, temporary, &lot, familyOut);
    else
        result = CA::PlaceLot(face, nullptr, secondList, keep, index, temporary, &lot, familyOut);

    Blob b{result, svcfx::Norm(P(lot))};
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    for (auto *list : {&catalog.mLots, &catalog.mSecondLots}) {
        b.push_back(uint32_t(list->size()));
        for (const auto &e : *list) b.insert(b.end(), {e->GetLotId(), uint32_t(e->GetIndex())});
    }
    svcfx::CaptureFakes(b);
    catalog.mLots.clear();
    catalog.mSecondLots.clear();
    return b;
}

} // namespace place

} // namespace lotimport_test

DIFF_TEST(LotCatalog_CopyPackageToLot, 0x4c4020)
{
    using namespace lotimport_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kSys));
    globals.Set(0x10cc288, &F(kGlobals)); // the TS globals' cache (TSGlobals, 0x20ddfb)
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    for (uint32_t seed = 0; seed < 3000; ++seed) {
        const Blob original = RunSide(ctx, seed, 0);
        for (int side = 1; side < 3; ++side) {
            const Blob ours = RunSide(ctx, seed, side);
            if (!svcfx::Same(ctx, original, ours, "CopyPackageToLot", seed) && ctx.failures.size() <= 3) {
                size_t i = 0;
                while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
                fprintf(stderr, "seed %u side %d: first difference at %zu of %zu/%zu\n", seed, side, i,
                        original.size(), ours.size());
                for (size_t k = i > 24 ? i - 24 : 0; k < i + 8 && k < original.size() && k < ours.size(); ++k)
                    fprintf(stderr, "%5zu %08x %08x\n", k, original[k], ours[k]);
            }
        }
    }
}

DIFF_TEST(LotCatalog_PlaceLot, 0x4c7a60)
{
    using namespace lotimport_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kSys));
    globals.Set(0x10cc288, &F(kGlobals));
    void *vtable[14] = {};
    vtable[4] = reinterpret_cast<void *>(&place::StandPost);
    void **server = vtable;
    globals.Set(svcfx::kMessageServerCell, &server);
    // The constant prefix string the image's static initialiser builds at 0x10134e4.
    cRZString *prefix = ctx.image.At<cRZString>(0x10134e4);
    uint8_t saved[sizeof(cRZString)];
    std::memcpy(saved, prefix, sizeof(saved));
    ::new (prefix) cRZString("cx_");
    {
        shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf),
                                    &place::StandSprintf);
        shape::StandIn option(0x1d0c00, &appinit::GetAppOptionText, &place::StandOption);
        shape::StandIn import(0x4c4ed0, &cTSLotCatalog::ImportLotFamily, &place::StandImport);
        shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
        shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
        for (uint32_t seed = 0; seed < 2000; ++seed) {
            const Blob original = place::RunSide(ctx, seed, 0);
            for (int side = 1; side < 3; ++side) {
                const Blob ours = place::RunSide(ctx, seed, side);
                if (!svcfx::Same(ctx, original, ours, "PlaceLot", seed) && ctx.failures.size() <= 3) {
                    size_t i = 0;
                    while (i < original.size() && i < ours.size() && original[i] == ours[i]) ++i;
                    fprintf(stderr, "seed %u side %d: first difference at %zu of %zu/%zu\n", seed, side, i,
                            original.size(), ours.size());
                    for (size_t k = i > 24 ? i - 24 : 0; k < i + 8 && k < original.size() && k < ours.size(); ++k)
                        fprintf(stderr, "%5zu %08x %08x\n", k, original[k], ours[k]);
                }
            }
        }
    }
    prefix->~cRZString();
    std::memcpy(static_cast<void *>(prefix), saved, sizeof(saved));
}
