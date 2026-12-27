#include "ui/cGZWinPieMenu.h"

#include "gz/cGZDrawContext.h"
#include "gz/cGZWinCtrlMgr.h"
#include "gz/cIGZFont.h"
#include "ifaces/cIGZWin.h"
#include "ifaces/cIGZWinMgr.h"
#include "misc/UtilitiesC.h"
#include "rz/RZFrameworkHelpers.h"
#include "rz/Singleton_20ddfb.h"

#include <cmath>
#include <cstring>
#include <new>

extern "C" const uint8_t ts2_cGZWinPieMenu_vftable;
extern "C" const uint8_t ts2_cGZWinPieMenu_pie_vftable;
#pragma comment(linker, "/alternatename:_ts2_cGZWinPieMenu_vftable=??_7cGZWinPieMenu@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinPieMenu_pie_vftable=??_7cGZWinPieMenu@@6BcIGZWinPieMenu@@@")

const void *cGZWinPieMenu::OwnVTable()
{
    return &ts2_cGZWinPieMenu_vftable;
}

const void *cGZWinPieMenu::OwnPieMenuVTable()
{
    return &ts2_cGZWinPieMenu_pie_vftable;
}

// ---------------------------------------------------------------------------------------------------------
// PieMenuItem

// 0x96967a
cGZWinPieMenu::PieMenuItem::PieMenuItem(const cIGZString *text, cIGZWinPieMenuItemControl *control)
    : mText(*text),
      mControl(control),
      mEnabled(true),
      mAngle(0.0f),
      mX(0),
      mY(0),
      mWidth(0),
      mHeight(0)
{
}

// 0x9697f0
cGZWinPieMenu::PieMenuItem::~PieMenuItem() = default;

// ---------------------------------------------------------------------------------------------------------
// Construction, factory, destruction

// 0x92f7f7
cIGZWinPieMenu *__cdecl cGZWinPieMenu::Create()
{
    auto *menu = new (std::nothrow) cGZWinPieMenu();
    return menu != nullptr ? static_cast<cIGZWinPieMenu *>(menu) : nullptr;
}

// 0x9696b2
cGZWinPieMenu::cGZWinPieMenu()
    : mSelectedIndex(-1),
      mNormalTextColor(0),
      mHighlightTextColor(0),
      mTitleTextColor(0),
      mFont(nullptr),
      mCenterImage(nullptr),
      mTitle(),
      mCenterImageX(0),
      mCenterImageY(0),
      mCenterImageWidth(0),
      mCenterImageHeight(0),
      mTitleX(0),
      mTitleY(0),
      mTitleWidth(0),
      mTitleHeight(0),
      mAnchorX(0),
      mAnchorY(0),
      mOriginX(0),
      mOriginY(0),
      mMenuLeft(0),
      mMenuTop(0),
      mMenuWidth(0),
      mMenuHeight(0),
      mIsOpen(false),
      mTrackingMouse(false),
      mClickToSelect(false),
      mUnidentified178(0),
      mWasClamped(false), // 0x9696b2 leaves +0x17c uninitialized until Popup(); zero-init avoids C++ UB
      mUseTitleColorOnSelect(false),
      mSectorCount(0),
      mStartSector(0),
      mInnerRadius(0),
      mLastDistance(0.0f),
      mLastAngle(0.0f),
      mCenterPadding(8),
      mMouseDownConfirms(1),
      mOuterRadius(0),
      mCancelOutsideOuterRadius(0),
      mAutoClose(1),
      mCardinalRadius(40),
      mDiagonalRadius(20),
      mIsModal(false),
      mCustomDraw(nullptr),
      mItems()
{
}

// 0x96980e (deleting: slot 170, 0x9698cd)
cGZWinPieMenu::~cGZWinPieMenu() noexcept
{
    if (mCustomDraw != nullptr) {
        mCustomDraw->Release();
        mCustomDraw = nullptr;
    }
}

cGZWinPieMenu *__fastcall cGZWinPieMenuAdapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZWinPieMenu();
}

void __fastcall cGZWinPieMenuAdapters::DestroyItem(cGZWinPieMenu::PieMenuItem *item, void *)
{
    item->~PieMenuItem();
}

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown

// 0x96b05c (thunk 0x96b08a)
bool cGZWinPieMenu::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinPieMenu::kIID) {
        *ppv = static_cast<cIGZWinPieMenu *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// ---------------------------------------------------------------------------------------------------------
// cGZWin overrides (+0)

// 0x96a88a
bool cGZWinPieMenu::Activate()
{
    if (!IsActivated()) {
        ServiceQueryHolder holder{};
        holder.QueryWithIdsC();
        auto *ctrlMgr = static_cast<cIGZWinCtrlMgr *>(holder.mObject);
        if (mFont.Get() == nullptr && ctrlMgr != nullptr) {
            SetFont(static_cast<cIGZFont *>(ctrlMgr->GetFont(kDefaultFontId)));
        }
        if (mNormalTextColor == 0) {
            mNormalTextColor = ConvertRGBToNative(kDefaultNormalR, kDefaultNormalG, kDefaultNormalB);
        }
        if (mHighlightTextColor == 0) {
            mHighlightTextColor = ConvertRGBToNative(kDefaultHighlightR, kDefaultHighlightG, kDefaultHighlightB);
        }
        if (mTitleTextColor == 0) {
            mTitleTextColor = ConvertRGBToNative(kDefaultTitleR, kDefaultTitleG, kDefaultTitleB);
        }
        if (GetBackgroundColorRaw() == 0) {
            SetNativeBackgroundColor(ConvertRGBToNative(kDefaultBgR, kDefaultBgG, kDefaultBgB));
        }
        // ORIGINAL-BUG: 0x96a95b..0x96a97b checks `mCenterImage != nullptr` (instead of `== nullptr`) and
        // overwrites it with ctrlMgr->GetImage(kDefaultCenterImageId) without rechecking ctrlMgr != nullptr.
        if (mCenterImage.Get() != nullptr) {
            mCenterImage = static_cast<cIGZLegacyImage *>(ctrlMgr->GetImage(kDefaultCenterImageId));
        }
        holder.ReleaseObject();
    }
    return cGZWin::Activate();
}

// 0x96b26b
bool cGZWinPieMenu::Teardown()
{
    mCenterImage = nullptr;
    mFont = nullptr;
    return cGZWin::Teardown();
}

// 0x96b0de (thunk to cGZWin::SetArea 0x932914)
void cGZWinPieMenu::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    cGZWin::SetArea(left, top, right, bottom);
}

// 0x96a38c
bool cGZWinPieMenu::Draw()
{
    if (mCenterImage.Get() != nullptr) {
        cGZRect dst{
            mLocalArea[0] + mCenterImageX,
            mLocalArea[1] + mCenterImageY,
            mLocalArea[0] + mCenterImageX + mCenterImageWidth,
            mLocalArea[1] + mCenterImageY + mCenterImageHeight,
        };
        cGZRect src{};
        std::memcpy(&src, mCenterImage->GetRect(), sizeof(src));
        mDrawContext->DrawTextureStretched(mCenterImage.Get(), &src, &dst);
    }

    auto *menuFace = static_cast<cIGZWinPieMenu *>(this);

    bool titleHandled = false;
    if (mCustomDraw != nullptr) {
        const uint32_t nativeBg = GetNativeBackgroundColor();
        titleHandled = mCustomDraw->DrawTitle(menuFace, &mTitle, mTitleX, mTitleY, mTitleWidth, mTitleHeight,
                                              mTitleTextColor, nativeBg);
    }
    if (!titleHandled && !mTitle.mString.empty()) {
        const uint32_t bgRaw = GetBackgroundColorRaw();
        DrawLabelBox(mTitle.mString.c_str(), -1, static_cast<uint32_t>(mTitle.mString.size()), mFont.Get(),
                     mTitleTextColor, bgRaw, mTitleX, mTitleY, mTitleWidth, mTitleHeight);
    }
    if (mCustomDraw != nullptr) {
        const uint32_t nativeBg = GetNativeBackgroundColor();
        mCustomDraw->PostDrawTitle(menuFace, &mTitle, mTitleX, mTitleY, mTitleWidth, mTitleHeight, mTitleTextColor,
                                   nativeBg);
    }

    for (int32_t i = 0; i < static_cast<int32_t>(mItems.size()); ++i) {
        const PieMenuItem &item = mItems[static_cast<size_t>(i)];
        if (item.mControl.Get() == nullptr && item.mEnabled) {
            uint32_t textColor;
            if (mSelectedIndex == i) {
                textColor = mUseTitleColorOnSelect ? mTitleTextColor : mHighlightTextColor;
            } else {
                textColor = mNormalTextColor;
            }

            bool itemHandled = false;
            if (mCustomDraw != nullptr) {
                const uint32_t nativeBg = GetNativeBackgroundColor();
                // Original 0x96a685..0x96a6b4 passes &mTitle (menu title) as the 3rd argument to DrawItem.
                itemHandled = mCustomDraw->DrawItem(menuFace, i, &mTitle, item.mX, item.mY, item.mWidth, item.mHeight,
                                                    textColor, nativeBg);
            }
            if (!itemHandled) {
                const PieMenuItem &refreshed = mItems[static_cast<size_t>(i)];
                const uint32_t bgRaw = GetBackgroundColorRaw();
                DrawLabelBox(refreshed.mText.mString.c_str(), i, static_cast<uint32_t>(refreshed.mText.mString.size()),
                             mFont.Get(), textColor, bgRaw, refreshed.mX, refreshed.mY, refreshed.mWidth,
                             refreshed.mHeight);
            }
            if (mCustomDraw != nullptr) {
                const PieMenuItem &refreshed = mItems[static_cast<size_t>(i)];
                const uint32_t nativeBg = GetNativeBackgroundColor();
                mCustomDraw->PostDrawItem(menuFace, i, &mTitle, refreshed.mX, refreshed.mY, refreshed.mWidth,
                                          refreshed.mHeight, textColor, nativeBg);
            }
        }
    }

    for (size_t i = 0; i < mItems.size(); ++i) {
        if (mItems[i].mControl.Get() != nullptr) {
            mItems[i].mControl->GetWindow()->SetNeedsRedraw();
        }
    }

    return true;
}

// 0x96a135
bool cGZWinPieMenu::OnKeyChar(uint8_t ch)
{
    if (mUserData != 0) {
        const auto signExtended = static_cast<uint32_t>(static_cast<int32_t>(static_cast<int8_t>(ch)));
        SendWindowMessage(NotifyTarget(), WindowMessage::kCommand, kNotifyKeyChar, signExtended, 0);
    }
    return cGZWin::OnKeyChar(ch);
}

// 0x96a168
bool cGZWinPieMenu::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    (void)modifiers;
    if (key == kKeyEscape) {
        mSelectedIndex = -1;
        if (mUserData != 0) {
            SendWindowMessage(NotifyTarget(), WindowMessage::kCommand, kNotifyCancelled, kKeyEscape, 0);
        }
        Close();
        return true;
    }
    if (mUserData != 0) {
        SendWindowMessage(NotifyTarget(), WindowMessage::kCommand, kNotifyKeyDown, key, 0);
    }
    return false;
}

// 0x96a1ca
bool cGZWinPieMenu::OnMouseDown(int32_t x, int32_t y, uint32_t keys)
{
    const bool clickToSelect = mClickToSelect;
    mUseTitleColorOnSelect = false;
    if (!clickToSelect || mMouseDownConfirms == 0) {
        OnMouseMove(x, y, keys);
        mClickToSelect = true;
    } else {
        OnMouseUp(x, y, keys);
    }
    return true;
}

// 0x96a312
bool cGZWinPieMenu::OnMouseUp(int32_t x, int32_t y, uint32_t keys)
{
    mUseTitleColorOnSelect = false;
    OnMouseMove(x, y, keys);
    if (mTrackingMouse) {
        if (mClickToSelect || (!mWasClamped && mLastDistance > static_cast<float>(mInnerRadius))) {
            SetSelection(mSelectedIndex, true);
        } else {
            mClickToSelect = true;
        }
    }
    mWasClamped = false;
    return true;
}

// 0x96a220
bool cGZWinPieMenu::OnMouseMove(int32_t x, int32_t y, uint32_t keys)
{
    (void)keys;
    if (mTrackingMouse) {
        int32_t localX = x;
        int32_t localY = y;
        if (mWasClamped) {
            int32_t cursorX = 0;
            int32_t cursorY = 0;
            mWinMgr->GetCursorPos(&cursorX, &cursorY);
            localX = cursorX - mMenuLeft;
            localY = cursorY - mMenuTop;
        }
        const int32_t prev = mSelectedIndex;
        const int32_t hit = HitTest(localX, localY);
        mSelectedIndex = hit;
        if (hit != prev) {
            SetSelection(hit, false);
        }
        if (mCancelOutsideOuterRadius != 0 && mOuterRadius != 0 && mSelectedIndex == -1 &&
            mLastDistance > static_cast<float>(mOuterRadius)) {
            SetSelection(-1, true);
        }
        if (mUserData != 0) {
            SendWindowMessage(NotifyTarget(), WindowMessage::kCommand, kNotifyMouseMove, SelfWord(), 0);
        }
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Own virtual slots (+0 face, slots 173..174)

// 0x969e5d
void cGZWinPieMenu::DrawRoundedRect(uint32_t fillColor, int32_t x, int32_t y, int32_t width, int32_t height)
{
    const int32_t rightInner = x + width - 2;
    const int32_t bottomInner = y + height - 2;

    mDrawContext->SetColor(fillColor);

    cGZRect center{
        mLocalArea[0] + x + 2,
        mLocalArea[1] + y + 2,
        mLocalArea[0] + rightInner,
        mLocalArea[1] + bottomInner,
    };
    mDrawContext->FillRect(&center);

    for (int32_t step = 1; step <= 2; ++step) {
        const int32_t inset = (step == 1) ? 1 : 3;
        const int32_t hLeft = x + 2 + inset;
        const int32_t hRight = rightInner - inset;

        cGZRect topStrip{
            mLocalArea[0] + hLeft,
            mLocalArea[1] + y + 2 - step,
            mLocalArea[0] + hRight,
            mLocalArea[1] + y + 2 - step + 1,
        };
        mDrawContext->FillRect(&topStrip);

        cGZRect bottomStrip{
            mLocalArea[0] + hLeft,
            mLocalArea[1] + bottomInner + step - 1,
            mLocalArea[0] + hRight,
            mLocalArea[1] + bottomInner + step,
        };
        mDrawContext->FillRect(&bottomStrip);

        const int32_t vTop = y + 2 + inset;
        const int32_t vBottom = bottomInner - inset;

        cGZRect leftStrip{
            mLocalArea[0] + x + 2 - step,
            mLocalArea[1] + vTop,
            mLocalArea[0] + x + 2 - step + 1,
            mLocalArea[1] + vBottom,
        };
        mDrawContext->FillRect(&leftStrip);

        cGZRect rightStrip{
            mLocalArea[0] + rightInner + step - 1,
            mLocalArea[1] + vTop,
            mLocalArea[0] + rightInner + step,
            mLocalArea[1] + vBottom,
        };
        mDrawContext->FillRect(&rightStrip);
    }
}

// 0x969d71
void cGZWinPieMenu::DrawLabelBox(const char *text, int32_t itemIndex, uint32_t textLen, cIGZFont *font,
                                 uint32_t textColor, uint32_t bgColor, int32_t x, int32_t y, int32_t width,
                                 int32_t height)
{
    DrawRoundedRect(bgColor, x, y, width, height);

    const uint32_t savedColor = font->GetColour();
    font->SetColours(textColor, kDefaultShadowColor);

    int32_t padX = 3;
    int32_t padY = 3;
    if (mCustomDraw != nullptr) {
        auto *menuFace = static_cast<cIGZWinPieMenu *>(this);
        if (itemIndex >= 0) {
            mCustomDraw->GetItemTextOffset(menuFace, itemIndex, &mItems[static_cast<size_t>(itemIndex)].mText, &padX,
                                           &padY);
        } else {
            // ORIGINAL-BUG: 0x969dd3..0x969e07 computes `mItems.data() + itemIndex * 0x3c` even when
            // itemIndex < 0 (title passes -1). Use integer address math to avoid UB pointer arithmetic.
            const auto baseAddr = reinterpret_cast<uintptr_t>(mItems.data());
            const auto offsetBytes = static_cast<uintptr_t>(static_cast<intptr_t>(itemIndex) *
                                                            static_cast<intptr_t>(sizeof(PieMenuItem)));
            const auto *bogusText = reinterpret_cast<const cIGZString *>(baseAddr + offsetBytes);
            mCustomDraw->GetTitleTextOffset(menuFace, bogusText, &padX, &padY);
        }
    }

    cIGZBuffer *target = GetTargetBuffer();
    font->DrawText(target, mLocalArea[0] + x + padX, mLocalArea[1] + y + padY, text, textLen, kDefaultShadowColor,
                   kDefaultShadowColor, nullptr, nullptr);
    font->SetColours(savedColor, kDefaultShadowColor);
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinPieMenu (+0xf8 face)

// 0x96af92
float cGZWinPieMenu::GetPi()
{
    return kPi;
}

// 0x969d4e
void cGZWinPieMenu::ClearItems()
{
    mItems.clear();
    mSelectedIndex = -1;
}

// 0x96a991
bool cGZWinPieMenu::AddItem(const cIGZString *text, cIGZWinPieMenuItemControl *control)
{
    PieMenuItem item(text, control);
    mItems.push_back(item);
    return true;
}

// 0x96b197
bool cGZWinPieMenu::SetSelection(int32_t index, bool confirm)
{
    int32_t clamped = index;
    if (clamped != -1) {
        const int32_t count = static_cast<int32_t>(mItems.size());
        if (clamped < 0 || clamped >= count) {
            if (clamped < 0) {
                clamped = 0;
            }
            if (clamped >= count) {
                clamped = count - 1;
            }
        }
    }
    if (clamped != mSelectedIndex) {
        mSelectedIndex = clamped;
    }

    const uint32_t selfAddr = SelfWord();
    if (mUserData != 0) {
        SendWindowMessage(NotifyTarget(), WindowMessage::kCommand, kNotifySelectionChanged, selfAddr, 0);
    }

    if (!confirm) {
        SetNeedsRedraw();
    } else {
        if (mUserData != 0) {
            const uint32_t msgId = (mSelectedIndex == -1) ? kNotifyCancelled : kNotifyItemChosen;
            SendWindowMessage(NotifyTarget(), WindowMessage::kCommand, msgId, selfAddr, 0);
        }
        if (mAutoClose != 0) {
            Close();
        }
    }
    return true;
}

// 0x96a9c6
bool cGZWinPieMenu::Layout()
{
    Activate();

    mCenterImageWidth = 0;
    mCenterImageHeight = 0;
    if (mCenterImage.Get() != nullptr) {
        mCenterImageWidth = mCenterImage->GetWidth();
        mCenterImageHeight = mCenterImage->GetHeight();
    }
    mCenterImageX = -(mCenterImageWidth / 2);
    mCenterImageY = -(mCenterImageHeight / 2);

    if (mInnerRadius == 0) {
        if (mCenterImage.Get() == nullptr) {
            mInnerRadius = 8;
        } else {
            const int32_t maxDim = (mCenterImageWidth < mCenterImageHeight) ? mCenterImageHeight : mCenterImageWidth;
            const int32_t half = maxDim / 2;
            mInnerRadius = (half > 1) ? half : 1;
        }
    }

    int32_t minX = mCenterImageX - mCenterPadding;
    int32_t maxX = mCenterImageX + mCenterImageWidth + mCenterPadding;
    int32_t minY = mCenterImageY - mCenterPadding;
    int32_t maxY = mCenterImageY + mCenterImageHeight + mCenterPadding;

    auto *menuFace = static_cast<cIGZWinPieMenu *>(this);

    cGZRect rect{};
    bool titleMeasured = false;
    if (mCustomDraw != nullptr) {
        titleMeasured = mCustomDraw->MeasureTitle(menuFace, &mTitle, &rect);
    }
    if (!titleMeasured) {
        mFont->GetExtent(mTitle.mString.c_str(), static_cast<uint32_t>(mTitle.mString.size()), &rect);
        rect.left -= 3;
        rect.right += 3;
        rect.top -= 3;
        rect.bottom += 3;
    }

    mTitleWidth = rect.right - rect.left;
    mTitleHeight = rect.bottom - rect.top;
    mTitleX = -(mTitleWidth / 2);
    mTitleY = -(mTitleHeight / 2);

    if (mTitleX < minX) {
        minX = mTitleX;
    }
    if (mTitleY < minY) {
        minY = mTitleY;
    }
    if (mTitleX + mTitleWidth > maxX) {
        maxX = mTitleX + mTitleWidth;
    }
    if (mTitleY + mTitleHeight > maxY) {
        maxY = mTitleY + mTitleHeight;
    }

    switch (mItems.size()) {
    case 0:
        mSectorCount = 1;
        break;
    case 1:
    case 2:
        mSectorCount = 2;
        break;
    case 3:
    case 4:
        mSectorCount = 4;
        break;
    default:
        mSectorCount = 8;
        break;
    }

    for (uint32_t i = 0; i < static_cast<uint32_t>(mItems.size()); ++i) {
        PieMenuItem &item = mItems[i];
        if (item.mControl.Get() != nullptr) {
            rect.left = 0;
            rect.top = 0;
            rect.right = item.mControl->GetWindow()->GetWidth();
            rect.bottom = item.mControl->GetWindow()->GetHeight();
        } else {
            bool itemMeasured = false;
            if (mCustomDraw != nullptr) {
                itemMeasured = mCustomDraw->MeasureItem(menuFace, static_cast<int32_t>(i), &item.mText, &rect);
            }
            if (!itemMeasured) {
                mFont->GetExtent(item.mText.mString.c_str(), static_cast<uint32_t>(item.mText.mString.size()), &rect);
                rect.left -= 3;
                rect.right += 3;
                rect.top -= 3;
                rect.bottom += 3;
            }
        }

        const int32_t w = rect.right - rect.left;
        const int32_t h = rect.bottom - rect.top;
        int32_t x = 0;
        int32_t y = 0;
        float angle = 0.0f;

        if (i >= static_cast<uint32_t>(mSectorCount)) {
            const uint32_t overflow = i - static_cast<uint32_t>(mSectorCount);
            x = -(w / 2);
            if ((overflow & 1u) == 0u) {
                angle = kThreePi;
                const uint32_t refIdx = (overflow == 0u) ? (static_cast<uint32_t>(mStartSector) & 7u) : (i - 2u);
                y = mItems[refIdx].mY - h;
            } else {
                angle = kPi;
                const uint32_t refIdx = (overflow == 1u) ? (static_cast<uint32_t>(mStartSector - 4) & 7u) : (i - 2u);
                y = mItems[refIdx].mY + mItems[refIdx].mHeight;
            }
        } else {
            uint32_t sectorStep = 0;
            switch (mSectorCount) {
            case 1:
                sectorStep = 0;
                break;
            case 2:
                sectorStep = i << 2;
                break;
            case 4:
                sectorStep = i * 2u;
                break;
            case 8:
                sectorStep = i;
                break;
            default:
                break;
            }
            const uint32_t sector = (sectorStep + static_cast<uint32_t>(mStartSector)) & 7u;
            angle = static_cast<float>(2 - static_cast<int32_t>(sector)) * kQuarterPi;
            while (angle < 0.0f) {
                angle += kTwoPi;
            }

            switch (sector) {
            case 0:
                x = -(w / 2);
                y = -(mCardinalRadius + h);
                break;
            case 1:
                x = mDiagonalRadius;
                y = -(mDiagonalRadius + h);
                break;
            case 2:
                x = mCardinalRadius;
                y = -(h / 2);
                break;
            case 3:
                x = mDiagonalRadius;
                y = mDiagonalRadius;
                break;
            case 4:
                x = -(w / 2);
                y = mCardinalRadius;
                break;
            case 5:
                x = -(mDiagonalRadius + w);
                y = mDiagonalRadius;
                break;
            case 6:
                x = -(mCardinalRadius + w);
                y = -(h / 2);
                break;
            case 7:
                x = -(mDiagonalRadius + w);
                y = -(mDiagonalRadius + h);
                break;
            default:
                break;
            }
        }

        item.mAngle = angle;
        item.mX = x;
        item.mY = y;
        item.mWidth = w;
        item.mHeight = h;

        if (x < minX) {
            minX = x;
        }
        if (y < minY) {
            minY = y;
        }
        if (x + w > maxX) {
            maxX = x + w;
        }
        if (y + h > maxY) {
            maxY = y + h;
        }
    }

    const int32_t originX = -(minX - 4);
    const int32_t originY = -(minY - 4);
    mCenterImageX += originX;
    mCenterImageY += originY;
    mTitleX += originX;
    mTitleY += originY;
    mOriginX = originX;
    mOriginY = originY;
    mMenuWidth = (maxX - (minX - 4)) + 4;
    mMenuHeight = (maxY - (minY - 4)) + 4;

    for (size_t i = 0; i < mItems.size(); ++i) {
        mItems[i].mX += mOriginX;
        mItems[i].mY += mOriginY;
    }

    SetNeedsRedraw();
    return true;
}

// 0x96b095
bool cGZWinPieMenu::UpdateLayoutAndArea()
{
    const bool ok = Layout();
    const int32_t left = mAnchorX - mOriginX;
    const int32_t top = mAnchorY - mOriginY;
    mMenuLeft = left;
    mMenuTop = top;
    SetArea(left, top, left + mMenuWidth, top + mMenuHeight);
    return ok;
}

// 0x96a861
int32_t cGZWinPieMenu::GetItemCount()
{
    return static_cast<int32_t>(mItems.size());
}

// 0x969b6a
int32_t cGZWinPieMenu::HitTest(int32_t x, int32_t y)
{
    const int32_t count = static_cast<int32_t>(mItems.size());
    if (count == 0) {
        return -1;
    }

    const int32_t dx = (mMenuLeft - mAnchorX) + x;
    const int32_t dy = (mMenuTop - mAnchorY) + y;
    const float dist = static_cast<float>(std::sqrt(static_cast<double>(static_cast<float>(dx * dx + dy * dy))));
    mLastDistance = dist;
    if (dist < 1.0f) {
        return -1;
    }

    const float angle = static_cast<float>(
        std::atan2(static_cast<double>(static_cast<float>(dx)), static_cast<double>(static_cast<float>(-dy))));
    mLastAngle = angle;

    for (int32_t i = 0; i < count; ++i) {
        const PieMenuItem &item = mItems[static_cast<size_t>(i)];
        if (item.mEnabled && x >= item.mX && x < item.mX + item.mWidth && y >= item.mY && y < item.mY + item.mHeight) {
            return i;
        }
    }

    if (dist <= static_cast<float>(mInnerRadius)) {
        mLastAngle = 0.0f;
        return -1;
    }

    if (mOuterRadius != 0u && dist > static_cast<float>(mOuterRadius)) {
        return -1;
    }

    const float sectors = static_cast<float>(mSectorCount);
    const float rawSector = (angle - static_cast<float>(mStartSector) * kQuarterPi) * (sectors / kTwoPi);
    float sectorPos = static_cast<float>(static_cast<double>(rawSector) + 0.5);
    // ORIGINAL-BUG: 0x969b6a loops forever if HitTest runs before Layout (mSectorCount == 0).
    while (sectorPos >= sectors) {
        sectorPos -= sectors;
    }
    while (sectorPos < 0.0f) {
        sectorPos += sectors;
    }

    const int32_t idx = static_cast<int32_t>(sectorPos);
    if (idx >= count || idx == -1) {
        return -1;
    }
    return mItems[static_cast<size_t>(idx)].mEnabled ? idx : -1;
}

// 0x96a043
void cGZWinPieMenu::SetItemEnabled(int32_t index, bool enabled)
{
    if (index >= 0 && index < static_cast<int32_t>(mItems.size())) {
        mItems[static_cast<size_t>(index)].mEnabled = enabled;
    }
}

// 0x96a85a
float cGZWinPieMenu::GetLastAngle()
{
    return mLastAngle;
}

// 0x96a7ea
int32_t cGZWinPieMenu::GetSelectedCenterX()
{
    if (mItems.empty() || mSelectedIndex < 0) {
        return 0;
    }
    const PieMenuItem &item = mItems[static_cast<size_t>(mSelectedIndex)];
    return item.mX + item.mWidth / 2;
}

// 0x96a822
int32_t cGZWinPieMenu::GetSelectedCenterY()
{
    if (mItems.empty() || mSelectedIndex < 0) {
        return 0;
    }
    const PieMenuItem &item = mItems[static_cast<size_t>(mSelectedIndex)];
    return item.mY + item.mHeight / 2;
}

// 0x96b263
void cGZWinPieMenu::SetTitle(const cIGZString *text)
{
    mTitle.Copy(*text);
}

// 0x96a874
bool cGZWinPieMenu::GetTitle(cIGZString *outText)
{
    outText->Copy(mTitle);
    return true;
}

// 0x607543 -> 0x142080
void cGZWinPieMenu::SetCenterImage(cIGZLegacyImage *image)
{
    mCenterImage = image;
}

// 0x239787 -> 0x142080
void cGZWinPieMenu::SetFont(cIGZFont *font)
{
    mFont = font;
}

// 0x96b10d
void cGZWinPieMenu::SetNormalTextColorRGB(uint8_t r, uint8_t g, uint8_t b)
{
    mNormalTextColor = ConvertRGBToNative(r, g, b);
}

// 0x96b0e9
void cGZWinPieMenu::SetHighlightTextColorRGB(uint8_t r, uint8_t g, uint8_t b)
{
    mHighlightTextColor = ConvertRGBToNative(r, g, b);
}

// 0x96b173
void cGZWinPieMenu::SetTitleTextColorRGB(uint8_t r, uint8_t g, uint8_t b)
{
    mTitleTextColor = ConvertRGBToNative(r, g, b);
}

// 0x96af99
uint32_t cGZWinPieMenu::DoModalPopup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose)
{
    StartPopup(x, y, clickMode, autoClose);
    const uint32_t result = RunModal();
    FinishPopup();
    return result;
}

// 0x96afd2
void cGZWinPieMenu::StartPopup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose)
{
    mIsModal = false;
    void *prevCapture = mWinMgr->GetCapture();
    if (prevCapture != nullptr) {
        mWinMgr->ReleaseCapture(prevCapture);
    }
    SetCapture();
    Popup(x, y, clickMode, autoClose);
    SetSelection(mSelectedIndex, false);
}

// 0x96b03e
uint32_t cGZWinPieMenu::RunModal()
{
    mIsModal = true;
    return mWinMgr->DoModal(static_cast<cGZWin *>(this));
}

// 0x96b02c
void cGZWinPieMenu::FinishPopup()
{
    if (mAutoClose >= 0) {
        Hide();
    }
}

// 0x9698ef
void cGZWinPieMenu::Popup(int32_t x, int32_t y, int32_t clickMode, int32_t autoClose)
{
    mAnchorX = x;
    mAnchorY = y;
    mAutoClose = autoClose;
    const bool clickSelect = (clickMode != 0);
    mClickToSelect = clickSelect;
    mUseTitleColorOnSelect = clickSelect;
    mIsOpen = true;
    mTrackingMouse = true;
    mWasClamped = false;

    Layout();
    SetFlag(kFlagVisible, 1u);

    ifaces::cIGZWin *parent = GetParent();
    const int32_t parentW = parent->GetWidth();
    const int32_t parentH = parent->GetHeight();

    int32_t left = mAnchorX - mOriginX;
    int32_t top = mAnchorY - mOriginY;
    mMenuLeft = left;
    mMenuTop = top;

    if (left < 0) {
        left = 0;
        mMenuLeft = 0;
        mWasClamped = true;
    } else if (left + mMenuWidth >= parentW) {
        left = parentW - mMenuWidth;
        mMenuLeft = left;
        mWasClamped = true;
    }

    if (top < 0) {
        top = 0;
        mMenuTop = 0;
        mWasClamped = true;
    } else if (top + mMenuHeight >= parentH) {
        top = parentH - mMenuHeight;
        mMenuTop = top;
        mWasClamped = true;
    }

    if (mWasClamped) {
        mAnchorX = mOriginX + left;
        mAnchorY = mOriginY + top;
    }

    SetArea(left, top, left + mMenuWidth, top + mMenuHeight);

    for (size_t i = 0; i < mItems.size(); ++i) {
        cIGZWinPieMenuItemControl *control = mItems[i].mControl.Get();
        if (control != nullptr) {
            const int32_t itemLeft = mItems[i].mX + mMenuLeft;
            const int32_t itemTop = mItems[i].mY + mMenuTop;
            const int32_t ctrlW = control->GetWindow()->GetWidth();
            const int32_t ctrlH = control->GetWindow()->GetHeight();
            control->GetWindow()->SetArea(itemLeft, itemTop, itemLeft + ctrlW, itemTop + ctrlH);
            control->GetWindow()->SetFlag(kFlagEnabled, mItems[i].mEnabled ? 1u : 0u);
            parent->InsertChild(control->GetWindow());
        }
    }

    mSelectedIndex = -1;
    int32_t cursorX = 0;
    int32_t cursorY = 0;
    mWinMgr->GetCursorPos(&cursorX, &cursorY);
    OnMouseMove(cursorX - mMenuLeft, cursorY - mMenuTop, 0);
}

// 0x96a0b9
void cGZWinPieMenu::Hide()
{
    ifaces::cIGZWin *parent = GetParent();
    for (size_t i = 0; i < mItems.size(); ++i) {
        cIGZWinPieMenuItemControl *control = mItems[i].mControl.Get();
        if (control != nullptr) {
            parent->RemoveChild(control->GetWindow());
        }
    }
    mIsOpen = false;
}

// 0x96b15c
void cGZWinPieMenu::SetRadii(int32_t cardinalRadius, int32_t diagonalRadius)
{
    mCardinalRadius = cardinalRadius;
    mDiagonalRadius = diagonalRadius;
}

// 0x96a075
void cGZWinPieMenu::EndModal(int32_t result)
{
    if (mIsModal) {
        mWinMgr->SendInputEvent(kEndModalEventType, SelfWord(), static_cast<uint32_t>(result));
        mIsOpen = false;
        mTrackingMouse = false;
    } else {
        FinishPopup();
    }
}

// 0x96a0ad
void cGZWinPieMenu::Close()
{
    EndModal(mSelectedIndex);
}

// 0x96b131
// ORIGINAL-BUG: 0x96b131 releases the old pointer before AddRef'ing the new one (self-assignment with refcount 1 frees).
bool cGZWinPieMenu::SetCustomDraw(cIGZWinPieMenuCustomDraw *customDraw)
{
    if (mCustomDraw != nullptr) {
        mCustomDraw->Release();
    }
    mCustomDraw = customDraw;
    if (mCustomDraw != nullptr) {
        mCustomDraw->AddRef();
    }
    return true;
}
