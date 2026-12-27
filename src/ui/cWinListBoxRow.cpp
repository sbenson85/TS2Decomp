#include "ui/cWinListBoxRow.h"

#include <cstdint>

#include "gz/cGZGraphicSystem.h"
#include "gz/cIGZBuffer.h"
#include "gz/cIGZFont.h"
#include "gz/cRZCursor.h" // GetGraphicSystem
#include "misc/UtilitiesE.h" // PostWindowMessageWords

#pragma comment(linker, "/alternatename:_ts2_cWinListBoxRow_vftable=??_7cWinListBoxRow@@6B@")

// 0xb675e0
cWinListBoxRow::Cell::~Cell() noexcept
{
    if (mImage != nullptr) {
        mImage->Release();
    }
}

// 0xb670a0
cWinListBoxRow::cWinListBoxRow(uint32_t rowParam)
    : mCells(),
      mSelected(false),
      mHovered(false),
      mDisabled(false),
      mDrawSelectedBg(false),
      mDrawHoveredBg(false),
      mDrawNormalBg(false),
      mDrawDisabledBg(false),
      mHoverBgColor(0xff000000u),
      mDisabledBgColor(0xff000000u),
      mNormalBgColor(0xff000000u),
      mCellsWidth(0),
      mRowKey(rowParam),
      mUnidentifiedColors{0xff000000u, 0xff000000u, 0xff000000u, 0xff000000u}
{
}

// 0xb675c0 (deleting: slot 170, 0xb67a90)
cWinListBoxRow::~cWinListBoxRow() noexcept = default;

// 0xb69610
uint32_t cWinListBoxRow::GetVisualState() const
{
    if (mDisabled) return 3u;
    if (mSelected) return 1u;
    if (mHovered) return 2u;
    return 0u;
}

// 0xb69700
bool cWinListBoxRow::Activate()
{
    if (cGZWin::Activate()) {
        SetFlag(kFlagBlended, true);
    }
    return true;
}

// 0xb6aaa0
bool cWinListBoxRow::Teardown()
{
    mCells.clear();
    return cGZWin::Teardown();
}

// 0xb68f00
bool cWinListBoxRow::Draw()
{
    cGZRect bgRect{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    if (mDrawNormalBg) {
        bgRect.top += 1;
        bgRect.bottom -= 1;
    }

    auto fillWithRGB = [&](uint32_t rgb) {
        if (mTargetBuffer->Lock(kLockFill)) {
            auto *gfx = reinterpret_cast<nGZGraphic4::cIGZGraphicSystem *>(GetGraphicSystem());
            const uint32_t native = gfx->ConvertRGBToNative(static_cast<uint8_t>((rgb >> 16) & 0xffu),
                                                            static_cast<uint8_t>((rgb >> 8) & 0xffu),
                                                            static_cast<uint8_t>(rgb & 0xffu));
            mTargetBuffer->FillRect(native, &bgRect, nullptr);
            mTargetBuffer->Unlock(kLockFill);
        }
    };

    if (mDisabled && mDrawDisabledBg) {
        fillWithRGB(mDisabledBgColor);
    } else if (mSelected && mDrawSelectedBg) {
        if (mTargetBuffer->Lock(kLockFill)) {
            const uint32_t native = GetNativeBackgroundColor();
            mTargetBuffer->FillRect(native, &bgRect, nullptr);
            mTargetBuffer->Unlock(kLockFill);
        }
    } else if (mHovered && mDrawHoveredBg) {
        fillWithRGB(mHoverBgColor);
    } else if (mDrawNormalBg) {
        fillWithRGB(mNormalBgColor);
    }

    uint32_t colX = 0;
    for (size_t i = 0; i < mCells.size(); ++i) {
        const Cell &cell = mCells[i];
        const uint32_t colWidth = cell.mColumnWidth;

        if (cell.mImage != nullptr) {
            uint32_t imgWidth = cell.mImage->GetWidth();
            if (cell.mFourStateImage) {
                imgWidth >>= 2;
            }
            const uint32_t imgHeight = cell.mImage->GetHeight();
            const uint32_t rowHeight = static_cast<uint32_t>(GetHeight());

            if (imgHeight <= rowHeight && imgWidth <= colWidth) {
                cGZRect dst{0, 0, 0, 0};
                if (cell.mAlignment == kAlignLeft || cell.mAlignment == kAlignRight || cell.mAlignment == kAlignCenter) {
                    uint32_t left = colX;
                    if (cell.mAlignment == kAlignRight) {
                        left = colX + (colWidth - imgWidth);
                    } else if (cell.mAlignment == kAlignCenter) {
                        left = colX + ((colWidth - imgWidth) >> 1);
                    }
                    const uint32_t top = (static_cast<uint32_t>(GetHeight()) - imgHeight) >> 1;
                    dst.left = static_cast<int32_t>(left);
                    dst.top = static_cast<int32_t>(top);
                    dst.right = static_cast<int32_t>(left + imgWidth);
                    dst.bottom = static_cast<int32_t>(top + imgHeight);
                }
                dst.left += mLocalArea[0];
                dst.right += mLocalArea[0];
                dst.top += mLocalArea[1];
                dst.bottom += mLocalArea[1];

                const uint32_t srcLeft = cell.mFourStateImage ? GetVisualState() * imgWidth : 0u;
                const cGZRect src{static_cast<int32_t>(srcLeft), 0, static_cast<int32_t>(srcLeft + imgWidth),
                                  static_cast<int32_t>(imgHeight)};
                if (mTargetBuffer->Lock(kLockBlt)) {
                    mTargetBuffer->Blt(cell.mImage, &src, &dst, nullptr);
                    mTargetBuffer->Unlock(kLockBlt);
                }
            }
        } else if (cell.mText.Strlen() != 0 && cell.mFont != nullptr) {
            const uint32_t lineHeight = static_cast<uint32_t>(cell.mFont->GetLineSpacing());
            const uint32_t textWidth = cell.mFont->GetWidth(cell.mText.ToChar(), cell.mText.Strlen());
            const uint32_t rowHeight = static_cast<uint32_t>(GetHeight());

            if (lineHeight <= rowHeight && textWidth <= colWidth) {
                uint32_t textX = 0;
                uint32_t textY = 0;
                if (cell.mAlignment == kAlignLeft || cell.mAlignment == kAlignRight || cell.mAlignment == kAlignCenter) {
                    if (cell.mAlignment == kAlignLeft) {
                        textX = colX;
                    } else if (cell.mAlignment == kAlignRight) {
                        textX = colX + (colWidth - textWidth);
                    } else {
                        textX = colX + ((colWidth - textWidth) >> 1);
                    }
                    textY = (static_cast<uint32_t>(GetHeight()) - lineHeight) >> 1;
                }
                textX += static_cast<uint32_t>(mLocalArea[0]);
                textY += static_cast<uint32_t>(mLocalArea[1]);

                const uint32_t rgb = cell.mTextColors[GetVisualState()];
                const uint32_t native = mTargetBuffer->ConvertRGBValueToNative(
                    static_cast<uint8_t>((rgb >> 16) & 0xffu), static_cast<uint8_t>((rgb >> 8) & 0xffu),
                    static_cast<uint8_t>(rgb & 0xffu));
                cell.mFont->DrawText(mTargetBuffer, static_cast<int32_t>(textX), static_cast<int32_t>(textY),
                                     cell.mText.ToChar(), cell.mText.Strlen(), native, 0x8000000u, nullptr, nullptr);
            }
        }

        colX += colWidth;
    }

    return true;
}

// 0xb68ce0: forwards key-down as window message 5 to the focus-fallback window stored in mUserData.
bool cWinListBoxRow::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), 5u, key, modifiers, 0u);
}

// 0xb68d00
bool cWinListBoxRow::OnMouseDown(int32_t /*x*/, int32_t /*y*/, uint32_t keys)
{
    PostWindowMessageWords(reinterpret_cast<cIGZWin *>(GetParent()), kMsgRowClick, kClickLeft, GetID(), keys);
    return true;
}

// 0xb68d30
bool cWinListBoxRow::OnMouseDownR(int32_t /*x*/, int32_t /*y*/, uint32_t keys)
{
    PostWindowMessageWords(reinterpret_cast<cIGZWin *>(GetParent()), kMsgRowClick, kClickRight, GetID(), keys);
    return true;
}

// 0xb68dd0: forwards mouse-wheel as window message 0xe to the focus-fallback window stored in mUserData.
bool cWinListBoxRow::OnMouseWheel(int32_t x, int32_t y, uint32_t keys, int32_t delta)
{
    const uint32_t packed =
        (static_cast<uint32_t>(static_cast<uint16_t>(keys)) << 16) | static_cast<uint16_t>(delta);
    return SendWindowMessage(FocusFallback(), 0xeu, static_cast<uint32_t>(x), static_cast<uint32_t>(y), packed);
}

// 0xb68d60
bool cWinListBoxRow::OnMouseEnter(uint32_t /*keys*/)
{
    mHovered = true;
    SetNeedsRedraw();
    return false;
}

// 0xb68d80
bool cWinListBoxRow::OnMouseExit(uint32_t /*keys*/)
{
    mHovered = false;
    SetNeedsRedraw();
    return false;
}
