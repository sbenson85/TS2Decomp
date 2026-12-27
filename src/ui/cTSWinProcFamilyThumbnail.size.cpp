// cTSWinProcFamilyThumbnail (src/ui/cTSWinProcFamilyThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcFamilyThumbnail.h"

#include "game/vtable.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ui/NeighborhoodDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"

#pragma comment(linker, "/alternatename:_cTSWinProcFamilyThumbnail_Constructor=??0cTSWinProcFamilyThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcFamilyThumbnail_Destructor=??1cTSWinProcFamilyThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyThumbnail_vftable=??_7cTSWinProcFamilyThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcFamilyThumbnail_face_vftable=??_7cTSWinProcFamilyThumbnail@@6BcITSWinProcFamilyThumbnail@@@")

cTSWinProcFamilyThumbnail::cTSWinProcFamilyThumbnail() {}

cTSWinProcFamilyThumbnail::~cTSWinProcFamilyThumbnail() noexcept {}

bool cTSWinProcFamilyThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcFamilyThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcFamilyThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcFamilyThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kFrame, cIGZWinBitmap::kIID, mFrame.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (mFrame) mFrame->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    if (cITSGlobals *const globals = TSGlobals()) mFamilies = As<cITSFamilyManager>(globals->GetFamilyManager());
    const nhood_ui::UIServicesRef services;
    if (services.Get()) mThumbnails = As<cITSUIThumbnailService>(services.Get()->GetService3());
    return true;
}

bool cTSWinProcFamilyThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mFrame = nullptr;
    mMask = nullptr;
    mFamilies = nullptr;
    mThumbnails = nullptr;
    return true;
}

bool cTSWinProcFamilyThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (static_cast<uint32_t>(message->param1) != kButtonClicked || message->param2 != kButton) return false;
    // The window's user data is the window to tell.
    if (mWindow && mWindow->GetUserData()) {
        SendWindowMessageValues(reinterpret_cast<ifaces::cIGZWin *>(mWindow->GetUserData()), WindowMessage::kCommand,
                                kFamilyClicked, mWindow->GetID(), mFamilyId);
        nhood_ui::PostMessage(nhood_ui::NewMessage(kFamilyClicked));
    }
    return true;
}

void cTSWinProcFamilyThumbnail::SetFamily(uint32_t familyId)
{
    mFamilyId = familyId;
    if (!mWindow) return;
    cITSFamily *const family = mFamilies ? mFamilies->GetFamily(static_cast<int32_t>(familyId)) : nullptr;
    if (!family) {
        mWindow->Hide();
        return;
    }
    mWindow->SetVisible(1);
    if (mButton) mButton->SetTooltip(family->GetName());
    if (mPicture && mThumbnails) ShowPicture();
}

void cTSWinProcFamilyThumbnail::ShowPicture()
{
    cIGZWin *const window = static_cast<cIGZWin *>(mPicture->GetWindow());
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!mThumbnails->GetFittedFamilyThumbnail(mFamilyId, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid,
                                               picture.AsPPVoid())) {
        return;
    }
    if (mMask) ui_image::ApplyAlphaMask(mMask.Get(), picture.Get());
    mPicture->SetImage(As<cIGZLegacyImage>(picture.Get()));
}

void cTSWinProcFamilyThumbnail::SetSelected(bool selected)
{
    mSelected = selected;
    if (mWindow) FindChildAndSetEnabled(mWindow.Get(), kButton, selected);
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcFamilyThumbnailAdapters;

Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::SetFamily(Face *face, void *, uint32_t familyId)
{
    static_cast<Self *>(face)->Self::SetFamily(familyId);
}
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
