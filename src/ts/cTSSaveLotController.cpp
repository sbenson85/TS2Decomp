#include "ts/cTSSaveLotController.h"

#include "game/vtable.h" // As: views what the globals give as the hand-written interfaces
#include "gz/PadSlots.h"
#include "gz/cGZAny.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cGZPersistResourceManager.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistDBSegment.h"
#include "gz/cIGZSerializable.h"
#include "gz/cIGZString.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/GscObjectTable.h"
#include "ifaces/NbrKindInfo.h"
#include "ifaces/NbrOwnerInfo.h"
#include "ifaces/NbrPersonData.h"
#include "ifaces/cITSPersistSystem.h"
#include "ifaces/cIGZPropertySetString.h"
#include "ifaces/cTSObject.h"
#include "rz/GameAllocator.h"
#include "rz/RZMessageServer.h"
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSPersistContext.h"
#include "ts/cITSPersistDBRecord.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNHoodTerrain.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSObjectFileRef.h"
#include "ts/cTSPersistSystem.h"
#include "ts/cTSSaveGameInfo.h"
#include "ts/cTSSimulator.h"
#include "ts/cTSString.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cTSUIServiceManager.h" // AcquireSettingsService
#include "world/WorldLotQueries.h"
#include "world/WorldService.h"
#include "world/cWorldDB.h"

#include <map>
#include <new>
#include <string>
#include <vector>

// The dialog service (GetCachedSingletonB), as far as a lot save uses it. The names are read from the call sites
// (tentative).
class cITSSaveLotDialogsBase : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual bool CanSaveLot() = 0;                              // slot 5
    virtual bool IsDiscardingLot() = 0;                         // slot 6
    virtual void SetSavedLotFile(cITSObjectFileRef *file) = 0;  // slot 7
};
class cITSSaveLotDialogsState : public padslots::PadAfter<cITSSaveLotDialogsBase, 15> {
public:
    virtual int32_t GetState() = 0; // slot 23
};
class cITSSaveLotDialogsButtons : public padslots::PadAfter<cITSSaveLotDialogsState, 21> {
public:
    virtual void *GetButtonSet(uint32_t buttons, uint32_t iid, uint32_t flags) = 0; // slot 45
};
class cITSPendingPreview : public padslots::PadAfter<cIGZUnknown, 4> {
public:
    virtual void Finish() = 0; // slot 7
};
class cITSSaveLotDialogsPreview : public padslots::PadAfter<cITSSaveLotDialogsButtons, 1> {
public:
    virtual cITSPendingPreview *GetPendingPreview() = 0; // slot 47
};
class cITSSaveLotDialogs : public padslots::PadAfter<cITSSaveLotDialogsPreview, 34> {
public:
    virtual uint32_t Ask(const cIGZString *text, void *buttons) = 0; // slot 82: the control the player picked
};

namespace {

constexpr uint32_t kUnknownIid = 1;
constexpr uint32_t kMessage2StandardIid = 0x65297976;
constexpr uint32_t kObjectFileRefClsid = 0x0b54e37d;
constexpr uint32_t kSaveGameInfoClsid = 0xcdcbe0e3;
constexpr uint32_t kSaveGameInfoIid = 0xcdcbe0dd;
constexpr uint32_t kLotPersistContextId = 0x5058ffb2;
constexpr uint32_t kBusinessRecordType = 0x6c589723;
constexpr uint32_t kRecordIid = 0x3b2271c0;
constexpr uint32_t kTuningGuid = 0x0cca243b;
constexpr uint32_t kTuningTable = 0x101b;
constexpr uint32_t kModeLot = 0x0bea28c2;
constexpr uint32_t kModeLotB = 0xcc181346;
constexpr uint32_t kModeLotC = 0x2c1805b0;
constexpr uint32_t kMsgSaveStarted = 0xcbccdece;
constexpr uint32_t kMsgSaveChoice = 0x8e0e5752;
constexpr uint32_t kMsgSaveSimulator = 0xcd94c8ee;
constexpr uint32_t kMsgSaveTemplate = 0xdc;
constexpr uint32_t kMsgSaveWorld = 0xbc;
constexpr uint32_t kMsgSaveEnd = 0xbf;
constexpr uint32_t kMsgSaveEndUnchanged = 0xbe;
constexpr uint32_t kReplyTypeEvict = 0xf442da0f;
constexpr uint32_t kStartMessageSaveStarted = 0x4f5e7fde;
// The dialog's answers (the control ids it returns).
constexpr uint32_t kChoiceCancel = 0x53018147;
constexpr uint32_t kChoiceSaveA = 0x5301814a;
constexpr uint32_t kChoiceSaveB = 0x5301814c;
constexpr uint32_t kSaveButtons = 0x01030001;
constexpr uint32_t kSaveButtonsWithoutEvict = 0x01030004;
constexpr uint32_t kButtonSetIid = 0x8c3512b2;
constexpr uint16_t kDialogTextTable = 0x99;
constexpr uint16_t kEvictTextId = 0x21;
constexpr uint16_t kSaveTextId = 5;
constexpr uint32_t kDialogTextGroup = 0x7fa7dc7c;
constexpr uint32_t kOutfitKeyType = 0xac598eac;
constexpr uint32_t kOutfitIid = 0xac598ea8;
constexpr uint32_t kSegmentTypeA = 0x2db5c0f4;
constexpr uint32_t kSegmentTypeB = 0x6e9c59cf;
constexpr uint32_t kScriptTerpIid = 0x6b2811a6;
constexpr int32_t kLuaGlobalsIndex = -10001;
constexpr int32_t kLuaNumber = 3;
constexpr int32_t kLuaTable = 5;
constexpr uint32_t kLotTypeResidential = 0;
constexpr uint32_t kLotTypeBusiness = 1;
constexpr uint32_t kLotTypeTemplate = 3;
constexpr uint32_t kLotTypeApartmentBase = 8;
constexpr uint32_t kLotTypeApartmentSubLot = 9;

// The simulator script parser (GetCachedSingletonC, then its slot 67) and the Lua state it gives.
class cITSScriptParserOwner : public padslots::PadAfter<cIGZUnknown, 64> {
public:
    virtual cIGZUnknown *GetScriptParser() = 0; // slot 67
};
class cITSScriptParserView : public padslots::PadAfter<cIGZUnknown, 11> {
public:
    virtual bool GetInterface(uint32_t iid, void **out) = 0; // slot 14
};
class cILuaGetTop : public padslots::PadAfter<cIGZUnknown, 11> {
public:
    virtual int32_t GetTop() = 0; // slot 14
};
class cILuaPop : public padslots::PadAfter<cILuaGetTop, 4> {
public:
    virtual void Pop(int32_t count) = 0; // slot 19
};
class cILuaType : public padslots::PadAfter<cILuaPop, 4> {
public:
    virtual int32_t Type(int32_t index) = 0; // slot 24
};
class cILuaToInteger : public padslots::PadAfter<cILuaType, 16> {
public:
    virtual int32_t ToInteger(int32_t index) = 0; // slot 41
};
class cILuaPushNil : public padslots::PadAfter<cILuaToInteger, 8> {
public:
    virtual void PushNil() = 0; // slot 50
};
class cILuaPushString : public padslots::PadAfter<cILuaPushNil, 2> {
public:
    virtual void PushString(const char *text) = 0; // slot 53
};
class cILuaGetTable : public padslots::PadAfter<cILuaPushString, 5> {
public:
    virtual void GetTable(int32_t index) = 0; // slot 59
};
class cILuaThreadView : public padslots::PadAfter<cILuaGetTable, 22> {
public:
    virtual int32_t Next(int32_t index) = 0; // slot 82
};
class cILuaHolderView : public cIGZUnknown {
public:
    virtual cILuaThreadView *GetMainThread() = 0; // slot 3
};

// GscObjectTable slot 5: writes the lot's objects into its package.
class cITSObjectTableSaver : public padslots::PadAfter<cIGZUnknown, 2> {
public:
    virtual void SaveObjects(cITSObjectFileRef *file) = 0; // slot 5
};

// The extra information of a lot, and the record of the current neighbourhood that takes it.
class cITSLotExtraSink : public padslots::PadAfter<cIGZUnknown, 13> {
public:
    virtual void AddLotExtraInfo(void *info, int32_t flag) = 0; // slot 16
};

// NbrPersonData slot 54's object and its slot 4.
class cITSPersonLink : public padslots::PadAfter<cIGZUnknown, 1> {
public:
    virtual void Update(ifaces::NbrOwnerInfo *owner, uint32_t value) = 0; // slot 4
};
class cITSPersonWithLink : public padslots::PadAfter<cIGZUnknown, 51> {
public:
    virtual cITSPersonLink *GetLink() = 0; // slot 54
};

struct ObjectListNode {
    ObjectListNode *mNext;
    ObjectListNode *mPrev;
    ifaces::cTSObject *mValue;
};

using ServiceString = std::basic_string<char, std::char_traits<char>, GZServiceAllocator<char>>;
using KeyVector = std::vector<cGZPersistResourceKey, GZServiceAllocator<cGZPersistResourceKey>>;

// The object table's generated interface has no reference counting, so the controller holds it as cIGZUnknown.
ifaces::GscObjectTable *Objects(cIGZUnknown *table)
{
    return static_cast<ifaces::GscObjectTable *>(static_cast<void *>(table));
}

cIGZMessageServer2 *MessageServer() { return static_cast<cIGZMessageServer2 *>(GetCachedMessageServer()); }

cITSPersistSystem *PersistSystem()
{
    return static_cast<cITSPersistSystem *>(CachedServiceGetter<ts2_rva_10faf6c, 0x056b906e, 0x9af5e924>());
}


cITSGameStateController *GameState() { return As<cITSGameStateController>(GetGameStateController()); }

cITSBaseLotInfo *BaseInfo(cITSLotInfo *lot) { return static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo()); }

void PostType(uint32_t type)
{
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    MessageServer()->MessagePost(message.Get(), false);
}

// The values a tuning script table lists, by number: {[number] = number, ...}.
void ReadOverrides(cILuaThreadView *lua, const char *name, std::map<int, int> *values)
{
    lua->PushString(name);
    lua->GetTable(kLuaGlobalsIndex);
    if (lua->Type(-1) == kLuaTable) {
        const int32_t table = lua->GetTop();
        lua->PushNil();
        if (lua->Next(table)) {
            do {
                const int32_t valueType = lua->Type(-1);
                const int32_t keyType = lua->Type(-2);
                if (valueType == kLuaNumber && keyType == valueType) {
                    const int32_t value = lua->ToInteger(-1);
                    const int32_t key = lua->ToInteger(-2);
                    (*values)[key] = value;
                }
                lua->Pop(1);
            } while (lua->Next(table));
        }
    }
    lua->Pop(1);
}

} // namespace

namespace lotsave {

float __cdecl LotGridDistance(int32_t x1, int32_t y1, int32_t x2, int32_t y2)
{
    const uint32_t dx = static_cast<uint32_t>(x2) - static_cast<uint32_t>(x1);
    const uint32_t dy = static_cast<uint32_t>(y2) - static_cast<uint32_t>(y1);
    return static_cast<float>(dy * dy + dx * dx);
}

bool __cdecl IsUnoccupiedUnownedLot(cITSLotInfo *lot)
{
    if (!lot) return false;
    const int32_t number = lot->GetLotNumber();
    if (lot->GetLotNumber() == 0) return true;
    auto *const families = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    if (!families || families->FindFamilyByLot(number)) return false;
    return lot->GetUnidentified4C() == 0;
}

uint32_t __cdecl AdjustLotClassValue(uint32_t baseValue, int32_t x, int32_t y)
{
    // Tuning: the value of a business lot is valueA * valueB; lots nearer than `range` (squared) count; `percent` of
    // the average is applied.
    int16_t valueA = 0;
    int16_t valueB = 1;
    int16_t range = 0;
    int16_t percent = 1;
    LookupObjectBconValue(kTuningGuid, kTuningTable, 7, &valueA);
    LookupObjectBconValue(kTuningGuid, kTuningTable, 8, &valueB);
    LookupObjectBconValue(kTuningGuid, kTuningTable, 0xc, &range);
    LookupObjectBconValue(kTuningGuid, kTuningTable, 6, &percent);

    uint32_t sum = 0;
    uint32_t count = 0;
    const cRZAutoRefCount<cITSNeighborhood> hood(TSGlobals()->GetNeighborhood());
    for (auto *lot = static_cast<cITSLotInfo *>(hood->RewindLots()); lot;
         lot = static_cast<cITSLotInfo *>(hood->NextLot())) {
        if (lot->GetLotType() == kLotTypeApartmentBase) continue;
        int32_t lotX = 0;
        int32_t lotY = 0;
        lot->GetOrigin(&lotX, &lotY);
        const float distance = LotGridDistance(x, y, lotX, lotY);
        const uint32_t value = BaseInfo(lot)->GetLotType() == kLotTypeBusiness
                                   ? static_cast<uint32_t>(valueB * valueA)
                                   : BaseInfo(lot)->GetLotClass();
        if (static_cast<int32_t>(distance) < range && value != 0) {
            sum += value;
            ++count;
        }
    }

    // ORIGINAL-BUG: 0xc4964d takes the lot's own value off the sum and divides by one less than the number of lots,
    // whether or not that lot was among them.
    uint32_t average = count != 0 ? sum - baseValue : sum;
    if (count > 1) average /= count - 1;
    const uint32_t step = static_cast<uint32_t>(percent) * average;
    return baseValue <= average ? baseValue + step / 100 : baseValue - step / 100;
}

void __cdecl UpdateLotClassFlags(cITSLotInfo *lot, uint32_t value)
{
    int16_t lowA = 0;
    int16_t middleA = 0;
    int16_t lowB = 1;
    int16_t middleB = 1;
    int32_t indexLowA = 1;
    int32_t indexMiddleA = 0;
    int32_t indexLowB = 4;
    int32_t indexMiddleB = 3;
    if (BaseInfo(lot)->GetLotType() == kLotTypeApartmentSubLot) {
        indexLowA = 0x10;
        indexMiddleA = 0xf;
        indexLowB = 0x13;
        indexMiddleB = 0x12;
    } else if (BaseInfo(lot)->GetLotType() == kLotTypeBusiness) {
        indexLowA = 0x1a;
        indexMiddleA = 0x19;
        indexLowB = 0x1d;
        indexMiddleB = 0x1c;
    }
    LookupObjectBconValue(kTuningGuid, kTuningTable, indexLowA, &lowA);
    LookupObjectBconValue(kTuningGuid, kTuningTable, indexMiddleA, &middleA);
    LookupObjectBconValue(kTuningGuid, kTuningTable, indexLowB, &lowB);
    LookupObjectBconValue(kTuningGuid, kTuningTable, indexMiddleB, &middleB);
    const uint32_t upperLimit = static_cast<uint32_t>(lowB * lowA);
    const uint32_t lowerLimit = static_cast<uint32_t>(middleB * middleA);

    cITSBaseLotInfo *const base = BaseInfo(lot);
    base->ClearFlags(0x4000);
    base->ClearFlags(0x2000);
    base->ClearFlags(0x1000);
    const cRZAutoRefCount<cITSSimulator> simulator(As<cITSSimulator>(TSGlobals()->GetSimulator()));
    const int16_t flag = value < lowerLimit ? 0x1000 : value < upperLimit ? 0x2000 : 0x4000;
    base->MarkChanged(flag);
    simulator->SetGlobal(0x3b, flag);
}

} // namespace lotsave

cTSSaveLotController::cTSSaveLotController()
{
    mMessageIds.insert(kMsgSaveLot);
    mMessageIds.insert(kMsgSaveLotStep);
}

cTSSaveLotController::~cTSSaveLotController() noexcept {} // the members release what they hold

bool cTSSaveLotController::QueryInterface(uint32_t riid, void **out)
{
    if (riid != kUnknownIid && riid != kMessageTarget2Iid) return false;
    *out = this;
    AddRef();
    return true;
}

uint32_t cTSSaveLotController::AddRef() { return ++mRefCount; }

uint32_t cTSSaveLotController::Release()
{
    const uint32_t refs = --mRefCount;
    if (refs == 0) {
        delete this;
        return 0;
    }
    return refs;
}

bool cTSSaveLotController::Init()
{
    mMessageIds.AddNotifications(this, nullptr);
    return true;
}

bool cTSSaveLotController::Shutdown()
{
    mMessageIds.RemoveNotifications(this, nullptr);
    mFamilyManager = nullptr;
    mSimulator = nullptr;
    mObjectTable = nullptr;
    mObjectDefTable = nullptr;
    mLot = nullptr;
    mGameStateController = nullptr;
    mPersistSystem = nullptr;
    mDialogs = nullptr;
    mNeighborManager = nullptr;
    mWorldDB = nullptr;
    mLotFile = nullptr;
    mConnectedLotFile = nullptr;
    return true;
}

bool cTSSaveLotController::DoMessage(void *message)
{
    if (!message) return false;
    cRZAutoRefCount<cIGZMessage2Standard> request;
    auto *const unknown = static_cast<cIGZUnknown *>(message);
    if (!unknown->QueryInterface(kMessage2StandardIid, request.AsPPVoid())) return false;

    const uint32_t type = static_cast<cIGZMessage2 *>(message)->GetType();
    if (type == kMsgSaveLotStep) {
        Advance();
        return true;
    }
    if (type != kMsgSaveLot) return false;

    bool allowed = GameState()->CanResetNeighborhood();
    uint32_t flags = 0;
    if (request->HasData1()) {
        flags = request->GetData1();
        allowed |= (flags & kFlagAllowBusy) != 0;
    }
    const bool casLot = GameState()->IsCasLot();

    if (mState == kStateStart && !casLot && allowed) {
        if (request->HasData1() && request->HasData2()) {
            const uint32_t startMessage = request->GetData2();
            cRZAutoRefCount<cIGZMessage2Standard> reply;
            // ORIGINAL-BUG: 0xc45489 dereferences GetIGZUnknown() without a null check.
            if (request->HasIGZUnknown())
                request->GetIGZUnknown()->QueryInterface(kMessage2StandardIid, reply.AsPPVoid());
            StartSave(flags, startMessage, reply.Get());
        }
        return true;
    }

    // Refused: the reply goes back at once.
    request->GetData2();
    cRZAutoRefCount<cIGZMessage2Standard> reply;
    // ORIGINAL-BUG: 0xc4548c dereferences GetIGZUnknown() without a null check.
    if (request->HasIGZUnknown()) request->GetIGZUnknown()->QueryInterface(kMessage2StandardIid, reply.AsPPVoid());
    if (reply) {
        reply->SetData1(flags);
        reply->SetData2(1);
        MessageServer()->MessagePost(reply.Get(), false);
    }
    return true;
}

void cTSSaveLotController::StartSave(uint32_t flags, uint32_t startMessage, cIGZMessage2Standard *reply)
{
    cITSGlobals *const globals = TSGlobals();
    mFamilyManager = As<cITSFamilyManager>(globals->GetFamilyManager());
    mNeighborManager = As<cITSNeighborManager>(globals->GetNeighborManager());
    mSimulator = As<cITSSimulator>(globals->GetSimulator());
    mObjectTable = As<cIGZUnknown>(globals->GetObjectTable());
    mObjectDefTable = As<cIGZUnknown>(globals->GetObjectDefTable());
    mLot = As<cIGZUnknown>(globals->GetLot());
    mGameStateController = GameState();
    mPersistSystem = PersistSystem();
    mDialogs = As<cITSSaveLotDialogs>(GetCachedSingletonB());
    mWorldDB = worldsvc::GetWorldDB();

    mFlags = flags;
    mState = kStateStart;
    mReply = reply;
    mStartMessage = startMessage;
    mProceed = false;
    mSave = false;

    PostType(kMsgSaveLotStep);
}

void cTSSaveLotController::Advance()
{
    if (Step()) {
        cRZAutoRefCount<cRZMessage2Standard> step(new cRZMessage2Standard);
        step->SetType(kMsgSaveLotStep);
        // ORIGINAL-BUG: 0xc451cf dereferences mGameStateController without a null check.
        if (mGameStateController->ShouldDeferLoadStep()) {
            cRZAutoRefCount<cRZMessage2Standard> wrapper(new cRZMessage2Standard);
            wrapper->SetType(kMsgDeferLoadStep);
            wrapper->SetIGZUnknown(step.Get());
            MessageServer()->MessageSend(wrapper.Get());
        } else {
            MessageServer()->MessagePost(step.Get(), false);
        }
        return;
    }

    mState = kStateStart;
    cRZAutoRefCount<cRZMessage2Standard> done(new cRZMessage2Standard);
    done->SetType(kMsgSaveLotDone);
    done->SetData1(mFlags);
    done->SetData2(mProceed ? 1u : 0u);
    done->SetData3(mSave ? 1u : 0u);
    done->SetIGZUnknown(mReply.Get());
    if (mReply) {
        mReply->SetData1(mFlags);
        mReply->SetData2(mProceed ? 1u : 0u);
    }
    MessageServer()->MessagePost(done.Get(), false);

    mReply = nullptr;
    mLotFile = nullptr;
    mConnectedLotFile = nullptr;
    mWorldDB = nullptr;
    mDialogs = nullptr;
    mPersistSystem = nullptr;
    mGameStateController = nullptr;
    mLot = nullptr;
    mObjectDefTable = nullptr;
    mObjectTable = nullptr;
    mSimulator = nullptr;
    mNeighborManager = nullptr;
    mFamilyManager = nullptr;
}

void cTSSaveLotController::PostValue(uint32_t type, uint32_t value)
{
    if (!type) return;
    cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
    message->SetType(type);
    message->SetData1(value);
    MessageServer()->MessageSend(message.Get());
}

void cTSSaveLotController::SaveConnectedLots()
{
    cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
    cITSLotInfo *const lot = mGameStateController->CurrentLot();
    GZCOM()->GetClassObject(kObjectFileRefClsid, cITSObjectFileRef::kIid, mConnectedLotFile.AsPPVoid());
    if (!lot || BaseInfo(lot)->GetLotType() != kLotTypeApartmentSubLot) return;

    // The lots connected to this one, then this one.
    const int32_t count = lot->GetConnectionCount();
    for (int32_t i = 0; i <= count; ++i) {
        const int32_t number = i == count ? lot->GetLotId() : lot->GetConnectionUnidentified0(i);
        auto *const other = static_cast<cITSLotInfo *>(hood->GetLot(number));
        if (!other || other == lot) continue;
        cRZString *const name = other->GetName();
        mConnectedLotFile->BindFile(name, 0);
        mWorldDB->Save(mConnectedLotFile.Get(), true);
    }
}

int32_t cTSSaveLotController::ComputeLotValue(cITSBaseLotInfo *base, int32_t lotNumber, int32_t width, int32_t depth,
                                              int32_t valuePerWidth, int32_t costPerMember)
{
    (void)lotNumber;
    (void)depth;
    std::map<int, int> guidValues;
    std::map<int, int> categoryValues;
    auto *const owner = As<cITSScriptParserOwner>(GetCachedSingletonC());
    auto *const parser = static_cast<cITSScriptParserView *>(owner->GetScriptParser());
    cRZAutoRefCount<cILuaHolderView> holder;
    parser->GetInterface(kScriptTerpIid, holder.AsPPVoid());
    cILuaThreadView *const lua = holder->GetMainThread();
    ReadOverrides(lua, "gObjectGuidsToOverrideforLotClass", &guidValues);
    ReadOverrides(lua, "gObjectCategoriesToOverrideforLotClass", &categoryValues);

    int32_t objects = 0;
    const ObjectListNode *const head = *static_cast<ObjectListNode *const *>(Objects(mObjectTable.Get())->GetObjectList());
    for (const ObjectListNode *node = head->mNext; node != head; node = node->mNext) {
        ifaces::cTSObject *const object = node->mValue;
        if (categoryValues.find(static_cast<int16_t>(object->GetAttribute(0x3b))) != categoryValues.end())
            objects += categoryValues[static_cast<int16_t>(object->GetAttribute(0x3b))];
        if (guidValues.find(static_cast<int16_t>(object->GetAttribute(0xb))) != guidValues.end()) {
            // ORIGINAL-BUG: 0xc458b5 reads the guid override's value from the category table.
            objects += categoryValues[static_cast<int16_t>(object->GetAttribute(0xb))];
        }
    }

    int32_t household = 0;
    if (base->GetLotType() == kLotTypeResidential && base->GetLotType() != kLotTypeApartmentBase) {
        auto *const family = As<cITSFamily>(mGameStateController->GetCurrentFamily());
        if (family) {
            const uint32_t members = family->CountMembers(3);
            const uint32_t land = static_cast<uint32_t>(width) * static_cast<uint32_t>(valuePerWidth);
            household = static_cast<int32_t>(land - members * static_cast<uint32_t>(costPerMember) +
                                             family->GetHomeLotWorth());
        }
    } else {
        cITSLotInfo *const info = mGameStateController->GetCurrentLotInfo();
        if (cITSLotInfo *const building = info->GetDeferredLotInfo()) {
            const int32_t count = building->GetConnectionCount();
            if (count > 0) {
                uint32_t total = 0;
                for (int32_t i = 0; i < count; ++i) {
                    cITSFamily *const family = mFamilyManager->GetFamily(info->GetConnectionUnidentified1(i));
                    if (!family) continue;
                    const uint32_t worth = family->GetHomeLotWorth();
                    const uint32_t land =
                        static_cast<uint32_t>(width) * static_cast<uint32_t>(valuePerWidth);
                    total += land - static_cast<uint32_t>(count) * static_cast<uint32_t>(costPerMember) + worth;
                }
                household = static_cast<int32_t>(total) / count;
            }
        }
    }
    return static_cast<int32_t>(static_cast<uint32_t>(objects) + static_cast<uint32_t>(household));
}

bool cTSSaveLotController::Step()
{
    // ORIGINAL: a message is made for every step and dropped unused.
    const cRZAutoRefCount<cRZMessage2Standard> unused(new cRZMessage2Standard);

    switch (mState) {
    case kStateStart: {
        const bool askPlayer = (mFlags & kFlagAskPlayer) != 0;
        mSave = true;
        mProceed = true;
        if (mGameStateController->GetModeId() != kModeLot && mGameStateController->GetModeId() != kModeLotB &&
            mGameStateController->GetModeId() != kModeLotC) {
            mState = kStateFinish;
            break;
        }
        if (!mDialogs->CanSaveLot()) {
            mProceed = true;
            mSave = false;
        } else if (askPlayer) {
            uint32_t choice = kChoiceCancel;
            // ORIGINAL-BUG: 0xc45b0e dereferences mReply without a null check.
            if (mReply->GetType() == kReplyTypeEvict) {
                if (mDialogs->GetState() != 2) {
                    cTSString text;
                    text.Construct(kDialogTextTable, kEvictTextId, kDialogTextGroup, cTSString::kStringTableType);
                    void *const buttons = mDialogs->GetButtonSet(kSaveButtons, kButtonSetIid, 0);
                    choice = mDialogs->Ask(text.AsInterface(), buttons);
                }
            } else {
                cTSString text;
                text.Construct(kDialogTextTable, kSaveTextId, kDialogTextGroup, cTSString::kStringTableType);
                void *const buttons = mDialogs->GetButtonSet(cTSSaveLotControllerAdapters::SaveDialogButtons(),
                                                             kButtonSetIid, 0);
                choice = mDialogs->Ask(text.AsInterface(), buttons);
            }

            cRZAutoRefCount<cRZMessage2Standard> chosen(new cRZMessage2Standard);
            chosen->SetType(kMsgSaveChoice);
            if (choice == kChoiceCancel) {
                mProceed = false;
                mSave = false;
            } else {
                if (choice == kChoiceSaveA || choice == kChoiceSaveB) {
                    mProceed = true;
                    mSave = true;
                } else {
                    mFlags &= ~kFlagSaved;
                    mProceed = true;
                    mSave = false;
                }
                MessageServer()->MessageSend(chosen.Get());
            }
        }
        if (mSave) mFlags |= kFlagSaved;
        mState = 1;
        break;
    }
    case 1:
        if (mStartMessage != 0 && (mSave || mProceed)) {
            PostValue(mStartMessage, 0);
            if (mStartMessage == kStartMessageSaveStarted && mGameStateController->GetModeId() == kModeLot) {
                cRZAutoRefCount<cRZMessage2Standard> started(new cRZMessage2Standard);
                started->SetType(kMsgSaveStarted);
                started->SetData1(1);
                MessageServer()->MessageSend(started.Get());
            }
        }
        mState = 2;
        break;
    case 2:
        mState = mSave ? 3 : 0x15;
        break;
    case 3:
        if (cITSPendingPreview *const preview = mDialogs->GetPendingPreview()) preview->Finish();
        mState = 4;
        break;
    case 4:
        mState = 5;
        break;
    case 5: {
        auto *const family = As<cITSFamily>(mGameStateController->GetCurrentFamily());
        if (family && family->GetFamilyId() != 0) {
            if (mFlags & kFlagMoveFamilyOut) {
                family->SetHomeLot(0);
                Objects(mObjectTable.Get())->RefreshEditorObjectsA(1, 0, 0, 0, 0);
            } else if (family->CountMembers(3) == 0) {
                mSimulator->SetActiveFamilyFunds(0);
                mSimulator->ResetSimulationState();
            } else {
                const int32_t funds = mSimulator->GetFamilyFunds();
                family->SetFunds(funds);
                family->SetField70(static_cast<uint32_t>(funds));
            }
        }
        mState = 6;
        break;
    }
    case 6: {
        if (!mGameStateController->CurrentLot() || !mLot) {
            mState = kStateFinish;
            break;
        }
        GZCOM()->GetClassObject(kObjectFileRefClsid, cITSObjectFileRef::kIid, mLotFile.AsPPVoid());
        cRZString *const name = mGameStateController->CurrentLot()->GetName();
        mState = mLotFile->BindFile(name, 0) != 0 ? kStateFinish : 7;
        break;
    }
    case 7: {
        cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kMsgSaveSimulator);
        MessageServer()->MessageSend(message.Get());
        mState = 8;
        break;
    }
    case 8:
        mPersistSystem->WriteResourceToFileRef(static_cast<cIGZSerializable *>(mSimulator.Get()), mLotFile.Get(), 1);
        TSGlobals()->GetWantFearService()->SaveAllSims(1);
        mState = 9;
        break;
    case 9: {
        KeyVector keys;
        mPersistSystem->ListKeys(&keys, mLotFile->GetGroup(), kSegmentTypeA);
        for (const cGZPersistResourceKey &key : keys) mPersistSystem->DeleteResource(&key);
        keys.clear();
        mPersistSystem->ListKeys(&keys, mLotFile->GetGroup(), kSegmentTypeB);
        for (const cGZPersistResourceKey &key : keys) mPersistSystem->DeleteResource(&key);

        cRZAutoRefCount<cITSSaveGameInfo> saveInfo;
        GZCOM()->GetClassObject(kSaveGameInfoClsid, kSaveGameInfoIid, saveInfo.AsPPVoid());
        if (saveInfo) {
            saveInfo->Fill();
            saveInfo->Save(mLotFile->GetGroup(), 1);
        }
        mPersistSystem->WriteResourceToFileRef(mLot.Get(), mLotFile.Get(), 1);
        cITSPersistContext *const context = mGameStateController->GetPersistContext(kLotPersistContextId);
        if (context) context->Save(0, 0xffffffffu);
        mState = 0xa;
        break;
    }
    case 0xa: {
        cITSLotInfo *const current = mGameStateController->CurrentLot();
        if (mDialogs->IsDiscardingLot() || (current && !current->HasLotResources())) {
            int32_t templateLot = 0;
            cITSLotInfo *const lot = mGameStateController->CurrentLot();
            if (lot && lot->GetBaseLotInfo() && !BaseInfo(lot)->HasFlags(0x10)) {
                ScopedRef settings;
                AcquireSettingsService(&settings);
                gz::AnyBoolean creating(0);
                {
                    const ServiceString key("creatingLotTemplate");
                    // ORIGINAL-BUG: 0xc46134 calls through the settings service without a null check.
                    static_cast<ifaces::cIGZPropertySetString *>(settings.mObject)
                        ->GetPropertyValue(const_cast<ServiceString *>(&key), &creating);
                }
                if (!creating.mValue) templateLot = lot->GetLotNumber();
                settings.ReleaseObject();
            }
            if (templateLot != 0) {
                cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
                message->SetType(kMsgSaveTemplate);
                MessageServer()->MessageSend(message.Get());
            }
        }
        mState = 0xb;
        break;
    }
    case 0xb:
        mWorldDB->Save(mLotFile.Get(), false);
        SaveConnectedLots();
        mState = 0xc;
        break;
    case 0xc: {
        cIGZMessageServer2 *const server = MessageServer();
        cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kMsgSaveWorld);
        message->SetIGZUnknown(mLotFile.Get());
        message->SetData1(static_cast<uint32_t>(mGameStateController->CurrentLot()->GetLotNumber()));
        server->MessageSend(message.Get());
        mState = 0xd;
        break;
    }
    case 0xd:
        static_cast<cITSObjectTableSaver *>(static_cast<void *>(mObjectTable.Get()))->SaveObjects(mLotFile.Get());
        mState = 0xe;
        break;
    case 0xe: {
        cITSBaseLotInfo *const base = BaseInfo(mGameStateController->GetCurrentLotInfo());
        if (worldlot::HasLotArchitecture())
            base->MarkChanged(2);
        else
            base->ClearFlags(2);
        mState = 0xf;
        break;
    }
    case 0xf: {
        cITSLotInfo *const lot = mGameStateController->GetCurrentLotInfo();
        cITSBaseLotInfo *const base = BaseInfo(lot);
        if (base) {
            base->SetLotType(static_cast<uint32_t>(mSimulator->GetGlobal(0x29)));
            auto *const family = As<cITSFamily>(mGameStateController->GetActiveFamily());
            if (base->GetLotType() == kLotTypeTemplate && (!family || family->CountMembers(3) == 0)) {
                if (TSGlobals()->GetNeighborhood())
                    TSGlobals()->GetNeighborhood()->RemoveLotReferences(lot->GetLotNumber());
                base->SetLotType(0);
            }
            base->MarkChanged(1);
            base->ClearFlags(4);
            base->ClearFlags(8);

            LotHeightVector heights;
            int32_t width;
            int32_t depth;
            base->GetSize(&width, &depth);
            for (uint32_t y = 0; y <= static_cast<uint32_t>(depth); ++y)
                for (uint32_t x = 0; x <= static_cast<uint32_t>(width); ++x)
                    heights.push_back(mWorldDB->GetGroundElevation(static_cast<int32_t>(x * 10),
                                                                   static_cast<int32_t>(y * 10)));
            base->SetHeights(heights);

            int16_t valuePerWidth = 0;
            int16_t costPerMember = 0;
            LookupObjectBconValue(kTuningGuid, kTuningTable, 10, &valuePerWidth);
            LookupObjectBconValue(kTuningGuid, kTuningTable, 11, &costPerMember);
            const int32_t own = ComputeLotValue(base, lot->GetLotNumber(), width * 10, depth * 10, valuePerWidth,
                                                costPerMember);
            int32_t x = 0;
            int32_t y = 0;
            lot->GetOrigin(&x, &y);
            const uint32_t value = lotsave::AdjustLotClassValue(static_cast<uint32_t>(own), x, y);

            if (base->GetLotType() == kLotTypeApartmentBase) {
                for (int32_t i = 0; i < lot->GetConnectionCount(); ++i) {
                    const int32_t number = lot->GetConnectionUnidentified0(i);
                    auto *const other = static_cast<cITSLotInfo *>(TSGlobals()->GetNeighborhood()->GetLot(number));
                    if (!other) continue;
                    BaseInfo(other)->SetLotClass(value, false);
                    lotsave::UpdateLotClassFlags(other, BaseInfo(other)->GetLotClass());
                }
            } else {
                base->SetLotClass(value, false);
                lotsave::UpdateLotClassFlags(lot, base->GetLotClass());
            }

            cRZAutoRefCount<cITSPersistDBRecord> record;
            if (mPersistSystem->CreateRecord(kRecordIid, record.AsPPVoid())) {
                cIGZSerializable *const data = base->AsSerializable();
                data->Write(static_cast<ifaces::cIGZOStream *>(static_cast<void *>(record->GetOStream())));
                As<ifaces::cITSPersistSystem>(mPersistSystem.Get())->CommitRecordToFileRef(
                    mLotFile.Get(), As<ifaces::cITSPersistDBRecord>(record.Get()),
                    kBusinessRecordType, 0, nullptr);
            }
            TSGlobals()->GetNeighborhood()->SaveLot(lot);
        }
        mState = 0x10;
        break;
    }
    case 0x10: {
        const cRZAutoRefCount<cITSLotInfo> lot(mGameStateController->GetCurrentLotInfo());
        if (lot.Get() && !lotsave::IsUnoccupiedUnownedLot(lot.Get())) {
            cRZAutoRefCount<cIGZUnknown> extra;
            lot->GetOrCreateExtraInfo(extra.AsPPVoid(), 1);
            cRZAutoRefCount<cITSLotExtraSink> record;
            cITSNeighborhoodInfo *const hoodInfo = mGameStateController->GetSeasonController();
            hoodInfo->GetRecord(record.AsPPVoid());
            if (extra && record) record->AddLotExtraInfo(extra.Get(), 1);
        }
        mState = 0x12;
        break;
    }
    case 0x11:
        if (cITSNHoodTerrain *const terrain = TSGlobals()->GetNeighborhoodTerrain())
            terrain->ImportHeights(mGameStateController->CurrentLot());
        mState = 0x12;
        break;
    case 0x12: {
        auto *const family = As<cITSFamily>(mGameStateController->GetActiveFamily());
        if (family) {
            const int32_t count = static_cast<int32_t>(family->CountMembers(3));
            cRZAutoRefCount<cITSSaveGameInfo> saveInfo;
            GZCOM()->GetClassObject(kSaveGameInfoClsid, kSaveGameInfoIid, saveInfo.AsPPVoid());
            if (saveInfo) saveInfo->Fill();
            for (int32_t i = 0; i < count; ++i) {
                auto *const neighbor = static_cast<cITSNeighbor *>(
                    mNeighborManager->FindNeighborByKey(family->GetMemberId(i)));
                if (!neighbor) continue;
                auto *const person = static_cast<ifaces::NbrPersonData *>(neighbor->GetPersonData());
                if (!person) continue;
                cITSPersonLink *const link =
                    static_cast<cITSPersonWithLink *>(static_cast<void *>(person))->GetLink();
                if (link) {
                    const uint32_t kind = person->GetKindInfo()->GetKind(0x29);
                    link->Update(person->GetOwnerInfo(), kind);
                }
                const uint32_t group = person->GetOwnerInfo()->GetValue();
                const cGZPersistResourceKey key{kOutfitKeyType, group, 1, 0};
                cRZAutoRefCount<cIGZUnknown> outfit;
                if (static_cast<uint8_t>(
                        mPersistSystem->GetResource(&key.type, kOutfitIid, outfit.AsPPVoid(), 0, 0))) {
                    cRZAutoRefCount<cIGZPersistDBSegment> segment;
                    mPersistSystem->FindSegment(&key.type, cIGZPersistDBSegment::kIID, segment.AsPPVoid());
                    if (segment) segment->DeleteRecord(key);
                    mPersistSystem->SaveResource(outfit.Get(), nullptr);
                    if (segment) segment->Flush();
                }
                if (saveInfo) saveInfo->Save(person->GetOwnerInfo()->GetValue(), 1);
            }
        }
        mState = 0x13;
        break;
    }
    case 0x13:
        mDialogs->SetSavedLotFile(mLotFile.Get());
        mState = 0x14;
        break;
    case 0x14: {
        cIGZMessageServer2 *const server = MessageServer();
        cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kMsgSaveEnd);
        server->MessageSend(message.Get());
        mState = kStateFinish;
        break;
    }
    case 0x15: {
        cIGZMessageServer2 *const server = MessageServer();
        cRZAutoRefCount<cRZMessage2Standard> message(new cRZMessage2Standard);
        message->SetType(kMsgSaveEndUnchanged);
        server->MessageSend(message.Get());
        mState = kStateFinish;
        break;
    }
    case kStateFinish:
        mState = kStateDone;
        return false;
    default:
        break;
    }
    return true;
}

cTSSaveLotController *__fastcall cTSSaveLotControllerAdapters::Construct(Self *self, void *)
{
    return ::new (self) cTSSaveLotController;
}

void __fastcall cTSSaveLotControllerAdapters::Destruct(Self *self, void *)
{
    self->cTSSaveLotController::~cTSSaveLotController();
}

cTSSaveLotController *__fastcall cTSSaveLotControllerAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSSaveLotController::~cTSSaveLotController();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}

bool __fastcall cTSSaveLotControllerAdapters::DoMessage(Self *self, void *, void *message)
{
    return self->cTSSaveLotController::DoMessage(message);
}

bool __fastcall cTSSaveLotControllerAdapters::Shutdown(Self *self, void *)
{
    return self->cTSSaveLotController::Shutdown();
}

void __fastcall cTSSaveLotControllerAdapters::StartSave(Self *self, void *, uint32_t flags, uint32_t startMessage,
                                                        cIGZMessage2Standard *reply)
{
    self->StartSave(flags, startMessage, reply);
}

void __fastcall cTSSaveLotControllerAdapters::Advance(Self *self, void *) { self->Advance(); }

bool __fastcall cTSSaveLotControllerAdapters::Step(Self *self, void *) { return self->Step(); }

void __fastcall cTSSaveLotControllerAdapters::PostValue(Self *self, void *, uint32_t type, uint32_t value)
{
    self->PostValue(type, value);
}

void __fastcall cTSSaveLotControllerAdapters::SaveConnectedLots(Self *self, void *) { self->SaveConnectedLots(); }

int32_t __fastcall cTSSaveLotControllerAdapters::ComputeLotValue(Self *self, void *, cITSBaseLotInfo *base,
                                                                 int32_t lotNumber, int32_t width, int32_t depth,
                                                                 int32_t valuePerWidth, int32_t costPerMember)
{
    return self->ComputeLotValue(base, lotNumber, width, depth, valuePerWidth, costPerMember);
}

// 0xc45a03: the buttons of the dialog that asks whether to save. (The original goes through a guard that is already
// set in the image, so it always answers this.)
uint32_t __cdecl cTSSaveLotControllerAdapters::SaveDialogButtons() { return kSaveButtonsWithoutEvict; }
