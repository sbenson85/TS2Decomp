#include "ui/cGZWinToolTip.h"

#include <new>

#include "gz/cGZDrawContext.h"
#include "gz/cRZCursor.h"
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZWin.h"
#include "rz/cRZIniFile.h"
#include "rz/cRZString.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinToolTip_vftable=??_7cGZWinToolTip@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinToolTip_cIGZWinToolTip_vftable=??_7cGZWinToolTip@@6BcIGZWinToolTip@@@")

namespace {

constexpr uint32_t kDefaultBufferFormat = 1;
constexpr uint32_t kLockFill = 0x8001u;
constexpr uint32_t kLockOutline = 0x8004u;
constexpr uint32_t kUseFontColor = 0x08000000u;
constexpr uint32_t kMessageTargetIID = 0xe98b2f57u;
constexpr int32_t kEdgeGap = 2;

} // namespace

// 0x960b37 (97 bytes)
cGZWinToolTip::cGZWinToolTip() = default;

// 0x960bca (32 bytes; deleting destructor 0x960bf8)
cGZWinToolTip::~cGZWinToolTip() noexcept
{
    cGZWinToolTip::Teardown();
}

// 0x961028 (64 bytes; +0xf8 thunk 0x961068)
bool cGZWinToolTip::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinToolTip::kIID) {
        *ppv = static_cast<cIGZWinToolTip *>(this);
        AddRef();
        return true;
    }
    if (riid == kMessageTargetIID) {
        *ppv = static_cast<cIGZMessageTarget *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x960cf6 (221 bytes)
bool cGZWinToolTip::DoMessage(cGZMessage *message)
{
    uint32_t *colorOut = nullptr;
    switch (message->mId) {
    case kMsgShow:
        if (UpdateLayout()) {
            SetFlag(kFlagRaisable, 1);
            BringToFront();
            SetFlag(kFlagRaisable, 0);
            SetVisible(1);
        }
        return true;
    case kMsgHide:
        Hide();
        return true;
    case kMsgSetTextColor:
        colorOut = &mTextColor;
        break;
    case kMsgSetBgColor:
        colorOut = &mBgColor;
        break;
    case kMsgSetBorderColor:
        colorOut = &mBorderColor;
        break;
    default:
        return false;
    }

    if (mBuffer) {
        ConvertColor(colorOut, message->mData1);
        UpdateLayout();
    }
    return true;
}

// 0x960e65 (111 bytes)
bool cGZWinToolTip::Activate()
{
    if (!cGZWin::IsActivated()) {
        SetFlag(kFlagDrawsItself, 1);
        cGZWin::Activate();
        if (ifaces::cIGZGraphicSystem *const gs = GetGraphicSystem()) {
            gs->CreateBuffer(&mBuffer);
            const uint32_t bpp = ColorFormatBits(kDefaultBufferFormat);
            mBuffer->Init(kBufferWidth, kBufferHeight, kDefaultBufferFormat, bpp);
        }
        Hide();
    }
    return true;
}

// 0x9610e8 (66 bytes)
bool cGZWinToolTip::Teardown()
{
    if (mBuffer) {
        mBuffer->Shutdown();
        mBuffer->Release();
        mBuffer = nullptr;
    }
    if (mFont) {
        mFont->Release();
        mFont = nullptr;
    }
    return cGZWin::Teardown();
}

// 0x960e3f (38 bytes)
bool cGZWinToolTip::Draw()
{
    const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    mDrawContext->DrawTextureStretched(mBuffer, &mBufferRect, &localRect);
    return true;
}

// 0x9615f7 (1,169 bytes)
bool cGZWinToolTip::UpdateLayout()
{
    if (mCaption.mString.empty() || !mBuffer || !mFont) {
        return false;
    }

    mBufferRect = {};
    cRZString remaining(mCaption, 0, 0xffffffffu);
    cRZString line;

    while (!remaining.mString.empty()) {
        cRZString splitLine;
        rzini::SplitOff(remaining, "\n", splitLine);
        line.mString = splitLine.mString;
        if (line.mString.empty()) {
            line.mString = remaining.mString;
            remaining.mString.erase(0);
        }
        cGZRect extent{};
        mFont->GetExtent(line.mString.c_str(), static_cast<uint32_t>(line.mString.size()), &extent);
        if (extent.right > mBufferRect.right) {
            mBufferRect.right = extent.right;
        }
        mBufferRect.bottom += extent.bottom - extent.top;
    }

    mBufferRect.right += static_cast<int32_t>(mPadX) * 2;
    mBufferRect.bottom += static_cast<int32_t>(mPadY) * 2;

    if (static_cast<int32_t>(mBuffer->GetWidth()) < mBufferRect.right) {
        mBufferRect.right = static_cast<int32_t>(mBuffer->GetWidth());
    }
    if (static_cast<int32_t>(mBuffer->GetHeight()) < mBufferRect.bottom) {
        mBufferRect.bottom = static_cast<int32_t>(mBuffer->GetHeight());
    }

    if (mBuffer->Lock(kLockFill)) {
        mBuffer->FillRect(mBgColor, &mBufferRect, nullptr);
        mBuffer->Unlock(kLockFill);
    }

    cGZRect textRect = mBufferRect;
    textRect.left += mPadX;
    textRect.right -= mPadX;
    textRect.top += mPadY;
    textRect.bottom -= mPadY;
    mFont->DrawBox(mBuffer, &textRect, mCaption.mString.c_str(), static_cast<uint32_t>(mCaption.mString.size()), 1,
                   mTextColor, kUseFontColor, nullptr, nullptr);

    if (mBuffer->Lock(kLockOutline)) {
        GZWinDrawBufferRectOutline(mBuffer, &mBufferRect, mBorderColor, 1);
        mBuffer->Unlock(kLockOutline);
    }

    const int32_t tipW = mBufferRect.right - mBufferRect.left;
    const int32_t tipH = mBufferRect.bottom - mBufferRect.top;
    const cGZRect &anchor = mAnchorRect;
    int32_t x = 0;
    int32_t y = 0;

    if (mTipFlags & kPlaceTopLeft) {
        x = anchor.left;
        y = anchor.top;
    } else if (mTipFlags & kPlaceLeftTop) {
        x = anchor.left - tipW - kEdgeGap;
        y = anchor.top;
    } else if (mTipFlags & kPlaceLeftCenter) {
        x = anchor.left - tipW - kEdgeGap;
        y = (anchor.bottom - anchor.top - tipH) / 2 + anchor.top;
    } else if (mTipFlags & kPlaceLeftBottom) {
        x = anchor.left - tipW - kEdgeGap;
        y = anchor.bottom - tipH;
    } else if (mTipFlags & kPlaceRightTop) {
        x = anchor.right + kEdgeGap;
        y = anchor.top;
    } else if (mTipFlags & kPlaceRightCenter) {
        x = anchor.right + kEdgeGap;
        y = (anchor.bottom - anchor.top - tipH) / 2 + anchor.top;
    } else if (mTipFlags & kPlaceRightBottom) {
        x = anchor.right + kEdgeGap;
        y = anchor.bottom - tipH;
    } else if (mTipFlags & kPlaceAboveLeft) {
        x = anchor.left;
        y = anchor.top - tipH - kEdgeGap;
    } else if (mTipFlags & kPlaceAboveCenter) {
        x = (anchor.right - anchor.left - tipW) / 2 + anchor.left;
        y = anchor.top - tipH - kEdgeGap;
    } else if (mTipFlags & kPlaceAboveRight) {
        x = anchor.right - tipW;
        y = anchor.top - tipH - kEdgeGap;
    } else if (mTipFlags & kPlaceBelowLeft) {
        x = anchor.left;
        y = anchor.bottom + kEdgeGap;
    } else {
        if (!(mTipFlags & kPlaceBelowCenter) && (mTipFlags & kPlaceBelowRight)) {
            x = anchor.right - tipW;
        } else {
            x = (anchor.right - anchor.left - tipW) / 2 + anchor.left;
        }
        y = anchor.bottom + kEdgeGap;
    }

    if (x < kEdgeGap) {
        x = kEdgeGap;
    }
    if (x + tipW > GetMainWindow()->GetRight() - kEdgeGap) {
        x = GetMainWindow()->GetRight() - kEdgeGap - tipW;
    }
    if (y < kEdgeGap) {
        y = kEdgeGap;
    }
    if (y + tipH > GetMainWindow()->GetBottom() - kEdgeGap) {
        y = GetMainWindow()->GetBottom() - kEdgeGap - tipH;
    }

    SetArea(x, y, x + tipW, y + tipH);
    return true;
}

// 0x9615d2 (37 bytes)
void cGZWinToolTip::ConvertColor(uint32_t *outColor, uint32_t rgb)
{
    const uint8_t red = static_cast<uint8_t>((rgb >> 16) & 0xffu);
    const uint8_t green = static_cast<uint8_t>((rgb >> 8) & 0xffu);
    const uint8_t blue = static_cast<uint8_t>(rgb & 0xffu);
    *outColor = mBuffer->ConvertRGBValueToNative(red, green, blue);
}

// 0x96108a (94 bytes)
bool cGZWinToolTip::SetFont(cIGZFont *font, int8_t padX, int8_t padY)
{
    bool changed = false;
    if (font != mFont) {
        if (font) font->AddRef();
        if (mFont) mFont->Release();
        mFont = font;
        changed = true;
    }
    // ORIGINAL-BUG: 0x9610c5 compares padY against mPadX instead of mPadY (only affects whether IsActivated is polled).
    if (padX != mPadX || padY != mPadX) {
        mPadX = padX;
        mPadY = padY;
        changed = true;
    }
    if (changed) {
        cGZWin::IsActivated();
    }
    return true;
}

// 0x960c39 (167 bytes)
bool cGZWinToolTip::SetRequest(const GZWinTooltipRequest *request)
{
    if (request->text) {
        mCaption.Copy(*request->text);
        // ORIGINAL-BUG: 0x960c5d passes mFont to GZWinToolTipTruncateToWidth without checking mFont != nullptr.
        GZWinToolTipTruncateToWidth(&mCaption, kBufferWidth, mFont);
    } else {
        mCaption.mString.erase(0);
    }

    mAnchorRect = {request->area[0], request->area[1], request->area[2], request->area[3]};
    mTipFlags = request->flags;
    if ((mTipFlags & kPlaceMask) == 0) {
        mTipFlags |= kPlaceBelowCenter;
    }

    if (mBuffer) {
        ConvertColor(&mTextColor, request->color[0]);
        ConvertColor(&mBgColor, request->color[1]);
        ConvertColor(&mBorderColor, request->color[2]);
    }
    return true;
}

// ---- cGZWinToolTipAdapters ----

cGZWinToolTip *__fastcall cGZWinToolTipAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZWinToolTip();
}
