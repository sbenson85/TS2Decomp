#include "ui/cGZWinDragAndDropManager.h"

#include <algorithm>
#include <new>

#include "gz/GZCOM.h"
#include "gz/cGZBuffer.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZWinMgrW32.h"
#include "gz/cIGZMessageTarget.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZWin.h"
#include "misc/UtilitiesC.h"
#include "rz/StaticGetters.h"

namespace {

constexpr uint32_t kDefaultDragWindowSize = 16;
constexpr uint32_t kSnapshotColorFormat = 9;
constexpr uint32_t kKeyEscape = 0x1bu;

} // namespace

// 0x96f321 (58 bytes)
cGZWinDragData::cGZWinDragData() = default;

// 0x96f3cb (60 bytes)
cGZWinDragData::~cGZWinDragData() = default;

// 0x96f44a (141 bytes)
cGZWinDragData &cGZWinDragData::operator=(const cGZWinDragData &other)
{
    mDragType = other.mDragType;
    mVariant.Assign(other.mVariant);
    mSourceWin = other.mSourceWin;
    mOriginX = other.mOriginX;
    mOriginY = other.mOriginY;
    mTargetWin = other.mTargetWin;
    mCurrentX = other.mCurrentX;
    mCurrentY = other.mCurrentY;
    mDragBuffer = other.mDragBuffer;
    mDropBuffer = other.mDropBuffer;
    mDropState = other.mDropState;
    mPendingDrag = other.mPendingDrag;
    mButtonType = other.mButtonType;
    return *this;
}

// 0x92f74b (36 bytes): COM class 0xac0874d8 factory, returns the cIGZSystemService (+8) face.
cIGZSystemService *__cdecl cGZWinDragAndDropManager::Create()
{
    cGZWinDragAndDropManager *manager = new cGZWinDragAndDropManager;
    return manager ? static_cast<cIGZSystemService *>(manager) : nullptr;
}

// 0x96f35b (112 bytes)
cGZWinDragAndDropManager::cGZWinDragAndDropManager()
    : rz::cRZSystemService(kServiceId, kServicePriority, kServicePriority)
{
}

// 0x96f407 (67 bytes; deleting destructor 0x96f4e7)
// Implicit destruction matches 0x96f407 order: mDragWindows _Tidy -> cGZWin::~cGZWin (other bases are trivial).
cGZWinDragAndDropManager::~cGZWinDragAndDropManager() = default;

// 0x970065 (84 bytes)
bool cGZWinDragAndDropManager::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWin::kIid) {
        *ppv = static_cast<cIGZWin *>(this);
    } else if (riid == cIGZSystemService::kIID) {
        *ppv = static_cast<cIGZSystemService *>(this);
    } else if (riid == cIGZWinDragAndDropManager::kIid) {
        *ppv = static_cast<cIGZWinDragAndDropManager *>(this);
    } else if (riid == cIGZWinMessageFilter::kIid) {
        *ppv = static_cast<cIGZWinMessageFilter *>(this);
    } else {
        return false;
    }
    AddRef();
    return true;
}

// Folded 0x1b914d (overrides cGZWin::AddRef on face +36 as well as all other faces)
uint32_t cGZWinDragAndDropManager::AddRef()
{
    return rz::cRZSystemService::AddRef();
}

// Folded 0x1b9517 (overrides cGZWin::Release on face +36 as well as all other faces)
uint32_t cGZWinDragAndDropManager::Release()
{
    return rz::cRZSystemService::Release();
}

// 0x96ffcd (117 bytes; shared with cIGZSystemService::Init and cGZWin::Activate)
bool cGZWinDragAndDropManager::Init()
{
    if (!mInitialized) {
        mInitialized = true;
        if (!mDragData) mDragData = new cGZWinDragData;
    }
    SetFlag(kFlagClearBuffer, 1);
    SetFlag(kFlagTransparent, 1);
    SetFlag(kFlagBlended, 1);
    return cGZWin::Activate();
}

// 0x970291 (84 bytes; shared with cIGZSystemService::Shutdown and cGZWin::Teardown)
bool cGZWinDragAndDropManager::Shutdown()
{
    if (!mInitialized) return false;
    mInitialized = false;
    if (mDragData) {
        delete mDragData;
        mDragData = nullptr;
    }
    mDragWindows.clear();
    const bool result = cGZWin::Teardown();
    mWinMgr = nullptr;
    return result;
}

// +36 slot 4 thunk 0x97004a -> 0x96ffcd
bool cGZWinDragAndDropManager::Activate()
{
    return cGZWinDragAndDropManager::Init();
}

// +36 slot 5 thunk 0x9702ed -> 0x970291
bool cGZWinDragAndDropManager::Teardown()
{
    return cGZWinDragAndDropManager::Shutdown();
}

// 0x970342 (87 bytes)
bool cGZWinDragAndDropManager::BeginDrag(const cGZWinDragData *data, bool waitForMove)
{
    if (!mInitialized) return false;
    if (IsDragging()) CancelDrag();
    if (data && data->mDragType != 0) {
        *mDragData = *data;
        mDragData->mPendingDrag = waitForMove;
        if (!waitForMove) AttachDragWindow();
    }
    return true;
}

// 0x96f6ca (97 bytes)
bool cGZWinDragAndDropManager::CancelDrag()
{
    if (!mInitialized) return false;
    if (IsDragging() && mDragData) {
        if (!mDragData->mPendingDrag) {
            SendDragMessage(mDragData->mTargetWin.Get(), mDragData->mSourceWin.Get(), kMsgDragCanceled, mDragData,
                            mDragData->mCurrentX, mDragData->mCurrentY);
        }
        ClearDragData();
    }
    if (cGZWin::HasCapture()) cGZWin::ReleaseCapture();
    return true;
}

// 0x96f9f1 (60 bytes)
bool cGZWinDragAndDropManager::EndDrag()
{
    if (!mInitialized) return false;
    if (mDragData) {
        SendDragMessage(mDragData->mTargetWin.Get(), mDragData->mSourceWin.Get(), kMsgDragDropped, mDragData,
                        mDragData->mCurrentX, mDragData->mCurrentY);
        ClearDragData();
    }
    return true;
}

// 0x970052 (19 bytes)
bool cGZWinDragAndDropManager::IsDragging()
{
    return mDragData != nullptr && mDragData->mDragType != 0;
}

// 0x970280 (17 bytes)
void cGZWinDragAndDropManager::SetDragData(const cGZWinDragData *data)
{
    if (mDragData) *mDragData = *data;
}

// 0x96f778 (104 bytes)
void cGZWinDragAndDropManager::InitDragData(cGZWinDragData *out, uint32_t dragType, const cRZVariant *variant,
                                            ifaces::cIGZWin *sourceWin, uint32_t buttonType, int32_t originX,
                                            int32_t originY, cIGZBuffer *dragBuffer, cIGZBuffer *dropBuffer)
{
    out->mDragType = dragType;
    out->mVariant.Assign(*variant);
    out->mSourceWin = sourceWin;
    out->mButtonType = buttonType;
    out->mOriginX = originX;
    out->mOriginY = originY;
    out->mTargetWin = nullptr;
    out->mCurrentX = 0;
    out->mCurrentY = 0;
    out->mDragBuffer = dragBuffer;
    out->mDropBuffer = dropBuffer;
    out->mDropState = 0;
    out->mPendingDrag = false;
}

// 0x96f509 (61 bytes)
bool cGZWinDragAndDropManager::SetWindowDraggableByID(uint32_t windowId, ifaces::cIGZWin *root, bool enable)
{
    ifaces::cIGZWin *searchRoot = root;
    if (!searchRoot) {
        searchRoot = GetMainWindow();
        if (!searchRoot) return false;
    }
    ifaces::cIGZWin *target = static_cast<ifaces::cIGZWin *>(searchRoot->GetChildWindowFromIDRecursive(windowId));
    if (!target) return false;
    return SetWindowDraggable(target, enable);
}

// 0x96f546 (181 bytes)
bool cGZWinDragAndDropManager::SetWindowDraggable(ifaces::cIGZWin *window, bool enable)
{
    cRZAutoRefCount<ifaces::cIGZWin> guard(window);
    auto it = std::find_if(mDragWindows.begin(), mDragWindows.end(),
                           [window](const cRZAutoRefCount<ifaces::cIGZWin> &entry) { return entry.Get() == window; });
    if (enable) {
        if (it == mDragWindows.end()) {
            window->AddMessageHook(static_cast<cIGZWinMessageFilter *>(this));
            mDragWindows.push_back(guard);
            return false;
        }
    } else if (it != mDragWindows.end()) {
        (*it)->RemoveMessageHook(static_cast<cIGZWinMessageFilter *>(this));
        mDragWindows.erase(it);
    }
    return true;
}

// 0x96ff38 (149 bytes; +36 slot 101)
bool cGZWinDragAndDropManager::Draw()
{
    if (!IsDragging()) {
        DetachFromParent();
        return true;
    }
    cIGZBuffer *buffer = (mDragData->mDropState == 1) ? mDragData->mDropBuffer.Get() : mDragData->mDragBuffer.Get();
    if (buffer) {
        const cGZRect srcRect = *buffer->GetBoundsPtr();
        cGZRect dstRect;
        dstRect.left = mLocalArea[0];
        dstRect.top = mLocalArea[1];
        dstRect.right = mLocalArea[0] - srcRect.left + srcRect.right;
        dstRect.bottom = mLocalArea[1] - srcRect.top + srcRect.bottom;
        mDrawContext->DrawTextureStretched(buffer, &srcRect, &dstRect);
    }
    return true;
}

// 0x96fbd1 (35 bytes; +36 slot 151)
bool cGZWinDragAndDropManager::OnKeyDown(uint32_t key, uint32_t /*modifiers*/)
{
    if (key == kKeyEscape && IsDragging()) CancelDrag();
    return true;
}

// 0x96fbf4 (28 bytes; +36 slots 155 and 156)
bool cGZWinDragAndDropManager::OnMouseDown(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/)
{
    if (IsDragging()) CancelDrag();
    return true;
}

bool cGZWinDragAndDropManager::OnMouseDownR(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/)
{
    if (IsDragging()) CancelDrag();
    return true;
}

// 0x96febf (58 bytes; +36 slot 157)
bool cGZWinDragAndDropManager::OnMouseUp(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/)
{
    if (IsDragging() && mDragData->mButtonType == cGZWinDragData::kButtonLeft) {
        if (!mDragData->mPendingDrag) {
            EndDrag();
        } else {
            CancelDrag();
        }
    }
    return true;
}

// 0x96fef9 (58 bytes; +36 slot 158)
bool cGZWinDragAndDropManager::OnMouseUpR(int32_t /*x*/, int32_t /*y*/, uint32_t /*keys*/)
{
    if (IsDragging() && mDragData->mButtonType == cGZWinDragData::kButtonRight) {
        if (!mDragData->mPendingDrag) {
            EndDrag();
        } else {
            CancelDrag();
        }
    }
    return true;
}

// 0x96fba0 (49 bytes; +36 slot 161)
bool cGZWinDragAndDropManager::OnCaptureChanged(ifaces::cIGZWin * /*oldCapture*/, ifaces::cIGZWin *newCapture)
{
    if (newCapture != Self() && IsDragging()) CancelDrag();
    return true;
}

// 0x96f5fb (207 bytes)
void cGZWinDragAndDropManager::AttachDragWindow()
{
    if (!mDragData) return;
    ifaces::cIGZWin *mainWin = GetMainWindow();
    if (!mainWin || mainWin->HasChild(Self())) return;
    int32_t x = mDragData->mOriginX;
    int32_t y = mDragData->mOriginY;
    mDragData->mSourceWin->ConvertPointTo(mainWin, &x, &y);
    MoveTo(x, y);
    int32_t width = kDefaultDragWindowSize;
    int32_t height = kDefaultDragWindowSize;
    if (mDragData->mDragBuffer) {
        width = static_cast<int32_t>(mDragData->mDragBuffer->GetWidth());
        height = static_cast<int32_t>(mDragData->mDragBuffer->GetHeight());
    }
    SetSize(width, height);
    mainWin->InsertChild(Self());
}

// 0x96f72b (77 bytes)
void cGZWinDragAndDropManager::ClearDragData()
{
    mDragData->mDragType = 0;
    mDragData->mSourceWin = nullptr;
    mDragData->mTargetWin = nullptr;
    mDragData->mDragBuffer = nullptr;
    mDragData->mDropBuffer = nullptr;
}

// 0x96fa2d (371 bytes)
void cGZWinDragAndDropManager::EnsureDragBuffers()
{
    if (!IsDragging()) return;
    if (mDragData->mDragBuffer && mDragData->mDropBuffer) return;

    cRZAutoRefCount<cIGZBuffer> snapshot;
    GZCOM()->GetClassObject(cGZBuffer::kClassId, cIGZBuffer::kIid, snapshot.AsPPVoid());
    cRZAutoRefCount<cIGZBuffer> srcBuf(static_cast<cIGZBuffer *>(mDragData->mSourceWin->GetBuffer()));
    if (srcBuf) {
        const uint32_t bits = ColorFormatBits(kSnapshotColorFormat);
        const uint32_t height = srcBuf->GetHeight();
        const uint32_t width = srcBuf->GetWidth();
        snapshot->Init(width, height, kSnapshotColorFormat, bits);
        uint32_t transparentColor = 0;
        snapshot->GetTransparentColor(&transparentColor);
        snapshot->Fill(transparentColor, nullptr);
        const cGZRect srcBounds = srcBuf->GetBounds();
        const cGZRect dstBounds = snapshot->GetBounds();
        snapshot->Blt(srcBuf.Get(), &srcBounds, &dstBounds, nullptr);
        if (!mDragData->mDragBuffer) mDragData->mDragBuffer = snapshot;
        if (!mDragData->mDropBuffer) mDragData->mDropBuffer = snapshot;
    }
    mDragData->mSourceWin->SetFlag(kFlagOwnBuffer, mSavedSourceOwnBuffer ? 1 : 0);
}

// 0x9700d9 (34 bytes)
void cGZWinDragAndDropManager::DetachFromParent()
{
    if (mParent) {
        mParent->RemoveChild(Self());
        mParent = nullptr;
    }
}

// 0x9702f5 (77 bytes)
void cGZWinDragAndDropManager::PrepareSourceBufferFlag()
{
    if (!IsDragging()) return;
    if (mDragData->mDragBuffer && mDragData->mDropBuffer) return;
    mSavedSourceOwnBuffer = mDragData->mSourceWin->IsFlagSet(kFlagOwnBuffer);
    mDragData->mSourceWin->SetFlag(kFlagOwnBuffer, 1);
}

// 0x9700fb (174 bytes, __stdcall, ret 0xc)
void __stdcall cGZWinDragAndDropManager::SendDragMessageStruct(ifaces::cIGZWin *target, ifaces::cIGZWin *source,
                                                               WindowMessage *message)
{
    cRZAutoRefCount<cIGZMessageTarget> msgTarget;
    ServiceQueryHolder holder{nullptr};
    holder.QueryWithIdsA();
    if (cIGZWinMgr *winMgr = static_cast<cIGZWinMgr *>(holder.mObject)) {
        if (target && winMgr->IsWindowRegistered(As<cIGZUnknown>(target))) {
            if (target->QueryInterface(cIGZMessageTarget::kIid, msgTarget.AsPPVoid())) {
                msgTarget->DoMessage(AsTargetMessage(message));
            }
        }
        if (source && winMgr->IsWindowRegistered(As<cIGZUnknown>(source))) {
            if (source->QueryInterface(cIGZMessageTarget::kIid, msgTarget.AsPPVoid())) {
                msgTarget->DoMessage(AsTargetMessage(message));
            }
        }
    }
    holder.ReleaseObject();
}

// 0x9701a9 (61 bytes, __stdcall, ret 0x18)
void __stdcall cGZWinDragAndDropManager::SendDragMessage(ifaces::cIGZWin *target, ifaces::cIGZWin *source,
                                                         uint32_t msgId, cGZWinDragData *data, int32_t x, int32_t y)
{
    if (!target && !source) return;
    WindowMessage message;
    message.id = msgId;
    message.object = data;
    message.param2 = x;
    message.param3 = static_cast<uint32_t>(y);
    SendDragMessageStruct(target, source, &message);
}

// 0x9701e6 (154 bytes, __cdecl ChildVisitor)
bool __cdecl cGZWinDragAndDropManager::FindTargetVisitor(ifaces::cIGZWin * /*parent*/, uint32_t /*childId*/,
                                                         ifaces::cIGZWin *child, cGZWinDragAndDropManager *manager)
{
    if (!child || !manager) return false;
    cGZWinDragData *data = manager->GetDragData();
    if (!data) return false;
    const int32_t x = data->mCurrentX;
    const int32_t y = data->mCurrentY;
    if (child != data->mSourceWin.Get() && child != manager->Self() && child->IsFlagSet(kFlagVisible) &&
        !child->IsFlagSet(kFlagIgnoresMouse) && child->ContainsScreenPoint(x, y)) {
        data->mTargetWin = child;
        child->VisitChildren(cIGZWin::kIid, FindTargetVisitorWord(), manager);
    }
    return true;
}

// 0x96f35b constructor adapter
cGZWinDragAndDropManager *__fastcall cGZWinDragAndDropManagerAdapters::Construct(void *memory, void * /*edx*/)
{
    return ::new (memory) cGZWinDragAndDropManager;
}
