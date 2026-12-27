#include "gz/cHTMLLayout.h"

#include "gz/cGZRect.h"

#include <algorithm>
#include <memory>
#include <new>

using htmltext::HorizontalAlignment;

cHTMLLayout::cHTMLLayout()
    : mWindow(nullptr), mDocument(nullptr), mBuffer(nullptr), mArea{}, mView{}, mLineHeight(0), mAscent(0), mX(0), mY(0),
      mColor(0), mLeft(0), mNextLeft(0), mRight(0)
{
}

cHTMLLayout::~cHTMLLayout() {}

void cHTMLLayout::ContinueFrom(const cHTMLLayout &other)
{
    mWindow = other.mWindow;
    mDocument = other.mDocument;
    mBuffer = other.mBuffer;
    mArea = other.mArea;
    mView = other.mView;
    mLineHeight = other.mLineHeight;
    mAscent = other.mAscent;
    mX = other.mX;
    mY = other.mY;
    mColor = other.mColor;
    mLeft = other.mLeft;
    mNextLeft = other.mNextLeft;
    mRight = other.mRight;
    mLine.clear();
    mLeftEdges.clear();
    mRightEdges.clear();
}

void cHTMLLayout::Reset()
{
    mLineHeight = 0;
    mAscent = 0;
    mY = mArea.top - mView.top;
    // ORIGINAL-BUG: 0x97d3dc takes the window's edge without the view's, so the first line of a page that is scrolled to the
    // side starts at the wrong place when nothing before it has set mX.
    mX = mArea.left;
    mLeft = mArea.left - mView.left;
    mNextLeft = mLeft;
    mRight = mArea.right - mView.left;
}

void cHTMLLayout::Append(cHTMLInlineElement *element)
{
    if (!mLine.empty()) {
        const HorizontalAlignment alignment = element->GetAlignment();
        if (alignment != mLine.back()->GetAlignment()) Flush(true);
    }
    mLine.push_back(element);
    Flush(false);
}

void cHTMLLayout::Flush(bool finish)
{
    while (!mLine.empty()) {
        for (auto next = mLine.begin(); next != mLine.end();) {
            const cHTMLInlineElement::Rest rest = (*next)->GetRest();
            if (rest == cHTMLInlineElement::Rest::kContent) break;
            if (rest == cHTMLInlineElement::Rest::kNothing) {
                next = mLine.erase(next);
            } else {
                ++next;
            }
        }
        if (mLine.empty()) return;

        int32_t space = 0;
        if (!MeasureLine(&space) && !finish) return;

        const HorizontalAlignment alignment = mLine.back()->GetAlignment();
        space = std::max(space, 0);
        switch (alignment) {
        case HorizontalAlignment::kLeft: mX = mLeft; break;
        case HorizontalAlignment::kCenter: mX = mLeft + space / 2; break;
        case HorizontalAlignment::kRight: mX = mLeft + space; break;
        }

        for (auto next = mLine.begin(); next != mLine.end();) {
            const bool isDone = (*next)->Place(this);
            next = isDone ? mLine.erase(next) : std::next(next);
            if (mX >= mRight) break;
        }

        if (mLineHeight > 0) {
            EndLine(mLineHeight);
            mX = mLeft;
        }
    }
}

bool cHTMLLayout::MeasureLine(int32_t *rest)
{
    *rest = mRight - mLeft;
    for (cHTMLInlineElement *const &element : mLine) {
        int32_t ascent;
        int32_t height;
        element->GetMetrics(&ascent, &height);
        mAscent = std::max(mAscent, ascent);
        mLineHeight = std::max(mLineHeight, height);

        int32_t width;
        bool isFull = element->MeasurePart(*rest, &width, false);
        *rest -= width;
        if (width == 0 && isFull) {
            // It does not fit. Below the images at the edges there may be room; where there are none it has to fit.
            const bool isFirst = &element == &mLine.front();
            if (!HasNoImageAtLeft() || !HasNoImageAtRight() || !isFirst) return true;
            isFull = element->MeasurePart(*rest, &width, true);
            *rest -= width;
        }
        if (isFull) return true;
    }
    return false;
}

void cHTMLLayout::EndLine(int32_t height)
{
    mLineHeight = 0;
    mAscent = 0;
    mY += height;
    mLeft = mNextLeft;
    while (!mLeftEdges.empty() && mLeftEdges.back().isImage && mLeftEdges.back().bottom <= mY) {
        mLeft = mLeftEdges.back().left;
        mNextLeft = mLeftEdges.back().nextLeft;
        mLeftEdges.pop_back();
    }
    while (!mRightEdges.empty() && mRightEdges.back().bottom <= mY) {
        mRight = mRightEdges.back().right;
        mRightEdges.pop_back();
    }
}

bool cHTMLLayout::HasNoImageAtLeft() const
{
    return mLeftEdges.empty() || mLeftEdges.back().bottom >= kForever;
}

bool cHTMLLayout::HasNoImageAtRight() const
{
    return mRightEdges.empty() || mRightEdges.back().bottom >= kForever;
}

void cHTMLLayout::PushLeft(int32_t x, int32_t bottom)
{
    mLeftEdges.push_back({true, bottom, mLeft, mNextLeft});
    mNextLeft = x;
    mLeft = x;
}

void cHTMLLayout::PushRight(int32_t x, int32_t bottom)
{
    mRightEdges.push_back({bottom, mRight});
    mRight = x;
}

void cHTMLLayout::PushIndent(int32_t x)
{
    mLeftEdges.push_back({false, kForever, mLeft, mNextLeft});
    mLeft = x;
    mNextLeft = x;
}

void cHTMLLayout::PopIndent()
{
    if (mLeftEdges.empty()) return;
    mLeft = mLeftEdges.back().left;
    mNextLeft = mLeftEdges.back().nextLeft;
    mLeftEdges.pop_back();
}

void cHTMLLayout::HangIndent()
{
    int32_t rest;
    MeasureLine(&rest);
    mNextLeft = mRight - rest;
}

void cHTMLLayout::ToDocument(const cGZRect *rect, cGZRect *out) const
{
    const int32_t x = mView.left - mArea.left;
    const int32_t y = mView.top - mArea.top;
    *out = {rect->left + x, rect->top + y, rect->right + x, rect->bottom + y};
}

void cHTMLLayout::ToWindow(const cGZRect *rect, cGZRect *out) const
{
    const int32_t x = mArea.left - mView.left;
    const int32_t y = mArea.top - mView.top;
    *out = {rect->left + x, rect->top + y, rect->right + x, rect->bottom + y};
}

void cHTMLLayout::ToWindow(int32_t x, int32_t y, int32_t *outX, int32_t *outY) const
{
    *outX = x + mArea.left - mView.left;
    *outY = y + mArea.top - mView.top;
}

bool cHTMLLayout::IsVisible(const cGZRect *rect, bool whole) const
{
    cGZRect inView;
    if (!GZRectIntersect(&inView, rect, &mView)) return false;
    return !whole || inView == *rect || inView == mView;
}

cHTMLLayout *__fastcall cHTMLLayoutAdapters::Construct(void *memory)
{
    return ::new (memory) cHTMLLayout;
}

void __fastcall cHTMLLayoutAdapters::Destruct(cHTMLLayout *self)
{
    std::destroy_at(self);
}
