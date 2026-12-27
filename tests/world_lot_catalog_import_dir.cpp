// cTSLotCatalog differential tests for the remaining WL-L2d2 pieces:
//   - Create (0x4c3680): allocates 0x24 bytes, constructs cTSLotCatalog, returns the +8 cITSLotCatalog face or null.
//   - FindLotCharacterPackages (0x4c3730): scans a directory for cx_Character_<lotStem>_<8 hex>.package files.
//   - ImportLotPackages (slot 15, 0x4c2c30) -> ImportLotPackagesFromDirectory (0x4c1330): copies numbered lot packages
//     and their character packages into the user's lots folder under freshly allocated package names and flushes each
//     copied lot segment.
//
// Also registers cTSLotCatalog's concrete vtable pairs (0xdcc7a4 at +0, 0xdcc7c4 at +8).
//
// Narrowings:
//   - 0x4c1b8c (ImportLotPackagesFromDirectory) dereferences segInfo returned by
//     GZCOM()->GetClassObject(0x51509ded, 0x51509de7) unchecked (ORIGINAL-BUG), so the fake COM factory always succeeds.
//   - DirectoryScan runs over a scripted file system (FindFirstFileA 0xd9a1f8, FindNextFileA, FindClose 0xd9a1f4,
//     wide pointers 0x10cb618 / kFindNextFileWPointer nulled).
//   - GetAppOptionText (0x1d0c00), FindFreePackageName (0x4c3d50), cRZFile::CopyPath (0x1c0ff8), and the unreplaced
//     file-attribute helper (0x1c3505) are logging stand-ins so no real disk I/O happens.
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"
#include "vt_pairs.h"

#include "app/AppInit.h"
#include "rz/DirectoryScan.h"
#include "rz/PathFileOps.h"
#include "rz/cRZFile.h"
#include "rz/cRZString.h"
#include "ts/cTSLotCatalog.h"

#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <map>
#include <random>
#include <string>
#include <vector>

extern "C" const uint8_t ts2_cTSLotCatalog_vftable;
extern "C" const uint8_t ts2_cTSLotCatalog_catalog_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSLotCatalog_vftable=??_7cTSLotCatalog@@6BcRZUnknown@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSLotCatalog_catalog_vftable=??_7cTSLotCatalog@@6BcITSLotCatalog@@@")

namespace {

const vtpair::Entry kCatalogVtPairs[] = {
    {"cTSLotCatalog", cTSLotCatalog::kOriginalVTable,
     [] { return static_cast<const void *>(&ts2_cTSLotCatalog_vftable); }},
    {"cTSLotCatalog (catalog face)", cTSLotCatalog::kOriginalCatalogVTable,
     [] { return static_cast<const void *>(&ts2_cTSLotCatalog_catalog_vftable); }},
};
REGISTER_VT_PAIRS(kCatalogVtPairs);

} // namespace

namespace lotimportdir_test {

using Catalog = cTSLotCatalog;
using CA = cTSLotCatalogAdapters;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;

enum : unsigned { kSys = 0, kCom, kSegInfo };
constexpr uint32_t kEvText = 0x74780000;

void LogChars(const char *text)
{
    Ev(kEvText);
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; ++i) Ev(uint8_t(text[i]));
}

void LogString(uint32_t at) { LogChars(reinterpret_cast<const cRZString *>(uintptr_t(at))->mString.c_str()); }

void WritePtrOut(uint32_t outAddr, void *ptr)
{
    auto *dst = reinterpret_cast<unsigned char *>(uintptr_t(outAddr));
    std::memcpy(dst, &ptr, sizeof(ptr));
}

// ---- scripted file system ----

struct Found {
    std::string name;
    DWORD attributes;
};
std::map<std::string, std::vector<Found>> gTree;
struct Search {
    std::vector<Found> found;
    size_t next = 0;
};
std::map<uintptr_t, Search> gSearches;
uintptr_t gNextHandle = 0;
int32_t gNextFreePkg = 1;
bool gFailAlloc = false;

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
        const size_t tail = mask.size() - 1;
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

// ---- stand-ins & fakes ----

uint8_t __cdecl StandOption(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Ev(0x1d0c00);
    Ev(id);
    Ev(a * 100 + b * 10 + uint32_t(mask + 1));
    out->FromChar("Q:\\lots\\");
    return 1;
}

void __cdecl StandFindFreePackageName(cIGZString *name, int32_t *number)
{
    Ev(0x4c3d50);
    const int32_t n = gNextFreePkg++;
    char buf[32];
    std::snprintf(buf, sizeof(buf), "cx_%08d", n);
    name->FromChar(buf);
    *number = n;
    Ev(uint32_t(n));
}

bool __cdecl StandCopyPath(const cIGZString &src, const cIGZString &dst, uint8_t overwrite)
{
    Ev(0x1c0ff8);
    LogChars(const_cast<cIGZString &>(src).ToChar());
    LogChars(const_cast<cIGZString &>(dst).ToChar());
    Ev(overwrite);
    return true;
}

uint32_t __cdecl StandSetFileAttributes(cRZString *path, uint32_t attrs, uint32_t flag)
{
    Ev(0x1c3505);
    LogChars(path->ToChar());
    Ev(attrs);
    Ev(flag);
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

void *__cdecl GameNew(size_t n) { return gFailAlloc ? nullptr : ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

uint32_t ComGetClassObject(Obj *, uint32_t *a) // (clsid, iid, out)
{
    Ev(0x1c0003);
    Ev(a[0]);
    Ev(a[1]);
    Obj &info = F(kSegInfo);
    ++info.refs;
    WritePtrOut(a[2], &info);
    return 1;
}

uint32_t SegInfoSetFromFilePath(Obj *, uint32_t *a)
{
    Ev(0x51500a);
    LogString(a[0]);
    return 0;
}

uint32_t SegInfoSetFolderAndName(Obj *, uint32_t *a)
{
    Ev(0x515010);
    LogString(a[0]);
    Ev(a[1]);
    return 0;
}

uint32_t SegInfoChangeFlags(Obj *, uint32_t *a)
{
    Ev(0x515015);
    Ev(a[0]);
    Ev(a[1]);
    return 0;
}

uint32_t PersistFlushSegmentByInfo(Obj *, uint32_t *a)
{
    Ev(0x9af517);
    Ev(a[0] == P(&F(kSegInfo)) ? 1u : 0u);
    return 1;
}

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

struct FsHooks {
    difftest::Context &ctx;
    void *saved[3];
    explicit FsHooks(difftest::Context &c) : ctx(c)
    {
        void **first = ctx.image.At<void *>(0xd9a1f8);
        void **close = ctx.image.At<void *>(0xd9a1f4);
        void **next = ctx.image.At<void *>(dscan::kIatFindNextFileA);
        saved[0] = *first;
        saved[1] = *close;
        saved[2] = *next;
        *first = reinterpret_cast<void *>(&FakeFindFirst);
        *close = reinterpret_cast<void *>(&FakeFindClose);
        *next = reinterpret_cast<void *>(&FakeFindNext);
        *ctx.image.At<void *>(0x10cb618) = nullptr;
        *ctx.image.At<void *>(dscan::kFindNextFileWPointer) = nullptr;
    }
    ~FsHooks()
    {
        *ctx.image.At<void *>(0xd9a1f8) = saved[0];
        *ctx.image.At<void *>(0xd9a1f4) = saved[1];
        *ctx.image.At<void *>(dscan::kIatFindNextFileA) = saved[2];
    }
};

void ConfigureFakes()
{
    svcfx::ResetAll();
    svcfx::gFrameworkIndex = kCom;
    F(kCom).Set(3, "ddx", 0, &ComGetClassObject);
    F(kSegInfo).Set(10, "x", 0, &SegInfoSetFromFilePath);
    F(kSegInfo).Set(16, "xd", 0, &SegInfoSetFolderAndName);
    F(kSegInfo).Set(21, "dd", 0, &SegInfoChangeFlags);
    F(kSys).Set(23, "p", 0, &PersistFlushSegmentByInfo);
}

void FlushEvents(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}

void BuildImportTree(std::mt19937 &r)
{
    static const char *const kCandidates[] = {
        "cx_00000001.package",
        "cx_00000042.package",
        "cx_00000000.package",
        "zz_00000007.package",
        "cx_0000000a.package",
        "cx_0000003.package",
        "cx_000000005.package",
        "readme.txt",
        "cx_Character_cx_00000001_0000000a.package",
        "cx_Character_cx_00000001_deadbeef.package",
        "cx_Character_cx_00000001_1234567.package",
        "cx_Character_cx_00000001_123456789.package",
        "CX_CHARACTER_CX_00000001_000000ff.package",
        "cx_Character_cx_00000042_00000001.package",
        "cx_Character_zz_00000007_abcdef01.package",
        "extra_cx_Character_cx_00000001_00000012.package",
    };
    gTree.clear();
    gSearches.clear();
    gNextHandle = 0;
    std::vector<Found> &dir = gTree["S:\\import\\"];
    for (const char *name : kCandidates) {
        if (r() % 3 != 0) dir.push_back({name, FILE_ATTRIBUTE_NORMAL});
    }
}

} // namespace lotimportdir_test

DIFF_TEST(LotCatalog_Create, 0x4c3680)
{
    using namespace lotimportdir_test;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));

    // Normal allocation: compare full 0x24 bytes (with vtable pair normalization) and +8 face offset.
    gFailAlloc = false;
    cITSLotCatalog *origFace = ctx.Original<cITSLotCatalog *(__cdecl *)()>(0x4c3680)();
    cITSLotCatalog *ourFace = cTSLotCatalog::Create();
    if (!origFace || !ourFace) {
        ctx.Fail("LotCatalog_Create: returned null on normal allocation");
        return;
    }
    const auto *origBase = reinterpret_cast<const unsigned char *>(origFace) - 8;
    const auto *ourBase = reinterpret_cast<const unsigned char *>(ourFace) - 8;
    if (!vtpair::IsTableOf(vtpair::WordAt(origBase, 0), vtpair::Side::Original, cTSLotCatalog::kOriginalVTable) ||
        !vtpair::IsTableOf(vtpair::WordAt(origBase, 8), vtpair::Side::Original, cTSLotCatalog::kOriginalCatalogVTable) ||
        !vtpair::IsTableOf(vtpair::WordAt(ourBase, 0), vtpair::Side::Ours, cTSLotCatalog::kOriginalVTable) ||
        !vtpair::IsTableOf(vtpair::WordAt(ourBase, 8), vtpair::Side::Ours, cTSLotCatalog::kOriginalCatalogVTable)) {
        ctx.Fail("LotCatalog_Create: vtable pair mismatch");
    }
    if (!vtpair::SameBytes(origBase, ourBase, sizeof(cTSLotCatalog))) {
        ctx.Fail("LotCatalog_Create: constructed object bytes differ");
    }
    // Destroy both cleanly: original via its deleting destructor, ours via delete.
    ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0x4c1150)(const_cast<unsigned char *>(origBase), 1);
    delete static_cast<cTSLotCatalog *>(ourFace);

    // Failed allocation on original returns null (not 0 + 8).
    gFailAlloc = true;
    cITSLotCatalog *origNull = ctx.Original<cITSLotCatalog *(__cdecl *)()>(0x4c3680)();
    gFailAlloc = false;
    if (origNull != nullptr) ctx.Fail("LotCatalog_Create: original did not return null on OOM");
}

DIFF_TEST(LotCatalog_FindLotCharacterPackages, 0x4c3730)
{
    using namespace lotimportdir_test;
    PrefixString prefix(ctx);
    FsHooks fs(ctx);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));

    static const char *const kStems[] = {"cx_00000001", "cx_00000042", "zz_00000007", "cx_99999999"};
    for (uint32_t seed = 0; seed < 300; ++seed) {
        Blob blobs[2];
        for (int side = 0; side < 2; ++side) {
            std::mt19937 r(seed * 19 + 3);
            BuildImportTree(r);
            svcfx::gEv.clear();
            cRZString dir("S:\\import\\");
            cRZString stem(kStems[r() % 4]);
            std::vector<cRZString> files;
            std::vector<uint32_t> ids;
            if (r() % 2 != 0) {
                files.push_back(cRZString("stale_entry"));
                ids.push_back(0xdead);
            }
            if (side == 0) {
                ctx.Original<void(__cdecl *)(const cRZString *, cIGZString *, std::vector<cRZString> *,
                                             std::vector<uint32_t> *)>(0x4c3730)(&dir, &stem, &files, &ids);
            } else {
                cTSLotCatalog::FindLotCharacterPackages(&dir, &stem, &files, &ids);
            }
            Blob &b = blobs[side];
            FlushEvents(b);
            b.push_back(uint32_t(ids.size()));
            for (uint32_t id : ids) b.push_back(id);
            b.push_back(uint32_t(files.size()));
            for (const cRZString &f : files) {
                b.push_back(uint32_t(f.mString.size()));
                for (char c : f.mString) b.push_back(uint8_t(c));
            }
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "FindLotCharacterPackages", seed);
    }
}

DIFF_TEST(LotCatalog_ImportLotPackages, 0x4c2c30)
{
    using namespace lotimportdir_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    PrefixString prefix(ctx);
    FsHooks fs(ctx);
    shape::StandIn sprintfStand(0x1ad6f7, shape::OurVirtualBody<cRZString>(&cRZString::Sprintf), &StandSprintf);
    shape::StandIn optionStand(0x1d0c00, &appinit::GetAppOptionText, &StandOption);
    shape::StandIn freeNameStand(0x4c3d50, &cTSLotCatalog::FindFreePackageName, &StandFindFreePackageName);
    shape::StandIn copyStand(0x1c0ff8, &cRZFile::CopyPath, &StandCopyPath);
    shape::StandIn attrStand(0x1c3505, &PathSetAttributes, &StandSetFileAttributes);
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));

    globals.Set(svcfx::kPersistCell, &F(kSys));

    for (uint32_t seed = 0; seed < 300; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 31 + 7);
            BuildImportTree(r);
            gNextFreePkg = 1 + int32_t(r() % 5);
            svcfx::gEv.clear();
            cTSLotCatalog catalog;
            cRZString dir("S:\\import\\");
            uint32_t res = 0;
            if (side == 0) {
                res = ctx.Original<bool(__thiscall *)(void *, cIGZString *)>(0x4c2c30)(
                    static_cast<cITSLotCatalog *>(&catalog), &dir);
            } else if (side == 1) {
                res = catalog.ImportLotPackages(&dir);
            } else {
                res = CA::ImportLotPackages(static_cast<cITSLotCatalog *>(&catalog), nullptr, &dir);
            }
            Blob &b = blobs[side];
            b.push_back(res & 0xff);
            FlushEvents(b);
            svcfx::CaptureFakes(b);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "ImportLotPackages(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "ImportLotPackages(adapter)", seed);
    }
}
