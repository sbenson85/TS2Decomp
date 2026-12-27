// cTSWinActionQueueIcon (src/ui/cTSWinActionQueueIcon.h). Built /O1 as the game's.
#include "ui/cTSWinActionQueueIcon.h"

#include "game/vtable.h"
#include "gz/LoadUIScript.h"
#include "gz/cGZScriptableControlSet.h"
#include "gz/cGZSndSys.h"
#include "gz/cGZWinMgrW32.h"
#include "ifaces/GscObjectDefTable.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h" // GetCachedServiceObjectD
#include "rz/ServiceGetters.h"
#include "rz/Singleton_20ddfb.h"
#include "rz/StaticGetters2.h"
#include "ts/cITSGlobals.h"
#include "ts/cTSObject.h"
#include "ts/cTSObjectSelector.h"
#include "ts/cTSPerson.h"
#include "ui/UIImageGray.h"
#include "ui/cTSHoverProxyFilter.h"
#include "ui/cTSMainToolbar.h"
#include "ui/cTSUIPaintingService.h" // ApplyAlphaMask
#include "ui/cTSUIPropertyTable.h"
#include "ui/cTSUIServiceManager.h"
#include "ui/cTSUIThumbnailService.h"

#pragma comment(linker, "/alternatename:_cTSWinActionQueueIcon_Constructor=??0cTSWinActionQueueIcon@@QAE@XZ")
#pragma comment(linker, "/alternatename:_cTSWinActionQueueIcon_Destructor=??1cTSWinActionQueueIcon@@UAE@XZ")
#pragma comment(linker, "/alternatename:_ts2_cTSWinActionQueueIcon_vftable=??_7cTSWinActionQueueIcon@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinActionQueueIcon_icon_vftable=??_7cTSWinActionQueueIcon@@6BcITSWinActionQueueIcon@@@")

namespace {

constexpr uint32_t kTimerServiceId = 0x68e9565a;
constexpr char kAnimationSteps[] = "kAnimationSteps";
constexpr char kAnimationDelta[] = "kAnimationDelta";
constexpr uint32_t kNoGuid = 0xffffffff;

void SetShown(const cRZAutoRefCount<cIGZWin> &window, bool shown)
{
    if (!window) return;
    if (shown) window->SetVisible(true);
    else window->Hide();
}

cIGZWin *WindowOf(const cRZAutoRefCount<cIGZWinBitmap> &bitmap) { return static_cast<cIGZWin *>(bitmap->GetWindow()); }

cITSMainToolbar *Toolbar() { return static_cast<cITSMainToolbar *>(GetCachedSingletonB()); }
cIGZSndSys *SoundSystem() { return static_cast<cIGZSndSys *>(GetCachedSoundProbe()); }

cITSUIThumbnailService *Thumbnails()
{
    cITSUIServiceManager *const services = GetUIServiceManager();
    return services ? static_cast<cITSUIThumbnailService *>(services->GetService3()) : nullptr;
}

cITSObjectSelector *DefinitionOf(uint32_t guid)
{
    if (guid == 0 || guid == kNoGuid || !TSGlobals()) return nullptr;
    ifaces::GscObjectDefTable *const definitions = TSGlobals()->GetObjectDefTable();
    return definitions ? static_cast<cITSObjectSelector *>(definitions->FindRecord(guid)) : nullptr;
}

void SetUpSlide(cTSCameraSmoothFloat &value, uint32_t steps, float smallestChange)
{
    value.mSteps = static_cast<int32_t>(steps);
    value.mMinChange = smallestChange;
    value.mMinChangeSq = smallestChange * smallestChange;
    value.Snap(0.0f);
}

} // namespace

cTSWinActionQueueIcon::cTSWinActionQueueIcon() {}

cTSWinActionQueueIcon::~cTSWinActionQueueIcon() noexcept {}

bool cTSWinActionQueueIcon::QueryInterface(uint32_t riid, void **ppv)
{
    if (!ppv) return false;
    if (riid != cITSWinActionQueueIcon::kIid) return cGZWin::QueryInterface(riid, ppv);
    *ppv = static_cast<cITSWinActionQueueIcon *>(this);
    AddRef();
    return true;
}

// ---- the window ------------------------------------------------------------------------------------------------------

bool cTSWinActionQueueIcon::Activate()
{
    if (IsActivated() || !cGZWin::Activate()) return true;
    SetFlag(kFlagOwnBuffer, true);
    SetFlag(kFlagTransparent, true);
    SetFlag(kFlagBlended, true);
    SetFlag(kFlagHitOpaqueOnly, true);
    SetFlag(kFlagFades, true);
    SetFlag(kFlagTimerWindow, true);
    if (cIGZBuffer *const buffer = GetBuffer()) {
        uint32_t transparent = 0;
        buffer->GetTransparentColor(&transparent);
        buffer->Fill(transparent, nullptr);
    }
    const cRZAutoRefCount<cTSHoverProxyFilter> filter(new cTSHoverProxyFilter(this));
    AddMessageHook(As<ifaces::cIGZWinMessageFilter>(static_cast<cIGZWinMessageFilter *>(filter.Get())));
    return true;
}

bool cTSWinActionQueueIcon::Teardown()
{
    if (!IsActivated()) return true;
    mInteraction = nullptr;
    mScript = nullptr;
    mQueueShape = nullptr;
    mSubQueueShape = nullptr;
    mFrame = nullptr;
    mTimer = nullptr;
    mCancelledMark = nullptr;
    mCurrentMark = nullptr;
    mHoverMark = nullptr;
    mPlainBorder = nullptr;
    mLinkedBorder = nullptr;
    mInitialized = false;
    mPlaced = false;
    mSliding = false;
    return cGZWin::Teardown();
}

bool cTSWinActionQueueIcon::Init()
{
    if (mInitialized) return true;
    if (!LoadUIScript(kScript, static_cast<cGZWin *>(this), nullptr, mScript.AsOut(), true)) return false;

    cTSUIPropertyTable properties;
    if (properties.LoadFromChild(this, kProperties)) {
        const uint32_t steps = properties.Has(kAnimationSteps) ? properties.GetNumber(kAnimationSteps, false) : 6;
        const uint32_t delta = properties.Has(kAnimationDelta) ? properties.GetNumber(kAnimationDelta, false) : 1;
        SetUpSlide(mLeft, steps, static_cast<float>(delta));
        SetUpSlide(mTop, steps, static_cast<float>(delta));
    }

    const auto loadShape = [](ifaces::cIGZWin *frame, cRZAutoRefCount<cIGZBuffer> &shape) {
        cRZAutoRefCount<cIGZWinBitmap> picture;
        if (frame && frame->GetChildInterface(kPicture, cIGZWinBitmap::kIID, picture.AsPPVoid()))
            picture->GetImage(cIGZBuffer::kIid, shape.AsPPVoid());
    };
    ifaces::cIGZWin *const queueFrame = GetChildWindowFromID(kQueueFrame);
    loadShape(queueFrame, mQueueShape);
    ifaces::cIGZWin *const subQueueFrame = GetChildWindowFromID(kSubQueueFrame);
    loadShape(subQueueFrame, mSubQueueShape);
    mSubQueueGap = queueFrame && subQueueFrame ? subQueueFrame->GetTop() - queueFrame->GetBottom() : 0;

    QueryServiceInto<kTimerServiceId, cIGZTimerService::kIid>(mTimer.AsPPVoid());
    Hide();
    mInitialized = true;
    return true;
}

bool cTSWinActionQueueIcon::Show()
{
    if (!GetParent()) {
        auto *const manager = static_cast<cIGZWinMgr *>(GetCachedServiceObjectD());
        if (auto *const main = manager ? As<ifaces::cIGZWin>(manager->GetMainWindow()) : nullptr)
            main->InsertChild(As<ifaces::cIGZWin>(static_cast<cIGZWin *>(this)));
    }
    if (GetParent() && !IsVisible()) {
        SetFlag(kFlagRaisable, true);
        BringToFront();
        SetFlag(kFlagRaisable, false);
        SetVisible(true);
    }
    return IsVisible();
}

bool cTSWinActionQueueIcon::Remove()
{
    Hide();
    ifaces::cIGZWin *const parent = GetParent();
    return parent ? parent->RemoveChild(As<ifaces::cIGZWin>(static_cast<cIGZWin *>(this))) : true;
}

// ---- the mouse -------------------------------------------------------------------------------------------------------

bool cTSWinActionQueueIcon::OnMouseDown(int32_t, int32_t, uint32_t)
{
    Cancel();
    return true;
}

bool cTSWinActionQueueIcon::OnMouseDownR(int32_t, int32_t, uint32_t)
{
    Cancel();
    return true;
}

bool cTSWinActionQueueIcon::OnMouseEnter(uint32_t)
{
    SetHovered(true);
    return true;
}

bool cTSWinActionQueueIcon::OnMouseExit(uint32_t)
{
    SetHovered(false);
    return true;
}

void cTSWinActionQueueIcon::SetHovered(bool hovered)
{
    mHovered = hovered;
    SetShown(mHoverMark, hovered);
}

void cTSWinActionQueueIcon::Cancel()
{
    if (mCancelled || !mInteraction) return;
    if (cITSPerson *const actor = Actor()) mCancelled = actor->TryCancelInteraction(mInteraction->GetSerial());
    if (!mCancelled) return;
    if (Toolbar()) Toolbar()->MarkModified();
    if (SoundSystem()) SoundSystem()->PostEvent(1, ts2_rva_10de53c, 0, 0, 0);
}

// ---- the place -------------------------------------------------------------------------------------------------------

void cTSWinActionQueueIcon::SlideTo(int32_t x, int32_t y)
{
    if (!mPlaced) {
        MoveTo(x, y);
        mPlaced = true;
        return;
    }
    const float left = static_cast<float>(x), top = static_cast<float>(y);
    const bool isThere = mSliding ? mLeft.mTarget == left && mTop.mTarget == top : GetLeft() == x && GetTop() == y;
    if (isThere) return;
    if (!mTimer) {
        MoveTo(x, y);
        return;
    }
    mLeft.mCurrent = static_cast<float>(GetLeft());
    mLeft.SetTarget(left);
    mTop.mCurrent = static_cast<float>(GetTop());
    mTop.SetTarget(top);
    mSlideTime = mTimer->GetTime();
    mSliding = true;
}

bool cTSWinActionQueueIcon::OnTick(uint32_t)
{
    if (!IsVisible()) return true;
    Update(false);
    if (mSliding && mTimer) {
        const uint32_t now = mTimer->GetTime();
        mLeft.Step(now - mSlideTime);
        mTop.Step(now - mSlideTime);
        mSlideTime = now;
        MoveTo(static_cast<int32_t>(mLeft.mCurrent), static_cast<int32_t>(mTop.mCurrent));
        mSliding = static_cast<int32_t>(mLeft.mCurrent) != static_cast<int32_t>(mLeft.mTarget) ||
                   static_cast<int32_t>(mTop.mCurrent) != static_cast<int32_t>(mTop.mTarget);
    }
    return true;
}

// ---- the interaction -------------------------------------------------------------------------------------------------

cITSPerson *cTSWinActionQueueIcon::Actor() const { return static_cast<cITSPerson *>(mInteraction->GetActor()); }

bool cTSWinActionQueueIcon::ShowsInteraction(cITSInteraction *interaction)
{
    return mInteraction && interaction && mInteraction->GetSerial() == interaction->GetSerial();
}

bool cTSWinActionQueueIcon::IsSubQueued() { return mInteraction && mInteraction->GetTypeSubQueue() != 0; }

bool cTSWinActionQueueIcon::SetInteraction(cITSInteraction *interaction)
{
    mInteraction = interaction;
    mPlaced = false;
    if (!mInitialized || !mInteraction) return false;

    auto *const window = As<ifaces::cIGZWin>(static_cast<cIGZWin *>(this));
    SetChildFlagNotify(window, kSubQueueFrame, IsSubQueued(), 0);
    SetChildFlagNotify(window, kQueueFrame, !IsSubQueued(), 0);
    mFrame = As<cIGZWin>(GetChildWindowFromID(IsSubQueued() ? kSubQueueFrame : kQueueFrame));
    if (!mFrame) return false;

    mFrame->GetChildInterface(kCancelledMark, cIGZWin::kIid, mCancelledMark.AsPPVoid());
    mFrame->GetChildInterface(kCurrentMark, cIGZWin::kIid, mCurrentMark.AsPPVoid());
    mFrame->GetChildInterface(kHoverMark, cIGZWin::kIid, mHoverMark.AsPPVoid());
    mFrame->GetChildInterface(kPlainBorder, cIGZWin::kIid, mPlainBorder.AsPPVoid());
    mFrame->GetChildInterface(kLinkedBorder, cIGZWin::kIid, mLinkedBorder.AsPPVoid());
    mFrame->GetChildInterface(kPicture, cIGZWinBitmap::kIID, mPicture.AsPPVoid());
    mFrame->GetChildInterface(kPrebuiltBackground, cIGZWin::kIid, mPrebuiltBackground.AsPPVoid());

    mFrame->MoveTo(0, 0);
    SetSize(mFrame->GetWidth(), mFrame->GetHeight());
    SetLinked(false);
    SetHovered(false);
    Update(true);
    return true;
}

void cTSWinActionQueueIcon::SetLinked(bool linked)
{
    SetShown(mPlainBorder, !linked);
    SetShown(mLinkedBorder, linked);
}

void cTSWinActionQueueIcon::Update(bool refresh)
{
    if (!mInteraction) return;
    if (mInteraction->GetNameSet() || refresh) SetCaption(mInteraction->GetName());

    mCancelled = mInteraction->GetFlag8();
    SetShown(mCancelledMark, mCancelled);

    mCurrent = false;
    if (cITSPerson *const actor = Actor())
        mCurrent = ShowsInteraction(IsSubQueued() ? actor->GetSelectedInteraction() : actor->GetCurrentInteraction());
    SetShown(mCurrentMark, mCurrent && !mHovered);

    if (mPicture) UpdatePicture(refresh);
}

// ORIGINAL-BUG: 0x7ade06 asks for the picture only when it is of something else than last time, but puts it on the window
// anew when whether the interaction can be cancelled has changed too: the icon is left without a picture then.
void cTSWinActionQueueIcon::UpdatePicture(bool refresh)
{
    if (refresh) {
        mPictureObject = 0;
        mPictureGuid = 0;
        mPictureState = 0;
    }
    const cRZAutoRefCount<cIGZBuffer> shape(IsSubQueued() ? mSubQueueShape : mQueueShape);
    cRZAutoRefCount<cIGZBuffer> image;
    bool isPrebuilt = false;
    if (shape && LoadPicture(refresh, shape.Get(), image, isPrebuilt)) refresh = true;

    cITSPerson *const actor = Actor();
    const bool cancellable = actor && actor->CanCancelInteraction(mInteraction->GetSerial());
    if (cancellable != mCancellable) refresh = true;
    mCancellable = cancellable;
    if (!refresh) return;

    if (image) {
        if (!mCancellable) ui_image::ConvertToGray(image.Get(), 0.3f, 0.6f, 0.1f);
        ui_image::ApplyAlphaMask(shape.Get(), image.Get());
        mPicture->SetImage(As<cIGZLegacyImage>(image.Get()));
        WindowOf(mPicture)->SetVisible(true);
    } else {
        WindowOf(mPicture)->Hide();
    }
    SetShown(mPrebuiltBackground, isPrebuilt);
    WindowOf(mPicture)->SetFlag(kFlagBufferAlpha, !isPrebuilt);
}

bool cTSWinActionQueueIcon::LoadPicture(bool refresh, cIGZBuffer *shape, cRZAutoRefCount<cIGZBuffer> &image,
                                        bool &isPrebuilt)
{
    cITSUIThumbnailService *const thumbnails = Thumbnails();
    if (!thumbnails) return false;

    auto *const object = static_cast<cITSObject *>(mInteraction->GetGroupObject());
    const int16_t objectId = object ? static_cast<int16_t>(object->GetObjectId()) : int16_t{0};
    uint32_t guid = 0, state = 0;
    mInteraction->GetParameters(&guid, &state);
    if (!object && guid == 0) return false;
    if (!refresh && objectId == mPictureObject && guid == mPictureGuid && state == mPictureState) return false;
    mPictureObject = objectId;
    mPictureGuid = guid;
    mPictureState = state;

    const uint32_t width = shape->GetWidth(), height = shape->GetHeight();
    if (cITSObjectSelector *const definition = DefinitionOf(guid)) {
        // IsPortalType also says so of a person's definition: the picture is the Sim's.
        if (definition->IsPortalType())
            thumbnails->GetScaledSelectorThumbnail(definition, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true, true);
        else
            thumbnails->GetScaledCatalogThumbnail(&isPrebuilt, definition, width, height, cIGZBuffer::kIid,
                                                  image.AsPPVoid(), true, static_cast<int32_t>(state));
    } else {
        thumbnails->GetScaledObjectThumbnail(&isPrebuilt, object, width, height, cIGZBuffer::kIid, image.AsPPVoid(), true,
                                             static_cast<int32_t>(state));
    }
    return true;
}
