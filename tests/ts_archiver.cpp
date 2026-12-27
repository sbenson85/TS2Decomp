// Differential tests for cTSArchiver (COM class 0xb1a28c47; vtables 0xdcdf24 +0, 0xdcdf40 +8) and its direct
// callees ArchiveLot (0x4efd50), ArchiveSim (0x4efee0), BuildArchivePath (0x4f03c0) and AddOwnedBusinessLotValuesToFamily
// (0x54d850). The directory and file name functions under BuildArchivePath are stand-ins on both sides: no test touches a
// file.
#include "app/AppInit.h"
#include "app/SpecialFolders.h"
#include "code_patch.h"
#include "difftest.h"
#include "gz/cIGZFrameWork.h"
#include "hook/hooks.h"
#include "rz/cRZFileName.h"
#include "rz/cRZString.h"
#include "ts/cTSArchiver.h"
#include "vt_pairs.h"

#include <Windows.h>
#include <cstdint>
#include <cstring>
#include <string>
#include <vector>

namespace {

struct CodeRedirect {
    uint8_t *site;
    uint8_t saved[5];
    CodeRedirect(difftest::Context &ctx, uint32_t rva, void *target) : CodeRedirect(ctx.image.At<uint8_t>(rva), target) {}
    CodeRedirect(void *code, void *target) : site(static_cast<uint8_t *>(code))
    {
        std::memcpy(saved, site, 5);
        DWORD old = 0;
        VirtualProtect(site, 5, PAGE_EXECUTE_READWRITE, &old);
        int32_t rel = static_cast<int32_t>(reinterpret_cast<uintptr_t>(target) - (reinterpret_cast<uintptr_t>(site) + 5));
        site[0] = 0xE9;
        std::memcpy(site + 1, &rel, 4);
    }
    ~CodeRedirect() { std::memcpy(site, saved, 5); }
};

enum EvKind : int64_t {
    kAddRef = 1,
    kRelease = 2,
    kQI = 3,
    kGetSvc = 4,
    kArchiveLot = 5,
    kArchiveSim = 6,
    kBuildPath = 7,
    kInstallFile = 8,
    kDescSetStr = 9,
    kGetFamilyByLot = 10,
    kGetFunds = 11,
    kSetFunds = 12,
    kGetField70 = 13,
    kSetField70 = 14,
    kGetLotValue = 15,
};

struct Ev {
    int64_t kind;
    int64_t a;
    int64_t b;
    bool operator==(const Ev &) const = default;
};

std::vector<Ev> gEv;

struct FakeUnknown : cIGZUnknown {
    int id = 0;
    uint32_t refs = 10;
    uint32_t acceptIid = 0;
    void *qiResult = nullptr;
    bool QueryInterface(uint32_t riid, void **ppvObj) override
    {
        gEv.push_back({kQI, id, static_cast<int64_t>(riid)});
        if (acceptIid != 0 && riid == acceptIid && ppvObj != nullptr) {
            *ppvObj = qiResult ? qiResult : this;
            if (qiResult) static_cast<cIGZUnknown *>(qiResult)->AddRef();
            else AddRef();
            return true;
        }
        return false;
    }
    uint32_t AddRef() override
    {
        gEv.push_back({kAddRef, id, static_cast<int64_t>(refs + 1)});
        return ++refs;
    }
    uint32_t Release() override
    {
        gEv.push_back({kRelease, id, static_cast<int64_t>(refs - 1)});
        return --refs;
    }
};

struct FakeDesc : cITSArchiveDesc {
    uint32_t refs = 10;
    std::string lastPath;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++refs; }
    uint32_t Release() override { return --refs; }
    bool GetString(uint32_t, cIGZString *) override { return false; }
    void SetString(uint32_t key, const cIGZString *value) override
    {
        const char *text = reinterpret_cast<const cRZString *>(value)->Data();
        lastPath = text ? text : "";
        gEv.push_back({kDescSetStr, static_cast<int64_t>(key), static_cast<int64_t>(lastPath.size())});
    }
    void Clear() override {}
};

// Fake framework (slot 5 GetSystemService)
void *gFakeFwVt[16]{};
struct FakeFw {
    void **vt = gFakeFwVt;
};
FakeUnknown *gSvcToReturn = nullptr;

bool __fastcall FakeGetSystemService(void *, void *, uint32_t svcId, uint32_t iid, void **out)
{
    gEv.push_back({kGetSvc, static_cast<int64_t>(svcId), static_cast<int64_t>(iid)});
    if (gSvcToReturn != nullptr && out != nullptr) {
        *out = gSvcToReturn;
        gSvcToReturn->AddRef();
        return true;
    }
    return false;
}

uint32_t gArchiveLotRet = 0;
uint32_t gArchiveSimRet = 0;

uint32_t __fastcall FakeArchiveLot(cTSArchiver *, void *, cITSLotInfo *lot, cITSArchiveDesc *desc)
{
    gEv.push_back({kArchiveLot, lot != nullptr ? 1 : 0, desc != nullptr ? 1 : 0});
    return gArchiveLotRet;
}

uint32_t __fastcall FakeArchiveSim(cTSArchiver *, void *, cIGZUnknown *outfit, cITSArchiveDesc *desc)
{
    gEv.push_back({kArchiveSim, outfit != nullptr ? 1 : 0, desc != nullptr ? 1 : 0});
    return gArchiveSimRet;
}

cRZString *__cdecl FakeBuildPath(cRZString *out, uint32_t dirId, void *baseName)
{
    gEv.push_back({kBuildPath, static_cast<int64_t>(dirId), baseName != nullptr ? 1 : 0});
    // Synthetic path literal: all filesystem calls are intercepted, nothing touches host disk.
    out->Construct("C:\\PackagedLots\\TestLot_Archive.Sims2Pack");
    return out;
}

// Fake cITSCustomContentSupport (slot 1 AddRef, slot 2 Release, slot 3 InstallFile)
void *gFakeCcsVt[8]{};
struct FakeCcs {
    void **vt = gFakeCcsVt;
    int id = 30;
    uint32_t refs = 10;
    bool installRet = true;
};

uint32_t __fastcall CcsAddRef(FakeCcs *self, void *)
{
    gEv.push_back({kAddRef, self->id, static_cast<int64_t>(self->refs + 1)});
    return ++self->refs;
}
uint32_t __fastcall CcsRelease(FakeCcs *self, void *)
{
    gEv.push_back({kRelease, self->id, static_cast<int64_t>(self->refs - 1)});
    return --self->refs;
}
bool __fastcall CcsInstallFile(FakeCcs *self, void *, void *baseName, cRZString *archivePath)
{
    gEv.push_back({kInstallFile, baseName != nullptr ? 1 : 0, static_cast<int64_t>(archivePath->mString.size())});
    return self->installRet;
}

// Fake cITSFamily (slot 1 AddRef, slot 2 Release, slot 41 GetFamilyId, slot 53 GetFunds, slot 54 SetFunds,
// slot 55 GetField70, slot 56 SetField70)
void *gFakeFamilyVt[64]{};
struct FakeFamily {
    void **vt = gFakeFamilyVt;
    int id = 40;
    uint32_t refs = 10;
    uint32_t familyId = 7;
    int32_t funds = 1000;
    uint32_t field70 = 2000;
};

uint32_t __fastcall FamAddRef(FakeFamily *f, void *)
{
    gEv.push_back({kAddRef, f->id, static_cast<int64_t>(f->refs + 1)});
    return ++f->refs;
}
uint32_t __fastcall FamRelease(FakeFamily *f, void *)
{
    gEv.push_back({kRelease, f->id, static_cast<int64_t>(f->refs - 1)});
    return --f->refs;
}
uint32_t __fastcall FamGetId(FakeFamily *f, void *) { return f->familyId; }
int32_t __fastcall FamGetFunds(FakeFamily *f, void *)
{
    gEv.push_back({kGetFunds, f->id, f->funds});
    return f->funds;
}
void __fastcall FamSetFunds(FakeFamily *f, void *, int32_t v)
{
    f->funds = v;
    gEv.push_back({kSetFunds, f->id, v});
}
uint32_t __fastcall FamGetField70(FakeFamily *f, void *)
{
    gEv.push_back({kGetField70, f->id, static_cast<int64_t>(f->field70)});
    return f->field70;
}
void __fastcall FamSetField70(FakeFamily *f, void *, uint32_t v)
{
    f->field70 = v;
    gEv.push_back({kSetField70, f->id, static_cast<int64_t>(v)});
}

// Fake cITSLotInfo (slot 18 GetLotNumber, slot 19 GetBaseName, slot 33 GetUnidentified4C)
void *gFakeLotVt[40]{};
struct FakeLot {
    void **vt = gFakeLotVt;
    int32_t lotNumber = 1;
    void *baseName = reinterpret_cast<void *>(0x12345678);
    int32_t ownerNeighborId = 0;
};

int32_t __fastcall LotGetNumber(FakeLot *l, void *) { return l->lotNumber; }
void *__fastcall LotGetBaseName(FakeLot *l, void *) { return l->baseName; }
int32_t __fastcall LotGetOwner(FakeLot *l, void *) { return l->ownerNeighborId; }

// Fake cITSNeighbor (slot 16 GetAttribute)
void *gFakeNeighborVt[20]{};
struct FakeNeighbor {
    void **vt = gFakeNeighborVt;
    int32_t id = 0;
    uint16_t familyAttr = 0;
};

uint16_t __fastcall NeighborGetAttr(FakeNeighbor *n, void *, int32_t attr)
{
    return attr == 0x3d ? n->familyAttr : 0;
}

// Fake cITSNeighborhood (slot 23 GetLotValue)
void *gFakeNhoodVt[28]{};
struct FakeNhood {
    void **vt = gFakeNhoodVt;
    int32_t value = 0;
    uint8_t ok = 1;
};

uint8_t __fastcall NhoodGetLotValue(FakeNhood *n, void *, int32_t lotNum, int32_t *outVal, uint8_t *fa, uint8_t *fb,
                                    uint8_t flag)
{
    gEv.push_back({kGetLotValue, lotNum, flag});
    if (n->ok) *outVal = n->value;
    if (fa) *fa = 0;
    if (fb) *fb = 0;
    return n->ok;
}

// Fake cITSFamilyManager (slot 10 GetFamilyByLot)
void *gFakeFamMgrVt[16]{};
struct FakeFamMgr {
    void **vt = gFakeFamMgrVt;
    FakeFamily *ret = nullptr;
};

void *__fastcall FamMgrGetByLot(FakeFamMgr *m, void *, uint32_t lot)
{
    gEv.push_back({kGetFamilyByLot, static_cast<int64_t>(lot), m->ret != nullptr ? 1 : 0});
    return m->ret;
}

// Fake cITSNeighborManager (slot 16 GetNeighbor)
void *gFakeNeighMgrVt[20]{};
struct FakeNeighMgr {
    void **vt = gFakeNeighMgrVt;
    std::vector<FakeNeighbor *> list;
};

void *__fastcall NeighMgrGet(FakeNeighMgr *m, void *, int32_t id, uint8_t includeAll)
{
    if (includeAll != 1) return nullptr;
    for (auto *n : m->list) {
        if (n->id == id) return n;
    }
    return nullptr;
}

// Fake cITSNeighborhoodGroupData (slot 15 GetByKey, slot 19 BeginIteration, slot 20 Next)
void *gFakeGroupDataVt[24]{};
struct FakeGroupData {
    void **vt = gFakeGroupDataVt;
    std::vector<FakeLot *> lots;
    std::vector<FakeNhood *> nhoods;
    size_t cursor = 0;
};

void *__fastcall GroupGetByKey(FakeGroupData *g, void *, int32_t lotNum)
{
    for (size_t i = 0; i < g->lots.size(); ++i) {
        if (g->lots[i]->lotNumber == lotNum) return g->nhoods[i];
    }
    return nullptr;
}
uint32_t __fastcall GroupBegin(FakeGroupData *g, void *)
{
    g->cursor = 0;
    if (g->lots.empty()) return 0;
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g->lots[g->cursor++]));
}
uint32_t __fastcall GroupNext(FakeGroupData *g, void *)
{
    if (g->cursor >= g->lots.size()) return 0;
    return static_cast<uint32_t>(reinterpret_cast<uintptr_t>(g->lots[g->cursor++]));
}

// Fake cITSGlobals (slot 7 GetUnidentified34, slot 9 GetFamilyManager, slot 10 GetNeighborManager)
void *gFakeGlobalsVt[16]{};
struct FakeGlobals {
    void **vt = gFakeGlobalsVt;
    FakeGroupData *groupData = nullptr;
    FakeFamMgr *famMgr = nullptr;
    FakeNeighMgr *neighMgr = nullptr;
};

void *__fastcall GlobGetGroupData(FakeGlobals *g, void *) { return g->groupData; }
void *__fastcall GlobGetFamMgr(FakeGlobals *g, void *) { return g->famMgr; }
void *__fastcall GlobGetNeighMgr(FakeGlobals *g, void *) { return g->neighMgr; }

void InitTables()
{
    gFakeFwVt[5] = reinterpret_cast<void *>(&FakeGetSystemService);
    gFakeCcsVt[1] = reinterpret_cast<void *>(&CcsAddRef);
    gFakeCcsVt[2] = reinterpret_cast<void *>(&CcsRelease);
    gFakeCcsVt[3] = reinterpret_cast<void *>(&CcsInstallFile);
    gFakeFamilyVt[1] = reinterpret_cast<void *>(&FamAddRef);
    gFakeFamilyVt[2] = reinterpret_cast<void *>(&FamRelease);
    gFakeFamilyVt[41] = reinterpret_cast<void *>(&FamGetId);
    gFakeFamilyVt[53] = reinterpret_cast<void *>(&FamGetFunds);
    gFakeFamilyVt[54] = reinterpret_cast<void *>(&FamSetFunds);
    gFakeFamilyVt[55] = reinterpret_cast<void *>(&FamGetField70);
    gFakeFamilyVt[56] = reinterpret_cast<void *>(&FamSetField70);
    gFakeLotVt[18] = reinterpret_cast<void *>(&LotGetNumber);
    gFakeLotVt[19] = reinterpret_cast<void *>(&LotGetBaseName);
    gFakeLotVt[33] = reinterpret_cast<void *>(&LotGetOwner);
    gFakeNeighborVt[16] = reinterpret_cast<void *>(&NeighborGetAttr);
    gFakeNhoodVt[23] = reinterpret_cast<void *>(&NhoodGetLotValue);
    gFakeFamMgrVt[10] = reinterpret_cast<void *>(&FamMgrGetByLot);
    gFakeNeighMgrVt[16] = reinterpret_cast<void *>(&NeighMgrGet);
    gFakeGroupDataVt[15] = reinterpret_cast<void *>(&GroupGetByKey);
    gFakeGroupDataVt[19] = reinterpret_cast<void *>(&GroupBegin);
    gFakeGroupDataVt[20] = reinterpret_cast<void *>(&GroupNext);
    gFakeGlobalsVt[7] = reinterpret_cast<void *>(&GlobGetGroupData);
    gFakeGlobalsVt[9] = reinterpret_cast<void *>(&GlobGetFamMgr);
    gFakeGlobalsVt[10] = reinterpret_cast<void *>(&GlobGetNeighMgr);
}

const void *ReadVptr(const void *obj)
{
    const void *vt = nullptr;
    std::memcpy(&vt, obj, sizeof(vt));
    return vt;
}

void WriteVptr(void *obj, const void *vt)
{
    std::memcpy(obj, &vt, sizeof(vt));
}

} // namespace

DIFF_TEST(cTSArchiver_CreateDestructQIAndFaces, 0x4f0320)
{
    InitTables();
    using CreateFn = cITSArchiver *(__cdecl *)();
    using QiFn = bool(__thiscall *)(void *, uint32_t, void **);
    using DtorFn = cTSArchiver *(__thiscall *)(void *, uint32_t);
    auto origCreate = ctx.Original<CreateFn>(0x4f0320);
    auto origQi = ctx.Original<QiFn>(0x4f08a0);
    auto origQi8 = ctx.Original<QiFn>(0x4f08df);
    auto origDtor = ctx.Original<DtorFn>(0x4efce0);

    // 1. Create() returns cITSArchiver* (+8 face) with both vtables set.
    cITSArchiver *aFace = origCreate();
    cITSArchiver *bFace = cTSArchiverAdapters::Create();
    if (!aFace || !bFace) ctx.Fail("Create returned null");
    auto *aObj = reinterpret_cast<cTSArchiver *>(reinterpret_cast<uint8_t *>(aFace) - 8);
    auto *bObj = static_cast<cTSArchiver *>(bFace);
    if (ReadVptr(aObj) != ctx.image.At<void>(cTSArchiver::kVTable) ||
        ReadVptr(aFace) != ctx.image.At<void>(cTSArchiver::kArchiverVTable))
        ctx.Fail("orig Create vtable mismatch");
    if (ReadVptr(bObj) != cTSArchiver::OwnVTable() || ReadVptr(bFace) != cTSArchiver::OwnArchiverVTable())
        ctx.Fail("our Create vtable mismatch");
    if (aObj->mCustomContentSupport != nullptr || bObj->mCustomContentSupport != nullptr)
        ctx.Fail("Create mCustomContentSupport not null");
    origDtor(aObj, 1);
    cTSArchiverAdapters::DeletingDestruct(bObj, nullptr, 1);

    // 2. DeletingDestruct (flags=0 and flags=1) with and without mCustomContentSupport: bit 0 alone frees the object.
    shape::DeleteRecorder deletes;
    for (uint32_t flags : {0u, 1u}) {
        for (bool withSvc : {false, true}) {
            FakeCcs ccs;
            auto run = [&](bool useOrig) {
                ccs.refs = 10;
                gEv.clear();
                auto *face = useOrig ? origCreate() : cTSArchiverAdapters::Create();
                auto *obj = reinterpret_cast<cTSArchiver *>(reinterpret_cast<uint8_t *>(face) - 8);
                if (withSvc) obj->mCustomContentSupport = reinterpret_cast<cITSCustomContentSupport *>(&ccs);
                deletes.Begin();
                auto *ret = useOrig ? origDtor(obj, flags) : cTSArchiverAdapters::DeletingDestruct(obj, nullptr, flags);
                deletes.End();
                if (ret != obj) ctx.Fail("DeletingDestruct returned wrong ptr");
                const bool frees = (flags & 1u) != 0;
                if (deletes.Deleted(obj) != frees ||
                    (frees && !deletes.Is(deletes.Count() - 1, obj, sizeof(cTSArchiver))))
                    ctx.Fail("DeletingDestruct flags=%u orig=%d: wrong delete of the object", flags, useOrig);
                deletes.Release();
                if (!frees) ::operator delete(obj, sizeof(cTSArchiver));
                return std::pair<uint32_t, std::vector<Ev>>(ccs.refs, gEv);
            };
            if (run(true) != run(false)) ctx.Fail("DeletingDestruct mismatch flags=%u withSvc=%d", flags, withSvc);
        }
    }

    // 3. QueryInterface on BOTH primary (+0) and secondary (+8) faces, plus AddRef/Release on both faces!
    static const uint32_t kIids[] = {0, 1, cITSArchiver::kIID, 0x12345678};
    for (uint32_t iid : kIids) {
        for (bool nullOut : {false, true}) {
            for (bool viaFace8 : {false, true}) {
                auto run = [&](int mode) {
                    auto *obj = new cTSArchiver();
                    cITSArchiver *face = obj;
                    obj->AddRef();
                    void *out = reinterpret_cast<void *>(0xdeadbeef);
                    void **pout = nullOut ? nullptr : &out;
                    bool r = false;
                    if (mode == 0) {
                        WriteVptr(obj, ctx.image.At<void>(cTSArchiver::kVTable));
                        WriteVptr(face, ctx.image.At<void>(cTSArchiver::kArchiverVTable));
                        r = viaFace8 ? origQi8(face, iid, pout) : origQi(obj, iid, pout);
                        WriteVptr(obj, cTSArchiver::OwnVTable());
                        WriteVptr(face, cTSArchiver::OwnArchiverVTable());
                    } else if (mode == 1) {
                        r = cTSArchiverAdapters::QueryInterface(obj, nullptr, iid, pout);
                    } else {
                        r = viaFace8 ? face->QueryInterface(iid, pout)
                                     : static_cast<rz::cRZUnknown *>(obj)->QueryInterface(iid, pout);
                    }
                    intptr_t outDelta = (out == reinterpret_cast<void *>(0xdeadbeef))
                                            ? -1
                                            : (reinterpret_cast<uint8_t *>(out) - reinterpret_cast<uint8_t *>(obj));
                    uint32_t rc = obj->mRefCount;
                    delete obj;
                    return std::tuple<bool, intptr_t, uint32_t>(r, outDelta, rc);
                };
                auto a = run(0), b = run(1), c = run(2);
                if (a != b || a != c) ctx.Fail("QI mismatch iid=0x%x nullOut=%d face8=%d", iid, nullOut, viaFace8);
            }
        }
    }

    // Exercise AddRef/Release through BOTH primary (+0) and secondary (+8) faces of our compiler-emitted vtables!
    {
        cITSArchiver *face = cTSArchiver::Create();
        auto *obj = static_cast<cTSArchiver *>(face);
        auto *unk = static_cast<rz::cRZUnknown *>(obj);
        if (unk->AddRef() != 1) ctx.Fail("+0 AddRef mismatch");
        if (face->AddRef() != 2) ctx.Fail("+8 AddRef mismatch");
        if (unk->Release() != 1) ctx.Fail("+0 Release mismatch");
        if (face->Release() != 0) ctx.Fail("+8 Release delete mismatch");
    }
}

DIFF_TEST(cTSArchiver_ArchiveDispatch, 0x4f00e0)
{
    InitTables();
    // Dual stand-in on both original (0x4efd50) and our cTSArchiver::ArchiveLot so both sides dispatch identically
    // to FakeArchiveLot while isolating cTSArchiver::Archive's own dispatch logic.
    CodeRedirect rLotOrig(ctx, 0x4efd50, reinterpret_cast<void *>(&FakeArchiveLot));
    CodeRedirect rLotOurs(MemberAddress<&cTSArchiver::ArchiveLot>(), reinterpret_cast<void *>(&FakeArchiveLot));
    shape::StandIn archiveSim(0x4efee0, &cTSArchiver::ArchiveSim, &FakeArchiveSim);

    using ArchiveFn = uint32_t(__thiscall *)(void *, cIGZUnknown *, cITSArchiveDesc *);
    auto origArchive = ctx.Original<ArchiveFn>(0x4f00e0);

    void **fwGlobal = ctx.image.At<void *>(0x10c9378);
    void *savedFw = *fwGlobal;
    struct FwRestore {
        void **slot;
        void *saved;
        ~FwRestore() { *slot = saved; }
    } fwRestore{fwGlobal, savedFw};

    FakeFw fw;
    struct Case {
        bool nullObj;
        bool hasCachedSvc;
        bool hasFw;
        bool svcFound;
        uint32_t acceptIid;
        uint32_t helperRet;
    };
    static const Case kCases[] = {
        {true, false, false, false, 0, 0},
        {false, false, false, false, 0, 0},
        {false, false, true, false, 0, 0},
        {false, false, true, true, 0, 0},
        {false, false, true, true, cTSArchiver::kLotInfoIid, 0},
        {false, true, false, false, cTSArchiver::kLotInfoIid, 5},
        {false, true, false, false, cTSArchiver::kSimOutfitDataIid, 0},
        {false, true, false, false, cTSArchiver::kSimOutfitDataIid, 4},
    };
    for (const auto &tc : kCases) {
        FakeUnknown svc, target, lotObj, outfitObj;
        FakeDesc desc;
        svc.id = 1;
        target.id = 2;
        lotObj.id = 3;
        outfitObj.id = 4;
        target.acceptIid = tc.acceptIid;
        target.qiResult = (tc.acceptIid == cTSArchiver::kLotInfoIid) ? &lotObj : &outfitObj;
        gArchiveLotRet = tc.helperRet;
        gArchiveSimRet = tc.helperRet;

        auto run = [&](int mode) {
            svc.refs = 10;
            target.refs = 10;
            lotObj.refs = 10;
            outfitObj.refs = 10;
            gEv.clear();
            *fwGlobal = tc.hasFw ? &fw : nullptr;
            gSvcToReturn = tc.svcFound ? &svc : nullptr;
            cTSArchiver arch;
            cITSArchiver *face = &arch;
            if (tc.hasCachedSvc) arch.mCustomContentSupport = reinterpret_cast<cITSCustomContentSupport *>(&svc);
            cIGZUnknown *objArg = tc.nullObj ? nullptr : &target;
            uint32_t r = 0;
            if (mode == 0) r = origArchive(face, objArg, &desc);
            else if (mode == 1) r = cTSArchiverAdapters::Archive(face, nullptr, objArg, &desc);
            else r = face->Archive(objArg, &desc);
            bool svcSet = (arch.mCustomContentSupport != nullptr);
            arch.mCustomContentSupport = nullptr; // avoid extra Release in ~cTSArchiver
            return std::tuple<uint32_t, bool, uint32_t, uint32_t, uint32_t, std::vector<Ev>>(
                r, svcSet, svc.refs, lotObj.refs, outfitObj.refs, gEv);
        };
        auto a = run(0), b = run(1), c = run(2);
        if (a != b || a != c) ctx.Fail("Archive dispatch mismatch (iid=0x%x)", tc.acceptIid);
    }
}

DIFF_TEST(cTSArchiver_ArchiveLotAndBusinessFunds, 0x4efd50)
{
    InitTables();
    shape::StandIn buildPath(0x4f03c0, &cTSArchiver::BuildArchivePath, &FakeBuildPath);

    using ArchiveLotFn = uint32_t(__thiscall *)(void *, cITSLotInfo *, cITSArchiveDesc *);
    using AddBizFn = void(__cdecl *)(cITSFamily *);
    auto origArchiveLot = ctx.Original<ArchiveLotFn>(0x4efd50);
    auto origAddBiz = ctx.Original<AddBizFn>(0x54d850);

    void **globalsSlot = ctx.image.At<void *>(0x10cc288);
    void *savedGlobals = *globalsSlot;
    struct GlobRestore {
        void **slot;
        void *saved;
        ~GlobRestore() { *slot = saved; }
    } globRestore{globalsSlot, savedGlobals};

    // 1. AddOwnedBusinessLotValuesToFamily (0x54d850) standalone cases: null family, empty, mixed owned/unowned lots.
    {
        FakeFamily fam;
        FakeLot l1, l2, l3, l4, l5;
        l1.lotNumber = 10; l1.ownerNeighborId = 0;   // unowned
        l2.lotNumber = 11; l2.ownerNeighborId = 99;  // missing neighbor
        l3.lotNumber = 12; l3.ownerNeighborId = 101; // different family
        l4.lotNumber = 13; l4.ownerNeighborId = 102; // matching family, GetLotValue fails
        l5.lotNumber = 14; l5.ownerNeighborId = 103; // matching family, GetLotValue succeeds (+4500)
        FakeNeighbor n1, n2, n3;
        n1.id = 101; n1.familyAttr = 8;
        n2.id = 102; n2.familyAttr = 7;
        n3.id = 103; n3.familyAttr = 7;
        FakeNhood h1, h2, h3, h4, h5;
        h4.ok = 0; h4.value = 9999;
        h5.ok = 1; h5.value = 4500;
        FakeGroupData gd;
        gd.lots = {&l1, &l2, &l3, &l4, &l5};
        gd.nhoods = {&h1, &h2, &h3, &h4, &h5};
        FakeNeighMgr nm;
        nm.list = {&n1, &n2, &n3};
        FakeGlobals gl;
        gl.groupData = &gd;
        gl.neighMgr = &nm;
        *globalsSlot = &gl;

        for (bool nullFam : {true, false}) {
            auto run = [&](bool useOrig) {
                fam.familyId = 7;
                fam.funds = 1200;
                fam.field70 = 500;
                gEv.clear();
                auto *arg = nullFam ? nullptr : reinterpret_cast<cITSFamily *>(&fam);
                if (useOrig) origAddBiz(arg);
                else cTSArchiverAdapters::AddOwnedBusinessLotValuesToFamily(arg);
                return std::tuple<int32_t, uint32_t, std::vector<Ev>>(fam.funds, fam.field70, gEv);
            };
            auto a = run(true), b = run(false);
            if (a != b) ctx.Fail("AddOwnedBusinessLotValuesToFamily mismatch (nullFam=%d)", nullFam);
            if (!nullFam && (std::get<0>(a) != 5700 || std::get<1>(a) != 5700))
                ctx.Fail("AddOwnedBusinessLotValuesToFamily wrong funds=%d field70=%u", std::get<0>(a), std::get<1>(a));
        }
    }

    // 2. ArchiveLot (0x4efd50): with/without family, install succeeds/fails, with/without desc!
    for (bool withFamily : {false, true}) {
        for (bool installOk : {false, true}) {
            for (bool withDesc : {false, true}) {
                FakeFamily fam;
                FakeLot targetLot, bizLot;
                targetLot.lotNumber = 20;
                bizLot.lotNumber = 21;
                bizLot.ownerNeighborId = 201;
                FakeNeighbor ownerN;
                ownerN.id = 201;
                ownerN.familyAttr = 7;
                FakeNhood bizH;
                bizH.ok = 1;
                bizH.value = 3000;
                FakeGroupData gd;
                gd.lots = {&bizLot};
                gd.nhoods = {&bizH};
                FakeNeighMgr nm;
                nm.list = {&ownerN};
                FakeFamMgr fm;
                fm.ret = withFamily ? &fam : nullptr;
                FakeGlobals gl;
                gl.groupData = &gd;
                gl.famMgr = &fm;
                gl.neighMgr = &nm;
                *globalsSlot = &gl;

                FakeCcs ccs;
                ccs.installRet = installOk;
                FakeDesc desc;

                auto run = [&](bool useOrig) {
                    fam.refs = 10;
                    fam.familyId = 7;
                    fam.funds = 2500;
                    fam.field70 = 1800;
                    desc.lastPath.clear();
                    gEv.clear();
                    cTSArchiver arch;
                    arch.mCustomContentSupport = reinterpret_cast<cITSCustomContentSupport *>(&ccs);
                    auto *lotArg = reinterpret_cast<cITSLotInfo *>(&targetLot);
                    cITSArchiveDesc *descArg = withDesc ? &desc : nullptr;
                    uint32_t r = useOrig ? origArchiveLot(&arch, lotArg, descArg)
                                         : cTSArchiverAdapters::ArchiveLot(&arch, nullptr, lotArg, descArg);
                    arch.mCustomContentSupport = nullptr;
                    return std::tuple<uint32_t, int32_t, uint32_t, uint32_t, std::string, std::vector<Ev>>(
                        r, fam.funds, fam.field70, fam.refs, desc.lastPath, gEv);
                };
                auto a = run(true), b = run(false);
                if (a != b)
                    ctx.Fail("ArchiveLot mismatch (withFamily=%d installOk=%d withDesc=%d)", withFamily, installOk,
                             withDesc);
            }
        }
    }
}

namespace {

std::vector<std::string> gCalls;

// A descriptor whose strings the case gives (null: GetString answers false and leaves the string alone).
struct SimDesc final : cITSArchiveDesc {
    const char *simName = nullptr;
    const char *fallbackName = nullptr;
    const char *description = nullptr;
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return gCalls.push_back("AddRef"), 2; }
    uint32_t Release() override { return gCalls.push_back("Release"), 1; }
    bool GetString(uint32_t key, cIGZString *out) override
    {
        gCalls.push_back("get " + std::to_string(key) + " over '" + out->ToChar() + "'");
        const char *const text = key == cTSArchiver::kSimNameKey           ? simName
                                 : key == cTSArchiver::kSimFallbackNameKey ? fallbackName
                                                                           : description;
        if (text != nullptr) out->FromChar(text);
        return text != nullptr;
    }
    void SetString(uint32_t key, const cIGZString *value) override
    {
        gCalls.push_back("set " + std::to_string(key) + " " + value->ToChar());
    }
    void Clear() override { gCalls.push_back("Clear"); }
};

cRZString *__cdecl StandBuildPath(cRZString *out, uint32_t dirId, const cIGZString *baseName)
{
    gCalls.push_back("path " + std::to_string(dirId) + " '" + baseName->ToChar() + "'");
    // Synthetic path literal: nothing opens it.
    out->Construct("C:\\PackagedSims\\An archive name for the heap.Sims2Pack");
    return out;
}

uint32_t gInstallSimAnswer = 0;
uint32_t __fastcall CcsInstallSim(FakeCcs *, void *, cIGZUnknown *outfit, cIGZString *target, cIGZString *description)
{
    gCalls.push_back("install " + std::to_string(reinterpret_cast<uintptr_t>(outfit)) + " " + target->ToChar() + " '" +
                     description->ToChar() + "'");
    return gInstallSimAnswer;
}

// The application directory, its creation and the unique name, for BuildArchivePath.
const char *gDirectory = "";
const char *gUniqueName = nullptr; // what MakeUniqueName leaves (null: the name it was given)

bool __cdecl StandAppOptionText(uint32_t id, cIGZString *out, uint32_t a, uint32_t b, int32_t mask)
{
    gCalls.push_back("option " + std::to_string(id) + " " + std::to_string(a) + " " + std::to_string(b) + " " +
                     std::to_string(mask) + " over '" + out->ToChar() + "'");
    out->FromChar(gDirectory);
    return gDirectory[0] != '\0';
}

uint8_t __cdecl StandEnsureDirectory(cRZString *path)
{
    gCalls.push_back("ensure " + path->mString);
    return path->mString.size() > 4;
}

bool __cdecl StandMakeUniqueName(cRZString *name, cRZString *dir, const cRZString *ext)
{
    gCalls.push_back("unique '" + name->mString + "' in " + dir->mString + " ext " + ext->mString);
    if (gUniqueName != nullptr) name->mString = gUniqueName;
    return gUniqueName != nullptr;
}

} // namespace

DIFF_TEST(cTSArchiver_ArchiveSim, 0x4efee0)
{
    InitTables();
    gFakeCcsVt[4] = reinterpret_cast<void *>(&CcsInstallSim);
    shape::StandIn buildPath(0x4f03c0, &cTSArchiver::BuildArchivePath, &StandBuildPath);
    auto original = ctx.Original<uint32_t(__thiscall *)(void *, cIGZUnknown *, cITSArchiveDesc *)>(0x4efee0);
    const char *const longText = "a description that is long enough for a heap block of its own";
    for (const uint32_t answer : {0u, 1u, 0xffffff00u, 0x80u}) { // a bool in al
        gInstallSimAnswer = answer;
        for (int strings = -1; strings < 8; ++strings) { // -1: no descriptor; else a bit per string it has
            SimDesc desc;
            if (strings & 1) desc.simName = "Nervous";
            if (strings & 2) desc.fallbackName = "a fallback name long enough for the heap";
            if (strings & 4) desc.description = longText;
            auto *const outfit = reinterpret_cast<cIGZUnknown *>(0x1234);
            FakeCcs ccs;
            auto run = [&](bool useOriginal) {
                gCalls.clear();
                cTSArchiver archiver;
                archiver.mCustomContentSupport = reinterpret_cast<cITSCustomContentSupport *>(&ccs);
                cITSArchiveDesc *const descriptor = strings < 0 ? nullptr : &desc;
                difftest::AllocationCounter heap;
                const uint32_t result = useOriginal ? original(&archiver, outfit, descriptor)
                                                    : cTSArchiverAdapters::ArchiveSim(&archiver, nullptr, outfit, descriptor);
                heap.Stop();
                archiver.mCustomContentSupport = nullptr;
                return std::pair(result, gCalls);
            };
            const auto theirs = run(true), ours = run(false);
            ++ctx.cases;
            if (theirs != ours) ctx.Fail("strings %d answer %x: %u, original %u", strings, answer, ours.first, theirs.first);
            if (theirs.first != ((answer & 0xff) != 0 ? 0u : 5u)) ctx.Fail("the original answers %u", theirs.first);
        }
    }
}

DIFF_TEST(cTSArchiver_BuildArchivePath, 0x4f03c0)
{
    shape::StandIn optionText(0x1d0c00, &appinit::GetAppOptionText, &StandAppOptionText);
    shape::StandIn ensureDirectory(0x1c5031, &folders::EnsureDirectory, &StandEnsureDirectory);
    shape::StandIn uniqueName(0x1c1853, &cRZFileName::MakeUniqueName, &StandMakeUniqueName);
    using Fn = cRZString *(__cdecl *)(cRZString *, uint32_t, const cIGZString *);
    auto original = ctx.Original<Fn>(0x4f03c0);
    // The same function: the string comes back through the first argument.
    const auto ours = reinterpret_cast<Fn>(&cTSArchiver::BuildArchivePath);

    // Synthetic path literals: nothing opens them.
    for (const char *directory : {"", "C:\\Lots\\", "C:/Documents/A directory/PackagedLots/", "C:/a\\b/c"}) {
        for (const char *name : {"", "Lot", "a lot's name that is long enough for the heap"}) {
            for (const char *unique : {static_cast<const char *>(nullptr), "", "Lot_1", "a lot's name that is long enough for the heap_2"}) {
                gDirectory = directory;
                gUniqueName = unique;
                auto run = [&](Fn build) {
                    gCalls.clear();
                    const cRZString baseName(name);
                    alignas(cRZString) unsigned char raw[sizeof(cRZString)];
                    auto *const out = reinterpret_cast<cRZString *>(raw);
                    const bool same = build(out, cTSArchiver::kPackagedSimsDirId, &baseName) == out;
                    auto result = std::tuple(same, out->mString, out->mRefCount, baseName.mString, gCalls);
                    out->Destruct();
                    return result;
                };
                const auto theirs = run(original), mine = run(ours);
                ++ctx.cases;
                if (theirs != mine)
                    ctx.Fail("'%s' '%s': '%s', original '%s'", directory, name, std::get<1>(mine).c_str(), std::get<1>(theirs).c_str());
            }
        }
    }
}
