#include "ui/cGZWinScrollbar.h"

#include "gz/WrapInt.h"
#include "gz/cGZDrawContext.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinScrollbar_vftable=??_7cGZWinScrollbar@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinScrollbar_cIGZWinSlider_vftable=??_7cGZWinScrollbar@@6BcIGZWinSlider@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinScrollbar_cIGZWinScrollbar_vftable=??_7cGZWinScrollbar@@6B@")
#pragma comment(linker, "/alternatename:_cGZWinScrollbar_Constructor=??0cGZWinScrollbar@@QAE@XZ")

namespace {

constexpr int32_t kStripTileCount = 12;
constexpr int32_t kVerticalTileOffset = 6;
constexpr int32_t kTileStartPressed = 1;
constexpr int32_t kTileThumb = 2;
constexpr int32_t kTileTrack = 3;
constexpr int32_t kTileEndNormal = 4;
constexpr int32_t kTileEndPressed = 5;
constexpr int32_t kMaxSizeLimit = 0xffff;

} // namespace

bool cGZWinScrollbarFace::SetDirection(uint32_t direction)
{
    return static_cast<cGZWinScrollbar *>(this)->SetScrollbarDirection(direction);
}

// ---------------------------------------------------------------------------------------------------------
// Construction, destruction, and COM factory

// 0x95880d
cIGZWinScrollbar *__cdecl cGZWinScrollbar::Create()
{
    cGZWinScrollbar *const scrollbar = new cGZWinScrollbar();
    return scrollbar ? static_cast<cIGZWinScrollbar *>(scrollbar) : nullptr;
}

// 0x9586a8
cGZWinScrollbar::cGZWinScrollbar()
    : mLineCount(static_cast<uint32_t>(wrapint::Sub(mMax, mMin))),
      mPageCount(static_cast<uint32_t>(wrapint::Sub(mMax, mMin))),
      mPressedPart(kPartNone),
      mPointerOnPressedPart(true)
{
    mRepeatTimer.Construct(4);
    mFlags &= ~kFlagCanFocus;
    mTrackMargin = 0;
}

// 0x958712 (deleting: slot 170, 0x958742)
cGZWinScrollbar::~cGZWinScrollbar() noexcept = default;

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin / cGZWinSlider overrides

// 0x958f1a
bool cGZWinScrollbar::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinScrollbar::kIID) {
        *ppv = static_cast<cIGZWinScrollbar *>(this);
        AddRef();
        return true;
    }
    return cGZWinSlider::QueryInterface(riid, ppv);
}

// 0x958a8c
bool cGZWinScrollbar::Draw()
{
    if (HasCapture() && mPointerOnPressedPart && mPressedPart >= kPartLineUp && mPressedPart <= kPartPageDown) {
        if (mRepeatTimer.Elapsed() > kRepeatDelayMs) {
            if (mPressedPart == kPartLineUp) {
                LineUp();
            } else if (mPressedPart == kPartLineDown) {
                LineDown();
            } else if (mPressedPart == kPartPageUp) {
                PageUp();
            } else if (mPressedPart == kPartPageDown) {
                PageDown();
            }
            mRepeatTimer.Restart();
        }
        Invalidate();
    }
    if (mImage) {
        DrawImage();
    } else {
        DrawDefault();
    }
    return true;
}

// 0x95891e
bool cGZWinScrollbar::OnMouseDown(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if (HitTest(&mPressedPart, x, y)) {
        mPointerOnPressedPart = true;
        if (SetCapture()) {
            mRepeatTimer.Restart();
            Invalidate();
            if (mPressedPart == kPartLineUp) {
                LineUp();
            } else if (mPressedPart == kPartLineDown) {
                LineDown();
            } else if (mPressedPart == kPartPageUp) {
                PageUp();
            } else if (mPressedPart == kPartPageDown) {
                PageDown();
            }
        }
    }
    return true;
}

// 0x958a27
bool cGZWinScrollbar::OnMouseUp(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if (HasCapture()) {
        ReleaseCapture();
        if (mPressedPart == kPartThumb) {
            float position = 0.0f;
            if (PointToPosition(&position, x, y)) {
                SetPosition(position);
            }
        }
        mPressedPart = kPartNone;
        Invalidate();
    }
    return true;
}

// 0x9589ad
bool cGZWinScrollbar::OnMouseMove(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if (HasCapture()) {
        if (mPressedPart == kPartThumb) {
            float position = 0.0f;
            if (PointToPosition(&position, x, y)) {
                SetPosition(position);
            }
        } else {
            int32_t part = kPartNone;
            if (HitTest(&part, x, y)) {
                mPointerOnPressedPart = (part == mPressedPart);
            } else {
                mPointerOnPressedPart = false;
            }
        }
    }
    return true;
}

// 0x958786
void cGZWinScrollbar::UpdateTrack()
{
    if (mOrientation == kHorizontal) {
        mTrackStart = GetArrowWidth();
        const int32_t arrowW = GetArrowWidth();
        const int32_t width = GetWidth();
        const int32_t thumbW = GetThumbWidth();
        mTrackEnd = wrapint::Sub(wrapint::Sub(width, arrowW), thumbW);
    } else {
        mTrackStart = GetArrowHeight();
        const int32_t arrowH = GetArrowHeight();
        const int32_t height = GetHeight();
        const int32_t thumbH = GetThumbHeight();
        mTrackEnd = wrapint::Sub(wrapint::Sub(height, arrowH), thumbH);
    }
    UpdateThumb();
}

// ---------------------------------------------------------------------------------------------------------
// Scrollbar stepping, hit testing, and line/page mapping (slots 179..189)

// 0x958e70
void cGZWinScrollbar::LineUp()
{
    if (mLineCount == 0) {
        return;
    }
    const uint32_t step = static_cast<uint32_t>(wrapint::Sub(mMax, mMin)) / mLineCount;
    cIGZWinSlider *const slider = this;
    slider->SetValue(wrapint::Sub(slider->GetValue(), static_cast<int32_t>(step)));
}

// 0x958e38
void cGZWinScrollbar::LineDown()
{
    if (mLineCount == 0) {
        return;
    }
    const uint32_t step = static_cast<uint32_t>(wrapint::Sub(mMax, mMin)) / mLineCount;
    cIGZWinSlider *const slider = this;
    slider->SetValue(wrapint::Add(slider->GetValue(), static_cast<int32_t>(step)));
}

// 0x958ee1
void cGZWinScrollbar::PageUp()
{
    if (mPageCount == 0) {
        return;
    }
    const uint32_t step = static_cast<uint32_t>(wrapint::Add(wrapint::Sub(mMax, mMin), 1)) / mPageCount;
    cIGZWinSlider *const slider = this;
    slider->SetValue(wrapint::Sub(slider->GetValue(), static_cast<int32_t>(step)));
}

// 0x958ea8
void cGZWinScrollbar::PageDown()
{
    if (mPageCount == 0) {
        return;
    }
    const uint32_t step = static_cast<uint32_t>(wrapint::Add(wrapint::Sub(mMax, mMin), 1)) / mPageCount;
    cIGZWinSlider *const slider = this;
    slider->SetValue(wrapint::Add(slider->GetValue(), static_cast<int32_t>(step)));
}

// 0x958834
bool cGZWinScrollbar::HitTest(int32_t *outPart, int32_t x, int32_t y)
{
    if (!ContainsPoint(x, y)) {
        *outPart = kPartNone;
        return false;
    }
    if (mOrientation == kHorizontal) {
        const int32_t arrowW = GetArrowWidth();
        if (x < arrowW) {
            *outPart = kPartLineUp;
            return true;
        }
        if (x < mThumbPos) {
            *outPart = kPartPageUp;
            return true;
        }
        if (x >= wrapint::Add(GetThumbWidth(), mThumbPos)) {
            *outPart = (x < wrapint::Sub(GetWidth(), arrowW)) ? kPartPageDown : kPartLineDown;
            return true;
        }
    } else {
        const int32_t arrowH = GetArrowHeight();
        if (y < arrowH) {
            *outPart = kPartLineUp;
            return true;
        }
        if (y < mThumbPos) {
            *outPart = kPartPageUp;
            return true;
        }
        if (y >= wrapint::Add(GetThumbHeight(), mThumbPos)) {
            *outPart = (y < wrapint::Sub(GetHeight(), arrowH)) ? kPartPageDown : kPartLineDown;
            return true;
        }
    }
    *outPart = kPartThumb;
    return true;
}

// 0x958b3b
uint32_t cGZWinScrollbar::GetLine()
{
    const int32_t range = wrapint::Sub(mMax, mMin);
    if (mLineCount == 1) {
        return 0;
    }
    const int32_t value = static_cast<cIGZWinSlider *>(this)->GetValue();
    const float scaled =
        static_cast<float>(wrapint::Sub(value, mMin)) * static_cast<float>(mLineCount - 1u);
    return static_cast<uint32_t>(static_cast<int32_t>(scaled / static_cast<float>(range)));
}

// 0x958d49
int32_t cGZWinScrollbar::LineToValue(uint32_t line)
{
    if (mLineCount == 1) {
        return mMin;
    }
    const float scaled =
        static_cast<float>(wrapint::Sub(mMax, mMin)) * static_cast<float>(line);
    return wrapint::Add(static_cast<int32_t>(scaled / static_cast<float>(mLineCount - 1u)), mMin);
}

// 0x958ba6
uint32_t cGZWinScrollbar::GetPage()
{
    const int32_t range = wrapint::Sub(mMax, mMin);
    if (mPageCount == 1) {
        return 0;
    }
    const int32_t value = static_cast<cIGZWinSlider *>(this)->GetValue();
    const float scaled =
        static_cast<float>(wrapint::Sub(value, mMin)) * static_cast<float>(mPageCount - 1u);
    return static_cast<uint32_t>(static_cast<int32_t>(scaled / static_cast<float>(range)));
}

// 0x958db7
int32_t cGZWinScrollbar::PageToValue(uint32_t page)
{
    if (mPageCount == 1) {
        return mMin;
    }
    const float scaled =
        static_cast<float>(wrapint::Sub(mMax, mMin)) * static_cast<float>(page);
    return wrapint::Add(static_cast<int32_t>(scaled / static_cast<float>(mPageCount - 1u)), mMin);
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinSlider override (+0xf8)

// 0x958f69
bool cGZWinScrollbar::SetImage(cIGZLegacyImage *image, const int32_t *rect)
{
    if (image) {
        image->AddRef();
    }
    if (mImage) {
        mImage->Release();
    }
    mImage = image;
    if (!image) {
        return true;
    }
    const int32_t *const defaultRect = image->GetRect();
    int32_t imageRect[4] = {defaultRect[0], defaultRect[1], defaultRect[2], defaultRect[3]};
    if (rect) {
        imageRect[0] = rect[0];
        imageRect[1] = rect[1];
        imageRect[2] = rect[2];
        imageRect[3] = rect[3];
    }
    const int32_t tileWidth = wrapint::Sub(imageRect[2], imageRect[0]) / kStripTileCount;
    const int32_t tileHeight = wrapint::Sub(imageRect[3], imageRect[1]);
    mImageRect[0] = imageRect[0];
    mImageRect[1] = imageRect[1];
    mImageRect[2] = wrapint::Add(imageRect[0], tileWidth);
    mImageRect[3] = wrapint::Add(imageRect[1], tileHeight);
    if (mOrientation == kHorizontal) {
        SetHeight(tileHeight);
        return true;
    }
    if (mOrientation == kVertical) {
        SetWidth(tileWidth);
        const int32_t verticalOffset = wrapint::Mul(tileWidth, kVerticalTileOffset);
        mImageRect[0] = wrapint::Add(mImageRect[0], verticalOffset);
        mImageRect[2] = wrapint::Add(mImageRect[2], verticalOffset);
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinScrollbar (+0x144)

// 0x959099
bool cGZWinScrollbar::SetRange(int32_t low, int32_t high)
{
    cIGZWinSlider *const slider = this;
    slider->SetMin(low);
    slider->SetMax(high);
    return true;
}

// 0x958c63
bool cGZWinScrollbar::GetRange(int32_t *low, int32_t *high)
{
    *low = mMin;
    *high = mMax;
    return true;
}

// 0x9590b9
bool cGZWinScrollbar::SetScrollbarDirection(uint32_t direction)
{
    if (direction == kHorizontal) {
        mOrientation = kHorizontal;
    } else if (direction == kVertical) {
        mOrientation = kVertical;
    } else {
        mOrientation = 0;
    }
    return true;
}

// 0x958d09
uint32_t cGZWinScrollbar::GetDirection()
{
    if (mOrientation == kHorizontal) {
        return kHorizontal;
    }
    if (mOrientation == kVertical) {
        return kVertical;
    }
    return 0;
}

// 0x9590e7
bool cGZWinScrollbar::SetPageSize(uint32_t size)
{
    if (size == 0) {
        return false;
    }
    mPageCount = static_cast<uint32_t>(wrapint::Sub(mMax, mMin) / static_cast<int32_t>(size));
    UpdateTrack();
    return true;
}

// 0x958d26
uint32_t cGZWinScrollbar::GetPageSize()
{
    if (mPageCount == 0) {
        return 0;
    }
    return static_cast<uint32_t>(wrapint::Add(wrapint::Sub(mMax, mMin), 1)) / mPageCount;
}

// 0x95906d
bool cGZWinScrollbar::SetLineSize(uint32_t size)
{
    if (size == 0) {
        return false;
    }
    mLineCount = static_cast<uint32_t>(wrapint::Sub(mMax, mMin) / static_cast<int32_t>(size));
    UpdateTrack();
    return true;
}

// 0x958c4e
uint32_t cGZWinScrollbar::GetLineSize()
{
    if (mLineCount == 0) {
        return 0;
    }
    return static_cast<uint32_t>(wrapint::Sub(mMax, mMin)) / mLineCount;
}

// 0x95903b
void cGZWinScrollbar::SetLinePageCount(int32_t lines, int32_t pages)
{
    mLineCount = static_cast<uint32_t>(lines != 0 ? lines : wrapint::Sub(mMax, mMin));
    mPageCount = static_cast<uint32_t>(pages != 0 ? pages : 1);
    UpdateTrack();
}

// 0x958c39
void cGZWinScrollbar::GetLinePageCount(int32_t *lines, int32_t *pages)
{
    *lines = static_cast<int32_t>(mLineCount);
    *pages = static_cast<int32_t>(mPageCount);
}

// 0x958e25
bool cGZWinScrollbar::SetImage(const int32_t *rect, cIGZLegacyImage *image, int32_t /*flag*/)
{
    return static_cast<cIGZWinSlider *>(this)->SetImage(image, rect);
}

// 0x958c11
bool cGZWinScrollbar::GetImage(int32_t *rect, cIGZLegacyImage **image, int32_t *flag)
{
    rect[0] = mImageRect[0];
    rect[1] = mImageRect[1];
    rect[2] = mImageRect[2];
    rect[3] = mImageRect[3];
    *image = mImage;
    *flag = 0;
    return *image != nullptr;
}

// 0x958c7a
bool cGZWinScrollbar::GetSizeLimits(int32_t *outLimits)
{
    if (mOrientation == kHorizontal) {
        outLimits[0] = wrapint::Mul(GetThumbWidth(), 3);
        outLimits[1] = GetThumbHeight();
        outLimits[2] = kMaxSizeLimit;
        outLimits[3] = GetThumbHeight();
        return true;
    }
    if (mOrientation == kVertical) {
        outLimits[0] = GetThumbWidth();
        outLimits[1] = wrapint::Mul(GetThumbHeight(), 3);
        outLimits[2] = GetThumbWidth();
        outLimits[3] = kMaxSizeLimit;
        return true;
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// Drawing helpers

// 0x959120
bool cGZWinScrollbar::DrawImage()
{
    const int32_t tileWidth = wrapint::Sub(mImageRect[2], mImageRect[0]);
    const int32_t tileHeight = wrapint::Sub(mImageRect[3], mImageRect[1]);

    cGZRect src{mImageRect[0], mImageRect[1], mImageRect[2], mImageRect[3]};
    if (mPressedPart == kPartLineUp) {
        const int32_t startPressedOffset = wrapint::Mul(tileWidth, kTileStartPressed);
        src.left = wrapint::Add(src.left, startPressedOffset);
        src.right = wrapint::Add(src.right, startPressedOffset);
    }
    cGZRect dst{
        mLocalArea[0],
        mLocalArea[1],
        wrapint::Add(mLocalArea[0], tileWidth),
        wrapint::Add(mLocalArea[1], tileHeight),
    };
    mDrawContext->DrawTextureStretched(mImage, &src, &dst);

    if (mOrientation == kHorizontal) {
        const int32_t trackOffset = wrapint::Mul(tileWidth, kTileTrack);
        src = {
            wrapint::Add(mImageRect[0], trackOffset),
            mImageRect[1],
            wrapint::Add(mImageRect[2], trackOffset),
            mImageRect[3],
        };
        dst.left = dst.right;
        dst.right = wrapint::Sub(mLocalArea[2], tileWidth);
        mDrawContext->DrawTextureClipped(mImage, &src, &dst, 0, 0); // tile origin (0, 0)

        const int32_t endOffset =
            wrapint::Mul(tileWidth, mPressedPart == kPartLineDown ? kTileEndPressed : kTileEndNormal);
        src = {
            wrapint::Add(mImageRect[0], endOffset),
            mImageRect[1],
            wrapint::Add(mImageRect[2], endOffset),
            mImageRect[3],
        };
        dst.left = dst.right;
        dst.right = mLocalArea[2];
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);

        const int32_t thumbOffset = wrapint::Mul(tileWidth, kTileThumb);
        src = {
            wrapint::Add(mImageRect[0], thumbOffset),
            mImageRect[1],
            wrapint::Add(mImageRect[2], thumbOffset),
            mImageRect[3],
        };
        const int32_t thumbLeft = wrapint::Add(mThumbRect[0], mLocalArea[0]);
        dst = {
            thumbLeft,
            mLocalArea[1],
            wrapint::Add(thumbLeft, tileWidth),
            wrapint::Add(mLocalArea[1], tileHeight),
        };
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);
    } else {
        const int32_t trackOffset = wrapint::Mul(tileWidth, kTileTrack);
        src = {
            wrapint::Add(mImageRect[0], trackOffset),
            mImageRect[1],
            wrapint::Add(mImageRect[2], trackOffset),
            mImageRect[3],
        };
        dst.top = dst.bottom;
        dst.bottom = wrapint::Sub(mLocalArea[3], tileHeight);
        mDrawContext->DrawTextureClipped(mImage, &src, &dst, 0, 0); // tile origin (0, 0)

        const int32_t endOffset =
            wrapint::Mul(tileWidth, mPressedPart == kPartLineDown ? kTileEndPressed : kTileEndNormal);
        src = {
            wrapint::Add(mImageRect[0], endOffset),
            mImageRect[1],
            wrapint::Add(mImageRect[2], endOffset),
            mImageRect[3],
        };
        dst.top = dst.bottom;
        dst.bottom = mLocalArea[3];
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);

        const int32_t thumbOffset = wrapint::Mul(tileWidth, kTileThumb);
        src = {
            wrapint::Add(mImageRect[0], thumbOffset),
            mImageRect[1],
            wrapint::Add(mImageRect[2], thumbOffset),
            mImageRect[3],
        };
        const int32_t thumbTop = wrapint::Add(mThumbRect[1], mLocalArea[1]);
        dst = {
            mLocalArea[0],
            thumbTop,
            wrapint::Add(mLocalArea[0], tileWidth),
            wrapint::Add(thumbTop, tileHeight),
        };
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);
    }
    return true;
}

// 0x959443
bool cGZWinScrollbar::DrawDefault()
{
    const int32_t thumbW = GetThumbWidth();
    const int32_t thumbH = GetThumbHeight();

    mDrawContext->SetColor(GetBackgroundColor());
    cGZRect rect{
        mLocalArea[0],
        mLocalArea[1],
        wrapint::Add(mLocalArea[0], thumbW),
        wrapint::Add(mLocalArea[1], thumbH),
    };
    mDrawContext->FillRect(&rect);

    if (mOrientation == kHorizontal) {
        const int32_t endArrowLeft = wrapint::Sub(mLocalArea[2], thumbW);
        mDrawContext->SetColor(~GetBackgroundColor() | 0xff000000u);
        rect = {
            wrapint::Add(mLocalArea[0], thumbW),
            mLocalArea[1],
            endArrowLeft,
            wrapint::Add(mLocalArea[1], thumbH),
        };
        mDrawContext->FillRect(&rect);

        mDrawContext->SetColor(GetBackgroundColor());
        rect = {
            endArrowLeft,
            mLocalArea[1],
            mLocalArea[2],
            wrapint::Add(mLocalArea[1], thumbH),
        };
        mDrawContext->FillRect(&rect);

        const int32_t thumbLeft = wrapint::Add(mLocalArea[0], mThumbRect[0]);
        rect = {
            thumbLeft,
            mLocalArea[1],
            wrapint::Add(thumbLeft, thumbW),
            wrapint::Add(mLocalArea[1], thumbH),
        };
        mDrawContext->FillRect(&rect);
    } else {
        const int32_t endArrowTop = wrapint::Sub(mLocalArea[3], thumbH);
        mDrawContext->SetColor(~GetBackgroundColor() | 0xff000000u);
        rect = {
            mLocalArea[0],
            wrapint::Add(mLocalArea[1], thumbH),
            wrapint::Add(mLocalArea[0], thumbW),
            endArrowTop,
        };
        mDrawContext->FillRect(&rect);

        mDrawContext->SetColor(GetBackgroundColor());
        rect = {
            mLocalArea[0],
            endArrowTop,
            wrapint::Add(mLocalArea[0], thumbW),
            mLocalArea[3],
        };
        mDrawContext->FillRect(&rect);

        const int32_t thumbTop = wrapint::Add(mThumbRect[1], mLocalArea[1]);
        rect = {
            mLocalArea[0],
            thumbTop,
            wrapint::Add(mLocalArea[0], thumbW),
            wrapint::Add(thumbTop, thumbH),
        };
        mDrawContext->FillRect(&rect);
    }
    return true;
}
