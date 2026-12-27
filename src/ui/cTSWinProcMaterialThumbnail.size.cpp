// cTSWinProcMaterialThumbnail (src/ui/cTSWinProcMaterialThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcMaterialThumbnail.h"

#include "cas/cTSModelMaterialEntry.h"
#include "game/vtable.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZWinBtn.h"
#include "gz/cRZKeyboard.h"
#include "misc/UtilitiesD.h" // FindChildAndSetEnabled
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSCustomContentSupport.h"
#include "ts/cTSObjectSelector.h"
#include "ui/CustomContentService.h"
#include "ui/ObjectPicture.h" // GetThumbnailService
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcMaterialThumbnail_Constructor=??0cTSWinProcMaterialThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMaterialThumbnail_vftable=??_7cTSWinProcMaterialThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMaterialThumbnail_face_vftable=??_7cTSWinProcMaterialThumbnail@@6BcITSWinProcMaterialThumbnail@@@")

namespace {

// What a button's window sends about itself (WindowMessage::kCommand, param1).
constexpr int32_t kButtonClicked = 0x287259f6;
// cGZWinBtn's kNotifyClicked; 0x7c33eb acts on it with Ctrl held
constexpr int32_t kNotifyClicked = 0x287259f0;

} // namespace

cTSWinProcMaterialThumbnail::cTSWinProcMaterialThumbnail() {}

cTSWinProcMaterialThumbnail::~cTSWinProcMaterialThumbnail() noexcept {}

bool cTSWinProcMaterialThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcMaterialThumbnail::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMaterialThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcMaterialThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    return true;
}

bool cTSWinProcMaterialThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mMask = nullptr;
    mSelector = nullptr;
    mMaterial = nullptr;
    return true;
}

bool cTSWinProcMaterialThumbnail::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    switch (message->param1) {
    case kButtonClicked: return OnButton(window, message);
    case kNotifyClicked: return cRZKeyboard::AsyncKeyDown(cRZKeyboard::kControl) && RedrawPicture();
    default: return false;
    }
}

bool cTSWinProcMaterialThumbnail::OnButton(ifaces::cIGZWin *, const WindowMessage *message)
{
    if (message->param2 == kButton) {
        SetSelected(true);
        TellParent(kCommandClicked);
    }
    return true;
}

// Has the picture drawn anew instead of the stored one; false when none was stored.
bool cTSWinProcMaterialThumbnail::RedrawPicture()
{
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails || !thumbnails->RemoveObjectThumbnail(mSelector.Get(), mMaterial.Get(), nullptr)) return false;
    SetMaterial(mSelector.Get(), mMaterial.Get());
    TellParent(kCommandPictureRemoved);
    return true;
}

void cTSWinProcMaterialThumbnail::TellParent(int32_t command)
{
    if (mWindow)
        PostWindowMessageWords(static_cast<cIGZWin *>(mWindow->GetParent()), WindowMessage::kCommand, command, mIndex, 0);
}

void cTSWinProcMaterialThumbnail::SetSelected(bool selected)
{
    FindChildAndSetEnabled(mWindow.Get(), kButton, selected);
}

void cTSWinProcMaterialThumbnail::SetMaterial(cITSObjectSelector *selector, cITSModelMaterialEntry *material)
{
    if (!selector || !mWindow || !material) return;
    mSelector = selector;
    mMaterial = material;
    const CustomContentRef customContent;
    if (customContent) SetChildFlagNotify(mWindow.Get(), kCustomContentMark, customContent->IsRegistered(material), false);
    ShowTooltip();
    ShowPicture();
}

// The material's names, for the developers' cheat; players get none.
void cTSWinProcMaterialThumbnail::ShowTooltip()
{
    cRZAutoRefCount<cIGZWinBtn> button;
    if (!mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, button.AsPPVoid())) return;
    cRZString text;
    if (TSGlobals()->TestingCheatsEnabled()) {
        text.Sprintf("%s\nModel: %s\nSubset: %s\nObject GUID: 0x%x", mMaterial->GetMaterialBase()->GetName(),
                     mMaterial->GetModelName().c_str(), mMaterial->GetSubsetName().c_str(), mMaterial->GetObjectGuid());
    }
    button->SetTooltip(&text);
}

void cTSWinProcMaterialThumbnail::ShowPicture()
{
    cRZAutoRefCount<cIGZWinBitmap> control;
    if (!mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, control.AsPPVoid())) return;
    if (!mMask) control->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    auto *const window = static_cast<ifaces::cIGZWin *>(control->GetWindow());
    window->Hide();
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return;
    cRZAutoRefCount<cIGZBuffer> picture;
    if (!thumbnails->GetScaledMaterialThumbnail(mSelector.Get(), mMaterial.Get(), nullptr, window->GetWidth(),
                                                window->GetHeight(), cIGZBuffer::kIid, picture.AsPPVoid(), true, 0))
        return;
    window->SetVisible(1);
    if (mMask) ui_image::ApplyAlphaMask(mMask.Get(), picture.Get());
    control->SetImage(As<cIGZLegacyImage>(picture.Get()));
}
