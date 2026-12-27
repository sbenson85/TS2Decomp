// cTSWinProcCollectionThumbnail (src/ui/cTSWinProcCollectionThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcCollectionThumbnail.h"

#include "cas/CollectionNames.h"
#include "game/vtable.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "gz/cIGZCOM.h"
#include "gz/cIGZPersistBufferResource.h"
#include "gz/cIGZPersistResourceManager.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/StaticGetters.h" // GZCOM
#include "rz/cRZString.h"
#include "ts/cTSString.h" // GetResourceManager
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h" // ResampleBuffer
#include "ui/cTSWinProcGrid.h"

#pragma comment(linker, "/alternatename:_cTSWinProcCollectionThumbnail_Constructor=??0cTSWinProcCollectionThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcCollectionThumbnail_Destructor=??1cTSWinProcCollectionThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcCollectionThumbnail_vftable=??_7cTSWinProcCollectionThumbnail@@6B@")

namespace {

// cIGZWin::SetFlag
constexpr uint32_t kFlagVisible = 0x1;
constexpr uint32_t kFlagEnabled = 0x2;

constexpr uint32_t kDisplayFormat = 3; // cGZColorType: whichever the display has

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

} // namespace

cTSWinProcCollectionThumbnail::cTSWinProcCollectionThumbnail() {}

cTSWinProcCollectionThumbnail::~cTSWinProcCollectionThumbnail() noexcept {}

bool cTSWinProcCollectionThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcCollectionThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    if (!mPicture) return true;
    // GetClassObject answers in one byte.
    if (static_cast<uint8_t>(GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, mPictureImage.AsPPVoid()))) {
        const cGZColorType color(kDisplayFormat);
        cIGZWin *const picture = WindowOf(mPicture);
        if (mPictureImage->Init(picture->GetWidth(), picture->GetHeight(), color.format, color.bits))
            mPicture->SetImage(As<cIGZLegacyImage>(mPictureImage.Get()));
    }
    return true;
}

bool cTSWinProcCollectionThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mPictureImage = nullptr;
    mCollection = nullptr;
    return true;
}

bool cTSWinProcCollectionThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(kCommandButtonClick)) return false;
    if (static_cast<uint32_t>(message->param2) == GetButtonId()) {
        SetSelected(true);
        PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), cTSWinProcGrid::kMsgItemSelected, mIndex, 0, 0);
    }
    return true;
}

void cTSWinProcCollectionThumbnail::SetEnabled(bool enabled)
{
    if (mButton) mButton->GetWindow()->SetFlag(kFlagEnabled, enabled);
}

void cTSWinProcCollectionThumbnail::SetCollection(nTSCASCore::cITSBinInfo *collection, uint32_t index)
{
    mCollection = collection;
    mIndex = index;
    if (mWindow) mWindow->SetFlag(kFlagVisible, collection != nullptr);
    Refresh();
}

void cTSWinProcCollectionThumbnail::Refresh()
{
    if (!mCollection) return;
    switch (mCollection->GetTypeMask()) {
    case nTSCASCore::kBinCollection: mButtonId = kObjectButton; break;
    case nTSCASCore::kBinCommunityLotCollection: mButtonId = kCommunityLotButton; break;
    default: mButtonId = kLotButton; break;
    }
    FindButton();
    for (const uint32_t button : {kLotButton, kObjectButton, kCommunityLotButton})
        SetChildFlagNotify(mWindow.Get(), button, false, false);
    SetChildFlagNotify(mWindow.Get(), GetButtonId(), true, false);

    if (mPicture && mPictureImage) ShowPicture();

    cRZString name;
    nTSCASCore::GetCollectionName(mCollection.Get(), &name);
    SetTooltip(&name);
}

// The collection's picture, or none when it has no picture that can be loaded.
void cTSWinProcCollectionThumbnail::ShowPicture()
{
    WindowOf(mPicture)->Hide();
    auto *const resources = static_cast<cIGZPersistResourceManager *>(tsstring::GetResourceManager());
    if (!resources) return;
    cRZAutoRefCount<cIGZPersistBufferResource> icon;
    // GetResource answers in one byte.
    if (!static_cast<uint8_t>(
            resources->GetResource(mCollection->GetIconKey(), cIGZPersistBufferResource::kIid, icon.AsPPVoid(), 0, 0)))
        return;
    cRZAutoRefCount<cIGZBuffer> image;
    icon->QueryBuffer(cIGZBuffer::kIid, image.AsPPVoid());
    if (image && ui_image::ResampleBuffer(mPictureImage.Get(), image.Get(), false)) WindowOf(mPicture)->SetVisible(true);
}
