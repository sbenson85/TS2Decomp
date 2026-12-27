#include "ui/cGZWinDragAndDropManager.h"

#include <algorithm>
#include <cstdlib>

#include "ifaces/cIGZWin.h"

namespace {

constexpr int32_t kDragThresholdPixels = 3;

} // namespace

// 0x96f7e0 (529 bytes, compiled with /O2; +4 slot 3)
bool cGZWinDragAndDropManager::FilterMessage(ifaces::cIGZWin *window, WindowMessage *message)
{
    cRZAutoRefCount<ifaces::cIGZWin> guard(window);
    auto it = std::find_if(mDragWindows.begin(), mDragWindows.end(),
                           [window](const cRZAutoRefCount<ifaces::cIGZWin> &entry) { return entry.Get() == window; });
    if (it == mDragWindows.end()) return false;

    switch (message->id) {
    case WindowMessage::kKeyDown:
        if (IsDragging()) CancelDrag();
        return false;

    case WindowMessage::kMouseDown: {
        cGZWinDragData dragData;
        const int32_t mouseX = message->MouseX();
        const int32_t mouseY = message->MouseY();
        {
            cRZVariant variant(As<cIGZUnknown>(window));
            InitDragData(&dragData, cGZWinDragData::kDefaultDragType, &variant, window, cGZWinDragData::kButtonLeft,
                         mouseX, mouseY, nullptr, nullptr);
        }
        BeginDrag(&dragData, true);
        return false;
    }

    case WindowMessage::kMouseUp:
        CancelDrag();
        return false;

    case WindowMessage::kMouseMove:
        if (IsDragging() && mDragData->mPendingDrag) {
            if (!mDragData->mSourceWin || mDragData->mSourceWin.Get() != window) {
                mDragData->mPendingDrag = false;
                return false;
            }
            int32_t curX = message->MouseX();
            int32_t curY = message->MouseY();
            int32_t origX = mDragData->mOriginX;
            int32_t origY = mDragData->mOriginY;
            window->AddOffset(&curX, &curY);
            mDragData->mSourceWin->AddOffset(&origX, &origY);
            if (std::abs(curX - origX) > kDragThresholdPixels || std::abs(curY - origY) > kDragThresholdPixels) {
                mDragData->mPendingDrag = false;
                SendDragMessage(mDragData->mTargetWin.Get(), mDragData->mSourceWin.Get(), kMsgDragStarted, mDragData,
                                mDragData->mCurrentX, mDragData->mCurrentY);
                PrepareSourceBufferFlag();
                AttachDragWindow();
                cGZWin::TakeFocus();
                cGZWin::SetCapture();
                return true;
            }
        }
        return false;

    default:
        return false;
    }
}

// 0x96fc10 (687 bytes, compiled with /O2; +36 slot 159)
bool cGZWinDragAndDropManager::OnMouseMove(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if (!IsDragging()) {
        CancelDrag();
        return true;
    }
    if (mDragData->mPendingDrag) return true;

    EnsureDragBuffers();

    cIGZBuffer *resizeBuf = nullptr;
    if (mDragData->mDropState == 0 && mDragData->mDragBuffer) {
        const int32_t bufW = static_cast<int32_t>(mDragData->mDragBuffer->GetWidth());
        if (GetWidth() != bufW || GetHeight() != static_cast<int32_t>(mDragData->mDragBuffer->GetHeight())) {
            resizeBuf = mDragData->mDragBuffer.Get();
        }
    } else if (mDragData->mDropState == 1 && mDragData->mDropBuffer) {
        const int32_t bufW = static_cast<int32_t>(mDragData->mDropBuffer->GetWidth());
        if (GetWidth() != bufW) {
            resizeBuf = mDragData->mDropBuffer.Get();
        } else {
            const int32_t bufH = static_cast<int32_t>(mDragData->mDropBuffer->GetHeight());
            if (GetHeight() != bufH) resizeBuf = mDragData->mDropBuffer.Get();
        }
    }
    if (resizeBuf) {
        const int32_t h = static_cast<int32_t>(resizeBuf->GetHeight());
        const int32_t w = static_cast<int32_t>(resizeBuf->GetWidth());
        SetSize(w, h);
    }

    const float scaleX =
        static_cast<float>(GetWidth()) / static_cast<float>(mDragData->mSourceWin->GetWidth());
    const float scaleY =
        static_cast<float>(GetHeight()) / static_cast<float>(mDragData->mSourceWin->GetHeight());
    const int32_t dx = x - static_cast<int32_t>(static_cast<float>(mDragData->mOriginX) * scaleX);
    const int32_t dy = y - static_cast<int32_t>(static_cast<float>(mDragData->mOriginY) * scaleY);
    if (dx != 0 || dy != 0) MoveBy(dx, dy);

    mDragData->mCurrentX = x;
    mDragData->mCurrentY = y;
    AddOffset(&mDragData->mCurrentX, &mDragData->mCurrentY);

    ifaces::cIGZWin *prevTarget = mDragData->mTargetWin.Get();
    mDragData->mTargetWin = nullptr;
    for (ifaces::cIGZWin *parent = static_cast<ifaces::cIGZWin *>(mDragData->mSourceWin->GetParent());
         !mDragData->mTargetWin && parent != nullptr;
         parent = static_cast<ifaces::cIGZWin *>(parent->GetParent())) {
        parent->VisitChildren(cIGZWin::kIid, FindTargetVisitorWord(), this);
    }

    if (prevTarget && prevTarget != mDragData->mTargetWin.Get()) {
        SendDragMessage(prevTarget, mDragData->mSourceWin.Get(), kMsgDragExit, mDragData, mDragData->mCurrentX,
                        mDragData->mCurrentY);
    }
    if (prevTarget != mDragData->mTargetWin.Get() && mDragData->mTargetWin) {
        SendDragMessage(mDragData->mTargetWin.Get(), mDragData->mSourceWin.Get(), kMsgDragEnter, mDragData,
                        mDragData->mCurrentX, mDragData->mCurrentY);
    }
    if (mDragData->mSourceWin) {
        SendDragMessage(mDragData->mTargetWin.Get(), mDragData->mSourceWin.Get(), kMsgDragMove, mDragData,
                        mDragData->mCurrentX, mDragData->mCurrentY);
    }
    return true;
}
