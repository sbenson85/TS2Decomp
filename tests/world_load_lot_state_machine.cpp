// cTSLoadLotController state machine & helper differential tests (WL-L3):
//   - InitSimulatorGlobals (0xc449f4)
//   - ResetLotObjects (0xc4262a)
//   - StepStateMachine (0xc42d84, all 38 states 0..0x25 plus out-of-range default)
//
// Narrowings:
//   - External unreplaced helpers (0x20de7c, 0xc49278, 0xc4933f, 0xc49409, 0xc494b9, 0xc4950e, 0xc4969c) are logging
//     stand-ins via shape::CodePatch.
//   - Verified callees that reach uninitialized globals/framework tables (GetCachedMessageServer, GZCOM,
//     GetCachedSingletonC, GetCachedSgSystem, GetCachedSimulator, GetCachedSingletonB, GetOptionMask, HasOptionBits,
//     ResolveResourceName, ParseKey, cTSString::Construct) are stood in via shape::StandIn / svcfx::Globals.
//   - State 0x12 tests valid rotations 0..3 (original leaves newFacing uninitialized for rotations outside 0..3).
//   - State 0x24 tests positive finite distances from LotGridDistance (avoiding division by zero).
#include "code_patch.h"
#include "rz/ServiceGetters.h"
#include "difftest.h"
#include "shape.h"
#include "ts_services_fixture.h"

#include "app/AppInit.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZUnknown.h"
#include "rz/GameAllocator.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/RoofFaces.h"
#include "ts/cTSGameStateController.h"
#include "sg/cTextureManager.h"
#include "simantics/PrimGenericSimCall.h"
#include "ts/cTSLoadLotController.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSSaveLotController.h"
#include "ts/cTSString.h"
#include "world/cWorldDB.h"

#include <cstring>
#include <new>
#include <random>
#include <string>
#include <vector>

namespace loadlot_sm_test {

using Ctrl = cTSLoadLotController;
using A = cTSLoadLotControllerAdapters;
using svcfx::Blob;
using svcfx::Ev;
using svcfx::Obj;
using svcfx::P;
using KeyVector = std::vector<Key16, GZServiceAllocator<Key16>>;
using Uint32Vector = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
using RefVector = Ctrl::RefVector;
using ServiceString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;

enum : unsigned {
    kMsgSrv = 0,
    kGlobals,
    kFamilyMgr,
    kFamily,
    kFamily2,
    kLotInfo,
    kOtherLot0,
    kOtherLot1,
    kBaseLotInfo,
    kPersistRes,
    kHood,
    kHoodInfo,
    kHoodInfo2,
    kSeasonCtrl,
    kSubInfo,
    kNbrMgr,
    kNeighbor0,
    kNeighbor1,
    kSim,
    kObjTable,
    kLot,
    kGameState,
    kPersist,
    kSingletonB,
    kSingletonC,
    kLotFileRef,
    kCom,
    kOutfitData,
    kMatMgr,
    kMatDef,
    kWeatherInfo,
    kSgSys,
    kWeatherTarget,
    kCasSys,
    kPersistCtx,
    kBizObj,
    kFramework,
    kSettings,
    kPerson0,
    kPerson1,
    kPerson2,
    kObjInfo0,
    kObjInfo1,
    kObjInfo2,
    kAttrTbl,
    kTracker,
    kTrackerHost,
    kPersonQiDummy,
    kTotalFakes,
};

constexpr unsigned kExtraCount = kTotalFakes - svcfx::kFakes;
Obj gExtraObjs[kExtraCount];
inline Obj &F(unsigned i) { return (i < svcfx::kFakes) ? svcfx::F(i) : gExtraObjs[i - svcfx::kFakes]; }

// Custom cTSObject fake supporting slots up to 171 (> svcfx::kSlots = 96).
struct FakeSimObject {
    const void *const *vtable;
    int index;
    uint32_t refs;
};
const void *gSimObjVt[176] = {};
FakeSimObject gSimObjs[3] = {{gSimObjVt, 0, 100}, {gSimObjVt, 1, 100}, {gSimObjVt, 2, 100}};

// Virtual-base fake for cIPersonModelComponent (class 0xfa1c39f7, iid 0x1a34f3f4)
class FakePersonModelComponent : public virtual cIGZUnknown {
public:
    uint32_t mRefs = 0;

    bool QueryInterface(uint32_t, void **) override { return false; }
    uint32_t AddRef() override { return ++mRefs; }
    uint32_t Release() override
    {
        Ev(0x434d5052); // CMPR
        return --mRefs;
    }

    virtual void Pad0() {}
    virtual void Pad1() {}
    virtual void Pad2() {}
    virtual void Pad3() {}
    virtual void Pad4() {}
    virtual void Pad5() {}
    virtual void Pad6() {}
    virtual void Pad7() {}
    virtual void ApplyAgeAndOutfit(int32_t age, uint32_t f1, uint32_t packed, uint32_t a3, uint32_t f2)
    {
        Ev(0x4150414f); // APAO
        Ev(uint32_t(age));
        Ev(f1);
        Ev(packed);
        Ev(a3);
        Ev(f2);
    }
};

// Custom WorldDB fake so GetMaxXF (slot 77) and GetMaxYF (slot 78) return real floats in st(0).
struct FakeWorldDB {
    const void *const *vtable;
    uint32_t refs = 100;
};

float gWorldMaxX = 40.0f;
float gWorldMaxY = 50.0f;

uint32_t __fastcall WdbAddRef(FakeWorldDB *self, void *) { return ++self->refs; }
uint32_t __fastcall WdbRelease(FakeWorldDB *self, void *) { return --self->refs; }
void __fastcall WdbSetBounds(FakeWorldDB *, void *, int32_t x0, int32_t y0, int32_t x1, int32_t y1)
{
    Ev(0x57444242);
    Ev(uint32_t(x0));
    Ev(uint32_t(y0));
    Ev(uint32_t(x1));
    Ev(uint32_t(y1));
}
bool __fastcall WdbLoad(FakeWorldDB *, void *, void *seg, void *lot)
{
    Ev(0x5744424c);
    Ev(seg != nullptr ? 1u : 0u);
    Ev(lot != nullptr ? 1u : 0u);
    return true;
}
bool __fastcall WdbCreate(FakeWorldDB *, void *, int32_t lotId, void *seg, uint32_t rot)
{
    Ev(0x57444243);
    Ev(uint32_t(lotId));
    Ev(seg != nullptr ? 1u : 0u);
    Ev(rot);
    return true;
}
void __fastcall WdbPlaceEdge(FakeWorldDB *, void *, uint32_t lotId)
{
    Ev(0x57444245);
    Ev(lotId);
}
void __fastcall WdbSetByteTile(FakeWorldDB *, void *, uint8_t val, const nTSWorld::WorldTile *tile)
{
    Ev(0x57444254);
    Ev(val);
    Ev(uint32_t(tile->x));
    Ev(uint32_t(tile->y));
    Ev(uint32_t(tile->level));
}
float __fastcall WdbGetMaxXF(FakeWorldDB *, void *) { return gWorldMaxX; }
float __fastcall WdbGetMaxYF(FakeWorldDB *, void *) { return gWorldMaxY; }

const void *gWorldDbVt[80] = {};
FakeWorldDB gWorldDbObj = {gWorldDbVt, 100};

void InitWorldDbVt()
{
    gWorldDbVt[1] = reinterpret_cast<const void *>(&WdbAddRef);
    gWorldDbVt[2] = reinterpret_cast<const void *>(&WdbRelease);
    gWorldDbVt[6] = reinterpret_cast<const void *>(&WdbSetBounds);
    gWorldDbVt[9] = reinterpret_cast<const void *>(&WdbLoad);
    gWorldDbVt[11] = reinterpret_cast<const void *>(&WdbCreate);
    gWorldDbVt[12] = reinterpret_cast<const void *>(&WdbPlaceEdge);
    gWorldDbVt[28] = reinterpret_cast<const void *>(&WdbSetByteTile);
    gWorldDbVt[77] = reinterpret_cast<const void *>(&WdbGetMaxXF);
    gWorldDbVt[78] = reinterpret_cast<const void *>(&WdbGetMaxYF);
}

// Configurable test state
uint32_t gOptMask = 0;
int32_t gLotNumber = 7;
uint32_t gLotType = 0;
uint32_t gBaseFlags = 0;
uint32_t gLotRotation = 0;
int32_t gLotSizeW = 3;
int32_t gLotSizeD = 4;
uint32_t gLotClass = 100;
int32_t gLotOriginX = 10;
int32_t gLotOriginY = 20;
bool gHasLotResources = true;
bool gFamilyByLotFound = false;
bool gMoveFamilyOk = true;
bool gComFileRefOk = true;
int32_t gBindFileRet = 0;
bool gStepLoadOk = true;
uint8_t gStepLoadDone = 1;
std::vector<Key16> gListKeys;
bool gGetResOk = true;
bool gMatLoaded1 = false;
bool gMatLoaded2 = false;
const char *gMatPropVal = nullptr;
bool gUnoccupiedLot = false;
bool gHoodHasFlag4 = false;
bool gSgSysPresent = true;
bool gWeatherTargetPresent = true;
bool gHoodInfoPresent = true;
bool gSecHoodInfoPresent = true;
int32_t gHoodNumber = 1;
uint32_t gHoodKind = 0;
int32_t gSecHoodNumber = 2;
bool gGscBuildModeOnly = false;
int32_t gTransFamilyLotId = 0;
uint8_t gTransActive = 0;
uint8_t gTransIsVisit = 0;
int32_t gTransFamLot = 0;
uint8_t gTransFlag10 = 0;
bool gResolvedFamilyNull = false;
bool gFamilyZeroNull = false;
int32_t gFamilyMemberCount = 0;
bool gCasHasPending = false;
bool gFindObjByHandleOk = true;
bool gFindModelIfaceOk = true;
bool gFamilyNeedsMoveIn = false;
uint32_t gFamilyId = 5;
uint32_t gFamilyHomeLot = 7;
int32_t gFamilyFunds = 20000;
int32_t gLotValueOut = 5000;
uint32_t gSimClockState = 0x1234;
bool gSvcCPresent = true;
uint8_t gSvcCTransFlag = 1;
bool gBizObjPresent = true;
bool gFrameworkPresent = true;
bool gSettingsPresent = true;
bool gSimPresent = true;
bool gObjTablePresent = true;
bool gHoodPresent = true;
bool gSvcBPresent = true;

cRZString gLotNameStr;
cRZString gBaseNameStr;
std::string gTsStringA;
std::string gTsStringB;
FakePersonModelComponent gPersonComp;

// Vectors/lists for objects and persons
struct ObjSpec {
    bool isNull = false;
    float pos[3] = {1.0f, 2.0f, 0.0f};
    int32_t facing = 0;
    int16_t category = 0;
    uint16_t objectId = 10;
    bool hasAttrTbl = false;
    uint32_t attrFlags = 0;
    uint16_t attr3b_1 = 0;
    uint16_t attr3b_2 = 0;
    bool isPersonQi = false;
    bool hasLinked = false;
    bool shouldDelete = false;
    uint32_t dataId = 1;
    bool forwardsPrims = false;
    bool trackerNull = false;
    bool trackerMainIsSelf = true;
    bool isPersonObj = true;
    int attr3bCalls = 0;
};
ObjSpec gObjSpecs[3];
void *gAllObjVecPtrs[3] = {};
struct PtrVec {
    void **begin;
    void **end;
};
PtrVec gAllObjVec{nullptr, nullptr};

struct ListNode {
    ListNode *next;
    ListNode *prev;
    void *value;
};
ListNode gListSentinel;
ListNode gListNodes[3];
ListNode *gListHeadPtr = &gListSentinel;

struct PersonSpec {
    uint16_t data20 = 0;
    uint16_t data3a = 1;
    uint16_t data1f = 100;
    uint16_t data3d = 5;
    uint16_t data43 = 7;
    uint16_t dataAf = 2;
    uint16_t data08 = 3;
    uint16_t data77 = 0x1111;
    uint16_t data78 = 0x2222;
    bool autonomyForced = false;
    bool deleted = false;
};
PersonSpec gPersonSpecs[3];
void *gPersonVecPtrs[3] = {};
PtrVec gPersonVec{nullptr, nullptr};
int gPersonCount = 0;

struct NeighborSpec {
    bool present = true;
    uint32_t personDataId = 55;
    uint16_t attr3d = 5;
    uint16_t attr3a = 1;
    uint16_t attrAf = 2;
};
NeighborSpec gNbrSpecs[2];
std::vector<uint32_t> gNeighborIdList;

int gOtherLotCount = 0;
int gOtherLotCursor = 0;
bool gOtherFamPresent = true;
bool gOtherFamHasMember = false;

void WritePtrOut(uint32_t outAddr, void *ptr)
{
    auto *dst = reinterpret_cast<unsigned char *>(uintptr_t(outAddr));
    std::memcpy(dst, &ptr, sizeof(ptr));
}

void FlushEvents(Blob &b)
{
    b.push_back(uint32_t(svcfx::gEv.size()));
    b.insert(b.end(), svcfx::gEv.begin(), svcfx::gEv.end());
    svcfx::gEv.clear();
}

void LogMessage(cIGZMessage2 *msg)
{
    if (!msg) {
        Ev(0);
        return;
    }
    auto *stdMsg = static_cast<cIGZMessage2Standard *>(msg);
    Ev(0x4d534700);
    Ev(stdMsg->GetType());
    Ev(stdMsg->HasData1() ? 1u : 0u);
    Ev(stdMsg->HasData1() ? stdMsg->GetData1() : 0u);
    Ev(stdMsg->HasIGZUnknown() ? 1u : 0u);
}

uint32_t MsgSrvSend(Obj *, uint32_t *a)
{
    Ev(0x53454e44);
    LogMessage(reinterpret_cast<cIGZMessage2 *>(uintptr_t(a[0])));
    return 1;
}
uint32_t MsgSrvPost(Obj *, uint32_t *a)
{
    Ev(0x504f5354);
    LogMessage(reinterpret_cast<cIGZMessage2 *>(uintptr_t(a[0])));
    Ev(a[1] & 0xff);
    return 1;
}

uint32_t GlobalsGetSim(Obj *, uint32_t *) { return gSimPresent ? P(&F(kSim)) : 0u; }
uint32_t GlobalsGetHood(Obj *, uint32_t *) { return gHoodPresent ? P(&F(kHood)) : 0u; }
uint32_t GlobalsGetObjTable(Obj *, uint32_t *) { return gObjTablePresent ? P(&F(kObjTable)) : 0u; }
uint32_t GlobalsSetWeather(Obj *, uint32_t *a)
{
    Ev(0x47535749);
    Ev(a[0] == P(&F(kWeatherInfo)) ? 1u : (a[0] == 0 ? 0u : 2u));
    return 0;
}

uint32_t FamMgrUpdate(Obj *, uint32_t *)
{
    Ev(0x464d5550);
    return 0;
}
uint32_t FamMgrGetByLot(Obj *, uint32_t *a)
{
    Ev(0x464d424c);
    Ev(a[0]);
    if (a[0] == 999) return gOtherFamPresent ? P(&F(kFamily2)) : 0u;
    if (a[0] == 888) return gFamilyByLotFound ? P(&F(kFamily2)) : 0u;
    return (!gResolvedFamilyNull && gFamilyByLotFound) ? P(&F(kFamily)) : 0u;
}
uint32_t FamMgrGetAptByLot(Obj *, uint32_t *a)
{
    Ev(0x464d414c);
    Ev(a[0]);
    return (!gResolvedFamilyNull && gFamilyByLotFound) ? P(&F(kFamily)) : 0u;
}
uint32_t FamMgrGetFamily(Obj *, uint32_t *a)
{
    Ev(0x464d4746);
    Ev(a[0]);
    if (a[0] == 0) return gFamilyZeroNull ? 0u : P(&F(kFamily));
    return P(&F(kFamily2));
}
uint32_t FamMgrMove(Obj *, uint32_t *a)
{
    Ev(0x464d4d56);
    Ev(a[0]);
    Ev(a[1]);
    return gMoveFamilyOk ? 1u : 0u;
}

uint32_t FamImportGroup1(Obj *, uint32_t *a)
{
    Ev(0x46414947);
    Ev(a[0]);
    return 0;
}
uint32_t FamCollectGroup1(Obj *, uint32_t *a)
{
    Ev(0x46414347);
    auto *vec = reinterpret_cast<RefVector *>(uintptr_t(a[0]));
    vec->push_back(cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&F(kOutfitData))));
    return 0;
}
uint32_t FamCountMembers(Obj *, uint32_t *a)
{
    Ev(0x4641434d);
    Ev(a[0]);
    return uint32_t(gFamilyMemberCount);
}
uint32_t FamGetMemberId(Obj *, uint32_t *a)
{
    Ev(0x46414d49);
    Ev(a[0]);
    return 500u + a[0];
}
uint32_t FamHasMemberId(Obj *, uint32_t *a)
{
    Ev(0x4641484d);
    Ev(a[0]);
    return gOtherFamHasMember ? 1u : 0u;
}
uint32_t FamGetId(Obj *, uint32_t *) { return gFamilyId; }
uint32_t FamGetHomeLot(Obj *, uint32_t *) { return gFamilyHomeLot; }
uint32_t FamGetFunds(Obj *, uint32_t *) { return uint32_t(gFamilyFunds); }
uint32_t FamSetFunds(Obj *, uint32_t *a)
{
    Ev(0x46415346);
    Ev(a[0]);
    gFamilyFunds = int32_t(a[0]);
    return 0;
}
uint32_t FamNeedsMoveIn(Obj *, uint32_t *) { return gFamilyNeedsMoveIn ? 1u : 0u; }

uint32_t LotGetBase(Obj *, uint32_t *) { return P(&F(kBaseLotInfo)); }
uint32_t LotGetName(Obj *, uint32_t *) { return P(&gLotNameStr); }
uint32_t LotGetOrigin(Obj *o, uint32_t *a)
{
    int32_t x = gLotOriginX, y = gLotOriginY;
    if (o == &F(kOtherLot0)) {
        x = 30;
        y = 40;
    } else if (o == &F(kOtherLot1)) {
        x = 50;
        y = 60;
    }
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &x, 4);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &y, 4);
    return 0;
}
uint32_t LotGetNumber(Obj *o, uint32_t *)
{
    if (o == &F(kOtherLot0) || o == &F(kOtherLot1)) return 999u;
    return uint32_t(gLotNumber);
}
uint32_t LotAsPersistRes(Obj *, uint32_t *) { return P(&F(kPersistRes)); }
uint32_t LotHasResources(Obj *, uint32_t *) { return gHasLotResources ? 1u : 0u; }
uint32_t LotGetType(Obj *, uint32_t *) { return gLotType; }
uint32_t LotGetOrCreateExtra(Obj *, uint32_t *a)
{
    Ev(0x4c455854);
    Ev(a[1] & 0xff);
    Obj &wi = F(kWeatherInfo);
    ++wi.refs;
    WritePtrOut(a[0], &wi);
    return 1;
}
uint32_t PersistResGetGroup(Obj *, uint32_t *) { return 0x77770001u; }

uint32_t BaseGetSize(Obj *, uint32_t *a)
{
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[0])), &gLotSizeW, 4);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &gLotSizeD, 4);
    return 0;
}
uint32_t BaseSetType(Obj *, uint32_t *a)
{
    Ev(0x42535459);
    Ev(a[0]);
    return 0;
}
uint32_t BaseGetType(Obj *, uint32_t *) { return gLotType; }
uint32_t BaseGetRot(Obj *, uint32_t *) { return gLotRotation; }
uint32_t BaseGetName(Obj *, uint32_t *) { return P(&gBaseNameStr); }
uint32_t BaseMarkChanged(Obj *, uint32_t *a)
{
    Ev(0x424d4348);
    Ev(a[0]);
    return 0;
}
uint32_t BaseHasFlags(Obj *, uint32_t *a) { return (gBaseFlags & a[0]) == a[0] ? 1u : 0u; }
uint32_t BaseGetFlags(Obj *, uint32_t *) { return gBaseFlags; }
uint32_t BaseGetLotClass(Obj *, uint32_t *) { return gLotClass; }
uint32_t BaseSetLotClass(Obj *, uint32_t *a)
{
    Ev(0x42534c43);
    Ev(a[0]);
    Ev(a[1] & 0xff);
    gLotClass = a[0];
    return 0;
}

uint32_t HoodGetInfo(Obj *, uint32_t *) { return P(&F(kHoodInfo)); }
uint32_t HoodRunResetCmds(Obj *, uint32_t *a)
{
    Ev(0x48525243);
    Ev(a[0] != 0 ? 1u : 0u);
    Ev(a[1] != 0 ? 1u : 0u);
    Ev(a[2] != 0 ? 1u : 0u);
    return 1;
}
uint32_t HoodRemoveLotRefs(Obj *, uint32_t *a)
{
    Ev(0x48524c52);
    Ev(a[0]);
    return 1;
}
uint32_t HoodGetLotValue(Obj *, uint32_t *a)
{
    Ev(0x48474c56);
    Ev(a[0]);
    Ev(a[4] & 0xff);
    std::memcpy(reinterpret_cast<void *>(uintptr_t(a[1])), &gLotValueOut, 4);
    return 1;
}
uint32_t HoodRefreshFlags(Obj *, uint32_t *)
{
    Ev(0x48524646);
    return 0;
}
uint32_t HoodRewindLots(Obj *, uint32_t *)
{
    gOtherLotCursor = 0;
    if (gOtherLotCount <= 0) return 0u;
    gOtherLotCursor = 1;
    return P(&F(kOtherLot0));
}
uint32_t HoodNextLot(Obj *, uint32_t *)
{
    if (gOtherLotCursor >= gOtherLotCount) return 0u;
    ++gOtherLotCursor;
    return P(&F(kOtherLot1));
}

uint32_t HoodInfoGetNumber(Obj *o, uint32_t *) { return uint32_t(o == &F(kHoodInfo2) ? gSecHoodNumber : gHoodNumber); }
uint32_t HoodInfoHasFlags(Obj *, uint32_t *a) { return (gHoodHasFlag4 && (a[0] & 4u)) ? 1u : 0u; }
uint32_t HoodInfoGetKind(Obj *, uint32_t *) { return gHoodKind; }
uint32_t HoodInfoSetSlotVal(Obj *, uint32_t *a)
{
    Ev(0x48535356);
    Ev(a[0]);
    Ev(a[1]);
    return 0;
}

uint32_t NbrMgrGetNbr(Obj *, uint32_t *a)
{
    Ev(0x4e4d474e);
    Ev(a[0]);
    Ev(a[1] & 0xff);
    const unsigned idx = (a[0] % 2);
    return gNbrSpecs[idx].present ? P(&F(idx == 0 ? kNeighbor0 : kNeighbor1)) : 0u;
}
uint32_t NbrMgrGetIds(Obj *, uint32_t *a)
{
    Ev(0x4e4d4749);
    Ev(a[1]);
    Ev(a[2] & 0xff);
    auto *vec = reinterpret_cast<Uint32Vector *>(uintptr_t(a[0]));
    for (uint32_t id : gNeighborIdList) vec->push_back(id);
    return 0;
}

uint32_t NbrGetPersonDataId(Obj *o, uint32_t *) { return gNbrSpecs[o == &F(kNeighbor1) ? 1 : 0].personDataId; }
uint32_t NbrGetAttr(Obj *o, uint32_t *a)
{
    const auto &sp = gNbrSpecs[o == &F(kNeighbor1) ? 1 : 0];
    if (a[0] == 0x3d) return sp.attr3d;
    if (a[0] == 0x3a) return sp.attr3a;
    if (a[0] == 0xaf) return sp.attrAf;
    return 0;
}
uint32_t NbrSetAttr(Obj *, uint32_t *a)
{
    Ev(0x4e425341);
    Ev(a[0]);
    Ev(a[1] & 0xffff);
    return 0;
}

uint32_t SimResetNew(Obj *, uint32_t *)
{
    Ev(0x5349524e);
    return 0;
}
uint32_t SimSetPaused(Obj *, uint32_t *a)
{
    Ev(0x53495350);
    Ev(a[0]);
    return 0;
}
uint32_t SimSetGlobal(Obj *, uint32_t *a)
{
    Ev(0x53495347);
    Ev(a[0]);
    Ev(a[1]);
    return 0;
}
uint32_t SimSetLotMode(Obj *, uint32_t *a)
{
    Ev(0x5349534d);
    Ev(a[0]);
    return 0;
}
uint32_t SimSetFunds(Obj *, uint32_t *a)
{
    Ev(0x53495346);
    Ev(a[0]);
    return 0;
}
uint32_t SimResetState(Obj *, uint32_t *)
{
    Ev(0x53495253);
    return 0;
}
uint32_t SimSetClock(Obj *, uint32_t *a)
{
    Ev(0x53495343);
    Ev(a[0]);
    return 0;
}
uint32_t SimGetClock(Obj *, uint32_t *) { return gSimClockState; }

uint32_t ObjTblStepLoad(Obj *, uint32_t *a)
{
    Ev(0x4f54534c);
    Ev(a[0] != 0 ? 1u : 0u);
    auto *done = reinterpret_cast<uint8_t *>(uintptr_t(a[1]));
    *done = gStepLoadDone;
    return gStepLoadOk ? 1u : 0u;
}
uint32_t ObjTblSetLoaded(Obj *, uint32_t *a)
{
    Ev(0x4f544c44);
    Ev(a[0] & 0xff);
    return 0;
}
uint32_t ObjTblPostLoad(Obj *, uint32_t *a)
{
    Ev(0x4f54504c);
    Ev(a[0]);
    return 0;
}
uint32_t ObjTblDelete(Obj *, uint32_t *a)
{
    Ev(0x4f544445);
    Ev(a[0] & 0xffff);
    // Mark matching person deleted so state 0x21 do-while terminates cleanly!
    for (int i = 0; i < gPersonCount; ++i) {
        if (gObjSpecs[i].objectId == (a[0] & 0xffff)) gPersonSpecs[i].deleted = true;
    }
    return 0;
}
uint32_t ObjTblDeleteDef(Obj *, uint32_t *a)
{
    Ev(0x4f544444);
    Ev(a[0] & 0xffff);
    Ev(a[1] & 0xff);
    return 0;
}
uint32_t ObjTblFlushDel(Obj *, uint32_t *)
{
    Ev(0x4f544644);
    return 0;
}
uint32_t ObjTblGetList(Obj *, uint32_t *) { return P(&gListHeadPtr); }
uint32_t ObjTblGetAllVec(Obj *, uint32_t *) { return P(&gAllObjVec); }
uint32_t ObjTblFindByHandle(Obj *, uint32_t *a)
{
    Ev(0x4f544648);
    Ev(a[0]);
    return gFindObjByHandleOk ? P(&F(kPerson0)) : 0u;
}
uint32_t ObjTblGetPersonsVec(Obj *, uint32_t *)
{
    int n = 0;
    for (int i = 0; i < gPersonCount; ++i) {
        if (!gPersonSpecs[i].deleted) gPersonVecPtrs[n++] = &F(kPerson0 + i);
    }
    gPersonVec.begin = gPersonVecPtrs;
    gPersonVec.end = gPersonVecPtrs + n;
    return P(&gPersonVec);
}
uint32_t ObjTblRefEdA(Obj *, uint32_t *a)
{
    Ev(0x4f544541);
    Ev(a[0]);
    Ev(a[1] & 0xff);
    Ev(a[2]);
    Ev(a[3]);
    Ev(a[4]);
    return 0;
}
uint32_t ObjTblRefEdB(Obj *, uint32_t *a)
{
    Ev(0x4f544542);
    Ev(a[0]);
    Ev(a[1] & 0xff);
    Ev(a[2]);
    Ev(a[3]);
    Ev(a[4]);
    return 0;
}

uint32_t LotReset(Obj *, uint32_t *a)
{
    Ev(0x4c4f5452);
    auto *s = reinterpret_cast<cRZString *>(uintptr_t(a[0]));
    Ev(uint32_t(s->mString.size()));
    return 0;
}

uint32_t GscGetHoodInfo(Obj *, uint32_t *) { return gHoodInfoPresent ? P(&F(kHoodInfo)) : 0u; }
uint32_t GscGetSeasonCtrl(Obj *, uint32_t *) { return P(&F(kSeasonCtrl)); }
uint32_t GscGetSubInfo(Obj *, uint32_t *) { return P(&F(kSubInfo)); }
uint32_t GscGetSecHoodInfo(Obj *, uint32_t *) { return gSecHoodInfoPresent ? P(&F(kHoodInfo2)) : 0u; }
uint32_t GscIsBuildOnly(Obj *, uint32_t *) { return gGscBuildModeOnly ? 1u : 0u; }
uint32_t GscGetTransFamLot(Obj *, uint32_t *) { return uint32_t(gTransFamilyLotId); }
uint32_t GscGetTransInfo(Obj *, uint32_t *a)
{
    auto *dst = reinterpret_cast<uint8_t *>(uintptr_t(a[0]));
    dst[0] = gTransActive;
    dst[1] = gTransIsVisit;
    std::memcpy(dst + 8, &gTransFamLot, 4);
    dst[0x10] = gTransFlag10;
    return 0;
}
uint32_t GscSetTransInfo(Obj *, uint32_t *a)
{
    auto *src = reinterpret_cast<const uint8_t *>(uintptr_t(a[0]));
    Ev(0x47535449);
    Ev(src[0]);
    Ev(src[1]);
    Ev(src[0x10]);
    return 0;
}
uint32_t GscGetPersistCtx(Obj *, uint32_t *a)
{
    Ev(0x47535043);
    Ev(a[0]);
    return P(&F(kPersistCtx));
}

uint32_t PersistGetRes(Obj *, uint32_t *a)
{
    auto *k = reinterpret_cast<const Key16 *>(uintptr_t(a[0]));
    Ev(0x50534752);
    Ev(k->w[0]);
    Ev(k->w[1]);
    Ev(k->w[2]);
    Ev(a[1]);
    if (!gGetResOk) return 0u;
    Obj &md = F(kMatDef);
    ++md.refs;
    WritePtrOut(a[2], &md);
    return 1u;
}
uint32_t PersistDelRes(Obj *, uint32_t *a)
{
    auto *k = reinterpret_cast<const Key16 *>(uintptr_t(a[0]));
    Ev(0x50534452);
    Ev(k->w[0]);
    Ev(k->w[1]);
    Ev(k->w[2]);
    Ev(k->w[3]);
    return 1u;
}
uint32_t PersistListKeys(Obj *, uint32_t *a)
{
    Ev(0x50534c4b);
    Ev(a[1]);
    Ev(a[2]);
    auto *vec = reinterpret_cast<KeyVector *>(uintptr_t(a[0]));
    for (const Key16 &k : gListKeys) vec->push_back(k);
    return uint32_t(gListKeys.size());
}
uint32_t PersistReadSeg(Obj *, uint32_t *a)
{
    Ev(0x50535253);
    Ev(a[0] != 0 ? 1u : 0u);
    Ev(a[1] != 0 ? 1u : 0u);
    Ev(a[2]);
    Ev(a[3]);
    return 0;
}

uint32_t SvcBClear(Obj *, uint32_t *)
{
    Ev(0x5342434c);
    return 0;
}
uint32_t SvcBLoad(Obj *, uint32_t *a)
{
    Ev(0x53424c44);
    Ev(a[0] != 0 ? 1u : 0u);
    return 0;
}
uint32_t SvcBReset(Obj *, uint32_t *)
{
    Ev(0x53425253);
    return 0;
}

uint32_t SvcCGetFlag(Obj *, uint32_t *) { return gSvcCTransFlag; }
uint32_t SvcCSetFlag(Obj *, uint32_t *a)
{
    Ev(0x53435346);
    Ev(a[0] & 0xff);
    return 0;
}
uint32_t SvcCMapAge(Obj *, uint32_t *a) { return uint32_t(a[0]) * 3u + 1u; }

uint32_t FileRefBind(Obj *, uint32_t *a)
{
    auto *s = reinterpret_cast<cRZString *>(uintptr_t(a[0]));
    Ev(0x4652424e);
    Ev(a[1]);
    Ev(uint32_t(s->mString.size()));
    for (char ch : s->mString) Ev(uint8_t(ch));
    return uint32_t(gBindFileRet);
}
uint32_t FileRefGetGroup(Obj *, uint32_t *) { return 0x55551234u; }

uint32_t ComGetClassObj(Obj *, uint32_t *a)
{
    Ev(0x434f4d47);
    Ev(a[0]);
    Ev(a[1]);
    if (a[0] == 0x0b54e37d) {
        if (!gComFileRefOk) return 0u;
        Obj &fr = F(kLotFileRef);
        ++fr.refs;
        WritePtrOut(a[2], &fr);
        return 1u;
    }
    if (a[0] == 0xac598eac) {
        Obj &od = F(kOutfitData);
        ++od.refs;
        WritePtrOut(a[2], &od);
        return 1u;
    }
    return 0u;
}

uint32_t MatMgrIsLoaded(Obj *, uint32_t *a)
{
    const char *s = reinterpret_cast<const char *>(uintptr_t(a[0]));
    Ev(0x4d4d494c);
    Ev(uint32_t(std::strlen(s)));
    if (std::strstr(s, "#0x") != nullptr) return gMatLoaded2 ? 1u : 0u;
    return gMatLoaded1 ? 1u : 0u;
}
uint32_t MatDefGetName(Obj *, uint32_t *)
{
    static char kMatName[] = "test_mat";
    return P(kMatName);
}
uint32_t MatDefFindProp(Obj *, uint32_t *a)
{
    const char *s = reinterpret_cast<const char *>(uintptr_t(a[0]));
    Ev(0x4d444650);
    Ev(uint32_t(std::strlen(s)));
    return gMatPropVal ? P(gMatPropVal) : 0u;
}

uint32_t WeatherSet(uint32_t tag, uint32_t *a)
{
    Ev(tag);
    Ev(a[0]);
    Ev(a[1] & 0xff);
    return 0;
}
uint32_t WeatherSet18(Obj *, uint32_t *a) { return WeatherSet(0x57533138, a); }
uint32_t WeatherSet26(Obj *, uint32_t *a) { return WeatherSet(0x57533236, a); }
uint32_t WeatherSet28(Obj *, uint32_t *a) { return WeatherSet(0x57533238, a); }
uint32_t WeatherSet30(Obj *, uint32_t *a) { return WeatherSet(0x57533330, a); }
uint32_t WeatherSet32(Obj *, uint32_t *a) { return WeatherSet(0x57533332, a); }
uint32_t WeatherSet36(Obj *, uint32_t *a) { return WeatherSet(0x57533336, a); }

uint32_t SgGetWeatherTarget(Obj *, uint32_t *) { return gWeatherTargetPresent ? P(&F(kWeatherTarget)) : 0u; }
uint32_t WeatherTargetRefresh(Obj *, uint32_t *)
{
    Ev(0x57545246);
    return 0;
}

uint32_t CasHasPending(Obj *, uint32_t *a)
{
    Ev(0x43415350);
    Ev(a[0]);
    Ev(a[1] & 0xff);
    return gCasHasPending ? 1u : 0u;
}

uint32_t PersistCtxGetRes(Obj *, uint32_t *a)
{
    auto *k = reinterpret_cast<const Key16 *>(uintptr_t(a[0]));
    Ev(0x50434752);
    Ev(k->w[0]);
    Ev(k->w[1]);
    Ev(k->w[2]);
    Ev(a[1]);
    if (!gBizObjPresent) return 0u;
    Obj &b = F(kBizObj);
    ++b.refs;
    WritePtrOut(a[2], &b);
    return 1u;
}
uint32_t PersistCtxDelRes(Obj *, uint32_t *a)
{
    auto *k = reinterpret_cast<const Key16 *>(uintptr_t(a[0]));
    Ev(0x50434452);
    Ev(k->w[0]);
    Ev(k->w[1]);
    Ev(k->w[2]);
    return 1u;
}

uint32_t BizOnLotLoaded(Obj *, uint32_t *)
{
    Ev(0x425a4c44);
    return 0;
}
uint32_t BizSyncNbrs(Obj *, uint32_t *a)
{
    auto *vec = reinterpret_cast<Uint32Vector *>(uintptr_t(a[0]));
    Ev(0x425a534e);
    Ev(uint32_t(vec->size()));
    for (uint32_t id : *vec) Ev(id);
    return 0;
}

uint32_t FwGetSysSvc(Obj *, uint32_t *a)
{
    Ev(0x46574753);
    Ev(a[0]);
    Ev(a[1]);
    if (!gSettingsPresent) return 0u;
    Obj &st = F(kSettings);
    ++st.refs;
    WritePtrOut(a[2], &st);
    return 1u;
}
uint32_t SettingsSetProp(Obj *, uint32_t *a)
{
    auto *k = reinterpret_cast<const ServiceString *>(uintptr_t(a[0]));
    auto *v = reinterpret_cast<const gz::AnyBoolean *>(uintptr_t(a[1]));
    Ev(0x53545350);
    Ev(uint32_t(k->size()));
    for (char ch : *k) Ev(uint8_t(ch));
    Ev(v->mValue);
    return 1u;
}

int PersonIndex(Obj *o) { return int(o - &F(kPerson0)); }

uint8_t __fastcall SimObjQI(FakeSimObject *o, void *, uint32_t iid, void **out)
{
    const ObjSpec &sp = gObjSpecs[o->index];
    if (iid == 0x5a69d3d5) {
        if (!sp.isPersonQi) return 0u;
        Obj &d = F(kPersonQiDummy);
        ++d.refs;
        *out = &d;
        return 1u;
    }
    if (iid == 0x5a6216f6) {
        if (sp.trackerNull) return 0u;
        Obj &t = F(kTracker);
        ++t.refs;
        *out = &t;
        return 1u;
    }
    return 0u;
}
uint32_t __fastcall SimObjAddRef(FakeSimObject *o, void *) { return ++o->refs; }
uint32_t __fastcall SimObjRelease(FakeSimObject *o, void *) { return --o->refs; }
uint8_t __fastcall SimObjFindModel(FakeSimObject *, void *, uint32_t cls, uint32_t iid, void **out)
{
    Ev(0x534f464d);
    Ev(cls);
    Ev(iid);
    if (!gFindModelIfaceOk) return 0u;
    ++gPersonComp.mRefs;
    *out = &gPersonComp;
    return 1u;
}
uint16_t __fastcall SimObjGetAttr(FakeSimObject *o, void *, uint32_t idx)
{
    ObjSpec &sp = gObjSpecs[o->index];
    if (idx == 0x3b) {
        // Two reads per object in the original: each returns its own value, so both comparisons are exercised.
        return (sp.attr3bCalls++ == 0) ? sp.attr3b_1 : sp.attr3b_2;
    }
    return 0;
}
int16_t __fastcall SimObjGetCat(FakeSimObject *o, void *) { return gObjSpecs[o->index].category; }
void *__fastcall SimObjGetPos(FakeSimObject *o, void *, void *out)
{
    std::memcpy(out, gObjSpecs[o->index].pos, 12);
    return out;
}
int32_t __fastcall SimObjGetFacing(FakeSimObject *o, void *) { return gObjSpecs[o->index].facing; }
uint16_t __fastcall SimObjGetId(FakeSimObject *o, void *) { return gObjSpecs[o->index].objectId; }
void *__fastcall SimObjGetInfo(FakeSimObject *o, void *) { return &F(kObjInfo0 + o->index); }
void *__fastcall SimObjGetAttrTbl(FakeSimObject *o, void *) { return gObjSpecs[o->index].hasAttrTbl ? &F(kAttrTbl) : nullptr; }
void *__fastcall SimObjGetLinked(FakeSimObject *o, void *) { return gObjSpecs[o->index].hasLinked ? &gSimObjs[0] : nullptr; }
uint8_t __fastcall SimObjForwards(FakeSimObject *o, void *) { return gObjSpecs[o->index].forwardsPrims ? 1u : 0u; }
uint8_t __fastcall SimObjShouldDel(FakeSimObject *o, void *) { return gObjSpecs[o->index].shouldDelete ? 1u : 0u; }
void __fastcall SimObjSetFacing(FakeSimObject *, void *, int32_t *f, uint32_t flag)
{
    Ev(0x534f5346);
    Ev(uint32_t(*f));
    Ev(flag);
}
void __fastcall SimObjSetPos(FakeSimObject *, void *, float *p, uint32_t w, uint32_t flags)
{
    Ev(0x534f5350);
    uint32_t bits[3];
    std::memcpy(bits, p, 12);
    Ev(bits[0]);
    Ev(bits[1]);
    Ev(bits[2]);
    Ev(w);
    Ev(flags);
}

void InitSimObjVt()
{
    gSimObjVt[0] = reinterpret_cast<const void *>(&SimObjQI);
    gSimObjVt[1] = reinterpret_cast<const void *>(&SimObjAddRef);
    gSimObjVt[2] = reinterpret_cast<const void *>(&SimObjRelease);
    gSimObjVt[9] = reinterpret_cast<const void *>(&SimObjFindModel);
    gSimObjVt[13] = reinterpret_cast<const void *>(&SimObjGetAttr);
    gSimObjVt[36] = reinterpret_cast<const void *>(&SimObjGetCat);
    gSimObjVt[42] = reinterpret_cast<const void *>(&SimObjGetPos);
    gSimObjVt[43] = reinterpret_cast<const void *>(&SimObjGetFacing);
    gSimObjVt[47] = reinterpret_cast<const void *>(&SimObjGetId);
    gSimObjVt[61] = reinterpret_cast<const void *>(&SimObjGetInfo);
    gSimObjVt[64] = reinterpret_cast<const void *>(&SimObjGetAttrTbl);
    gSimObjVt[71] = reinterpret_cast<const void *>(&SimObjGetLinked);
    gSimObjVt[104] = reinterpret_cast<const void *>(&SimObjForwards);
    gSimObjVt[117] = reinterpret_cast<const void *>(&SimObjShouldDel);
    gSimObjVt[170] = reinterpret_cast<const void *>(&SimObjSetFacing);
    gSimObjVt[171] = reinterpret_cast<const void *>(&SimObjSetPos);
}

uint32_t PersonGetSimObj(Obj *o, uint32_t *) { return P(&gSimObjs[PersonIndex(o)]); }
uint32_t PersonGetData(Obj *o, uint32_t *a)
{
    const PersonSpec &sp = gPersonSpecs[PersonIndex(o)];
    switch (a[0]) {
    case 0x08: return sp.data08;
    case 0x1f: return sp.data1f;
    case 0x20: return sp.data20;
    case 0x3a: return sp.data3a;
    case 0x3d: return sp.data3d;
    case 0x43: return sp.data43;
    case 0x77: return sp.data77;
    case 0x78: return sp.data78;
    case 0xaf: return sp.dataAf;
    default: return 0;
    }
}
uint32_t PersonIsAutonomyForced(Obj *o, uint32_t *) { return gPersonSpecs[PersonIndex(o)].autonomyForced ? 1u : 0u; }

uint32_t ObjInfoGetDataId(Obj *o, uint32_t *) { return gObjSpecs[int(o - &F(kObjInfo0))].dataId; }
uint32_t ObjInfoIsPerson(Obj *o, uint32_t *) { return gObjSpecs[int(o - &F(kObjInfo0))].isPersonObj ? 1u : 0u; }

uint32_t AttrTblGetFlags(Obj *, uint32_t *a)
{
    Ev(0x41544746);
    Ev(a[0]);
    return gObjSpecs[0].attrFlags;
}

int gActiveTrackerObjIdx = 0;
uint32_t TrackerGetHost(Obj *, uint32_t *) { return P(&F(kTrackerHost)); }
uint32_t TrackerHostGetMain(Obj *, uint32_t *)
{
    const ObjSpec &sp = gObjSpecs[gActiveTrackerObjIdx];
    return sp.trackerMainIsSelf ? P(&gSimObjs[gActiveTrackerObjIdx]) : P(&gSimObjs[2]);
}

// Stand-in callbacks
void *__cdecl StandMsgServer() { return &F(kMsgSrv); }
cIGZCOM *__cdecl StandGZCOM() { return reinterpret_cast<cIGZCOM *>(&F(kCom)); }
void *__cdecl StandSingletonB() { return gSvcBPresent ? &F(kSingletonB) : nullptr; }
void *__cdecl StandSingletonC() { return gSvcCPresent ? &F(kSingletonC) : nullptr; }
void *__cdecl StandSimulator() { return gSimPresent ? &F(kSim) : nullptr; }
void *__cdecl StandSgSystem() { return gSgSysPresent ? &F(kSgSys) : nullptr; }
uint32_t __cdecl StandGetOptMask() { return gOptMask; }
uint32_t __cdecl StandHasOptBits(uint32_t bits) { return ((gOptMask & bits) == bits) ? 1u : 0u; }
void *__cdecl StandMatMgr() { return &F(kMatMgr); }

void __cdecl StandFlushRollback(cITSLotInfo *subInfo, cITSNeighborhoodInfo *hoodInfo)
{
    Ev(0x464c5242);
    Ev(static_cast<void *>(subInfo) == &F(kSubInfo) ? 1u : 0u);
    Ev(static_cast<void *>(hoodInfo) == &F(kHoodInfo) ? 1u : 0u);
}
bool __cdecl StandReadTuning(uint32_t guid, uint32_t inst, int32_t idx, int16_t *out)
{
    Ev(0x52445443);
    Ev(guid);
    Ev(inst);
    Ev(uint32_t(idx));
    *out = int16_t(idx + 3);
    return true;
}
float __cdecl StandGridDist(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    Ev(0x47524453);
    Ev(uint32_t(x1));
    Ev(uint32_t(y1));
    Ev(uint32_t(x2));
    Ev(uint32_t(y2));
    return 12.5f;
}
bool __cdecl StandIsUnocc(cIGZUnknown *lotInfo)
{
    Ev(0x4953554e);
    Ev(lotInfo == reinterpret_cast<cIGZUnknown *>(&F(kLotInfo)) ? 1u : 0u);
    return gUnoccupiedLot;
}
uint32_t __cdecl StandCompAdj(int32_t baseVal, int32_t x, int32_t y)
{
    Ev(0x434d5041);
    Ev(uint32_t(baseVal));
    Ev(uint32_t(x));
    Ev(uint32_t(y));
    return uint32_t(baseVal + x + y);
}
void __cdecl StandUpdateFlags(cIGZUnknown *lotInfo, uint32_t val)
{
    Ev(0x5550464c);
    Ev(lotInfo == reinterpret_cast<cIGZUnknown *>(&F(kLotInfo)) ? 1u : 0u);
    Ev(val);
}

bool __cdecl StandResolveResName(cIGZString *out, const char *text, uint32_t group, const char *)
{
    auto *rz = static_cast<cRZString *>(out);
    char buf[64];
    std::snprintf(buf, sizeof(buf), "#0x%x!%s", group, text ? text : "");
    *rz = buf;
    return true;
}
bool __cdecl StandParseKey(StringKeyParser::Result *out, const char *key, uint32_t preset, const char *)
{
    Ev(0x5052534b);
    Ev(preset);
    Ev(uint32_t(std::strlen(key)));
    out->value = preset;
    out->id = 0x11223344u;
    out->hash24 = uint32_t(std::strlen(key));
    out->crc32 = 0;
    return true;
}
cTSString *__fastcall StandTSStringConstruct(cTSString *self, void *, uint16_t table, uint16_t entry, uint32_t group,
                                             uint32_t resType)
{
    ::new (&self->mString) cRZString();
    self->mResourceType = resType;
    self->mGroup = group;
    self->mEntry = entry;
    self->mTable = table;
    self->mKeyWord3 = 0;
    self->mLoaded = 1;
    self->mLoadFlags = 0;
    self->mString = (entry == 0x10) ? gTsStringA.c_str() : gTsStringB.c_str();
    return self;
}

void __fastcall StandInitSimGlobals(Ctrl *self, void *)
{
    Ev(0x494e5347);
    Ev(self != nullptr ? 1u : 0u);
}
void __fastcall StandResetLotObjects(Ctrl *self, void *)
{
    Ev(0x52534c4f);
    Ev(self != nullptr ? 1u : 0u);
}

void *__cdecl GameNew(size_t n) { return ::operator new(n); }
void __cdecl GameDelete(void *p, size_t) { ::operator delete(p); }

void ConfigureFakes()
{
    svcfx::ResetAll();
    for (unsigned i = 0; i < kExtraCount; ++i) gExtraObjs[i].Reset(svcfx::kFakes + i);
    InitWorldDbVt();
    InitSimObjVt();
    gWorldDbObj.refs = 100;
    gPersonComp.mRefs = 100;
    for (int i = 0; i < 3; ++i) gSimObjs[i].refs = 100;

    F(kMsgSrv).Set(3, "x", 0, &MsgSrvSend);
    F(kMsgSrv).Set(4, "xd", 0, &MsgSrvPost);

    F(kGlobals).Set(3, 0, 0, &GlobalsGetSim);
    F(kGlobals).Set(6, 0, 0, &GlobalsGetHood);
    F(kGlobals).Set(26, 0, 0, &GlobalsGetObjTable);
    F(kGlobals).Set(58, "x", 0, &GlobalsSetWeather);

    F(kFamilyMgr).Set(10, "d", 0, &FamMgrGetByLot);
    F(kFamilyMgr).Set(11, "d", 0, &FamMgrGetFamily);
    F(kFamilyMgr).Set(12, "d", 0, &FamMgrGetAptByLot);
    F(kFamilyMgr).Set(15, 0, 0, &FamMgrUpdate);
    F(kFamilyMgr).Set(21, "dd", 0, &FamMgrMove);

    for (unsigned fi : {kFamily, kFamily2}) {
        F(fi).Set(9, "d", 0, &FamImportGroup1);
        F(fi).Set(14, "x", 0, &FamCollectGroup1);
        F(fi).Set(24, "d", 0, &FamCountMembers);
        F(fi).Set(27, "d", 0, &FamGetMemberId);
        F(fi).Set(29, "d", 0, &FamHasMemberId);
        F(fi).Set(41, 0, 0, &FamGetId);
        F(fi).Set(42, 0, 0, &FamGetHomeLot);
        F(fi).Set(53, 0, 0, &FamGetFunds);
        F(fi).Set(54, "d", 0, &FamSetFunds);
        F(fi).Set(73, 0, 0, &FamNeedsMoveIn);
    }

    for (unsigned li : {kLotInfo, kOtherLot0, kOtherLot1}) {
        F(li).Set(4, 0, 0, &LotGetBase);
        F(li).Set(8, 0, 0, &LotGetName);
        F(li).Set(10, "xx", 0, &LotGetOrigin);
        F(li).Set(18, 0, 0, &LotGetNumber);
        F(li).Set(25, 0, 0, &LotAsPersistRes);
        F(li).Set(26, 0, 0, &LotHasResources);
        F(li).Set(32, 0, 0, &LotGetType);
        F(li).Set(35, "xd", 0, &LotGetOrCreateExtra);
    }
    F(kPersistRes).Set(6, 0, 0, &PersistResGetGroup);

    F(kBaseLotInfo).Set(5, "xx", 0, &BaseGetSize);
    F(kBaseLotInfo).Set(7, "d", 0, &BaseSetType);
    F(kBaseLotInfo).Set(8, 0, 0, &BaseGetType);
    F(kBaseLotInfo).Set(10, 0, 0, &BaseGetRot);
    F(kBaseLotInfo).Set(19, 0, 0, &BaseGetName);
    F(kBaseLotInfo).Set(22, "d", 0, &BaseMarkChanged);
    F(kBaseLotInfo).Set(24, "d", 0, &BaseHasFlags);
    F(kBaseLotInfo).Set(25, 0, 0, &BaseGetFlags);
    F(kBaseLotInfo).Set(39, 0, 0, &BaseGetLotClass);
    F(kBaseLotInfo).Set(40, "dx", 0, &BaseSetLotClass);

    F(kHood).Set(15, 0, 0, &HoodGetInfo);
    F(kHood).Set(17, "xxx", 0, &HoodRunResetCmds);
    F(kHood).Set(21, "d", 0, &HoodRemoveLotRefs);
    F(kHood).Set(23, "dxxxd", 0, &HoodGetLotValue);
    F(kHood).Set(26, 0, 0, &HoodRefreshFlags);
    F(kHood).Set(54, 0, 0, &HoodRewindLots);
    F(kHood).Set(55, 0, 0, &HoodNextLot);

    for (unsigned hi : {kHoodInfo, kHoodInfo2, kSeasonCtrl}) {
        F(hi).Set(12, 0, 0, &HoodInfoGetNumber);
        F(hi).Set(14, "d", 0, &HoodInfoHasFlags);
        F(hi).Set(18, 0, 0, &HoodInfoGetKind);
        F(hi).Set(30, "dd", 0, &HoodInfoSetSlotVal);
    }

    F(kNbrMgr).Set(16, "dd", 0, &NbrMgrGetNbr);
    F(kNbrMgr).Set(18, "xdd", 0, &NbrMgrGetIds);
    for (unsigned ni : {kNeighbor0, kNeighbor1}) {
        F(ni).Set(15, 0, 0, &NbrGetPersonDataId);
        F(ni).Set(16, "d", 0, &NbrGetAttr);
        F(ni).Set(17, "dd", 0, &NbrSetAttr);
    }

    F(kSim).Set(9, 0, 0, &SimResetNew);
    F(kSim).Set(13, "d", 0, &SimSetPaused);
    F(kSim).Set(16, "dd", 0, &SimSetGlobal);
    F(kSim).Set(24, "d", 0, &SimSetLotMode);
    F(kSim).Set(30, "d", 0, &SimSetFunds);
    F(kSim).Set(42, 0, 0, &SimResetState);
    F(kSim).Set(49, "d", 0, &SimSetClock);
    F(kSim).Set(50, 0, 0, &SimGetClock);

    F(kObjTable).Set(7, "xx", 0, &ObjTblStepLoad);
    F(kObjTable).Set(8, "d", 0, &ObjTblSetLoaded);
    F(kObjTable).Set(10, "d", 0, &ObjTblPostLoad);
    F(kObjTable).Set(17, "d", 0, &ObjTblDelete);
    F(kObjTable).Set(18, "dd", 0, &ObjTblDeleteDef);
    F(kObjTable).Set(21, 0, 0, &ObjTblFlushDel);
    F(kObjTable).Set(31, 0, 0, &ObjTblGetList);
    F(kObjTable).Set(33, 0, 0, &ObjTblGetAllVec);
    F(kObjTable).Set(43, "d", 0, &ObjTblFindByHandle);
    F(kObjTable).Set(45, 0, 0, &ObjTblGetPersonsVec);
    F(kObjTable).Set(55, "dxddd", 0, &ObjTblRefEdA);
    F(kObjTable).Set(57, "dxddd", 0, &ObjTblRefEdB);

    F(kLot).Set(9, "x", 0, &LotReset);

    F(kGameState).Set(6, 0, 0, &GscGetHoodInfo);
    F(kGameState).Set(7, 0, 0, &GscGetSeasonCtrl);
    F(kGameState).Set(9, 0, 0, &GscGetSubInfo);
    F(kGameState).Set(17, 0, 0, &GscGetSecHoodInfo);
    F(kGameState).Set(19, 0, 0, &GscIsBuildOnly);
    F(kGameState).Set(27, 0, 0, &GscGetTransFamLot);
    F(kGameState).Set(28, "x", 0, &GscGetTransInfo);
    F(kGameState).Set(29, "x", 0, &GscSetTransInfo);
    F(kGameState).Set(34, "d", 0, &GscGetPersistCtx);

    F(kPersist).Set(5, "xdxdd", 0, &PersistGetRes);
    F(kPersist).Set(17, "x", 0, &PersistDelRes);
    F(kPersist).Set(36, "xdd", 0, &PersistListKeys);
    F(kPersist).Set(73, "xxdd", 0, &PersistReadSeg);

    F(kSingletonB).Set(4, 0, 0, &SvcBClear);
    F(kSingletonB).Set(8, "x", 0, &SvcBLoad);
    F(kSingletonB).Set(9, 0, 0, &SvcBReset);

    F(kSingletonC).Set(8, 0, 0, &SvcCGetFlag);
    F(kSingletonC).Set(9, "x", 0, &SvcCSetFlag);
    F(kSingletonC).Set(74, "d", 0, &SvcCMapAge);

    F(kLotFileRef).Set(6, "xd", 0, &FileRefBind);
    F(kLotFileRef).Set(11, 0, 0, &FileRefGetGroup);

    F(kCom).Set(3, "ddx", 0, &ComGetClassObj);

    F(kMatMgr).Set(31, "x", 0, &MatMgrIsLoaded);
    F(kMatDef).Set(19, 0, 0, &MatDefGetName);
    F(kMatDef).Set(24, "x", 0, &MatDefFindProp);

    F(kWeatherInfo).Set(18, "dd", 0, &WeatherSet18);
    F(kWeatherInfo).Set(26, "dd", 0, &WeatherSet26);
    F(kWeatherInfo).Set(28, "dd", 0, &WeatherSet28);
    F(kWeatherInfo).Set(30, "dd", 0, &WeatherSet30);
    F(kWeatherInfo).Set(32, "dd", 0, &WeatherSet32);
    F(kWeatherInfo).Set(36, "dd", 0, &WeatherSet36);

    F(kSgSys).Set(66, 0, 0, &SgGetWeatherTarget);
    F(kWeatherTarget).Set(9, 0, 0, &WeatherTargetRefresh);

    F(kCasSys).Set(9, "dd", 0, &CasHasPending);

    F(kPersistCtx).Set(3, "xdx", 0, &PersistCtxGetRes);
    F(kPersistCtx).Set(6, "x", 0, &PersistCtxDelRes);

    F(kBizObj).Set(22, 0, 0, &BizOnLotLoaded);
    F(kBizObj).Set(39, "x", 0, &BizSyncNbrs);

    F(kFramework).Set(5, "ddx", 0, &FwGetSysSvc);
    F(kSettings).Set(3, "xx", 0, &SettingsSetProp);

    for (unsigned i = 0; i < 3; ++i) {
        F(kPerson0 + i).Set(8, 0, 0, &PersonGetSimObj);
        F(kPerson0 + i).Set(10, "dd", 0, &PersonGetData);
        F(kPerson0 + i).Set(56, 0, 0, &PersonIsAutonomyForced);

        F(kObjInfo0 + i).Set(28, 0, 0, &ObjInfoGetDataId);
        F(kObjInfo0 + i).Set(65, 0, 0, &ObjInfoIsPerson);
    }

    F(kAttrTbl).Set(3, "d", 0, &AttrTblGetFlags);
    F(kTracker).Set(6, 0, 0, &TrackerGetHost);
    F(kTrackerHost).Set(11, 0, 0, &TrackerHostGetMain);
}

void WireCtrl(Ctrl &c)
{
    c.mLotInfo = reinterpret_cast<cIGZUnknown *>(&F(kLotInfo));
    c.mFamilyManager = reinterpret_cast<cIGZUnknown *>(&F(kFamilyMgr));
    c.mNeighborhood = reinterpret_cast<cIGZUnknown *>(&F(kHood));
    c.mSimulator = reinterpret_cast<cIGZUnknown *>(&F(kSim));
    c.mObjectTable = reinterpret_cast<cIGZUnknown *>(&F(kObjTable));
    c.mLot = reinterpret_cast<cIGZUnknown *>(&F(kLot));
    c.mGameStateController = reinterpret_cast<cIGZUnknown *>(&F(kGameState));
    c.mPersistSystem = reinterpret_cast<cIGZUnknown *>(&F(kPersist));
    c.mWorldDB = reinterpret_cast<cIGZUnknown *>(&gWorldDbObj);
    c.mSingletonB = reinterpret_cast<cIGZUnknown *>(&F(kSingletonB));
    c.mFamily = reinterpret_cast<cIGZUnknown *>(&F(kFamily));
    c.mLotFileRef = reinterpret_cast<cIGZUnknown *>(&F(kLotFileRef));
    c.mNeighborManager = reinterpret_cast<cIGZUnknown *>(&F(kNbrMgr));
}

void CaptureCtrlState(Blob &b, const Ctrl &c)
{
    b.push_back(c.mLoadFailed ? 1u : 0u);
    b.push_back(uint32_t(c.mState));
    b.push_back(c.mLoadFlags);
    b.push_back(c.mHasFamily ? 1u : 0u);
    b.push_back(c.mFamilyAlreadyOnLot ? 1u : 0u);
    b.push_back(c.mLoadMode);
    b.push_back(c.mHasLotEditorRecords ? 1u : 0u);
    b.push_back(c.mHasLotEditorRecordInst2 ? 1u : 0u);
    b.push_back(uint32_t(c.mLotWidth));
    b.push_back(uint32_t(c.mLotDepth));
    b.push_back(uint32_t(c.mLotRotation));
    b.push_back(c.mFamilyNeedsMoveIn ? 1u : 0u);
    b.push_back(c.mIsSubLotVisit ? 1u : 0u);
    b.push_back(uint32_t(c.mDeferredRefs.size()));
    b.push_back(uint32_t(c.mPersonAgeMap.size()));
    for (const auto &kv : c.mPersonAgeMap) {
        b.push_back(kv.first);
        b.push_back(kv.second);
    }
    b.push_back(c.mFamily ? 1u : 0u);
    b.push_back(c.mLotFileRef ? 1u : 0u);
    b.push_back(gPersonComp.mRefs);
    b.push_back(gWorldDbObj.refs);
    for (unsigned i = 0; i < kExtraCount; ++i) b.push_back(uint32_t(gExtraObjs[i].refs));
    for (int i = 0; i < 3; ++i) b.push_back(gSimObjs[i].refs);
}

Ctrl *ConstructAt(difftest::Context &ctx, void *mem, int side)
{
    std::memset(mem, 0, sizeof(Ctrl));
    if (side == 0) return ctx.Original<Ctrl *(__thiscall *)(void *)>(0xc423c9)(mem);
    if (side == 1) return ::new (mem) Ctrl();
    return A::Construct(static_cast<Ctrl *>(mem), nullptr);
}

void DestructAt(difftest::Context &ctx, Ctrl *c, int side)
{
    if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xc42483)(c);
    else if (side == 1) c->~Ctrl();
    else A::Destruct(c, nullptr);
}

} // namespace loadlot_sm_test

DIFF_TEST(LoadLotController_InitSimulatorGlobals, 0xc449f4)
{
    using namespace loadlot_sm_test;
    svcfx::AllocatorScope allocator;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn optMask(0xb39380, &appinit::GetOptionMask, &StandGetOptMask);

    for (uint32_t seed = 0; seed < 48; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 31 + 7);
            svcfx::gEv.clear();
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            WireCtrl(*c);

            gOptMask = r();
            gLotNumber = int32_t(r() % 200);
            gLotType = r() % 11;
            gBaseFlags = r();
            gHoodNumber = int32_t(r() % 50);
            gHoodKind = r() % 8;
            gSecHoodNumber = int32_t(r() % 50);
            if (seed % 4 == 0) c->mGameStateController = nullptr;
            gHoodInfoPresent = ((seed / 4) % 2 != 0);
            gSecHoodInfoPresent = ((seed / 8) % 2 != 0);

            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xc449f4)(c);
            else if (side == 1) c->InitSimulatorGlobals();
            else A::InitSimulatorGlobals(c, nullptr);

            Blob &b = blobs[side];
            FlushEvents(b);
            svcfx::CaptureFakes(b);
            DestructAt(ctx, c, side);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "InitSimulatorGlobals(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "InitSimulatorGlobals(adapter)", seed);
    }
}

DIFF_TEST(LoadLotController_ResetLotObjects, 0xc4262a)
{
    using namespace loadlot_sm_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));
    shape::StandIn msgSrv(0x9c5a89, &GetCachedMessageServer, &StandMsgServer);
    shape::StandIn simGet(0x20df9a, &GetCachedSimulator, &StandSimulator);
    shape::StandIn sgb(0x20de51, &GetCachedSingletonB, &StandSingletonB);
    globals.Set(0x10cc288, &F(kGlobals));

    static const uint32_t kTypes[] = {0, 1, 2, 3, 5};
    for (uint32_t seed = 0; seed < 120; ++seed) {
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            std::mt19937 r(seed * 43 + 13);
            svcfx::gEv.clear();
            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            WireCtrl(*c);

            gBaseFlags = (seed % 10 == 0) ? 0u : 8u;
            gLotType = kTypes[(seed / 2) % 5];
            gHoodKind = (seed % 3 == 0) ? 2u : 1u;
            gHoodPresent = (seed % 7 != 0);
            gObjTablePresent = (seed % 11 != 0);
            gSimPresent = (seed % 13 != 0);
            gSvcBPresent = (seed % 5 != 0);
            gLotNumber = int32_t(10 + (seed % 9));

            // Build object list of 0..2 objects covering every filter branch
            const int nObjs = int(r() % 3);
            gListSentinel.next = &gListSentinel;
            gListSentinel.prev = &gListSentinel;
            for (int i = 0; i < nObjs; ++i) {
                ObjSpec &sp = gObjSpecs[i];
                sp = ObjSpec{};
                sp.objectId = uint16_t(100 + i);
                sp.hasAttrTbl = (r() % 2 != 0);
                sp.attrFlags = (r() % 2 != 0) ? 1u : 2u;
                const uint32_t a3bMode = r() % 4;
                sp.attr3b_1 = (a3bMode == 1) ? 0x67 : 0;
                sp.attr3b_2 = (a3bMode == 2) ? 199 : 0;
                sp.isPersonQi = (a3bMode == 3);
                sp.hasLinked = (r() % 2 != 0);
                sp.shouldDelete = (r() % 2 != 0);
                sp.dataId = (r() % 5 == 0) ? 0xf37e5ae0u : 0x12345678u;
                sp.forwardsPrims = (r() % 2 != 0);
                sp.trackerNull = (r() % 3 == 0);
                sp.trackerMainIsSelf = (r() % 2 != 0);

                gListNodes[i].value = &gSimObjs[i];
                gListNodes[i].prev = gListSentinel.prev;
                gListNodes[i].next = &gListSentinel;
                gListSentinel.prev->next = &gListNodes[i];
                gListSentinel.prev = &gListNodes[i];
            }
            gActiveTrackerObjIdx = 0;

            if (side == 0) ctx.Original<void(__thiscall *)(void *)>(0xc4262a)(c);
            else if (side == 1) c->ResetLotObjects();
            else A::ResetLotObjects(c, nullptr);

            Blob &b = blobs[side];
            FlushEvents(b);
            svcfx::CaptureFakes(b);
            DestructAt(ctx, c, side);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "ResetLotObjects(class)", seed);
        svcfx::Same(ctx, blobs[0], blobs[2], "ResetLotObjects(adapter)", seed);
    }
}

DIFF_TEST(LoadLotController_StepStateMachine, 0xc42d84)
{
    using namespace loadlot_sm_test;
    svcfx::AllocatorScope allocator;
    svcfx::Globals globals;
    shape::CodePatch gameNew(0x824632, reinterpret_cast<const void *>(&GameNew));
    shape::CodePatch gameDelete(0x824624, reinterpret_cast<const void *>(&GameDelete));

    // Stand-ins for verified helpers
    shape::StandIn msgSrv(0x9c5a89, &GetCachedMessageServer, &StandMsgServer);
    shape::StandIn comStand(0x1ae18d, &GZCOM, &StandGZCOM);
    shape::StandIn sgc(0x20df6f, &GetCachedSingletonC, &StandSingletonC);
    shape::StandIn sgSys(0x20defb, &nTSSG::GetCachedSgSystem, &StandSgSystem);
    shape::StandIn hasOpt(0xb39490, &appinit::HasOptionBits, &StandHasOptBits);
    shape::StandIn initSim(0xc449f4, &Ctrl::InitSimulatorGlobals, &StandInitSimGlobals);
    shape::StandIn resetLot(0xc4262a, &Ctrl::ResetLotObjects, &StandResetLotObjects);
    shape::StandIn resName(0xae7340, &nGZSceneGraph::ResolveResourceName, &StandResolveResName);
    shape::StandIn parseKey(0xae6e60, &StringKeyParser::ParseKey, &StandParseKey);
    shape::StandIn tsStr(0x1d0e90,
                         static_cast<cTSString *(cTSString::*)(uint16_t, uint16_t, uint32_t, uint32_t)>(
                             &cTSString::Construct),
                         &StandTSStringConstruct);

    // CodePatches for unreplaced external OriginalFunction callees
    shape::StandIn matMgr(0x20de7c, &GetCachedMaterialManager, &StandMatMgr);
    shape::StandIn flushRb(0xc49278, &cTSGameStateController::FlushSegments, &StandFlushRollback);
    shape::StandIn readTun(0xc4933f, &LookupObjectBconValue, &StandReadTuning);
    shape::StandIn gridDist(0xc49409, &lotsave::LotGridDistance, &StandGridDist);
    shape::StandIn isUnocc(0xc494b9, &lotsave::IsUnoccupiedUnownedLot, &StandIsUnocc);
    shape::StandIn compAdj(0xc4950e, &lotsave::AdjustLotClassValue, &StandCompAdj);
    shape::StandIn updFlags(0xc4969c, &lotsave::UpdateLotClassFlags, &StandUpdateFlags);

    globals.Set(0x10cc288, &F(kGlobals));
    globals.Set(0x10cc8ec, &F(kCasSys));

    // Cover every single state 0..0x25 + out-of-range states (0x26, -1), multiple variants per state!
    struct CaseDef {
        int32_t state;
        uint32_t variant;
    };
    std::vector<CaseDef> cases;
    auto add = [&](int32_t st, uint32_t n) {
        for (uint32_t v = 0; v < n; ++v) cases.push_back({st, v});
    };
    add(0, 4);    // no family, already on lot, move ok, move fail
    add(1, 2);    // message + flush rollback
    add(2, 6);    // existing ref, com fail, hasResources true/false
    add(3, 1);    // read sim + init globals
    add(4, 1);    // reset lot
    add(5, 1);    // read lot
    add(6, 1);    // svcB load + sim global 9
    add(7, 1);    // worldDB load + msg 0xbb
    add(8, 4);    // (ok, done) = 4 combos
    add(9, 4);    // 0 keys, 1 non-2 key, 2 keys with inst==2, pre-set inst2
    add(10, 7);   // 0 keys, getRes fail, loaded1, loaded2, prop null, prop "false", prop "TRUE"
    add(0xb, 1);  // sim reset + init globals
    add(0xc, 24); // flag 0x80, rotations 0..4, lotTypes 0,1,2,3,6,7,10,99 x beach flag, null ref, bind fail
    add(0xd, 1);  // worldDB SetBounds + lot Reset
    add(0xe, 1);  // svcB reset + sim global 9
    add(0xf, 1);  // worldDB Create + msg 0xbd
    add(0x10, 4); // (ok, done) = 4 combos
    add(0x11, 1); // worldDB PlaceLotEdgeObjects
    add(0x12, 8); // 0 objs, null obj, (-1,-1), (-1,5), (5,-1), rot 0..3 with pos/neg facing
    add(0x13, 1); // msg 0xad
    add(0x14, 1); // msg 0x94
    add(0x15, 1); // sim SetPaused
    add(0x16, 1); // sim clock roundtrip
    add(0x17, 14);// unocc, opt 0x80, opt 0x10000, lotType 10, flag4, name match A/B/none, sg/target null
    add(0x18, 6); // transActive 0/1, isVisit 0/1, flag 0x40 0/1
    add(0x19, 3); // 0 persons, 2 persons (data20 0 and 1)
    add(0x1a, 13);// buildOnly, isVisit, lotType 5, resolved null, members, casPending, findObj, findModel, no family 0
    add(0x1b, 10);// needsMoveIn, hasFamily/alreadyOnLot x lotType 0/2/8/9, famId 0 vs nz, transLotId
    add(0x1c, 1); // ResetLotObjects -> 0x1e
    add(0x1d, 4); // mHasLotEditorRecords x mHasLotEditorRecordInst2
    add(0x1e, 1); // RunPostLoadPass(0xd8) -> 0x1d
    add(0x1f, 8); // famId 0/nz x needsMoveIn x alreadyOnLot x flag 4
    add(0x20, 1); // RefreshLotFlags
    add(0x21, 16);// isSubLotVisit, non-person, deferred/resident/autonomy/lotType5, famId 0/nz, svcC/map/age/af
    add(0x22, 16);// loadFailed combos, bizObj, loadMode 0/1, isSubLotVisit, svcC, fw/settings, lotType 0/2/5/8/9
    add(0x23, 1); // terminal no-op
    add(0x24, 8); // lotType 0/1/5, 0/1/2 other lots, nbrs, fam null/hasMember
    add(0x25, 3); // lotType 1 vs 0/5
    add(0x26, 1); // default out-of-range
    add(-1, 1);   // negative out-of-range

    for (uint32_t ci = 0; ci < uint32_t(cases.size()); ++ci) {
        const CaseDef cd = cases[ci];
        Blob blobs[3];
        for (int side = 0; side < 3; ++side) {
            ConfigureFakes();
            svcfx::gEv.clear();

            // Defaults
            gOptMask = 0x10080u;
            gLotNumber = 7;
            gLotType = 0;
            gBaseFlags = 0;
            gLotRotation = 0;
            gLotSizeW = 3;
            gLotSizeD = 4;
            gLotClass = 250;
            gLotOriginX = 10;
            gLotOriginY = 20;
            gHasLotResources = true;
            gFamilyByLotFound = true;
            gMoveFamilyOk = true;
            gComFileRefOk = true;
            gBindFileRet = 0;
            gStepLoadOk = true;
            gStepLoadDone = 1;
            gListKeys.clear();
            gGetResOk = true;
            gMatLoaded1 = false;
            gMatLoaded2 = false;
            gMatPropVal = nullptr;
            gUnoccupiedLot = false;
            gHoodHasFlag4 = false;
            gSgSysPresent = true;
            gWeatherTargetPresent = true;
            gGscBuildModeOnly = false;
            gTransFamilyLotId = 0;
            gTransActive = 0;
            gTransIsVisit = 0;
            gTransFamLot = 12;
            gTransFlag10 = 1;
            gResolvedFamilyNull = false;
            gFamilyZeroNull = false;
            gFamilyMemberCount = 0;
            gCasHasPending = false;
            gFindObjByHandleOk = true;
            gFindModelIfaceOk = true;
            gFamilyNeedsMoveIn = false;
            gFamilyId = 5;
            gFamilyHomeLot = 7;
            gFamilyFunds = 20000;
            gLotValueOut = 5000;
            gSimClockState = 0x1234;
            gSvcCPresent = true;
            gSvcCTransFlag = 1;
            gBizObjPresent = true;
            gFrameworkPresent = true;
            gSettingsPresent = true;
            gLotNameStr = "Lot7.package";
            gBaseNameStr = "MyLot";
            gTsStringA = "WinterLot";
            gTsStringB = "SpringLot";
            gPersonCount = 0;
            gAllObjVec = {nullptr, nullptr};
            gNeighborIdList.clear();
            gOtherLotCount = 0;
            gOtherFamPresent = true;
            gOtherFamHasMember = false;
            for (int i = 0; i < 3; ++i) {
                gObjSpecs[i] = ObjSpec{};
                gPersonSpecs[i] = PersonSpec{};
            }
            for (int i = 0; i < 2; ++i) gNbrSpecs[i] = NeighborSpec{};

            alignas(Ctrl) unsigned char storage[sizeof(Ctrl)];
            Ctrl *c = ConstructAt(ctx, storage, side);
            WireCtrl(*c);
            c->mState = cd.state;
            c->mFamilyId = 42;
            c->mLotWidth = 30;
            c->mLotDepth = 40;

            const uint32_t v = cd.variant;
            switch (cd.state) {
            case 0:
                c->mHasFamily = (v != 0);
                gFamilyByLotFound = (v == 1);
                gMoveFamilyOk = (v == 2);
                break;
            case 1:
                gLotNumber = int32_t(10 + v);
                break;
            case 2:
                if (v % 2 == 0) c->mLotFileRef = nullptr;
                gComFileRefOk = (v != 4);
                gHasLotResources = (v < 3);
                break;
            case 8:
            case 0x10:
                gStepLoadOk = (v & 1u) != 0;
                gStepLoadDone = (v & 2u) ? 1u : 0u;
                break;
            case 9:
                if (v == 1) gListKeys.push_back({{0x45585069, 1, 1, 0}});
                else if (v == 2) {
                    gListKeys.push_back({{0x45585069, 1, 1, 0}});
                    gListKeys.push_back({{0x45585069, 1, 2, 0}});
                } else if (v == 3) {
                    c->mHasLotEditorRecordInst2 = true;
                    gListKeys.push_back({{0x45585069, 1, 5, 0}});
                }
                break;
            case 10:
                if (v > 0) gListKeys.push_back({{0x49596978, 0x123, 7, 0}});
                gGetResOk = (v != 1);
                gMatLoaded1 = (v == 2);
                gMatLoaded2 = (v == 3);
                if (v == 5) gMatPropVal = "false";
                else if (v == 6) gMatPropVal = "TrUe";
                break;
            case 0xc: {
                static const uint32_t kLotTypes[] = {0, 1, 2, 3, 6, 7, 10, 99};
                c->mLoadFlags = (v == 0) ? 0x80u : 0u;
                gLotRotation = v % 5;
                gLotType = kLotTypes[v % 8];
                gBaseFlags = ((v / 8) % 2 != 0) ? 0x80u : 0u;
                if (v == 22) c->mLotFileRef = nullptr;
                if (v == 23) gBindFileRet = -1;
                break;
            }
            case 0x12: {
                c->mLotRotation = int32_t(v % 4);
                if (v == 0) {
                    gAllObjVec = {nullptr, nullptr};
                } else {
                    gObjSpecs[0].pos[0] = (v == 1) ? -1.0f : ((v == 2) ? -1.0f : 5.5f);
                    gObjSpecs[0].pos[1] = (v == 1) ? -1.0f : ((v == 3) ? -1.0f : 7.25f);
                    gObjSpecs[0].pos[2] = 1.5f;
                    gObjSpecs[0].facing = (v % 2 == 0) ? 3 : -5;
                    gObjSpecs[0].category = 2;
                    gObjSpecs[1].pos[0] = 12.0f;
                    gObjSpecs[1].pos[1] = 18.0f;
                    gObjSpecs[1].pos[2] = 0.0f;
                    gObjSpecs[1].facing = 7;
                    gObjSpecs[1].category = 1;
                    gAllObjVecPtrs[0] = (v == 4) ? nullptr : &gSimObjs[0];
                    gAllObjVecPtrs[1] = &gSimObjs[1];
                    gAllObjVec = {gAllObjVecPtrs, gAllObjVecPtrs + 2};
                }
                break;
            }
            case 0x17:
                gUnoccupiedLot = (v % 2 != 0);
                gOptMask = (v < 2) ? 0u : ((v < 4) ? 0x80u : 0x10080u);
                gLotType = (v >= 5) ? 10u : 0u;
                gHoodHasFlag4 = (v >= 6);
                if (v == 7 || v == 8) gBaseNameStr = "winterlot";
                else if (v == 9 || v == 10) gBaseNameStr = "SPRINGLOT";
                else gBaseNameStr = "OtherLot";
                gSgSysPresent = (v != 11);
                gWeatherTargetPresent = (v != 12);
                break;
            case 0x18:
                gTransActive = (v >= 1) ? 1u : 0u;
                gTransIsVisit = (v >= 2 && v <= 4) ? 1u : 0u;
                gBaseFlags = (v == 3 || v == 5) ? 0x40u : 0u;
                c->mLoadMode = (v == 0) ? 2u : 0u;
                break;
            case 0x19:
                gPersonCount = int(v);
                gPersonSpecs[0].data20 = 0;
                gPersonSpecs[0].data3a = 2;
                gObjSpecs[0].objectId = 11;
                gPersonSpecs[1].data20 = 1;
                gPersonSpecs[1].data3a = 4;
                gObjSpecs[1].objectId = 22;
                break;
            case 0x1a:
                gGscBuildModeOnly = (v == 0);
                gTransIsVisit = (v == 1) ? 1u : 0u;
                gLotType = (v == 2) ? 5u : 0u;
                gResolvedFamilyNull = (v == 3 || v == 12);
                gFamilyZeroNull = (v == 12);
                gFamilyMemberCount = (v >= 4) ? 2 : 0;
                gCasHasPending = (v >= 5);
                gFindObjByHandleOk = (v != 6);
                gFindModelIfaceOk = (v != 7);
                gPersonSpecs[0].data08 = 4;
                gPersonSpecs[0].data77 = 0x1234;
                gPersonSpecs[0].data78 = 0x5678;
                break;
            case 0x1b: {
                static const uint32_t kTypes1b[] = {0, 2, 8, 9};
                gFamilyNeedsMoveIn = (v % 2 != 0);
                c->mHasFamily = (v >= 1 && v <= 5);
                c->mFamilyAlreadyOnLot = (v == 5);
                gLotType = kTypes1b[v % 4];
                gFamilyId = (v < 6) ? 5u : 0u;
                gTransFamilyLotId = (v == 7 || v == 8) ? 888 : 0;
                gFamilyByLotFound = (v == 8);
                break;
            }
            case 0x1d:
                c->mHasLotEditorRecords = (v & 1u) != 0;
                c->mHasLotEditorRecordInst2 = (v & 2u) != 0;
                break;
            case 0x1f:
                gFamilyId = (v == 0) ? 0u : 5u;
                c->mFamilyNeedsMoveIn = (v & 1u) != 0;
                c->mFamilyAlreadyOnLot = (v & 2u) != 0;
                gBaseFlags = (v & 4u) ? 4u : 0u;
                break;
            case 0x21:
                c->mIsSubLotVisit = (v == 0);
                gPersonCount = 2;
                gObjSpecs[0].objectId = 10;
                gObjSpecs[1].objectId = 20;
                gObjSpecs[0].isPersonObj = (v != 1);
                gPersonSpecs[0].data1f = 0; // -> kNeighbor0
                gPersonSpecs[1].data1f = 1; // -> kNeighbor1
                if (v == 2 || v == 3 || v == 4 || v == 5) {
                    c->mDeferredRefs.push_back(
                        cRZAutoRefCount<cIGZUnknown>(reinterpret_cast<cIGZUnknown *>(&F(kPerson0))));
                    gPersonSpecs[0].data20 = (v == 2) ? 0 : 1;
                    gFamilyId = 5;
                    gNbrSpecs[0].attr3d = (v == 2) ? 5 : 9;
                    gPersonSpecs[0].autonomyForced = (v == 3);
                    gLotType = (v == 5) ? 5u : 0u;
                } else if (v == 6 || v == 7) {
                    gPersonSpecs[0].data3d = 0;
                    gPersonSpecs[0].data43 = (v == 6) ? 7 : 99;
                } else if (v == 8 || v == 9) {
                    gPersonSpecs[0].data3d = (v == 8) ? 5 : 32001;
                    gFamilyHomeLot = 0;
                } else if (v == 10) {
                    gSvcCPresent = false;
                } else if (v == 11) {
                    gNbrSpecs[0].present = false;
                } else if (v == 12 || v == 13) {
                    c->mPersonAgeMap[10] = (v == 12) ? (1u * 3u + 1u) : 999u;
                } else if (v == 14) {
                    gPersonSpecs[0].dataAf = 9;
                    gNbrSpecs[0].attrAf = 2;
                } else if (v == 15) {
                    // Both persons mismatch -> exercises multi-pass do-while!
                    gPersonSpecs[0].data3d = 0;
                    gPersonSpecs[0].data43 = 99;
                    gPersonSpecs[1].dataAf = 9;
                    gNbrSpecs[1].attrAf = 2;
                }
                break;
            case 0x22: {
                static const uint32_t kTypes22[] = {0, 2, 5, 8, 9};
                c->mHasFamily = (v & 1u) != 0;
                c->mHasLotEditorRecords = (v & 2u) != 0;
                c->mFamilyAlreadyOnLot = (v & 4u) != 0;
                c->mLoadMode = (v >= 8) ? 1u : 0u;
                c->mIsSubLotVisit = (v == 10 || v == 11);
                gBizObjPresent = (v != 9);
                gSvcCPresent = (v != 12);
                gFrameworkPresent = (v != 13);
                gSettingsPresent = (v != 14);
                gLotType = kTypes22[v % 5];
                gNeighborIdList = {10, 20};
                break;
            }
            case 0x24:
                gLotType = (v == 0) ? 0u : ((v < 4) ? 1u : 5u);
                gOtherLotCount = int(v % 3);
                gNeighborIdList = {0, 1};
                gNbrSpecs[0].present = (v != 2);
                gOtherFamPresent = (v != 3);
                gOtherFamHasMember = (v == 5);
                break;
            case 0x25:
                gLotType = (v == 0) ? 1u : ((v == 1) ? 0u : 5u);
                break;
            default:
                break;
            }

            // Set RZFramework global for state 0x22
            globals.Set(0x10c9378, gFrameworkPresent ? &F(kFramework) : nullptr);

            const bool res = (side == 0) ? ctx.Original<bool(__thiscall *)(void *)>(0xc42d84)(c)
                             : (side == 1) ? c->StepStateMachine()
                                           : A::StepStateMachine(c, nullptr);

            Blob &b = blobs[side];
            b.push_back(res ? 1u : 0u);
            CaptureCtrlState(b, *c);
            FlushEvents(b);
            svcfx::CaptureFakes(b);

            DestructAt(ctx, c, side);
        }
        svcfx::Same(ctx, blobs[0], blobs[1], "StepStateMachine(class)", ci);
        svcfx::Same(ctx, blobs[0], blobs[2], "StepStateMachine(adapter)", ci);
    }
}
