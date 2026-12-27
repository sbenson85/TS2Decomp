#include "ts/cTSUserToolEvictFamily.h"

#include "app/AppInit.h"
#include "game/vtable.h"
#include "gz/cGZMessageServer2.h"
#include "gz/cIGZFrameWork.h"
#include "gz/cIGZMessage2Standard.h"
#include "gz/cRZAutoRefCount.h"
#include "ifaces/cITSGameStateController.h"
#include "ifaces/cITSNeighborhoodInfo.h"
#include "ifaces/cITSPersistSystem.h"
#include "rz/RZAutoRef.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/RZMessageServer.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cGZAllocatorService.h"
#include "rz/cRZMessage2Standard.h"
#include "rz/cRZString.h"
#include "simantics/ServiceRefVector.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSBaseLotInfo.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSLotInfo.h"
#include "ts/cTSNeighborhood.h"
#include "ts/cTSString.h"
#include "ts/cTSUserToolPlaceLotBase.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSWinSceneGraph.h"

#include <new>

namespace {

constexpr uint32_t kMsgEvictToolMode = 0x6ce2f90bu;
constexpr uint32_t kMsgCancelToolTrigger = 0x8ca297e2u;
constexpr uint32_t kMsgCancelTool = 0xac4dffc4u;
constexpr uint32_t kMsgCancelToolData1 = 0x89628273u;
constexpr uint32_t kMsgEvictFamily = 0xec1aac03u;
constexpr uint32_t kMsgEvictFamilyData1 = 0x1008u;
constexpr uint32_t kMsgRefreshApartments = 0xe3u;

constexpr uint32_t kCursorEvict = 0x32u;
constexpr uint32_t kCursorEvictUniversity = 0x33u;
constexpr uint32_t kDialogYes = 0x5301814cu;
constexpr uint32_t kDialogFlagsYesNo = 3u;

constexpr uint32_t kPersistSystemServiceId = 0x056b906eu;
constexpr uint32_t kPersistSystemIid = 0x9af5e924u;
constexpr uint32_t kLotEditorRecordType = 0x45585069u; // 'EXPi'

constexpr uint32_t kStringGroupUI = 0x7f3a262au;
constexpr uint16_t kStrTableExpiBlocked = 0x82u;
constexpr uint16_t kStrEntryExpiBlocked = 0x10u;
constexpr uint16_t kStrTableEvictConfirm = 0x83u;
constexpr uint16_t kStrEntryEvictConfirm = 0x13u;
constexpr uint16_t kStrTableUniversity = 0xc9u;
constexpr uint16_t kStrEntryUnivEvictConfirm = 4u;
constexpr uint16_t kStrEntryUnivExpiBlocked = 0x11u;
constexpr uint16_t kStrEntryUnivGreekConfirm = 0x1eu;
constexpr uint16_t kStrTableBusiness = 0xd2u;
constexpr uint16_t kStrEntryBizOwner = 0x12u;
constexpr uint16_t kStrEntryBizOwnerNoLot = 0x1eu;

constexpr uint32_t kEvictIconDefault = 0xccc30311u;
constexpr uint32_t kEvictIconOption6 = 0xccc30310u;
constexpr uint32_t kEvictIconUniversity = 0xccc30325u;
constexpr uint32_t kUIImageIid = 0x20732180u;
constexpr uint32_t kUIImageGroup = 0x499db772u;

constexpr uint32_t kHoodKindUniversity = 2u;
constexpr uint32_t kLotTypeCommunity = 1u;
constexpr uint32_t kLotTypeDorm = 2u;
constexpr uint32_t kLotTypeGreek = 3u;
constexpr uint32_t kLotTypeApartmentBase = 8u;
constexpr uint32_t kOptionIndexEvictIcon = 6u;
constexpr uint32_t kSubObjectIndexEvictRefresh = 8u;

// Local typed views for cITSMainToolbar slot 82 and cTSUIServiceManager::GetService2 sub-objects.
class cIMainToolbarEvictDialogView : public vtable_detail::Pad<82> {
public:
    virtual uint32_t ShowDialog(const cIGZString *body, const cIGZString *title, uint32_t flags, uint32_t d,
                                cIGZUnknown *icon) = 0; // slot 82 (+0x148)
};

class cIEvictUIServiceView : public vtable_detail::Pad<13> {
public:
    virtual cIGZUnknown *GetApartmentPicker() = 0;          // slot 13 (+0x34)
    virtual void Unidentified14() = 0;                      // slot 14
    virtual void Unidentified15() = 0;                      // slot 15
    virtual void Unidentified16() = 0;                      // slot 16
    virtual void Unidentified17() = 0;                      // slot 17
    virtual void Unidentified18() = 0;                      // slot 18
    virtual cIGZUnknown *GetSubObject(uint32_t index) = 0;  // slot 19 (+0x4c)
};

class cIEvictApartmentPickerView : public vtable_detail::Pad<4> {
public:
    virtual int32_t PickApartment(int32_t lotId, uint32_t a1, uint32_t a2) = 0; // slot 4 (+0x10)
    virtual void Dismiss() = 0;                                                 // slot 5 (+0x14)
};

class cIEvictUISubObjectView : public vtable_detail::Pad<4> {
public:
    virtual void TriggerRefresh() = 0; // slot 4 (+0x10)
};

struct PersistRefGuard {
    RZAutoRef &mRef;
    ~PersistRefGuard() noexcept { mRef.ReleaseObject(); }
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

// 0x689fda
cTSUserToolEvictFamily::cTSUserToolEvictFamily()
    : mHoveredLotId(0),
      mCanceled(false),
      mIsUniversity(false),
      mEvictNeighborhood(nullptr),
      mEvictFamilyManager(nullptr),
      mApartmentPicker(nullptr)
{
}

// 0x68a020
cTSUserToolEvictFamily::~cTSUserToolEvictFamily()
{
    if (mApartmentPicker != nullptr) {
        mApartmentPicker->Release();
    }
    if (mEvictFamilyManager != nullptr) {
        mEvictFamilyManager->Release();
    }
    if (mEvictNeighborhood != nullptr) {
        mEvictNeighborhood->Release();
    }
}

// 0x68a803
cTSUserToolEvictFamily *__cdecl cTSUserToolEvictFamily::Create()
{
    return new cTSUserToolEvictFamily();
}

// 0x68a971
bool cTSUserToolEvictFamily::Init(uint32_t a1)
{
    cTSNHoodUserToolBase::Init(a1);
    cITSGlobals *const globals = TSGlobals();
    AssignSlot(mEvictFamilyManager, As<cITSFamilyManager>(globals->GetFamilyManager()));
    AssignSlot(mEvictNeighborhood, globals->GetNeighborhood());
    if (globals->GetGameStateController() != nullptr) {
        auto *const hoodInfo = As<ifaces::cITSGameStateController>(globals->GetGameStateController())->GetNeighborhoodInfo();
        if (hoodInfo != nullptr) {
            mIsUniversity = (hoodInfo->GetKind() == kHoodKindUniversity);
        }
    }
    cTSUserToolPlaceLotBase::PostNeighborhoodMessage(kMsgEvictToolMode, 3, 0, 0);
    return true;
}

// 0x68abbc
bool cTSUserToolEvictFamily::Shutdown()
{
    cTSUserToolPlaceLotBase::PostNeighborhoodMessage(kMsgEvictToolMode, 0, 0, 0);
    AssignSlot(mEvictFamilyManager, static_cast<cITSFamilyManager *>(nullptr));
    if (mSceneGraphWin != nullptr) {
        mSceneGraphWin->SetCursorAtPriority(0, 0);
    }
    if (mApartmentPicker != nullptr) {
        As<cIEvictApartmentPickerView>(mApartmentPicker)->Dismiss();
        AssignSlot(mApartmentPicker, static_cast<cIGZUnknown *>(nullptr));
    }
    return cTSNHoodUserToolBase::Shutdown();
}

// 0x68a9f1
uint32_t cTSUserToolEvictFamily::UnidentifiedSlot10(uint32_t a1, uint32_t)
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
    if (mApartmentPicker != nullptr) {
        As<cIEvictApartmentPickerView>(mApartmentPicker)->Dismiss();
    }
    return 1;
}

// folded 0x6865bc (4 B, not hooked)
bool cTSUserToolEvictFamily::UnidentifiedSlot14()
{
    return mCanceled;
}

// 0x68a838
uint32_t cTSUserToolEvictFamily::UnidentifiedSlot15()
{
    return kClassId;
}

// 0x68aab1
uint32_t cTSUserToolEvictFamily::OnMouseEventInternal(uint32_t, uint32_t eventType, const int32_t *pos)
{
    const uint32_t cursorId = mIsUniversity ? kCursorEvictUniversity : kCursorEvict;
    if (eventType == 3) {
        int32_t lotId = 0;
        PickLot(pos, &lotId);
        mSceneGraphWin->SetCursorAtPriority(cursorId, 0);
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
        mSceneGraphWin->SetCursor(cursorId);
        cRZString unusedName;
        int32_t lotId = 0;
        if (PickLotWithName(pos, &lotId, &unusedName)) {
            ConfirmAndEvictFamily(lotId);
        }
        return 1;
    }
    return 0;
}

// 0x68a0ad
void cTSUserToolEvictFamily::ConfirmAndEvictFamily(int32_t lotId)
{
    cITSLotInfo *apartmentBaseLot = nullptr;
    auto *lot = static_cast<cITSLotInfo *>(mEvictNeighborhood->GetLot(lotId));
    if (lot == nullptr) {
        return;
    }
    cITSFamily *family = mEvictFamilyManager->FindFamilyByLot(lotId);
    if (family == nullptr) {
        if (lot->GetLotType() != kLotTypeApartmentBase) {
            return;
        }
        const int32_t connCount = lot->GetConnectionCount();
        if (connCount == 0) {
            return;
        }
        if (connCount == 1) {
            apartmentBaseLot = lot;
            lotId = lot->GetConnectionUnidentified0(0);
            lot = static_cast<cITSLotInfo *>(mEvictNeighborhood->GetLot(lotId));
            if (lot == nullptr) {
                return;
            }
            family = mEvictFamilyManager->FindFamilyByLot(lotId);
            if (family == nullptr) {
                return;
            }
        } else {
            auto *const uiMgr = static_cast<cITSUIServiceManager *>(GetUIServiceManager());
            if (uiMgr != nullptr && uiMgr->GetService2() != nullptr) {
                auto *const svc2 = As<cIEvictUIServiceView>(uiMgr->GetService2());
                AssignSlot(mApartmentPicker, svc2->GetApartmentPicker());
            }
            if (mApartmentPicker != nullptr) {
                lotId = As<cIEvictApartmentPickerView>(mApartmentPicker)->PickApartment(lotId, 0, 2);
                if (lotId == 0) {
                    return;
                }
                apartmentBaseLot = lot;
                lot = static_cast<cITSLotInfo *>(mEvictNeighborhood->GetLot(lotId));
                if (lot == nullptr) {
                    return;
                }
                family = mEvictFamilyManager->FindFamilyByLot(lotId);
                if (family == nullptr) {
                    return;
                }
            }
        }
    }

    auto *const toolbar = static_cast<cITSMainToolbar *>(GetCachedSingletonB());
    auto *const dialogView = As<cIMainToolbarEvictDialogView>(toolbar);

    const uint32_t opt6 = appinit::IsOptionSet(kOptionIndexEvictIcon);
    uint32_t iconResId = kEvictIconDefault;
    if (mIsUniversity) {
        iconResId = kEvictIconUniversity;
    } else if (static_cast<uint8_t>(opt6) != 0) {
        iconResId = kEvictIconOption6;
    }
    cRZAutoRefCount<cIGZUnknown> icon;
    ui_image::LoadUIImageResource(iconResId, kUIImageIid, icon.AsPPVoid(), kUIImageGroup);

    RZAutoRef persistRef{nullptr};
    if (cIGZFrameWork *const fw = RZFramework()) {
        fw->GetSystemService(kPersistSystemServiceId, kPersistSystemIid, &persistRef.mObject);
    }
    PersistRefGuard persistGuard{persistRef};

    if (persistRef.mObject != nullptr) {
        ServiceBlockVector found{};
        cRZString lotName(*lot->GetName());
        auto *const persist = As<ifaces::cITSPersistSystem>(persistRef.mObject);
        const uint32_t groupId = persist->GetGroupIdForPath(lot->GetName());
        const bool hasExpi = persist->ListKeys(&found, groupId, kLotEditorRecordType) != 0;
        if (hasExpi) {
            cRZString emptyTitle;
            cTSString body;
            body.Construct(kStrTableExpiBlocked, kStrEntryExpiBlocked, kStringGroupUI, cTSString::kStringTableType);
            if (mIsUniversity) {
                cTSString univBody;
                univBody.Construct(kStrTableUniversity, kStrEntryUnivExpiBlocked, kStringGroupUI,
                                   cTSString::kStringTableType);
                body.Assign(&univBody);
                univBody.Destruct();
            }
            if (toolbar != nullptr) {
                dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), 0, 0, icon.Get());
            }
            body.Destruct();
            if (found.mFirst != nullptr) {
                const uint32_t cap = static_cast<uint32_t>(
                    (static_cast<const uint8_t *>(found.mEnd) - static_cast<const uint8_t *>(found.mFirst)) >> 4);
                FreeThroughAllocatorService(found.mFirst, cap);
            }
            return;
        }
        if (family->GetBusinessLot() != family->GetHomeLot()) {
            cITSNeighborhood *const hoodRef = TSGlobals()->GetNeighborhood();
            auto *const bizLot =
                static_cast<cITSLotInfo *>(hoodRef->GetLot(static_cast<int32_t>(family->GetBusinessLot())));
            cRZString body;
            if (bizLot != nullptr) {
                cTSString fmtStr;
                fmtStr.Construct(kStrTableBusiness, kStrEntryBizOwner, kStringGroupUI, cTSString::kStringTableType);
                body.Sprintf(fmtStr.mString.Data(), family->GetName()->Data(),
                             static_cast<const cIGZString *>(bizLot->GetBaseName())->Data());
                fmtStr.Destruct();
            } else {
                cTSString fmtStr;
                fmtStr.Construct(kStrTableBusiness, kStrEntryBizOwnerNoLot, kStringGroupUI, cTSString::kStringTableType);
                body.Sprintf(fmtStr.mString.Data(), family->GetName()->Data());
                fmtStr.Destruct();
            }
            dialogView->ShowDialog(body.AsInterface(), toolbar->GetGameTitle()->AsInterface(), 0, 0, nullptr);
            if (found.mFirst != nullptr) {
                const uint32_t cap = static_cast<uint32_t>(
                    (static_cast<const uint8_t *>(found.mEnd) - static_cast<const uint8_t *>(found.mFirst)) >> 4);
                FreeThroughAllocatorService(found.mFirst, cap);
            }
            return;
        }
        if (found.mFirst != nullptr) {
            const uint32_t cap = static_cast<uint32_t>(
                (static_cast<const uint8_t *>(found.mEnd) - static_cast<const uint8_t *>(found.mFirst)) >> 4);
            FreeThroughAllocatorService(found.mFirst, cap);
        }
    }

    const uint32_t lotType = lot->GetLotType();
    cRZString emptyTitle;
    cRZString body;
    if (lotType == kLotTypeGreek) {
        cTSString greekStr;
        greekStr.Construct(kStrTableUniversity, kStrEntryUnivGreekConfirm, kStringGroupUI,
                           cTSString::kStringTableType);
        body.mString.assign(greekStr.mString.mString);
        greekStr.Destruct();
    } else {
        cTSString rawFmt;
        rawFmt.Construct(kStrTableEvictConfirm, kStrEntryEvictConfirm, kStringGroupUI, cTSString::kStringTableType);
        cRZString fmt(rawFmt.mString);
        rawFmt.Destruct();
        if (mIsUniversity) {
            cTSString univFmt;
            univFmt.Construct(kStrTableUniversity, kStrEntryUnivEvictConfirm, kStringGroupUI,
                              cTSString::kStringTableType);
            fmt.mString.assign(univFmt.mString.mString);
            univFmt.Destruct();
        }
        body.Sprintf(fmt.Data(), family->GetName()->Data());
    }

    if (dialogView->ShowDialog(body.AsInterface(), emptyTitle.AsInterface(), kDialogFlagsYesNo, 0, icon.Get()) ==
        kDialogYes) {
        cRZAutoRefCount<cIGZMessage2Standard> msg;
        if (auto *const raw = new cRZMessage2Standard()) {
            msg.Assign(static_cast<cIGZMessage2Standard *>(raw));
        }
        if (msg) {
            msg->SetType(kMsgEvictFamily);
            msg->SetData1(kMsgEvictFamilyData1);
            cRZString *const nameCopy = new cRZString(*static_cast<const cIGZString *>(lot->GetBaseName()));
            msg->SetString(nameCopy != nullptr ? nameCopy->AsInterface() : nullptr);
            auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
            server->MessagePost(msg.Get(), false);
        }
        if (apartmentBaseLot != nullptr) {
            apartmentBaseLot->RemoveConnectionByFirst(lotId);
            cRZAutoRefCount<cIGZMessage2Standard> aptMsg;
            if (auto *const raw = new cRZMessage2Standard()) {
                aptMsg.Assign(static_cast<cIGZMessage2Standard *>(raw));
            }
            if (aptMsg) {
                aptMsg->SetType(kMsgRefreshApartments);
                aptMsg->SetData1(1);
                auto *const server = static_cast<cIGZMessageServer2 *>(GetCachedMessageServer());
                server->MessagePost(aptMsg.Get(), false);
            }
        }
        auto *const uiMgr = static_cast<cITSUIServiceManager *>(GetUIServiceManager());
        auto *const svc2 = As<cIEvictUIServiceView>(uiMgr->GetService2());
        As<cIEvictUISubObjectView>(svc2->GetSubObject(kSubObjectIndexEvictRefresh))->TriggerRefresh();
    }
}

// 0x68a83e
bool cTSUserToolEvictFamily::GetLotHighlightStyle(int32_t lotId, cRZString *outStyle)
{
    outStyle->mString.clear();
    cITSNeighborhood *const hood = TSGlobals()->GetNeighborhood();
    if (hood == nullptr) {
        return false;
    }
    cRZAutoRefCount<cITSLotInfo> lot(static_cast<cITSLotInfo *>(hood->GetLot(lotId)));
    bool canEvict = false;
    if (lot->GetLotType() == kLotTypeApartmentBase) {
        canEvict = (lot->GetConnectionCount() != 0);
    } else {
        cITSFamily *const family = mEvictFamilyManager->FindFamilyByLot(lotId);
        canEvict = (family != nullptr && family->GetHomeLot() == family->GetBusinessLot());
    }
    if (!canEvict) {
        outStyle->mString.assign("NotOKLotHighlight");
        return true;
    }
    auto *const lotAgain = static_cast<cITSLotInfo *>(hood->GetLot(lotId));
    if (lotAgain == nullptr) {
        return false;
    }
    auto *const baseLotInfo = static_cast<cITSBaseLotInfo *>(lotAgain->GetBaseLotInfo());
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

cTSUserToolEvictFamily *__fastcall cTSUserToolEvictFamilyAdapters::Construct(cTSUserToolEvictFamily *self, void *)
{
    return new (self) cTSUserToolEvictFamily();
}

void __fastcall cTSUserToolEvictFamilyAdapters::Destruct(cTSUserToolEvictFamily *self, void *)
{
    self->cTSUserToolEvictFamily::~cTSUserToolEvictFamily();
}

cTSUserToolEvictFamily *__fastcall cTSUserToolEvictFamilyAdapters::DeletingDestructor(cTSUserToolEvictFamily *self,
                                                                                      void *, uint32_t flags)
{
    self->cTSUserToolEvictFamily::~cTSUserToolEvictFamily();
    if (flags & 1) ::operator delete(self, sizeof(cTSUserToolEvictFamily));
    return self;
}

bool __fastcall cTSUserToolEvictFamilyAdapters::Init(cTSUserToolEvictFamily *self, void *, uint32_t a1)
{
    return self->cTSUserToolEvictFamily::Init(a1);
}

bool __fastcall cTSUserToolEvictFamilyAdapters::Shutdown(cTSUserToolEvictFamily *self, void *)
{
    return self->cTSUserToolEvictFamily::Shutdown();
}

uint32_t __fastcall cTSUserToolEvictFamilyAdapters::UnidentifiedSlot10(cTSUserToolEvictFamily *self, void *,
                                                                       uint32_t a1, uint32_t a2)
{
    return self->cTSUserToolEvictFamily::UnidentifiedSlot10(a1, a2);
}

uint32_t __fastcall cTSUserToolEvictFamilyAdapters::UnidentifiedSlot15(cTSUserToolEvictFamily *self, void *)
{
    return self->cTSUserToolEvictFamily::UnidentifiedSlot15();
}

uint32_t __fastcall cTSUserToolEvictFamilyAdapters::OnMouseEventInternal(cTSUserToolEvictFamily *self, void *,
                                                                         uint32_t flags, uint32_t eventType,
                                                                         const int32_t *pos)
{
    return self->cTSUserToolEvictFamily::OnMouseEventInternal(flags, eventType, pos);
}

void __fastcall cTSUserToolEvictFamilyAdapters::ConfirmAndEvictFamily(cTSUserToolEvictFamily *self, void *,
                                                                      int32_t lotId)
{
    self->cTSUserToolEvictFamily::ConfirmAndEvictFamily(lotId);
}

bool __fastcall cTSUserToolEvictFamilyAdapters::GetLotHighlightStyle(cTSUserToolEvictFamily *self, void *,
                                                                     int32_t lotId, cRZString *outStyle)
{
    return self->cTSUserToolEvictFamily::GetLotHighlightStyle(lotId, outStyle);
}
