// cTSWinProcBadgeGrid and its cells, cTSWinProcBadgeThumbnail (src/ui/cTSWinProcBadgeGrid.h). Built /O1 as the game's.
#include "ui/cTSWinProcBadgeGrid.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cIGZWin.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinGen.h"
#include "misc/UtilitiesE.h"
#include "rz/StaticGetters2.h"
#include "ts/cTSObjectSelector.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcBadgeThumbnail_Constructor=??0cTSWinProcBadgeThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBadgeThumbnail_Destructor=??1cTSWinProcBadgeThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgeThumbnail_vftable=??_7cTSWinProcBadgeThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgeThumbnail_face_vftable=??_7cTSWinProcBadgeThumbnail@@6BcITSWinProcBadgeThumbnail@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcBadgeGrid_Constructor=??0cTSWinProcBadgeGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcBadgeGrid_Destructor=??1cTSWinProcBadgeGrid@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgeGrid_vftable=??_7cTSWinProcBadgeGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgeGrid_grid_vftable=??_7cTSWinProcBadgeGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgeGrid_msgtarget_vftable=??_7cTSWinProcBadgeGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcBadgeGrid_face_vftable=??_7cTSWinProcBadgeGrid@@6B@")

namespace {

// The badges' names: one for each level, bronze to gold, after an entry that is not used.
constexpr uint16_t kBadgeTextTable = 0x12f;
constexpr uint32_t kTextGroup = 0x7fa7dc7c;
constexpr uint32_t kBadgeLevels = 3;

cITSUIThumbnailService *Thumbnails() { return As<cITSUIThumbnailService>(GetUIServiceManager()->GetService3()); }

cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

} // namespace

// ---- the badges ------------------------------------------------------------------------------------------------------

uint32_t __cdecl GetBadgeGuid(uint32_t kind)
{
    static constexpr uint32_t kGuids[kBadgeKinds] = {0x505fdc28, 0x705fdc8f, 0x905fdbb5, 0x505fdbc6,
                                                     0xb05fdc1b, 0x105fdc52, 0xd05fdb91, 0x1215a8c1,
                                                     0x12297157, 0xf3d9b8da, 0xd3db2a27};
    return kind < kBadgeKinds ? kGuids[kind] : 0;
}

cRZString __cdecl GetBadgeTitle(cITSBadge *badge)
{
    if (!badge || badge->GetLevel() == 0) return cRZString();
    for (uint32_t kind = 0; kind < kBadgeKinds; ++kind) {
        if (GetBadgeGuid(kind) != badge->GetGuid()) continue;
        const uint32_t entry = kind * kBadgeLevels + static_cast<uint32_t>(badge->GetLevel());
        return vacation_ui::TableText(kBadgeTextTable, static_cast<uint16_t>(entry), kTextGroup).mString;
    }
    return cRZString();
}

bool SameBadges(const BadgeList &a, const BadgeList &b)
{
    return std::equal(a.begin(), a.end(), b.begin(), b.end(),
                      [](const cRZAutoRefCount<cITSBadge> &one, const cRZAutoRefCount<cITSBadge> &other) {
                          if (!one || !other) return !one && !other;
                          return !one->IsNotEqual(other.Get());
                      });
}

// ---- cTSWinProcBadgeThumbnail ----------------------------------------------------------------------------------------

cTSWinProcBadgeThumbnail::cTSWinProcBadgeThumbnail() {}

cTSWinProcBadgeThumbnail::~cTSWinProcBadgeThumbnail() noexcept {}

bool cTSWinProcBadgeThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcBadgeThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcBadgeThumbnail *>(this);
    AddRef();
    return true;
}

bool cTSWinProcBadgeThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = window;
    if (!mWindow) return false;
    mWindow->GetChildInterface(kIcon, cIGZWinBitmap::kIID, mIcon.AsPPVoid());
    mWindow->GetChildInterface(kMask, cIGZWinBitmap::kIID, mMaskPicture.AsPPVoid());
    mWindow->GetChildInterface(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    if (mMaskPicture) mMaskPicture->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    return true;
}

bool cTSWinProcBadgeThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mIcon = nullptr;
    mButton = nullptr;
    mMaskPicture = nullptr;
    mMask = nullptr;
    mBadge = nullptr;
    return true;
}

bool cTSWinProcBadgeThumbnail::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != kCommandButtonClick) return cRZWinProc4::OnCommand(window, message);
    // The message carries the badge and the window in its two words.
    PostWindowMessageWords(As<cIGZWin>(mWindow->GetParent()), WindowMessage::kCommand, kCommandBadge,
                           reinterpret_cast<uintptr_t>(mBadge.Get()), reinterpret_cast<uintptr_t>(window));
    return true;
}

void cTSWinProcBadgeThumbnail::Update()
{
    if (!mWindow || !mBadge) {
        // DEVIATION(ub-fix): 0x77eb29 hides the icon without checking that the script has one.
        if (mIcon) WindowOf(mIcon.Get())->Hide();
        return;
    }
    if (mButton) {
        const cRZString title = GetBadgeTitle(mBadge.Get());
        mButton->SetTooltip(&title);
    }
    if (!mIcon || !mBadge->GetDefinition()) return;
    const uint32_t width = static_cast<uint32_t>(WindowOf(mIcon.Get())->GetWidth());
    const uint32_t height = static_cast<uint32_t>(WindowOf(mIcon.Get())->GetHeight());
    // The object has a picture for each level.
    const int32_t level = mBadge->GetLevel();
    cRZAutoRefCount<cIGZBuffer> image;
    if (!Thumbnails()->GetScaledPrebuiltThumbnail(mBadge->GetDefinition(), width, height, cIGZBuffer::kIid, image.AsPPVoid(),
                                                  level, true))
        return;
    if (mMask) ui_image::ApplyAlphaMask(mMask.Get(), image.Get());
    mIcon->SetImage(As<cIGZLegacyImage>(image.Get()));
    WindowOf(mIcon.Get())->Invalidate();
    WindowOf(mIcon.Get())->SetVisible(1);
}

// ---- cTSWinProcBadgeGrid ---------------------------------------------------------------------------------------------

cTSWinProcBadgeGrid::cTSWinProcBadgeGrid() {}

cTSWinProcBadgeGrid::~cTSWinProcBadgeGrid() noexcept {}

bool cTSWinProcBadgeGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcBadgeGrid::kIid) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcBadgeGrid *>(this);
    AddRef();
    return true;
}

bool cTSWinProcBadgeGrid::OnGenMessage6(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (mPopup) {
        mPopup->DestroyWindow();
        mPopup = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcBadgeGrid::OnCommand(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->param1 != static_cast<int32_t>(cTSWinProcBadgeThumbnail::kCommandBadge))
        return cTSWinProcGrid::OnCommand(window, message);
    ShowPopup(reinterpret_cast<cITSBadge *>(message->param2), reinterpret_cast<ifaces::cIGZWin *>(message->param3));
    return true;
}

bool cTSWinProcBadgeGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cITSWinProcBadgeThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cITSWinProcBadgeThumbnail::kIid, thumbnail.AsPPVoid())) return false;
    thumbnail->SetBadge(mBadges[index].Get());
    thumbnail->Update();
    return true;
}

bool cTSWinProcBadgeGrid::CreateCell(ifaces::cIGZWin *window, GridCell *cell)
{
    const cRZAutoRefCount<cITSWinProcBadgeThumbnail> thumbnail(new cTSWinProcBadgeThumbnail);
    cRZAutoRefCount<cIGZWinProc> procedure;
    if (!thumbnail->QueryInterface(cIGZWinProc::kIid, procedure.AsPPVoid())) return false;
    if (!LoadUIScript(mThumbnailScriptId, As<cIGZWin>(window), procedure.Get(), nullptr, true)) return false;
    cell->mWindow = thumbnail->GetWindow();
    thumbnail->QueryInterface(1, cell->mWinProc.AsPPVoid());
    return cell->mWindow && cell->mWinProc;
}

bool cTSWinProcBadgeGrid::Attach(ifaces::cIGZWinGen *window, uint32_t thumbnailScriptId)
{
    if (!window) return false;
    mThumbnailScriptId = thumbnailScriptId;
    window->SetWinProc(static_cast<cIGZWinProc *>(this));
    return true;
}

void cTSWinProcBadgeGrid::SetBadges(const BadgeList *badges)
{
    if (SameBadges(mBadges, *badges)) {
        SetPage(mCurrentPage);
    } else {
        mBadges = *badges;
        mCurrentPage = 0;
        UpdateLayout();
    }
    Show();
}

void cTSWinProcBadgeGrid::Show()
{
    if (mWindow) mWindow->SetVisible(1);
}

void cTSWinProcBadgeGrid::Clear()
{
    mBadges.clear();
    mCurrentPage = 0;
    UpdateLayout();
    Show();
}

void cTSWinProcBadgeGrid::ShowPopup(cITSBadge *badge, ifaces::cIGZWin *window)
{
    auto *const header = As<ifaces::cIGZWin>(mWindow->GetChildWindowFromIDRecursive(kHeader));
    if (!header || !badge) {
        if (mPopup) mPopup->Hide();
        return;
    }
    if (!mPopup) {
        mPopup = new cTSWinProcBadgePopup;
        if (!mPopup->LoadWindow()) {
            mPopup = nullptr;
            return;
        }
    }

    cRZString title;
    cRZString description;
    badge->GetName(&title);
    badge->GetDescription(&description);
    cRZAutoRefCount<cIGZBuffer> image;
    if (badge->GetDefinition())
        Thumbnails()->RenderSelectorThumbnail(badge->GetDefinition(), cIGZBuffer::kIid, image.AsPPVoid(), 0);
    mPopup->SetContent(image.Get(), &title, &description);

    mPopup->SetAvoidRect((window ? window : mWindow.Get())->GetScreenAreaPtr());
    const int32_t *const area = header->GetScreenAreaPtr(); // left, top, right, bottom
    mPopup->SetAnchorPosition(area[0], area[1], static_cast<uint32_t>(area[2] - area[0]));
    mPopup->Show();
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using ThumbnailAdapters = cTSWinProcBadgeThumbnailAdapters;

bool __fastcall ThumbnailAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
ThumbnailAdapters::Self *__fastcall ThumbnailAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall ThumbnailAdapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall ThumbnailAdapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall ThumbnailAdapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall ThumbnailAdapters::Update(cITSWinProcBadgeThumbnail *face) { static_cast<Self *>(face)->Self::Update(); }

using GridAdapters = cTSWinProcBadgeGridAdapters;

bool __fastcall GridAdapters::SameBadges(const BadgeList *list, void *, const BadgeList *other)
{
    return ::SameBadges(*list, *other);
}
bool __fastcall GridAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
GridAdapters::Self *__fastcall GridAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self(); // not through the table: this is its slot 5
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall GridAdapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall GridAdapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
bool __fastcall GridAdapters::PopulateCell(Self *self, void *, Self::GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
bool __fastcall GridAdapters::CreateCell(Self *self, void *, ifaces::cIGZWin *window, Self::GridCell *cell)
{
    return self->Self::CreateCell(window, cell);
}
bool __fastcall GridAdapters::Attach(Face *face, void *, ifaces::cIGZWinGen *window, uint32_t thumbnailScriptId)
{
    return static_cast<Self *>(face)->Self::Attach(window, thumbnailScriptId);
}
void __fastcall GridAdapters::SetBadges(Face *face, void *, const BadgeList *badges)
{
    static_cast<Self *>(face)->Self::SetBadges(badges);
}
void __fastcall GridAdapters::Clear(Face *face) { static_cast<Self *>(face)->Self::Clear(); }
void __fastcall GridAdapters::ShowPopup(Self *self, void *, cITSBadge *badge, ifaces::cIGZWin *window)
{
    self->ShowPopup(badge, window);
}
