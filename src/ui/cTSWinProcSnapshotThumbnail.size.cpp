// cTSWinProcSnapshotThumbnail (src/ui/cTSWinProcSnapshotThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcSnapshotThumbnail.h"

#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesE.h"
#include "rz/GameAllocator.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "simantics/ServiceRefVector.h"
#include "ts/TSNeighborhoodPaths.h"
#include "ts/cITSGameStateController.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSFamily.h"
#include "ts/cTSFamilyManager.h"
#include "ts/cTSNeighborhoodInfo.h"
#include "ts/cTSNeighborhoodManager.h"
#include "ts/cTSSimulator.h"
#include "ui/AlbumPictures.h"
#include "ui/cAlbumManagerHelpers.h"
#include "ui/cAlbumManagerImages.h"
#include "ui/cTSUIKeyboardAndMouseRouter.h"

#include <vector>

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSnapshotThumbnail_vftable=??_7cTSWinProcSnapshotThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcSnapshotThumbnail_face_vftable=??_7cTSWinProcSnapshotThumbnail@@6BcITSWinProcSnapshotThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcSnapshotThumbnail_Constructor=??0cTSWinProcSnapshotThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcSnapshotThumbnail_Destructor=??1cTSWinProcSnapshotThumbnail@@UAE@XZ")

using Window = ifaces::cIGZWin;
using namespace nTSUI;

namespace {

// Windows of the thumbnail's script.
constexpr uint32_t kFrameBitmap = 1;
constexpr uint32_t kPictureBitmap = 2;
constexpr uint32_t kButton = 3;
constexpr uint32_t kTropicalBadge = 4;
constexpr uint32_t kMountainBadge = 5;
constexpr uint32_t kFarEastBadge = 6;

constexpr uint32_t kButtonType = 3;
constexpr uint32_t kButtonStyle = 2;

constexpr uint32_t kMouseEntered = 0x1000; // cTSUIKeyboardAndMouseRouter's commands
constexpr uint32_t kMouseLeft = 0x2000;
constexpr uint32_t kCommandButtonClick = 0x287259f6;

constexpr uint32_t kFrameCount = 4;

template <class T> using ServiceVector = std::vector<T, GZServiceAllocator<T>>;

// The storytelling folder of the current neighbourhood, whoever's the album is; empty without a neighbourhood.
cRZString NeighborhoodDirectory()
{
    cRZString directory;
    if (cITSNeighborhoodInfo *const info = album::GameState()->GetNeighborhoodInfo())
        BuildNeighborhoodStorytellingPath(info->GetFilePrefix(), &directory, true, -1);
    return directory;
}

} // namespace

cTSWinProcSnapshotThumbnail::cTSWinProcSnapshotThumbnail() {}

cTSWinProcSnapshotThumbnail::~cTSWinProcSnapshotThumbnail() noexcept {}

bool cTSWinProcSnapshotThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cITSWinProcSnapshotThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcSnapshotThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcSnapshotThumbnail::OnGenMessage5(Window *window, WindowMessage *)
{
    mWindow = window;
    if (mWindow) {
        mWindow->GetChildInterface(kFrameBitmap, cIGZWinBitmap::kIID, mFrame.AsPPVoid());
        mWindow->GetChildInterface(kPictureBitmap, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
        mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
        mWindow->GetChildInterface(kTropicalBadge, cIGZWinBitmap::kIID, mTropicalBadge.AsPPVoid());
        mWindow->GetChildInterface(kMountainBadge, cIGZWinBitmap::kIID, mMountainBadge.AsPPVoid());
        mWindow->GetChildInterface(kFarEastBadge, cIGZWinBitmap::kIID, mFarEastBadge.AsPPVoid());
        cRZAutoRefCount<cIGZWinBitmap> maskBitmap;
        mWindow->GetChildInterfaceRecursive(kPictureBitmap, cIGZWinBitmap::kIID, maskBitmap.AsPPVoid());
        maskBitmap->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    }
    if (mButton) {
        mButton->SetType(kButtonType);
        mButton->SetStyle(kButtonStyle, true);
        const cRZAutoRefCount<cTSUIKeyboardAndMouseRouter> router(new cTSUIKeyboardAndMouseRouter);
        router->mTarget = As<cIGZMessageTarget>(mWindow);
        router->Attach(As<Window>(mButton->GetWindow()));
    }
    if (cITSGlobals *const globals = TSGlobals()) mSimulator = static_cast<cITSSimulator *>(globals->GetSimulator());
    return true;
}

bool cTSWinProcSnapshotThumbnail::OnGenMessage6(Window *, WindowMessage *)
{
    mWindow = nullptr;
    return true;
}

bool cTSWinProcSnapshotThumbnail::OnCommand(Window *window, WindowMessage *message)
{
    switch (uint32_t(message->param1)) {
    case kMouseEntered:
        if (message->param2 == kButton) OnMouseEnter();
        return true;
    case kMouseLeft:
        if (message->param2 == kButton) OnMouseLeave();
        return true;
    case kCommandButtonClick: return OnButtonClick(window, message);
    default: return false;
    }
}

bool cTSWinProcSnapshotThumbnail::OnButtonClick(Window *, WindowMessage *message)
{
    if (message->param2 != kButton) return true;
    static_cast<cITSWinProcSnapshotThumbnail *>(this)->SetSelected(true);
    if (mWindow) PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), 3, kCommandPicked, GetIndex(), GetCell());
    return true;
}

void cTSWinProcSnapshotThumbnail::OnMouseEnter()
{
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), 3, kCommandMouseEnter, GetIndex(), 0);
    if (!mButton || !mButton->IsChecked()) SetHighlighted(true);
}

void cTSWinProcSnapshotThumbnail::OnMouseLeave()
{
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), 3, kCommandMouseLeave, mWindow->GetID(), 0);
    if (!mButton || !mButton->IsChecked()) SetHighlighted(false);
}

void cTSWinProcSnapshotThumbnail::Hide()
{
    if (mWindow) mWindow->Hide();
}

void cTSWinProcSnapshotThumbnail::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcSnapshotThumbnail::ShowFrame(FrameImage frame)
{
    if (!mFrame) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (!mFrame->GetImage(cIGZBuffer::kIid, image.AsPPVoid())) return;
    const int32_t width = int32_t(image->GetWidth() / kFrameCount);
    const int32_t left = width * int32_t(frame);
    const int32_t part[] = {left, 0, left + width, int32_t(image->GetHeight())};
    mFrame->SetImageRect(part);
    album::WindowOf(mFrame.Get())->Invalidate();
}

void cTSWinProcSnapshotThumbnail::SetSelected(bool selected)
{
    mSelected = selected;
    if (mAvailable) ShowFrame(mSelected ? kFrameSelected : kFramePlain);
    if (!mButton) return;
    if (mSelected) {
        mButton->SetOn();
    } else {
        mButton->SetOff();
    }
}

void cTSWinProcSnapshotThumbnail::SetHighlighted(bool highlighted)
{
    if (mAvailable) ShowFrame(highlighted ? kFrameHighlighted : kFramePlain);
}

void cTSWinProcSnapshotThumbnail::SetAvailable(bool available)
{
    mAvailable = available;
    if (!mAvailable) {
        ShowFrame(kFrameUnavailable);
    } else if (!mSelected) {
        ShowFrame(kFramePlain);
    }
    if (mButton && !mSelected) mButton->SetOff();
}

bool cTSWinProcSnapshotThumbnail::SetPicture(const char *name, uint32_t index)
{
    mName.mString = name;
    SetIndex(index);
    SetAvailable(true);
    // DEVIATION(ub-fix): without the picture's bitmap window 0x763d32 calls the null one (0x763d74 reads the vtable before the
    // check, 0x7643e3 hides through it); ours answers false.
    if (!mPicture) return false;

    const cRZString ofNeighborhood = NeighborhoodDirectory();
    auto picture = album::LoadedPicture(album::Joined(*CurrentAlbumDirectory(), mName));
    if (!picture) picture = album::LoadedPicture(album::Joined(ofNeighborhood, mName));
    if (!picture) {
        album::WindowOf(mPicture.Get())->Hide();
        return false;
    }
    album::ShowPicture(mPicture.Get(), picture.Get(), mMask.Get());
    cRZString rest(mName);
    const album::KindBadges badges{mTropicalBadge.Get(), mMountainBadge.Get(), mFarEastBadge.Get()};
    badges.Show(album::SplitOff(rest, album::kThumbnailPrefix));
    album::WindowOf(mPicture.Get())->Invalidate();
    if (mButton) {
        cRZString tooltip;
        tooltip.Sprintf(album::TableText(0xa9, 5).ToChar(), OwnerName().ToChar());
        mButton->SetTooltip(&tooltip);
    }
    return true;
}

// The family or the neighbourhood whose album the picture was taken for; empty when there is none any more.
cRZString cTSWinProcSnapshotThumbnail::OwnerName() const
{
    const uint32_t albumId = album::PictureAlbumId(mName);
    cITSNeighborhoodInfo *const current = album::GameState()->GetNeighborhoodInfo();
    if (uint32_t(current->GetNumber()) == albumId) return cRZString(*current->GetName());

    auto *const families = As<cITSFamilyManager>(TSGlobals()->GetFamilyManager());
    ServiceVector<int16_t> familyIds;
    families->GetFamilyIds(&familyIds);
    for (const int16_t id : familyIds) {
        cITSFamily *const family = families->GetFamily(id);
        if (family && family->GetUniqueId(0) == albumId) return cRZString(*As<cIGZString>(family->GetName()));
    }

    auto *const neighborhoods = As<cITSNeighborhoodManager>(TSGlobals()->GetNeighborhoodManager());
    if (!neighborhoods) return cRZString();
    const char *const prefix = current->GetFilePrefix()->ToChar();
    auto *const main = static_cast<cITSNeighborhoodInfo *>(neighborhoods->GetByName(prefix));
    if (main && uint32_t(main->GetNumber()) == albumId) return cRZString(*main->GetName());
    ServiceVector<cRZAutoRefCount<cITSNeighborhoodInfo>> others;
    neighborhoods->GetNamedList(prefix, reinterpret_cast<ServiceRefVector *>(&others));
    for (const auto &info : others) {
        if (uint32_t(info->GetNumber()) == albumId) return cRZString(*info->GetName());
    }
    return cRZString();
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcSnapshotThumbnailAdapters;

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
bool __fastcall Adapters::OnCommand(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall Adapters::OnButtonClick(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->OnButtonClick(window, message);
}
void __fastcall Adapters::OnMouseEnter(Self *self, void *) { self->OnMouseEnter(); }
void __fastcall Adapters::OnMouseLeave(Self *self, void *) { self->OnMouseLeave(); }
void __fastcall Adapters::ShowFrame(Self *self, void *, uint32_t frame) { self->ShowFrame(Self::FrameImage(frame)); }
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
void __fastcall Adapters::SetHighlighted(Face *face, void *, bool highlighted)
{
    static_cast<Self *>(face)->Self::SetHighlighted(highlighted);
}
void __fastcall Adapters::SetAvailable(Face *face, void *, bool available)
{
    static_cast<Self *>(face)->Self::SetAvailable(available);
}
bool __fastcall Adapters::SetPicture(Face *face, void *, const char *name, uint32_t index)
{
    return static_cast<Self *>(face)->Self::SetPicture(name, index);
}
