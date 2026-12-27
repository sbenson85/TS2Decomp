// cTSWitchReagentThumbnail (src/ui/cTSWitchReagentThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWitchReagentThumbnail.h"

#include "game/vtable.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ui/ObjectPicture.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // ui_image::ApplyAlphaMask
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWitchReagentThumbnail_Constructor=??0cTSWitchReagentThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWitchReagentThumbnail_Destructor=??1cTSWitchReagentThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWitchReagentThumbnail_vftable=??_7cTSWitchReagentThumbnail@@6B@")

namespace {

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &control) { return static_cast<cIGZWin *>(control->GetWindow()); }

} // namespace

cTSWitchReagentThumbnail::cTSWitchReagentThumbnail() {}

cTSWitchReagentThumbnail::~cTSWitchReagentThumbnail() noexcept {}

bool cTSWitchReagentThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWitchReagentThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    mWindow->GetChildInterfaceRecursive(kFrame, cIGZWinBitmap::kIID, mFrame.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPictureWindow, cIGZWinBitmap::kIID, mReagentPicture.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButtonWindow, cIGZWinBtn::kIID, mReagentButton.AsPPVoid());
    mFrame->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

// The base class's window, picture and button are kept until the thumbnail goes.
bool cTSWitchReagentThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mUnidentified14 = nullptr;
    mReagentPicture = nullptr;
    mFrame = nullptr;
    mMask = nullptr;
    mReagentButton = nullptr;
    return true;
}

void cTSWitchReagentThumbnail::SetReagent(const WitchReagentCount *reagent, uint32_t index)
{
    mReagent = reagent;
    mIndex = index;
    Refresh();
}

void cTSWitchReagentThumbnail::Refresh()
{
    if (!mReagent || !mWindow) {
        HidePictures();
        return;
    }
    const cRZAutoRefCount<cITSObjectSelector> definition(
        static_cast<cITSObjectSelector *>(TSGlobals()->GetObjectDefTable()->FindRecord(mReagent->mGuid)));
    if (!mReagentButton || !definition) {
        HidePictures();
        mWindow->Hide();
        return;
    }
    ShowPicture(definition.Get());
}

void cTSWitchReagentThumbnail::HidePictures()
{
    WindowOf(mReagentPicture)->Hide();
    WindowOf(mFrame)->Hide();
}

void cTSWitchReagentThumbnail::ShowPicture(cITSObjectSelector *definition)
{
    cITSUIThumbnailService *const thumbnails = GetThumbnailService();
    if (!thumbnails) return;
    cRZAutoRefCount<cIGZBuffer> picture;
    cIGZWin *const window = WindowOf(mReagentPicture);
    if (thumbnails->RenderScaledSelectorThumbnail(definition, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid,
                                                  picture.AsPPVoid(), true, 0)) {
        if (mMask) ui_image::ApplyAlphaMask(mMask.Get(), picture.Get());
        mReagentPicture->SetImage(As<cIGZLegacyImage>(picture.Get()));
        mFrame->SetImage(As<cIGZLegacyImage>(picture.Get()));
    }
    cRZString name;
    definition->CopyCatalogName(&name);
    ShowCount();
    SetTooltip(&name);
    WindowOf(mReagentPicture)->Invalidate();
    WindowOf(mReagentPicture)->SetVisible(1);
}

// On the count's own text, or on the button in a script without one.
void cTSWitchReagentThumbnail::ShowCount()
{
    cRZString count;
    count.Sprintf("x%i", mReagent->mCount);
    cRZAutoRefCount<cIGZWinText> text;
    mWindow->GetChildInterface(kCountText, cIGZWinText::kIID, text.AsPPVoid());
    if (text) {
        text->SetCaption(&count);
        text->GetWindow()->SetVisible(1);
    } else if (mButton) {
        mButton->SetCaption(&count);
    }
}
