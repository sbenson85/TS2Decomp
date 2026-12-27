// The cells of the grids of people in the windows of a Sim's own business (src/ui/cTSWinProcSimThumbnail.h).
#include "ui/cTSWinProcSimThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cITSNeighborManager.h"
#include "ifaces/cITSPerson.h"
#include "misc/UtilitiesD.h"
#include "misc/UtilitiesE.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/NeighborQueries.h"
#include "ts/TSNeighborhoodHelpers.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSObject.h"
#include "ui/BusinessUIHelpers.h"
#include "ui/NeighborLookup.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cIGZWinMessageFilter.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <cstdlib>

#pragma comment(linker, "/alternatename:_cTSWinProcSimThumbnail_Destructor=??1cTSWinProcSimThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSimThumbnail_vftable=??_7cTSWinProcSimThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcEmployeeThumbnail_vftable=??_7cTSWinProcEmployeeThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomerThumbnail_Constructor=??0cTSWinProcCustomerThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCustomerThumbnail_Destructor=??1cTSWinProcCustomerThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCustomerThumbnail_vftable=??_7cTSWinProcCustomerThumbnail@@6B@")

namespace {

cITSMainToolbar *MainToolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }

} // namespace

// ---- cTSWinProcSimThumbnail ------------------------------------------------------------------------------------------

cTSWinProcSimThumbnail::cTSWinProcSimThumbnail() {}

cTSWinProcSimThumbnail::~cTSWinProcSimThumbnail() noexcept {}

bool cTSWinProcSimThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = window;
    mWindow->SetFlag(cGZWin::kFlagTimerWindow, 1);
    return cRZWinProc4::OnGenMessage5(window, message);
}

bool cTSWinProcSimThumbnail::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mWindow = nullptr;
    mMask = nullptr;
    return cRZWinProc4::OnGenMessage6(window, message);
}

bool cTSWinProcSimThumbnail::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    const bool click = message->param1 == kCommandButtonClick;
    const bool clickR = message->param1 == kCommandButtonClickR;
    if ((click || clickR) && (message->param2 == kAwayButton || message->param2 == kOnLotButton)) {
        PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand,
                               click ? kCommandNeighbor : kCommandNeighborR, static_cast<uint32_t>(mNeighborId),
                               mWindow->GetID());
    }
    return cRZWinProc4::OnCommand(window, message);
}

bool cTSWinProcSimThumbnail::OnTick(ifaces::cIGZWin *window)
{
    if (mLotNumber != business_ui::CurrentLotNumber()) {
        mWindow->SetFlag(cGZWin::kFlagTimerWindow, 0);
    } else if (mWindow && mWindow->IsVisible()) {
        const bool followed = mPersonDataId != 0 && mPersonDataId == MainToolbar()->GetFollowedObject();
        SetChildFlagNotify(mWindow.Get(), kFollowedMark, followed, 0);
    }
    return cRZWinProc4::OnTick(window);
}

void cTSWinProcSimThumbnail::Update()
{
    if (mLotNumber != business_ui::CurrentLotNumber()) return;
    ifaces::cITSPerson *const person = PersonOfNeighbor(NeighborById(mNeighborId));
    const bool onLot = person && As<cTSObject>(person->GetSimObject())->IsAvailable();
    if (!onLot) {
        cITSMainToolbar *const toolbar = MainToolbar();
        SetChildFlagNotify(mWindow.Get(), kFollowedMark, 0, 0);
        if (mPersonDataId != 0 && mPersonDataId == toolbar->GetFollowedObject()) toolbar->SetFollowedPerson(nullptr, false);
    }
    if (mWindow && mWindow->GetChildWindowFromIDRecursive(kOnLotButton)) {
        SetChildFlagNotify(mWindow.Get(), kAwayButton, !onLot, 0);
        SetChildFlagNotify(mWindow.Get(), kOnLotButton, onLot, 0);
        SetChildFlagNotify(mWindow.Get(), kOnLotMark, onLot, 0);
    }
}

void cTSWinProcSimThumbnail::SetNeighbor(int32_t neighborId, int32_t lotNumber)
{
    mPersonDataId = 0;
    mNeighborId = neighborId;
    mLotNumber = lotNumber;
}

void cTSWinProcSimThumbnail::ShowPicture()
{
    auto *const neighbor = As<cITSNeighbor>(TSGlobals()->GetNeighborManager()->GetNeighbor(mNeighborId, 1));
    if (!neighbor) return;
    mPersonDataId = neighbor->GetPersonDataId();

    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) {
        if (!mMask) picture->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
        cRZAutoRefCount<cIGZBuffer> image;
        if (mMask) {
            auto *const thumbnails = As<cITSUIThumbnailService>(GetUIServiceManager()->GetService3());
            if (thumbnails->GetScaledSimThumbnail(neighbor->GetPersonDataId(), mMask->GetWidth(), mMask->GetHeight(),
                                                  cIGZBuffer::kIid, image.AsPPVoid(), true, true))
                ui_image::ApplyAlphaMask(mMask.Get(), image.Get());
        }
        picture->SetImage(As<cIGZLegacyImage>(image.Get()));
    }

    cRZString name;
    neighbor->BuildDisplayName(&name);
    for (const uint32_t id : {kAwayButton, kOnLotButton}) {
        cRZAutoRefCount<cIGZWinBtn> button;
        if (mWindow->GetChildInterfaceRecursive(id, cIGZWinBtn::kIID, button.AsPPVoid())) button->SetTooltip(&name);
    }
    Update();
}

void cTSWinProcSimThumbnail::SetSelected(bool selected)
{
    FindChildAndSetEnabled(mWindow.Get(), kAwayButton, selected);
    FindChildAndSetEnabled(mWindow.Get(), kOnLotButton, selected);
}

bool cTSWinProcSimThumbnail::AddChildFilter(uint32_t id, cIGZWinMessageFilter *filter)
{
    if (!mWindow) return false;
    auto *const child = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(id));
    return child && child->AddMessageHook(filter);
}

bool cTSWinProcSimThumbnail::RemoveChildFilter(uint32_t id, cIGZWinMessageFilter *filter)
{
    if (!mWindow) return false;
    auto *const child = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(id));
    return child && child->RemoveMessageHook(filter);
}

// ---- cTSWinProcEmployeeThumbnail -------------------------------------------------------------------------------------

cTSWinProcEmployeeThumbnail::cTSWinProcEmployeeThumbnail() {}

// ---- cTSWinProcCustomerThumbnail -------------------------------------------------------------------------------------

cTSWinProcCustomerThumbnail::cTSWinProcCustomerThumbnail() {}

cTSWinProcCustomerThumbnail::~cTSWinProcCustomerThumbnail() noexcept {}

bool cTSWinProcCustomerThumbnail::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    mBusiness = nullptr;
    return cTSWinProcSimThumbnail::OnGenMessage6(window, message);
}

void cTSWinProcCustomerThumbnail::Update()
{
    cTSWinProcSimThumbnail::Update();
    int32_t loyalty = 0;
    if (mBusiness) {
        if (const BusinessRecord *const customer = mBusiness->FindRecordMutable(static_cast<int16_t>(mNeighborId)))
            loyalty = customer->mLoyaltyStars;
    }
    const int32_t stars = std::abs(loyalty);
    for (int32_t star = 1; star <= kStars; ++star)
        SetChildFlagNotify(mWindow.Get(), kBadStars | star, loyalty < 0 && star <= stars, 0);
    for (int32_t star = 1; star <= kStars; ++star)
        SetChildFlagNotify(mWindow.Get(), kGoodStars | star, loyalty >= 0 && star <= stars, 0);
}

void cTSWinProcCustomerThumbnail::SetNeighbor(int32_t neighborId, int32_t lotNumber)
{
    cTSWinProcSimThumbnail::SetNeighbor(neighborId, lotNumber);
    GetLotBusinessInfo(mBusiness.AsOut(), static_cast<uint32_t>(mLotNumber));
}
