#include "ui/cTSWinCalloutBox.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/TiledBlit.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "ifaces/cIGZGraphicSystem.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "rz/MiscHelpersB.h"

#pragma comment(linker, "/alternatename:_ts2_cTSWinCalloutBox_face_vftable=??_7cTSWinCalloutBox@@6BcITSWinCalloutBox@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinCalloutBox_vftable=??_7cTSWinCalloutBox@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinMultiIconCalloutBox_face_vftable=??_7cTSWinMultiIconCalloutBox@@6BcITSWinCalloutBox@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinMultiIconCalloutBox_vftable=??_7cTSWinMultiIconCalloutBox@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cTSWinMultiIconCalloutBox_multi_vftable=??_7cTSWinMultiIconCalloutBox@@6B@")

namespace {

// Clamps `value` to [lo, hi], favouring `lo` when `lo > hi` (matches cmp-jl / cmp-cmovg in 0xb6ba70).
int32_t ClampMinFirst(int32_t value, int32_t lo, int32_t hi)
{
    if (value < lo) {
        return lo;
    }
    if (value > hi) {
        return hi;
    }
    return value;
}

void ApplyMagentaTransparency(cIGZBuffer *buffer)
{
    if (buffer != nullptr) {
        const uint32_t magenta = GetGraphicSystem()->ConvertRGBToNative(0xff, 0, 0xff);
        buffer->SetTransparency(magenta);
    }
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// cTSWinCalloutBox: construction, destruction, factory

// 0xb6b5d0
cITSWinCalloutBox *__cdecl cTSWinCalloutBox::Create()
{
    return new cTSWinCalloutBox();
}

// 0xb6b1c0
// DEVIATION(init): 0xb6b1c0 leaves mContentWidth/Height, mBubbleWidth/Height, mAreaRect, mProgressBarRect,
// mTitleRect, mTextRect, mHeaderHeight, and mBubbleRect uninitialised; zero-initialised here to avoid UB.
cTSWinCalloutBox::cTSWinCalloutBox()
    : mBoundsRect{0, 0, 0, 0},
      mAnchorPoint{0, 0},
      mTitle(),
      mText(),
      mAnchorOffsetRect{-28, -28, 28, 28},
      mMaxTextWidth(kDefaultMaxTextWidth),
      mTextFontId(0),
      mBackgroundImage(),
      mIconImage(),
      mTitleFont(),
      mTextFont(),
      mProgressBarImage(),
      mUnidentified180(),
      mOffscreenBuffer(),
      mContentWidth(0),
      mContentHeight(0),
      mBubbleWidth(0),
      mBubbleHeight(0),
      mTailSide(kTailNone),
      mAreaRect{0, 0, 0, 0},
      mTailRect{0, 0, 0, 0},
      mProgressBarRect{0, 0, 0, 0},
      mTitleRect{0, 0, 0, 0},
      mTextRect{0, 0, 0, 0},
      mProgressBarRepeat(0),
      mHeaderHeight(0),
      mProgressFill(0.0f),
      mBorderX(0),
      mBorderY(0),
      mBubbleRect{0, 0, 0, 0},
      mDirtyFlags(0)
{
    mFlags |= kFlagIgnoresMouse;
}

// 0xb6b3b0 (deleting: face +4 slot 170, 0xb6b560, thunk 0xb6b558)
cTSWinCalloutBox::~cTSWinCalloutBox() noexcept
{
    cTSWinCalloutBox::Teardown();
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinCalloutBox: cIGZUnknown

// 0xb6ba40 (thunk 0xb6ba67)
bool cTSWinCalloutBox::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinCalloutBox::kIid) {
        *ppv = static_cast<cITSWinCalloutBox *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinCalloutBox: cITSWinCalloutBox (face at +0)

// 0xb6cda0
void cTSWinCalloutBox::SetBackgroundImage(cIGZBuffer *img, int32_t borderX, int32_t borderY)
{
    if (mBackgroundImage.Get() != img) {
        mBackgroundImage.Assign(img);
        MarkDirty(kDirtyMeasure | kDirtyPlacement);
        ApplyMagentaTransparency(mBackgroundImage.Get());
    }
    mBorderX = (borderX >= 0) ? borderX : kDefaultBorderX;
    mBorderY = (borderY >= 0) ? borderY : kDefaultBorderY;
}

// 0xb6d0c0
void cTSWinCalloutBox::SetTitle(const cIGZString *title)
{
    if (!mTitle.IsEqual(title, true)) {
        static_cast<cIGZString &>(mTitle) = *title;
        MarkDirty(kDirtyMeasure);
    }
}

// 0xb6d020
void cTSWinCalloutBox::SetText(const cIGZString *text)
{
    if (!mText.IsEqual(text, true)) {
        static_cast<cIGZString &>(mText) = *text;
        MarkDirty(kDirtyMeasure);
    }
}

// 0xb6d100
void cTSWinCalloutBox::SetTitleFontId(uint32_t fontId)
{
    auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    auto *const font = static_cast<cIGZFont *>(ctrlMgr->GetFont(fontId));
    mTitleFont.Assign(font);
    MarkDirty(kDirtyMeasure);
}

// 0xb6d060
void cTSWinCalloutBox::SetTextFontId(uint32_t fontId)
{
    mTextFontId = fontId;
    auto *const ctrlMgr = static_cast<cIGZWinCtrlMgr *>(GetCachedServiceObjectB());
    auto *const font = static_cast<cIGZFont *>(ctrlMgr->GetFont(fontId));
    mTextFont.Assign(font);
    MarkDirty(kDirtyMeasure);
}

// 0xb6cea0
void cTSWinCalloutBox::SetIconImage(cIGZBuffer *img)
{
    if (mIconImage.Get() != img) {
        mIconImage.Assign(img);
        MarkDirty(kDirtyMeasure);
        ApplyMagentaTransparency(mIconImage.Get());
    }
}

// 0xb6b8f0
uint32_t cTSWinCalloutBox::GetIconWidth()
{
    return mIconImage ? mIconImage->GetWidth() : 0u;
}

// 0xb6b8d0
uint32_t cTSWinCalloutBox::GetIconHeight()
{
    return mIconImage ? mIconImage->GetHeight() : 0u;
}

// 0xb6cf10
void cTSWinCalloutBox::SetProgressBar(cIGZBuffer *img, uint32_t repeatCount, float fillFraction)
{
    float clamped = (fillFraction < 0.0f) ? 0.0f : fillFraction;
    if (clamped > 1.0f) {
        clamped = 1.0f;
    }
    if (mProgressBarImage.Get() != img) {
        mProgressBarImage.Assign(img);
        MarkDirty(kDirtyMeasure);
        ApplyMagentaTransparency(mProgressBarImage.Get());
    }
    if (repeatCount != mProgressBarRepeat) {
        mProgressBarRepeat = repeatCount;
        MarkDirty(kDirtyMeasure);
    }
    if (clamped != mProgressFill) {
        mProgressFill = clamped;
    }
}

// 0xb6cfe0
void cTSWinCalloutBox::SetAnchorPoint(const cGZPoint *pt)
{
    if (mAnchorPoint.x == pt->x && mAnchorPoint.y == pt->y) {
        return;
    }
    mAnchorPoint = *pt;
    MarkDirty(kDirtyPlacement);
}

// 0xb6cd50
void cTSWinCalloutBox::SetAnchorOffsetRect(const cGZRect *rect)
{
    if (mAnchorOffsetRect.left == rect->left && mAnchorOffsetRect.top == rect->top &&
        mAnchorOffsetRect.right == rect->right && mAnchorOffsetRect.bottom == rect->bottom) {
        return;
    }
    mAnchorOffsetRect = *rect;
    MarkDirty(kDirtyPlacement);
}

// 0xb6ce40
void cTSWinCalloutBox::SetBoundsRect(const cGZRect *rect)
{
    if (mBoundsRect.left == rect->left && mBoundsRect.top == rect->top && mBoundsRect.right == rect->right &&
        mBoundsRect.bottom == rect->bottom) {
        return;
    }
    mBoundsRect = *rect;
    MarkDirty(kDirtyPlacement);
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinCalloutBox: internal helpers

// 0xb6ce90
void cTSWinCalloutBox::MarkDirty(uint32_t flags)
{
    mDirtyFlags |= flags;
}

// 0xb6ba70
void cTSWinCalloutBox::UpdateLayoutAndRender()
{
    int32_t tileW = 16;
    int32_t tileH = 16;
    ifaces::cIGZGraphicSystem *const gfx = GetGraphicSystem();
    if (mBackgroundImage) {
        tileW = static_cast<int32_t>(mBackgroundImage->GetWidth() / 5u);
        tileH = static_cast<int32_t>(mBackgroundImage->GetHeight() / 5u);
    }

    const int32_t iconAdvanceX = static_cast<int32_t>(GetIconWidth()) + 4;
    const int32_t iconH = static_cast<int32_t>(GetIconHeight());

    // ---- Stage 1: Measure content & bubble size ----
    if ((mDirtyFlags & kDirtyMeasure) != 0) {
        mTitleRect = {0, 0, 0, 0};
        mTextRect = {0, 0, 0, 0};
        mContentWidth = 0;
        mContentHeight = 0;

        if (mTitle.Strlen() != 0) {
            int32_t tryW = mMaxTextWidth;
            while (!mTitleFont->FitRect(mTitle.ToChar(), mTitle.Strlen(), &mTitleRect, 0, tryW, 500)) {
                tryW += 10;
            }
            mContentWidth = (mTitleRect.right - mTitleRect.left) + 4;
            mContentHeight = mTitleRect.bottom - mTitleRect.top;
        }

        mHeaderHeight = mContentHeight + mBorderY + 3;

        if (mText.Strlen() != 0) {
            int32_t tryW = mMaxTextWidth;
            while (!mTextFont->FitRect(mText.ToChar(), mText.Strlen(), &mTextRect, 0, tryW, 500)) {
                tryW += 10;
            }
            const int32_t textW = mTextRect.right - mTextRect.left;
            if (mContentWidth < textW) {
                mContentWidth = textW;
            }
            if (mContentHeight > 0) {
                mContentHeight += 4;
            }
            mContentHeight += mTextRect.bottom - mTextRect.top;
        }

        if (mProgressBarImage) {
            const uint32_t barW = mProgressBarRepeat * mProgressBarImage->GetWidth();
            const uint32_t barH = mProgressBarImage->GetHeight() >> 1;
            uint32_t contentW = static_cast<uint32_t>(mContentWidth);
            if (contentW < barW) {
                contentW = barW;
                mContentWidth = static_cast<int32_t>(barW);
            }
            mContentHeight += 8 + static_cast<int32_t>(barH);
            const uint32_t barLeft = (contentW - barW) >> 1;
            mProgressBarRect.left = static_cast<int32_t>(barLeft);
            mProgressBarRect.right = static_cast<int32_t>(barLeft + barW);
            const int32_t barTop = (mTitleRect.bottom - mTitleRect.top) + 4;
            mProgressBarRect.top = barTop;
            mProgressBarRect.bottom = barTop + static_cast<int32_t>(barH);
        } else {
            mProgressBarRect = {0, 0, 0, 0};
        }

        mBubbleWidth = mContentWidth + mBorderX * 2 + iconAdvanceX;
        mBubbleHeight = mBorderY * 2 + ((mContentHeight >= iconH) ? mContentHeight : iconH);
        mContentHeight += 2;
        mDirtyFlags |= kDirtyPlacement | kDirtyRender;
    }

    // ---- Stage 2: Side selection & placement ----
    if ((mDirtyFlags & kDirtyPlacement) != 0) {
        const int32_t distTop = mAnchorPoint.y - mBoundsRect.top;
        const int32_t distBottom = mBoundsRect.bottom - mAnchorPoint.y;
        const int32_t distLeft = mAnchorPoint.x - mBoundsRect.left;
        const int32_t distRight = mBoundsRect.right - mAnchorPoint.x;

        uint8_t newSide;
        if (distLeft < tileW && distTop > tileW && distBottom > tileW) {
            newSide = kTailLeft;
        } else if (distRight < tileW && distTop > tileW && distBottom > tileW) {
            newSide = kTailRight;
        } else if (distTop > mBubbleHeight - mAnchorOffsetRect.top) {
            newSide = kTailBottom;
        } else if (distBottom > mBubbleHeight + mAnchorOffsetRect.bottom) {
            newSide = kTailTop;
        } else if (distLeft > mBubbleWidth - mAnchorOffsetRect.left) {
            newSide = kTailRight;
        } else if (distRight > mBubbleWidth + mAnchorOffsetRect.right) {
            newSide = kTailLeft;
        } else {
            newSide = kTailBottom;
        }

        if (mTailSide != newSide) {
            mTailSide = newSide;
            mDirtyFlags |= kDirtyRender;
        }

        int32_t bw = mBubbleWidth;
        int32_t bh = mBubbleHeight;
        cGZRect tailRect{0, 0, 0, 0};

        switch (mTailSide) {
        case kTailBottom: {
            const int32_t minW = tileW * 3;
            if (bw < minW) bw = minW;
            const int32_t minH = minW / 2;
            if (bh < minH) bh = minH;
            const int32_t halfTileW = tileW / 2;
            const int32_t tailMarginX = halfTileW + tileW;
            const int32_t left = ClampMinFirst(mAnchorPoint.x - bw / 2, mBoundsRect.left, mBoundsRect.right - bw);
            mBubbleRect.left = left;
            mBubbleRect.right = left + bw;
            mBubbleRect.top = mAnchorPoint.y + mAnchorOffsetRect.top - bh;
            mBubbleRect.bottom = mBubbleRect.top + bh;
            mAreaRect = mBubbleRect;
            mAreaRect.bottom += (tileH * 3) / 2;

            const int32_t tailCx = ClampMinFirst(mAnchorPoint.x, left + tailMarginX, mBubbleRect.right - tailMarginX);
            tailRect.left = tailCx - halfTileW;
            tailRect.right = tailRect.left + tileW;
            tailRect.top = mBubbleRect.bottom + (tileH / 2 - tileH);
            tailRect.bottom = tailRect.top + tileH * 2;
            break;
        }
        case kTailTop: {
            const int32_t minW = tileW * 3;
            if (bw < minW) bw = minW;
            const int32_t minH = minW / 2;
            if (bh < minH) bh = minH;
            const int32_t halfTileW = tileW / 2;
            const int32_t tailMarginX = halfTileW + tileW;
            const int32_t left = ClampMinFirst(mAnchorPoint.x - bw / 2, mBoundsRect.left, mBoundsRect.right - bw);
            mBubbleRect.left = left;
            mBubbleRect.right = left + bw;
            mBubbleRect.top = mAnchorPoint.y + mAnchorOffsetRect.bottom;
            mBubbleRect.bottom = mBubbleRect.top + bh;
            mAreaRect = mBubbleRect;
            mAreaRect.top += (-(tileH * 3)) / 2;

            const int32_t tailCx = ClampMinFirst(mAnchorPoint.x, left + tailMarginX, mBubbleRect.right - tailMarginX);
            tailRect.left = tailCx - halfTileW;
            tailRect.right = tailRect.left + tileW;
            tailRect.bottom = mBubbleRect.top + tileH / 2;
            tailRect.top = tailRect.bottom - tileH * 2;
            break;
        }
        case kTailRight: {
            const int32_t minH = tileW * 2;
            if (bh < minH) bh = minH;
            mBubbleRect.left = mAnchorPoint.x + mAnchorOffsetRect.left - bw;
            mBubbleRect.right = mBubbleRect.left + bw;
            const int32_t top = ClampMinFirst(mAnchorPoint.y - bh / 2, mBoundsRect.top, mBoundsRect.bottom - bh);
            mBubbleRect.top = top;
            mBubbleRect.bottom = top + bh;
            mAreaRect = mBubbleRect;
            mAreaRect.right += (tileW * 3) / 2;

            const int32_t tailCy = ClampMinFirst(mAnchorPoint.y, top + tileH, mBubbleRect.bottom - tileH);
            const int32_t halfTileW = tileW / 2;
            tailRect.top = tailCy - halfTileW;
            tailRect.bottom = tailRect.top + tileH;
            tailRect.left = mBubbleRect.right - tileW + halfTileW;
            tailRect.right = tailRect.left + tileW * 2;
            break;
        }
        case kTailLeft: {
            const int32_t minH = tileW * 2;
            if (bh < minH) bh = minH;
            mBubbleRect.left = mAnchorPoint.x + mAnchorOffsetRect.right;
            mBubbleRect.right = mBubbleRect.left + bw;
            const int32_t top = ClampMinFirst(mAnchorPoint.y - bh / 2, mBoundsRect.top, mBoundsRect.bottom - bh);
            mBubbleRect.top = top;
            mBubbleRect.bottom = top + bh;
            mAreaRect = mBubbleRect;
            mAreaRect.left += (-(tileW * 3)) / 2;

            const int32_t tailCy = ClampMinFirst(mAnchorPoint.y, top + tileH, mBubbleRect.bottom - tileH);
            const int32_t halfTileW = tileW / 2;
            tailRect.top = tailCy - halfTileW;
            tailRect.bottom = tailRect.top + tileH;
            tailRect.right = mBubbleRect.left + halfTileW;
            tailRect.left = tailRect.right - tileW * 2;
            break;
        }
        default:
            break;
        }

        if (mTailRect.left != tailRect.left || mTailRect.top != tailRect.top || mTailRect.right != tailRect.right ||
            mTailRect.bottom != tailRect.bottom) {
            mTailRect = tailRect;
            mDirtyFlags |= kDirtyRender;
        }
        SetAreaRect(&mAreaRect.left);
    }

    // ---- Stage 3: Render bubble background, tail, and text into offscreen buffer ----
    if ((mDirtyFlags & kDirtyRender) != 0) {
        const cGZRect localBubble{
            mBubbleRect.left - mAreaRect.left,
            mBubbleRect.top - mAreaRect.top,
            mBubbleRect.right - mAreaRect.left,
            mBubbleRect.bottom - mAreaRect.top,
        };
        const cGZRect localTail{
            mTailRect.left - mAreaRect.left,
            mTailRect.top - mAreaRect.top,
            mTailRect.right - mAreaRect.left,
            mTailRect.bottom - mAreaRect.top,
        };

        int32_t headerFillH = mHeaderHeight - tileH;
        int32_t bodyFillH = (localBubble.bottom - localBubble.top) - mHeaderHeight - tileH;
        if (bodyFillH < 0) {
            bodyFillH = 0;
            headerFillH = (localBubble.bottom - tileH * 2) - localBubble.top;
        }

        const int32_t areaW = mAreaRect.right - mAreaRect.left;
        const int32_t areaH = mAreaRect.bottom - mAreaRect.top;
        const bool needBuffer = !mOffscreenBuffer || static_cast<int32_t>(mOffscreenBuffer->GetWidth()) != areaW ||
                                static_cast<int32_t>(mOffscreenBuffer->GetHeight()) != areaH;
        if (needBuffer) {
            if (gfx != nullptr) { // 0xb6c474 checks gfx != nullptr before CreateBuffer
                gfx->CreateBuffer(mOffscreenBuffer.AsPPVoid());
            }
            if (mOffscreenBuffer) {
                mOffscreenBuffer->Init(static_cast<uint32_t>(areaW), static_cast<uint32_t>(areaH), 1u, 0u);
            }
        }

        if (mOffscreenBuffer && mOffscreenBuffer->Lock(kBufferLockFlags)) {
            mOffscreenBuffer->Fill(0u, nullptr);

            if (mBackgroundImage) {
                cIGZBuffer *const dst = mOffscreenBuffer.Get();
                cIGZBuffer *const bg = mBackgroundImage.Get();
                const int32_t l = localBubble.left;
                const int32_t t = localBubble.top;
                const int32_t r = localBubble.right;
                const int32_t b = localBubble.bottom;

                if (headerFillH > 0) {
                    const int32_t hdrBottom = t + tileH + headerFillH;
                    cGZRect src{0, tileH, tileW, tileH * 2};
                    cGZRect dstR{l, t + tileH, l + tileW, hdrBottom};
                    TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);

                    src = {tileW * 3, tileH, tileW * 4, tileH * 2};
                    dstR = {r - tileW, t + tileH, r, hdrBottom};
                    TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);

                    src = {tileW, tileH, tileW * 2, tileH * 2};
                    dstR = {l + tileW, t + tileH, r - tileW, hdrBottom};
                    TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);
                }

                if (bodyFillH != 0) {
                    const int32_t bodyTop = b - bodyFillH - tileH;
                    const int32_t bodyBottom = b - tileH;
                    cGZRect src{0, tileH * 2, tileW, tileH * 3};
                    cGZRect dstR{l, bodyTop, l + tileW, bodyBottom};
                    TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);

                    src = {tileW * 3, tileH * 2, tileW * 4, tileH * 3};
                    dstR = {r - tileW, bodyTop, r, bodyBottom};
                    TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);

                    src = {tileW, tileH * 2, tileW * 2, tileH * 3};
                    dstR = {l + tileW, bodyTop, r - tileW, bodyBottom};
                    TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);
                }

                // Four corners.
                cGZRect src{0, 0, tileW, tileH};
                cGZRect dstR{l, t, l + tileW, t + tileH};
                dst->Blt(bg, &src, &dstR, nullptr);

                src = {tileW * 3, 0, tileW * 4, tileH};
                dstR = {r - tileW, t, r, t + tileH};
                dst->Blt(bg, &src, &dstR, nullptr);

                src = {0, tileH * 3, tileW, tileH * 4};
                dstR = {l, b - tileH, l + tileW, b};
                dst->Blt(bg, &src, &dstR, nullptr);

                src = {tileW * 3, tileH * 3, tileW * 4, tileH * 4};
                dstR = {r - tileW, b - tileH, r, b};
                dst->Blt(bg, &src, &dstR, nullptr);

                // Top and bottom edges.
                src = {tileW, 0, tileW * 2, tileH};
                dstR = {l + tileW, t, r - tileW, t + tileH};
                TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);

                src = {tileW, tileH * 3, tileW * 2, tileH * 4};
                dstR = {l + tileW, b - tileH, r - tileW, b};
                TileBlit(dst, bg, &src, &dstR, 0, 0, nullptr);

                // Directional tail piece.
                if (mTailSide <= kTailTop) {
                    cGZRect tailSrc{};
                    switch (mTailSide) {
                    case kTailRight:
                        tailSrc = {tileW * 2, tileH * 4, tileW * 4, tileH * 5};
                        break;
                    case kTailBottom:
                        tailSrc = {tileW * 4, tileH * 2, tileW * 5, tileH * 4};
                        break;
                    case kTailLeft:
                        tailSrc = {0, tileH * 4, tileW * 2, tileH * 5};
                        break;
                    case kTailTop:
                        tailSrc = {tileW * 4, 0, tileW * 5, tileH * 2};
                        break;
                    default:
                        break;
                    }
                    dst->Blt(bg, &tailSrc, &localTail, nullptr);
                }
            }

            int32_t textX = localBubble.left + mBorderX + iconAdvanceX;
            const int32_t textY = ((mBubbleRect.bottom - mBubbleRect.top) - mContentHeight) / 2 + (localBubble.top + 1);
            if ((localBubble.right - mContentWidth - textX) > mBorderX) {
                textX += (localBubble.right - mBorderX - mContentWidth - textX) / 2;
            }

            if (mTitleFont->BeginDraw(mOffscreenBuffer.Get())) {
                const uint32_t textColor = mOffscreenBuffer->ConvertRGBValueToNative(0, 0, 0);

                if (mTitle.Strlen() != 0) {
                    const int32_t dx = textX - mTitleRect.left;
                    const int32_t dy = textY - mTitleRect.top;
                    mTitleRect.left = textX;
                    mTitleRect.top = textY;
                    mTitleRect.right += dx;
                    mTitleRect.bottom += dy;
                    mTitleFont->DrawBox(mOffscreenBuffer.Get(), &mTitleRect, mTitle.ToChar(), mTitle.Strlen(), 0u,
                                        textColor, kTextColorDefault, nullptr, nullptr);
                }

                if (mText.Strlen() != 0) {
                    const int32_t dx = textX - mTextRect.left;
                    const int32_t dy = textY - mTextRect.top;
                    mTextRect.left = textX;
                    mTextRect.top = textY;
                    mTextRect.right += dx;
                    mTextRect.bottom += dy;
                    if (mTitle.Strlen() != 0) {
                        const int32_t shift = (mTitleRect.bottom - mTitleRect.top) + 4;
                        mTextRect.top += shift;
                        mTextRect.bottom += shift;
                    }
                    if (mProgressBarImage) {
                        const int32_t shift = (mProgressBarRect.bottom - mProgressBarRect.top) + 4;
                        mTextRect.top += shift;
                        mTextRect.bottom += shift;
                    }
                    mTextFont->DrawBox(mOffscreenBuffer.Get(), &mTextRect, mText.ToChar(), mText.Strlen(), 0u,
                                       textColor, kTextColorDefault, nullptr, nullptr);
                }

                mTitleFont->EndDraw(mOffscreenBuffer.Get());
            }

            mOffscreenBuffer->Unlock(kBufferLockFlags);
        }
    }

    mDirtyFlags = 0;
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinCalloutBox: cGZWin overrides (face at +4)

// 0xb6b590
bool cTSWinCalloutBox::DoMessage(cGZMessage *message)
{
    if (message->mId == kTimerMessageType && mDirtyFlags != 0) {
        UpdateLayoutAndRender();
        Invalidate();
        return true;
    }
    return false;
}

// 0xb6b940
bool cTSWinCalloutBox::Activate()
{
    if (IsActivated()) {
        return true;
    }
    SetID(kWindowId);
    SetFlag(kFlagOwnBuffer, 0);
    SetFlag(kFlagBlended, 1);
    SetFlag(kFlagTimerWindow, 1);
    cGZWin::Activate();
    GetCachedServiceObjectB(); // 0xb6b99a warms the service cache (0x10f51b0) and discards the result
    if (!mTextFont) {
        SetTextFontId(kDefaultFontId);
    }
    if (!mTitleFont) {
        SetTitleFontId(kDefaultFontId);
    }
    if (mBoundsRect.right == mBoundsRect.left) {
        cGZRect mainArea{0, 0, 0, 0};
        As<ifaces::cIGZWin>(mWinMgr->GetMainWindow())->GetArea(&mainArea.left);
        mBoundsRect.left = mainArea.left + 16;
        mBoundsRect.top = mainArea.top + 16;
        mBoundsRect.right = mainArea.right - 16;
        mBoundsRect.bottom = mainArea.bottom - 16;
    }
    if (mDirtyFlags != 0) {
        UpdateLayoutAndRender();
    }
    return true;
}

// 0xb6d190
// ORIGINAL-BUG: 0xb6d190 does not release mProgressBarImage (+0x17c) on Teardown (only ~cTSWinCalloutBox releases it).
bool cTSWinCalloutBox::Teardown()
{
    if (!IsActivated()) {
        return true;
    }
    mBackgroundImage.Assign(nullptr);
    mIconImage.Assign(nullptr);
    mUnidentified180.Assign(nullptr);
    mOffscreenBuffer.Assign(nullptr);
    mTextFont.Assign(nullptr);
    mTitleFont.Assign(nullptr);
    return cGZWin::Teardown();
}

// 0xb6d150
void cTSWinCalloutBox::SetVisible(uint32_t visible)
{
    // Mirrors 0xb6d150's low-byte check (`cmp byte ptr [esp + 4], 0`).
    if (static_cast<uint8_t>(visible) != 0 && mDirtyFlags != 0 && !IsFlagSet(kFlagVisible)) {
        UpdateLayoutAndRender();
    }
    cGZWin::SetVisible(visible);
}

// 0xb6b640
bool cTSWinCalloutBox::Draw()
{
    int32_t iconAdvanceX = 0;
    const int32_t *const area = GetAreaPtr();
    const int32_t areaX = area[0];
    const int32_t areaY = area[1];

    if (mOffscreenBuffer) {
        const cGZRect localRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        mDrawContext->DrawTextureStretched(mOffscreenBuffer.Get(), mOffscreenBuffer->GetBoundsPtr(), &localRect);
    }

    if (mIconImage) {
        iconAdvanceX = static_cast<int32_t>(GetIconWidth()) + 4;
        const int32_t iconH = static_cast<int32_t>(GetIconHeight());
        const int32_t x = mBubbleRect.left - mLocalArea[0] + mBorderX;
        const int32_t iconW2 = static_cast<int32_t>(GetIconWidth());
        const int32_t y = ((mBubbleRect.bottom - mBubbleRect.top) - iconH) / 2 - mLocalArea[1] + mBubbleRect.top;
        const int32_t iconH2 = static_cast<int32_t>(GetIconHeight());
        const cGZRect dstRect{
            x - areaX,
            y - areaY,
            x + iconW2 - areaX,
            y + iconH2 - areaY,
        };
        mDrawContext->DrawTextureStretched(mIconImage.Get(), mIconImage->GetBoundsPtr(), &dstRect);
    }

    if (mProgressBarImage) {
        const int32_t dx = mBorderX - mLocalArea[0] + mBubbleRect.left + iconAdvanceX - areaX;
        const int32_t dy = mBorderX - mLocalArea[1] + mBubbleRect.top - areaY;
        cGZRect dstRect{
            mProgressBarRect.left + dx,
            mProgressBarRect.top + dy,
            mProgressBarRect.right + dx,
            mProgressBarRect.bottom + dy,
        };

        const uint32_t halfH1 = mProgressBarImage->GetHeight() >> 1;
        const int32_t dstH = dstRect.bottom - dstRect.top;
        const uint32_t imgW1 = mProgressBarImage->GetWidth();
        const uint32_t halfH2 = mProgressBarImage->GetHeight() >> 1;
        const cGZRect emptySrc{
            0,
            static_cast<int32_t>(halfH2),
            static_cast<int32_t>(imgW1),
            static_cast<int32_t>(halfH1) + dstH,
        };
        mDrawContext->DrawTextureClipped(mProgressBarImage.Get(), &emptySrc, &dstRect, 0, 0);

        const int32_t barW = dstRect.right - dstRect.left;
        const int32_t barH = dstRect.bottom - dstRect.top;
        dstRect.right = dstRect.left + static_cast<int32_t>(static_cast<float>(barW) * mProgressFill);
        const uint32_t imgW2 = mProgressBarImage->GetWidth();
        const cGZRect filledSrc{0, 0, static_cast<int32_t>(imgW2), barH};
        mDrawContext->DrawTextureClipped(mProgressBarImage.Get(), &filledSrc, &dstRect, 0, 0);
    }

    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cTSWinMultiIconCalloutBox

// 0xb6d340
cITSWinMultiIconCalloutBox *__cdecl cTSWinMultiIconCalloutBox::Create()
{
    return new cTSWinMultiIconCalloutBox();
}

// 0xb6d250
cTSWinMultiIconCalloutBox::cTSWinMultiIconCalloutBox() : mIconImages(), mLayoutMode(kLayoutSingle), mIconSpacing(0) {}

// 0xb6d2c0 (deleting: face +4 slot 170, 0xb6d300, thunk 0xb6d2ed)
cTSWinMultiIconCalloutBox::~cTSWinMultiIconCalloutBox() noexcept = default;

// 0xb6d6d0 (thunks 0xb6d71b, 0xb6d723)
bool cTSWinMultiIconCalloutBox::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinMultiIconCalloutBox::kIid) {
        *ppv = static_cast<cITSWinMultiIconCalloutBox *>(this);
        AddRef();
        return true;
    }
    if (riid == kClassId) {
        *ppv = this;
        AddRef();
        return true;
    }
    return cTSWinCalloutBox::QueryInterface(riid, ppv);
}

// 0xb6d770
void cTSWinMultiIconCalloutBox::SetIconImage(cIGZBuffer *img)
{
    if (img == nullptr || mLayoutMode == kLayoutSingle) {
        cTSWinCalloutBox::SetIconImage(img);
        mIconImages.clear();
        return;
    }
    if (mLayoutMode == kLayoutVertical || mLayoutMode == kLayoutHorizontal) {
        mIconImages.push_back(CountedRefElement(img));
        MarkDirty(kDirtyMeasure);
        ApplyMagentaTransparency(img);
    }
}

// 0xb6d650
uint32_t cTSWinMultiIconCalloutBox::GetIconWidth()
{
    if (!mIconImages.empty()) {
        return static_cast<cIGZBuffer *>(mIconImages[0].mObject)->GetWidth();
    }
    return cTSWinCalloutBox::GetIconWidth();
}

// 0xb6d620
uint32_t cTSWinMultiIconCalloutBox::GetIconHeight()
{
    if (!mIconImages.empty()) {
        return static_cast<cIGZBuffer *>(mIconImages[0].mObject)->GetHeight();
    }
    return cTSWinCalloutBox::GetIconHeight();
}

// 0xb6d880
void cTSWinMultiIconCalloutBox::SetProgressBar(cIGZBuffer *img, uint32_t repeatCount, float fillFraction)
{
    cTSWinCalloutBox::SetProgressBar(img, repeatCount, fillFraction);
}

// 0xb6d3b0
bool cTSWinMultiIconCalloutBox::Draw()
{
    const int32_t count = static_cast<int32_t>(mIconImages.size());
    const int32_t *const area = GetAreaPtr();
    const int32_t negAreaX = -area[0];
    const int32_t negAreaY = -area[1];

    cTSWinCalloutBox::Draw();

    if (mDirtyFlags != 0) {
        return true;
    }

    int32_t index = 0;
    for (const CountedRefElement &elem : mIconImages) {
        auto *const icon = static_cast<cIGZBuffer *>(elem.mObject);
        const int32_t iconStepX = static_cast<int32_t>(icon->GetWidth()) + 4;
        const int32_t iconH = static_cast<int32_t>(icon->GetHeight());

        cGZRect rect{0, 0, 0, 0};
        switch (mLayoutMode) {
        case kLayoutSingle: {
            rect.left = mBubbleRect.left - mLocalArea[0] + mBorderX;
            rect.right = rect.left + static_cast<int32_t>(GetIconWidth());
            rect.top = ((mBubbleRect.bottom - mBubbleRect.top) - iconH) / 2 - mLocalArea[1] + mBubbleRect.top;
            rect.bottom = rect.top + static_cast<int32_t>(GetIconHeight());
            break;
        }
        case kLayoutVertical: {
            const int32_t totalH = (count - 1) * mIconSpacing + count * iconH;
            const int32_t startY = ((mBubbleRect.bottom - totalH) - mBubbleRect.top) / 2 - mLocalArea[1] + mBubbleRect.top;
            const int32_t extraSpacing = (index > 0) ? (mIconSpacing * index) : 0;
            rect.top = startY + index * iconH + extraSpacing;
            rect.bottom = rect.top + static_cast<int32_t>(icon->GetHeight());
            rect.left = mBubbleRect.left - mLocalArea[0] + mBorderX;
            rect.right = rect.left + static_cast<int32_t>(icon->GetWidth());
            break;
        }
        case kLayoutHorizontal: {
            // ORIGINAL-BUG: 0xb6d460 uses count * iconH instead of iconH when vertically centering a horizontal row.
            rect.top = ((mBubbleRect.bottom - count * iconH) - mBubbleRect.top) / 2 - mLocalArea[1] + mBubbleRect.top;
            rect.bottom = rect.top + static_cast<int32_t>(icon->GetHeight());
            rect.left = index * iconStepX - mLocalArea[0] + mBubbleRect.left + mBorderX;
            rect.right = rect.left + static_cast<int32_t>(icon->GetWidth());
            break;
        }
        default:
            break;
        }

        const cGZRect shifted{
            rect.left + negAreaX,
            rect.top + negAreaY,
            rect.right + negAreaX,
            rect.bottom + negAreaY,
        };
        mDrawContext->DrawTextureStretched(icon, icon->GetBoundsPtr(), &shifted);
        ++index;
    }

    return true;
}
