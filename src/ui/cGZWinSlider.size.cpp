#include <new>

#include "ui/cGZWinSlider.h"

#include "gz/WrapInt.h"
#include "gz/cGZDrawContext.h"

#pragma comment(linker, "/alternatename:_ts2_cGZWinSlider_vftable=??_7cGZWinSlider@@6BcGZWin@@@")
#pragma comment(linker, "/alternatename:_ts2_cGZWinSlider_cIGZWinSlider_vftable=??_7cGZWinSlider@@6BcIGZWinSlider@@@")
#pragma comment(linker, "/alternatename:_cGZWinSlider_Constructor=??0cGZWinSlider@@QAE@XZ")

// ---------------------------------------------------------------------------------------------------------
// Construction and destruction

// 0x957de9
cGZWinSlider *__cdecl cGZWinSlider::Create() { return new (std::nothrow) cGZWinSlider; }

// 0x957b0e
cGZWinSlider::cGZWinSlider()
    : mOrientation(kVertical),
      mMin(0),
      mMax(32),
      mPosition(0.0f),
      mTrackStart(0),
      mThumbPos(0),
      mTrackEnd(0),
      mTrackMargin(0),
      mUpdatingValue(false),
      mImage(nullptr)
{
    mFlags &= ~kFlagCanFocus;
    cGZWinSlider::SetArea(0, 0, 0x20, 0x60);
}

// 0x957b85 (deleting: slot 170, 0x957b9a)
cGZWinSlider::~cGZWinSlider() noexcept = default;

// ---------------------------------------------------------------------------------------------------------
// cIGZUnknown and cGZWin overrides

// 0x957fe3
bool cGZWinSlider::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cIGZWinSlider::kIID) {
        *ppv = static_cast<cIGZWinSlider *>(this);
        AddRef();
        return true;
    }
    return cGZWin::QueryInterface(riid, ppv);
}

// 0x957fc5
bool cGZWinSlider::Activate()
{
    if (!IsActivated()) {
        UpdateTrack();
    }
    return cGZWin::Activate();
}

// 0x958308
bool cGZWinSlider::Teardown()
{
    if (mImage) {
        mImage->Release();
        mImage = nullptr;
    }
    return cGZWin::Teardown();
}

// 0x957f00
bool cGZWinSlider::Draw()
{
    if (mImage) {
        DrawImage();
    } else {
        DrawDefault();
    }
    return true;
}

// 0x937545 (folded)
bool cGZWinSlider::OnKeyDown(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyDown, key, modifiers, 0);
}

// 0x93755f (folded)
bool cGZWinSlider::OnKeyUp(uint32_t key, uint32_t modifiers)
{
    return SendWindowMessage(FocusFallback(), WindowMessage::kKeyUp, key, modifiers, 0);
}

// 0x957e02
bool cGZWinSlider::OnMouseDown(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if (SetCapture()) {
        float position = 0.0f;
        if (PointToPosition(&position, x, y)) {
            SetPosition(position);
            return true;
        }
    }
    return false;
}

// 0x957e90
bool cGZWinSlider::OnMouseUp(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if (HasCapture()) {
        ReleaseCapture();
        float position = 0.0f;
        if (PointToPosition(&position, x, y)) {
            SetPosition(position);
            SendWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyReleased, GetID(), 0);
            return true;
        }
    }
    return false;
}

// 0x957e49
bool cGZWinSlider::OnMouseMove(int32_t x, int32_t y, uint32_t /*keys*/)
{
    if (HasCapture()) {
        float position = 0.0f;
        if (PointToPosition(&position, x, y)) {
            SetPosition(position);
            return true;
        }
    }
    return false;
}

// ---------------------------------------------------------------------------------------------------------
// Slider track and thumb layout (slots 173..178)

// 0x957d4c
bool cGZWinSlider::PointToPosition(float *outPosition, int32_t x, int32_t y)
{
    const int32_t span = wrapint::Sub(mTrackEnd, mTrackStart);
    int32_t thumbSize = 0;
    int32_t coord = 0;
    if (mOrientation == kHorizontal) {
        thumbSize = GetThumbWidth();
        coord = x;
    } else {
        thumbSize = GetThumbHeight();
        coord = y;
    }
    int32_t pos = wrapint::Sub(coord, thumbSize / 2);
    const int32_t start = mTrackStart;
    const int32_t end = mTrackEnd;
    if (span < 0) {
        if (pos <= end) pos = end;
        if (pos > start) pos = start;
    } else {
        if (pos <= start) pos = start;
        if (pos > end) pos = end;
    }
    const int32_t denom = wrapint::Sub(wrapint::Sub(end, wrapint::Add(mTrackMargin, mTrackMargin)), start);
    *outPosition = static_cast<float>(wrapint::Sub(pos, start)) / static_cast<float>(denom);
    return true;
}

// 0x957c35
void cGZWinSlider::UpdateThumb()
{
    int32_t pos = mTrackStart;
    if (mMax != mMin) {
        if (mOrientation == kHorizontal) {
            pos = wrapint::Add(
                static_cast<int32_t>(static_cast<float>(wrapint::Sub(mTrackEnd, mTrackStart)) * mPosition),
                mTrackStart);
        } else {
            pos = wrapint::Sub(
                mTrackStart,
                static_cast<int32_t>(static_cast<float>(wrapint::Sub(mTrackStart, mTrackEnd)) * mPosition));
        }
    }
    mThumbPos = pos;
    if (mOrientation == kHorizontal) {
        mThumbRect[0] = pos;
        mThumbRect[2] = wrapint::Add(GetThumbWidth(), mThumbRect[0]);
        const int32_t thumbH = GetThumbHeight();
        mThumbRect[1] = wrapint::Sub(GetHeight() / 2, thumbH / 2);
    } else {
        const int32_t thumbW = GetThumbWidth();
        mThumbRect[0] = wrapint::Sub(GetWidth() / 2, thumbW / 2);
        mThumbRect[2] = wrapint::Add(GetThumbWidth(), mThumbRect[0]);
        mThumbRect[1] = mThumbPos;
    }
    mThumbRect[3] = wrapint::Add(GetThumbHeight(), mThumbRect[1]);
}

// 0x957bbc
void cGZWinSlider::UpdateTrack()
{
    if (mOrientation == kHorizontal) {
        mTrackStart = mTrackMargin;
        const int32_t width = GetWidth();
        const int32_t margin = mTrackMargin;
        const int32_t thumbW = GetThumbWidth();
        mTrackEnd = wrapint::Sub(wrapint::Sub(width, margin), thumbW);
    } else {
        const int32_t height = GetHeight();
        const int32_t margin = mTrackMargin;
        const int32_t thumbH = GetThumbHeight();
        mTrackStart = wrapint::Sub(wrapint::Sub(height, margin), thumbH);
        mTrackEnd = mTrackMargin;
    }
    UpdateThumb();
    Invalidate();
}

// 0x957f76
int32_t cGZWinSlider::GetThumbWidth()
{
    if (mImage) {
        return wrapint::Sub(mImageRect[2], mImageRect[0]);
    }
    if (mOrientation == kHorizontal) {
        return GetHeight();
    }
    return GetWidth();
}

// 0x957f49
int32_t cGZWinSlider::GetThumbHeight()
{
    if (mImage) {
        return wrapint::Sub(mImageRect[3], mImageRect[1]);
    }
    if (mOrientation == kHorizontal) {
        return GetHeight();
    }
    return GetWidth();
}

// 0x9581da
bool cGZWinSlider::SetPosition(float position)
{
    if (mUpdatingValue) {
        return false;
    }
    mUpdatingValue = true;
    if (position == mPosition) {
        mUpdatingValue = false;
        return false;
    }
    float clamped = position >= 0.0f ? position : 0.0f;
    if (clamped > 1.0f) {
        clamped = 1.0f;
    }
    mPosition = clamped;
    UpdateThumb();
    SendWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyChanged, GetID(), 0);
    mUpdatingValue = false;
    Invalidate();
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// cIGZWinSlider (the face at +0xf8)

// 0x957fa3
int32_t cGZWinSlider::GetValue()
{
    return wrapint::Add(
        static_cast<int32_t>(static_cast<float>(wrapint::Sub(mMax, mMin)) * mPosition + 0.5f),
        mMin);
}

// 0x958268
bool cGZWinSlider::SetValue(int32_t value)
{
    if (mUpdatingValue) {
        return false;
    }
    mUpdatingValue = true;
    if (value == GetValue()) {
        mUpdatingValue = false;
        return false;
    }
    const int32_t maxVal = mMax;
    const int32_t minVal = mMin;
    int32_t clamped = value > maxVal ? maxVal : value;
    if (clamped < minVal) {
        clamped = minVal;
    }
    mPosition = static_cast<float>(wrapint::Sub(clamped, minVal)) /
                static_cast<float>(wrapint::Sub(maxVal, minVal));
    UpdateThumb();
    SendWindowMessage(FocusFallback(), WindowMessage::kCommand, kNotifyChanged, GetID(), 0);
    mUpdatingValue = false;
    Invalidate();
    return true;
}

// 0x9581b4
void cGZWinSlider::SetMin(int32_t value)
{
    mMin = value;
    UpdateTrack();
    Invalidate();
}

// 0x95818e
void cGZWinSlider::SetMax(int32_t value)
{
    mMax = value;
    UpdateTrack();
    Invalidate();
}

// 0x958082
bool cGZWinSlider::SetImage(cIGZLegacyImage *image, const int32_t *rect)
{
    if (image) {
        image->AddRef();
    }
    if (mImage) {
        mImage->Release();
    }
    mImage = image;
    int32_t imageRect[4] = {};
    if (image) {
        image->GetImageRect(imageRect);
    } else {
        mImageRect[0] = 0;
        mImageRect[1] = 0;
        mImageRect[2] = 0x10;
        mImageRect[3] = 0x10;
    }
    if (rect) {
        imageRect[0] = rect[0];
        imageRect[1] = rect[1];
        imageRect[2] = rect[2];
        imageRect[3] = rect[3];
    }
    if (mOrientation == kHorizontal) {
        if (mImage) {
            mImageRect[0] = imageRect[0];
            mImageRect[1] = imageRect[1];
            mImageRect[2] = wrapint::Sub(imageRect[2], imageRect[0]) / 4;
            mImageRect[3] = wrapint::Sub(imageRect[3], imageRect[1]);
        }
        SetHeight(wrapint::Sub(mImageRect[3], mImageRect[1]));
        return true;
    }
    if (mOrientation == kVertical) {
        if (mImage) {
            mImageRect[0] = imageRect[0];
            mImageRect[1] = imageRect[1];
            mImageRect[2] = wrapint::Sub(imageRect[2], imageRect[0]);
            mImageRect[3] = wrapint::Sub(imageRect[3], imageRect[1]) / 4;
        }
        SetWidth(wrapint::Sub(mImageRect[2], mImageRect[0]));
        return true;
    }
    return false;
}

// 0x957f2c (matches the original: copies mImageRect directly, which is left uninitialized by the constructor until SetImage runs)
bool cGZWinSlider::GetImage(cIGZLegacyImage **image, int32_t *rect)
{
    *image = mImage;
    rect[0] = mImageRect[0];
    rect[1] = mImageRect[1];
    rect[2] = mImageRect[2];
    rect[3] = mImageRect[3];
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Drawing helpers

// 0x958329
bool cGZWinSlider::DrawImage()
{
    cGZRect src{mImageRect[0], mImageRect[1], mImageRect[2], mImageRect[3]};
    cGZRect dst{
        wrapint::Add(mImageRect[0], mLocalArea[0]),
        wrapint::Add(mImageRect[1], mLocalArea[1]),
        wrapint::Add(mImageRect[2], mLocalArea[0]),
        wrapint::Add(mImageRect[3], mLocalArea[1]),
    };
    mDrawContext->DrawTextureStretched(mImage, &src, &dst);

    if (mOrientation == kHorizontal) {
        const int32_t tileWidth = wrapint::Sub(mImageRect[2], mImageRect[0]);
        src.left = wrapint::Add(src.left, tileWidth);
        src.right = wrapint::Add(src.right, tileWidth);
        dst.left = wrapint::Add(dst.left, tileWidth);
        dst.right = wrapint::Sub(mLocalArea[2], tileWidth);
        mDrawContext->DrawTextureClipped(mImage, &src, &dst, 0, 0);

        src.left = wrapint::Add(src.left, tileWidth);
        src.right = wrapint::Add(src.right, tileWidth);
        dst.left = dst.right;
        dst.right = mLocalArea[2];
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);

        src.left = wrapint::Add(src.left, tileWidth);
        src.right = wrapint::Add(src.right, tileWidth);
        dst.left = wrapint::Add(wrapint::Add(mImageRect[0], mThumbRect[0]), mLocalArea[0]);
        dst.top = wrapint::Add(wrapint::Add(mImageRect[1], mThumbRect[1]), mLocalArea[1]);
        dst.right = wrapint::Add(wrapint::Add(mImageRect[2], mThumbRect[0]), mLocalArea[0]);
        dst.bottom = wrapint::Add(wrapint::Add(mImageRect[3], mThumbRect[1]), mLocalArea[1]);
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);
    } else if (mOrientation == kVertical) {
        const int32_t tileHeight = wrapint::Sub(mImageRect[3], mImageRect[1]);
        src.top = wrapint::Add(src.top, tileHeight);
        src.bottom = wrapint::Add(src.bottom, tileHeight);
        dst.top = dst.bottom;
        dst.bottom = wrapint::Sub(mLocalArea[3], tileHeight);
        mDrawContext->DrawTextureClipped(mImage, &src, &dst, 0, 0);

        src.top = wrapint::Add(src.top, tileHeight);
        src.bottom = wrapint::Add(src.bottom, tileHeight);
        dst.top = dst.bottom;
        dst.bottom = mLocalArea[3];
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);

        src.top = wrapint::Add(src.top, tileHeight);
        src.bottom = wrapint::Add(src.bottom, tileHeight);
        dst.left = wrapint::Add(wrapint::Add(mImageRect[0], mThumbRect[0]), mLocalArea[0]);
        dst.top = wrapint::Add(wrapint::Add(mImageRect[1], mLocalArea[1]), mThumbRect[1]);
        dst.right = wrapint::Add(wrapint::Add(mImageRect[2], mThumbRect[0]), mLocalArea[0]);
        dst.bottom = wrapint::Add(wrapint::Add(mImageRect[3], mLocalArea[1]), mThumbRect[1]);
        mDrawContext->DrawTextureStretched(mImage, &src, &dst);
    }
    return true;
}

// 0x958556
bool cGZWinSlider::DrawDefault()
{
    mDrawContext->SetColor(GetBackgroundColor());
    const cGZRect local{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
    mDrawContext->FillRect(&local);
    mDrawContext->SetColor(~GetBackgroundColor() | 0xff000000u);

    if (mOrientation == kHorizontal) {
        const int32_t y1 = wrapint::Add(mLocalArea[1], GetHeight() / 2);
        const int32_t y0 = wrapint::Add(mLocalArea[1], GetHeight() / 2);
        const int32_t x0 = wrapint::Add(mLocalArea[0], mTrackMargin);
        const int32_t x1 = wrapint::Sub(mLocalArea[2], mTrackMargin);
        mDrawContext->DrawLine(x0, y0, x1, y1);
    } else {
        const int32_t x1 = wrapint::Sub(mLocalArea[2], GetWidth() / 2);
        const int32_t x0 = wrapint::Add(mLocalArea[0], GetWidth() / 2);
        const int32_t y0 = wrapint::Add(mLocalArea[1], mTrackMargin);
        const int32_t y1 = wrapint::Sub(wrapint::Sub(mLocalArea[3], mTrackMargin), 1);
        mDrawContext->DrawLine(x0, y0, x1, y1);
    }

    const int32_t left = wrapint::Add(mThumbRect[0], mLocalArea[0]);
    const int32_t top = wrapint::Add(mThumbRect[1], mLocalArea[1]);
    const int32_t bottom = wrapint::Add(top, GetThumbHeight());
    const int32_t right = wrapint::Add(left, GetThumbWidth());
    const cGZRect thumb{left, top, right, bottom};
    mDrawContext->FillRect(&thumb);
    return true;
}

// ---------------------------------------------------------------------------------------------------------
// Hook adapters

namespace {

cGZWinSlider *FromSliderFace(cIGZWinSlider *face) { return static_cast<cGZWinSlider *>(face); }

} // namespace

cGZWinSlider *__fastcall cGZWinSliderAdapters::Construct(void *memory, void *) { return new (memory) cGZWinSlider(); }
void __fastcall cGZWinSliderAdapters::Destruct(cGZWinSlider *self, void *) { self->cGZWinSlider::~cGZWinSlider(); }
cGZWinSlider *__fastcall cGZWinSliderAdapters::DeletingDestructor(cGZWinSlider *self, void *, uint32_t flags)
{
    self->cGZWinSlider::~cGZWinSlider();
    if (flags & 1) {
        ::operator delete(self, sizeof(cGZWinSlider));
    }
    return self;
}
bool __fastcall cGZWinSliderAdapters::QueryInterface(cGZWinSlider *self, void *, uint32_t riid, void **ppv)
{
    return self->cGZWinSlider::QueryInterface(riid, ppv);
}
bool __fastcall cGZWinSliderAdapters::Activate(cGZWinSlider *self, void *) { return self->cGZWinSlider::Activate(); }
bool __fastcall cGZWinSliderAdapters::Teardown(cGZWinSlider *self, void *) { return self->cGZWinSlider::Teardown(); }
void __fastcall cGZWinSliderAdapters::SetArea(cGZWinSlider *self, void *, int32_t left, int32_t top, int32_t right,
                                              int32_t bottom)
{
    self->cGZWinSlider::SetArea(left, top, right, bottom);
}
bool __fastcall cGZWinSliderAdapters::Draw(cGZWinSlider *self, void *) { return self->cGZWinSlider::Draw(); }
bool __fastcall cGZWinSliderAdapters::DrawImage(cGZWinSlider *self, void *) { return self->DrawImage(); }
bool __fastcall cGZWinSliderAdapters::DrawDefault(cGZWinSlider *self, void *) { return self->DrawDefault(); }
bool __fastcall cGZWinSliderAdapters::OnMouseDown(cGZWinSlider *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    return self->cGZWinSlider::OnMouseDown(x, y, keys);
}
bool __fastcall cGZWinSliderAdapters::OnMouseUp(cGZWinSlider *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    return self->cGZWinSlider::OnMouseUp(x, y, keys);
}
bool __fastcall cGZWinSliderAdapters::OnMouseMove(cGZWinSlider *self, void *, int32_t x, int32_t y, uint32_t keys)
{
    return self->cGZWinSlider::OnMouseMove(x, y, keys);
}
bool __fastcall cGZWinSliderAdapters::PointToPosition(cGZWinSlider *self, void *, float *outPosition, int32_t x,
                                                      int32_t y)
{
    return self->cGZWinSlider::PointToPosition(outPosition, x, y);
}
void __fastcall cGZWinSliderAdapters::UpdateThumb(cGZWinSlider *self, void *) { self->cGZWinSlider::UpdateThumb(); }
void __fastcall cGZWinSliderAdapters::UpdateTrack(cGZWinSlider *self, void *) { self->cGZWinSlider::UpdateTrack(); }
int32_t __fastcall cGZWinSliderAdapters::GetThumbWidth(cGZWinSlider *self, void *)
{
    return self->cGZWinSlider::GetThumbWidth();
}
int32_t __fastcall cGZWinSliderAdapters::GetThumbHeight(cGZWinSlider *self, void *)
{
    return self->cGZWinSlider::GetThumbHeight();
}
bool __fastcall cGZWinSliderAdapters::SetPosition(cGZWinSlider *self, void *, float position)
{
    return self->cGZWinSlider::SetPosition(position);
}

int32_t __fastcall cGZWinSliderAdapters::GetValue(cIGZWinSlider *face, void *)
{
    return FromSliderFace(face)->cGZWinSlider::GetValue();
}
bool __fastcall cGZWinSliderAdapters::SetValue(cIGZWinSlider *face, void *, int32_t value)
{
    return FromSliderFace(face)->cGZWinSlider::SetValue(value);
}
void __fastcall cGZWinSliderAdapters::SetMin(cIGZWinSlider *face, void *, int32_t value)
{
    FromSliderFace(face)->cGZWinSlider::SetMin(value);
}
void __fastcall cGZWinSliderAdapters::SetMax(cIGZWinSlider *face, void *, int32_t value)
{
    FromSliderFace(face)->cGZWinSlider::SetMax(value);
}
bool __fastcall cGZWinSliderAdapters::SetImage(cIGZWinSlider *face, void *, cIGZLegacyImage *image, const int32_t *rect)
{
    return FromSliderFace(face)->cGZWinSlider::SetImage(image, rect);
}
bool __fastcall cGZWinSliderAdapters::GetImage(cIGZWinSlider *face, void *, cIGZLegacyImage **image, int32_t *rect)
{
    return FromSliderFace(face)->cGZWinSlider::GetImage(image, rect);
}
