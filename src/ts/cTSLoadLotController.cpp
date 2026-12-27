#include "ts/cTSGameStateController.h"
#include "ts/cTSLoadLotController.h"
#include "rz/ServiceGetters.h"

#include "app/AppInit.h"
#include "game/game.h"
#include "game/original.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZPersistResource.h"
#include "ifaces/AttributeTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/ObjectTracker.h"
#include "ifaces/ObjectTrackerHost.h"
#include "ifaces/SimServiceB.h"
#include "ifaces/SimServiceC.h"
#include "ifaces/TokenObjectInfo.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cIMaterialDefinition.h"
#include "ifaces/cIMaterialManager.h"
#include "ifaces/cITSCASSystem.h"
#include "ifaces/cITSBusinessObject.h"
#include "ifaces/cITSFamily.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ts/cTSLot.h"
#include "ifaces/cITSNeighbor.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSNeighborhood.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ifaces/cITSPersistContext.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cITSPerson.h"
#include "ifaces/cITSSGSystem.h"
#include "ifaces/cITSSGWeatherTarget.h"
#include "ifaces/cITSWeatherInfo.h"
#include "ifaces/cTSObject.h"
#include "ifaces/cTSSimulator.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/StringKeyParser.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "sg/RoofFaces.h"
#include "sg/cTextureManager.h"
#include "simantics/PrimGenericSimCall.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSSaveLotController.h" // lotsave: the lot class helpers the save shares
#include "ts/cTSString.h"
#include "world/WorldService.h"

#include <algorithm>
#include <cstring>
#include <new>
#include <string>
#include <vector>

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kLotInfoIid = 0x6bf97e03;
constexpr uint32_t kObjectFileRefClsid = 0x0b54e37d;
constexpr uint32_t kObjectFileRefIid = 0xeb54e473;
constexpr uint32_t kLotEditorRecordType = 0x45585069;
constexpr uint32_t kMaterialDefType = 0x49596978;
constexpr uint32_t kMaterialDefIid = 0x49596972;
constexpr uint32_t kTextureType = 0x1c4a276c;
constexpr uint32_t kOutfitDataClsid = 0xac598eac;
constexpr uint32_t kOutfitDataIid = 0xac598ea8;
constexpr uint32_t kPersonModelClassId = 0xfa1c39f7;
constexpr uint32_t kPersonModelComponentIid = 0x1a34f3f4;
constexpr uint32_t kPersonIid = 0x5a69d3d5;
constexpr uint32_t kMultiTileTrackerIid = 0x5a6216f6;
constexpr uint32_t kBusinessPersistContextId = 0xd0590041;
constexpr uint32_t kBusinessRecordType = 0x104f6a6e;
constexpr uint32_t kBusinessRecordIid = 0x104f6a72;
constexpr uint32_t kSettingsServiceId = 0x0ac1887e;
constexpr uint32_t kSettingsIid = 0x4bb0d269;
constexpr uint32_t kExemptResetDataId = 0xf37e5ae0u;
constexpr int32_t kLoadSuccessState = 0x23;
constexpr uint32_t kReplyFailedFlag = 0x4000;
constexpr uint16_t kLotTextTableId = 0xdf;
constexpr uint16_t kLotTextIdA = 0x10;
constexpr uint16_t kLotTextIdB = 0x11;
constexpr uint32_t kLotTextGroup = 0x7f3a262a;
constexpr uint32_t kCommunityTuningGuid = 0x0cca243b;
constexpr uint32_t kCommunityTuningInstance = 0x101b;
constexpr uint32_t kCommunityBaseIndex = 7;
constexpr uint32_t kCommunityScaleIndex = 8;

struct LoadLotTransitionInfo {
    uint8_t mActive = 0;         // +0x00
    uint8_t mIsVisit = 0;        // +0x01
    int32_t mHomeNeighborhood = 0; // +0x04: the number of the neighbourhood the family comes from; not read here
    int32_t mFamilyLotId = 0;    // +0x08
    int32_t mClockState = 0;     // +0x0c: the simulator's clock state there; not read here
    uint8_t mTransitionFlag = 0; // +0x10: the free will setting there
};
static_assert(sizeof(LoadLotTransitionInfo) == 0x14);
static_assert(offsetof(LoadLotTransitionInfo, mFamilyLotId) == 0x08);
static_assert(offsetof(LoadLotTransitionInfo, mTransitionFlag) == 0x10);

struct ObjectPtrVector {
    ifaces::cTSObject **begin;
    ifaces::cTSObject **end;
};

struct PersonPtrVector {
    ifaces::cITSPerson **begin;
    ifaces::cITSPerson **end;
};

struct ObjectListNode {
    ObjectListNode *next;
    ObjectListNode *prev;
    ifaces::cTSObject *value;
};

// Virtual-base person model component (class 0xfa1c39f7, iid 0x1a34f3f4): cIGZUnknown is a virtual base so Release()
// dispatches through the vbtable at +4, matching 0xc43eb8.
// Slots 0-7 (Pad0-Pad7) are unidentified. Iid 0x1a34f3f4 is also referenced in src/sg/cPerson.h and
// src/sg/cObjectPrimitives.h.
class cIPersonModelComponent : public virtual cIGZUnknown {
public:
    virtual void Pad0() = 0;
    virtual void Pad1() = 0;
    virtual void Pad2() = 0;
    virtual void Pad3() = 0;
    virtual void Pad4() = 0;
    virtual void Pad5() = 0;
    virtual void Pad6() = 0;
    virtual void Pad7() = 0;
    virtual void ApplyAgeAndOutfit(int32_t age, uint32_t flag1, uint32_t outfitPacked, uint32_t arg3,
                                   uint32_t flag2) = 0; // slot 8 (+0x20)
};

using KeyVector = std::vector<Key16, GZServiceAllocator<Key16>>;
using Uint32Vector = std::vector<uint32_t, GZServiceAllocator<uint32_t>>;
using ServiceString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;

ifaces::cITSPersistSystem *PersistSystem()
{
    return CachedService<ifaces::cITSPersistSystem, ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>();
}

ifaces::cITSCASSystem *CachedCASSystem()
{
    return CachedService<ifaces::cITSCASSystem, ts2_rva_10cc8ec, 0x4cf22ab5, 0x2cf22a9b>();
}

ifaces::cIMaterialManager *CachedMaterialManager()
{
    return static_cast<ifaces::cIMaterialManager *>(GetCachedMaterialManager());
}

void FlushNeighborhoodRollbackSegments(void *subInfo, void *hoodInfo)
{
    cTSGameStateController::FlushSegments(static_cast<cITSLotInfo *>(subInfo),
                                          static_cast<cITSNeighborhoodInfo *>(hoodInfo));
}

cIGZUnknown *AsUnknown(void *p) { return static_cast<cIGZUnknown *>(p); }

cITSBaseLotInfo *GetBaseInfo(cITSLotInfo *lotInfo)
{
    return static_cast<cITSBaseLotInfo *>(lotInfo->GetBaseLotInfo());
}

void SetSettingsBool(ifaces::cIGZPropertySetString *settings, const char *name, bool value)
{
    ServiceString key(name);
    gz::AnyBoolean any(value ? 1u : 0u);
    settings->SetProperty(&key, &any);
}

} // namespace

cTSLoadLotController::cTSLoadLotController()
{
    mMessageIds.insert(kMsgLoadLot);
    mMessageIds.insert(kMsgLoadLotStep);
}

cTSLoadLotController::~cTSLoadLotController() noexcept = default;

bool cTSLoadLotController::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kMessageTarget2Iid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSLoadLotController::AddRef() { return ++mRefCount; }

uint32_t cTSLoadLotController::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) {
        delete this;
        return 0;
    }
    return refs;
}

bool cTSLoadLotController::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSLoadLotController::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mDeferredRefs.clear();
    mPersonAgeMap.clear();
    mFamilyManager = nullptr;
    mNeighborhood = nullptr;
    mSimulator = nullptr;
    mObjectTable = nullptr;
    mObjectDefTable = nullptr;
    mLot = nullptr;
    mGameStateController = nullptr;
    mPersistSystem = nullptr;
    mWorldDB = nullptr;
    mSingletonB = nullptr;
    mFamily = nullptr;
    mLotFileRef = nullptr;
    mNeighborManager = nullptr;
    mReplyMessage = nullptr;
    return true;
}

bool cTSLoadLotController::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> stdMsg;
    if (!AsUnknown(message)->QueryInterface(kMessage2StandardIid, stdMsg.AsPPVoid())) return false;

    const uint32_t type = stdMsg->GetType();
    if (type == kMsgLoadLot) {
        cRZAutoRefCount<cRZMessage2Standard> notify(new cRZMessage2Standard);
        notify->SetType(kMsgLoadLotStarting);
        notify->SetData1(0);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(notify.Get());

        if (stdMsg->HasIGZUnknown() && stdMsg->HasData1() && stdMsg->HasData2() && stdMsg->HasData3() &&
            stdMsg->HasData4()) {
            const uint32_t loadFlags = stdMsg->GetData1();
            const int32_t familyId = static_cast<int32_t>(stdMsg->GetData2());
            const uint32_t loadMode = stdMsg->GetData3();
            // The sender transfers an owned reference via Void4: cRZAutoRefCount takes its own count on construction,
            // and the explicit Release() consumes the caller's transferred count (0xc42cde).
            // ORIGINAL-BUG: 0xc42cde dereferences GetVoid4() without a null check.
            cRZAutoRefCount<cIGZUnknown> replyMsg(AsUnknown(stdMsg->GetVoid4()));
            replyMsg->Release();

            // ORIGINAL-BUG: 0xc42d0a dereferences GetIGZUnknown() without a null check.
            cRZAutoRefCount<cIGZUnknown> lotInfo;
            stdMsg->GetIGZUnknown()->QueryInterface(kLotInfoIid, lotInfo.AsPPVoid());
            StartLoadLot(loadFlags, lotInfo.Get(), familyId, loadMode, replyMsg.Get());
        }
        return true;
    }
    if (type == kMsgLoadLotStep) {
        Step();
        return true;
    }
    return false;
}

void cTSLoadLotController::Step()
{
    const bool keepStepping = StepStateMachine();
    if (keepStepping) {
        cRZAutoRefCount<cRZMessage2Standard> stepMsg(new cRZMessage2Standard);
        stepMsg->SetType(kMsgLoadLotStep);
        // ORIGINAL-BUG: 0xc429f6 dereferences mGameStateController without a null check.
        auto *controller = As<ifaces::cITSGameStateController>(mGameStateController.Get());
        if (controller->ShouldDeferLoadStep()) {
            cRZAutoRefCount<cRZMessage2Standard> wrapMsg(new cRZMessage2Standard);
            wrapMsg->SetType(kMsgDeferLoadStep);
            wrapMsg->SetIGZUnknown(stepMsg.Get());
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(wrapMsg.Get());
        } else {
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(stepMsg.Get(), false);
        }
        return;
    }

    if (mReplyMessage) {
        auto *reply = static_cast<cIGZMessage2Standard *>(mReplyMessage.Get());
        reply->SetData2(mState == kLoadSuccessState ? 1u : 0u);
        if (mLoadFailed) {
            reply->SetData1(reply->GetData1() | kReplyFailedFlag);
            reply->SetData3(1u);
        } else {
            reply->SetData3(0u);
        }
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(reply, false);
        mReplyMessage = nullptr;
    }

    mDeferredRefs.clear();
    mPersonAgeMap.clear();
    mLotInfo = nullptr;
    mFamily = nullptr;
    mLotFileRef = nullptr;
    mSingletonB = nullptr;
    mWorldDB = nullptr;
    mPersistSystem = nullptr;
    mGameStateController = nullptr;
    mLot = nullptr;
    mObjectDefTable = nullptr;
    mObjectTable = nullptr;
    mSimulator = nullptr;
    mNeighborhood = nullptr;
    mFamilyManager = nullptr;
}

void cTSLoadLotController::StartLoadLot(uint32_t loadFlags, cIGZUnknown *lotInfo, int32_t familyId, uint32_t loadMode,
                                        cIGZUnknown *replyMessage)
{
    cITSGlobals *globals = TSGlobals();
    mFamilyManager = AsUnknown(globals->GetFamilyManager());
    mNeighborhood = AsUnknown(globals->GetNeighborhood());
    mNeighborManager = AsUnknown(globals->GetNeighborManager());
    mSimulator = AsUnknown(globals->GetSimulator());
    mObjectTable = AsUnknown(globals->GetObjectTable());
    mObjectDefTable = AsUnknown(globals->GetObjectDefTable());
    mLot = AsUnknown(globals->GetLot());
    mGameStateController = AsUnknown(GetGameStateController());
    mPersistSystem = AsUnknown(PersistSystem());
    mWorldDB = AsUnknown(worldsvc::GetWorldDB());
    mSingletonB = AsUnknown(GetCachedSingletonB());

    mLoadFlags = loadFlags;
    mLoadFailed = false;
    mState = 0;
    mLotInfo = lotInfo;
    mFamilyId = familyId;
    mHasFamily = (familyId > 0 || familyId == -2);
    mReplyMessage = replyMessage;
    mFamilyAlreadyOnLot = false;
    mHasLotEditorRecords = false;
    mHasLotEditorRecordInst2 = false;
    mIsSubLotVisit = false;
    mLoadMode = loadMode;

    cRZAutoRefCount<cRZMessage2Standard> beginMsg(new cRZMessage2Standard);
    beginMsg->SetType(kMsgLoadLotBegin);
    beginMsg->SetData1(mHasFamily ? 1u : 0u);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(beginMsg.Get(), false);

    cRZAutoRefCount<cRZMessage2Standard> stepMsg(new cRZMessage2Standard);
    stepMsg->SetType(kMsgLoadLotStep);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(stepMsg.Get(), false);
}

void cTSLoadLotController::InitSimulatorGlobals()
{
    // ORIGINAL-BUG: crashes if mSimulator is null, unchecked (0xc44a07)
    auto *sim = As<ifaces::cTSSimulator>(mSimulator.Get());
    // ORIGINAL-BUG: crashes if mLotInfo is null, unchecked (0xc44a23)
    auto *lotInfo = As<cITSLotInfo>(mLotInfo.Get());

    const uint32_t optMask = appinit::GetOptionMask();
    sim->SetGlobal(0x14, static_cast<int32_t>(optMask));
    sim->SetGlobal(0x3a, static_cast<int32_t>(optMask >> 16));
    sim->SetGlobal(10, lotInfo->GetLotNumber());
    sim->SetGlobal(0x29, static_cast<int32_t>(lotInfo->GetLotType()));
    sim->SetGlobal(0x3b, static_cast<int32_t>(GetBaseInfo(lotInfo)->GetFlags() & 0x7000u));

    if (mGameStateController) {
        auto *gsc = As<ifaces::cITSGameStateController>(mGameStateController.Get());
        if (gsc->GetNeighborhoodInfo()) {
            sim->SetGlobal(0x28, gsc->GetNeighborhoodInfo()->GetNumber());
            sim->SetGlobal(0x36, static_cast<int32_t>(gsc->GetNeighborhoodInfo()->GetKind()));
        }
        if (gsc->GetSecondaryNeighborhoodInfo()) {
            sim->SetGlobal(0x2b, gsc->GetSecondaryNeighborhoodInfo()->GetNumber());
        }
    }
}

void cTSLoadLotController::ResetLotObjects()
{
    auto *lotInfo = As<cITSLotInfo>(mLotInfo.Get());
    if (!GetBaseInfo(lotInfo)->HasFlags(8)) return;

    cRZAutoRefCount<cRZMessage2Standard> msg(new cRZMessage2Standard);
    msg->SetType(0xdd);
    static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);

    cITSGlobals *globals = TSGlobals();
    auto *gsc = As<ifaces::cITSGameStateController>(mGameStateController.Get());
    bool deleteAll = true;
    const uint32_t lotType = lotInfo->GetLotType();
    // ORIGINAL-BUG: lot type 0 crashes if there is no neighborhood info, unchecked (0xc42724)
    if (lotType == 0) {
        deleteAll = (gsc->GetNeighborhoodInfo()->GetKind() != 2);
    } else if (lotType == 2) {
        deleteAll = false;
    } else if (lotType == 3) {
        deleteAll = false;
        if (globals->GetNeighborhood()) {
            As<ifaces::cITSNeighborhood>(globals->GetNeighborhood())->RemoveLotReferences(lotInfo->GetLotNumber());
        }
        GetBaseInfo(lotInfo)->SetLotType(0);
    }

    Key16 bizKey{{kBusinessRecordType, lotInfo->AsPersistResource()->GetGroup(),
                  static_cast<uint32_t>(lotInfo->GetLotNumber()), 0}};
    // ORIGINAL-BUG: crashes if the business persist context is missing, unchecked (0xc42767)
    gsc->GetPersistContext(kBusinessPersistContextId)->DeleteResource(&bizKey);

    ifaces::GscObjectTable *objTable = globals->GetObjectTable();
    if (!objTable) return;
    auto *sim = As<ifaces::cTSSimulator>(GetCachedSimulator());
    if (!sim) return;

    cRZAutoRefCount<cIGZUnknown> personQi;
    auto *listHeadPtr = static_cast<ObjectListNode **>(objTable->GetObjectList());
    ObjectListNode *sentinel = *listHeadPtr;
    for (ObjectListNode *node = sentinel->next; node != sentinel; node = node->next) {
        ifaces::cTSObject *obj = node->value;
        bool hasAttrBit = false;
        if (ifaces::AttributeTable *attrTbl = obj->GetAttributeTable()) {
            hasAttrBit = (attrTbl->GetFlags(0x2a) & 1u) != 0;
        }
        // The original reads attribute 0x3b twice, once for each comparison below (0xc427eb-0xc427fe).
        const int16_t attr3bFirstRead = static_cast<int16_t>(obj->GetAttribute(0x3b));
        const int16_t attr3bSecondRead = static_cast<int16_t>(obj->GetAttribute(0x3b));
        personQi = nullptr;
        const bool isPerson = (obj->QueryInterface(kPersonIid, personQi.AsPPVoid()) != 0);
        const bool isSpecial = (attr3bFirstRead == 0x67 || attr3bSecondRead == 199 || isPerson);

        if (obj->GetLinkedObject() && !isSpecial) continue;
        if (!obj->ShouldDeleteOnLotReset() && !hasAttrBit && !isSpecial) continue;
        if (obj->GetObjectInfo()->GetDataId() == kExemptResetDataId) continue;

        if (obj->ForwardsPrimitives()) {
            cRZAutoRefCount<cIGZUnknown> tracker;
            obj->QueryInterface(kMultiTileTrackerIid, tracker.AsPPVoid());
            if (tracker && As<ifaces::ObjectTracker>(tracker.Get())->GetHost()->GetMainObject() != obj) continue;
        }

        if (deleteAll || hasAttrBit || isSpecial) {
            objTable->DeleteObjectDeferred(obj->GetObjectId(), 1);
        }
    }

    objTable->FlushPendingDeletes();
    objTable->SetObjectsLoaded(1);
    sim->ResetSimulationState();
    if (auto *svcB = As<ifaces::SimServiceB>(GetCachedSingletonB())) {
        svcB->ClearState();
    }
}

bool cTSLoadLotController::StepStateMachine()
{
    cRZAutoRefCount<cRZMessage2Standard> msg(new cRZMessage2Standard);

    auto *lotInfo = As<cITSLotInfo>(mLotInfo.Get());
    auto *familyMgr = As<ifaces::cITSFamilyManager>(mFamilyManager.Get());
    auto *hood = As<ifaces::cITSNeighborhood>(mNeighborhood.Get());
    auto *sim = As<ifaces::cTSSimulator>(mSimulator.Get());
    auto *objTable = As<ifaces::GscObjectTable>(mObjectTable.Get());
    auto *lot = As<cITSLot>(mLot.Get());
    auto *gsc = As<ifaces::cITSGameStateController>(mGameStateController.Get());
    auto *persist = As<ifaces::cITSPersistSystem>(mPersistSystem.Get());
    auto *worldDB = As<nTSWorld::cIWorldDB>(mWorldDB.Get());
    auto *svcB = As<ifaces::SimServiceB>(mSingletonB.Get());
    auto *nbrMgr = As<ifaces::cITSNeighborManager>(mNeighborManager.Get());

    switch (mState) {
    case 0: {
        // ORIGINAL-BUG: crashes if mFamilyManager is null, unchecked (0xc42df7)
        familyMgr->UpdateFamilies();
        if (!mHasFamily) {
            mState = 1;
            return true;
        }
        if (familyMgr->GetFamilyByLot(lotInfo->GetLotNumber()) == nullptr) {
            if (!familyMgr->MoveFamilyToLot(mFamilyId, lotInfo->GetLotNumber())) {
                return false;
            }
        } else {
            mFamilyAlreadyOnLot = true;
        }
        GetBaseInfo(lotInfo)->MarkChanged(4);
        mState = 1;
        return true;
    }

    case 1: {
        msg->SetType(0xb2);
        msg->SetData1(static_cast<uint32_t>(lotInfo->GetLotNumber()));
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
        void *hoodInfo = gsc->GetNeighborhoodInfo();
        void *subInfo = gsc->GetNeighborhoodSubInfo();
        FlushNeighborhoodRollbackSegments(subInfo, hoodInfo);
        mState = 2;
        return true;
    }

    case 2: {
        cIGZCOM *com = GZCOM();
        mLotFileRef = nullptr;
        com->GetClassObject(kObjectFileRefClsid, kObjectFileRefIid, mLotFileRef.AsPPVoid());
        if (mLotFileRef) {
            As<cITSObjectFileRef>(mLotFileRef.Get())->BindFile(lotInfo->GetName(), 4);
        }
        mState = lotInfo->HasLotResources() ? 3 : 0xb;
        return true;
    }

    case 3: {
        persist->ReadResourceFromSegment(mSimulator.Get(), mLotFileRef.Get(), 1, 0);
        InitSimulatorGlobals();
        mState = 4;
        return true;
    }

    case 4: {
        cRZString empty;
        lot->SetName(empty);
        mState = 5;
        return true;
    }

    case 5: {
        persist->ReadResourceFromSegment(mLot.Get(), mLotFileRef.Get(), 1, 0);
        mState = 6;
        return true;
    }

    case 6: {
        svcB->LoadFromSegment(mLotFileRef.Get());
        sim->SetGlobal(9, 0);
        mState = 7;
        return true;
    }

    case 7: {
        worldDB->Load(mLotFileRef.Get(), lotInfo);
        msg->SetType(0xbb);
        msg->SetIGZUnknown(mLotFileRef.Get());
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
        mState = 8;
        return true;
    }

    case 8: {
        uint8_t done = 0;
        const bool ok = objTable->StepLoadObjects(mLotFileRef.Get(), &done);
        if (done != 0 || !ok) {
            mState = 9;
        }
        return true;
    }

    case 9: {
        KeyVector keys;
        const uint32_t group = As<cITSObjectFileRef>(mLotFileRef.Get())->GetGroup();
        const uint32_t count = persist->ListKeys(&keys, group, kLotEditorRecordType);
        mHasLotEditorRecords = (count != 0);
        for (Key16 &key : keys) {
            mHasLotEditorRecordInst2 = mHasLotEditorRecordInst2 || (key.w[2] == 2);
            persist->DeleteResource(&key);
        }
        mState = 10;
        return true;
    }

    case 10: {
        KeyVector keys;
        const uint32_t group = As<cITSObjectFileRef>(mLotFileRef.Get())->GetGroup();
        if (persist->ListKeys(&keys, group, kMaterialDefType) != 0) {
            for (Key16 &key : keys) {
                cRZAutoRefCount<cIGZUnknown> matDefRef;
                if (persist->GetResource(&key, kMaterialDefIid, matDefRef.AsPPVoid(), 0, 0) != 0) {
                    auto *matDef = As<ifaces::cIMaterialDefinition>(matDefRef.Get());
                    ifaces::cIMaterialManager *matMgr = CachedMaterialManager();
                    if (!matMgr->IsLoaded(matDef->GetMaterialName())) {
                        cRZString resolved;
                        nGZSceneGraph::ResolveResourceName(&resolved, matDef->GetMaterialName(), key.w[1], nullptr);
                        if (!matMgr->IsLoaded(const_cast<char *>(resolved.mString.c_str()))) {
                            const char *prop =
                                matDef->FindPropertyNoCase(const_cast<char *>("kRemoveFromSegmentWhenUnused"));
                            if (prop && _stricmp(prop, "true") == 0) {
                                cRZString txtrName(resolved.mString + "_txtr");
                                StringKeyParser::Result txtrKey{};
                                StringKeyParser::ParseKey(&txtrKey, txtrName.ToChar(), kTextureType, nullptr);
                                matDefRef = nullptr;
                                persist->DeleteResource(&key);
                                persist->DeleteResource(&txtrKey);
                            }
                        }
                    }
                }
            }
        }
        mState = 0x13;
        return true;
    }

    case 0xb: {
        sim->ResetForNewLot();
        InitSimulatorGlobals();
        mState = 0xc;
        return true;
    }

    case 0xc: {
        cITSBaseLotInfo *baseInfo = GetBaseInfo(lotInfo);
        baseInfo->GetSize(&mLotWidth, &mLotDepth);
        mLotWidth *= 10;
        mLotDepth *= 10;
        mLotRotation = 0;

        int32_t tplW = mLotWidth;
        int32_t tplD = mLotDepth;

        if ((mLoadFlags & 0x80u) == 0) {
            switch (baseInfo->GetRotation()) {
            case 0:
                mLotRotation = 0;
                break;
            case 1:
                mLotRotation = 1;
                tplW = mLotDepth;
                tplD = mLotWidth;
                break;
            case 2:
                mLotRotation = 2;
                break;
            case 3:
                mLotRotation = 3;
                tplW = mLotDepth;
                tplD = mLotWidth;
                break;
            default:
                break;
            }

            const char *prefix = nullptr;
            switch (GetBaseInfo(lotInfo)->GetLotType()) {
            case 1:
                prefix = baseInfo->HasFlags(0x80) ? "BeachCommunityLotTemplate" : "CommunityLotTemplate";
                break;
            case 2:
                prefix = "DormTemplate";
                break;
            case 3:
                prefix = "FraternityTemplate";
                break;
            case 6:
            case 7:
                prefix = "LotTemplate";
                break;
            case 10:
                prefix = "CommunityLotTemplate";
                break;
            case 0:
            default:
                prefix = baseInfo->HasFlags(0x80) ? "BeachLotTemplate" : "LotTemplate";
                break;
            }

            cRZString templateName;
            templateName.Sprintf("%s%dx%d", prefix, tplW, tplD);
            if (!mLotFileRef || As<cITSObjectFileRef>(mLotFileRef.Get())->BindFile(&templateName, 4) != 0) {
                return false;
            }
        }
        mState = 0xd;
        return true;
    }

    case 0xd: {
        worldDB->SetBounds(0, 0, mLotWidth - 1, mLotDepth - 1);
        cRZString empty;
        lot->SetName(empty);
        mState = 0xe;
        return true;
    }

    case 0xe: {
        svcB->ResetForNewLot();
        sim->SetGlobal(9, 0);
        mState = 0xf;
        return true;
    }

    case 0xf: {
        worldDB->Create(lotInfo->GetLotNumber(), mLotFileRef.Get(), static_cast<uint32_t>(mLotRotation));
        msg->SetType(0xbd);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
        mState = 0x10;
        return true;
    }

    case 0x10: {
        uint8_t done = 0;
        const bool ok = objTable->StepLoadObjects(mLotFileRef.Get(), &done);
        if (done != 0 || !ok) {
            mState = 0x12;
        }
        return true;
    }

    case 0x11: {
        worldDB->PlaceLotEdgeObjects(static_cast<uint32_t>(lotInfo->GetLotNumber()));
        mState = 0x13;
        return true;
    }

    case 0x12: {
        auto *objs = static_cast<ObjectPtrVector *>(objTable->GetAllObjectsVector());
        const int32_t count = static_cast<int32_t>(objs->end - objs->begin);
        const float maxX = worldDB->GetMaxXF();
        const float maxY = worldDB->GetMaxYF();
        const float boundX = (mLotRotation == 0 || mLotRotation == 2) ? maxX : maxY;
        const float boundY = (mLotRotation == 0 || mLotRotation == 2) ? maxY : maxX;

        for (int32_t i = 0; i < count; ++i) {
            ifaces::cTSObject *obj = objs->begin[i];
            if (!obj) continue;
            float pos[3]{};
            obj->GetDefinitionKey(pos);
            if (pos[0] == -1.0f && pos[1] == -1.0f) continue;

            const int32_t facing = obj->GetFacingNotch();
            const int32_t level = static_cast<int32_t>(obj->GetCategory());
            float newPos[3] = {-1.0f, -1.0f, 0.0f};
            int32_t newFacing = facing;

            if (mLotRotation == 0) {
                newPos[0] = pos[0];
                newPos[1] = pos[1];
                newFacing = facing;
            } else if (mLotRotation == 1) {
                newPos[0] = pos[1];
                newPos[1] = boundX - pos[0];
                newFacing = (facing + 6) % 8;
            } else if (mLotRotation == 2) {
                newPos[0] = boundX - pos[0];
                newPos[1] = boundY - pos[1];
                newFacing = (facing + 4) % 8;
            } else if (mLotRotation == 3) {
                newPos[0] = boundY - pos[1];
                newPos[1] = pos[0];
                newFacing = (facing + 2) % 8;
            }
            newPos[2] = pos[2];

            obj->SetPosition(newPos, 0, 1);
            obj->SetFacing(&newFacing, 1);
            const nTSWorld::WorldTile tile{static_cast<int32_t>(newPos[0]), static_cast<int32_t>(newPos[1]), level};
            worldDB->SetByteTile(1, &tile);
        }
        mState = 0x11;
        return true;
    }

    case 0x13: {
        msg->SetType(0xad);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
        mState = 0x14;
        return true;
    }

    case 0x14: {
        msg->SetType(0x94);
        msg->SetData1(0);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
        mState = 0x15;
        return true;
    }

    case 0x15: {
        sim->SetPaused(0);
        mState = 0x16;
        return true;
    }

    case 0x16: {
        sim->SetClockState(sim->GetClockState());
        mState = 0x17;
        return true;
    }

    case 0x17: {
        cRZAutoRefCount<cIGZUnknown> weatherInfoRef;
        lotInfo->GetOrCreateExtraInfo(weatherInfoRef.AsPPVoid(), 1);
        auto *weatherInfo = As<ifaces::cITSWeatherInfo>(weatherInfoRef.Get());
        if (lotsave::IsUnoccupiedUnownedLot(As<cITSLotInfo>(mLotInfo.Get()))) {
            weatherInfo->SetSeason(1, 1);
        }

        if ((appinit::HasOptionBits(0x80) & 0xffu) == 0) {
            weatherInfo->SetWeatherField30(0, 1);
            weatherInfo->SetWeatherField32(0, 1);
            weatherInfo->SetWeatherField26(0, 1);
        } else if ((appinit::HasOptionBits(0x10000) & 0xffu) != 0 && GetBaseInfo(lotInfo)->GetLotType() == 10 &&
                   hood->GetInfo()->HasFlags(4)) {
            cRZString lotName(*GetBaseInfo(lotInfo)->GetName());
            cRZString targetA;
            {
                cTSString tsA;
                tsA.Construct(kLotTextTableId, kLotTextIdA, kLotTextGroup, cTSString::kStringTableType);
                targetA.Sprintf(tsA.mString.mString.c_str());
                tsA.Destruct();
            }
            cRZString targetB;
            {
                cTSString tsB;
                tsB.Construct(kLotTextTableId, kLotTextIdB, kLotTextGroup, cTSString::kStringTableType);
                targetB.Sprintf(tsB.mString.mString.c_str());
                tsB.Destruct();
            }

            if (targetA.CompareTo(lotName, true) == 0) {
                weatherInfo->SetWeatherField30(2, 1);
                weatherInfo->SetWeatherField32(2, 1);
                weatherInfo->SetWeatherField26(2, 1);
                weatherInfo->SetWeatherField28(3, 1);
                weatherInfo->SetWeatherField36(1, 1);
                weatherInfo->SetSeason(2, 1);
                ifaces::cITSNeighborhoodInfo *seasonCtrl = gsc->GetSeasonController();
                seasonCtrl->SetSlotValue(2, 0);
                seasonCtrl->SetSlotValue(2, 1);
                seasonCtrl->SetSlotValue(2, 2);
                seasonCtrl->SetSlotValue(2, 3);
            } else if (targetB.CompareTo(lotName, true) == 0) {
                weatherInfo->SetWeatherField30(0, 1);
                weatherInfo->SetWeatherField32(0, 1);
                weatherInfo->SetWeatherField26(0, 1);
                weatherInfo->SetWeatherField28(0, 1);
                weatherInfo->SetWeatherField36(0, 1);
                weatherInfo->SetSeason(0, 1);
                ifaces::cITSNeighborhoodInfo *seasonCtrl = gsc->GetSeasonController();
                seasonCtrl->SetSlotValue(0, 0);
                seasonCtrl->SetSlotValue(0, 1);
                seasonCtrl->SetSlotValue(0, 2);
                seasonCtrl->SetSlotValue(0, 3);
            }
        }

        TSGlobals()->SetWeatherInfo(weatherInfoRef.Get());
        if (auto *sg = As<ifaces::cITSSGSystem>(nTSSG::GetCachedSgSystem())) {
            if (ifaces::cITSSGWeatherTarget *target = sg->GetWeatherTarget()) {
                target->RefreshWeather();
            }
        }
        mState = 0x18;
        return true;
    }

    case 0x18: {
        LoadLotTransitionInfo transInfo{};
        gsc->GetLotTransitionInfo(&transInfo);
        if (transInfo.mActive != 0) {
            mLoadMode = 1;
            mIsSubLotVisit = (transInfo.mIsVisit != 0 && GetBaseInfo(lotInfo)->HasFlags(0x40));
        }
        sim->SetGlobal(0x2c, static_cast<int32_t>(static_cast<uint16_t>(mLoadMode)));
        msg->SetType(0xb3);
        msg->SetData1(static_cast<uint32_t>(lotInfo->GetLotNumber()));
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(msg.Get());
        mState = 0x19;
        return true;
    }

    case 0x19: {
        mDeferredRefs.reserve(0x10);
        auto *svcC = As<ifaces::SimServiceC>(GetCachedSingletonC());
        auto *persons = static_cast<PersonPtrVector *>(objTable->GetPersonsVector());
        for (ifaces::cITSPerson **it = persons->begin; it != persons->end; ++it) {
            ifaces::cITSPerson *person = *it;
            const int16_t isVisitor = static_cast<int16_t>(person->GetPersonData(0x20, 1));
            const uint16_t objId = person->GetSimObject()->GetObjectId();
            mPersonAgeMap[objId] = svcC->MapAgeStage(static_cast<int16_t>(person->GetPersonData(0x3a, 1)));
            if (isVisitor == 0) {
                mDeferredRefs.push_back(cRZAutoRefCount<cIGZUnknown>(AsUnknown(person)));
            }
        }
        mState = 0x1a;
        return true;
    }

    case 0x1a: {
        if (!gsc->IsBuildModeOnly()) {
            LoadLotTransitionInfo transInfo{};
            gsc->GetLotTransitionInfo(&transInfo);
            ifaces::cITSFamily *resolvedFamily = nullptr;
            if (transInfo.mIsVisit != 0) {
                resolvedFamily = familyMgr->GetFamilyByLot(transInfo.mFamilyLotId);
            } else if (lotInfo->GetLotType() == 5) {
                resolvedFamily = familyMgr->GetApartmentFamilyByLot(lotInfo->GetLotNumber());
            } else {
                resolvedFamily = familyMgr->GetFamilyByLot(lotInfo->GetLotNumber());
            }
            mFamily = AsUnknown(resolvedFamily);
            if (mFamily) {
                auto *family = As<ifaces::cITSFamily>(mFamily.Get());
                {
                    RefVector groupObjs;
                    family->CollectObjectsOfGroup1(&groupObjs);
                    cRZAutoRefCount<cIGZUnknown> outfitData;
                    GZCOM()->GetClassObject(kOutfitDataClsid, kOutfitDataIid, outfitData.AsPPVoid());
                }

                const int32_t memberCount = static_cast<int32_t>(family->CountMembers(3));
                for (int32_t i = 0; i < memberCount; ++i) {
                    const uint32_t simId = family->GetMemberId(i);
                    if (CachedCASSystem()->HasPendingOutfitUpdate(simId, 1)) {
                        family->ImportLotIntoGroup1(simId);
                        auto *person = As<ifaces::cITSPerson>(objTable->FindObjectByHandle(simId));
                        if (person) {
                            cRZAutoRefCount<cIPersonModelComponent> comp;
                            if (person->GetSimObject()->FindModelInterface(kPersonModelClassId,
                                                                           kPersonModelComponentIid,
                                                                           comp.AsPPVoid()) != 0) {
                                const int32_t age = static_cast<int16_t>(person->GetPersonData(8, 1));
                                const uint16_t low = person->GetPersonData(0x77, 1);
                                const uint16_t high = person->GetPersonData(0x78, 1);
                                const uint32_t packed =
                                    (static_cast<uint32_t>(high) << 16) | static_cast<uint32_t>(low);
                                comp->ApplyAgeAndOutfit(age, 1, packed, 0, 1);
                            }
                        }
                    }
                }
                mState = 0x1b;
                return true;
            }
        }
        mFamily = AsUnknown(familyMgr->GetFamily(0));
        mState = 0x1b;
        return true;
    }

    case 0x1b: {
        auto *family = As<ifaces::cITSFamily>(mFamily.Get());
        // ORIGINAL-BUG: crashes if state 0x1a left mFamily null, unchecked (0xc43ee8)
        mFamilyNeedsMoveIn = family->NeedsMoveIn();
        if (mHasFamily && !mFamilyAlreadyOnLot) {
            int32_t lotValue = 0;
            uint8_t flagA = 0;
            uint8_t flagB = 0;
            hood->GetLotValue(lotInfo->GetLotNumber(), &lotValue, &flagA, &flagB, 1);
            if (lotInfo->GetLotType() != 2 && lotInfo->GetLotType() != 8 && lotInfo->GetLotType() != 9) {
                family->SetFunds(family->GetFunds() - lotValue);
            }
        }

        sim->SetGlobal(9, static_cast<int32_t>(family->GetFamilyId()));
        int32_t funds = 0;
        if (family->GetFamilyId() != 0) {
            funds = family->GetFunds();
        } else {
            const int32_t transLotId = gsc->GetTransitionFamilyLotId();
            if (transLotId != 0) {
                if (ifaces::cITSFamily *transFamily = familyMgr->GetFamilyByLot(transLotId)) {
                    funds = transFamily->GetFunds();
                }
            }
        }
        sim->SetActiveFamilyFunds(funds);
        mState = 0x1c;
        return true;
    }

    case 0x1c: {
        ResetLotObjects();
        mState = 0x1e;
        return true;
    }

    case 0x1d: {
        if (mHasLotEditorRecords) {
            const uint8_t isInst2 = mHasLotEditorRecordInst2 ? 1u : 0u;
            objTable->RefreshEditorObjectsA(0, isInst2, 0, 0, 0);
            objTable->RefreshEditorObjectsB(0, isInst2, 0, 0, 0);
        }
        mState = 0x1f;
        return true;
    }

    case 0x1e: {
        objTable->RunPostLoadPass(0xd8);
        mState = 0x1d;
        return true;
    }

    case 0x1f: {
        auto *family = As<ifaces::cITSFamily>(mFamily.Get());
        // ORIGINAL-BUG: crashes if mFamily is null, unchecked (0xc44075)
        if (family->GetFamilyId() != 0) {
            if ((mFamilyNeedsMoveIn && !mFamilyAlreadyOnLot) || GetBaseInfo(lotInfo)->HasFlags(4)) {
                hood->RunLotResetCommands(mFamily.Get(), mSimulator.Get(), mObjectTable.Get());
            }
        }
        mState = 0x20;
        return true;
    }

    case 0x20: {
        // ORIGINAL-BUG: crashes if mNeighborhood is null, unchecked (0xc440d0)
        hood->RefreshLotFlags();
        mState = 0x21;
        return true;
    }

    case 0x21: {
        bool deletedAny = false;
        do {
            if (mIsSubLotVisit) break;
            auto *persons = static_cast<PersonPtrVector *>(objTable->GetPersonsVector());
            deletedAny = false;
            for (ifaces::cITSPerson **it = persons->begin; it != persons->end; ++it) {
                ifaces::cITSPerson *person = *it;
                if (!person->GetSimObject()->GetObjectInfo()->IsPersonObject()) continue;

                const int32_t neighborId = static_cast<int16_t>(person->GetPersonData(0x1f, 1));
                // ORIGINAL-BUG: crashes if mNeighborManager is null, unchecked (0xc44131)
                ifaces::cITSNeighbor *neighbor = nbrMgr->GetNeighbor(neighborId, 1);

                bool isResident = false;
                if (static_cast<int16_t>(person->GetPersonData(0x20, 1)) == 0 && neighbor && mFamily &&
                    static_cast<int32_t>(As<ifaces::cITSFamily>(mFamily.Get())->GetFamilyId()) ==
                        static_cast<int16_t>(neighbor->GetAttribute(0x3d))) {
                    isResident = true;
                } else if (person->IsAutonomyForced() != 0) {
                    isResident = true;
                }

                const bool inDeferred =
                    std::find_if(mDeferredRefs.begin(), mDeferredRefs.end(), [&](const cRZAutoRefCount<cIGZUnknown> &r) {
                        return r.Get() == AsUnknown(person);
                    }) != mDeferredRefs.end();
                if (inDeferred && !isResident && lotInfo->GetLotType() != 5) {
                    deletedAny = true;
                    objTable->DeleteObject(person->GetSimObject()->GetObjectId());
                    break;
                }

                const uint16_t famId = person->GetPersonData(0x3d, 1);
                if (famId == 0) {
                    if (static_cast<int16_t>(person->GetPersonData(0x43, 1)) != lotInfo->GetLotNumber()) {
                        deletedAny = true;
                        (void)GetCachedSingletonC(); // result unused; the call is kept for its side effect (0xc4435c)
                        objTable->DeleteObject(person->GetSimObject()->GetObjectId());
                        break;
                    }
                } else {
                    ifaces::cITSFamily *fam = familyMgr->GetFamily(static_cast<int16_t>(famId));
                    if (static_cast<int16_t>(famId) < 32000 && fam && fam->GetHomeLot() == 0) {
                        deletedAny = true;
                    }
                }

                auto *svcC = As<ifaces::SimServiceC>(GetCachedSingletonC());
                if (deletedAny) {
                    objTable->DeleteObject(person->GetSimObject()->GetObjectId());
                    break;
                }

                if (svcC && neighbor) {
                    uint32_t ageStage = svcC->MapAgeStage(static_cast<int16_t>(person->GetPersonData(0x3a, 1)));
                    const uint16_t objId = person->GetSimObject()->GetObjectId();
                    if (mPersonAgeMap.find(objId) != mPersonAgeMap.end()) {
                        // The original asks for the object id again and re-indexes the map (0xc442c6-0xc442e8).
                        ageStage = mPersonAgeMap[person->GetSimObject()->GetObjectId()];
                    }
                    const uint32_t nbrAgeStage = svcC->MapAgeStage(static_cast<int16_t>(neighbor->GetAttribute(0x3a)));
                    if (ageStage != nbrAgeStage ||
                        static_cast<int16_t>(person->GetPersonData(0xaf, 1)) !=
                            static_cast<int16_t>(neighbor->GetAttribute(0xaf))) {
                        deletedAny = true;
                        objTable->DeleteObject(person->GetSimObject()->GetObjectId());
                        break;
                    }
                }
            }
        } while (deletedAny);

        objTable->FlushPendingDeletes();
        mState = 0x25;
        return true;
    }

    case 0x22: {
        msg->SetType(0x9a);
        msg->SetData1(0);
        static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessagePost(msg.Get(), false);
        mLoadFailed = (mHasFamily || mHasLotEditorRecords || mFamilyAlreadyOnLot);

        // ORIGINAL-BUG: crashes if the business persist context is missing, unchecked (0xc44641)
        ifaces::cITSPersistContext *bizCtx = gsc->GetPersistContext(kBusinessPersistContextId);
        Key16 bizKey{kBusinessRecordType, lotInfo->AsPersistResource()->GetGroup(),
                     static_cast<uint32_t>(lotInfo->GetLotNumber()), 0};
        cRZAutoRefCount<cIGZUnknown> bizObj;
        bizCtx->GetResource(&bizKey, kBusinessRecordIid, bizObj.AsPPVoid());
        if (bizObj) {
            Uint32Vector neighborIds;
            nbrMgr->GetNeighborIds(&neighborIds, 0, 1);
            As<ifaces::cITSBusinessObject>(bizObj.Get())->SyncNeighborList(&neighborIds);
        }

        if (mLoadMode == 0) {
            sim->SetLotMode(0);
        } else {
            if (bizObj && !mIsSubLotVisit) {
                As<ifaces::cITSBusinessObject>(bizObj.Get())->OnLotLoaded();
            }
            cRZAutoRefCount<cRZMessage2Standard> modeMsg(new cRZMessage2Standard);
            modeMsg->SetType(0xcbccdece);
            modeMsg->SetData1(mLoadMode == 0 ? 1u : 0u);
            static_cast<cIGZMessageServer2 *>(GetCachedMessageServer())->MessageSend(modeMsg.Get());

            LoadLotTransitionInfo transInfo{};
            // ORIGINAL-BUG: crashes if mGameStateController is null, unchecked (0xc4478d)
            gsc->GetLotTransitionInfo(&transInfo);
            if (auto *svcC = As<ifaces::SimServiceC>(GetCachedSingletonC())) {
                if (mIsSubLotVisit) {
                    transInfo.mTransitionFlag = svcC->GetTransitionFlag();
                    gsc->SetLotTransitionInfo(&transInfo);
                } else {
                    svcC->SetTransitionFlag(transInfo.mTransitionFlag);
                }
            }
        }

        cRZAutoRefCount<cIGZUnknown> settingsRef;
        if (cIGZFrameWork *fw = RZFramework()) {
            fw->GetSystemService(kSettingsServiceId, kSettingsIid, settingsRef.AsPPVoid());
        }
        if (settingsRef) {
            auto *settings = As<ifaces::cIGZPropertySetString>(settingsRef.Get());
            const bool dormDisabled = (lotInfo->GetLotType() == 2 || lotInfo->GetLotType() == 5);
            SetSettingsBool(settings, "dormSpecificToolsDisabled", dormDisabled);
            SetSettingsBool(settings, "aptSubLotSpecificToolsDisabled", lotInfo->GetLotType() == 9);
            SetSettingsBool(settings, "aptBaseLotSpecificToolsDisabled", lotInfo->GetLotType() == 8);
        }

        mState = kLoadSuccessState;
        return false;
    }

    case 0x24: {
        if (GetBaseInfo(lotInfo)->GetLotType() == 1 || GetBaseInfo(lotInfo)->GetLotType() == 5) {
            int32_t curX = 0;
            int32_t curY = 0;
            lotInfo->GetOrigin(&curX, &curY);
            for (cITSLotInfo *other = As<cITSLotInfo>(hood->RewindLots()); other != nullptr;
                 other = As<cITSLotInfo>(hood->NextLot())) {
                Uint32Vector neighborIds;
                nbrMgr->GetNeighborIds(&neighborIds, 0, 1);
                for (uint32_t nbrId : neighborIds) {
                    ifaces::cITSNeighbor *neighbor = nbrMgr->GetNeighbor(static_cast<int32_t>(nbrId), 1);
                    if (!neighbor) continue;
                    ifaces::cITSFamily *otherFam = familyMgr->GetFamilyByLot(other->GetLotNumber());
                    if (!otherFam) continue;
                    if (otherFam->HasMemberId(neighbor->GetPersonDataId()) == 0) {
                        int32_t otherX = 0;
                        int32_t otherY = 0;
                        other->GetOrigin(&otherX, &otherY);
                        const float dist = lotsave::LotGridDistance(curX, curY, otherX, otherY);
                        neighbor->SetAttribute(0xe5, static_cast<uint16_t>(static_cast<int32_t>(100.0f / dist)));
                    }
                }
            }
        }
        mState = 0x22;
        return true;
    }

    case 0x25: {
        int32_t lotX = 0;
        int32_t lotY = 0;
        lotInfo->GetOrigin(&lotX, &lotY);
        int32_t baseClassVal = 0;
        if (GetBaseInfo(lotInfo)->GetLotType() == 1) {
            int16_t commBase = 0;
            int16_t commScale = 1;
            LookupObjectBconValue(kCommunityTuningGuid, kCommunityTuningInstance, kCommunityBaseIndex, &commBase);
            LookupObjectBconValue(kCommunityTuningGuid, kCommunityTuningInstance, kCommunityScaleIndex, &commScale);
            baseClassVal = static_cast<int32_t>(commScale) * static_cast<int32_t>(commBase);
        } else {
            baseClassVal = static_cast<int32_t>(GetBaseInfo(lotInfo)->GetLotClass());
        }

        const uint32_t adjusted = lotsave::AdjustLotClassValue(static_cast<uint32_t>(baseClassVal), lotX, lotY);
        const bool isComm = (GetBaseInfo(lotInfo)->GetLotType() == 1);
        GetBaseInfo(lotInfo)->SetLotClass(adjusted, isComm);
        lotsave::UpdateLotClassFlags(As<cITSLotInfo>(mLotInfo.Get()), GetBaseInfo(lotInfo)->GetLotClass());
        mState = 0x24;
        return true;
    }

    case 0x23:
    default:
        return true;
    }
}

// ---- adapters ----

using Adapters = cTSLoadLotControllerAdapters;

Adapters::Self *__fastcall Adapters::Construct(Self *self, void *)
{
    return ::new (self) Self();
}

void __fastcall Adapters::Destruct(Self *self, void *)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
}

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    [[msvc::forceinline_calls]] self->Self::~Self();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall Adapters::DoMessage(Self *self, void *, void *message)
{
    return self->Self::DoMessage(message);
}

bool __fastcall Adapters::Shutdown(Self *self, void *)
{
    return self->Self::Shutdown();
}

void __fastcall Adapters::Step(Self *self, void *)
{
    self->Self::Step();
}

void __fastcall Adapters::StartLoadLot(Self *self, void *, uint32_t loadFlags, cIGZUnknown *lotInfo, int32_t familyId,
                                       uint32_t loadMode, cIGZUnknown *replyMessage)
{
    self->Self::StartLoadLot(loadFlags, lotInfo, familyId, loadMode, replyMessage);
}

bool __fastcall Adapters::StepStateMachine(Self *self, void *)
{
    return self->Self::StepStateMachine();
}

void __fastcall Adapters::ResetLotObjects(Self *self, void *)
{
    self->Self::ResetLotObjects();
}

void __fastcall Adapters::InitSimulatorGlobals(Self *self, void *)
{
    self->Self::InitSimulatorGlobals();
}
