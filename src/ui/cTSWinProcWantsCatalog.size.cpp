// cTSWinProcWantsCatalog and its thumbnails (src/ui/cTSWinProcWantsCatalog.h). Built /O1 as the game's.
#include "ui/cTSWinProcWantsCatalog.h"

#include "gz/LoadUIScript.h"
#include "gz/cGZWin.h" // SetChildFlagNotify
#include "ifaces/cIGZWin.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantInstance.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantsCatalog_vftable=??_7cTSWinProcWantsCatalog@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantsCatalog_grid_vftable=??_7cTSWinProcWantsCatalog@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantsCatalog_msgtarget_vftable=??_7cTSWinProcWantsCatalog@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantsCatalog_face_vftable=??_7cTSWinProcWantsCatalog@@6B@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantsCatalogThumbnail_vftable=??_7cTSWinProcWantsCatalogThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantsCatalogThumbnail_face_vftable=??_7cTSWinProcWantsCatalogThumbnail@@6BcITSWinProcWantsCatalogThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcWantsCatalog_Constructor=??0cTSWinProcWantsCatalog@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcWantsCatalog_Destructor=??1cTSWinProcWantsCatalog@@UAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcWantsCatalogThumbnail_Constructor=??0cTSWinProcWantsCatalogThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcWantsCatalogThumbnail_Destructor=??1cTSWinProcWantsCatalogThumbnail@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kThumbnailScript = 0x49065095;

// Windows of the thumbnail's script.
constexpr uint32_t kWantFrame = 1;
constexpr uint32_t kFearFrame = 2;
constexpr uint32_t kHighestLevelFrame = 3;
constexpr uint32_t kPrimaryPicture = 4;
constexpr uint32_t kSecondaryPicture = 5;
constexpr uint32_t kButton = 6;

constexpr uint32_t kHighestLevel = 2;

Window *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<Window *>(bitmap->GetWindow()); }

cITSUIThumbnailService *Thumbnails()
{
    return static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
}

cIGZLegacyImage *AsImage(cIGZBuffer *buffer) { return reinterpret_cast<cIGZLegacyImage *>(buffer); }

} // namespace

// ---- The thumbnail --------------------------------------------------------------------------------------------------

cTSWinProcWantsCatalogThumbnail::cTSWinProcWantsCatalogThumbnail() {}

cTSWinProcWantsCatalogThumbnail::~cTSWinProcWantsCatalogThumbnail() noexcept {}

bool cTSWinProcWantsCatalogThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcWantsCatalogThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcWantsCatalogThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcWantsCatalogThumbnail::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kPrimaryPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (mPicture) mPicture->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

bool cTSWinProcWantsCatalogThumbnail::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    mPicture = nullptr;
    mMask = nullptr;
    return true;
}

void cTSWinProcWantsCatalogThumbnail::SetWant(cITSWantInstance *want)
{
    if (!mWindow) return;
    if (want == nullptr) {
        mWindow->Hide();
        return;
    }
    mWindow->SetVisible(1);
    ShowKind(want);
    if (mButton) {
        cRZString description;
        want->FormatDescription(&description, true, '\n', '\n');
        mButton->SetTooltip(&description);
    }
    if (mPicture && mMask) ShowPrimaryPicture(want);
    ShowSecondaryPicture(want);
}

void cTSWinProcWantsCatalogThumbnail::ShowKind(cITSWantInstance *want)
{
    const bool isFear = want->GetDefinition()->IsFear() != 0;
    SetChildFlagNotify(mWindow.Get(), kWantFrame, !isFear, 0);
    SetChildFlagNotify(mWindow.Get(), kFearFrame, isFear, 0);
    SetChildFlagNotify(mWindow.Get(), kHighestLevelFrame, want->GetDefinition()->GetLevel() == kHighestLevel, 0);
}

// Whom or what the want is about, or else its own icon.
void cTSWinProcWantsCatalogThumbnail::ShowPrimaryPicture(cITSWantInstance *want)
{
    const uint32_t width = mMask->GetWidth();
    const uint32_t height = mMask->GetHeight();
    cRZAutoRefCount<cIGZBuffer> image;
    bool isPrebuilt = false;
    if (cITSUIThumbnailService *const thumbnails = Thumbnails()) {
        if (auto *const target = As<cITSObjectSelector>(want->GetTargetSelector())) {
            if (target->IsPortalType()) {
                thumbnails->GetScaledSelectorThumbnail(target, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true, true);
            } else {
                thumbnails->GetScaledCatalogThumbnail(&isPrebuilt, target, width, height, cIGZBuffer::kIid, image.AsPPVoid(),
                                                      true, 0);
            }
        } else {
            const cGZPersistResourceKey icon = want->GetPrimaryIcon();
            isPrebuilt = thumbnails->GetResourceThumbnail(&icon, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true);
        }
    }
    if (image) {
        ui_image::ApplyAlphaMask(mMask.Get(), image.Get());
        mPicture->SetImage(AsImage(image.Get()));
        WindowOf(mPicture.Get())->SetVisible(1);
        WindowOf(mPicture.Get())->SetFlag(cGZWin::kFlagBufferAlpha, !isPrebuilt);
    } else {
        WindowOf(mPicture.Get())->Hide();
    }
}

void cTSWinProcWantsCatalogThumbnail::ShowSecondaryPicture(cITSWantInstance *want)
{
    cRZAutoRefCount<cIGZWinBitmap> picture;
    if (!mWindow->GetChildInterface(kSecondaryPicture, cIGZWinBitmap::kIID, picture.AsPPVoid())) return;
    const uint32_t width = WindowOf(picture.Get())->GetWidth();
    const uint32_t height = WindowOf(picture.Get())->GetHeight();
    cRZAutoRefCount<cIGZBuffer> image;
    if (cITSUIThumbnailService *const thumbnails = Thumbnails()) {
        const cGZPersistResourceKey icon = want->GetSecondaryIcon();
        thumbnails->GetResourceThumbnail(&icon, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true);
    }
    if (image) {
        picture->SetImage(AsImage(image.Get()));
        WindowOf(picture.Get())->SetVisible(1);
    } else {
        WindowOf(picture.Get())->Hide();
    }
}

// ---- The grid -------------------------------------------------------------------------------------------------------

cTSWinProcWantsCatalog::cTSWinProcWantsCatalog() {}

cTSWinProcWantsCatalog::~cTSWinProcWantsCatalog() noexcept {}

bool cTSWinProcWantsCatalog::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != cITSWinProcWantsCatalog::kIid) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcWantsCatalog *>(this);
    AddRef();
    return true;
}

bool cTSWinProcWantsCatalog::OnGenMessage5(Window *window, WindowMessage *message)
{
    for (const int mode : {0, 1}) {
        mThumbMarginX[mode] = 0;
        mThumbMarginY[mode] = 0;
        mMaxCells[mode] = 10;
    }
    mRows[0] = 2;
    mRows[1] = 4;
    return cTSWinProcGrid::OnGenMessage5(window, message);
}

bool cTSWinProcWantsCatalog::OnGenMessage6(Window *window, WindowMessage *message)
{
    mWants.Clear();
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcWantsCatalog::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= mWants.Size()) return false;
    cRZAutoRefCount<cITSWinProcWantsCatalogThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cITSWinProcWantsCatalogThumbnail::kIid, thumbnail.AsPPVoid())) return false;
    thumbnail->SetWant(mWants.At(index));
    return true;
}

bool cTSWinProcWantsCatalog::CreateCell(Window *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcWantsCatalogThumbnail> thumbnail(new cTSWinProcWantsCatalogThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(kThumbnailScript, As<cIGZUnknown>(window), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow();
    thumbnail->QueryInterface(1, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

void cTSWinProcWantsCatalog::HideCell(GridCell *cell)
{
    if (cell->mWindow) cell->mWindow->Hide();
    if (!cell->mWinProc) return;
    cRZAutoRefCount<cITSWinProcWantsCatalogThumbnail> thumbnail;
    if (cell->mWinProc->QueryInterface(cITSWinProcWantsCatalogThumbnail::kIid, thumbnail.AsPPVoid()))
        thumbnail->SetWant(nullptr);
}

void cTSWinProcWantsCatalog::ShowAspiration(uint32_t aspiration)
{
    mWants.Clear();
    if (cITSWantSimulator *const wants = TSGlobals()->GetWantFearService()) mWants = *wants->GetCategoryWants(aspiration);
    UpdateLayout();
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcWantsCatalogAdapters;
using ThumbnailAdapters = cTSWinProcWantsCatalogThumbnailAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
Adapters::Self *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall Adapters::CreateCell(Self *self, void *, Window *window, GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
void __fastcall Adapters::HideCell(Self *self, void *, GridCell *cell) { self->Self::HideCell(cell); }
void __fastcall Adapters::ShowAspiration(cITSWinProcWantsCatalog *face, void *, uint32_t aspiration)
{
    static_cast<Self *>(face)->Self::ShowAspiration(aspiration);
}

bool __fastcall ThumbnailAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
ThumbnailAdapters::Self *__fastcall ThumbnailAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall ThumbnailAdapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall ThumbnailAdapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
void __fastcall ThumbnailAdapters::SetWant(cITSWinProcWantsCatalogThumbnail *face, void *, cITSWantInstance *want)
{
    static_cast<Self *>(face)->Self::SetWant(want);
}
