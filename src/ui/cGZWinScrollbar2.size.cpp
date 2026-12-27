#include <new>

#include "ui/cGZWinScrollbar2.h"

#include "gz/cGZDrawContext.h"
#include "ui/GZWinHelpers.h"

#include <bit>

// cGZWinScrollbar2 (src/ui/cGZWinScrollbar2.h). A body that calls another slot on its own object calls it virtually,
// as the original does, so a derived window's override runs; a call to cGZWin's own body is qualified.

#pragma comment(linker, "/alternatename:_ts2_cGZWinScrollbar2_vftable=??_7cGZWinScrollbar2@@6BcGZWin@@@")
#pragma comment(linker, \
                "/alternatename:_ts2_cGZWinScrollbar2_cIGZWinScrollbar2_vftable=??_7cGZWinScrollbar2@@6BcIGZWinScrollbar2@@@")
#pragma comment(linker, "/alternatename:_cGZWinScrollbar2_Constructor=??0cGZWinScrollbar2@@QAE@XZ")

namespace {

constexpr uint32_t kFirstRepeat = 300; // ms before an arrow or the track starts repeating
constexpr uint32_t kRepeat = 70;       // ms between repeats

// 32-bit wrapping arithmetic, as the original's imul.
int32_t Mul(int32_t a, int32_t b) { return static_cast<int32_t>(static_cast<uint32_t>(a) * static_cast<uint32_t>(b)); }

// Stops the repeat timer if it runs.
void StopRepeat(cRZCallbackTimer &timer)
{
    if (timer.IsActive()) timer.Stop();
}

const cGZRect *AsRect(const int32_t *rect) { return reinterpret_cast<const cGZRect *>(rect); }

// An image's size along and across the bar, unsigned as the original halves and quarters them.
uint32_t Along(cIGZLegacyImage *image, bool vertical)
{
    return static_cast<uint32_t>(vertical ? image->GetHeight() : image->GetWidth());
}
uint32_t Across(cIGZLegacyImage *image, bool vertical)
{
    return static_cast<uint32_t>(vertical ? image->GetWidth() : image->GetHeight());
}

} // namespace

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction

cGZWinScrollbar2::cGZWinScrollbar2()
{
    mFlags &= ~kFlagCanFocus;
    SetArea(0, 0, 0x20, 0x60);
}

cGZWinScrollbar2::~cGZWinScrollbar2() noexcept = default;

// ---------------------------------------------------------------------------------------------------------
// cIGZWin slots

bool cGZWinScrollbar2::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid != cIGZWinScrollbar2::kIID) return cGZWin::QueryInterface(riid, ppv);
    *ppv = static_cast<cIGZWinScrollbar2 *>(this);
    AddRef();
    return true;
}

int32_t cGZWinScrollbar2::PageStep() const
{
    const int32_t page = mPageSize - mPageOverlap;
    return page < 1 ? 1 : page;
}

bool cGZWinScrollbar2::DoMessage(cGZMessage *message)
{
    const int32_t page = PageStep();
    if (reinterpret_cast<WindowMessage *>(message)->id != kRepeatMessage) return cGZWin::DoMessage(message);
    // Repeat the pressed part while the pointer is still on it (the part is cleared during the call, so the
    // redraw it causes shows it released).
    int32_t value;
    switch (mPressedPart) {
    case kBackArrow: value = mValue - mLineStep; break;
    case kPageBack: value = mValue - page; break;
    case kPageForward: value = mValue + page; break;
    case kForwardArrow: value = mLineStep + mValue; break;
    default: return true;
    }
    const Part part = mPressedPart;
    if (mHotPart != part) return true;
    mHotPart = kNone;
    SetValue(value, true);
    mHotPart = part;
    return true;
}

bool cGZWinScrollbar2::Activate()
{
    if (!IsActivated()) {
        mTimer.SetCallback(&RepeatTick, this);
        MeasureParts();
    }
    return cGZWin::Activate();
}

bool cGZWinScrollbar2::Teardown()
{
    mTimer.Stop();
    mTimer.SetCallback(nullptr, this);
    mArrowsImage.Assign(nullptr);
    mTrackImage.Assign(nullptr);
    mThumbImage.Assign(nullptr);
    return cGZWin::Teardown();
}

void cGZWinScrollbar2::SetArea(int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    if (mDirty & kMeasureDirty) MeasureParts();
    // A bar keeps its thickness: the minimum across it, when there is one.
    if (!mVertical) {
        if (mMinHeight != 0) bottom = mMinHeight + top;
    } else if (mMinWidth != 0) {
        right = mMinWidth + left;
    }
    cGZWin::SetArea(left, top, right, bottom);
    mDirty |= kThumbDirty;
}

bool cGZWinScrollbar2::OnMouseDown(int32_t x, int32_t y, uint32_t)
{
    const Part part = HitTest(x, y);
    const int32_t page = PageStep();
    StopRepeat(mTimer);
    if (!cGZWin::SetCapture()) return false;
    int32_t value;
    switch (part) {
    case kBackArrow: value = mValue - mLineStep; break;
    case kPageBack: value = mValue - page; break;
    case kPageForward: value = mValue + page; break;
    case kForwardArrow: value = mLineStep + mValue; break;
    case kThumb:
        mDragOffset = (mVertical ? y : x) - mThumbPos;
        [[fallthrough]];
    default:
        mPressedPart = part;
        Invalidate();
        return false;
    }
    SetValue(value, true);
    mTimer.StartRepeating(kFirstRepeat, GetWindow());
    mPressedPart = part;
    Invalidate();
    return false;
}

bool cGZWinScrollbar2::OnMouseUp(int32_t x, int32_t y, uint32_t)
{
    if (HasCapture()) {
        ReleaseCapture();
        mPressedPart = kNone;
        mHotPart = HitTest(x, y);
        Invalidate();
        const int32_t value = mValue;
        SendWindowMessage(FocusFallback(), kNotifyRelease, std::bit_cast<uint32_t>(this), GetID(), static_cast<uint32_t>(value));
    }
    StopRepeat(mTimer);
    return false;
}

bool cGZWinScrollbar2::OnMouseMove(int32_t x, int32_t y, uint32_t)
{
    const bool dragging = HasCapture() && mPressedPart != kBackArrow && mPressedPart != kPageBack &&
                          mPressedPart != kPageForward && mPressedPart != kForwardArrow;
    if (!dragging) {
        const Part part = HitTest(x, y);
        if (mHotPart != part) {
            mHotPart = part;
            Invalidate();
        }
        return false;
    }
    if (mPressedPart != kThumb || mThumbLength <= 0) return false;
    // The thumb follows the pointer: its position along the free track, scaled to the range less a page.
    int32_t range = mMax - mMin;
    if (range < 0) range = 0;
    int32_t span = range - mPageSize;
    if (span < 0) span = 0;
    int32_t pos;
    int32_t track;
    if (!mVertical) {
        pos = x - mDragOffset;
        track = Width();
    } else {
        pos = y - mDragOffset;
        track = Height();
    }
    track = track - 2 * mArrowLength - mThumbLength;
    // ORIGINAL-BUG: the value is the offset along the track scaled to the span, without mMin added, so dragging the
    // thumb of a bar whose minimum isn't 0 lands mMin short (SetValue then clamps it into range).
    const int32_t value = track < 1 ? 0 : Mul(pos, span) / track;
    SetValue(value, true);
    return false;
}

bool cGZWinScrollbar2::OnMouseExit(uint32_t)
{
    if (!HasCapture() && mHotPart != kNone) {
        mHotPart = kNone;
        Invalidate();
    }
    StopRepeat(mTimer);
    return false;
}

namespace {

constexpr uint32_t kFaceDisabled = 0xff808080;
constexpr uint32_t kFace = 0xffc8c8ff;
constexpr uint32_t kFaceHot = 0xffdcdcff;
constexpr uint32_t kFacePressed = 0xffb4b4ff;
constexpr uint32_t kArrowColor = 0xff646482;
constexpr uint32_t kTrackColor = 0xff9696be;
constexpr uint32_t kThumbDisabled = 0xffbebebe;

constexpr uint32_t kTriangles = 6; // DrawPrimitives' kind: a triangle list

using Rect = int32_t[4];

// Rects given along and across the bar.
struct Axis {
    bool vertical;
    void Set(Rect &r, int32_t along0, int32_t across0, int32_t along1, int32_t across1) const
    {
        if (vertical) {
            r[0] = across0;
            r[1] = along0;
            r[2] = across1;
            r[3] = along1;
        } else {
            r[0] = along0;
            r[1] = across0;
            r[2] = along1;
            r[3] = across1;
        }
    }
};

enum Direction { kLeft, kRight, kUp, kDown };

// A triangle in the middle of `r` pointing left, right, up or down (the points as the original orders them).
void Triangle(cIGZDrawContext *dc, const Rect &r, Direction direction)
{
    const int32_t w = r[2] - r[0];
    const int32_t h = r[3] - r[1];
    float p[6];
    const auto F = [](int32_t v) { return static_cast<float>(v); };
    switch (direction) {
    case kLeft:
        p[0] = F(r[0] + w / 4), p[1] = F(r[1] + h / 2);
        p[2] = F(r[2] - w / 4), p[3] = F(r[3] - h / 4);
        p[4] = F(r[2] - w / 4), p[5] = F(r[1] + h / 4);
        break;
    case kRight:
        p[0] = F(r[2] - w / 4), p[1] = F(r[1] + h / 2);
        p[2] = F(r[0] + w / 4), p[3] = F(r[1] + h / 4);
        p[4] = F(r[0] + w / 4), p[5] = F(r[3] - h / 4);
        break;
    case kUp:
        p[0] = F(r[0] + w / 2), p[1] = F(r[1] + h / 4);
        p[2] = F(r[0] + w / 4), p[3] = F(r[3] - h / 4);
        p[4] = F(r[2] - w / 4), p[5] = F(r[3] - h / 4);
        break;
    default:
        p[0] = F(r[0] + w / 2), p[1] = F(r[3] - h / 4);
        p[2] = F(r[2] - w / 4), p[3] = F(r[1] + h / 4);
        p[4] = F(r[0] + w / 4), p[5] = F(r[1] + h / 4);
        break;
    }
    dc->DrawPrimitives(kTriangles, p, 3);
}

// An end cap (drawn at its size) and the middle (stretched).
void Blit(cIGZDrawContext *dc, cIGZLegacyImage *image, const Rect &source, const Rect &target)
{
    dc->DrawTextureStretched(image, AsRect(source), AsRect(target));
}

void Stretch(cIGZDrawContext *dc, cIGZLegacyImage *image, const Rect &source, const Rect &target)
{
    dc->DrawTextureClipped(image, AsRect(source), AsRect(target), 0, 0);
}

} // namespace

bool cGZWinScrollbar2::Draw()
{
    if (mDirty & kThumbDirty) PlaceThumb();
    cIGZDrawContext *dc = mDrawContext;
    const bool enabled = (mFlags & kFlagEnabled) != 0;
    const Axis axis{mVertical != 0};
    const int32_t length = mVertical ? Height() : Width(); // along the bar
    const int32_t thickness = mVertical ? Width() : Height();
    const int32_t a = mArrowLength;

    if (!HasImages()) {
        // Drawn: bevelled arrows with triangles, a flat track and a bevelled thumb.
        Rect back, forward, thumb, track;
        axis.Set(back, 0, 0, a, thickness);
        axis.Set(forward, length - a, 0, length, thickness);
        axis.Set(thumb, a + mThumbPos, 0, mThumbLength + a + mThumbPos, thickness);
        axis.Set(track, a, 0, length - a, thickness);
        if (!enabled) {
            GZWinDrawBevel(dc, forward, kFaceDisabled, 1);
            GZWinDrawBevel(dc, back, kFaceDisabled, 1);
        } else if (mHotPart == kBackArrow) {
            GZWinDrawBevel(dc, forward, kFace, 1);
            const bool pressed = mPressedPart == kBackArrow;
            GZWinDrawBevel(dc, back, pressed ? kFacePressed : kFaceHot, !pressed);
        } else if (mHotPart == kForwardArrow) {
            GZWinDrawBevel(dc, back, kFace, 1);
            const bool pressed = mPressedPart == kForwardArrow;
            GZWinDrawBevel(dc, forward, pressed ? kFacePressed : kFaceHot, !pressed);
        } else {
            GZWinDrawBevel(dc, forward, kFace, 1);
            GZWinDrawBevel(dc, back, kFace, 1);
        }
        dc->SetColor(kArrowColor);
        if (!mVertical) {
            Triangle(dc, forward, kRight);
            Triangle(dc, back, kLeft);
        } else {
            Triangle(dc, back, kUp);
            Triangle(dc, forward, kDown);
        }
        dc->SetColor(kTrackColor);
        dc->FillRect(AsRect(track));
        if (!enabled) {
            dc->SetColor(kThumbDisabled);
            dc->FillRect(AsRect(thumb));
        } else if (mPressedPart == kThumb) {
            GZWinDrawBevel(dc, thumb, kFacePressed, 0);
        } else {
            GZWinDrawBevel(dc, thumb, mHotPart == kThumb ? kFaceHot : kFace, 1);
        }
        return true;
    }

    // From the images. Each has four states side by side across the bar: disabled, normal, under the pointer,
    // pressed. The arrows image holds the back arrow then the forward arrow along it; the track and the thumb are
    // drawn as two end caps and a stretched middle.
    Rect source, target;
    if (cIGZLegacyImage *arrows = mArrowsImage.Get()) {
        const int32_t q = static_cast<int32_t>(Across(arrows, mVertical) >> 2);
        int32_t backState = 0;
        int32_t forwardState = 0;
        if (enabled) {
            backState = q;
            forwardState = q;
            if (mHotPart == kBackArrow) backState = mPressedPart == kBackArrow ? q * 3 : q * 2;
            else if (mHotPart == kForwardArrow) forwardState = mPressedPart == kForwardArrow ? q * 3 : q * 2;
        }
        axis.Set(source, 0, backState, a, backState + q);
        axis.Set(target, 0, 0, a, q);
        Blit(dc, arrows, source, target);
        axis.Set(source, a, forwardState, a + a, forwardState + q);
        axis.Set(target, length - a, 0, length, q);
        Blit(dc, arrows, source, target);
    }
    if (cIGZLegacyImage *track = mTrackImage.Get()) {
        // Width then height, whichever is along the bar.
        const int32_t width = track->GetWidth();
        const int32_t height = track->GetHeight();
        const int32_t along = mVertical ? height : width;
        const int32_t across = mVertical ? width : height;
        const int32_t end = mTrackEnd;
        axis.Set(source, 0, 0, end, across);
        axis.Set(target, a, 0, a + end, across);
        Blit(dc, track, source, target);
        axis.Set(source, along - end, 0, along, across);
        axis.Set(target, length - a - end, 0, length - a, across);
        Blit(dc, track, source, target);
        axis.Set(source, end, 0, along - end, across);
        axis.Set(target, a + end, 0, length - a - end, across);
        Stretch(dc, track, source, target);
    }
    if (cIGZLegacyImage *thumbImage = mThumbImage.Get()) {
        const uint32_t width = static_cast<uint32_t>(thumbImage->GetWidth());
        const uint32_t height = static_cast<uint32_t>(thumbImage->GetHeight());
        const int32_t along = static_cast<int32_t>(mVertical ? height : width);
        const int32_t q = static_cast<int32_t>((mVertical ? width : height) >> 2);
        int32_t state = 0;
        if (enabled) state = mPressedPart == kThumb ? q * 3 : mHotPart == kThumb ? q * 2 : q;
        const int32_t end = mThumbEnd;
        const int32_t start = a + mThumbPos;
        const int32_t stop = a + mThumbPos + mThumbLength;
        axis.Set(source, 0, state, end, state + q);
        axis.Set(target, start, 0, start + end, q);
        Blit(dc, thumbImage, source, target);
        axis.Set(source, along - end, state, along, state + q);
        axis.Set(target, stop - end, 0, stop, q);
        Blit(dc, thumbImage, source, target);
        axis.Set(source, end, state, along - end, state + q);
        axis.Set(target, start + end, 0, stop - end, q);
        Stretch(dc, thumbImage, source, target);
    }
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Non-virtual members

void cGZWinScrollbar2::MeasureParts()
{
    mDirty &= ~kMeasureDirty;
    mMinWidth = 0;
    mMinHeight = 0;
    if (!HasImages()) {
        // Drawn: 18-pixel arrows, an 8-pixel minimum thumb.
        mArrowLength = 0x12;
        mThumbEnd = 4;
        mMinWidth = mVertical ? 0x12 : 0x36;
        mMinHeight = mVertical ? 0x36 : 0x12;
        return;
    }
    // From the images. The minimum across the bar is the largest image's.
    const bool vertical = mVertical != 0;
    int32_t &minAcross = mVertical ? mMinWidth : mMinHeight;
    if (cIGZLegacyImage *arrows = mArrowsImage.Get()) {
        const int32_t across = static_cast<int32_t>(Across(arrows, vertical) >> 2); // four arrow states
        if (minAcross < across) minAcross = across;
        mArrowLength = static_cast<int32_t>(Along(arrows, vertical) >> 1);         // two arrows
    } else {
        mArrowLength = 0;
    }
    if (cIGZLegacyImage *track = mTrackImage.Get()) {
        const int32_t across = static_cast<int32_t>(Across(track, vertical));
        if (minAcross < across) minAcross = across;
        mTrackMiddle = static_cast<int32_t>(Along(track, vertical) >> 1);
        mTrackEnd = static_cast<int32_t>(Along(track, vertical) >> 2);
    } else {
        mTrackMiddle = 0;
        mTrackEnd = 0;
    }
    if (cIGZLegacyImage *thumb = mThumbImage.Get()) {
        const int32_t across = static_cast<int32_t>(Across(thumb, vertical) >> 2);
        if (minAcross < across) minAcross = across;
        mThumbMiddle = static_cast<int32_t>(Along(thumb, vertical) >> 1);
        mThumbEnd = static_cast<int32_t>(Along(thumb, vertical) >> 2);
    } else {
        mThumbMiddle = 0;
        mThumbEnd = 0;
    }
    const int32_t end = Mul(mTrackEnd, 2) < Mul(mThumbEnd, 2) ? mThumbEnd : mTrackEnd;
    (mVertical ? mMinHeight : mMinWidth) = Mul(end + mArrowLength, 2);
}

void cGZWinScrollbar2::PlaceThumb()
{
    if (mDirty & kMeasureDirty) MeasureParts();
    mDirty &= ~kThumbDirty;
    const int32_t track = (mVertical ? Height() : Width()) - Mul(mArrowLength, 2);
    int32_t range = mMax - mMin;
    if (range < 0) range = 0;
    const int32_t minThumb = Mul(mThumbEnd, 2);
    int32_t pos = 0;
    if (minThumb + 2 >= track) {
        mThumbLength = 0;
    } else if (mPageSize < range && range > 0) {
        int32_t length = Mul(mPageSize, track) / range;
        mThumbLength = length;
        if (length < minThumb) {
            mThumbLength = minThumb;
            length = minThumb;
        }
        const int32_t span = range - mPageSize;
        pos = (span / 2 + Mul(mValue - mMin, track - length)) / span; // rounded to the nearest
    } else {
        mThumbLength = track;
    }
    mThumbPos = pos;
}

cGZWinScrollbar2::Part cGZWinScrollbar2::HitTest(int32_t x, int32_t y)
{
    if (mDirty & kThumbDirty) PlaceThumb();
    if (x < 0 || x >= Width() || y < 0 || y >= Height()) return kNone;
    const int32_t at = mVertical ? y : x;
    const int32_t length = mVertical ? Height() : Width();
    if (at < mArrowLength) return kBackArrow;
    if (at < mThumbPos + mArrowLength) return kPageBack;
    if (at < mThumbLength + mThumbPos + mArrowLength) return kThumb;
    return at < length - mArrowLength ? kPageForward : kForwardArrow;
}

void __cdecl cGZWinScrollbar2::RepeatTick(void *data)
{
    cGZWinScrollbar2 *bar = static_cast<cGZWinScrollbar2 *>(data);
    bar->mTimer.SetPeriod(kRepeat);
    bar->PostWindowMessage(bar->Self(), kRepeatMessage, 0, 0, 0);
}

// ---------------------------------------------------------------------------------------------------------
// The cIGZWinScrollbar2 face

// ORIGINAL-BUG: 1 (vertical) is refused, so a bar made horizontal can't be made vertical again; any other value is
// stored as the orientation byte (0 horizontal, anything else vertical).
bool cGZWinScrollbar2::SetVertical(uint32_t vertical)
{
    if (vertical == 1) return true;
    if (vertical == mVertical) return true;
    mDirty |= kMeasureDirty | kThumbDirty;
    mVertical = static_cast<uint8_t>(vertical);
    return true;
}

bool cGZWinScrollbar2::GetVertical(uint32_t *vertical)
{
    *vertical = mVertical;
    return true;
}

bool cGZWinScrollbar2::SetValue(int32_t value, bool notify)
{
    const int32_t last = mMax - mPageSize;
    if (value > last) value = last;
    if (value < mMin) value = mMin;
    if (value == mValue) return true;
    mDirty |= kThumbDirty;
    Invalidate();
    mValue = value;
    if (notify && IsActivated())
        SendWindowMessage(FocusFallback(), kNotifyValue, std::bit_cast<uint32_t>(this), GetID(), static_cast<uint32_t>(value));
    return true;
}

bool cGZWinScrollbar2::GetValue(int32_t *value)
{
    *value = mValue;
    return true;
}

// SetMinValue, SetMaxValue and SetVisibleRange clamp the value again (SetValue, virtually) and redraw.
bool cGZWinScrollbar2::SetMinValue(int32_t value, bool notify)
{
    if (mMin == value) return true;
    mMin = value;
    SetValue(mValue, notify);
    mDirty |= kThumbDirty;
    Invalidate();
    return true;
}

bool cGZWinScrollbar2::SetMaxValue(int32_t value, bool notify)
{
    if (mMax == value) return true;
    mMax = value;
    SetValue(mValue, notify);
    mDirty |= kThumbDirty;
    Invalidate();
    return true;
}

bool cGZWinScrollbar2::GetMaxValue(int32_t *value)
{
    *value = mMax;
    return true;
}

bool cGZWinScrollbar2::SetVisibleRange(int32_t value, bool notify)
{
    if (value < 0) value = 0;
    if (mPageSize == value) return true;
    mPageSize = value;
    SetValue(mValue, notify);
    mDirty |= kThumbDirty;
    Invalidate();
    return true;
}

bool cGZWinScrollbar2::SetPageOverlap(int32_t value)
{
    mPageOverlap = value > 0 ? value : 0;
    return true;
}

bool cGZWinScrollbar2::SetIncrement(int32_t value)
{
    mLineStep = value > 0 ? value : 0;
    return true;
}

bool cGZWinScrollbar2::SetImage(cRZAutoRefCount<cIGZLegacyImage> &slot, cIGZLegacyImage *image)
{
    mDirty |= kMeasureDirty | kThumbDirty;
    slot.Assign(image);
    Invalidate();
    return true;
}

bool cGZWinScrollbar2::SetArrowsImage(cIGZLegacyImage *image) { return SetImage(mArrowsImage, image); }
bool cGZWinScrollbar2::SetContainerImage(cIGZLegacyImage *image) { return SetImage(mTrackImage, image); }
bool cGZWinScrollbar2::SetThumbImage(cIGZLegacyImage *image) { return SetImage(mThumbImage, image); }

bool cGZWinScrollbar2::GetMinSize(int32_t *size)
{
    if (mDirty & kMeasureDirty) MeasureParts();
    size[0] = mMinWidth;
    size[1] = mMinHeight;
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Hook adapters

cGZWinScrollbar2 *__fastcall cGZWinScrollbar2Adapters::Construct(void *memory, void *)
{
    return ::new (memory) cGZWinScrollbar2;
}

void __fastcall cGZWinScrollbar2Adapters::Destruct(cGZWinScrollbar2 *self, void *)
{
    [[msvc::forceinline_calls]] self->cGZWinScrollbar2::~cGZWinScrollbar2();
}

cGZWinScrollbar2 *__fastcall cGZWinScrollbar2Adapters::DeletingDestructor(cGZWinScrollbar2 *self, void *,
                                                                          uint32_t flags)
{
    self->cGZWinScrollbar2::~cGZWinScrollbar2();
    if (flags & 1u) ::operator delete(self, sizeof(cGZWinScrollbar2));
    return self;
}

bool __fastcall cGZWinScrollbar2Adapters::QueryInterface(cGZWinScrollbar2 *self, void *, uint32_t riid, void **ppv)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::QueryInterface(riid, ppv);
}

bool __fastcall cGZWinScrollbar2Adapters::DoMessage(cGZWinScrollbar2 *self, void *, cGZMessage *message)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::DoMessage(message);
}

bool __fastcall cGZWinScrollbar2Adapters::Activate(cGZWinScrollbar2 *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::Activate();
}

bool __fastcall cGZWinScrollbar2Adapters::Teardown(cGZWinScrollbar2 *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::Teardown();
}

void __fastcall cGZWinScrollbar2Adapters::SetArea(cGZWinScrollbar2 *self, void *, int32_t left, int32_t top,
                                                  int32_t right, int32_t bottom)
{
    [[msvc::forceinline_calls]] self->cGZWinScrollbar2::SetArea(left, top, right, bottom);
}

bool __fastcall cGZWinScrollbar2Adapters::Draw(cGZWinScrollbar2 *self, void *)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::Draw();
}

bool __fastcall cGZWinScrollbar2Adapters::OnMouseDown(cGZWinScrollbar2 *self, void *, int32_t x, int32_t y,
                                                      uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::OnMouseDown(x, y, keys);
}

bool __fastcall cGZWinScrollbar2Adapters::OnMouseUp(cGZWinScrollbar2 *self, void *, int32_t x, int32_t y,
                                                    uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::OnMouseUp(x, y, keys);
}

bool __fastcall cGZWinScrollbar2Adapters::OnMouseMove(cGZWinScrollbar2 *self, void *, int32_t x, int32_t y,
                                                      uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::OnMouseMove(x, y, keys);
}

bool __fastcall cGZWinScrollbar2Adapters::OnMouseExit(cGZWinScrollbar2 *self, void *, uint32_t keys)
{
    [[msvc::forceinline_calls]] return self->cGZWinScrollbar2::OnMouseExit(keys);
}

void __fastcall cGZWinScrollbar2Adapters::MeasureParts(cGZWinScrollbar2 *self, void *)
{
    [[msvc::forceinline_calls]] self->MeasureParts();
}

void __fastcall cGZWinScrollbar2Adapters::PlaceThumb(cGZWinScrollbar2 *self, void *)
{
    [[msvc::forceinline_calls]] self->PlaceThumb();
}

cGZWinScrollbar2::Part __fastcall cGZWinScrollbar2Adapters::HitTest(cGZWinScrollbar2 *self, void *, int32_t x,
                                                                     int32_t y)
{
    [[msvc::forceinline_calls]] return self->HitTest(x, y);
}

namespace {
cGZWinScrollbar2 *Bar(cIGZWinScrollbar2 *face) { return static_cast<cGZWinScrollbar2 *>(face); }
} // namespace

bool __fastcall cGZWinScrollbar2Adapters::SetVertical(cIGZWinScrollbar2 *face, void *, uint32_t vertical)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetVertical(vertical);
}

bool __fastcall cGZWinScrollbar2Adapters::GetVertical(cIGZWinScrollbar2 *face, void *, uint32_t *vertical)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::GetVertical(vertical);
}

bool __fastcall cGZWinScrollbar2Adapters::SetValue(cIGZWinScrollbar2 *face, void *, int32_t value, bool notify)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetValue(value, notify);
}

bool __fastcall cGZWinScrollbar2Adapters::GetValue(cIGZWinScrollbar2 *face, void *, int32_t *value)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::GetValue(value);
}

bool __fastcall cGZWinScrollbar2Adapters::SetMinValue(cIGZWinScrollbar2 *face, void *, int32_t value, bool notify)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetMinValue(value, notify);
}

bool __fastcall cGZWinScrollbar2Adapters::SetMaxValue(cIGZWinScrollbar2 *face, void *, int32_t value, bool notify)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetMaxValue(value, notify);
}

bool __fastcall cGZWinScrollbar2Adapters::GetMaxValue(cIGZWinScrollbar2 *face, void *, int32_t *value)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::GetMaxValue(value);
}

bool __fastcall cGZWinScrollbar2Adapters::SetVisibleRange(cIGZWinScrollbar2 *face, void *, int32_t value,
                                                          bool notify)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetVisibleRange(value, notify);
}

bool __fastcall cGZWinScrollbar2Adapters::SetPageOverlap(cIGZWinScrollbar2 *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetPageOverlap(value);
}

bool __fastcall cGZWinScrollbar2Adapters::SetIncrement(cIGZWinScrollbar2 *face, void *, int32_t value)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetIncrement(value);
}

bool __fastcall cGZWinScrollbar2Adapters::SetArrowsImage(cIGZWinScrollbar2 *face, void *, cIGZLegacyImage *image)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetArrowsImage(image);
}

bool __fastcall cGZWinScrollbar2Adapters::SetContainerImage(cIGZWinScrollbar2 *face, void *,
                                                            cIGZLegacyImage *image)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetContainerImage(image);
}

bool __fastcall cGZWinScrollbar2Adapters::SetThumbImage(cIGZWinScrollbar2 *face, void *, cIGZLegacyImage *image)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::SetThumbImage(image);
}

bool __fastcall cGZWinScrollbar2Adapters::GetMinSize(cIGZWinScrollbar2 *face, void *, int32_t *size)
{
    [[msvc::forceinline_calls]] return Bar(face)->cGZWinScrollbar2::GetMinSize(size);
}
