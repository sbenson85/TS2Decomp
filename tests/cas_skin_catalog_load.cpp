// Differential tests for nTSCASCore::cTSSkinCatalog loading helpers (lane 261221u; src/cas/cTSSkinCatalogLoad.cpp):
//   0xb7ae10  cTSSkinCatalog::IsSourceOpenAt
//   0xb81820  cTSSkinCatalog::SelectSourceAt
//   0xb81d30  ConfigureDirectorySegment
//   0xb741a0  cTSSkinCatalog::LoadDirectorySource
//   0xb7a160  CollectSkinDirectories
//   0xb74910  cTSSkinCatalog::EnsureLoaded
#include "code_patch.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "app/AppServices2.h"
#include "cas/cTSSkinCatalog.h"
#include "game/original.h"
#include "gz/cGZRESIDtoExtensionMap.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZPersistDBSegmentDirectoryFiles.h"
#include "rz/DirectoryScan.h"
#include "rz/RZRefCountedLayout.h"
#include "rz/StaticGetters.h"
#include "rz/cRZFile.h"
#include "rz/cRZRandom.h"
#include "rz/cRZString.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSPersistDBSegmentT.h"
#include "ts/cTSPersistSystem.h"

#include <cstring>
#include <map>
#include <new>
#include <random>
#include <set>
#include <string>
#include <vector>

namespace skincat_load_test {

using namespace nTSCASCore;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::F;
using svcfx::Obj;
using svcfx::P;
using Sys = cTSSkinCatalog;

constexpr uint32_t kCatalogTag = 0x7d000000;
constexpr uint32_t kFactoryTag = 0x7f000000;

enum : unsigned {
    kFw = 0,
    kCom,
    kCmdLine,
    kPersist,
    kManager,
    kDirSeg,
    kExtMap,
    kDbSeg,
    kFactory,
    kSrc0,
    kSrc1,
    kSrc2,
    kTsSeg0,
    kTsSeg1,
    kTsSeg2,
    kOpenSeg0,
    kOpenSeg1,
    kOpenSeg2,
    kOpenDb0,
    kOpenDb1,
    kOpenDb2,
};

struct TestFactory {
    void **vtable;
    RZUnknownLayout unknown;
    uint8_t flag;
    uint8_t pad[3];
};
static_assert(sizeof(TestFactory) == 0x10 && offsetof(TestFactory, flag) == 0xc, "TestFactory");

void LogCStr(const char *s)
{
    if (!s) {
        Ev(0xffffffffu);
        return;
    }
    const size_t n = std::strlen(s);
    Ev(uint32_t(n));
    for (size_t i = 0; i < n; ++i) Ev(uint8_t(s[i]));
}

void LogStr(const std::string &s)
{
    Ev(uint32_t(s.size()));
    for (char c : s) Ev(uint8_t(c));
}

void LogRZString(const cRZString *s)
{
    if (!s) {
        Ev(0xffffffffu);
        return;
    }
    LogStr(s->mString);
}

// ---- shared test state per call ----

struct Scenario {
    uint32_t nextGuid = 0x11223344u;
    uint32_t isWritableRet[4] = {0, 1, 0x100, 0x101};
    uint32_t isWritableIdx = 0;
    uint32_t findFactoryRet = 1;
    bool findFactoryWrites = true;
    uint32_t srcQiRet[3] = {1, 0, 0x200};
    bool srcQiWrites[3] = {true, false, false};

    uint32_t getClassObjRet = 1;
    bool getClassObjWrites = true;
    uint32_t dirSegQiRet = 1;
    bool dirSegQiWrites = true;

    // CmdLine switches
    bool hasTS2Downloads = false;
    std::string ts2DownloadsVal;
    bool hasSkinCatDir = false;
    std::string skinCatDirVal;

    // App options
    std::vector<std::string> optSkinCatalogDirs1;
    std::vector<std::string> optSkinPackages;
    std::vector<std::string> optSkinCatalogDirs0;
    bool hasOptSkinCatalogDirs = false;
    std::string optDownloadsDir;
    std::string optMountedSkinsDir;
    std::string optOverrideSkinDir;
    std::string optExactSkinDir;

    // Filesystem / DirectoryScan fakes
    std::map<std::string, bool> pathExists;
    std::map<std::string, bool> dirExists;
    bool listFilesBelowRet = true;
    std::vector<std::string> listFilesBelowOut;
    std::vector<std::string> listFilesOut;
    struct ScanEntry {
        bool valid;
        uint32_t kind;
        std::string fullPath;
    };
    std::map<std::string, std::vector<ScanEntry>> scanEntries;
    std::vector<dscan::Entry> activeEntries;

    // OpenSegmentFromValues responses
    uint32_t openSegCounter = 0;
    std::vector<int> openSegWhich; // -1 => leave null, 0..2 => kOpenSeg0+i

    // Manager segments
    struct MgrSeg {
        int objIndex; // -1 => null
        uint32_t qiRet;
        bool qiWrites;
        uint32_t kind;
        std::string path;
    };
    std::vector<MgrSeg> mgrSegs;
};

Scenario gSc;
TestFactory gFactory{};
void *gFactoryVTable[4]{};
uint32_t gFactoryRefs = 0;
std::string gLastDirScanPath;

uint32_t __fastcall FactoryAddRef(TestFactory *, void *) { return ++gFactoryRefs; }
uint32_t __fastcall FactoryRelease(TestFactory *, void *)
{
    Ev(0xfac00002u);
    Ev(gFactoryRefs);
    return gFactoryRefs > 0 ? --gFactoryRefs : 0;
}

void ResetFactory(uint8_t initialFlag)
{
    gFactoryVTable[1] = reinterpret_cast<void *>(&FactoryAddRef);
    gFactoryVTable[2] = reinterpret_cast<void *>(&FactoryRelease);
    gFactory.vtable = gFactoryVTable;
    gFactory.unknown.Construct();
    gFactory.flag = initialFlag;
    std::memset(gFactory.pad, 0xcc, sizeof(gFactory.pad));
    gFactoryRefs = 1;
}

// ---- fake slot implementations ----

void WriteOutPtr(uint32_t addr, void *ptr) { std::memcpy(reinterpret_cast<void *>(uintptr_t(addr)), &ptr, sizeof(ptr)); }

uint32_t ComGetClassObject(Obj *, uint32_t *a)
{
    Ev(0xc0000003u);
    Ev(a[0]);
    Ev(a[1]);
    if (gSc.getClassObjWrites) {
        ++F(kDirSeg).refs;
        WriteOutPtr(a[2], &F(kDirSeg));
    }
    return gSc.getClassObjRet;
}

uint32_t ComCreateGuid(Obj *, uint32_t *a)
{
    Ev(0xc0000007u);
    *reinterpret_cast<uint32_t *>(uintptr_t(a[0])) = gSc.nextGuid++;
    return 1;
}

uint32_t CmdIsSwitchPresent(Obj *, uint32_t *a)
{
    const auto *sw = reinterpret_cast<const cRZString *>(uintptr_t(a[0]));
    auto *out = reinterpret_cast<cRZString *>(uintptr_t(a[1]));
    Ev(0xc0d00008u);
    LogRZString(sw);
    Ev(a[2] & 0xff);
    if (sw->mString == "TS2Downloads" && gSc.hasTS2Downloads) {
        out->mString.assign(gSc.ts2DownloadsVal);
        return 0x201u;
    }
    if (sw->mString == "skincatdir" && gSc.hasSkinCatDir) {
        out->mString.assign(gSc.skinCatDirVal);
        return 0x301u;
    }
    return 0x400u;
}

uint32_t PersistIsSegmentWritable(Obj *, uint32_t *a)
{
    Ev(0x9e00001cu);
    Ev(svcfx::Norm(a[0]));
    const uint32_t r = gSc.isWritableRet[gSc.isWritableIdx % 4];
    ++gSc.isWritableIdx;
    return r;
}

uint32_t __fastcall PersistOpenSegmentFromValues(Obj *, void *, uint32_t iid, void **out, uint32_t mode,
                                                 const char *path, const char *name, uint32_t a5, uint32_t a6)
{
    Ev(0x9e000015u);
    Ev(iid);
    Ev(mode);
    LogCStr(path);
    LogCStr(name);
    Ev(a5);
    Ev(a6);
    int which = -1;
    if (!gSc.openSegWhich.empty()) {
        which = gSc.openSegWhich[gSc.openSegCounter % gSc.openSegWhich.size()];
        ++gSc.openSegCounter;
    }
    if (which >= 0) {
        const unsigned objId = kOpenSeg0 + unsigned(which % 3);
        ++F(objId).refs;
        *out = &F(objId);
        return 0x101u;
    }
    return 0x200u;
}

uint32_t ManagerFindFactoryByType(Obj *, uint32_t *a)
{
    Ev(0x3a000016u);
    Ev(a[0]);
    if (gSc.findFactoryWrites) {
        ++gFactoryRefs;
        WriteOutPtr(a[1], &gFactory);
    }
    return gSc.findFactoryRet;
}

uint32_t ManagerGetSegmentCount(Obj *, uint32_t *)
{
    Ev(0x3a000023u);
    return uint32_t(gSc.mgrSegs.size());
}

uint32_t ManagerGetSegmentAt(Obj *, uint32_t *a)
{
    Ev(0x3a000024u);
    Ev(a[0]);
    if (a[0] >= gSc.mgrSegs.size() || gSc.mgrSegs[a[0]].objIndex < 0) return 0;
    return P(&F(unsigned(gSc.mgrSegs[a[0]].objIndex)));
}

uint32_t ExtMapAddExtension(Obj *, uint32_t *a)
{
    Ev(0xe7000003u);
    Ev(a[0]);
    LogRZString(reinterpret_cast<const cRZString *>(uintptr_t(a[1])));
    return 1;
}

uint32_t DirSegSetPath(Obj *, uint32_t *a)
{
    Ev(0xd1000009u);
    LogRZString(reinterpret_cast<const cRZString *>(uintptr_t(a[0])));
    return 1;
}

uint32_t DirSegQueryInterface(Obj *, uint32_t *a)
{
    Ev(0xd1000000u);
    Ev(a[0]);
    if (gSc.dirSegQiWrites) {
        ++F(kDbSeg).refs;
        WriteOutPtr(a[1], &F(kDbSeg));
    }
    return gSc.dirSegQiRet;
}

uint32_t SourceQueryInterface(Obj *self, uint32_t *a)
{
    const unsigned selfIdx = unsigned(self - &F(0));
    Ev(0x5c000000u);
    Ev(selfIdx);
    Ev(a[0]);
    const unsigned idx = selfIdx >= kSrc0 ? (selfIdx - kSrc0) % 3 : 0;
    if (gSc.srcQiWrites[idx]) {
        ++F(kTsSeg0 + idx).refs;
        WriteOutPtr(a[1], &F(kTsSeg0 + idx));
    }
    return gSc.srcQiRet[idx];
}

uint32_t MgrSegQueryInterface(Obj *self, uint32_t *a)
{
    const unsigned selfIdx = unsigned(self - &F(0));
    Ev(0x5d000000u);
    Ev(selfIdx);
    Ev(a[0]);
    for (const auto &ms : gSc.mgrSegs) {
        if (ms.objIndex == int(selfIdx)) {
            const unsigned tsIdx = kTsSeg0 + (selfIdx % 3);
            F(tsIdx).ret[6] = ms.kind;
            if (ms.qiWrites) {
                ++F(tsIdx).refs;
                WriteOutPtr(a[1], &F(tsIdx));
            }
            return ms.qiRet;
        }
    }
    return 0;
}

uint32_t MgrSegGetPath(Obj *self, uint32_t *a)
{
    const unsigned selfIdx = unsigned(self - &F(0));
    Ev(0x5d00000bu);
    Ev(selfIdx);
    auto *out = reinterpret_cast<cRZString *>(uintptr_t(a[0]));
    for (const auto &ms : gSc.mgrSegs) {
        if (ms.objIndex == int(selfIdx)) {
            out->mString.assign(ms.path);
            return 1;
        }
    }
    out->mString.clear();
    return 1;
}

uint32_t FakeReloadSlot(void *, void *)
{
    Ev(0xca000009u);
    return 0;
}

void SetupFakes()
{
    svcfx::ResetAll();
    F(kFw).Set(1, 0, &F(kCom));
    F(kFw).Set(21, 0, &F(kCmdLine));
    F(kCom).Set(3, "ddp", 0, &ComGetClassObject);
    F(kCom).Set(7, "p", 0, &ComCreateGuid);
    F(kCmdLine).Set(8, "ppd", 0, &CmdIsSwitchPresent);

    F(kPersist).Set(3, 0, &F(kManager));
    F(kPersist).table[21] = reinterpret_cast<void *>(&PersistOpenSegmentFromValues);
    F(kPersist).Set(28, "p", 0, &PersistIsSegmentWritable);

    F(kManager).Set(22, "dp", 0, &ManagerFindFactoryByType);
    F(kManager).Set(27, "p", 1u);
    F(kManager).Set(35, 0, 0, &ManagerGetSegmentCount);
    F(kManager).Set(36, "d", 0, &ManagerGetSegmentAt);

    F(kExtMap).Set(3, "dp", 0, &ExtMapAddExtension);

    F(kDirSeg).Set(0, "dp", 0, &DirSegQueryInterface);
    F(kDirSeg).Set(3, 0, &F(kDbSeg));
    F(kDirSeg).Set(4, 0, 1u);
    F(kDirSeg).Set(9, "p", 0, &DirSegSetPath);
    F(kDirSeg).Set(10, "d", 0u);
    F(kDirSeg).Set(12, 0, &F(kExtMap));
    F(kDirSeg).Set(15, "dd", 0u);
    F(kDirSeg).Set(16, "d", 0u);
    F(kDirSeg).Set(28, "d", 0u);
    F(kDirSeg).Set(29, "d", 0u);

    F(kDbSeg).Set(6, "dd", 1u);
    F(kDbSeg).Set(15, 0, 100u);

    for (unsigned i = 0; i < 3; ++i) {
        F(kSrc0 + i).Set(0, "dp", 0, &SourceQueryInterface);
        F(kSrc0 + i).Set(15, 0, 200u + i);
        F(kTsSeg0 + i).Set(3, 0, &F(kOpenDb0 + i));
        F(kTsSeg0 + i).Set(6, 0, 1u);
        F(kOpenSeg0 + i).Set(3, 0, &F(kOpenDb0 + i));
        F(kOpenDb0 + i).Set(0, "dp", 0, &MgrSegQueryInterface);
        F(kOpenDb0 + i).Set(11, "p", 0, &MgrSegGetPath);
        F(kOpenDb0 + i).Set(15, 0, 300u + i);
    }
}

// ---- stand-ins for EnsureLoaded / CollectSkinDirectories ----

bool __cdecl StandPathExists(const cIGZString &path)
{
    const std::string s(path.ToChar());
    Ev(0x1c1242u);
    LogStr(s);
    auto it = gSc.pathExists.find(s);
    return it != gSc.pathExists.end() ? it->second : false;
}

bool __cdecl StandDirectoryExists(const cRZString *path)
{
    const std::string s(path->mString);
    Ev(0x1c4f94u);
    LogStr(s);
    auto it = gSc.dirExists.find(s);
    return it != gSc.dirExists.end() ? it->second : false;
}

bool __cdecl StandGetAppOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    Ev(0x1d0c00u);
    Ev(id);
    Ev(a);
    Ev(b);
    Ev(uint32_t(mask));
    std::string val;
    if (id == 0x4e36c5a3u) val = gSc.optDownloadsDir;
    else if (id == 0x2c900c4cu) val = gSc.optMountedSkinsDir;
    else if (id == 0xf431eeeau) val = gSc.optOverrideSkinDir;
    else if (id == 0xad58ce39u) val = gSc.optExactSkinDir;
    out->FromChar(val.c_str());
    return !val.empty();
}

bool __cdecl StandGetAppOptionList(uint32_t id, void *listPtr, uint32_t a, uint32_t b, int32_t mask)
{
    Ev(0x1d0c60u);
    Ev(id);
    Ev(a);
    Ev(b);
    Ev(uint32_t(mask));
    auto *list = static_cast<GZStringList *>(listPtr);
    const std::vector<std::string> *src = nullptr;
    if (id == 0xcbe2f142u && b == 1) src = &gSc.optSkinCatalogDirs1;
    else if (id == 0x8ded6288u) src = &gSc.optSkinPackages;
    else if (id == 0xcbe2f142u && b == 0) src = &gSc.optSkinCatalogDirs0;
    if (!src) return false;
    for (const std::string &s : *src) list->emplace_back(s.c_str());
    return !src->empty();
}

bool __cdecl StandPersistHasAppOption(uint32_t id)
{
    Ev(0x1d0cc0u);
    Ev(id);
    return id == 0xcbe2f142u && gSc.hasOptSkinCatalogDirs;
}

bool __fastcall StandDirScan(DirectoryScan *self, void *)
{
    Ev(0x1c5896u);
    LogRZString(&self->mDirectory);
    Ev(self->mKeepDotDot ? 1u : 0u);
    Ev(self->mKeepDot ? 1u : 0u);
    auto it = gSc.scanEntries.find(self->mDirectory.mString);
    if (it != gSc.scanEntries.end()) {
        self->mCount = uint32_t(it->second.size());
        return self->mCount != 0;
    }
    self->mCount = 0;
    return false;
}

void __fastcall StandDirScanSetPattern(DirectoryScan *self, void *, const cRZString *pat, bool scanNow)
{
    Ev(0x1c63d4u);
    LogRZString(pat);
    Ev(scanNow ? 1u : 0u);
    self->mPattern.mString.assign(pat->mString);
}

bool __fastcall StandDirScanListFiles(DirectoryScan *self, void *, dscan::PathList *out)
{
    Ev(0x1c5bbdu);
    LogRZString(&self->mDirectory);
    LogRZString(&self->mPattern);
    for (const std::string &p : gSc.listFilesOut) {
        cRZString s(p.c_str());
        out->emplace_back(s);
    }
    return !gSc.listFilesOut.empty();
}

bool __fastcall StandDirScanListFilesBelow(DirectoryScan *, void *, const cRZString *dir, dscan::PathList *out,
                                           bool includeTop)
{
    Ev(0x1c5bcbu);
    LogRZString(dir);
    Ev(includeTop ? 1u : 0u);
    if (!gSc.listFilesBelowRet) return false;
    for (const std::string &p : gSc.listFilesBelowOut) {
        cRZString s(p.c_str());
        out->emplace_back(s);
    }
    return true;
}

dscan::Entry *__fastcall StandDirScanEntryAt(DirectoryScan *self, void *, uint32_t idx)
{
    Ev(0x1c5047u);
    Ev(idx);
    auto it = gSc.scanEntries.find(self->mDirectory.mString);
    if (it == gSc.scanEntries.end() || idx >= it->second.size() || !it->second[idx].valid) return nullptr;
    gSc.activeEntries.emplace_back(nullptr);
    dscan::Entry &e = gSc.activeEntries.back();
    e.mScan = self;
    e.mKind = it->second[idx].kind;
    e.mName.mString.assign(it->second[idx].fullPath);
    return &e;
}

void __fastcall StandDirEntryFullPath(const dscan::Entry *self, void *, cRZString *out)
{
    Ev(0x1c509fu);
    LogRZString(&self->mName);
    out->mString.assign(self->mName.mString);
}

// ---- helpers ----

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }
long __cdecl ImageClock() { return 12345; }
cRZRandom gRandomSeeded;
cRZRandom *__fastcall StandRandomConstruct(cRZRandom *self, void *, uint32_t)
{
    *self = gRandomSeeded;
    return self;
}

cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&F(kCom)); }

struct CatalogCtorPatches {
    CatalogCtorPatches() { gRandomSeeded.Construct(12345); }
    shape::CodePatch gameNew{0x824632, reinterpret_cast<const void *>(&GameNew)};
    shape::CodePatch gameDelete{0x824624, reinterpret_cast<const void *>(&GameDelete)};
    shape::CodePatch clock{0x1ba00b, reinterpret_cast<const void *>(&ImageClock)};
    shape::StandIn random{0x1b8bc8, &cRZRandom::Construct, &StandRandomConstruct};
    shape::StandIn gzcom{0x1ae18d, &GZCOM, &StandGZCOM};
};

Sys *MakeCatalog(bool ours)
{
    void *mem = ::operator new(Sys::kSize);
    std::memset(mem, 0xc5, Sys::kSize);
    if (ours) return cTSSkinCatalogAdapters::Construct(mem, nullptr);
    return OriginalFunction<Sys *(__thiscall *)(void *), 0xb72310>()(mem);
}

void DumpCatalog(Blob &b, const Sys *s)
{
    b.push_back(s->mLoaded ? 1u : 0u);
    b.push_back(s->mLoadedCount);
    b.push_back(s->mNextInstance);
    b.push_back(uint32_t(s->mCurrent));
    b.push_back(uint32_t(s->mSources.size()));
    for (const SkinRef &r : s->mSources) b.push_back(svcfx::Norm(P(r.Get())));
    b.push_back(uint32_t(s->mIds1.size()));
    for (const auto &[k, v] : s->mIds1) b.insert(b.end(), {k, v});
    b.push_back(uint32_t(s->mIds2.size()));
    for (const auto &[k, v] : s->mIds2) b.insert(b.end(), {k, v});
}

void DumpFactoryAndFakes(Blob &b)
{
    b.push_back(gFactory.flag);
    b.push_back(gFactoryRefs);
    for (unsigned i = 0; i <= kOpenDb2; ++i) b.push_back(F(i).refs);
}

// Patch only slot 9 (Reload) in a copy of the catalog's +0x1c vtable so EnsureLoaded's trailing Reload() is logged
// without calling unreplaced 0xb7b2d0.
struct ReloadPatch {
    void *origVt = nullptr;
    void *copy[48]{};
    uint8_t *faceBytes = nullptr;
    explicit ReloadPatch(Sys *s)
    {
        faceBytes = reinterpret_cast<uint8_t *>(s) + 0x1c;
        std::memcpy(&origVt, faceBytes, sizeof(origVt));
        std::memcpy(copy, origVt, sizeof(copy));
        copy[9] = reinterpret_cast<void *>(&FakeReloadSlot);
        void *newVt = copy;
        std::memcpy(faceBytes, &newVt, sizeof(newVt));
    }
    ~ReloadPatch() { std::memcpy(faceBytes, &origVt, sizeof(origVt)); }
};

void DestroyCatalog(Sys *s, bool ours)
{
    if (ours) {
        s->~cTSSkinCatalog();
    } else {
        OriginalFunction<void(__thiscall *)(void *), 0xb72b40>()(s);
    }
    ::operator delete(s, Sys::kSize);
}

Blob RunIsSourceOpenAtSide(difftest::Context &ctx, uint32_t seed, bool ours)
{
    SetupFakes();
    gSc = Scenario{};
    std::mt19937 r(seed * 17 + 1);
    const unsigned count = seed % 4;
    gSc.isWritableIdx = seed;
    Sys *s = MakeCatalog(ours);
    svcfx::AddRange(s, Sys::kSize, kCatalogTag);
    for (unsigned i = 0; i < count; ++i) s->mSources.push_back(SkinRef(reinterpret_cast<cIGZUnknown *>(&F(kSrc0 + i))));
    Blob b;
    static const int32_t kIndices[] = {-100, -1, 0, 1, 2, 3, 10};
    for (int32_t idx : kIndices) {
        svcfx::gEv.clear();
        const uint32_t ret = ours ? uint32_t(cTSSkinCatalogAdapters::IsSourceOpenAt(s, nullptr, idx) ? 1 : 0)
                                  : (ctx.Original<uint32_t(__thiscall *)(void *, int32_t)>(0xb7ae10)(s, idx) & 0xff);
        b.push_back(ret);
        b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
        DumpCatalog(b, s);
    }
    DestroyCatalog(s, ours);
    return b;
}

Blob RunSelectSourceAtSide(difftest::Context &ctx, uint32_t seed, bool ours)
{
    SetupFakes();
    ResetFactory(uint8_t(0x5a + seed));
    gSc = Scenario{};
    const unsigned count = seed % 4;
    gSc.isWritableIdx = seed;
    static const uint32_t kFindRets[] = {0, 0x200, 1, 0x101};
    gSc.findFactoryRet = kFindRets[(seed / 2) % 4];
    gSc.findFactoryWrites = (gSc.findFactoryRet & 0xff) != 0;
    for (unsigned i = 0; i < 3; ++i) {
        static const uint32_t kQiRets[] = {0, 1, 0x200, 0x101};
        gSc.srcQiRet[i] = kQiRets[(seed + i) % 4];
        gSc.srcQiWrites[i] = (seed + i) % 2 == 0;
    }

    Sys *s = MakeCatalog(ours);
    svcfx::AddRange(s, Sys::kSize, kCatalogTag);
    for (unsigned i = 0; i < count; ++i) s->mSources.push_back(SkinRef(reinterpret_cast<cIGZUnknown *>(&F(kSrc0 + i))));
    s->mCurrent = int32_t(seed % 3) - 1; // starts at -1, 0, or 1

    const int32_t idx = int32_t((seed % 6) - 1); // -1, 0, 1, 2, 3, 4
    const uint32_t checkArg = ((seed / 3) % 2) | ((seed % 2) ? 0xab00u : 0u);
    svcfx::gEv.clear();
    uint32_t ret = 0;
    if (ours) {
        ret = cTSSkinCatalogAdapters::SelectSourceAt(s, nullptr, idx, (checkArg & 0xff) != 0) ? 1u : 0u;
    } else {
        ret = ctx.Original<uint32_t(__thiscall *)(void *, int32_t, uint32_t)>(0xb81820)(s, idx, checkArg) & 0xff;
    }
    Blob b;
    b.push_back(ret);
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    DumpCatalog(b, s);
    DumpFactoryAndFakes(b);
    DestroyCatalog(s, ours);
    return b;
}

Blob RunConfigureDirSegSide(difftest::Context &ctx, bool passNull, bool ours)
{
    SetupFakes();
    svcfx::gEv.clear();
    auto *seg = passNull ? nullptr : reinterpret_cast<cIGZPersistDBSegmentDirectoryFiles *>(&F(kDirSeg));
    if (ours) ConfigureDirectorySegment(seg);
    else ctx.Original<void(__cdecl *)(void *)>(0xb81d30)(seg);
    Blob b = svcfx::gEv;
    DumpFactoryAndFakes(b);
    return b;
}

Blob RunLoadDirSourceSide(difftest::Context &ctx, uint32_t seed, bool ours)
{
    SetupFakes();
    gSc = Scenario{};
    static const uint32_t kRets[] = {0, 0x200, 1, 0x101};
    gSc.getClassObjRet = kRets[seed % 4];
    gSc.getClassObjWrites = (gSc.getClassObjRet & 0xff) != 0;
    gSc.dirSegQiRet = kRets[(seed / 4) % 4];
    gSc.dirSegQiWrites = (seed % 3) != 0;

    Sys *s = MakeCatalog(ours);
    svcfx::AddRange(s, Sys::kSize, kCatalogTag);
    cRZString dir(seed % 2 ? "C:/Short" : "C:/VeryLongDirectoryPath/Subfolder/Skins");
    svcfx::gEv.clear();
    if (ours) cTSSkinCatalogAdapters::LoadDirectorySource(s, nullptr, &dir);
    else ctx.Original<void(__thiscall *)(void *, const cRZString *)>(0xb741a0)(s, &dir);
    Blob b = svcfx::gEv;
    DumpCatalog(b, s);
    DumpFactoryAndFakes(b);
    DestroyCatalog(s, ours);
    return b;
}

Blob RunCollectSkinDirsSide(difftest::Context &ctx, uint32_t seed, bool ours)
{
    SetupFakes();
    gSc = Scenario{};
    gSc.listFilesBelowRet = (seed % 5) != 0;
    gSc.listFilesBelowOut.clear();
    if ((seed % 7) != 0) {
        gSc.listFilesBelowOut = {
            "C:\\Foo\\Skins\\a.package",
            "C:/Foo/Skins/b.package", // duplicate normalized dir
            "C:\\VeryLongRootPath\\Sub\\Skins\\c.package",
            "C:\\Foo\\skins\\lower.package", // lowercase must NOT match (case-sensitive)
            "C:\\Foo\\Downloads\\d.package",
            "C:\\Foo\\MySkins2\\e.package",
        };
    }
    const bool stripSuffix = (seed % 2) != 0;
    const cRZString root("C:\\Root");
    SkinStringSet out;
    svcfx::gEv.clear();
    if (ours) CollectSkinDirectories(&root, &out, stripSuffix);
    else ctx.Original<void(__cdecl *)(const cRZString *, SkinStringSet *, uint32_t)>(0xb7a160)(&root, &out, stripSuffix ? 1u : 0u);
    Blob b = svcfx::gEv;
    b.push_back(uint32_t(out.size()));
    for (const ContentString &cs : out) {
        b.push_back(uint32_t(cs.s.mString.size()));
        for (char c : cs.s.mString) b.push_back(uint8_t(c));
    }
    return b;
}

void ConfigureEnsureScenario(uint32_t seed)
{
    SetupFakes();
    ResetFactory(0x55);
    gSc = Scenario{};
    std::mt19937 r(seed * 31 + 19);

    gSc.hasTS2Downloads = (r() % 3) != 0;
    static const char *const kDlVals[] = {"unpacked", "UnPacked", "packed", ""};
    gSc.ts2DownloadsVal = kDlVals[r() % 4];
    gSc.hasSkinCatDir = (r() % 2) != 0;
    gSc.skinCatDirVal = r() % 2 ? "C:/SkinCat" : "C:/VeryLongSkinCatalogDir/Override";

    // Option lists
    const unsigned n1 = r() % 4;
    for (unsigned i = 0; i < n1; ++i)
        gSc.optSkinCatalogDirs1.push_back(i % 2 ? "C:/OptDir1" : "C:/VeryLongOptionDirectoryOne/Skins");
    const unsigned nPkg = r() % 3;
    for (unsigned i = 0; i < nPkg; ++i) {
        const std::string p = i == 0 ? "C:/Pkg/a.package" : "C:/VeryLongPackageFolder/b.package";
        gSc.optSkinPackages.push_back(p);
        gSc.pathExists[p] = (r() % 2) != 0;
    }

    // Downloads dir
    if (r() % 3 != 0) {
        gSc.optDownloadsDir = "C:/Downloads";
        gSc.dirExists[gSc.optDownloadsDir] = (r() % 3) != 0;
        gSc.listFilesBelowRet = (r() % 4) != 0;
        if (r() % 3 != 0) {
            gSc.listFilesBelowOut = {
                "C:\\Downloads\\A\\Skins\\x.package",
                "C:\\Downloads\\B\\Skins\\y.package",
                "C:\\Downloads\\Other\\z.package",
            };
        }
        if (r() % 3 != 0) {
            gSc.listFilesOut = {"C:\\Downloads\\A\\Skins\\x.package", "C:\\Downloads\\A\\Skins\\y.package"};
        }
    }

    // Mounted skins dir
    if (r() % 3 != 0) {
        gSc.optMountedSkinsDir = "C:/Mounted/";
        gSc.dirExists[gSc.optMountedSkinsDir] = (r() % 3) != 0;
    }
    // Override skin dir
    if (r() % 3 != 0) {
        gSc.optOverrideSkinDir = "C:/Override";
        gSc.dirExists[gSc.optOverrideSkinDir] = (r() % 2) != 0;
    }
    // Exact skin dir
    if (r() % 3 != 0) {
        gSc.optExactSkinDir = "C:/Exact/Skins/";
        gSc.dirExists[gSc.optExactSkinDir] = (r() % 3) != 0;
    }

    // Manager segments for mounted + exact checks
    gSc.mgrSegs = {
        {-1, 0, false, 0, ""},
        {int(kOpenDb0), 1, true, 1, "C:/Mounted/One/a.package"},
        {int(kOpenDb1), 1, true, 2, "C:/Mounted/Two/b.package"},
        {int(kOpenDb2), 1, true, 1, "C:\\Exact\\Skins\\c.package"},
    };
    if (r() % 3 == 0) {
        gSc.mgrSegs[1].qiRet = 0;
        gSc.mgrSegs[1].qiWrites = false;
    }

    // PersistHasAppOption(0xcbe2f142) pack scan
    gSc.hasOptSkinCatalogDirs = (r() % 2) != 0;
    if (gSc.hasOptSkinCatalogDirs) {
        const unsigned n0 = r() % 3;
        for (unsigned i = 0; i < n0; ++i) {
            const std::string d = i == 0 ? "C:/Pack0/" : "C:/PackLongDir/";
            gSc.optSkinCatalogDirs0.push_back(d);
            gSc.scanEntries[d] = {
                {false, dscan::kFile, ""},
                {true, dscan::kFolder, d + "sub"},
                {true, dscan::kFile, d + "first.package"},
                {true, dscan::kFile, d + "second.package"},
            };
        }
    }

    // Mix of null and valid OpenSegmentFromValues returns
    gSc.openSegWhich = {-1, 0, 1, -1, 2};
    if (seed % 4 == 1) gSc.openSegWhich = {0, 1, 2};
    if (seed % 4 == 2) gSc.openSegWhich = {-1};
}

Blob RunEnsureLoadedSide(difftest::Context &ctx, uint32_t seed, bool ours)
{
    ConfigureEnsureScenario(seed);
    Sys *s = MakeCatalog(ours);
    svcfx::AddRange(s, Sys::kSize, kCatalogTag);
    s->mLoaded = (seed % 11) == 0; // test already-loaded early return too
    s->mNextInstance = 0xdeadbeefu;
    s->mIds1[99] = 777;
    s->mIds2[88] = 666;
    if (seed % 5 == 0) s->mSources.push_back(SkinRef(reinterpret_cast<cIGZUnknown *>(&F(kSrc0))));

    svcfx::gEv.clear();
    {
        ReloadPatch reload(s);
        if (ours) cTSSkinCatalogAdapters::EnsureLoaded(s, nullptr);
        else ctx.Original<void(__thiscall *)(void *)>(0xb74910)(s);
    }
    Blob b = svcfx::gEv;
    DumpCatalog(b, s);
    DumpFactoryAndFakes(b);
    gSc.activeEntries.clear();
    DestroyCatalog(s, ours);
    return b;
}

} // namespace skincat_load_test

DIFF_TEST(SkinCatalog_IsSourceOpenAt, 0xb7ae10)
{
    using namespace skincat_load_test;
    CatalogCtorPatches ctorPatches;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    for (uint32_t seed = 0; seed < 16; ++seed) {
        const Blob orig = RunIsSourceOpenAtSide(ctx, seed, false);
        const Blob ours = RunIsSourceOpenAtSide(ctx, seed, true);
        svcfx::Same(ctx, orig, ours, "IsSourceOpenAt", seed);
    }
}

DIFF_TEST(SkinCatalog_SelectSourceAt, 0xb81820)
{
    using namespace skincat_load_test;
    CatalogCtorPatches ctorPatches;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    for (uint32_t seed = 0; seed < 48; ++seed) {
        const Blob orig = RunSelectSourceAtSide(ctx, seed, false);
        const Blob ours = RunSelectSourceAtSide(ctx, seed, true);
        svcfx::Same(ctx, orig, ours, "SelectSourceAt", seed);
    }
}

DIFF_TEST(SkinCatalog_ConfigureDirectorySegment, 0xb81d30)
{
    using namespace skincat_load_test;
    for (bool passNull : {true, false}) {
        const Blob orig = RunConfigureDirSegSide(ctx, passNull, false);
        const Blob ours = RunConfigureDirSegSide(ctx, passNull, true);
        svcfx::Same(ctx, orig, ours, "ConfigureDirectorySegment", passNull ? 1u : 0u);
    }
}

DIFF_TEST(SkinCatalog_LoadDirectorySource, 0xb741a0)
{
    using namespace skincat_load_test;
    CatalogCtorPatches ctorPatches;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    globals.Set(0x10c9378, &F(kFw));
    for (uint32_t seed = 0; seed < 24; ++seed) {
        const Blob orig = RunLoadDirSourceSide(ctx, seed, false);
        const Blob ours = RunLoadDirSourceSide(ctx, seed, true);
        svcfx::Same(ctx, orig, ours, "LoadDirectorySource", seed);
    }
}

DIFF_TEST(SkinCatalog_CollectSkinDirectories, 0xb7a160)
{
    using namespace skincat_load_test;
    shape::StandIn scan(0x1c5896, &DirectoryScan::Scan, &StandDirScan);
    shape::StandIn listBelow(0x1c5bcb, &DirectoryScan::ListFilesBelow, &StandDirScanListFilesBelow);
    for (uint32_t seed = 0; seed < 20; ++seed) {
        const Blob orig = RunCollectSkinDirsSide(ctx, seed, false);
        const Blob ours = RunCollectSkinDirsSide(ctx, seed, true);
        svcfx::Same(ctx, orig, ours, "CollectSkinDirectories", seed);
    }
}

DIFF_TEST(SkinCatalog_EnsureLoaded, 0xb74910)
{
    using namespace skincat_load_test;
    CatalogCtorPatches ctorPatches;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    globals.Set(svcfx::kPersistCell, &F(kPersist));
    globals.Set(0x10c9378, &F(kFw));

    shape::StandIn pathExists(0x1c1242, &cRZFile::PathExists, &StandPathExists);
    shape::StandIn dirExists(0x1c4f94, &as2::DirectoryExists, &StandDirectoryExists);
    shape::StandIn optText(0x1d0c00, &appinit::GetAppOptionText, &StandGetAppOptionText);
    shape::StandIn optList(0x1d0c60, &appinit::GetAppOptionList, &StandGetAppOptionList);
    shape::StandIn hasOpt(0x1d0cc0, &PersistHasAppOption, &StandPersistHasAppOption);
    shape::StandIn scan(0x1c5896, &DirectoryScan::Scan, &StandDirScan);
    shape::StandIn scanPat(0x1c63d4, &DirectoryScan::SetPattern, &StandDirScanSetPattern);
    shape::StandIn scanFiles(0x1c5bbd, &DirectoryScan::ListFiles, &StandDirScanListFiles);
    shape::StandIn scanBelow(0x1c5bcb, &DirectoryScan::ListFilesBelow, &StandDirScanListFilesBelow);
    shape::StandIn scanEntry(0x1c5047, &DirectoryScan::EntryAt, &StandDirScanEntryAt);
    shape::StandIn entryPath(0x1c509f, &dscan::Entry::FullPath, &StandDirEntryFullPath);

    for (uint32_t seed = 0; seed < 80; ++seed) {
        const Blob orig = RunEnsureLoadedSide(ctx, seed, false);
        const Blob ours = RunEnsureLoadedSide(ctx, seed, true);
        svcfx::Same(ctx, orig, ours, "EnsureLoaded", seed);
    }
}
