// Differential tests for where nTSCASCore::cTSBinCatalog's sources come from (src/cas/cTSBinCatalogLoad.cpp) and for its filters
// (src/cas/cTSBinCatalogFilters.h).
//
// BinCatalog_Load: an original catalogue and one of ours (cas_bin_catalog_fixture.h) run EnsureLoaded 0xb88e10, LoadBinTypes
// 0xb889f0, AddOptionSources 0xb8fc20 and AddSourcesUnder 0xb8f450 over the same folders and open packages. Stood in for on both
// sides: the application's options (0x1d0c00, 0x1d0c60, 0x1d0cc0), the file system (EnsureDirectory 0x1c5031, DirectoryExists
// 0x1c4f94, cRZFileName::Exists 0x1c8644) LoadSource 0xb8d6b0 and RebuildIndex 0xb8f3d0
// (cas_bin_catalog_index.cpp). Compared: every logged call
// with its strings, the catalogue's state, the counts.
// BinCatalog_TypeFilter, BinCatalog_ObjectFilter, BinCatalog_SegmentFilter: the filters' answers.
//
// Narrowed:
// 0xb88e10: the persist service's slot 3 (its resource manager, a plain read) isn't logged: asked for at 0xb88e64 for nothing.
#include "cas_bin_catalog_fixture.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "app/SpecialFolders.h"
#include "cas/cTSBinCatalogFilters.h"
#include "rz/cRZFileName.h"
#include "ts/cTSPersistSystem.h"

#include <string>

namespace bincat_test {
namespace {

void LogText(const char *text)
{
    const size_t n = std::strlen(text);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; ++i) Ev(uint8_t(text[i]));
}

// ---- the environment ----

const char *const kFolders[] = {"C:\\Sims\\Downloads\\", "C:\\Sims\\Downloads", "C:\\Sims\\Downloads\\Skins\\", "C:\\Sims\\Bins\\",
                                "c:\\sims\\BINS\\",      "D:\\Missing\\",       "",                             "C:\\Sims\\"};
const char *const kPaths[] = {"C:\\Sims\\Downloads\\a.package",       "C:\\Sims\\Downloads\\Skins\\b.package",
                              "C:\\Sims\\Downloads\\x\\bins\\c.package", "C:\\Sims\\Bins\\fragments.package",
                              "c:\\SIMS\\bins\\d.package",            "C:\\Sims\\Downloads\\Myskins\\e.package",
                              "C:/Sims/Downloads/skins/f.package",    "C:\\g.package"};
uint32_t gWorld;             // the seed's draw, for the answers that must not depend on the order of the questions
const char *gPath[4];        // the open packages' paths
bool Chance(uint32_t salt, uint32_t of) { return ((gWorld ^ salt * 0x9e3779b1u) * 2654435761u >> 12) % of == 0; }

bool __cdecl StandOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    for (uint32_t v : {0x1d0c00u, id, a, b, uint32_t(mask)}) Ev(v);
    out->FromChar(kFolders[(gWorld ^ id) % 5]);
    return true;
}
bool __cdecl StandOptionList(uint32_t id, void *list, uint32_t a, uint32_t b, int32_t mask)
{
    for (uint32_t v : {0x1d0c60u, id, a, b, uint32_t(mask)}) Ev(v);
    const unsigned n = Draw(4);
    for (unsigned i = 0; i < n; ++i) static_cast<GZStringList *>(list)->emplace_back(kFolders[Draw(8)]);
    return n != 0;
}
bool __cdecl StandHasOption(uint32_t id)
{
    Ev(0x1d0cc0);
    Ev(id);
    return Draw(3) == 0;
}
uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    Ev(0x1c5031);
    LogText(path->ToChar());
    return uint8_t(Draw(2));
}
bool __cdecl StandDirectoryExists(cRZString *path)
{
    Ev(0x1c4f94);
    LogText(path->ToChar());
    return !path->mString.empty() && path->mString[0] != 'D';
}
bool __fastcall StandExists(cRZFileName *self, void *)
{
    Ev(0x1c8644);
    cRZString folder;
    self->GetDrivePath(&folder);
    LogText(folder.ToChar());
    LogText(self->GetName()->ToChar());
    return !Chance(1, 4);
}
uint32_t __fastcall StandLoad(void *self, void *, void *source, uint32_t index)
{
    Ev(0xb8d6b0);
    Ev(Self(self));
    Ev(Self(source));
    Ev(index & 0xff);
    return 0x100u | Draw(2);
}
void __fastcall StandRebuild(void *self, void *)
{
    Ev(0xb8f3d0);
    Ev(Self(self));
}
uint32_t OpenPackage(Obj *, uint32_t *a) // the persist service's slot 21: (iid, &segment, mode, folder, file name, 1, 1)
{
    Ev(Self(PointerAt<>(a[1]))); // null: the holder is emptied first
    LogText(reinterpret_cast<const char *>(uintptr_t(a[3])));
    LogText(reinterpret_cast<const char *>(uintptr_t(a[4])));
    if (Draw(4) == 0) return 0x200;
    ++F(kGrouped).refs;
    PointerAt<>(a[1]) = &F(kGrouped);
    return 1;
}
Obj *__fastcall QuietManager(Obj *, void *) { return &F(kMgr); }

void ConfigureFiles(uint32_t seed)
{
    std::mt19937 r(seed * 53 + 29);
    gWorld = uint32_t(r());
    F(kFw).Set(7, "x", 0, [](Obj *, uint32_t *a) { // CreateGuid
        const auto *const catalog =
            reinterpret_cast<const Sys *>(uintptr_t(a[0]) - offsetof(Sys, mNextInstance));
        Ev(catalog->mLoaded); // set first
        *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = 0x12345678;
        return 1u;
    });
    F(kFw).Set(3, "ddx", 0, [](Obj *, uint32_t *a) { // GetClassObject
        const unsigned bin = kBin0 + Draw(kBins);
        ++F(bin).refs;
        PointerAt<>(a[2]) = &F(bin);
        return 1u;
    });
    F(kSvc).table[3] = reinterpret_cast<void *>(&QuietManager);
    F(kSvc).Set(21, "dxdxxdd", 0, &OpenPackage);
    F(kMgr).Set(35, 0, r() % 6);
    F(kMgr).Set(36, "d", 0, [](Obj *, uint32_t *a) { return a[0] % 5 == 3 ? 0u : P(&F(kSrc0 + a[0] % 4)); });
    F(kGrouped).Set(3, 0, &F(kSrcNew));
    for (unsigned i = 0; i < 4; ++i) {
        gPath[i] = kPaths[r() % std::size(kPaths)];
        F(kSrc0 + i).Set(11, "x", 0, [](Obj *self, uint32_t *a) {
            reinterpret_cast<cIGZString *>(uintptr_t(a[0]))->FromChar(gPath[self - &F(kSrc0)]);
            return 1u;
        });
    }
    for (unsigned i = 0; i < kBins; ++i) F(kBin0 + i).Set(13, "d", 0u);
}

Blob RunLoad(difftest::Context &ctx, uint32_t seed, bool ours)
{
    ConfigureFakes(seed);
    MakeKeys(seed);
    ConfigureFiles(seed);
    gDraw.seed(seed * 29 + 11);
    Blob b;
    Sys *const s = Build(ctx, b, ours);
    gCatalog = s;
    svcfx::AddRange(s, Sys::kSize, kTag);
    Populate(s, seed);
    std::mt19937 r(seed * 59 + 13);
    s->mLoaded = r() % 6 == 0;
    const unsigned what = r() % 4;
    char label[64];
    std::snprintf(label, sizeof(label), "seed %u %s kind %u", seed, ours ? "ours" : "orig", what);
    ctx.Mark(label);
    if (svcfx::gTrace) fprintf(stderr, "%s\n", label);
    cDownloadSegmentFilter downloads; // ours on both sides: its slot runs, as cISegmentFilter's
    cISegmentFilter *const filter = r() % 2 ? &downloads : nullptr;
    const bool withSubfolders = r() % 2;
    switch (what) {
    case 0:
        for (unsigned i = 0; i < 2; ++i) { // the second does nothing
            if (ours) s->EnsureLoaded();
            else ctx.Original<void(__thiscall *)(Sys *)>(0xb88e10)(s);
        }
        break;
    case 1: {
        auto *const segment = reinterpret_cast<cITSPersistDBSegment *>(&F(kGrouped));
        if (ours) s->LoadBinTypes(segment);
        else ctx.Original<void(__thiscall *)(Sys *, cITSPersistDBSegment *)>(0xb889f0)(s, segment);
        break;
    }
    case 2: {
        const uint32_t option = r() % 2 ? 0x2c900c4c : 0x4e36c5a3;
        if (ours) s->AddOptionSources(option, withSubfolders, filter);
        else ctx.Original<void(__thiscall *)(Sys *, uint32_t, bool, cISegmentFilter *)>(0xb8fc20)(s, option, withSubfolders, filter);
        break;
    }
    case 3: {
        GZStringList folders;
        const unsigned n = r() % 4;
        for (unsigned i = 0; i < n; ++i) folders.emplace_back(kFolders[r() % 8]);
        if (ours) s->AddSourcesUnder(folders, withSubfolders, filter);
        else ctx.Original<void(__thiscall *)(Sys *, const GZStringList &, bool, cISegmentFilter *)>(0xb8f450)(s, folders, withSubfolders, filter);
        break;
    }
    }
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
    Dump(b, s, ours);
    svcfx::CaptureFakes(b, kValueKinds);
    Slot<uint32_t>(s, 1);
    while (Word(s, 8) > 1) Slot<uint32_t>(s, 2);
    Slot<uint32_t>(s, 2);
    svcfx::CaptureFakes(b, kValueKinds);
    return b;
}

} // namespace
} // namespace bincat_test

DIFF_TEST(BinCatalog_Load, 0xb88e10)
{
    using namespace bincat_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(0x10fc684, &F(kSvc));
    globals.Set(svcfx::kPersistCell, &F(kSvc));
    globals.Set(0x10c9378, &F(kFw));
    globals.Set(0x10f5194, &F(kFw));
    svcfx::gFrameworkIndex = kFw;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn text(0x1d0c00, &appinit::GetAppOptionText, &StandOptionText);
    shape::StandIn list(0x1d0c60, &appinit::GetAppOptionList, &StandOptionList);
    shape::StandIn has(0x1d0cc0, &PersistHasAppOption, &StandHasOption);
    shape::StandIn makeDirectory(0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory);
    shape::StandIn directory(0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists);
    shape::StandIn exists(0x1c8644, &cRZFileName::Exists, &StandExists);
    shape::StandIn load(0xb8d6b0, &Sys::LoadSource, &StandLoad);
    shape::StandIn rebuild(0xb8f3d0, &Sys::RebuildIndex, &StandRebuild);
    char traceFlag[4];
    svcfx::gTrace = GetEnvironmentVariableA("TS2_TEST_TRACE", traceFlag, sizeof(traceFlag)) != 0;
    gNullBins = false;
    gCreator = false;
    for (uint32_t seed = 0; seed < 1500; ++seed) {
        const Blob original = RunLoad(ctx, seed, false);
        const Blob ours = RunLoad(ctx, seed, true);
        svcfx::Same(ctx, original, ours, "load", seed);
    }
}

// cTSBinTypeFilter: what its constructor 0xb644a0 leaves, and its Accept 0xb64930 (a null bin; every mask against every type).
DIFF_TEST(BinCatalog_TypeFilter, 0xb644a0)
{
    using namespace bincat_test;
    svcfx::ResetAll();
    F(kBin0).Set(12, 0, 0, [](Obj *self, uint32_t *) { return self->value[0]; });
    static const uint32_t kMasks[] = {0, 1, 2, 3, 0x80, 0x80000000, 0xffffffff};
    for (uint32_t type : kMasks) {
        alignas(4) uint32_t original[4] = {0xc5c5c5c5, 0xc5c5c5c5, 0xc5c5c5c5, 0xc5c5c5c5}, ours[4];
        std::memcpy(ours, original, sizeof(ours));
        const void *made = ctx.Original<void *(__thiscall *)(void *, uint32_t)>(0xb644a0)(original, type);
        auto *const filter = cTSBinTypeFilterAdapters::Construct(ours, nullptr, type);
        ++ctx.cases;
        if (made != original || static_cast<void *>(filter) != ours) ctx.Fail("type %08x: the pointer handed back", type);
        for (unsigned i = 0; i < 4; ++i)
            if (!vtpair::Same(original[i], ours[i])) ctx.Fail("type %08x word %u: %08x %08x", type, i, original[i], ours[i]);
        if (!vtpair::IsTableOf(ours[0], vtpair::Side::Ours, cTSBinTypeFilter::kVTable)) ctx.Fail("type %08x: our table", type);
        for (uint32_t mask : kMasks) {
            F(kBin0).value[0] = mask;
            for (cIGZUnknown *bin : {static_cast<cIGZUnknown *>(nullptr), U(kBin0)}) {
                const bool a = Slot<bool>(original, 3, bin);
                const bool b = Slot<bool>(ours, 3, bin);
                if (a != b) ctx.Fail("type %08x mask %08x bin %d: %d %d", type, mask, bin != nullptr, a, b);
            }
        }
    }
}

// MatchObjKeyFilter: Accept 0xb8c1b0 on keys that differ in one word each, and no fragment.
DIFF_TEST(BinCatalog_ObjectFilter, 0xb8c1b0)
{
    using namespace bincat_test;
    svcfx::ResetAll();
    static BinKey key;
    F(kFrag0).Set(21, 0, &key);
    const BinKey object = {0x0c560f39, 7, 0x80000001, 3};
    MatchObjKeyFilter filter(object);
    for (unsigned word = 0; word <= 4; ++word) {
        for (cIGZUnknown *fragment : {static_cast<cIGZUnknown *>(nullptr), U(kFrag0)}) {
            key = object;
            if (word < 4) reinterpret_cast<uint32_t *>(&key)[word] ^= 0x10;
            ++ctx.cases;
            const bool a = ctx.Original<bool(__thiscall *)(void *, void *)>(0xb8c1b0)(&filter, fragment);
            const bool b = Slot<bool>(&filter, 3, fragment);
            if (a != b) ctx.Fail("word %u fragment %d: %d %d", word, fragment != nullptr, a, b);
        }
    }
}

// cDownloadSegmentFilter: Accept 0xb886c0 on full paths (a relative one asks
// for the current directory) of either separator and case, folders whose names only end alike.
DIFF_TEST(BinCatalog_SegmentFilter, 0xb886c0)
{
    using namespace bincat_test;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    cDownloadSegmentFilter filter;
    if (filter.mSkinsFolder.mString != "skins\\" || filter.mBinsFolder.mString != "bins\\") ctx.Fail("the folder names");
    const char *const extra[] = {"C:\\", "C:\\skins", "C:\\bins\\", "C:\\SkInS\\x\\y.package", "C:\\a\\bin\\s.package",
                                 "C:\\a\\SKINS\\s", "C:/bins/z", "C:\\skins.package\\q", "C:\\skinz\\w.package", "C:\\xbins\\w.package"};
    std::vector<std::string> paths(std::begin(kPaths), std::end(kPaths));
    paths.insert(paths.end(), std::begin(extra), std::end(extra));
    unsigned taken = 0;
    for (const std::string &text : paths) {
        const cRZString path(text.c_str());
        ++ctx.cases;
        const bool a = ctx.Original<bool(__thiscall *)(void *, const cRZString *)>(0xb886c0)(&filter, &path);
        const bool b = Slot<bool>(&filter, 0, &path);
        taken += a;
        if (a != b) ctx.Fail("%s: %d %d", text.c_str(), a, b);
    }
    if (!taken || taken == paths.size()) ctx.Fail("the paths should give both answers");
}
