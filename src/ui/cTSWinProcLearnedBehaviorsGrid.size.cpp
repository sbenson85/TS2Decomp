// The learned behaviours of a pet: the grid, its thumbnails and its popup (src/ui/cTSWinProcLearnedBehaviorsGrid.h).
// Built /O1 as the game's.
#include "ui/cTSWinProcLearnedBehaviorsGrid.h"

#include "gz/cIGZBuffer.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinText.h"
#include "ifaces/cIGZCOM.h"
#include "ifaces/cIGZWin.h"
#include "rz/StaticGetters.h"
#include "ts/cTSLearnedBehavior.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSPerson.h"
#include "ui/ItemImages.h"
#include "ui/VacationDialogParts.h" // TableText
#include "ui/cIGZWinGen.h"
#include "ui/cITSWinProcFillBar.h"
#include "ui/cTSUILearnedBehaviorsListCtrl.h" // FormatShownSimName
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIWinListBox.h"               // PersonOf, NeighborOf, GetNumericProperty
#include "ui/cTSWinProcBusinessRewardPopup.h" // popup_picture

#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLearnedBehaviorThumbnail_vftable=??_7cTSWinProcLearnedBehaviorThumbnail@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcLearnedBehaviorThumbnail_Constructor=??0cTSWinProcLearnedBehaviorThumbnail@@QAE@_N@Z")
#pragma comment(linker, "/alternatename:_cTSWinProcLearnedBehaviorThumbnail_Destructor=??1cTSWinProcLearnedBehaviorThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLearnedBehaviorPopup_vftable=??_7cTSWinProcLearnedBehaviorPopup@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLearnedBehaviorPopup_face_vftable=??_7cTSWinProcLearnedBehaviorPopup@@6BcITSWinProcPopup@@@")
#pragma comment(linker, "/alternatename:_cTSWinProcLearnedBehaviorPopup_Constructor=??0cTSWinProcLearnedBehaviorPopup@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLearnedBehaviorPopup_Destructor=??1cTSWinProcLearnedBehaviorPopup@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLearnedBehaviorsGrid_vftable=??_7cTSWinProcLearnedBehaviorsGrid@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLearnedBehaviorsGrid_grid_vftable=??_7cTSWinProcLearnedBehaviorsGrid@@6BcITSWinProcGrid@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLearnedBehaviorsGrid_msgtarget_vftable=??_7cTSWinProcLearnedBehaviorsGrid@@6BcIGZMessageTarget@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcLearnedBehaviorsGrid_simctrl_vftable=??_7cTSWinProcLearnedBehaviorsGrid@@6B@")
#pragma comment(linker, "/alternatename:_cTSWinProcLearnedBehaviorsGrid_Constructor=??0cTSWinProcLearnedBehaviorsGrid@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcLearnedBehaviorsGrid_Destructor=??1cTSWinProcLearnedBehaviorsGrid@@UAE@XZ")

using Window = ifaces::cIGZWin;

namespace {

constexpr uint32_t kWindowIid = 0x22ba0121; // cIGZWin

} // namespace

// ---- cTSWinProcLearnedBehaviorThumbnail -----------------------------------------------------------------------------

cTSWinProcLearnedBehaviorThumbnail::cTSWinProcLearnedBehaviorThumbnail(bool describes) : mDescribes(describes) {}

cTSWinProcLearnedBehaviorThumbnail::~cTSWinProcLearnedBehaviorThumbnail() noexcept {}

bool cTSWinProcLearnedBehaviorThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr || riid != kIID) return cTSWinProcGridThumbnail::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcLearnedBehaviorThumbnail::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcGridThumbnail::OnGenMessage5(window, message)) return false;
    cRZAutoRefCount<cIGZWinBitmap> shape;
    mWindow->GetChildInterface(kMask, cIGZWinBitmap::kIID, shape.AsPPVoid());
    if (shape) shape->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());

    cRZAutoRefCount<cIGZWinGen> progress;
    if (mWindow->GetChildInterfaceRecursive(kProgress, cIGZWinGen::kIID, progress.AsPPVoid())) {
        GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, mProgress.AsPPVoid());
        if (mProgress) {
            mProgress->SetOrientation(cITSWinProcFillBar::kVertical);
            mProgress->SetStyle(cITSWinProcFillBar::kFromBottom);
            mProgress->SetMin(-cTSLearnedBehavior::kLearnedScore);
            mProgress->SetMax(cTSLearnedBehavior::kLearnedScore);
            progress->SetWinProc(mProgress->AsWinProc());
        }
    }
    mWindow->GetChildInterface(kLabel, cIGZWinBtn::kIID, mLabel.AsPPVoid());
    return true;
}

bool cTSWinProcLearnedBehaviorThumbnail::OnGenMessage6(Window *window, WindowMessage *message)
{
    mMask = nullptr;
    mBehavior = nullptr;
    mProgress = nullptr;
    mLabel = nullptr;
    return cTSWinProcGridThumbnail::OnGenMessage6(window, message);
}

uint32_t cTSWinProcLearnedBehaviorThumbnail::GetItemId() { return mBehavior ? mBehavior->GetBehaviorId() : 0; }

void cTSWinProcLearnedBehaviorThumbnail::SetBehavior(cITSLearnedBehavior *behavior, bool refresh)
{
    mBehavior = behavior;
    if (refresh) Refresh();
}

void cTSWinProcLearnedBehaviorThumbnail::Refresh()
{
    constexpr uint16_t kTextTable = 0xe8;
    constexpr uint16_t kNameAndDescription = 1; // a format of the two
    constexpr uint32_t kTextGroup = 0x7f96c284;

    if (!mPicture) return;
    cRZAutoRefCount<cIGZBuffer> image;
    cRZString pictureTooltip; // the catalogue's texts
    cRZString labelTooltip;   // those of the behaviour's own string table
    if (mBehavior) {
        const ThumbnailSize size = SizeOfPicture(mPicture.Get());
        if (GetBehaviorImage(mBehavior.Get(), image.AsPPVoid(), &size) && mMask) {
            ui_image::ApplyAlphaMask(mMask.Get(), image.Get());
        }
        mBehavior->GetName(&pictureTooltip, false);
        mBehavior->GetName(&labelTooltip, true);
        if (mDescribes) {
            const vacation_ui::TableText format(kTextTable, kNameAndDescription, kTextGroup);
            cRZString name = pictureTooltip;
            cRZString description;
            mBehavior->GetDescription(&description, false);
            pictureTooltip.Sprintf(format.ToChar(), name.ToChar(), description.ToChar());
            name.Copy(labelTooltip);
            mBehavior->GetDescription(&description, true);
            labelTooltip.Sprintf(format.ToChar(), name.ToChar(), description.ToChar());
        }
    }
    mPicture->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));
    SetTooltip(&pictureTooltip);
    if (mLabel && !labelTooltip.IsEmpty()) mLabel->SetTooltip(&labelTooltip);
    ShowProgress();
}

void cTSWinProcLearnedBehaviorThumbnail::ShowProgress()
{
    if (mBehavior && mProgress) mProgress->SetValue(mBehavior->GetScore(), true, false);
}

// ---- cTSWinProcLearnedBehaviorPopup ---------------------------------------------------------------------------------

cTSWinProcLearnedBehaviorPopup::cTSWinProcLearnedBehaviorPopup() {}

cTSWinProcLearnedBehaviorPopup::~cTSWinProcLearnedBehaviorPopup() noexcept {}

bool cTSWinProcLearnedBehaviorPopup::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcPopup::OnGenMessage5(window, message)) return false;
    auto *const popup = static_cast<Window *>(mWindow.mObject);
    cRZAutoRefCount<cIGZWinBitmap> shape;
    if (popup->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, shape.AsPPVoid())) {
        shape->GetImage(cIGZBuffer::kIid, mMask.AsPPVoid());
    }
    popup->GetChildInterfaceRecursive(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    popup->GetChildInterfaceRecursive(kName, kWindowIid, mName.AsPPVoid());
    popup->GetChildInterfaceRecursive(kDescription, cIGZWinText::kIID, mDescription.AsPPVoid());
    return true;
}

bool cTSWinProcLearnedBehaviorPopup::OnGenMessage6(Window *window, WindowMessage *message)
{
    // ORIGINAL-BUG: 0x7d58ab lets go of the first three, but not of mDescription, which stays until the popup goes.
    mMask = nullptr;
    mPicture = nullptr;
    mName = nullptr;
    return cTSWinProcPopup::OnGenMessage6(window, message);
}

void cTSWinProcLearnedBehaviorPopup::SetBehavior(cITSLearnedBehavior *behavior)
{
    auto *const popup = static_cast<Window *>(mWindow.mObject);
    if (popup == nullptr || behavior == nullptr) return;

    cRZAutoRefCount<cIGZBuffer> image;
    const ThumbnailSize ownSize{};
    GetBehaviorImage(behavior, image.AsPPVoid(), &ownSize);
    if (image && mPicture) {
        popup_picture::FitToMask(image, mMask.Get());
        mPicture->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));
    }
    if (mName) {
        cRZString name;
        behavior->GetName(&name, false);
        mName->SetCaption(&name);
    }

    // The popup grows with the description, keeping the margin below it, and never gets smaller.
    int32_t bottom = popup->GetHeight();
    int32_t margin = 0;
    if (mDescription) {
        cRZString description;
        behavior->GetDescription(&description, false);
        margin = popup->GetHeight() - mDescription->GetWindow()->GetBottom();
        mDescription->SetCaption(&description);
        mDescription->SizeToText(false, false);
        bottom = mDescription->GetWindow()->GetBottom();
        if (bottom < popup->GetHeight()) {
            bottom = popup->GetHeight();
            margin = 0;
        }
    }
    popup->SetHeight(bottom + margin);
}

// ---- cTSWinProcLearnedBehaviorsGrid ---------------------------------------------------------------------------------

cTSWinProcLearnedBehaviorsGrid::cTSWinProcLearnedBehaviorsGrid() : cTSUISimCtrl() {} // with no Sim

cTSWinProcLearnedBehaviorsGrid::~cTSWinProcLearnedBehaviorsGrid() noexcept {}

bool cTSWinProcLearnedBehaviorsGrid::QueryInterface(uint32_t riid, void **ppv)
{
    if (ppv == nullptr) return false;
    if (riid != kIID) return cTSWinProcGrid::QueryInterface(riid, ppv);
    *ppv = this;
    AddRef();
    return true;
}

bool cTSWinProcLearnedBehaviorsGrid::OnGenMessage5(Window *window, WindowMessage *message)
{
    if (!cTSWinProcGrid::OnGenMessage5(window, message)) return false;
    cTSUIPropertyTable properties;
    if (properties.LoadFromChild(reinterpret_cast<cIGZWin *>(mWindow.Get()), kProperties)) {
        GetNumericProperty(&properties, "kLearnedBehaviorsTypeMask", &mKinds);
    }
    if (mWindow->GetChildInterfaceRecursive(kNothingText, kWindowIid, mNothingText.AsPPVoid())) {
        mNothingFormat.Copy(*static_cast<const cIGZString *>(mNothingText->GetCaption()));
    }
    mWindow->GetChildInterfaceRecursive(kHeader, cIGZWinText::kIID, mHeader.AsPPVoid());
    return true;
}

bool cTSWinProcLearnedBehaviorsGrid::OnGenMessage6(Window *window, WindowMessage *message)
{
    mBehaviors.Clear();
    if (mPopup) {
        mPopup->DestroyWindow();
        mPopup = nullptr;
    }
    return cTSWinProcGrid::OnGenMessage6(window, message);
}

bool cTSWinProcLearnedBehaviorsGrid::PopulateCell(GridCell *cell, uint32_t index)
{
    if (!cell->mWinProc || index >= GetItemCount()) return false;
    cRZAutoRefCount<cTSWinProcLearnedBehaviorThumbnail> thumbnail;
    if (!cell->mWinProc->QueryInterface(cTSWinProcLearnedBehaviorThumbnail::kIID, thumbnail.AsPPVoid())) return false;
    thumbnail->SetBehavior(mBehaviors[index], true);
    return true;
}

uint32_t cTSWinProcLearnedBehaviorsGrid::GetItemIndex(uint32_t itemId)
{
    const uint32_t count = mBehaviors.Size();
    for (uint32_t i = 0; i < count; ++i) {
        if (mBehaviors[i] != nullptr && mBehaviors[i]->GetBehaviorId() == itemId) return i;
    }
    return ~0u;
}

bool cTSWinProcLearnedBehaviorsGrid::OnItemSelected(Window *window, const WindowMessage *message)
{
    cTSWinProcGrid::OnItemSelected(window, message);
    ShowPopup(window);
    return false;
}

cTSWinProcGridThumbnail *cTSWinProcLearnedBehaviorsGrid::CreateThumbnail()
{
    return new cTSWinProcLearnedBehaviorThumbnail(true);
}

void cTSWinProcLearnedBehaviorsGrid::UpdateLayout()
{
    CollectBehaviors();
    if (mNothingText) {
        if (GetItemCount() == 0) {
            cRZString text = FormatShownSimName(mNothingFormat, this);
            mNothingText->SetCaption(&text);
            mNothingText->SetVisible(true);
        } else {
            mNothingText->Hide();
        }
    }
    cTSWinProcGrid::UpdateLayout();
}

void cTSWinProcLearnedBehaviorsGrid::Refresh() { UpdateLayout(); }

void cTSWinProcLearnedBehaviorsGrid::CollectBehaviors()
{
    constexpr int32_t kAnyScore = INT32_MIN;

    mBehaviors.Clear();
    if (cITSPerson *const person = PersonOf(this)) {
        person->CollectLearnedBehaviors(&mBehaviors, mKinds, kAnyScore);
    } else if (cITSNeighbor *const neighbor = NeighborOf(this)) {
        neighbor->RunRelationshipQuery(&mBehaviors, mKinds, kAnyScore);
    }
}

cITSLearnedBehavior *cTSWinProcLearnedBehaviorsGrid::GetSelectedBehavior()
{
    const int32_t index = GetFirstSelectedIndex();
    return index != -1 ? mBehaviors[static_cast<uint32_t>(index)] : nullptr;
}

bool cTSWinProcLearnedBehaviorsGrid::LoadPopup()
{
    if (!mPopup) {
        mPopup = new cTSWinProcLearnedBehaviorPopup;
        if (!mPopup->LoadWindow()) mPopup = nullptr;
    }
    return static_cast<bool>(mPopup);
}

void cTSWinProcLearnedBehaviorsGrid::ShowPopup(Window *window)
{
    if (!mHeader || !LoadPopup()) return;
    cITSLearnedBehavior *const behavior = GetSelectedBehavior();
    if (behavior == nullptr) {
        mPopup->Hide();
        return;
    }
    mPopup->SetBehavior(behavior);
    mPopup->SetAvoidRect((window ? window : mWindow.Get())->GetScreenAreaPtr());
    // DEVIATION(ub-fix): 0x77fe5a takes the text label's interface for its window and calls past the end of its vtable;
    // the scripts of the game have a header that is no text label, so that it never gets here.
    const int32_t *const area = mHeader->GetWindow()->GetScreenAreaPtr(); // left, top, right, bottom
    mPopup->SetAnchorPosition(area[0], area[1], static_cast<uint32_t>(area[2] - area[0]));
    mPopup->Show();
}

// ---- The game's RVAs ------------------------------------------------------------------------------------------------

using ThumbnailAdapters = cTSWinProcLearnedBehaviorThumbnailAdapters;
using PopupAdapters = cTSWinProcLearnedBehaviorPopupAdapters;
using GridAdapters = cTSWinProcLearnedBehaviorsGridAdapters;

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
uint32_t __fastcall ThumbnailAdapters::GetItemId(Self *self) { return self->Self::GetItemId(); }
void __fastcall ThumbnailAdapters::SetBehavior(Self *self, void *, cITSLearnedBehavior *behavior, bool refresh)
{
    self->SetBehavior(behavior, refresh);
}
void __fastcall ThumbnailAdapters::Refresh(Self *self) { self->Refresh(); }
void __fastcall ThumbnailAdapters::ShowProgress(Self *self) { self->ShowProgress(); }

PopupAdapters::Self *__fastcall PopupAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall PopupAdapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall PopupAdapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
void __fastcall PopupAdapters::SetBehavior(Self *self, void *, cITSLearnedBehavior *behavior)
{
    self->SetBehavior(behavior);
}

bool __fastcall GridAdapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
GridAdapters::Self *__fastcall GridAdapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->Self::~Self();
    if ((flags & 1) != 0) operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall GridAdapters::OnGenMessage5(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall GridAdapters::OnGenMessage6(Self *self, void *, Window *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall GridAdapters::PopulateCell(Self *self, void *, GridCell *cell, uint32_t index)
{
    return self->Self::PopulateCell(cell, index);
}
uint32_t __fastcall GridAdapters::GetItemIndex(Self *self, void *, uint32_t itemId)
{
    return self->Self::GetItemIndex(itemId);
}
bool __fastcall GridAdapters::OnItemSelected(Self *self, void *, Window *window, const WindowMessage *message)
{
    return self->Self::OnItemSelected(window, message);
}
cTSWinProcGridThumbnail *__fastcall GridAdapters::CreateThumbnail(Self *self) { return self->Self::CreateThumbnail(); }
void __fastcall GridAdapters::UpdateLayout(cITSWinProcGrid *face) { static_cast<Self *>(face)->Self::UpdateLayout(); }
void __fastcall GridAdapters::RefreshSim(cTSUISimCtrl *face) { static_cast<Self *>(face)->Self::Refresh(); }
void __fastcall GridAdapters::CollectBehaviors(Self *self) { self->CollectBehaviors(); }
cITSLearnedBehavior *__fastcall GridAdapters::GetSelectedBehavior(Self *self) { return self->GetSelectedBehavior(); }
bool __fastcall GridAdapters::LoadPopup(Self *self) { return self->LoadPopup(); }
void __fastcall GridAdapters::ShowPopup(Self *self, void *, Window *window) { self->ShowPopup(window); }
