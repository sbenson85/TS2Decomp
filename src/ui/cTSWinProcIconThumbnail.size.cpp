// cTSWinProcIconThumbnail (src/ui/cTSWinProcIconThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcIconThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cIGZCOM.h"
#include "gz/cIGZWin.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/StaticGetters.h" // GZCOM
#include "ui/CollectionDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // ResampleBuffer
#include "ui/cTSWinProcGrid.h"

#pragma comment(linker, "/alternatename:_cTSWinProcIconThumbnail_Constructor=??0cTSWinProcIconThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcIconThumbnail_vftable=??_7cTSWinProcIconThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcIconThumbnail_face_vftable=??_7cTSWinProcIconThumbnail@@6BcITSWinProcIconThumbnail@@@")

namespace {

constexpr uint32_t kDisplayFormat = 3; // cGZColorType: whichever the display has

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

} // namespace

cTSWinProcIconThumbnail::cTSWinProcIconThumbnail() {}

cTSWinProcIconThumbnail::~cTSWinProcIconThumbnail() noexcept {}

bool cTSWinProcIconThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcIconThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcIconThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcIconThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (mPicture) MakePictureImage();
    mCollections = collection_dialogs::CollectionsSupport();
    return true;
}

void cTSWinProcIconThumbnail::MakePictureImage()
{
    // GetClassObject answers in one byte.
    if (!static_cast<uint8_t>(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, mPictureImage.AsPPVoid())))
        return;
    const cGZColorType color(kDisplayFormat);
    cIGZWin *const picture = WindowOf(mPicture);
    if (mPictureImage->Init(picture->GetWidth(), picture->GetHeight(), color.format, color.bits))
        mPicture->SetImage(As<cIGZLegacyImage>(mPictureImage.Get()));
}

bool cTSWinProcIconThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mButton = nullptr;
    mPictureImage = nullptr;
    mCollections = nullptr;
    return true;
}

bool cTSWinProcIconThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (static_cast<uint32_t>(message->param1) != cTSWinProcGrid::kCommandGrid) return false;
    if (message->param2 == kButton) {
        SetSelected(true);
        PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandPicked, mIndex, 0);
    }
    return true;
}

void cTSWinProcIconThumbnail::SetIconIndex(uint32_t index)
{
    mIndex = index;
    Refresh();
}

void cTSWinProcIconThumbnail::SetSelected(bool selected)
{
    if (!mButton) return;
    if (selected) mButton->SetOn();
    else mButton->SetOff();
}

void cTSWinProcIconThumbnail::Refresh()
{
    if (!mPicture || !mPictureImage) return;
    WindowOf(mPicture)->Hide();
    if (!mCollections) return;
    const cRZAutoRefCount<cIGZBuffer> icon(mCollections->GetCollectionIcon(mIndex));
    if (icon && ui_image::ResampleBuffer(mPictureImage.Get(), icon.Get(), false)) WindowOf(mPicture)->SetVisible(true);
}
