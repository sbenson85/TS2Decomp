#include "simantics/PrimGenericSimCallHelpers.h"

#include <new>

#include "app/AppInit.h"
#include "game/vtable.h"
#include "ifaces/AttributeTable.h"
#include "gz/PadSlots.h"
#include "ifaces/cIGZMessage2Standard.h"
#include "ifaces/cIGZMessageServer2.h"
#include "ifaces/cITSFamilyManager.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cTSObject.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"

namespace gschelpers {

namespace {

struct NoSlots {};

// The game's services as CheckAttribute calls them; each face names only the slots it calls, padded to their vtable
// indexes: cITSFamily, cITSSimulator, cITSSimSystem, cITSGameStateController, cITSBaseLotInfo, cITSLotInfo and
// cITSNeighborhoodManager (all in src/ts).
struct FamilyUpTo46 : padslots::PadAfter<NoSlots, 44> {
    virtual uint32_t GetBusinessLot() = 0;     // slot 44
    virtual void SetBusinessLot(uint32_t lot) = 0;
    virtual uint32_t GetVacationLot() = 0;
};
struct FamilyUpTo54 : padslots::PadAfter<FamilyUpTo46, 7> {
    virtual void SetFunds(int32_t funds) = 0;  // slot 54
};
struct FamilyUpTo56 : padslots::PadAfter<FamilyUpTo54, 1> {
    virtual void SetField70(int32_t value) = 0; // the saved word +0x70 (cTSFamily.h): a second copy of the funds here
};
struct SimulatorFundsFace : padslots::PadAfter<NoSlots, 29> {
    virtual int32_t GetFamilyFunds() = 0;
};
struct FreeWillService : padslots::PadAfter<NoSlots, 8> {
    virtual uint8_t GetFreeWill() = 0;
};
struct ControllerLotInfoFace : padslots::PadAfter<NoSlots, 10> {
    virtual void *GetCurrentLotInfo() = 0;
};
struct ControllerBusyFace : padslots::PadAfter<NoSlots, 25> {
    virtual uint8_t CanResetNeighborhood() = 0; // 0xc3a3cd
};
struct LotInfoSub : padslots::PadAfter<NoSlots, 23> {
    virtual void ClearFlags(uint32_t flags) = 0;
    virtual uint8_t HasFlags(uint32_t flags) = 0;
};
struct LotInfoUpTo4 : padslots::PadAfter<NoSlots, 4> {
    virtual LotInfoSub *GetBaseLotInfo() = 0;
};
struct LotInfoUpTo18 : padslots::PadAfter<LotInfoUpTo4, 13> {
    virtual uint32_t GetLotNumber() = 0;
};
struct LotInfoUpTo32 : padslots::PadAfter<LotInfoUpTo18, 13> {
    virtual int32_t GetLotType() = 0;
};
struct NeighborhoodLookupFace : padslots::PadAfter<NoSlots, 9> {
    virtual void *GetById(int32_t number) = 0;
};

// The 0x14-byte block the controller fills in (cTSLoadLotController.cpp's LotTransitionInfo).
struct LotTransition {
    uint16_t mActive = 0;
    int32_t mNeighborhood = 0; // the neighbourhood number the transition goes back to
    int32_t mLot = 0;
    // UNKNOWN: cTSGameStateController::DoMessage writes it; here (as in its slots 28 and 29) it is only copied.
    int32_t mUnidentified0c = 0;
    uint8_t mFreeWill = 0; // the free will setting, brought up to date below
};
static_assert(sizeof(LotTransition) == 0x14);

// A message the call holds a reference on: new cRZMessage2Standard, one AddRef, one Release when the call ends.
class MessageHold {
public:
    MessageHold() : mMessage(new cRZMessage2Standard)
    {
        As<ifaces::cIGZMessage2Standard>(mMessage)->AddRef();
    }
    MessageHold(const MessageHold &) = delete;
    MessageHold &operator=(const MessageHold &) = delete;
    ~MessageHold() noexcept { As<ifaces::cIGZMessage2Standard>(mMessage)->Release(); }
    ifaces::cIGZMessage2Standard *operator->() const { return As<ifaces::cIGZMessage2Standard>(mMessage); }
    void *get() const { return mMessage; }

private:
    cRZMessage2Standard *mMessage;
};

void SendTypeOnly(ifaces::cIGZMessageServer2 *server, uint32_t type)
{
    MessageHold message;
    message->SetType(type);
    server->MessageSend(message.get());
}

} // namespace

// 0x57ee10
uint8_t __cdecl GscHelperAdapters::CheckAttribute(int32_t a, int32_t b)
{
    ifaces::cITSGameStateController *const controller = static_cast<ifaces::cITSGameStateController *>(GetGameStateController());
    ifaces::cIGZMessageServer2 *const server = As<ifaces::cIGZMessageServer2>(GetCachedMessageServer());

    LotTransition info;
    controller->GetLotTransitionInfo(&info);
    const bool active = (info.mActive & 0xffu) != 0;
    const uint8_t busy = As<ControllerBusyFace>(controller)->CanResetNeighborhood();
    if (!busy && !active) return 0;

    uint32_t data1 = busy ? 0x7900u : 0x3100u;
    int32_t neighborhood = b;
    if (!active) {
        SendTypeOnly(server, 0x6d338af6u);
    } else {
        FamilyUpTo56 *const family = As<FamilyUpTo56>(TSGlobals()->GetFamilyManager()->GetFamilyByLot(info.mLot));
        if (!family) throw static_cast<int16_t>(0x9a);

        const int32_t funds = As<SimulatorFundsFace>(TSGlobals()->GetSimulator())->GetFamilyFunds();
        family->SetFunds(funds);
        family->SetField70(funds);
        if (FreeWillService *const service = As<FreeWillService>(GetCachedSingletonC())) {
            if (info.mFreeWill != service->GetFreeWill()) {
                info.mFreeWill = service->GetFreeWill();
                controller->SetLotTransitionInfo(&info);
            }
        }
        if (family->GetVacationLot() == 0) {
            family->SetBusinessLot(info.mLot);
        } else {
            family->SetBusinessLot(family->GetVacationLot());
        }

        LotInfoUpTo32 *const lotInfo = As<LotInfoUpTo32>(As<ControllerLotInfoFace>(controller)->GetCurrentLotInfo());
        const bool sameLot = info.mLot == a && a != 0;
        const uint32_t familyLot = family->GetBusinessLot();
        if (familyLot != lotInfo->GetLotNumber() || sameLot) {
            if (lotInfo->GetLotType() == 5 && lotInfo->GetBaseLotInfo()->HasFlags(0x40u) != 0) {
                data1 = 0x7900u;
            }
            lotInfo->GetBaseLotInfo()->ClearFlags(0x40u);
        }
        if (sameLot) {
            SendTypeOnly(server, 0x8d338b1cu);
            neighborhood = info.mNeighborhood;
        }
    }

    MessageHold message;
    message->SetData1(data1);
    message->SetObject(As<NeighborhoodLookupFace>(TSGlobals()->GetNeighborhoodManager())
                           ->GetById(neighborhood));
    if (a == 0) {
        message->SetType(0xcbea26d7u);
    } else {
        message->SetType(0x2bea2063u);
        message->SetData2(0xffffffffu);
        cRZString *const text = new cRZString;
        text->AddRef();
        text->Sprintf("*%d", a);
        message->SetExtra(text);
        text->Release();
    }
    server->MessagePost(message.get(), false);
    return 1;
}

uint8_t __cdecl GscHelperAdapters::CheckStackObject(void *stackObject)
{
    ifaces::AttributeTable *const table = As<ifaces::cTSObject>(stackObject)->GetAttributeTable();
    if (table->GetFlags(0xcbu) != 0xd07b9ce9u) return 0;
    return static_cast<uint8_t>((appinit::GetOptionMask() >> 3) & 1u);
}

RectBuffer *__fastcall GscHelperAdapters::ConstructRectList(RectBuffer *rects, void *)
{
    return new (rects) RectBuffer();
}

void __fastcall GscHelperAdapters::DestructRectList(RectBuffer *rects, void *)
{
    rects->Release();
}

} // namespace gschelpers
