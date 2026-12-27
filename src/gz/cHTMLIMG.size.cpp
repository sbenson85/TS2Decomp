#include "gz/cHTMLIMG.h"

#include "gz/cHTMLLayout.h"
#include "gz/StretchBlit.h"

#include <algorithm>
#include <new>

using htmltext::Alignment;
using htmltext::HorizontalAlignment;

namespace {

constexpr uint32_t kLockFlags = 0x8010;

} // namespace

cHTMLIMG::cHTMLIMG()
    : cHTMLElement(kImage), mWidth(0), mHorizontalSpace(0), mHeight(0), mVerticalSpace(0), mAlignment(Alignment::kBottom),
      mLineAlignment(HorizontalAlignment::kLeft), mSource(nullptr)
{
}

cHTMLIMG::~cHTMLIMG() noexcept
{
    if (mSource) mSource->CancelImage(this);
}

void cHTMLIMG::SetImageSource(cHTMLImageSource *source)
{
    mSource = source;
}

bool cHTMLIMG::SetImage(cIGZBuffer *image, const cRZString *, uint32_t)
{
    const uint16_t width = mWidth;
    const uint16_t height = mHeight;
    mImage = image;
    if (image) {
        if (mWidth == 0) mWidth = static_cast<uint16_t>(image->GetWidth());
        if (mHeight == 0) mHeight = static_cast<uint16_t>(image->GetHeight());
    }
    mSource = nullptr;
    return width != mWidth || height != mHeight;
}

void cHTMLIMG::GetSize(int32_t *width, int32_t *height)
{
    *width = mWidth + 2 * mHorizontalSpace;
    *height = mHeight + 2 * mVerticalSpace;
}

void cHTMLIMG::Layout(cHTMLLayout *layout)
{
    int32_t width;
    int32_t height;
    GetSize(&width, &height);
    if (width == 0 || height == 0) {
        mLaidOut = true;
        return;
    }

    if (mAlignment == Alignment::kLeft) {
        layout->Flush(true);
        const cGZRect bounds = {layout->mLeft, layout->mY, layout->mLeft + width, layout->mY + height};
        layout->ToDocument(&bounds, &mBounds);
        mLaidOut = true;
        layout->mX = bounds.right;
        layout->PushLeft(bounds.right, bounds.bottom);
    } else if (mAlignment == Alignment::kRight) {
        layout->Flush(true);
        const int32_t left = std::max(layout->mRight - width, layout->mLeft);
        const cGZRect bounds = {left, layout->mY, left + width, layout->mY + height};
        layout->ToDocument(&bounds, &mBounds);
        mLaidOut = true;
        layout->PushRight(left, bounds.bottom);
    } else {
        layout->Append(this);
    }
}

void cHTMLIMG::GetMetrics(int32_t *ascent, int32_t *height)
{
    int32_t width;
    GetSize(&width, height);
    *ascent = *height;
    if (mAlignment == Alignment::kTop) {
        *ascent = 0;
    } else if (mAlignment == Alignment::kMiddle) {
        *ascent = *height / 2;
    }
}

bool cHTMLIMG::MeasurePart(int32_t available, int32_t *width, bool force)
{
    int32_t wanted;
    int32_t height;
    GetSize(&wanted, &height);
    if (available < wanted && !force) {
        // ORIGINAL-BUG: an image that does not fit does not end the line (0x989dc0 answers false, a text true), so it is
        // placed in it all the same, past the right edge.
        *width = 0;
        return false;
    }
    *width = wanted;
    return wanted >= available;
}

bool cHTMLIMG::Place(cHTMLLayout *layout)
{
    const int32_t left = layout->mX;
    int32_t width;
    int32_t height;
    GetSize(&width, &height);

    int32_t top;
    if (mAlignment == Alignment::kTop) {
        top = layout->mY;
    } else if (mAlignment == Alignment::kMiddle) {
        top = layout->mY - height / 2 + layout->mAscent;
    } else {
        top = layout->mY + layout->mAscent - height;
    }
    const cGZRect bounds = {left, top, left + width, top + height};
    layout->ToDocument(&bounds, &mBounds);
    mLaidOut = true;
    layout->mX += width;
    return true;
}

void cHTMLIMG::Draw(cHTMLLayout *layout)
{
    if (!mLaidOut) Layout(layout);
    if (!layout->IsVisible(&mBounds, false)) return;
    cGZRect bounds;
    layout->ToWindow(&mBounds, &bounds);
    DrawImage(bounds, layout);
}

void cHTMLIMG::DrawImage(const cGZRect &bounds, cHTMLLayout *layout)
{
    cIGZBuffer *const buffer = layout->mBuffer;
    if (!buffer->Lock(kLockFlags)) return;

    const cGZRect inner = {bounds.left + mHorizontalSpace, bounds.top + mVerticalSpace, bounds.right - mHorizontalSpace,
                           bounds.bottom - mVerticalSpace};
    cIGZBuffer *const image = mImage.Get();
    if (!image) {
        buffer->FillRect(layout->mColor, &inner, &layout->mArea);
    } else if (mWidth == image->GetWidth() && mHeight == image->GetHeight()) {
        buffer->Blt(image, image->GetBoundsPtr(), &inner, &layout->mArea);
    } else {
        StretchBlit(buffer, image, image->GetBoundsPtr(), &inner, &layout->mArea);
    }
    buffer->Unlock(kLockFlags);
}

cHTMLIMG *__fastcall cHTMLIMGAdapters::Construct(void *memory)
{
    return ::new (memory) cHTMLIMG;
}
