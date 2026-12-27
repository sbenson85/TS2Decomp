// cTSLotCatalog differential tests of the operations that build and delete catalogue entries: AddEntry (0x4c46b0),
// AddLotPackage (0x4c4cd0), ScanLotPackages (slot 5, 0x4c6750) and DeleteLotData (0x4c73b0). The scan runs over a
// scripted file system (the FindFirstFile imports) and a stood-in option list. Side 0 is a catalogue carrying the
// game's vtables run through the original, side 1 our class, side 2 the hook adapter. The persist system, the COM
// registry and every object they hand out are svcfx fakes that log their calls (keys and strings by contents); the
// entries are real (the game's on side 0, ours otherwise) and are read back through their interface. Draws decide
// every answer, alike on both sides.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "ts/cTSAppCommonImpl.h"
#include "gz/cGZPersistResourceManager.h"
#include "rz/DirectoryScan.h"
#include "rz/GameAllocator.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cTSLotCatalog.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

namespace lotops_test {

using Catalog = cTSLotCatalog;
using CA = cTSLotCatalogAdapters;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

using KeyList = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;
using SegmentList = std::vector<cRZAutoRefCount<cIGZUnknown>, GZServiceAllocator<cRZAutoRefCount<cIGZUnknown>>>;
using IdList = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;

enum : unsigned {
    kSys = 0, kMgr, kCom, kFile, kRecord, kInfo, kSerial, kTexts, kFamily, kBuffer, kPicture, kSim, kUI, kThumbs,
    kThumb, kSeg, kOpened, kImporter, kContext, kGlobals, kFamilies, kGroupSeg,
};
constexpr uint32_t kEvKey = 0x6b650000, kEvText = 0x74780000;

std::mt19937 gDraw;
uint32_t Draw(uint32_t n) { return uint32_t(gDraw() % n); }
bool gNoThumbs; // the UI service manager has no thumbnail service (asked twice: a constant per seed)
bool gNoUI;     // 0x20e031 answers no service manager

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
void LogString(uint32_t at) { LogChars(reinterpret_cast<const cRZString *>(uintptr_t(at))->mString.c_str()); }

// Hands `target` out through *out (counted) unless the draw says no; the answer is whether it did.
uint32_t Hand(unsigned target, uint32_t out, uint32_t failOneIn)
{
    if (Draw(failOneIn) == 0) return 0;
    Obj &o = F(target);
    ++o.refs;
    *reinterpret_cast<void **>(uintptr_t(out)) = &o;
    return 1;
}

// ---- the persist system ----

uint32_t Manager(Obj *, uint32_t *) { return P(&F(kMgr)); }
uint32_t GetResource(Obj *, uint32_t *a) // (key, iid, out, 0, 0)
{
    LogKey(a[0]);
    const unsigned target = a[1] == 0xfb4cb0de ? kTexts : a[1] == 0x7ab5bcbb ? kFamily : kBuffer;
    if (Hand(target, a[2], 5)) return 1;
    // Now and then a failing call still leaves an object in *out: only the answer says whether it was found.
    if (Draw(3) == 0) Hand(target, a[2], 0x7fffffff);
    return 0;
}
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
uint32_t PackedGroup(Obj *, uint32_t *) { return Draw(2) ? 0x12345 : 0xfffe; }
uint32_t HasSegment(Obj *, uint32_t *a) // (folder, file, flag)
{
    LogString(a[0]);
    LogString(a[1]);
    return Draw(2) ? 0x101 : 0x200; // al alone is the answer
}
uint32_t OpenSegment(Obj *, uint32_t *a) // (iid, out, mode, folder, file, create, share)
{
    LogString(a[3]);
    LogString(a[4]);
    return Hand(kOpened, a[1], 3) ? 0 : 0x80004005;
}
uint32_t ReleaseSegments(Obj *, uint32_t *a) // (file, flag)
{
    LogString(a[0]);
    return 1;
}
uint32_t ListKeys(Obj *, uint32_t *a) // (keys, group, type)
{
    auto *keys = reinterpret_cast<KeyList *>(uintptr_t(a[0]));
    const unsigned n = Draw(4) ? Draw(3) : 0;
    for (unsigned i = 0; i < n; ++i) keys->push_back({a[2], a[1], 0x40 + Draw(4), Draw(2)});
    return n;
}
uint32_t SegmentsOfGroup(Obj *, uint32_t *a) // (group, out)
{
    auto *segments = reinterpret_cast<SegmentList *>(uintptr_t(a[1]));
    const unsigned n = Draw(3) == 0 ? 1 : 0;
    for (unsigned i = 0; i < n; ++i)
        segments->emplace_back(static_cast<cIGZUnknown *>(static_cast<void *>(&F(kGroupSeg))));
    return 0;
}
uint32_t OpenRecord(Obj *, uint32_t *a) { return Hand(kRecord, a[4], 5); } // (file, type, instance, iid, out, status)
uint32_t ReadFromSegment(Obj *, uint32_t *) { return Draw(3) ? 0 : 1 + Draw(2); } // any non-zero is a failure
uint32_t FindSegment(Obj *, uint32_t *a) // (key, out)
{
    LogKey(a[0]);
    return Hand(kSeg, a[1], 4);
}

// ---- COM and the objects it makes ----

uint32_t ClassObject(Obj *, uint32_t *a) // (class, iid, out)
{
    unsigned target = kFile;
    switch (a[0]) {
    case 0x6c589723: target = kInfo; break;
    case 0x53494d49: target = kSim; break;
    case 0x4db5c310: target = kImporter; break;
    default: break;
    }
    return Hand(target, a[2], 6);
}
uint32_t BindFile(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return Draw(5) ? 0 : 0x80004005;
}
uint32_t Serializable(Obj *, uint32_t *) { return P(&F(kSerial)); }
uint32_t Succeeds(Obj *, uint32_t *) { return Draw(5) ? 1 : 0; }
uint32_t TextArgument(Obj *, uint32_t *a)
{
    LogString(a[0]);
    return 0;
}
cRZString gTexts[3];
uint32_t GetText(Obj *, uint32_t *) { return P(&gTexts[Draw(3)]); }
uint32_t MemberCount(Obj *, uint32_t *) { return Draw(4); }
uint32_t MemberId(Obj *, uint32_t *a) { return 10 + (a[0] * 3 + Draw(3)) % 6; }
uint32_t QueryBuffer(Obj *, uint32_t *a) { return Hand(kPicture, a[1], 4); } // (iid, out)
uint32_t LotValue(Obj *, uint32_t *) { return Draw(2) ? 0x1234 : 0xfffffff0; }
uint32_t Thumbs(Obj *, uint32_t *) { return gNoThumbs ? 0 : P(&F(kThumbs)); }
uint32_t Thumbnail(Obj *, uint32_t *a) { return Hand(kThumb, a[3], 3); } // (group, info, iid, out)
uint32_t ReadRecord(Obj *, uint32_t *a) { return Hand(kContext, a[3], 4); } // (segment, class, iid, out)
uint32_t CopyAll(Obj *, uint32_t *a)
{
    auto *ids = reinterpret_cast<IdList *>(uintptr_t(a[0]));
    const unsigned n = Draw(4);
    for (unsigned i = 0; i < n; ++i) ids->push_back(12 + Draw(5));
    return 0;
}
uint32_t SourceKey(Obj *, uint32_t *a) { return Draw(3) ? 0xffffffff : 20 + a[0] % 4; }
uint32_t Families(Obj *, uint32_t *) { return P(&F(kFamilies)); }

void *__cdecl StandUIServices()
{
    Ev(0x20e031);
    return gNoUI ? nullptr : &F(kUI);
}

void ConfigureFakes()
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kCom;
    Obj &sys = F(kSys);
    sys.Set(3, 0, 0, &Manager);
    sys.Set(5, "xdxdd", 0, &GetResource);
    sys.Set(10, "x", 0, &GroupOfChars);
    sys.Set(11, "x", 0, &GroupOfPath);
    sys.Set(14, "d", 0, &PackedGroup);
    sys.Set(18, "xxd", 0, &HasSegment);
    sys.Set(22, "dxdxxdd", 0, &OpenSegment);
    sys.Set(25, "xd", 0, &ReleaseSegments);
    sys.Set(36, "xdd", 0, &ListKeys);
    sys.Set(48, "dx", 0, &SegmentsOfGroup);
    sys.Set(69, "pdddxx", 0, &OpenRecord);
    sys.Set(73, "ppdd", 0, &ReadFromSegment);
    F(kMgr).Set(34, "xx", 0, &FindSegment);
    F(kCom).Set(3, "ddx", 0, &ClassObject);
    F(kFile).Set(6, "xd", 0, &BindFile);
    F(kInfo).Set(37, 0, 0, &Serializable);
    F(kInfo).Set(17, "x", 0, &TextArgument);
    F(kInfo).Set(20, "x", 0, &TextArgument);
    F(kSerial).Set(4, "p", 0, &Succeeds);
    F(kTexts).Set(6, "dd", 0, &GetText);
    F(kFamily).Set(24, "d", 0, &MemberCount);
    F(kFamily).Set(27, "d", 0, &MemberId);
    F(kFamily).Set(32, "dd", 0, &Succeeds);
    F(kFamily).Set(36, 0, 1u);
    F(kBuffer).Set(4, "dx", 0, &QueryBuffer);
    F(kSim).Set(40, "d", 0, &LotValue);
    F(kUI).Set(4, 0, 0, &Thumbs);
    F(kThumbs).Set(44, "dpdx", 0, &Thumbnail);
    F(kImporter).Set(3, "pddx", 0, &ReadRecord);
    F(kContext).Set(30, "x", 0, &CopyAll);
    F(kContext).Set(33, "d", 0, &SourceKey);
    F(kGlobals).Set(9, 0, 0, &Families);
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
void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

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

// ---- the file system and the folder list the scan reads ----

struct Found {
    std::string name;
    DWORD attributes;
};
std::map<std::string, std::vector<Found>> gTree; // directory (ending in '\\') -> entries
std::vector<std::string> gPermanentFolders;
struct Search {
    std::vector<Found> found;
    size_t next = 0;
};
std::map<uintptr_t, Search> gSearches;
uintptr_t gNextHandle;

void Fill(WIN32_FIND_DATAA *data, const Found &entry)
{
    std::memset(data, 0, sizeof(*data));
    data->dwFileAttributes = entry.attributes;
    std::memcpy(data->cFileName, entry.name.c_str(), entry.name.size());
}
HANDLE WINAPI FakeFindFirst(const char *pattern, WIN32_FIND_DATAA *data)
{
    LogChars(pattern);
    const std::string text = pattern;
    const size_t cut = text.rfind('\\');
    if (cut == std::string::npos) return INVALID_HANDLE_VALUE;
    const auto dir = gTree.find(text.substr(0, cut + 1));
    if (dir == gTree.end()) return INVALID_HANDLE_VALUE;
    const std::string mask = text.substr(cut + 1);
    Search search;
    for (const Found &entry : dir->second) {
        const size_t tail = mask.size() - 1; // "*suffix"
        if (mask == "*" || (mask[0] == '*' && entry.name.size() >= tail &&
                            entry.name.compare(entry.name.size() - tail, tail, mask, 1) == 0))
            search.found.push_back(entry);
    }
    if (search.found.empty()) return INVALID_HANDLE_VALUE;
    Fill(data, search.found[0]);
    search.next = 1;
    const uintptr_t handle = ++gNextHandle;
    gSearches[handle] = search;
    return reinterpret_cast<HANDLE>(handle);
}
BOOL WINAPI FakeFindNext(HANDLE handle, WIN32_FIND_DATAA *data)
{
    Search &search = gSearches[reinterpret_cast<uintptr_t>(handle)];
    if (search.next >= search.found.size()) return FALSE;
    Fill(data, search.found[search.next++]);
    return TRUE;
}
BOOL WINAPI FakeFindClose(HANDLE handle)
{
    Ev(0xc105e);
    gSearches.erase(reinterpret_cast<uintptr_t>(handle));
    return TRUE;
}

uint8_t __cdecl StandOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    Ev(0x1d0c60);
    Ev(id);
    Ev(a * 100 + b * 10 + uint32_t(mask + 1));
    auto *folders = static_cast<ts::OptionStringList *>(list);
    for (const std::string &folder : gPermanentFolders) folders->push_back(ts::OptionString(folder.c_str()));
    return 1;
}

// Lot packages under the stood-in lots folder (numbered names, near misses and others) and up to two permanent folders.
void BuildTree(std::mt19937 &r)
{
    static const char *const kLots[] = {
        "cx_00000001.package", "cx_00000004.package", "cx_00000007.package", "cx_00000000.package",
        "cx_00000120.package", "zz_00000002.package", "cx_0000000a.package", "cx_a0000003.package",
        "cx_0000003.package", "cx_000000005.package", "cx_ 0000006.package", "readme.txt",
        "cx_00000008_Permanent.package", "cx_00000009.PKG",
    };
    static const char *const kPermanent[] = {"One_Permanent.package", "cx_00000011_Permanent.package",
                                             "Two.package", "Three_Permanent.package"};
    gTree.clear();
    gPermanentFolders.clear();
    gSearches.clear();
    gNextHandle = 0;
    std::vector<Found> &lots = gTree["Q:\\lots\\"];
    for (uint32_t n = r() % 7; n > 0; --n) lots.push_back({kLots[r() % std::size(kLots)], 0x20});
    for (uint32_t i = 0, n = r() % 3; i < n; ++i) {
        const std::string folder = i ? "R:\\more\\" : "P:\\keep\\";
        gPermanentFolders.push_back(folder);
        for (uint32_t k = r() % 4; k > 0; --k) gTree[folder].push_back({kPermanent[r() % std::size(kPermanent)], 0x20});
    }
}

// ---- the catalogue ----

struct Built : Catalog {
};

Built *MakeCatalog(difftest::Context &ctx, int side, std::mt19937 &r)
{
    Built *catalog = new Built;
    if (side != 1) {
        const void *base = ctx.image.At<void>(Catalog::kOriginalVTable);
        const void *face = ctx.image.At<void>(Catalog::kOriginalCatalogVTable);
        std::memcpy(static_cast<void *>(catalog), &base, 4);
        std::memcpy(reinterpret_cast<uint8_t *>(catalog) + 8, &face, 4);
    }
    // A few lots already there (ours: the entry needs no more than its lot id and rank).
    for (int which = 0; which < 2; ++which) {
        Catalog::EntryList &list = which ? catalog->mSecondLots : catalog->mLots;
        const uint32_t n = r() % 4;
        for (uint32_t i = 0; i < n; ++i) {
            cRZAutoRefCount<cITSLotCatalogEntry> entry(new cTSLotCatalogEntry);
            entry->SetLotId(r() % 6);
            entry->SetSortRank(uint16_t(r() % 3 ? r() % 4 : 0xffff));
            entry->SetIndex(int32_t(list.size()));
            list.push_back(entry);
        }
    }
    return catalog;
}

uint32_t Norm(const void *p) { return svcfx::Norm(P(p)); }

void DumpCatalog(Blob &b, Built *catalog)
{
    for (const Catalog::EntryList *list : {&catalog->mLots, &catalog->mSecondLots}) {
        b.push_back(0xaaaa0000 + uint32_t(list->size()));
        for (const auto &e : *list) {
            cITSLotCatalogEntry *entry = e.Get();
            b.insert(b.end(), {uint32_t(entry->GetIndex()), entry->GetLotId(), uint32_t(entry->GetValue()),
                               entry->GetSortRank(), Norm(entry->GetBaseLotInfo()), Norm(entry->GetFamily()),
                               Norm(entry->GetPicture()), Norm(entry->GetThumbnail())});
            // The game's entries share our layout, so the count reads alike on every side.
            b.push_back(static_cast<cTSLotCatalogEntry *>(entry)->mRefCount);
        }
    }
}

void Flush(Blob &b)
{
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}

enum class Op { AddEntry, AddLotPackage, ScanLotPackages, DeleteLotData };

Blob RunSide(difftest::Context &ctx, Op op, uint32_t seed, int side)
{
    ConfigureFakes();
    std::mt19937 r(seed * 13 + 1);
    gNoUI = r() % 6 == 0;
    gNoThumbs = r() % 5 == 0;
    gTexts[0].FromChar("Name");
    gTexts[1].FromChar("");
    gTexts[2].FromChar("A description");
    Blob b;
    Built *catalog = MakeCatalog(ctx, side, r);
    const uint32_t lot = r() % 8;
    const bool second = r() % 2 != 0, sort = r() % 2 != 0;
    static const char *const kPackages[] = {"C:\\lots\\cx_00000003.package", "", "D:\\x"};
    const char *package = kPackages[r() % 3];
    BuildTree(r);
    gDraw.seed(seed * 17 + 5);
    svcfx::gEv.clear();
    uint32_t result = 0;
    switch (op) {
    case Op::AddEntry:
        if (side == 0)
            result = ctx.Original<bool(__thiscall *)(void *, uint32_t, const char *, bool, bool)>(0x4c46b0)(
                catalog, lot, package, second, sort);
        else if (side == 1)
            result = catalog->AddEntry(lot, package, second, sort);
        else
            result = CA::AddEntry(catalog, nullptr, lot, package, second, sort);
        break;
    case Op::AddLotPackage:
        if (side == 0)
            result = ctx.Original<bool(__thiscall *)(void *, uint32_t, bool)>(0x4c4cd0)(catalog, lot, sort);
        else if (side == 1)
            result = catalog->AddLotPackage(lot, sort);
        else
            result = CA::AddLotPackage(catalog, nullptr, lot, sort);
        break;
    case Op::ScanLotPackages:
        if (side == 0)
            ctx.Original<void(__thiscall *)(void *)>(0x4c6750)(static_cast<cITSLotCatalog *>(catalog));
        else if (side == 1)
            catalog->ScanLotPackages();
        else
            CA::ScanLotPackages(catalog, nullptr);
        break;
    case Op::DeleteLotData:
        if (side == 0)
            ctx.Original<void(__thiscall *)(void *, uint32_t)>(0x4c73b0)(catalog, lot);
        else if (side == 1)
            catalog->DeleteLotData(lot);
        else
            CA::DeleteLotData(catalog, nullptr, lot);
        break;
    }
    b.push_back(result & 0xff);
    Flush(b);
    DumpCatalog(b, catalog);
    svcfx::CaptureFakes(b);
    catalog->mLots.clear();
    catalog->mSecondLots.clear();
    delete catalog;
    Flush(b);
    svcfx::CaptureFakes(b);
    return b;
}

void Run(difftest::Context &ctx, Op op, const char *what, uint32_t seeds)
{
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

// Everything the three operations share: the fakes in the game's globals and the stand-ins.
struct World {
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    PrefixString prefix;
    shape::StandIn sprintfStand;
    shape::StandIn option;
    shape::StandIn ui;
    shape::CodePatch gameNew, gameDelete;
    explicit World(difftest::Context &ctx)
        : prefix(ctx),
          sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf),
          option(0x1d0c00, &appinit::GetAppOptionText, &StandOption),
          ui(0x20e031, &GetUIServiceManager, &StandUIServices),
          gameNew(0x824632, reinterpret_cast<const void *>(&GameNew)),
          gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete))
    {
        globals.Set(svcfx::kPersistCell, &F(kSys));
        globals.Set(0x10cc288, &F(kGlobals)); // the TS globals' cache (TSGlobals, 0x20ddfb)
    }
};

} // namespace lotops_test

DIFF_TEST(LotCatalog_AddEntry, 0x4c46b0)
{
    using namespace lotops_test;
    World world(ctx);
    Run(ctx, Op::AddEntry, "AddEntry", 1500);
}

DIFF_TEST(LotCatalog_AddLotPackage, 0x4c4cd0)
{
    using namespace lotops_test;
    World world(ctx);
    Run(ctx, Op::AddLotPackage, "AddLotPackage", 1000);
}

DIFF_TEST(LotCatalog_DeleteLotData, 0x4c73b0)
{
    using namespace lotops_test;
    World world(ctx);
    Run(ctx, Op::DeleteLotData, "DeleteLotData", 1500);
}

DIFF_TEST(LotCatalog_ScanLotPackages, 0x4c6750)
{
    using namespace lotops_test;
    World world(ctx);
    shape::StandIn optionList(0x1d0c60, &appinit::GetAppOptionList, &StandOptionList);
    void **first = ctx.image.At<void *>(0xd9a1f8), **close = ctx.image.At<void *>(0xd9a1f4);
    void **next = ctx.image.At<void *>(dscan::kIatFindNextFileA);
    void *const saved[] = {*first, *close, *next};
    *first = reinterpret_cast<void *>(&FakeFindFirst);
    *close = reinterpret_cast<void *>(&FakeFindClose);
    *next = reinterpret_cast<void *>(&FakeFindNext);
    *ctx.image.At<void *>(0x10cb618) = nullptr; // no FindFirstFileW / FindNextFileW
    *ctx.image.At<void *>(dscan::kFindNextFileWPointer) = nullptr;
    Run(ctx, Op::ScanLotPackages, "ScanLotPackages", 1500);
    *first = saved[0];
    *close = saved[1];
    *next = saved[2];
}
