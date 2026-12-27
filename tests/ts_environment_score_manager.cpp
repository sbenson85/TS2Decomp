// Differential tests for cTSEnvironmentScoreManager (src/ts/cTSEnvironmentScoreManager.{h,cpp}).
//
// Builds original objects through factory 0x45a650 and ours through cTSEnvironmentScoreManager::Create(), invokes
// every virtual slot through the object's own vtable (0x45b560, 0x45a3a0, 0x45b5a0, 0x45a3b0, folded 0x1a9f00 ->
// slot 6, 0x45b840, 0x45ad30, 0x45b730, 0x45a930, 0x45a870, 0x45a290), and tests every internal helper RVA directly
// (0x45a2d0, 0x45a7d0, 0x45ae20, 0x45b010, 0x45b1b0, 0x45b360, 0x45b530, 0x45b5c0, 0x45b6a0, 0x45b750, 0x45b870,
// 0x45b9e0, 0x45ba50, 0x45bcc0).
//
// Narrowings / notes:
// - Shutdown (0x45b840) passes size 4 to operator delete(mObjectCurve, 4) in the original, leaking
//   cTSPiecewiseFunction's internal vectors (marked ORIGINAL-BUG in src/ts/cTSEnvironmentScoreManager.cpp).
//   Our Shutdown deletes mObjectCurve cleanly; the Shutdown test compares mObjectCurve == nullptr and the
//   RemoveNotifications call sequence, not the leaked internal vector frees.
// - Image globals touched during tests (0x10c9378 framework, 0x10cc288 TSGlobals, 0x10cc298 GetWorldDB,
//   0x10cc45c worldsvc::CachedWorldDB, 0x10cc2ac GetCachedSimulator, 0x10f51a8 cTSString resource manager) are
//   saved and restored by RAII guards on every test.
#include "code_patch.h"
#include "difftest.h"
#include "free_recorder.h"
#include "game/game.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "ifaces/GscObjectTableStub.h"
#include "ifaces/ObjectTrackerHostStub.h"
#include "ifaces/ObjectTrackerStub.h"
#include "ifaces/cITSPersonStub.h"
#include "ifaces/cTSObjectStub.h"
#include "ifaces/cTSSimulatorStub.h"
#include "rz/cRZString.h"
#include "shape.h"
#include "simantics/cEdithMTObject.h"
#include "ts/cITSCatalogProduct.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCatalog.h"
#include "ts/cTSEnvironmentScoreManager.h"
#include "ts/cTSString.h"
#include "ts_services_fixture.h"
#include "ts_string_fake.h"
#include "vt_pairs.h"
#include "world/WorldCatalog.h"
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/WorldStructureQueries.h"
#include "world/WorldTileMath.h"
#include "world/cPartitionManager.h"
#include "world/cWallEdge.h"
#include "world/cWallGraph.h"
#include "world/cWallSection.h"
#include "world/cWallVertex.h"
#include "world/cWorldDB.h"

#include <cmath>
#include <cstdint>
#include <cstdlib>
#include <cstring>
#include <limits>
#include <new>
#include <string>
#include <vector>

namespace envscore_test {

// Register vtable pair without editing tests/vt_pairs.cpp (direct symbol, safe before image mapping).
extern "C" const uint8_t ts2_cTSEnvironmentScoreManager_vftable;
#pragma comment(linker, "/alternatename:_ts2_cTSEnvironmentScoreManager_vftable=??_7cTSEnvironmentScoreManager@@6B@")

const void *OwnVTable() { return &ts2_cTSEnvironmentScoreManager_vftable; }

const vtpair::Entry kPairs[] = {
    {"cTSEnvironmentScoreManager", cTSEnvironmentScoreManager::kVTable, &OwnVTable},
};
REGISTER_VT_PAIRS(kPairs);

constexpr uint32_t kFrameworkRva = 0x10c9378;
constexpr uint32_t kTSGlobalsRva = 0x10cc288;
constexpr uint32_t kWorldDbGetterRva = 0x10cc298;
constexpr uint32_t kWorldDbSvcRva = 0x10cc45c;
constexpr uint32_t kSimulatorRva = 0x10cc2ac;

template <typename T> struct SavedGlobal {
    T *mPtr;
    T mSaved;
    SavedGlobal(const OriginalImage &img, uint32_t rva, T value) : mPtr(img.At<T>(rva)), mSaved(*mPtr) { *mPtr = value; }
    ~SavedGlobal() { *mPtr = mSaved; }
};

uint32_t Bits(float f)
{
    uint32_t b = 0;
    std::memcpy(&b, &f, 4);
    return b;
}

void PushFloat(std::vector<uint32_t> &out, float f)
{
    if (std::isnan(f)) out.push_back(0x7fc00000u);
    else out.push_back(Bits(f));
}

bool SameWords(difftest::Context &ctx, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b,
               const char *label)
{
    if (a == b) return true;
    size_t i = 0;
    while (i < a.size() && i < b.size() && a[i] == b[i]) ++i;
    ctx.Fail("%s mismatch at word %u (sizes %u/%u): orig=%08x ours=%08x", label, unsigned(i), unsigned(a.size()),
             unsigned(b.size()), i < a.size() ? a[i] : 0u, i < b.size() ? b[i] : 0u);
    return false;
}

bool SameLog(difftest::Context &ctx, const std::vector<uint32_t> &a, const std::vector<uint32_t> &b, const char *label)
{
    return SameWords(ctx, a, b, label);
}

// ---------- Recording fakes ----------

struct LogState {
    std::vector<uint32_t> events;
    void Clear() { events.clear(); }
    void Push(uint32_t v) { events.push_back(v); }
};

LogState gLog;

struct FakeMsgServer {
    void **vptr = vt;
    void *vt[8]{};
    void *expectedTarget = nullptr;

    static uint32_t __fastcall Release(FakeMsgServer *, void *)
    {
        gLog.Push(0x1002);
        return 1;
    }
    static bool __fastcall AddNotif(FakeMsgServer *self, void *, void *target, uint32_t id)
    {
        gLog.Push(0x1005);
        gLog.Push(target == self->expectedTarget ? 1u : 0u);
        gLog.Push(id);
        return true;
    }
    static bool __fastcall RemoveNotif(FakeMsgServer *self, void *, void *target, uint32_t id)
    {
        gLog.Push(0x1006);
        gLog.Push(target == self->expectedTarget ? 1u : 0u);
        gLog.Push(id);
        return true;
    }

    FakeMsgServer()
    {
        vt[2] = reinterpret_cast<void *>(&Release);
        vt[5] = reinterpret_cast<void *>(&AddNotif);
        vt[6] = reinterpret_cast<void *>(&RemoveNotif);
    }
};

struct FakeFramework {
    void **vptr = vt;
    void *vt[8]{};
    void *msgServer = nullptr;

    static bool __fastcall GetSystemService(FakeFramework *self, void *, uint32_t sid, uint32_t iid, void **out)
    {
        gLog.Push(0x2005);
        gLog.Push(sid);
        gLog.Push(iid);
        if (sid == cGZMessageServer2::kServiceId && iid == cIGZMessageServer2::kIid && self->msgServer != nullptr) {
            *out = self->msgServer;
            return true;
        }
        *out = nullptr;
        return false;
    }

    FakeFramework() { vt[5] = reinterpret_cast<void *>(&GetSystemService); }
};

struct FakeMsg2Std : cIGZMessage2Standard {
    uint32_t type = 0;
    uint32_t data1 = 0;
    uint32_t data2 = 0;
    uint32_t data3 = 0;
    bool qiOk = true;
    bool qiSetNonNullOnFail = false;

    bool QueryInterface(uint32_t riid, void **out) override
    {
        gLog.Push(0x3000);
        gLog.Push(riid);
        if (riid == cIGZMessage2Standard::kIid) {
            if (qiOk) {
                *out = this;
                return true;
            }
            if (qiSetNonNullOnFail) {
                *out = this;
            }
        }
        return false;
    }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override
    {
        gLog.Push(0x3002);
        return 0;
    }
    bool Create(uint32_t, void **) override { return false; }
    uint32_t GetType() override
    {
        gLog.Push(0x3004);
        gLog.Push(type);
        return type;
    }
    uint32_t SetType(uint32_t t) override { return type = t; }
    bool IsEqual(cIGZMessage2 *) override { return false; }
    bool IsLess(cIGZMessage2 *) override { return false; }
    bool HasData1() override { return true; }
    uint32_t GetData1() override
    {
        gLog.Push(0x3009);
        return data1;
    }
    void *GetVoid1() override { return nullptr; }
    void SetData1(uint32_t v) override { data1 = v; }
    void SetVoid1(void *) override {}
    bool HasData2() override { return true; }
    uint32_t GetData2() override
    {
        gLog.Push(0x300e);
        return data2;
    }
    void *GetVoid2() override { return nullptr; }
    void SetData2(uint32_t v) override { data2 = v; }
    void SetVoid2(void *) override {}
    bool HasData3() override { return true; }
    uint32_t GetData3() override
    {
        gLog.Push(0x3013);
        return data3;
    }
    void *GetVoid3() override { return nullptr; }
    void SetData3(uint32_t v) override { data3 = v; }
    void SetVoid3(void *) override {}
    bool HasData4() override { return false; }
    uint32_t GetData4() override { return 0; }
    void *GetVoid4() override { return nullptr; }
    void SetData4(uint32_t) override {}
    void SetVoid4(void *) override {}
    bool HasString() override { return false; }
    bool GetString(uint32_t, void **) override { return false; }
    void SetString(const cIGZString *) override {}
    bool HasIGZUnknown() override { return false; }
    cIGZUnknown *GetIGZUnknown() override { return nullptr; }
    void SetIGZUnknown(cIGZUnknown *) override {}
    bool HasExtra() override { return false; }
    bool GetExtra(uint32_t, void **) override { return false; }
    void SetExtra(cIGZUnknown *) override {}
};

struct FakeTrackerHost : ifaces::ObjectTrackerHostStub<FakeTrackerHost> {
    ifaces::cTSObject *mainObj = nullptr;
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    ifaces::cTSObject *GetMainObject() override
    {
        gLog.Push(0x410b);
        return mainObj;
    }
};

struct FakeTracker : ifaces::ObjectTrackerStub<FakeTracker> {
    FakeTrackerHost *host = nullptr;
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    uint32_t Release() override
    {
        gLog.Push(0x4002);
        return 0;
    }
    ifaces::ObjectTrackerHost *GetHost() override
    {
        gLog.Push(0x4006);
        return host;
    }
};

struct FakeTSObject : ifaces::cTSObjectStub<FakeTSObject> {
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    uint32_t id = 0;
    uint8_t available = 1;
    uint8_t castsShadow = 1;
    int32_t objectKind = 4;
    uint32_t ownerData = 0x10001;
    bool pendingRouteWait = false;
    uint16_t word7 = 500;
    uint16_t word56 = 2;
    int32_t defField12 = 10;
    uint16_t attr3b = 0;
    float pos[3] = {10.0f, 12.0f, 0.0f};
    float luminance = 0.75f;
    bool hasTracker = false;
    bool trackerNonNullOnFail = false;
    FakeTracker tracker{};

    uint8_t QueryInterface(uint32_t riid, void **out) override
    {
        gLog.Push(0x5000);
        gLog.Push(id);
        gLog.Push(riid);
        if (riid == cEdithMTObject::kIidEdithMTObjectFace) {
            if (hasTracker) {
                *out = &tracker;
                return 1;
            }
            if (trackerNonNullOnFail) {
                *out = &tracker;
            }
        }
        return 0;
    }
    uint16_t GetAttribute(uint32_t idx) override
    {
        gLog.Push(0x500d);
        gLog.Push(idx);
        return attr3b;
    }
    void *GetDefinitionKey(void *out) override
    {
        gLog.Push(0x502a);
        std::memcpy(out, pos, sizeof(pos));
        return out;
    }
    int32_t GetDefinitionField12() override
    {
        gLog.Push(0x5033);
        return defField12;
    }
    uint16_t SnapshotDataWord7() override
    {
        gLog.Push(0x5036);
        return word7;
    }
    uint16_t SnapshotDataWord56() override
    {
        gLog.Push(0x5037);
        return word56;
    }
    int32_t ObjectKind() override
    {
        gLog.Push(0x5062);
        return objectKind;
    }
    uint8_t GetCastsShadow() override
    {
        gLog.Push(0x506a);
        return castsShadow;
    }
    uint32_t GetOwnerData() override
    {
        gLog.Push(0x5084);
        return ownerData;
    }
    float GetModelLuminance(uint32_t key) override
    {
        gLog.Push(0x50b8);
        const float *p = reinterpret_cast<const float *>(static_cast<uintptr_t>(key));
        if (p != nullptr) {
            PushFloat(gLog.events, p[0]);
            PushFloat(gLog.events, p[1]);
            PushFloat(gLog.events, p[2]);
        }
        return luminance;
    }
    uint8_t IsAvailable() override
    {
        gLog.Push(0x50bc);
        return available;
    }
    bool HasPendingRouteWait() override
    {
        gLog.Push(0x50db);
        return pendingRouteWait;
    }
};

struct FakePerson : ifaces::cITSPersonStub<FakePerson> {
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    ifaces::cTSObject *simObj = nullptr;
    ifaces::cTSObject *GetSimObject() override
    {
        gLog.Push(0x6008);
        return simObj;
    }
};

struct ObjListNode {
    ObjListNode *next;
    ObjListNode *prev;
    ifaces::cTSObject *obj;
};

struct ObjListHead {
    ObjListNode head;
    uint32_t size = 0;
    std::vector<ObjListNode> storage;

    ObjListHead()
    {
        head.next = &head;
        head.prev = &head;
        head.obj = nullptr;
    }

    void Set(const std::vector<ifaces::cTSObject *> &items)
    {
        storage.resize(items.size());
        size = static_cast<uint32_t>(items.size());
        if (items.empty()) {
            head.next = &head;
            head.prev = &head;
            return;
        }
        for (size_t i = 0; i < items.size(); ++i) {
            storage[i].obj = items[i];
            storage[i].prev = (i == 0) ? &head : &storage[i - 1];
            storage[i].next = (i + 1 == items.size()) ? &head : &storage[i + 1];
        }
        head.next = &storage.front();
        head.prev = &storage.back();
    }
};

struct FakeObjectTable : ifaces::GscObjectTableStub<FakeObjectTable> {
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    FakeTSObject *foundObj = nullptr;
    ObjListHead objList{};

    void *FindObject(int32_t id) override
    {
        gLog.Push(0x701d);
        gLog.Push(static_cast<uint32_t>(id));
        if (foundObj != nullptr && static_cast<int32_t>(static_cast<int16_t>(foundObj->id)) == id) {
            return foundObj;
        }
        return nullptr;
    }
    void *GetObjectList() override
    {
        gLog.Push(0x701f);
        return &objList;
    }
};

struct FakeSimulator : ifaces::cTSSimulatorStub<FakeSimulator> {
    [[noreturn]] void Unasked(const char *, const char *) const { std::abort(); }
    int16_t global4 = 0;
    int16_t GetGlobal(int32_t index) override
    {
        gLog.Push(0x800f);
        gLog.Push(static_cast<uint32_t>(index));
        return (index == 4) ? global4 : 0;
    }
};

struct FakePattern : cIPatternProduct {
    int32_t cost = 10;
    float scale = 1.5f;
    float base = 2.0f;

    FakePattern(int32_t c, float s, float b) : cost(c), scale(s), base(b) {}

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
    void SetSideValues(uint32_t, uint32_t, uint32_t) override {}
    void UnidentifiedMaterialSlot1() override {}
    void UnidentifiedMaterialSlot2() override {}
    void UnidentifiedMaterialSlot3() override {}
    void UnidentifiedMaterialSlot4() override {}
    void UnidentifiedMaterialSlot5() override {}
    void UnidentifiedMaterialSlot6() override {}
    void SetKindOneFlag(uint32_t) override {}
    void UnidentifiedMaterialSlot8() override {}
    void SetMaterialValue(uint32_t) override {}
    void UnidentifiedMaterialSlot10() override {}
    void UnidentifiedMaterialSlot11() override {}
    void UnidentifiedMaterialSlot12() override {}
    void NoteNamedMaterial() override {}
    void UnidentifiedMaterialSlot14() override {}
    void SetObjectSortValue(uint32_t) override {}
    void SetFireplaceValue(uint32_t) override {}
    void UnidentifiedMaterialSlot17() override {}
    void UnidentifiedMaterialSlot18() override {}
    void UnidentifiedMaterialSlot19() override {}
    int32_t SortKey() override
    {
        gLog.Push(0x9014);
        return cost;
    }
    float ScoreScale() override
    {
        gLog.Push(0x9015);
        return scale;
    }
    float ScoreBase() override
    {
        gLog.Push(0x9016);
        return base;
    }
    void UnidentifiedMaterialSlot23() override {}
    void UnidentifiedMaterialSlot24() override {}
    void UnidentifiedMaterialSlot25() override {}
    bool GetSideValues(uint32_t, uint32_t *, uint32_t *, uint32_t *) override { return false; }
    void UnidentifiedMaterialSlot27() override {}
    bool IsSubstitute() override { return false; }
    bool SortsFirst() override { return false; }
    void UnidentifiedMaterialSlot30() override {}
    const char *GetMaterialName() override { return ""; }
    void UnidentifiedMaterialSlot32() override {}
    void UnidentifiedMaterialSlot33() override {}
    bool GetResource(uint32_t *) override { return false; }
    void SetId(uint32_t) override {}
    void SetDefaultKey(const char *) override {}
    const char *GetKey() override { return ""; }
    const char *GetDefaultKey() override { return ""; }
    bool HasOwnDefault() override { return false; }
    void UnidentifiedSlot0() override {}
    void UnidentifiedSlot1() override {}
    void UnidentifiedSlot2() override {}
    void UnidentifiedSlot3() override {}
    void UnidentifiedSlot4() override {}
    void UnidentifiedSlot5() override {}
    uint32_t PatternType() override { return 0; }
    const char *PatternName() override { return ""; }
    const char *MaterialName() override { return ""; }
    const char *DisplayName() override { return ""; }
    float RouteCost() override { return 1.0f; }
    const char *OrderingName() override { return ""; }
};

struct FakeWallPartEntry {
    void **vptr = vt;
    void *vt[42]{};
    uint8_t dividesRoomKind2 = 1;

    static uint8_t __fastcall DividesRoomKind2(FakeWallPartEntry *self, void *)
    {
        gLog.Push(0xa124);
        gLog.Push(self->dividesRoomKind2);
        return self->dividesRoomKind2;
    }

    FakeWallPartEntry() { vt[36] = reinterpret_cast<void *>(&DividesRoomKind2); }
};

struct FakeCatalog {
    void **vptr = vt;
    void *vt[80]{};
    FakePattern *wallPattern = nullptr;
    FakePattern *floorPattern = nullptr;
    FakePattern *floorPatternB = nullptr;
    FakePattern *floorPatternC = nullptr;
    FakePattern *fencePattern = nullptr;
    FakeWallPartEntry *wallPartEntry = nullptr;

    static void *__fastcall FindPattern(FakeCatalog *self, void *, uint32_t type, const char *name, bool orDefault)
    {
        gLog.Push(0xa02a);
        gLog.Push(type);
        gLog.Push(orDefault ? 1u : 0u);
        if (name != nullptr) {
            if (std::strcmp(name, "fence") == 0) return self->fencePattern;
            if (std::strcmp(name, "missing") == 0) return nullptr;
            if (std::strcmp(name, "floorB") == 0 && self->floorPatternB != nullptr) return self->floorPatternB;
            if (std::strcmp(name, "floorC") == 0 && self->floorPatternC != nullptr) return self->floorPatternC;
        }
        return (type == 1) ? self->floorPattern : self->wallPattern;
    }

    static void *__fastcall FindWallPartByKey(FakeCatalog *self, void *, uint32_t key)
    {
        gLog.Push(0xa013);
        gLog.Push(key);
        return self->wallPartEntry;
    }

    FakeCatalog()
    {
        vt[19] = reinterpret_cast<void *>(&FindWallPartByKey);
        vt[42] = reinterpret_cast<void *>(&FindPattern);
    }
};

struct FakeTSGlobals {
    void **vptr = vt;
    void *vt[60]{};
    FakeCatalog *catalog = nullptr;
    FakeObjectTable *objTable = nullptr;

    static FakeCatalog *__fastcall GetCatalog(FakeTSGlobals *self, void *)
    {
        gLog.Push(0xb010);
        return self->catalog;
    }
    static FakeObjectTable *__fastcall GetObjectTable(FakeTSGlobals *self, void *)
    {
        gLog.Push(0xb01a);
        return self->objTable;
    }

    FakeTSGlobals()
    {
        vt[16] = reinterpret_cast<void *>(&GetCatalog);
        vt[26] = reinterpret_cast<void *>(&GetObjectTable);
    }
};

struct FakeWallVertex : nTSWorld::cIWallVertex {
    int32_t id = 0;
    float pos[3] = {0.0f, 0.0f, 0.0f};
    int32_t SetId(int32_t v) override { return id = v; }
    uint32_t SetPosition(const void *p) override
    {
        std::memcpy(pos, p, 12);
        return 0;
    }
    void AddEdge(nTSWorld::cIWallEdge *) override {}
    void RemoveEdge(nTSWorld::cIWallEdge *) override {}
    int32_t Id() override { return id; }
    float *Position() override { return pos; }
    int32_t EdgeCount() override { return 0; }
    nTSWorld::cIWallEdge *FirstEdge() override { return nullptr; }
    nTSWorld::cIWallEdge *EdgeForAngle(float) override { return nullptr; }
};

struct FakeWallEdge : nTSWorld::cIWallEdge {
    FakeWallVertex *vOrigin = nullptr;
    FakeWallVertex *vDest = nullptr;
    FakeWallEdge *rot = nullptr;
    FakeWallEdge *invRot = nullptr;
    nTSWorld::cIWallSection *SetOwner(nTSWorld::cIWallSection *o) override { return o; }
    int32_t SetIndex(int32_t i) override { return i; }
    nTSWorld::cIWallVertex *SetVertex(nTSWorld::cIWallVertex *v) override { return v; }
    nTSWorld::cIWallVertex *SetDestVertex(nTSWorld::cIWallVertex *v) override { return v; }
    nTSWorld::cIWallEdge *SetOnext(nTSWorld::cIWallEdge *e) override { return e; }
    void SetFlag(uint32_t) override {}
    nTSWorld::cIWallEdge *Rot() override { return rot; }
    nTSWorld::cIWallEdge *RotC() const override { return rot; }
    nTSWorld::cIWallEdge *InvRot() override { return invRot; }
    nTSWorld::cIWallEdge *InvRotC() const override { return invRot; }
    nTSWorld::cIWallEdge *Sym() override { return nullptr; }
    nTSWorld::cIWallEdge *SymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *Onext() override { return nullptr; }
    nTSWorld::cIWallEdge *OnextC() const override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextRot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextSym() override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextSymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextInvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextInvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextRot() override { return nullptr; }
    nTSWorld::cIWallEdge *InvRotOnextRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *OnextSym() override { return nullptr; }
    nTSWorld::cIWallEdge *OnextSymC() const override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextInvRot() override { return nullptr; }
    nTSWorld::cIWallEdge *RotOnextInvRotC() const override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnext() override { return nullptr; }
    nTSWorld::cIWallEdge *SymOnextC() const override { return nullptr; }
    nTSWorld::cIWallSection *Owner() override { return nullptr; }
    int32_t Index() override { return 0; }
    float Angle() override { return 0.0f; }
    float ReverseAngle() override { return 0.0f; }
    int32_t AngleDegrees() override { return 0; }
    int32_t ReverseAngleDegrees() override { return 0; }
    uint8_t Flag() override { return 0; }
    nTSWorld::cIWallVertex *Vertex() override { return vOrigin; }
    nTSWorld::cIWallVertex *DestVertex() override { return vDest; }
};

struct FakeWallSection : nTSWorld::cIWallSection {
    FakeWallEdge edges[4]{};
    FakeWallVertex v0, v1, fA, fB;
    FakeWallSection()
    {
        edges[0].vOrigin = &v0;
        edges[0].vDest = &v1;
        edges[0].rot = &edges[1];
        edges[0].invRot = &edges[2];
        edges[1].vOrigin = &fA;
        edges[2].vOrigin = &fB;
    }
    void SetId(int32_t) override {}
    nTSWorld::cIWallEdge *EdgeAt(uint32_t i) override { return &edges[i]; }
    nTSWorld::cIWallEdge *EdgeAtC(uint32_t i) override { return &edges[i]; }
    int32_t Id() override { return 0; }
};

struct FakeWallGraph : nTSWorld::cIWallGraph {
    std::vector<FakeWallSection *> sections;
    uint32_t faceCount = 0;

    void Reset() override {}
    void SetRoomManager(nTSWorld::cIRoomManager *) override {}
    void Init(int32_t, int32_t, int32_t, int32_t, int32_t, int32_t) override {}
    void ShiftLevels(int32_t, bool) override {}
    void AddWall(const float *) override {}
    void RemoveWall(const float *) override {}
    nTSWorld::cIWallVertex *VertexAt(uint32_t) override { return nullptr; }
    nTSWorld::cIWallVertex *FindVertex(const float *) override { return nullptr; }
    nTSWorld::cIWallSection *SectionAt(uint32_t i) override { return sections[i]; }
    nTSWorld::cIWallSection *FindWall(const float *) override { return nullptr; }
    bool CheckRooms(bool) override { return true; }
    void ClearFlags() override {}
    uint32_t SectionCount() override { return static_cast<uint32_t>(sections.size()); }
    uint32_t VertexCount() override { return 0; }
    nTSWorld::cIWallVertex *FaceAt(uint32_t) override { return nullptr; }
    uint32_t FaceCount() override { return faceCount; }
    bool AnyWallCrosses(const float *, const float *, float *, float *, float *) override { return false; }
    bool WallInRect(const float *, int32_t, float *) override { return false; }
    bool AnyWallNear(const float *, float, float *, float *, float *) override { return false; }
    bool VisibleWalls(const nTSWorld::LightSet *, const float *, int32_t, nTSWorld::WallSegmentSet *) override
    {
        return false;
    }
    void Validate() override {}
    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return 1; }
    uint32_t Release() override { return 1; }
};

struct FakePartitions {
    void **vptr = vt;
    void *vt[88]{};
    FakeWallGraph *graph = nullptr;
    uint32_t wallId = 0x10;
    const char *wallNameA = "wallA";
    const char *wallNameB = "wallB";
    const char *fenceNameA = "fence";
    const char *fenceNameB = "missing";
    int16_t roomAtTile = 0;
    std::vector<std::vector<nTSWorld::TileQuadrant>> tilesByRoom;

    static FakeWallGraph *__fastcall GraphForKind(FakePartitions *self, void *, int32_t kind)
    {
        gLog.Push(0xc028);
        gLog.Push(static_cast<uint32_t>(kind));
        return self->graph;
    }
    static uint32_t __fastcall GetWallId(FakePartitions *self, void *, const worldstructure::WallSegment *)
    {
        gLog.Push(0xc032);
        return self->wallId;
    }
    static nTSWorld::WorldName *__fastcall GetWallRecord(FakePartitions *self, void *, nTSWorld::WorldName *out,
                                                         const worldstructure::WallSegment *seg)
    {
        gLog.Push(0xc033);
        const bool rev = seg->from.x > seg->to.x || seg->from.y > seg->to.y;
        out->text = rev ? self->wallNameB : self->wallNameA;
        return out;
    }
    static nTSWorld::WorldName *__fastcall GetFenceRecord(FakePartitions *self, void *, nTSWorld::WorldName *out,
                                                          const worldstructure::WallSegment *seg)
    {
        gLog.Push(0xc034);
        const bool rev = seg->from.x > seg->to.x || seg->from.y > seg->to.y;
        out->text = rev ? self->fenceNameB : self->fenceNameA;
        return out;
    }
    static void __fastcall GetTiles(FakePartitions *self, void *, int16_t room, nTSWorld::QuadrantList *out,
                                    int32_t kind)
    {
        gLog.Push(0xc04c);
        gLog.Push(static_cast<uint32_t>(room));
        gLog.Push(static_cast<uint32_t>(kind));
        if (room >= 0 && static_cast<size_t>(room) < self->tilesByRoom.size()) {
            const auto &src = self->tilesByRoom[static_cast<size_t>(room)];
            out->assign(src.begin(), src.end());
        } else {
            out->clear();
        }
    }
    static int16_t __fastcall GetRoomAtTile(FakePartitions *self, void *, const nTSWorld::TileQuadrant *, int32_t, bool)
    {
        gLog.Push(0xc04f);
        return self->roomAtTile;
    }

    static int16_t __fastcall GetRoomAtPosition(FakePartitions *self, void *, const float *, int32_t, bool)
    {
        gLog.Push(0xc050);
        return self->roomAtTile;
    }

    FakePartitions()
    {
        vt[40] = reinterpret_cast<void *>(&GraphForKind);
        vt[50] = reinterpret_cast<void *>(&GetWallId);
        vt[51] = reinterpret_cast<void *>(&GetWallRecord);
        vt[52] = reinterpret_cast<void *>(&GetFenceRecord);
        vt[76] = reinterpret_cast<void *>(&GetTiles);
        vt[79] = reinterpret_cast<void *>(&GetRoomAtTile);
        vt[80] = reinterpret_cast<void *>(&GetRoomAtPosition);
    }
};

struct FakeWorldDB {
    void **vptr = vt;
    void *vt[80]{};
    FakePartitions *partitions = nullptr;
    float minX = 0.0f;
    float minY = 0.0f;
    bool isInside = true;
    const char *floorName = "floorA";

    static FakePartitions *__fastcall GetPartitions(FakeWorldDB *self, void *)
    {
        gLog.Push(0xd027);
        return self->partitions;
    }
    static nTSWorld::WorldName *__fastcall GetFloorPatternName(FakeWorldDB *self, void *, nTSWorld::WorldName *out,
                                                               const nTSWorld::WorldTile *tile)
    {
        const uint8_t seg = static_cast<uint8_t>(tile->segments);
        gLog.Push(0xd02b);
        gLog.Push(static_cast<uint32_t>(seg));
        static constexpr const char *kSegNames[4] = {"floorA", "floorB", "floorC", "floorD"};
        out->text = (self->floorName != nullptr) ? kSegNames[seg & 3u] : nullptr;
        return out;
    }
    static bool __fastcall IsInside(FakeWorldDB *self, void *, const nTSWorld::WorldTile *)
    {
        gLog.Push(0xd047);
        return self->isInside;
    }
    static float __fastcall GetMinXF(FakeWorldDB *self, void *)
    {
        gLog.Push(0xd04b);
        return self->minX;
    }
    static float __fastcall GetMinYF(FakeWorldDB *self, void *)
    {
        gLog.Push(0xd04c);
        return self->minY;
    }

    FakeWorldDB()
    {
        vt[39] = reinterpret_cast<void *>(&GetPartitions);
        vt[43] = reinterpret_cast<void *>(&GetFloorPatternName);
        vt[71] = reinterpret_cast<void *>(&IsInside);
        vt[75] = reinterpret_cast<void *>(&GetMinXF);
        vt[76] = reinterpret_cast<void *>(&GetMinYF);
    }
};

// ---------- Helper builders ----------

cTSEnvironmentScoreManager *Make(difftest::Context &ctx, bool original, FakeMsgServer &srv)
{
    cTSEnvironmentScoreManager *mgr =
        original ? ctx.Original<cTSEnvironmentScoreManager *(__cdecl *)()>(0x45a650)()
                 : cTSEnvironmentScoreManager::Create();
    srv.expectedTarget = mgr;
    return mgr;
}

void Destroy(cTSEnvironmentScoreManager *mgr, bool original)
{
    if (original) {
        auto *fn = reinterpret_cast<cTSEnvironmentScoreManager *(__thiscall *)(void *, uint32_t)>(
            shape::VTableAt(mgr, 0)[10]);
        fn(mgr, 1u);
    } else {
        delete mgr;
    }
}

void DigestState(std::vector<uint32_t> &out, const cTSEnvironmentScoreManager *mgr, bool original)
{
    out.push_back(vtpair::IsTableOf(vtpair::WordAt(mgr, 0), original ? vtpair::Side::Original : vtpair::Side::Ours,
                                    cTSEnvironmentScoreManager::kVTable)
                      ? 1u
                      : 0u);
    for (int i = 0; i < cTSEnvironmentScoreManager::kParamCount; ++i) PushFloat(out, mgr->mParams[i]);
    out.push_back(mgr->mObjectCurve != nullptr ? 1u : 0u);
    out.push_back(mgr->mActive ? 1u : 0u);
    out.push_back(mgr->mIsNight ? 1u : 0u);
    out.push_back(mgr->mRefCount);
    out.push_back(static_cast<uint32_t>(mgr->mMessageIds.size()));
    for (uint32_t id : mgr->mMessageIds) out.push_back(id);
    out.push_back(static_cast<uint32_t>(mgr->mRooms.size()));
    for (const auto &kv : mgr->mRooms) {
        out.push_back(static_cast<uint32_t>(kv.first));
        const auto &r = kv.second;
        out.push_back(r.mIsIndoor ? 1u : 0u);
        out.push_back(r.mHasWallBehindCheck ? 1u : 0u);
        out.push_back(static_cast<uint32_t>(r.mCountAttr16));
        out.push_back(static_cast<uint32_t>(r.mCountAttr17));
        PushFloat(out, r.mWall.mBeautySum);
        PushFloat(out, r.mWall.mNegativeSum);
        PushFloat(out, r.mWall.mCount);
        PushFloat(out, r.mWall.mScore);
        PushFloat(out, r.mFloor.mBeautySum);
        PushFloat(out, r.mFloor.mNegativeSum);
        PushFloat(out, r.mFloor.mCount);
        PushFloat(out, r.mFloor.mScore);
        PushFloat(out, r.mObject.mBeautySum);
        PushFloat(out, r.mObject.mNegativeSum);
        PushFloat(out, r.mObject.mCount);
        PushFloat(out, r.mObject.mScore);
    }
}

void SeedRooms(cTSEnvironmentScoreManager *mgr)
{
    cTSEnvironmentScoreManager::RoomScore r1{};
    r1.mIsIndoor = true;
    r1.mHasWallBehindCheck = true;
    r1.mCountAttr16 = 1;
    r1.mCountAttr17 = 2;
    r1.mWall = {10.0f, 1.5f, 2.0f, 8.0f};
    r1.mFloor = {20.0f, 0.5f, 4.0f, 12.0f};
    r1.mObject = {15.0f, 3.0f, 3.0f, 25.0f};
    mgr->mRooms[0x10001] = r1;

    cTSEnvironmentScoreManager::RoomScore r2{};
    r2.mIsIndoor = false;
    r2.mHasWallBehindCheck = true;
    r2.mWall = {4.0f, 0.0f, 1.0f, 5.0f};
    r2.mFloor = {0.0f, 0.0f, 0.0f, 0.0f};
    r2.mObject = {30.0f, 1.0f, 2.0f, 18.0f};
    mgr->mRooms[0x0203] = r2;
}

template <typename Fn, typename... Args> auto CallSlot(void *obj, uint32_t slot, Args &&...args)
{
    return reinterpret_cast<Fn>(shape::VTableAt(obj, 0)[slot])(obj, std::forward<Args>(args)...);
}

// ---------- Tests ----------

DIFF_TEST(TSEnvScore_CreateAndLifecycle, 0x45a650)
{
    FakeMsgServer srvA, srvB;
    FakeFramework fwA, fwB;
    fwA.msgServer = &srvA;
    fwB.msgServer = &srvB;

    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, nullptr);

    std::vector<uint32_t> stateA, stateB, logA, logB;
    *ctx.image.At<void *>(kFrameworkRva) = &fwA;
    gLog.Clear();
    srvA.expectedTarget = nullptr;
    cTSEnvironmentScoreManager *a = ctx.Original<cTSEnvironmentScoreManager *(__cdecl *)()>(0x45a650)();
    // Normalise target equality check (pointer not known before return).
    logA = gLog.events;
    DigestState(stateA, a, true);
    const uint32_t ar1A = CallSlot<uint32_t(__thiscall *)(void *)>(a, 1);
    const uint32_t ar2A = CallSlot<uint32_t(__thiscall *)(void *)>(a, 1);
    const uint32_t ar3A = CallSlot<uint32_t(__thiscall *)(void *)>(a, 1);
    const uint32_t rel1A = CallSlot<uint32_t(__thiscall *)(void *)>(a, 2);
    const uint32_t rel2A = CallSlot<uint32_t(__thiscall *)(void *)>(a, 2);
    const uint32_t rel3A = [&] {
        difftest::FreeRecorder rec;
        const uint32_t r = CallSlot<uint32_t(__thiscall *)(void *)>(a, 2);
        logA.push_back(rec.Freed(a) ? 1u : 0u);
        return r;
    }();

    *ctx.image.At<void *>(kFrameworkRva) = &fwB;
    gLog.Clear();
    srvB.expectedTarget = nullptr;
    cTSEnvironmentScoreManager *b = cTSEnvironmentScoreManager::Create();
    logB = gLog.events;
    DigestState(stateB, b, false);
    const uint32_t ar1B = b->AddRef();
    const uint32_t ar2B = b->AddRef();
    const uint32_t ar3B = b->AddRef();
    const uint32_t rel1B = b->Release();
    const uint32_t rel2B = b->Release();
    const uint32_t rel3B = [&] {
        difftest::FreeRecorder rec;
        const uint32_t r = b->Release();
        logB.push_back(rec.Freed(b) ? 1u : 0u);
        return r;
    }();

    ++ctx.cases;
    SameWords(ctx, stateA, stateB, "Create state");
    SameLog(ctx, logA, logB, "Create+Release log");
    if (ar1A != ar1B || ar2A != ar2B || ar3A != ar3B || rel1A != rel1B || rel2A != rel2B || rel3A != rel3B) {
        ctx.Fail("Refcount mismatch orig=(%u,%u,%u,%u,%u,%u) ours=(%u,%u,%u,%u,%u,%u)", ar1A, ar2A, ar3A, rel1A, rel2A,
                 rel3A, ar1B, ar2B, ar3B, rel1B, rel2B, rel3B);
    }
}

DIFF_TEST(TSEnvScore_QueryInterface, 0x45b560)
{
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;
    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);

    cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
    cTSEnvironmentScoreManager *b = Make(ctx, false, srv);

    const uint32_t iids[] = {0u,          1u,          2u,          0x452294a9u, 0x452294aau, 0x452294abu,
                             0xed8fddaaU, 0xed8fddabU, 0xed8fddacU, 0xed8fddb2U, 0xed8fddb3U, 0xed8fddb4U,
                             0xffffffffu};
    for (uint32_t iid : iids) {
        ++ctx.cases;
        void *outA = reinterpret_cast<void *>(0xdeadbeef);
        void *outB = reinterpret_cast<void *>(0xdeadbeef);
        const uint8_t okA = CallSlot<uint8_t(__thiscall *)(void *, uint32_t, void **)>(a, 0, iid, &outA);
        const uint8_t okB = b->QueryInterface(iid, &outB) ? 1u : 0u;
        if (okA != okB) ctx.Fail("QI(%08x) ret orig=%u ours=%u", iid, okA, okB);
        if (okA) {
            if (outA != a || outB != b) ctx.Fail("QI(%08x) out mismatch", iid);
        } else {
            if (outA != reinterpret_cast<void *>(0xdeadbeef) || outB != reinterpret_cast<void *>(0xdeadbeef)) {
                ctx.Fail("QI(%08x) touched out on false", iid);
            }
        }
        if (a->mRefCount != b->mRefCount) ctx.Fail("QI(%08x) refcount orig=%u ours=%u", iid, a->mRefCount, b->mRefCount);
    }

    Destroy(a, true);
    Destroy(b, false);
}

DIFF_TEST(TSEnvScore_SetParameterAndRoomId, 0x45a870)
{
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;
    FakeWorldDB worldDB;
    worldDB.minX = -10.0f;
    worldDB.minY = 5.0f;
    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);
    SavedGlobal<void *> savedWdb(ctx.image, kWorldDbGetterRva, &worldDB);

    cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
    cTSEnvironmentScoreManager *b = Make(ctx, false, srv);

    for (int32_t i = 0; i < cTSEnvironmentScoreManager::kParamCount; ++i) {
        const float val = -2.5f + static_cast<float>(i) * 1.75f;
        CallSlot<void(__thiscall *)(void *, int32_t, float)>(a, 7, i, val);
        b->SetParameter(i, val);
    }
    std::vector<uint32_t> sA, sB;
    DigestState(sA, a, true);
    DigestState(sB, b, false);
    SameWords(ctx, sA, sB, "SetParameter state");

    const float tileSizes[] = {-3.0f, 0.0f, 0.5f, 1.0f, 4.0f, 5.0f};
    const int32_t rawRooms[] = {-1, 0x00ff0000, 0x1234ffff, 1, 2, 0x7fff, -2};
    const float positions[][2] = {
        {-100.0f, -100.0f}, {-10.0f, 5.0f}, {-1.0f, 14.0f}, {12.5f, 22.5f}, {2000.0f, 2000.0f},
    };
    for (float ts : tileSizes) {
        CallSlot<void(__thiscall *)(void *, int32_t, float)>(a, 7, 8, ts);
        b->SetParameter(8, ts);
        for (int32_t rawRoom : rawRooms) {
            for (const auto &p : positions) {
                ++ctx.cases;
                gLog.Clear();
                const int32_t rA = CallSlot<int32_t(__thiscall *)(void *, int32_t, const float *)>(a, 9, rawRoom, p);
                const auto lA = gLog.events;
                gLog.Clear();
                const int32_t rB = b->GetRoomId(static_cast<int16_t>(rawRoom), p);
                const auto lB = gLog.events;
                if (rA != rB) ctx.Fail("GetRoomId(ts=%g, raw=%x, pos=%g,%g) orig=%d ours=%d", ts, rawRoom, p[0], p[1], rA, rB);
                SameLog(ctx, lA, lB, "GetRoomId log");
            }
        }
    }

    Destroy(a, true);
    Destroy(b, false);
}

int __cdecl LibSscanf(const char *buf, const char *fmt, float *x, float *y)
{
    return std::sscanf(buf, fmt, x, y);
}

DIFF_TEST(TSEnvScore_LoadCurveAndShutdown, 0x45ad30)
{
    shape::CodePatch sscanfPatch(0x242ec5, reinterpret_cast<const void *>(&LibSscanf));
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;
    tsfake::ManagerFixture resFixture(ctx);
    resFixture.Reset(tsfake::Mode::Present);
    std::string curveText = "(0;10)(4;25)(9;40)";
    tsfake::gAnswerer = [&](const tsfake::Ask &ask, std::string &out) {
        gLog.Push(0xe005);
        gLog.Push(ask.type);
        gLog.Push(ask.group);
        gLog.Push(ask.instance);
        gLog.Push(ask.interfaceId);
        gLog.Push(static_cast<uint32_t>(ask.loadFlags));
        gLog.Push(ask.reserved);
        out = curveText;
        return true;
    };

    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);

    cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
    cTSEnvironmentScoreManager *b = Make(ctx, false, srv);

    auto compareCurve = [&](const char *label) {
        ++ctx.cases;
        if ((a->mObjectCurve == nullptr) != (b->mObjectCurve == nullptr)) {
            ctx.Fail("%s curve null mismatch", label);
            return;
        }
        if (a->mObjectCurve == nullptr) return;
        if (a->mObjectCurve->mMaxPoints != b->mObjectCurve->mMaxPoints) {
            ctx.Fail("%s mMaxPoints orig=%d ours=%d", label, a->mObjectCurve->mMaxPoints, b->mObjectCurve->mMaxPoints);
        }
        const float xs[] = {-1.0f, 0.0f, 2.0f, 4.0f, 6.5f, 9.0f, 20.0f};
        for (float x : xs) {
            const float vA = a->mObjectCurve->Evaluate(x);
            const float vB = b->mObjectCurve->Evaluate(x);
            if (Bits(vA) != Bits(vB)) ctx.Fail("%s curve(%g) orig=%g ours=%g", label, x, vA, vB);
        }
    };

    // Call slot 4 (folded 0x1a9f00 -> slot 6) when mObjectCurve == nullptr.
    gLog.Clear();
    CallSlot<void(__thiscall *)(void *)>(a, 4);
    const auto lA1 = gLog.events;
    gLog.Clear();
    b->Init();
    const auto lB1 = gLog.events;
    SameLog(ctx, lA1, lB1, "Init(slot4) log");
    compareCurve("Init(slot4)");

    // Reload via slot 6 when mObjectCurve != nullptr with a different curve.
    curveText = "(0;5)(16;50)";
    gLog.Clear();
    CallSlot<void(__thiscall *)(void *)>(a, 6);
    const auto lA2 = gLog.events;
    gLog.Clear();
    b->LoadObjectScoreCurve();
    const auto lB2 = gLog.events;
    SameLog(ctx, lA2, lB2, "LoadObjectScoreCurve reload log");
    compareCurve("Reload");

    // Shutdown (slot 5).
    srv.expectedTarget = a;
    gLog.Clear();
    CallSlot<void(__thiscall *)(void *)>(a, 5);
    const auto sLogA = gLog.events;
    srv.expectedTarget = b;
    gLog.Clear();
    b->Shutdown();
    const auto sLogB = gLog.events;
    SameLog(ctx, sLogA, sLogB, "Shutdown log");
    if (a->mObjectCurve != nullptr || b->mObjectCurve != nullptr) {
        ctx.Fail("Shutdown left mObjectCurve non-null");
    }

    // Calling Shutdown again with null mObjectCurve.
    CallSlot<void(__thiscall *)(void *)>(a, 5);
    b->Shutdown();

    Destroy(a, true);
    Destroy(b, false);
}

DIFF_TEST(TSEnvScore_DeletingDestructor, 0x45a290)
{
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;
    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);

    // flags = 0: destroy in place without freeing the object itself.
    {
        ++ctx.cases;
        cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
        cTSEnvironmentScoreManager *b = Make(ctx, false, srv);
        SeedRooms(a);
        SeedRooms(b);
        difftest::FreeRecorder recA;
        auto *retA = CallSlot<cTSEnvironmentScoreManager *(__thiscall *)(void *, uint32_t)>(a, 10, 0u);
        const bool freedA = recA.Freed(a);
        difftest::FreeRecorder recB;
        auto *retB = cTSEnvironmentScoreManagerAdapters::DeletingDestructor(b, nullptr, 0u);
        const bool freedB = recB.Freed(b);
        if (retA != a || retB != b || freedA || freedB) {
            ctx.Fail("DeletingDtor(0) ret/free mismatch");
        }
        ctx.Original<void(__cdecl *)(void *, size_t)>(0x824624)(a, sizeof(cTSEnvironmentScoreManager));
        ::operator delete(b, sizeof(cTSEnvironmentScoreManager));
    }

    // flags = 1: destroy and free object block.
    {
        ++ctx.cases;
        cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
        cTSEnvironmentScoreManager *b = Make(ctx, false, srv);
        SeedRooms(a);
        SeedRooms(b);
        difftest::FreeRecorder recA;
        CallSlot<cTSEnvironmentScoreManager *(__thiscall *)(void *, uint32_t)>(a, 10, 1u);
        const bool freedA = recA.Freed(a);
        difftest::FreeRecorder recB;
        b->~cTSEnvironmentScoreManager();
        ::operator delete(b, sizeof(cTSEnvironmentScoreManager));
        const bool freedB = recB.Freed(b);
        if (!freedA || !freedB) ctx.Fail("DeletingDtor(1) did not free object block");
    }
}

DIFF_TEST(TSEnvScore_Helpers_RoomAndObject, 0x45b870)
{
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;
    FakeSimulator sim;
    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);
    SavedGlobal<void *> savedSim(ctx.image, kSimulatorRva, &sim);

    cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
    cTSEnvironmentScoreManager *b = Make(ctx, false, srv);

    auto findOrCreateOrig = ctx.Original<void **(__thiscall *)(void *, void **, int32_t)>(0x45b6a0);
    auto getNetOrig = ctx.Original<float(__thiscall *)(const void *, int32_t)>(0x45a7d0);
    auto addObjOrig = ctx.Original<void(__thiscall *)(void *, void *, void *)>(0x45a2d0);
    auto remObjOrig = ctx.Original<void(__thiscall *)(void *, void *, void *)>(0x45b5c0);
    auto recomputeOrig = ctx.Original<void(__thiscall *)(void *, void *)>(0x45b870);
    auto recomputeAllOrig = ctx.Original<void(__thiscall *)(void *)>(0x45b9e0);
    auto refreshOrig = ctx.Original<void(__thiscall *)(void *)>(0x45b530);
    auto eligibleOrig = ctx.Original<uint8_t(__thiscall *)(void *, void *, uint32_t, uint32_t)>(0x45b750);

    // FindOrCreateRoom: outdoor, indoor, negative, existing.
    for (int32_t rid : {-1, 0, 0x0102, 0xffff, 0x10000, 0x10005, 0x0102}) {
        ++ctx.cases;
        void *nodeA = nullptr;
        findOrCreateOrig(a, &nodeA, rid);
        auto *roomB = b->FindOrCreateRoom(rid);
        (void)nodeA;
        (void)roomB;
    }
    std::vector<uint32_t> sA, sB;
    DigestState(sA, a, true);
    DigestState(sB, b, false);
    SameWords(ctx, sA, sB, "FindOrCreateRoom state");

    // GetRoomNetScore: negative, missing, >100, <-100, normal.
    a->mRooms[0x10001].mWall = {0.0f, 1.5f, 1.0f, 40.0f};
    a->mRooms[0x10001].mFloor = {0.0f, 2.0f, 1.0f, 50.0f};
    a->mRooms[0x10001].mObject = {0.0f, 0.5f, 1.0f, 60.0f};
    b->mRooms[0x10001] = a->mRooms[0x10001];

    a->mRooms[0x10002].mWall = {0.0f, 5.0f, 1.0f, -150.0f};
    b->mRooms[0x10002] = a->mRooms[0x10002];

    for (int32_t rid : {-1, 0x9999, 0x10001, 0x10002, 0x0102}) {
        ++ctx.cases;
        const float vA = getNetOrig(a, rid);
        const float vB = b->GetRoomNetScore(rid);
        if (Bits(vA) != Bits(vB)) ctx.Fail("GetRoomNetScore(%x) orig=%g ours=%g", rid, vA, vB);
    }

    // AddObjectToRoom & RemoveObjectFromRoom across positive/negative words and attr 0x16/0x17/other.
    const uint16_t attrs[] = {0, 0x16, 0x17, 0x20};
    const uint16_t w7s[] = {0, 500, static_cast<uint16_t>(-100)};
    const uint16_t w56s[] = {0, 7, static_cast<uint16_t>(-5)};
    for (size_t i = 0; i < 4; ++i) {
        ++ctx.cases;
        FakeTSObject obj;
        obj.attr3b = attrs[i];
        obj.word7 = w7s[i % 3];
        obj.word56 = w56s[i % 3];
        obj.defField12 = (i == 2) ? -3 : 4;

        void *nodeA = nullptr;
        findOrCreateOrig(a, &nodeA, 0x10001);
        auto *roomB = b->FindOrCreateRoom(0x10001);

        gLog.Clear();
        addObjOrig(a, &obj, nodeA);
        const auto lA = gLog.events;
        gLog.Clear();
        b->AddObjectToRoom(&obj, *roomB);
        const auto lB = gLog.events;
        SameLog(ctx, lA, lB, "AddObjectToRoom log");

        gLog.Clear();
        remObjOrig(a, &obj, nodeA);
        const auto rLA = gLog.events;
        gLog.Clear();
        b->RemoveObjectFromRoom(&obj, *roomB);
        const auto rLB = gLog.events;
        SameLog(ctx, rLA, rLB, "RemoveObjectFromRoom log");
    }
    sA.clear();
    sB.clear();
    DigestState(sA, a, true);
    DigestState(sB, b, false);
    SameWords(ctx, sA, sB, "Add/RemoveObjectToRoom state");

    // RecomputeRoomScore with null curve vs loaded curve, count == 0 and > 0, target == 0 and > 0.
    auto makeCurve = [](float y0, float y1) {
        auto *fn = new cTSPiecewiseFunction();
        cTSPiecewiseFunction::Point p0{0.0f, y0};
        cTSPiecewiseFunction::Point p1{10.0f, y1};
        fn->AddPoint(&p0);
        fn->AddPoint(&p1);
        return fn;
    };
    const std::pair<float, float> curves[] = {{0.0f, 0.0f}, {10.0f, 50.0f}};
    for (int mode = 0; mode < 3; ++mode) {
        ++ctx.cases;
        if (mode == 1) {
            a->mObjectCurve = makeCurve(curves[0].first, curves[0].second);
            b->mObjectCurve = makeCurve(curves[0].first, curves[0].second);
        } else if (mode == 2) {
            delete a->mObjectCurve;
            delete b->mObjectCurve;
            a->mObjectCurve = makeCurve(curves[1].first, curves[1].second);
            b->mObjectCurve = makeCurve(curves[1].first, curves[1].second);
        }
        SeedRooms(a);
        SeedRooms(b);
        void *nodeA = nullptr;
        findOrCreateOrig(a, &nodeA, 0x10001);
        auto *roomB = b->FindOrCreateRoom(0x10001);
        recomputeOrig(a, nodeA);
        b->RecomputeRoomScore(*roomB);

        // Also exercise negative ratio clamping & zero counts.
        a->mRooms[0x0203].mWall.mBeautySum = -10.0f;
        a->mRooms[0x0203].mFloor.mCount = 0.0f;
        a->mRooms[0x0203].mObject.mBeautySum = -5.0f;
        b->mRooms[0x0203] = a->mRooms[0x0203];

        sim.global4 = static_cast<int16_t>(mode);
        refreshOrig(a);
        b->RefreshTimeOfDayAndScores();
    }
    sA.clear();
    sB.clear();
    DigestState(sA, a, true);
    DigestState(sB, b, false);
    SameWords(ctx, sA, sB, "Recompute/Refresh state");

    // RecomputeAllRoomScores on empty map too.
    a->mRooms.clear();
    b->mRooms.clear();
    recomputeAllOrig(a);
    b->RecomputeAllRoomScores();

    // IsEligibleObject matrix.
    for (int avail = 0; avail < 2; ++avail) {
        for (int shadow = 0; shadow < 2; ++shadow) {
            for (int kind : {2, 4, 6}) {
                for (int mt = 0; mt < 3; ++mt) {
                    ++ctx.cases;
                    FakeTSObject obj;
                    obj.available = static_cast<uint8_t>(avail);
                    obj.castsShadow = static_cast<uint8_t>(shadow);
                    obj.objectKind = kind;
                    FakeTrackerHost host;
                    obj.hasTracker = (mt > 0);
                    obj.tracker.host = &host;
                    host.mainObj = (mt == 1) ? &obj : nullptr;
                    for (uint32_t allowNoShadow : {0u, 1u}) {
                        for (uint32_t allowUnavail : {0u, 1u}) {
                            gLog.Clear();
                            const uint8_t eA = eligibleOrig(a, &obj, allowNoShadow, allowUnavail);
                            const auto lA = gLog.events;
                            gLog.Clear();
                            const uint8_t eB = b->IsEligibleObject(&obj, allowNoShadow != 0, allowUnavail != 0) ? 1u : 0u;
                            const auto lB = gLog.events;
                            if (eA != eB) ctx.Fail("IsEligibleObject mismatch");
                            SameLog(ctx, lA, lB, "IsEligibleObject log");
                        }
                    }
                }
            }
        }
    }
    // Null object and QI fail with non-null out pointer.
    {
        ++ctx.cases;
        if (eligibleOrig(a, nullptr, 1, 1) != (b->IsEligibleObject(nullptr, true, true) ? 1u : 0u)) {
            ctx.Fail("IsEligibleObject(null) mismatch");
        }
        FakeTSObject obj;
        obj.trackerNonNullOnFail = true;
        gLog.Clear();
        const uint8_t eA = eligibleOrig(a, &obj, 0, 0);
        const auto lA = gLog.events;
        gLog.Clear();
        const uint8_t eB = b->IsEligibleObject(&obj, false, false) ? 1u : 0u;
        const auto lB = gLog.events;
        if (eA != eB) ctx.Fail("IsEligibleObject(nonnull fail) mismatch");
        SameLog(ctx, lA, lB, "IsEligibleObject(nonnull fail) log");
    }

    delete a->mObjectCurve;
    a->mObjectCurve = nullptr;
    delete b->mObjectCurve;
    b->mObjectCurve = nullptr;
    Destroy(a, true);
    Destroy(b, false);
}

DIFF_TEST(TSEnvScore_GetEnvironmentScore, 0x45a930)
{
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;
    FakeWorldDB worldDB;
    worldDB.minX = 0.0f;
    worldDB.minY = 0.0f;
    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);
    SavedGlobal<void *> savedWdb(ctx.image, kWorldDbGetterRva, &worldDB);

    cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
    cTSEnvironmentScoreManager *b = Make(ctx, false, srv);

    // Null person.
    {
        ++ctx.cases;
        const float vA = CallSlot<float(__thiscall *)(void *, void *)>(a, 8, nullptr);
        const float vB = b->GetEnvironmentScore(nullptr);
        if (Bits(vA) != Bits(vB)) ctx.Fail("GetEnvScore(null) orig=%g ours=%g", vA, vB);
    }

    // Seed outdoor grid rooms and an indoor room.
    auto setScore = [&](int32_t rid, float wall, float floorS, float objS, float neg) {
        cTSEnvironmentScoreManager::RoomScore r{};
        r.mWall.mScore = wall;
        r.mFloor.mScore = floorS;
        r.mObject.mScore = objS;
        r.mWall.mNegativeSum = neg;
        a->mRooms[rid] = r;
        b->mRooms[rid] = r;
    };
    setScore(0x0000, 10.0f, 10.0f, 20.0f, 5.0f);
    setScore(0x0001, 5.0f, 5.0f, 10.0f, 0.0f);
    setScore(0x0100, 15.0f, 15.0f, 25.0f, 2.0f);
    setScore(0x0203, 40.0f, 40.0f, 40.0f, 1.0f);
    setScore(0x10001, 30.0f, 20.0f, 10.0f, 4.0f);
    setScore(0x10002, 80.0f, 80.0f, 80.0f, 0.0f);
    setScore(0x10003, -80.0f, -80.0f, -80.0f, 50.0f);

    FakeTSObject obj;
    FakePerson person;
    person.simObj = &obj;

    const int32_t rooms[] = {-1, 0, 0x0101, 0x0203, 0x10001, 0x10002, 0x10003, 0x19999};
    const float luminances[] = {0.0f, 0.55f, 0.725f, 0.9f, 1.5f};
    const float posList[][2] = {{0.0f, 0.0f}, {2.5f, 2.5f}, {16.2f, 11.7f}, {1279.0f, 1279.0f}};

    for (int lightEq = 0; lightEq < 2; ++lightEq) {
        const float lmin = 0.55f;
        const float lmax = lightEq ? 0.55f : 0.9f;
        a->SetParameter(5, lmin);
        a->SetParameter(6, lmax);
        b->SetParameter(5, lmin);
        b->SetParameter(6, lmax);
        for (int32_t rid : rooms) {
            obj.ownerData = static_cast<uint32_t>(rid);
            for (float lum : luminances) {
                obj.luminance = lum;
                for (const auto &p : posList) {
                    ++ctx.cases;
                    obj.pos[0] = p[0];
                    obj.pos[1] = p[1];
                    gLog.Clear();
                    const float vA = CallSlot<float(__thiscall *)(void *, void *)>(a, 8, &person);
                    const auto lA = gLog.events;
                    gLog.Clear();
                    const float vB = b->GetEnvironmentScore(&person);
                    const auto lB = gLog.events;
                    if (Bits(vA) != Bits(vB)) {
                        ctx.Fail("GetEnvScore(rid=%x, lum=%g, p=%g,%g, eq=%d) orig=%g ours=%g", rid, lum, p[0], p[1],
                                 lightEq, vA, vB);
                    }
                    SameLog(ctx, lA, lB, "GetEnvScore log");
                }
            }
        }
    }

    Destroy(a, true);
    Destroy(b, false);
}

DIFF_TEST(TSEnvScore_RebuildWallAndFloorScores, 0x45bcc0)
{
    svcfx::AllocatorScope allocScope;
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;

    FakePattern wallPat{10, 1.5f, 2.0f};
    FakePattern fencePat{6, 0.5f, 1.0f};
    FakePattern floorPat{12, 2.0f, 3.0f};
    FakePattern floorPatB{18, 1.25f, 4.0f};
    FakePattern floorPatC{24, 0.75f, 5.0f};
    FakeCatalog catalog;
    catalog.wallPattern = &wallPat;
    catalog.floorPattern = &floorPat;
    catalog.floorPatternB = &floorPatB;
    catalog.floorPatternC = &floorPatC;
    catalog.fencePattern = &fencePat;
    FakeTSGlobals globals;
    globals.catalog = &catalog;

    FakeWallSection secWall, secFence;
    secWall.v0.pos[0] = 0.0f;
    secWall.v0.pos[1] = 5.0f;
    secWall.v1.pos[0] = 10.0f;
    secWall.v1.pos[1] = 5.0f;
    secWall.fA.id = 0;
    secWall.fB.id = 0;

    secFence.v0.pos[0] = 5.0f;
    secFence.v0.pos[1] = 2.0f;
    secFence.v1.pos[0] = 5.0f;
    secFence.v1.pos[1] = 12.0f;
    secFence.fA.id = 0;
    secFence.fB.id = 2;

    FakeWallGraph graph;
    graph.sections = {&secWall, &secFence};
    graph.faceCount = 3;

    FakePartitions parts;
    parts.graph = &graph;
    parts.tilesByRoom.resize(3);
    parts.tilesByRoom[0] = {{1, 2, 0, 0}, {3, 4, 0, 1}};
    parts.tilesByRoom[2] = {{2, 2, 0, 2}};

    FakeWorldDB worldDB;
    worldDB.partitions = &parts;
    worldDB.minX = 0.0f;
    worldDB.minY = 0.0f;

    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);
    SavedGlobal<void *> savedGlob(ctx.image, kTSGlobalsRva, &globals);
    SavedGlobal<void *> savedWdbG(ctx.image, kWorldDbGetterRva, &worldDB);
    SavedGlobal<void *> savedWdbS(ctx.image, kWorldDbSvcRva, &worldDB);

    cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
    cTSEnvironmentScoreManager *b = Make(ctx, false, srv);

    auto wallOrig = ctx.Original<void(__thiscall *)(void *)>(0x45bcc0);
    auto floorOrig = ctx.Original<void(__thiscall *)(void *)>(0x45ba50);

    // Wall rebuild (regular wall id).
    ++ctx.cases;
    parts.wallId = 0x10;
    parts.roomAtTile = 0;
    gLog.Clear();
    wallOrig(a);
    const auto wlA = gLog.events;
    gLog.Clear();
    b->RebuildWallScores();
    const auto wlB = gLog.events;
    SameLog(ctx, wlA, wlB, "RebuildWallScores(wall) log");

    // Wall rebuild (non-dividing wall id coerced to fence id 0x12d).
    ++ctx.cases;
    FakeWallPartEntry partEntry;
    partEntry.dividesRoomKind2 = 0;
    catalog.wallPartEntry = &partEntry;
    parts.wallId = 0x10;
    parts.roomAtTile = 1;
    gLog.Clear();
    wallOrig(a);
    const auto nfA = gLog.events;
    gLog.Clear();
    b->RebuildWallScores();
    const auto nfB = gLog.events;
    SameLog(ctx, nfA, nfB, "RebuildWallScores(nondividing->fence) log");
    catalog.wallPartEntry = nullptr;

    // Wall rebuild (fence id + nonzero room behind wall).
    ++ctx.cases;
    parts.wallId = 0x12d;
    parts.roomAtTile = 2;
    gLog.Clear();
    wallOrig(a);
    const auto flA = gLog.events;
    gLog.Clear();
    b->RebuildWallScores();
    const auto flB = gLog.events;
    SameLog(ctx, flA, flB, "RebuildWallScores(fence) log");

    // Floor rebuild with both IsInside true and false.
    ++ctx.cases;
    worldDB.isInside = true;
    gLog.Clear();
    floorOrig(a);
    const auto rlA = gLog.events;
    gLog.Clear();
    b->RebuildFloorScores();
    const auto rlB = gLog.events;
    SameLog(ctx, rlA, rlB, "RebuildFloorScores(inside) log");

    ++ctx.cases;
    worldDB.isInside = false;
    floorOrig(a);
    b->RebuildFloorScores();

    std::vector<uint32_t> sA, sB;
    DigestState(sA, a, true);
    DigestState(sB, b, false);
    SameWords(ctx, sA, sB, "RebuildWallAndFloor state");

    Destroy(a, true);
    Destroy(b, false);
}

DIFF_TEST(TSEnvScore_DoMessage, 0x45a3b0)
{
    svcfx::AllocatorScope allocScope;
    FakeMsgServer srv;
    FakeFramework fw;
    fw.msgServer = &srv;
    FakeSimulator sim;
    FakePattern wallPat{8, 1.0f, 1.0f};
    FakeCatalog catalog;
    catalog.wallPattern = &wallPat;
    FakeObjectTable objTable;
    FakeTSGlobals globals;
    globals.catalog = &catalog;
    globals.objTable = &objTable;

    FakeWallGraph graph;
    graph.faceCount = 0;
    FakePartitions parts;
    parts.graph = &graph;
    FakeWorldDB worldDB;
    worldDB.partitions = &parts;

    SavedGlobal<void *> savedFw(ctx.image, kFrameworkRva, &fw);
    SavedGlobal<void *> savedGlob(ctx.image, kTSGlobalsRva, &globals);
    SavedGlobal<void *> savedSim(ctx.image, kSimulatorRva, &sim);
    SavedGlobal<void *> savedWdbG(ctx.image, kWorldDbGetterRva, &worldDB);
    SavedGlobal<void *> savedWdbS(ctx.image, kWorldDbSvcRva, &worldDB);

    cTSEnvironmentScoreManager *a = Make(ctx, true, srv);
    cTSEnvironmentScoreManager *b = Make(ctx, false, srv);

    FakeTSObject obj1, obj2;
    obj1.id = 7;
    obj1.ownerData = 0x10001;
    obj1.word7 = 400;
    obj1.word56 = 3;
    obj1.defField12 = 5;
    obj2.id = 8;
    obj2.available = 0;
    objTable.foundObj = &obj1;
    objTable.objList.Set({nullptr, &obj1, &obj2});

    auto send = [&](FakeMsg2Std *msg, const char *label) {
        ++ctx.cases;
        gLog.Clear();
        const uint8_t rA = CallSlot<uint8_t(__thiscall *)(void *, void *)>(a, 3, msg);
        const auto lA = gLog.events;
        gLog.Clear();
        const uint8_t rB = b->DoMessage(msg) ? 1u : 0u;
        const auto lB = gLog.events;
        if (rA != rB) ctx.Fail("DoMessage(%s) ret orig=%u ours=%u", label, rA, rB);
        SameLog(ctx, lA, lB, label);
    };

    // Null message and QI failures.
    send(nullptr, "null");
    FakeMsg2Std msg;
    msg.qiOk = false;
    msg.qiSetNonNullOnFail = false;
    send(&msg, "qi_fail");
    msg.qiSetNonNullOnFail = true;
    send(&msg, "qi_fail_nonnull");

    // Inactive handling of every message type.
    msg.qiOk = true;
    for (uint32_t t : {0x8au, 0x8du, 0x90u, 0x91u, 0x92u, 0xcdbd0900u, 0x1234u}) {
        msg.type = t;
        send(&msg, "inactive");
    }

    // 0x8b activates and rebuilds all.
    sim.global4 = 2;
    msg.type = 0x8b;
    send(&msg, "rebuild_0x8b");

    // 0x8a and 0x8d refresh time of day and recompute.
    sim.global4 = 1;
    msg.type = 0x8a;
    msg.data1 = 42;
    send(&msg, "tick_0x8a");
    sim.global4 = 2;
    msg.type = 0x8d;
    send(&msg, "refresh_0x8d");

    // 0x90 room change (existing -> new room not in map).
    msg.type = 0x90;
    msg.data1 = 7;
    msg.data2 = 0x10001;
    msg.data3 = 0x10009;
    send(&msg, "room_0x90_move");
    // Missing oldRoom and -1 newRoom.
    msg.data2 = 0x19999;
    msg.data3 = static_cast<uint32_t>(-1);
    send(&msg, "room_0x90_missing");

    // 0x91 beauty change.
    obj1.ownerData = 0x10009;
    msg.type = 0x91;
    msg.data1 = 7;
    msg.data2 = static_cast<uint32_t>(static_cast<uint16_t>(-50));
    msg.data3 = 600;
    send(&msg, "beauty_0x91");

    // 0x92 negative change.
    msg.type = 0x92;
    msg.data1 = 7;
    msg.data2 = 2;
    msg.data3 = 11;
    send(&msg, "neg_0x92");

    // 0xcdbd0900 shadow changed: shadow on, shadow off, pending wait, room -1.
    // Digest intermediate state after shadow_on so add vs remove cannot cancel out before final check.
    msg.type = 0xcdbd0900;
    msg.data1 = 7;
    obj1.castsShadow = 1;
    send(&msg, "shadow_on");
    {
        std::vector<uint32_t> midA, midB;
        DigestState(midA, a, true);
        DigestState(midB, b, false);
        SameWords(ctx, midA, midB, "DoMessage after shadow_on");
    }
    obj1.castsShadow = 0;
    send(&msg, "shadow_off");
    obj1.pendingRouteWait = true;
    send(&msg, "shadow_wait");
    obj1.pendingRouteWait = false;
    obj1.ownerData = static_cast<uint32_t>(-1);
    send(&msg, "shadow_noroom");

    // 0x8c deactivates.
    msg.type = 0x8c;
    send(&msg, "deactivate_0x8c");

    std::vector<uint32_t> sA, sB;
    DigestState(sA, a, true);
    DigestState(sB, b, false);
    SameWords(ctx, sA, sB, "DoMessage final state");

    Destroy(a, true);
    Destroy(b, false);
}

} // namespace envscore_test
