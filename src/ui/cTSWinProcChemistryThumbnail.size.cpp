// cTSWinProcChemistryThumbnail (src/ui/cTSWinProcChemistryThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcChemistryThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZWin.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/StaticGetters.h"
#include "ts/cTSAttractionManager.h"
#include "ui/RelationshipParts.h" // kButtonClicked
#include "ui/VacationDialogParts.h"
#include "ui/cTSUIPaintingService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcChemistryThumbnail_Constructor=??0cTSWinProcChemistryThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcChemistryThumbnail_Destructor=??1cTSWinProcChemistryThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcChemistryThumbnail_vftable=??_7cTSWinProcChemistryThumbnail@@6B@")

using relationship_ui::kButtonClicked;

namespace {

constexpr uint32_t kImageGroup = 0x499db772;
constexpr uint32_t kLockBlt = 0x8010;

} // namespace

cTSWinProcChemistryThumbnail::cTSWinProcChemistryThumbnail() {}

cTSWinProcChemistryThumbnail::~cTSWinProcChemistryThumbnail() noexcept {}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcChemistryThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (mPicture) CopyPictureImage();
    return true;
}

// The script's image is every thumbnail's, so each draws into a copy of its own.
void cTSWinProcChemistryThumbnail::CopyPictureImage()
{
    cRZAutoRefCount<cIGZBuffer> copy;
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, copy.AsPPVoid());
    mImage = copy;
    cRZAutoRefCount<cIGZBuffer> image;
    mPicture->GetImage(cIGZBuffer::kIid, image.AsPPVoid());
    const cGZRect bounds = image->GetBounds();
    const cGZColorType type = image->GetNativeColorType();
    copy->Init(bounds.right - bounds.left, bounds.bottom - bounds.top, type.format, type.bits);
    copy->Lock(kLockBlt);
    copy->Blt(image.Get(), &bounds, &bounds, nullptr);
    copy->Unlock(kLockBlt);
    mPicture->SetImage(As<cIGZLegacyImage>(copy.Get()));
}

bool cTSWinProcChemistryThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mImage = nullptr;
    mButton = nullptr;
    return true;
}

bool cTSWinProcChemistryThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kButtonClicked) return false;
    SetSelected(true);
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kAttractionClicked, mIndex,
                           mWindow->GetID());
    return true;
}

// ---- the attraction --------------------------------------------------------------------------------------------------

void cTSWinProcChemistryThumbnail::SetAttraction(const cTSAttraction *attraction)
{
    if (!mWindow) return;
    mWindow->SetFlag(cGZWin::kFlagVisible, attraction != nullptr);
    if (!attraction) return;
    if (mButton) {
        const vacation_ui::TableText name(attraction->mNameTable, attraction->mNameString, attraction->mNameGroup);
        mButton->SetTooltip(name.AsInterface());
    }
    if (mPicture && mImage) ShowPicture(attraction->mIcon);
}

void cTSWinProcChemistryThumbnail::ShowPicture(uint32_t image)
{
    auto *const pictureWindow = static_cast<cIGZWin *>(mPicture->GetWindow());
    cRZAutoRefCount<cIGZBuffer> icon;
    ui_image::LoadUIImageResource(image, cIGZBuffer::kIid, icon.AsPPVoid(), kImageGroup);
    if (icon) {
        ui_image::ResampleBuffer(mImage.Get(), icon.Get(), 0);
        mPicture->SetImage(As<cIGZLegacyImage>(mImage.Get()));
        pictureWindow->SetVisible(1);
    } else {
        pictureWindow->Hide();
    }
    pictureWindow->Invalidate();
}

void cTSWinProcChemistryThumbnail::SetSelected(bool selected)
{
    if (!mButton) return;
    if (selected) mButton->SetOn();
    else mButton->SetOff();
}
