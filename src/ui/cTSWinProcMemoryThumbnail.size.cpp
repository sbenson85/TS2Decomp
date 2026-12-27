// cTSWinProcMemoryThumbnail (src/ui/cTSWinProcMemoryThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcMemoryThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "misc/UtilitiesE.h" // PostWindowMessageWords
#include "rz/StaticGetters2.h" // GetUIServiceManager
#include "ts/cTSMemoryInstance.h"
#include "ui/RelationshipParts.h" // kButtonClicked
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcMemoryThumbnail_Constructor=??0cTSWinProcMemoryThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcMemoryThumbnail_Destructor=??1cTSWinProcMemoryThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMemoryThumbnail_vftable=??_7cTSWinProcMemoryThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcMemoryThumbnail_face_vftable=??_7cTSWinProcMemoryThumbnail@@6BcITSWinProcMemoryThumbnail@@@")

using relationship_ui::kButtonClicked;

cTSWinProcMemoryThumbnail::cTSWinProcMemoryThumbnail() {}

cTSWinProcMemoryThumbnail::~cTSWinProcMemoryThumbnail() noexcept {}

bool cTSWinProcMemoryThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcMemoryThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcMemoryThumbnail *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcMemoryThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (mPicture) mPicture->GetImage(cIGZBuffer::kIid, mPictureMask.AsPPVoid());
    return true;
}

bool cTSWinProcMemoryThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mPictureMask = nullptr;
    mButton = nullptr;
    return true;
}

bool cTSWinProcMemoryThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 != kButtonClicked) return false;
    SetSelected(true);
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kMemoryClicked, mIndex,
                           mWindow->GetID());
    return true;
}

// ---- the memory ------------------------------------------------------------------------------------------------------

void cTSWinProcMemoryThumbnail::SetMemory(cITSMemoryInstance *memory)
{
    if (!mWindow) return;
    mWindow->SetFlag(cGZWin::kFlagVisible, memory != nullptr);
    if (!memory) return;
    auto *const window = As<ifaces::cIGZWin>(mWindow.Get());
    SetChildFlagNotify(window, kKindUpTo2Mark, memory->IsKindUpTo2(), 0);
    SetChildFlagNotify(window, kOtherKindMark, !memory->IsKindUpTo2(), 0);
    if (mButton) mButton->SetTooltip(memory->GetName());
    const cRZAutoRefCount<cITSMemoryDefinition> definition(memory->GetDefinition());
    if (definition && mPicture) ShowPicture(definition.Get());
}

void cTSWinProcMemoryThumbnail::ShowPicture(cITSMemoryDefinition *definition)
{
    cRZAutoRefCount<cIGZBuffer> image;
    if (mPictureMask) {
        const uint32_t width = mPictureMask->GetWidth();
        const uint32_t height = mPictureMask->GetHeight();
        cITSUIServiceManager *const services = GetUIServiceManager();
        auto *const thumbnails = services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
        if (thumbnails && thumbnails->GetResourceThumbnail(definition->GetThumbnailKey(), width, height, cIGZBuffer::kIid,
                                                           image.AsPPVoid(), true))
            ui_image::ApplyAlphaMask(mPictureMask.Get(), image.Get());
    }
    auto *const pictureWindow = static_cast<cIGZWin *>(mPicture->GetWindow());
    if (image) {
        mPicture->SetImage(As<cIGZLegacyImage>(image.Get()));
        pictureWindow->SetVisible(1);
    } else {
        pictureWindow->Hide();
    }
}

void cTSWinProcMemoryThumbnail::SetSelected(bool selected)
{
    if (!mButton) return;
    if (selected) mButton->SetOn();
    else mButton->SetOff();
}
