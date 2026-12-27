#include "ts/cTSUserToolBulldozeLot.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSString.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinSceneGraph.h"

#include <new>

namespace {

constexpr uint32_t kMsgCancelToolTrigger = 0x8ca297e2u;
constexpr uint32_t kMsgCancelTool = 0xac4dffc4u;
constexpr uint32_t kMsgCancelToolData1 = 0x89628273u;
constexpr uint32_t kMsgBulldozeLot = 0xec1aac03u;
constexpr uint32_t kMsgBulldozeLotData1 = 0x1020u;

constexpr uint32_t kCursorBulldoze = 0x31u;
constexpr uint32_t kDialogYes = 0x5301814cu;
constexpr uint32_t kDialogFlagsYesNo = 3u;
constexpr uint32_t kStringGroupUI = 0x7f3a262au;
constexpr uint16_t kStrTableBulldozeConfirm = 0x83u;
constexpr uint16_t kStrEntryBulldozeEmpty = 0x1bu;
constexpr uint16_t kStrEntryBulldozeFamily = 0x1eu;
constexpr uint16_t kStrTableUniversity = 0xc9u;
constexpr uint16_t kStrEntryBulldozeUnivFamily = 0x12u;
constexpr uint16_t kStrTableBusiness = 0xd2u;
constexpr uint16_t kStrEntryBulldozeBusiness = 3u;
constexpr uint16_t kStrEntryBulldozeHomeWithBusiness = 0x11u;
constexpr uint16_t kStrTableApartment = 0xdfu;
constexpr uint16_t kStrEntryBulldozeApartmentBase = 7u;
constexpr uint32_t kBulldozeIconInstance = 0xccc30315u;
constexpr uint32_t kUIImageIid = 0x20732180u;
constexpr uint32_t kUIImageGroup = 0x499db772u;
constexpr uint32_t kHoodKindUniversity = 2u;
constexpr uint32_t kLotTypeApartmentBase = 8u;

constexpr uint32_t kLotTypeCommunity = 1;
constexpr uint32_t kLotTypeDorm = 2;

// Local typed view for cITSMainToolbar slot 82 when passing the dialog icon pointer directly.
class cIMainToolbarDialogIconView : public vtable_detail::Pad<82> {
public:
    virtual uint32_t ShowDialog(const cIGZString *body, const cIGZString *title, uint32_t flags, uint32_t d,
                                cIGZUnknown *icon) = 0; // slot 82 (+0x148)
};

class cIBulldozeUIServiceView : public vtable_detail::Pad<19> {
public:
    virtual cIGZUnknown *GetSubObject(uint32_t index) = 0; // slot 19 (+0x4c)
};

class cIBulldozeUISubObjectView : public vtable_detail::Pad<4> {
public:
    virtual void TriggerRefresh() = 0; // slot 4 (+0x10)
};

} // namespace

// 0x68606f
cTSUserToolBulldozeLot::cTSUserToolBulldozeLot()
    : mCanceled(false)
{
}

// 0x68608b
cTSUserToolBulldozeLot::~cTSUserToolBulldozeLot()
{
}

// 0x6865c0
cTSUserToolBulldozeLot *__cdecl cTSUserToolBulldozeLot::Create()
{
    return new cTSUserToolBulldozeLot();
}

// folded 0x68682e (not hooked)
bool cTSUserToolBulldozeLot::Shutdown()
{
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursorAtPriority(0, 0);
    }
    return cTSNHoodUserToolBase::Shutdown();
}

// folded 0x686678 (not hooked)
uint32_t cTSUserToolBulldozeLot::UnidentifiedSlot10(uint32_t a1, uint32_t)
{
    auto *const msg = reinterpret_cast<cIGZMessage2 *>(a1);
    if (msg->GetType() != kMsgCancelToolTrigger) {
        return 0;
    }
    mCanceled = true;
    cRZAutoRefCount<cIGZMessage2Standard> cancelMsg;
    if (auto *const raw = new cRZMessage2Standard()) {
        cancelMsg.Assign(static_cast<cIGZMessage2Standard *>(raw));
    }
    if (cancelMsg) {
        cancelMsg->SetType(kMsgCancelTool);
        cancelMsg->SetData1(kMsgCancelToolData1);
        auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
        server->MessagePost(cancelMsg.Get(), false);
    }
    return 1;
}

// folded 0x6865bc (4 B, not hooked)
bool cTSUserToolBulldozeLot::UnidentifiedSlot14()
{
    return mCanceled;
}

// 0x6865f5
uint32_t cTSUserToolBulldozeLot::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x686723
uint32_t cTSUserToolBulldozeLot::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    if (eventType == 3) {
        int32_t lotId = 0;
        PickLot(pos, &lotId);
        mSceneGraphWin->SetCursorAtPriority(kCursorBulldoze, 0);
        if (lotId != mHoveredLotId) {
            RemoveLotHighlight(mHoveredLotId);
            cRZString style;
            if (lotId != 0 && GetLotHighlightStyle(lotId, &style)) {
                AddLotHighlight(lotId, &style);
            }
            mHoveredLotId = lotId;
        }
        return 1;
    }
    if (eventType == 4) {
        mSceneGraphWin->SetCursor(kCursorBulldoze);
        cRZString unusedName;
        int32_t lotId = 0;
        if (PickLotWithName(pos, &lotId, &unusedName)) {
            ConfirmAndBulldozeLot(lotId);
            RemoveLotHighlight(mHoveredLotId);
        }
        return 1;
    }
    return 0;
}

// 0x6860b8
void __stdcall cTSUserToolBulldozeLot::ConfirmAndBulldozeLot(int32_t lotId)
{
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const hood = globals->GetNeighborhood();
    if (hood == nullptr) {
        return;
    }
    auto *const lot = static_cast<cITSLotInfo *>(hood->GetLot(lotId));
    if (lot == nullptr) {
        return;
    }

    cRZString emptyTitle;
    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *const familyMgr = As<cITSFamilyManager>(globals->GetFamilyManager());
    cITSFamily *const family = familyMgr->FindFamilyByLot(lotId);
    cITSFamily *const bizFamily = familyMgr->FindFamilyByBusinessLot(lotId);

    cRZAutoRefCount<cIGZUnknown> icon;
    ui_image::LoadUIImageResource(kBulldozeIconInstance, kUIImageIid, icon.AsPPVoid(), kUIImageGroup);
    auto *const dialogView = As<cIMainToolbarDialogIconView>(toolbar);

    if (family != nullptr) {
        if (family->GetBusinessLot() != family->GetHomeLot()) {
            cITSNeighborhood *const hoodRef = TSGlobals()->GetNeighborhood();
            auto *const bizLot = static_cast<cITSLotInfo *>(hoodRef->GetLot(static_cast<int32_t>(family->GetBusinessLot())));
            if (bizLot != nullptr) {
                cRZString body;
                cTSString fmtStr;
                fmtStr.Construct(kStrTableBusiness, kStrEntryBulldozeHomeWithBusiness, kStringGroupUI,
                                 cTSString::kStringTableType);
                body.Sprintf(fmtStr.mString.Data(), family->GetName()->Data(),
                             static_cast<const cIGZString *>(bizLot->GetBaseName())->Data());
                fmtStr.Destruct();
                dialogView->ShowDialog(body.AsInterface(), toolbar->GetGameTitle()->AsInterface(), 0, 0, nullptr);
                return;
            }
        }
        cTSString rawFmt;
        rawFmt.Construct(kStrTableBulldozeConfirm, kStrEntryBulldozeFamily, kStringGroupUI,
                         cTSString::kStringTableType);
        cRZString fmt(rawFmt.mString);
        rawFmt.Destruct();

        auto *const gsc = globals->GetGameStateController();
        if (gsc != nullptr) {
            auto *const hoodInfo = As<ifaces::cITSGameStateController>(gsc)->GetNeighborhoodInfo();
            if (hoodInfo != nullptr && hoodInfo->GetKind() == kHoodKindUniversity) {
                cTSString univFmt;
                univFmt.Construct(kStrTableUniversity, kStrEntryBulldozeUnivFamily, kStringGroupUI,
                                  cTSString::kStringTableType);
                fmt.mString.assign(univFmt.mString.mString);
                univFmt.Destruct();
            }
        }

        cRZString body;
        body.Sprintf(fmt.Data(), family->GetName()->Data());
        dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), 0, 0, icon.Get());
        return;
    }

    if (bizFamily != nullptr) {
        cTSString body;
        body.Construct(kStrTableBusiness, kStrEntryBulldozeBusiness, kStringGroupUI, cTSString::kStringTableType);
        dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), 0, 0, icon.Get());
        body.Destruct();
        return;
    }

    if (lot->GetLotType() == kLotTypeApartmentBase && lot->GetConnectionCount() > 0) {
        cTSString body;
        body.Construct(kStrTableApartment, kStrEntryBulldozeApartmentBase, kStringGroupUI, cTSString::kStringTableType);
        dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), 0, 0, icon.Get());
        body.Destruct();
        return;
    }

    cTSString rawFmt;
    rawFmt.Construct(kStrTableBulldozeConfirm, kStrEntryBulldozeEmpty, kStringGroupUI, cTSString::kStringTableType);
    cRZString fmt(rawFmt.mString);
    rawFmt.Destruct();

    cRZString body;
    body.Sprintf(fmt.Data(), static_cast<const cIGZString *>(lot->GetBaseName())->Data());
    if (dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), kDialogFlagsYesNo, 0, icon.Get()) ==
        kDialogYes) {
        cRZAutoRefCount<cIGZMessage2Standard> msg;
        if (auto *const raw = new cRZMessage2Standard()) {
            msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
        }
        if (msg) {
            msg->SetType(kMsgBulldozeLot);
            msg->SetData1(kMsgBulldozeLotData1);
            cRZString *const nameCopy = new cRZString(*static_cast<const cRZString *>(lot->GetBaseName()));
            msg->SetString(nameCopy != nullptr ? nameCopy->AsInterface() : nullptr);
            auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
            server->MessagePost(msg.Get(), false);
        }
        auto *const uiMgr = static_cast<cITSUIServiceManager *>(GetUIServiceManager());
        auto *const svc2 = As<cIBulldozeUIServiceView>(uiMgr->GetService2());
        As<cIBulldozeUISubObjectView>(svc2->GetSubObject(0))->TriggerRefresh();
    }
}

// 0x6865fb
bool __stdcall cTSUserToolBulldozeLot::GetLotHighlightStyle(int32_t lotId, cRZString *outStyle)
{
    outStyle->mString.clear();
    cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
    if (hood == nullptr) {
        return false;
    }
    auto *const lot = static_cast<cITSLotInfo *>(hood->GetLot(lotId));
    if (lot == nullptr) {
        return false;
    }
    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    const uint32_t lotType = baseLotInfo->GetLotType();
    if (lotType == kLotTypeCommunity) {
        outStyle->mString.assign("CommunityLotHighlight");
    } else if (lotType == kLotTypeDorm) {
        outStyle->mString.assign("DormLotHighlight");
    } else {
        outStyle->mString.assign("ResidentialLotHighlight");
    }
    return true;
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolBulldozeLot *__fastcall cTSUserToolBulldozeLotAdapters::Construct(cTSUserToolBulldozeLot *self, void *)
{
    return new (self) cTSUserToolBulldozeLot();
}

void __fastcall cTSUserToolBulldozeLotAdapters::Destruct(cTSUserToolBulldozeLot *self, void *)
{
    self->cTSUserToolBulldozeLot::~cTSUserToolBulldozeLot();
}

cTSUserToolBulldozeLot *__fastcall cTSUserToolBulldozeLotAdapters::DeletingDestructor(cTSUserToolBulldozeLot *self,
                                                                                      void *, uint32_t flags)
{
    self->cTSUserToolBulldozeLot::~cTSUserToolBulldozeLot();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolBulldozeLot));
    return self;
}

uint32_t __fastcall cTSUserToolBulldozeLotAdapters::UnidentifiedSlot15(cTSUserToolBulldozeLot *self, void *)
{
    return self->cTSUserToolBulldozeLot::UnidentifiedSlot15();
}

uint32_t __fastcall cTSUserToolBulldozeLotAdapters::OnMouseEventInternal(cTSUserToolBulldozeLot *self, void *,
                                                                         uint32_t flags, uint32_t eventType,
                                                                         const int32_t *pos)
{
    return self->cTSUserToolBulldozeLot::OnMouseEventInternal(flags, eventType, pos);
}
