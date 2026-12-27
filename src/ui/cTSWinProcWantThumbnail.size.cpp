// cTSWinProcWantThumbnail (src/ui/cTSWinProcWantThumbnail.h).
#include "ui/cTSWinProcWantThumbnail.h"

#include "game/vtable.h"
#include "gz/cGZWin.h"
#include "gz/cIGZWin.h"
#include "gz/cIGZWinBtn.h"
#include "gz/cRZKeyboard.h"
#include "misc/UtilitiesD.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "rz/cRZString.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSNeighborManager.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSWantDefinition.h"
#include "ts/cTSWantSimulator.h"
#include "ui/cIGZLegacyImage.h"
#include "ui/cIGZWinBitmap.h"
#include "ui/cTSUICommandManager.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinProcWantThumbnail_Constructor=??0cTSWinProcWantThumbnail@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinProcWantThumbnail_Destructor=??1cTSWinProcWantThumbnail@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantThumbnail_vftable=??_7cTSWinProcWantThumbnail@@6BcRZWinProc4@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinProcWantThumbnail_face_vftable=??_7cTSWinProcWantThumbnail@@6BcITSWinProcWantThumbnail@@@")

namespace {

constexpr uint32_t kMsgAnimationEnded = 0xad9ddd08; // parameter 1: the animation's window
// The button's commands (cGZWinBtn).
constexpr int32_t kButtonToggled = 0x287259f6; // selects the want
constexpr int32_t kButtonClicked = 0x287259f0; // locks and unlocks it

constexpr uint32_t kWindowIid = 0x22ba0121;
constexpr uint32_t kBufferIid = 0x20732180;
constexpr uint32_t kControlKey = 0x11;

constexpr char kWantGlow[] = "ui_wf_want_glow";
constexpr char kFearGlow[] = "ui_wf_fear_glow";

void ShowChild(cIGZWin *window, uint32_t child, uint32_t shown)
{
    SetChildFlagNotify(As<ifaces::cIGZWin>(window), child, shown, 0);
}

void StopAnimation(cITSWinAnimatedBMP *animation)
{
    if (!animation) return;
    animation->Stop();
    static_cast<cIGZWin *>(animation->GetWindow())->Hide();
}

cITSUIThumbnailService *ThumbnailService()
{
    return static_cast<cITSUIThumbnailService *>(GetUIServiceManager()->GetService3());
}

cIGZWin *WindowOf(cIGZWinBitmap *bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

// The picture on the bitmap, or the bitmap hidden without one.
void ShowImage(cIGZWinBitmap *bitmap, cIGZLegacyImage *image)
{
    if (!image) {
        WindowOf(bitmap)->Hide();
        return;
    }
    bitmap->SetImage(image);
    WindowOf(bitmap)->SetVisible(1);
}

} // namespace

// ---- construction ----------------------------------------------------------------------------------------------------

cTSWinProcWantThumbnail::cTSWinProcWantThumbnail() {}

cTSWinProcWantThumbnail::~cTSWinProcWantThumbnail() noexcept {}

bool cTSWinProcWantThumbnail::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinProcWantThumbnail::kIID) return cRZWinProc4::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinProcWantThumbnail *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinProcWantThumbnail::OnGenMessage5(ifaces::cIGZWin *window, WindowMessage *)
{
    mWindow = As<cIGZWin>(window);
    if (!mWindow) return false;
    mWindow->GetChildInterfaceRecursive(kFrame, kWindowIid, mFrame.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kPicture, kWindowIid, mPicture.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kRolledWantAnimation, cITSWinAnimatedBMP::kIid, mRolledWant.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kRolledFearAnimation, cITSWinAnimatedBMP::kIid, mRolledFear.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kFulfilledAnimation, cITSWinAnimatedBMP::kIid, mFulfilled.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kReplacedAnimation, cITSWinAnimatedBMP::kIid, mReplaced.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kNewWantAnimation, cITSWinAnimatedBMP::kIid, mNewWant.AsPPVoid());
    mWindow->GetChildInterfaceRecursive(kNewFearAnimation, cITSWinAnimatedBMP::kIid, mNewFear.AsPPVoid());
    return true;
}

bool cTSWinProcWantThumbnail::OnGenMessage6(ifaces::cIGZWin *, WindowMessage *)
{
    mWindow = nullptr;
    mWant = nullptr;
    mFrame = nullptr;
    mPicture = nullptr;
    mRolledWant = nullptr;
    mRolledFear = nullptr;
    mFulfilled = nullptr;
    mReplaced = nullptr;
    mNewWant = nullptr;
    mNewFear = nullptr;
    return true;
}

bool cTSWinProcWantThumbnail::DoWinProcMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    if (message->id != kMsgAnimationEnded || !IsWindowVisibleInHierarchy(mWindow.Get()))
        return cRZWinProc4::DoWinProcMessage(window, message);
    StopAnimations();
    switch (message->param1) {
    case kFulfilledAnimation:
    case kReplacedAnimation: // the old want is gone, the new one comes
        if (mPicture) mPicture->Hide();
        StartAnimation(mWant->GetDefinition()->IsFear() ? mNewFear.Get() : mNewWant.Get(), mWant.Get());
        break;
    case kNewWantAnimation:
    case kNewFearAnimation:
    case kRolledWantAnimation:
    case kRolledFearAnimation: ShowPicture(mWant.Get()); break;
    }
    return true;
}

bool cTSWinProcWantThumbnail::OnCommand(ifaces::cIGZWin *, WindowMessage *message)
{
    switch (message->param1) {
    case kButtonClicked:
        if (mWant) TellParent(mWant->IsLocked() ? kUnlockWant : kLockWant);
        return true;
    case kButtonToggled:
        if (cRZKeyboard::AsyncKeyDown(kControlKey) && TSGlobals()->TestingCheatsEnabled()) RecordWant();
        else if (mWant) TellParent(kSelectWant);
        return true;
    default: return false;
    }
}

void cTSWinProcWantThumbnail::TellParent(uint32_t message)
{
    ifaces::cIGZWin *const parent = mWindow ? mWindow->GetParent() : nullptr;
    if (!parent) return;
    WindowMessage told{};
    told.id = message;
    told.object = mWant.Get();
    As<cIGZWin>(parent)->DoMessage(AsTargetMessage(&told));
}

// With the testing cheats on, control and the button fulfil the want: for the Sim it is about, when it says it is about
// one (its definition names what picks the Sims), and otherwise for the Sim who has it.
void cTSWinProcWantThumbnail::RecordWant()
{
    if (!mWant || mNeighborId <= 0) return;
    cITSWantSimulator *const wants = TSGlobals()->GetWantFearService();
    if (!wants) return;
    const cRZString *const simArray = wants->GetWantDefinition(mWant->GetGuid())->GetSimArrayTree();
    const auto subject = static_cast<int16_t>(mWant->GetParam()->value);
    auto *const neighbors = As<cITSNeighborManager>(TSGlobals()->GetNeighborManager());
    const bool isAboutSim = neighbors->GetNeighbor(subject, 1) && !simArray->IsEmpty();
    wants->RecordWant(isAboutSim ? subject : mNeighborId, mWant.Get());
}

// ---- the want --------------------------------------------------------------------------------------------------------

void cTSWinProcWantThumbnail::SetWant(cITSWantInstance *want, bool isReplaced, bool isRolled, bool show)
{
    if (!mWindow || !mFrame) return;
    SetSelected(false);
    StopAnimations();
    ShowButton(0);
    if (!want) {
        if (show) mWindow->Hide();
    } else {
        if (show) mWindow->SetVisible(1);
        const bool isFear = want->GetDefinition()->IsFear() != 0;
        ShowChild(mFrame.Get(), kWantBack, !isFear);
        ShowChild(mFrame.Get(), kFearBack, isFear);
        if (isReplaced && mWant) {
            const bool isFulfilled = mWant->HasId();
            if (isFulfilled && mFulfilled) mFulfilled->SetStartSound(isFear ? kFearGlow : kWantGlow);
            StartAnimation(isFulfilled ? mFulfilled.Get() : mReplaced.Get(), want);
        } else if (isRolled && !want->IsLocked()) {
            if (mPicture) mPicture->Hide();
            StartAnimation(isFear ? mRolledFear.Get() : mRolledWant.Get(), want);
        } else {
            ShowPicture(want);
        }
    }
    mWant = want;
    RedrawFrame();
}

// The want's picture comes when the animation ends, or at once when there is none.
void cTSWinProcWantThumbnail::StartAnimation(cITSWinAnimatedBMP *animation, cITSWantInstance *want)
{
    if (animation) animation->Start();
    else ShowPicture(want);
}

void cTSWinProcWantThumbnail::StopAnimations()
{
    for (const auto *animation : {&mRolledWant, &mRolledFear, &mFulfilled, &mReplaced, &mNewWant, &mNewFear})
        StopAnimation(animation->Get());
}

void cTSWinProcWantThumbnail::SetLocked(bool locked)
{
    if (!mWant) return;
    mWant->SetLocked(locked);
    if (mPicture) ShowChild(mPicture.Get(), kLockMark, mWant->IsLocked());
}

void cTSWinProcWantThumbnail::SetSelected(bool selected)
{
    mIsSelected = selected;
    if (mPicture) FindChildAndSetEnabled(mPicture.Get(), kButton, selected);
}

void cTSWinProcWantThumbnail::ShowButton(uint32_t shown)
{
    if (mPicture) ShowChild(mPicture.Get(), kButton, shown);
}

void cTSWinProcWantThumbnail::RedrawFrame()
{
    if (mFrame) mFrame->Invalidate();
}

void cTSWinProcWantThumbnail::ShowPicture(cITSWantInstance *want)
{
    if (!mPicture) return;
    if (!want) {
        mPicture->Hide();
    } else {
        ShowButton(1);
        mPicture->SetVisible(1);
        ShowChild(mPicture.Get(), kLevel2Mark, want->GetDefinition()->GetLevel() == 2);
        ShowChild(mPicture.Get(), kInfluenceMark, want->GetDefinition()->GetInfluence() != 0);
        ShowChild(mPicture.Get(), kLockMark, want->IsLocked());
        cRZAutoRefCount<cIGZWinBtn> button;
        if (mPicture->GetChildInterfaceRecursive(kButton, cIGZWinBtn::kIID, button.AsPPVoid())) {
            cRZString description;
            want->FormatDescription(&description, true, '\n', '\n');
            button->SetTooltip(&description);
        }
        ShowPrimaryIcon(want);
        ShowSecondaryIcon(want);
    }
    if (mWindow) mWindow->Invalidate();
}

// What the want is about: a Sim's portrait, an object's picture, or else the want's own icon.
void cTSWinProcWantThumbnail::ShowPrimaryIcon(cITSWantInstance *want)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!mPicture->GetChildInterfaceRecursive(kPrimaryIcon, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    const uint32_t width = WindowOf(bitmap.Get())->GetWidth(), height = WindowOf(bitmap.Get())->GetHeight();
    cRZAutoRefCount<cIGZLegacyImage> image;
    bool isStored = false; // not rendered
    if (cITSUIThumbnailService *const thumbnails = ThumbnailService()) {
        auto *const target = As<cITSObjectSelector>(want->GetTargetSelector());
        if (!target) {
            const cGZPersistResourceKey icon = want->GetPrimaryIcon();
            isStored = thumbnails->GetResourceThumbnail(&icon, width, height, kBufferIid, image.AsPPVoid(), true);
        } else if (target->IsPortalType()) {
            thumbnails->GetScaledSelectorThumbnail(target, width, height, kBufferIid, image.AsPPVoid(), true, true);
        } else {
            thumbnails->GetScaledCatalogThumbnail(&isStored, target, width, height, kBufferIid, image.AsPPVoid(), true,
                                                  want->GetLevel());
        }
    }
    ShowImage(bitmap.Get(), image.Get());
    if (image) WindowOf(bitmap.Get())->SetFlag(cGZWin::kFlagBufferAlpha, !isStored);
}

void cTSWinProcWantThumbnail::ShowSecondaryIcon(cITSWantInstance *want)
{
    cRZAutoRefCount<cIGZWinBitmap> bitmap;
    if (!mPicture->GetChildInterfaceRecursive(kSecondaryIcon, cIGZWinBitmap::kIID, bitmap.AsPPVoid())) return;
    const uint32_t width = WindowOf(bitmap.Get())->GetWidth(), height = WindowOf(bitmap.Get())->GetHeight();
    cRZAutoRefCount<cIGZLegacyImage> image;
    if (cITSUIThumbnailService *const thumbnails = ThumbnailService()) {
        const cGZPersistResourceKey icon = want->GetSecondaryIcon();
        thumbnails->GetResourceThumbnail(&icon, width, height, kBufferIid, image.AsPPVoid(), true);
    }
    ShowImage(bitmap.Get(), image.Get());
}

// ---- the game's slot RVAs --------------------------------------------------------------------------------------------

using Adapters = cTSWinProcWantThumbnailAdapters;

bool __fastcall Adapters::QueryInterface(Self *self, void *, uint32_t riid, void **ppv)
{
    return self->Self::QueryInterface(riid, ppv);
}
cTSWinProcWantThumbnail *__fastcall Adapters::DeletingDestructor(Self *self, void *, uint32_t flags)
{
    self->cTSWinProcWantThumbnail::~cTSWinProcWantThumbnail();
    if (flags & 1) ::operator delete(self, sizeof(Self));
    return self;
}
bool __fastcall Adapters::DoWinProcMessage(Self *self, void *, ifaces::cIGZWin *window, WindowMessage *message)
{
    return self->Self::DoWinProcMessage(window, message);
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
void __fastcall Adapters::SetWant(Face *face, void *, cITSWantInstance *want, bool isReplaced, bool isRolled, bool show)
{
    static_cast<Self *>(face)->Self::SetWant(want, isReplaced, isRolled, show);
}
void __fastcall Adapters::SetLocked(Face *face, void *, bool locked) { static_cast<Self *>(face)->Self::SetLocked(locked); }
void __fastcall Adapters::SetSelected(Face *face, void *, bool selected)
{
    static_cast<Self *>(face)->Self::SetSelected(selected);
}
