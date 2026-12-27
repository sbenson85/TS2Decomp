#include "ts/cTSUserToolMoveLotToCatalog.h"

#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "rz/RZFrameworkHelpers.h"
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
constexpr uint32_t kMsgMoveLotToCatalog = 0xec1aac03u;
constexpr uint32_t kMsgMoveLotToCatalogData1 = 0x1030u;

constexpr uint32_t kCursorMoveToCatalog = 0x34u;
constexpr uint32_t kDialogYes = 0x5301814cu;
constexpr uint32_t kDialogFlagsYesNo = 3u;
constexpr uint32_t kHoodKindUniversity = 2u;
constexpr uint32_t kLotFlagNoCatalogMove = 0x40u;
constexpr uint32_t kLotTypeCommunity = 1u;
constexpr uint32_t kLotTypeDorm = 2u;
constexpr uint32_t kLotTypeApartmentBase = 8u;

constexpr uint32_t kCatalogIconInstance = 0xccc30300u;
constexpr uint32_t kUIImageIid = 0x20732180u;
constexpr uint32_t kUIImageGroup = 0x499db772u;

constexpr uint32_t kStringGroupUI = 0x7f3a262au;
constexpr uint16_t kStrTableMoveCatalog = 0x83u;
constexpr uint16_t kStrEntryNoResources = 0x1au;
constexpr uint16_t kStrEntryConfirmLot = 0x1cu;
constexpr uint16_t kStrEntryConfirmFamily = 0x1fu;
constexpr uint16_t kStrTableUniversity = 0xc9u;
constexpr uint16_t kStrEntryConfirmUnivFamily = 5u;
constexpr uint16_t kStrTableBusiness = 0xd2u;
constexpr uint16_t kStrEntryBlockedBusiness = 3u;
constexpr uint16_t kStrEntryFamilyWithBusiness = 4u;
constexpr uint16_t kStrEntryFamilyWithMissingBusiness = 0x1eu;
constexpr uint16_t kStrEntryBlockedApartmentBase = 0x1fu;

class cIMainToolbarDialogIconView : public vtable_detail::Pad<82> {
public:
    virtual uint32_t ShowDialog(const cIGZString *body, const cIGZString *title, uint32_t flags, uint32_t d,
                                cIGZUnknown *icon) = 0; // slot 82 (+0x148)
};

class cICatalogUIServiceView : public vtable_detail::Pad<19> {
public:
    virtual cIGZUnknown *GetSubObject(uint32_t index) = 0; // slot 19 (+0x4c)
};

class cICatalogUISubObjectView : public vtable_detail::Pad<4> {
public:
    virtual void TriggerRefresh() = 0; // slot 4 (+0x10)
};

template <class T> void AssignSlot(T *&slot, T *next)
{
    if (next != nullptr) {
        next->AddRef();
    }
    T *const old = slot;
    slot = next;
    if (old != nullptr) {
        old->Release();
    }
}

} // namespace

// 0x68ac0d
cTSUserToolMoveLotToCatalog::cTSUserToolMoveLotToCatalog()
    : mHoveredLotId(0),
      mCanceled(false),
      mCatalogNeighborhood(nullptr)
{
}

// 0x68ac46
cTSUserToolMoveLotToCatalog::~cTSUserToolMoveLotToCatalog()
{
    if (mCatalogNeighborhood != nullptr) {
        mCatalogNeighborhood->Release();
    }
}

// 0x68aca7
cTSUserToolMoveLotToCatalog *__cdecl cTSUserToolMoveLotToCatalog::Create()
{
    return new cTSUserToolMoveLotToCatalog();
}

// 0x68add1
bool cTSUserToolMoveLotToCatalog::Init(uint32_t a1)
{
    cTSNHoodUserToolBase::Init(a1);
    cITSGlobals *const globals = TSGlobals();
    if (globals->GetGameStateController() != nullptr) {
        auto *const hoodInfo =
            As<ifaces::cITSGameStateController>(globals->GetGameStateController())->GetNeighborhoodInfo();
        if (hoodInfo != nullptr) {
            mIsUniversityHood = (hoodInfo->GetKind() == kHoodKindUniversity);
        }
    }
    AssignSlot(mCatalogNeighborhood, globals->GetNeighborhood());
    mSceneGraphWin->SetCursorAtPriority(kCursorMoveToCatalog, 0);
    return true;
}

// folded 0x68682e (not hooked)
bool cTSUserToolMoveLotToCatalog::Shutdown()
{
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursorAtPriority(0, 0);
    }
    return cTSNHoodUserToolBase::Shutdown();
}

// folded 0x686678 (not hooked)
uint32_t cTSUserToolMoveLotToCatalog::UnidentifiedSlot10(uint32_t a1, uint32_t)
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
bool cTSUserToolMoveLotToCatalog::UnidentifiedSlot14()
{
    return mCanceled;
}

// 0x68acdc
uint32_t cTSUserToolMoveLotToCatalog::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x68ae38
uint32_t cTSUserToolMoveLotToCatalog::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    if (eventType == 3) {
        int32_t lotId = 0;
        if (!PickLot(pos, &lotId)) {
            lotId = 0;
        }
        if (lotId != mHoveredLotId) {
            RemoveLotHighlight(mHoveredLotId);
            cRZString style;
            if (lotId != 0 && GetLotHighlightStyle(lotId, &style)) {
                AddLotHighlight(lotId, &style);
            }
        }
        mHoveredLotId = lotId;
        return 1;
    }
    if (eventType == 4) {
        cRZString unusedName;
        int32_t lotId = 0;
        if (PickLotWithName(pos, &lotId, &unusedName)) {
            ConfirmAndMoveLotToCatalog(lotId);
        }
        return 1;
    }
    return 0;
}

// 0x68ace2
bool __stdcall cTSUserToolMoveLotToCatalog::GetLotHighlightStyle(int32_t lotId, cRZString *outStyle)
{
    outStyle->mString.clear();
    cITSGlobals *const globals = TSGlobals();
    cITSNeighborhood *const hood = globals->GetNeighborhood();
    if (hood == nullptr) {
        return false;
    }
    auto *const lot = static_cast<cITSLotInfo *>(hood->GetLot(lotId));
    if (lot == nullptr) {
        return false;
    }

    if (!lot->HasLotResources()) {
        outStyle->mString.assign("NotOKLotHighlight");
        return true;
    }
    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    if (baseLotInfo->HasFlags(kLotFlagNoCatalogMove)) {
        outStyle->mString.assign("NotOKLotHighlight");
        return true;
    }
    auto *const familyMgr = As<cITSFamilyManager>(globals->GetFamilyManager());
    cITSFamily *const family = familyMgr->FindFamilyByLot(lotId);
    if (family != nullptr && family->GetHomeLot() != family->GetBusinessLot()) {
        outStyle->mString.assign("NotOKLotHighlight");
        return true;
    }

    const uint32_t lotType = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo())->GetLotType();
    if (lotType == kLotTypeCommunity) {
        outStyle->mString.assign("CommunityLotHighlight");
    } else if (lotType == kLotTypeDorm) {
        outStyle->mString.assign("DormLotHighlight");
    } else {
        outStyle->mString.assign("ResidentialLotHighlight");
    }
    return true;
}

// 0x68af29
void cTSUserToolMoveLotToCatalog::ConfirmAndMoveLotToCatalog(int32_t lotId)
{
    auto *const lot = static_cast<cITSLotInfo *>(mCatalogNeighborhood->GetLot(lotId));
    if (lot == nullptr) {
        return;
    }

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *const dialogView = As<cIMainToolbarDialogIconView>(toolbar);
    cRZAutoRefCount<cIGZUnknown> icon;
    ui_image::LoadUIImageResource(kCatalogIconInstance, kUIImageIid, icon.AsPPVoid(), kUIImageGroup);

    cRZString emptyTitle;
    if (!lot->HasLotResources()) {
        cTSString body;
        body.Construct(kStrTableMoveCatalog, kStrEntryNoResources, kStringGroupUI, cTSString::kStringTableType);
        dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), 0, 0, icon.Get());
        body.Destruct();
        return;
    }

    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(lot->GetBaseLotInfo());
    if (baseLotInfo->HasFlags(kLotFlagNoCatalogMove)) {
        cTSString body;
        body.Construct(kStrTableBusiness, kStrEntryBlockedBusiness, kStringGroupUI, cTSString::kStringTableType);
        dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), 0, 0, icon.Get());
        body.Destruct();
        return;
    }

    if (lot->GetLotType() == kLotTypeApartmentBase && lot->GetConnectionCount() > 0) {
        cTSString body;
        body.Construct(kStrTableBusiness, kStrEntryBlockedApartmentBase, kStringGroupUI, cTSString::kStringTableType);
        dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), 0, 0, icon.Get());
        body.Destruct();
        return;
    }

    auto *const familyMgr = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    cITSFamily *const family = familyMgr->FindFamilyByLot(lotId);

    cTSString rawFmt;
    rawFmt.Construct(kStrTableMoveCatalog, kStrEntryConfirmLot, kStringGroupUI, cTSString::kStringTableType);
    cRZString fmt(rawFmt.mString);
    rawFmt.Destruct();

    cRZString body;
    body.Sprintf(fmt.Data(), static_cast<const cIGZString *>(lot->GetBaseName())->Data());
    cRZString fullBody(body);

    if (family != nullptr) {
        if (family->GetHomeLot() != family->GetBusinessLot()) {
            auto *const bizLot = static_cast<cITSLotInfo *>(
                mCatalogNeighborhood->GetLot(static_cast<int32_t>(family->GetBusinessLot())));
            cRZString bizBody;
            if (bizLot != nullptr) {
                cTSString bizFmt;
                bizFmt.Construct(kStrTableBusiness, kStrEntryFamilyWithBusiness, kStringGroupUI,
                                 cTSString::kStringTableType);
                bizBody.Sprintf(bizFmt.mString.Data(), family->GetName()->Data(),
                                static_cast<const cIGZString *>(bizLot->GetBaseName())->Data());
                bizFmt.Destruct();
            } else {
                cTSString bizFmt;
                bizFmt.Construct(kStrTableBusiness, kStrEntryFamilyWithMissingBusiness, kStringGroupUI,
                                 cTSString::kStringTableType);
                bizBody.Sprintf(bizFmt.mString.Data(), family->GetName()->Data());
                bizFmt.Destruct();
            }
            dialogView->ShowDialog(bizBody.AsInterface(), toolbar->GetGameTitle()->AsInterface(), 0, 0, nullptr);
            return;
        }

        cRZString famFmt;
        if (mIsUniversityHood) {
            cTSString univFmt;
            univFmt.Construct(kStrTableUniversity, kStrEntryConfirmUnivFamily, kStringGroupUI,
                              cTSString::kStringTableType);
            famFmt.mString.assign(univFmt.mString.mString);
            univFmt.Destruct();
        } else {
            cTSString stdFmt;
            stdFmt.Construct(kStrTableMoveCatalog, kStrEntryConfirmFamily, kStringGroupUI,
                             cTSString::kStringTableType);
            famFmt.mString.assign(stdFmt.mString.mString);
            stdFmt.Destruct();
        }
        cRZString famBody;
        famBody.Sprintf(famFmt.Data(), family->GetName()->Data());
        fullBody.mString.append(famBody.mString);
    }

    if (dialogView->ShowDialog(fullBody.AsInterface(), emptyTitle.AsInterface(), kDialogFlagsYesNo, 0, icon.Get()) ==
        kDialogYes) {
        cRZAutoRefCount<cIGZMessage2Standard> msg;
        if (auto *const raw = new cRZMessage2Standard()) {
            msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
        }
        if (msg) {
            msg->SetType(kMsgMoveLotToCatalog);
            msg->SetData1(kMsgMoveLotToCatalogData1);
            cRZString *const nameCopy = new cRZString(*static_cast<const cRZString *>(lot->GetBaseName()));
            msg->SetString(nameCopy != nullptr ? nameCopy->AsInterface() : nullptr);
            auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
            server->MessagePost(msg.Get(), false);
        }
        auto *const uiMgr = static_cast<cITSUIServiceManager *>(GetUIServiceManager());
        auto *const svc2 = As<cICatalogUIServiceView>(uiMgr->GetService2());
        As<cICatalogUISubObjectView>(svc2->GetSubObject(0x10u))->TriggerRefresh();
    }
}

// ---- Adapters ---------------------------------------------------------------------------------------------------

cTSUserToolMoveLotToCatalog *__fastcall cTSUserToolMoveLotToCatalogAdapters::Construct(
    cTSUserToolMoveLotToCatalog *self, void *)
{
    return new (self) cTSUserToolMoveLotToCatalog();
}

void __fastcall cTSUserToolMoveLotToCatalogAdapters::Destruct(cTSUserToolMoveLotToCatalog *self, void *)
{
    self->cTSUserToolMoveLotToCatalog::~cTSUserToolMoveLotToCatalog();
}

cTSUserToolMoveLotToCatalog *__fastcall cTSUserToolMoveLotToCatalogAdapters::DeletingDestructor(
    cTSUserToolMoveLotToCatalog *self, void *, uint32_t flags)
{
    self->cTSUserToolMoveLotToCatalog::~cTSUserToolMoveLotToCatalog();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolMoveLotToCatalog));
    return self;
}

bool __fastcall cTSUserToolMoveLotToCatalogAdapters::Init(cTSUserToolMoveLotToCatalog *self, void *, uint32_t a1)
{
    return self->cTSUserToolMoveLotToCatalog::Init(a1);
}

uint32_t __fastcall cTSUserToolMoveLotToCatalogAdapters::UnidentifiedSlot15(cTSUserToolMoveLotToCatalog *self, void *)
{
    return self->cTSUserToolMoveLotToCatalog::UnidentifiedSlot15();
}

uint32_t __fastcall cTSUserToolMoveLotToCatalogAdapters::OnMouseEventInternal(cTSUserToolMoveLotToCatalog *self,
                                                                              void *, uint32_t flags,
                                                                              uint32_t eventType, const int32_t *pos)
{
    return self->cTSUserToolMoveLotToCatalog::OnMouseEventInternal(flags, eventType, pos);
}

void __fastcall cTSUserToolMoveLotToCatalogAdapters::ConfirmAndMoveLotToCatalog(cTSUserToolMoveLotToCatalog *self,
                                                                                void *, int32_t lotId)
{
    self->cTSUserToolMoveLotToCatalog::ConfirmAndMoveLotToCatalog(lotId);
}
