// cTSWinProcRelationshipThumbnail (src/ui/cTSWinProcRelationshipThumbnail.h). Built /O1 as the game's.
#include "ui/cTSWinProcRelationshipThumbnail.h"

#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters.h"
#include "rz/cRZString.h"
#include "ts/cTSNeighbor.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSPerson.h"
#include "ts/cTSRelationshipTable.h"
#include "ui/HoverProxies.h"
#include "ui/RelationshipParts.h"
#include "ui/VacationDialogParts.h"
#include "ui/cIGZWinGen.h"
#include "ui/cTSUIBridge.h"
#include "ui/cTSUICommandTargetWindow.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"
#include "ui/cTSWinProcSimlessLotValueUI.h" // FormatIntegerLocalized

#include <algorithm>

#pragma comment(linker, "/alternatename:_cTSWinProcRelationshipThumbnail_Constructor=??0cTSWinProcRelationshipThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcRelationshipThumbnail_Destructor=??1cTSWinProcRelationshipThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRelationshipThumbnail_vftable=??_7cTSWinProcRelationshipThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcRelationshipThumbnail_face_vftable=??_7cTSWinProcRelationshipThumbnail@@6BcITSWinProcRelationshipThumbnail@@@")

using namespace relationship_ui;

namespace {

// The scores of a relationship (cITSRelationshipTable's values).
constexpr uint32_t kDailyValue = 0;
constexpr uint32_t kLifetimeValue = 2;
constexpr int32_t kBestScore = 100;
constexpr uint32_t kBarOrientation = 1;

// The pictures of the icon image, side by side.
constexpr int32_t kIconPictures = 12;
enum Icon : uint32_t {
    kLove = 0,
    kCrush = 1,
    kMarried = 5,
    kEngaged = 6,
    kFriend = 7,
    kEnemy = 8,
    kBestFriend = 9,
    kGoingSteady = 10,
    kBestFriendForever = 11,
};

// The pet marks, by what they stand for.
enum PetMark {
    kPackMark = 0,
    kMasterMark = 1,
    kPetFamilyMark = 2,
    kPetFriendMark = 3,
    kGender0Mark = 4,
    kGender1Mark = 5,
    kMineMark = 6,
    kEnemyMark = 7,
    kPetBestFriendMark = 8,
};

// A clock's image: the frames side by side, from full to empty.
constexpr int32_t kClockFrames = 24;
constexpr int32_t kClockFrameWidth = 50;

struct ImageRect {
    int32_t mLeft, mTop, mRight, mBottom;
};

cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

void SetVisible(const cRZAutoRefCount<cIGZWinBitmap> &bitmap, bool visible)
{
    if (bitmap) WindowOf(bitmap.Get())->SetVisible(visible);
}

// The entry of a relationship icon's name; 0 for a picture without one.
uint16_t IconText(uint32_t icon)
{
    switch (icon) {
    case kLove: return 0x1a;
    case kCrush: return 0x1b;
    case kMarried: return 0x19;
    case kEngaged: return 0x18;
    case kFriend: return 0x1e;
    case kEnemy: return 0x1f;
    case kBestFriend: return 0x1d;
    case kGoingSteady: return 0x1c;
    case kBestFriendForever: return 0x29;
    default: return 0;
    }
}

// The clock for a ratio above nothing: 1 is a full one. `shownFrame` is the frame it shows, from 1.
void ShowClock(cIGZWinBitmap *clock, float ratio, int32_t &shownFrame)
{
    const int32_t frame = std::clamp(static_cast<int32_t>((1.0f - ratio) * kClockFrames), 0, kClockFrames - 1);
    if (frame + 1 != shownFrame) {
        shownFrame = frame + 1;
        ImageRect rect;
        clock->GetImageRect(&rect.mLeft);
        const int32_t width = rect.mRight - rect.mLeft;
        rect.mLeft = frame * kClockFrameWidth;
        rect.mRight = rect.mLeft + width;
        clock->SetImageRect(&rect.mLeft);
        WindowOf(clock)->Invalidate();
    }
    WindowOf(clock)->SetVisible(1);
}

void HideClock(cIGZWinBitmap *clock, int32_t &shownFrame)
{
    WindowOf(clock)->Hide();
    shownFrame = 0;
}

// A score the player has dragged, stored as the relationship's value `index` if it has that many.
void StoreScore(cITSWinProcFillBar *bar, cITSRelationshipTable *relationships, cITSNeighbor *other, uint32_t index)
{
    if (!bar || !bar->IsChanged()) return;
    bar->SetChanged(false);
    const uint32_t id = static_cast<int16_t>(other->GetId());
    if (relationships->GetValueCount(id) > index) relationships->SetValue(id, index, bar->GetValue());
}

} // namespace

void __stdcall ShowRelationshipIcon(cIGZWinBitmap *bitmap, uint32_t icon)
{
    if (!bitmap) return;
    cRZAutoRefCount<cIGZBuffer> image;
    if (bitmap->GetImage(cIGZBuffer::kIid, image.AsPPVoid())) {
        const int32_t width = static_cast<uint32_t>(image->GetWidth()) / kIconPictures;
        const int32_t left = width * static_cast<int32_t>(icon);
        const ImageRect rect = {left, 0, left + width, static_cast<int32_t>(image->GetHeight())};
        bitmap->SetImageRect(&rect.mLeft);
        WindowOf(bitmap)->SetVisible(1);
        WindowOf(bitmap)->SetNeedsRedraw();
    }
    cRZString name;
    if (const uint16_t entry = IconText(icon))
        name.Copy(*vacation_ui::TableText(kHumanTexts, entry, kTextGroup).AsInterface());
    WindowOf(bitmap)->SetCaption(&name);
}

cTSWinProcRelationshipThumbnail::cTSWinProcRelationshipThumbnail() {}

cTSWinProcRelationshipThumbnail::~cTSWinProcRelationshipThumbnail() noexcept {}

bool cTSWinProcRelationshipThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcRelationshipThumbnail::kIid) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcRelationshipThumbnail *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcRelationshipThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(Control::kFamilyMark, cIGZWin::kIid, mFamilyMark.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kButton, cIGZWinBtn::kIID, mButton.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPortrait, cIGZWinBitmap::kIID, mPortrait.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kCrushIcon, cIGZWinBitmap::kIID, mCrushIcon.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kFriendIcon, cIGZWinBitmap::kIID, mFriendIcon.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kRomanceIcon, cIGZWinBitmap::kIID, mRomanceIcon.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kBestFriendIcon, cIGZWinBitmap::kIID, mBestFriendIcon.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kDailyText, cIGZWinText::kIID, mDailyText.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kLifetimeText, cIGZWinText::kIID, mLifetimeText.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kRatioAClock, cIGZWinBitmap::kIID, mRatioAClock.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kRatioBClock, cIGZWinBitmap::kIID, mRatioBClock.AsPPVoid());
    for (int i = 0; i < kLevelMarks; ++i)
        mWindow->GetChildInterfaceRecursive(kFirstLevelMark + i, cIGZWinBitmap::kIID, mLevelMarks[i].AsPPVoid());
    for (int i = 0; i < kPetMarks; ++i)
        mWindow->GetChildInterfaceRecursive(kFirstPetMark + i, cIGZWinBitmap::kIID, mPetMarks[i].AsPPVoid());
    AttachBar(kDailyBar, mDailyBar);
    AttachBar(kLifetimeBar, mLifetimeBar);
    if (mPortrait) mPortrait->GetImage(cIGZBuffer::kIid, mPortraitMask.AsPPVoid());
    hover_proxies::Install(mWindow.Get());
    return true;
}

void cTSWinProcRelationshipThumbnail::AttachBar(uint32_t control, cRZAutoRefCount<cITSWinProcFillBar> &bar)
{
    cRZAutoRefCount<cIGZWinGen> host;
    if (!mWindow->GetChildInterfaceRecursive(control, cIGZWinGen::kIID, host.AsPPVoid())) return;
    if (!static_cast<uint8_t>(
            GZCOM()->GetClassObject(cITSWinProcFillBar::kClassId, cITSWinProcFillBar::kIid, bar.AsPPVoid())))
        return;
    bar->SetOrientation(kBarOrientation);
    bar->SetMin(-kBestScore);
    bar->SetMax(kBestScore);
    bar->SetEditable(TSGlobals()->TestingCheatsEnabled());
    bar->SetHostWindow(As<ifaces::cIGZWin>(mWindow.Get()));
    host->SetWinProc(bar->AsWinProc());
}

bool cTSWinProcRelationshipThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mRelationship = nullptr;
    mCrushIcon = nullptr;
    mFriendIcon = nullptr;
    mRomanceIcon = nullptr;
    mBestFriendIcon = nullptr;
    mPortrait = nullptr;
    mPortraitMask = nullptr;
    mButton = nullptr;
    mDailyText = nullptr;
    mLifetimeText = nullptr;
    mDailyBar = nullptr;
    mLifetimeBar = nullptr;
    mFamilyMark = nullptr;
    mRatioAClock = nullptr;
    mRatioBClock = nullptr;
    for (auto &mark : mLevelMarks) mark = nullptr;
    for (auto &mark : mPetMarks) mark = nullptr;
    return true;
}

bool cTSWinProcRelationshipThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    if (message->param1 == kButtonClicked) {
        SetSelected(true);
        // The window's user data is the window to tell.
        if (mWindow && mWindow->GetUserData()) {
            SendWindowMessageValues(reinterpret_cast<ifaces::cIGZWin *>(mWindow->GetUserData()),
                                    WindowMessage::kCommand, kDescribePerson, mId, 0);
        }
        return true;
    }
    if (message->param1 != kBarChanged) return false;
    StoreDraggedScores();
    return true;
}

void cTSWinProcRelationshipThumbnail::StoreDraggedScores()
{
    if (!mRelationship) return;
    cITSPerson *const person = SelectedPerson();
    const uint32_t otherId = mRelationship->GetPersonDataId();
    if (!person || !otherId) return;
    cITSNeighborManager *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    if (!neighbors) return;
    cITSNeighbor *const self =
        static_cast<cITSNeighbor *>(neighbors->GetNeighbor(static_cast<int16_t>(person->GetSimRow()), 1));
    cITSNeighbor *const other = static_cast<cITSNeighbor *>(neighbors->FindNeighborByKey(otherId));
    if (!self || !other) return;
    cITSRelationshipTable *const relationships = static_cast<cITSRelationshipTable *>(self->GetRelationshipTable());
    if (!relationships) return;
    StoreScore(mDailyBar.Get(), relationships, other, kDailyValue);
    StoreScore(mLifetimeBar.Get(), relationships, other, kLifetimeValue);
}

// ---- the relationship ------------------------------------------------------------------------------------------------

void cTSWinProcRelationshipThumbnail::SetRelationship(cITSUIBridgeRelationshipInfo *relationship, bool showLevel)
{
    mShowLevel = showLevel;
    mRelationship = relationship;
    if (!mWindow) return;
    mWindow->SetVisible(static_cast<bool>(mRelationship));
    if (!mRelationship) return;
    const bool samePerson = mRelationship->GetPersonDataId() == mId;
    mId = mRelationship->GetPersonDataId();
    ShowName();
    ShowDailyScore();
    ShowLifetimeScore();
    ShowFamilyMark();
    ShowLevelMark();
    ShowRatioA();
    ShowRatioB();
    ShowPetMarks();
    if (!samePerson) ShowPortrait();
}

void cTSWinProcRelationshipThumbnail::SetSelected(bool selected)
{
    if (!mButton) return;
    if (selected) mButton->SetOn();
    else mButton->SetOff();
}

bool cTSWinProcRelationshipThumbnail::InvolvesPet()
{
    if (mRelationship->GetSpecies() != kHuman) return true;
    cITSPerson *const person = SelectedPerson();
    return person && static_cast<int16_t>(person->GetPersonData(kSpeciesData, 1)) != kHuman;
}

void cTSWinProcRelationshipThumbnail::ShowName()
{
    if (mButton) mButton->SetTooltip(mRelationship->GetDisplayName());
}

void cTSWinProcRelationshipThumbnail::ShowDailyScore()
{
    if (mDailyText) mDailyText->SetCaption(FormatIntegerLocalized(mRelationship->GetDailyScore()));
    if (mDailyBar) mDailyBar->SetValue(mRelationship->GetDailyScore(), false, false);
    const bool pet = InvolvesPet();
    if (mCrushIcon) {
        if (!pet && mRelationship->HasCrush()) ShowRelationshipIcon(mCrushIcon.Get(), kCrush);
        else WindowOf(mCrushIcon.Get())->Hide();
    }
    if (mFriendIcon) {
        if (!pet && (mRelationship->IsFriend() || mRelationship->GetValueRatioB() > kLeastRatio))
            ShowRelationshipIcon(mFriendIcon.Get(), kFriend);
        else
            WindowOf(mFriendIcon.Get())->Hide();
    }
}

void cTSWinProcRelationshipThumbnail::ShowLifetimeScore()
{
    if (mLifetimeText) mLifetimeText->SetCaption(FormatIntegerLocalized(mRelationship->GetLifetimeScore()));
    if (mLifetimeBar) mLifetimeBar->SetValue(mRelationship->GetLifetimeScore(), false, false);
    const bool pet = InvolvesPet();
    if (mRomanceIcon) {
        if (pet) WindowOf(mRomanceIcon.Get())->Hide();
        else if (mRelationship->IsMarried()) ShowRelationshipIcon(mRomanceIcon.Get(), kMarried);
        else if (mRelationship->IsEngaged()) ShowRelationshipIcon(mRomanceIcon.Get(), kEngaged);
        else if (mRelationship->IsGoingSteady()) ShowRelationshipIcon(mRomanceIcon.Get(), kGoingSteady);
        else if (mRelationship->IsInLove()) ShowRelationshipIcon(mRomanceIcon.Get(), kLove);
        else WindowOf(mRomanceIcon.Get())->Hide();
    }
    if (mBestFriendIcon) {
        if (pet) WindowOf(mBestFriendIcon.Get())->Hide();
        else if (mRelationship->IsBestFriendForever()) ShowRelationshipIcon(mBestFriendIcon.Get(), kBestFriendForever);
        else if (mRelationship->IsBestFriend()) ShowRelationshipIcon(mBestFriendIcon.Get(), kBestFriend);
        else if (mRelationship->IsEnemy()) ShowRelationshipIcon(mBestFriendIcon.Get(), kEnemy);
        else WindowOf(mBestFriendIcon.Get())->Hide();
    }
}

void cTSWinProcRelationshipThumbnail::ShowFamilyMark()
{
    if (!mFamilyMark) return;
    mFamilyMark->SetVisible(mRelationship->IsFamily() && mRelationship->GetSpecies() == kHuman);
}

// The levels 1 to 3 have one mark, 4 to 7 one each; there is none for the others.
void cTSWinProcRelationshipThumbnail::ShowLevelMark()
{
    const int32_t level = mRelationship->GetLevel1();
    const int32_t shown = level >= 1 && level <= 7 ? std::max(level - 3, 0) : -1;
    for (int32_t i = 0; i < kLevelMarks; ++i) SetVisible(mLevelMarks[i], mShowLevel && i == shown);
}

void cTSWinProcRelationshipThumbnail::ShowRatioA()
{
    if (!mRatioAClock) return;
    const float ratio = mRelationship->GetValueRatioA();
    if (ratio <= kLeastRatio) HideClock(mRatioAClock.Get(), mRatioAFrame);
    else ShowClock(mRatioAClock.Get(), ratio, mRatioAFrame);
}

void cTSWinProcRelationshipThumbnail::ShowRatioB()
{
    if (!mRatioBClock) return;
    const float ratioA = mRelationship->GetValueRatioA();
    const float ratio = mRelationship->GetValueRatioB();
    if (ratioA > kLeastRatio || ratio <= kLeastRatio) HideClock(mRatioBClock.Get(), mRatioBFrame);
    else ShowClock(mRatioBClock.Get(), ratio, mRatioBFrame);
}

void cTSWinProcRelationshipThumbnail::ShowPetMarks()
{
    const int32_t species = SelectedSpecies();
    const bool otherIsPet = mRelationship->GetSpecies() != kHuman;
    const bool pet = InvolvesPet();
    const bool humanToPet = species == kHuman && otherIsPet;
    SetVisible(mPetMarks[kPackMark],
               pet && mRelationship->IsPackMate() && (species == kLargeDog || species == kSmallDog));
    SetVisible(mPetMarks[kPetFamilyMark], pet && mRelationship->IsFamily() && otherIsPet);
    SetVisible(mPetMarks[kPetFriendMark], pet && mRelationship->IsPetFriend() && humanToPet);
    SetVisible(mPetMarks[kPetBestFriendMark], pet && mRelationship->IsPetBestFriend() && humanToPet);
    SetVisible(mPetMarks[kMasterMark], pet && mRelationship->IsMaster());
    SetVisible(mPetMarks[kMineMark], pet && mRelationship->IsMine() && species == kCat);
    SetVisible(mPetMarks[kEnemyMark], pet && mRelationship->IsEnemy());
    const bool gender1 = mRelationship->IsGender1();
    SetVisible(mPetMarks[kGender0Mark], pet && !gender1 && otherIsPet);
    SetVisible(mPetMarks[kGender1Mark], pet && gender1 && otherIsPet);
}

void cTSWinProcRelationshipThumbnail::ShowPortrait()
{
    if (!mPortrait || !GetUIServiceManager()) return;
    cITSUIThumbnailService *const thumbnails =
        static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
    if (!thumbnails) return;
    cIGZWin *const window = WindowOf(mPortrait.Get());
    cRZAutoRefCount<cIGZBuffer> image;
    if (!thumbnails->GetScaledSimThumbnail(mId, window->GetWidth(), window->GetHeight(), cIGZBuffer::kIid,
                                           image.AsPPVoid(), true, true))
        return;
    if (mPortraitMask) ui_image::ApplyAlphaMask(mPortraitMask.Get(), image.Get());
    mPortrait->SetImage(reinterpret_cast<cIGZLegacyImage *>(image.Get()));
    window->Invalidate();
}

// ---- the game's RVAs -------------------------------------------------------------------------------------------------

using Adapters = cTSWinProcRelationshipThumbnailAdapters;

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
bool __fastcall Adapters::OnGenMessage5(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage5(window, message);
}
bool __fastcall Adapters::OnGenMessage6(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnGenMessage6(window, message);
}
bool __fastcall Adapters::OnCommand(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::OnCommand(window, message);
}
void __fastcall Adapters::SetRelationship(Face *face, void *, cITSUIBridgeRelationshipInfo *relationship, bool showLevel)
{
    static_cast<Self *>(face)->Self::SetRelationship(relationship, showLevel);
}
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
bool __fastcall Adapters::InvolvesPet(Self *self) { return self->InvolvesPet(); }
void __fastcall Adapters::ShowName(Self *self) { self->ShowName(); }
void __fastcall Adapters::ShowDailyScore(Self *self) { self->ShowDailyScore(); }
void __fastcall Adapters::ShowLifetimeScore(Self *self) { self->ShowLifetimeScore(); }
void __fastcall Adapters::ShowFamilyMark(Self *self) { self->ShowFamilyMark(); }
void __fastcall Adapters::ShowLevelMark(Self *self) { self->ShowLevelMark(); }
void __fastcall Adapters::ShowRatioA(Self *self) { self->ShowRatioA(); }
void __fastcall Adapters::ShowRatioB(Self *self) { self->ShowRatioB(); }
void __fastcall Adapters::ShowPetMarks(Self *self) { self->ShowPetMarks(); }
void __fastcall Adapters::ShowPortrait(Self *self) { self->ShowPortrait(); }
