// cTSWinBtn (src/ui/cTSWinBtn.h). Built for size, as the original is.
#include "ui/cTSWinBtn.h"

#include "game/vtable.h" // As
#include "gz/BufferPixelFormat.h"
#include "gz/cGZDrawContext.h"
#include "gz/cGZTimerService.h"
#include "rz/ServiceGetters.h"
#include "ui/cTSUIPaintingService.h"
#include "ui/cTSWinTransl.h"

namespace {

constexpr uint32_t kReadPixels = 0x40; // Lock's flags
constexpr uint32_t kDrawPixels = 0x8040;
constexpr uint32_t kDrawKindRects = 3;
constexpr uint32_t kFirstStepTime = 17; // milliseconds: one frame

} // namespace

// 0x6287d0
cTSWinBtn::cTSWinBtn() : mIsScaled(false), mLastStep(0) { mScale.Snap(1.0f); }

// 0x628889
cTSWinBtn::~cTSWinBtn() noexcept { cTSWinBtn::SetImage(0, nullptr, nullptr); }

// 0x628905
cIGZWinBtn *__cdecl cTSWinBtn::Create() { return new cTSWinBtn; }

// 0x628ec4
bool cTSWinBtn::QueryInterface(uint32_t riid, void **ppv)
{
    if (riid == cITSWinBtn::kIid) {
        *ppv = static_cast<cITSWinBtn *>(this);
        AddRef();
        return true;
    }
    return cGZWinBtn::QueryInterface(riid, ppv);
}

// 0x628f16
void cTSWinBtn::SetStateScale(uint32_t state, float from, float to)
{
    SetScaled(true);
    if (state < kStateCount) mStateScales[state] = {to, from};
}

// 0x628f73
void cTSWinBtn::SetScaleSteps(int32_t steps) { mScale.mSteps = steps; }

// 0x628f53
void cTSWinBtn::SetSmallestScaleChange(float change)
{
    mScale.mMinChange = change;
    mScale.mMinChangeSq = change * change;
}

// 0x629028
void cTSWinBtn::SetScaled(bool on)
{
    if (on == mIsScaled) return;
    mIsScaled = on;
    if (!on) return;
    PrepareScaling();
    for (StateScale &scale : mStateScales) scale = {1.0f, 1.0f};
}

// 0x628f80
bool cTSWinBtn::SetImage(uint32_t type, cIGZLegacyImage *image, const int32_t *rect)
{
    if (image) {
        auto *const buffer = As<cIGZBuffer>(image); // cIGZLegacyImage names only the buffer's first slots
        if (ui_image::CoverageOf(buffer) == ui_image::Coverage::kOpaque) {
            buffer->SetTransparency(~buffer->ConvertRGBValueToNative(0, 0xff, 0));
        }
        mSolidPart.SetSolidPixels(buffer);
        if ((mIsScaled && type == 2) || type == 3) PrepareScaling();
    } else {
        mSolidPart.SetRect({0, 0, mArea[2] - mArea[0], mArea[3] - mArea[1]});
    }
    return cGZWinBtn::SetImage(type, image, rect);
}

// 0x629078
bool cTSWinBtn::Teardown()
{
    if (IsActivated()) mSolidPart.Clear();
    // ORIGINAL-BUG: not cGZWinBtn's, so a button that goes with its tooltip up leaves it there (0x62909b).
    return cGZWin::Teardown();
}

// 0x62894b
bool cTSWinBtn::OnMouseEnter(uint32_t keys)
{
    StartScaling(kStateMouseOver);
    return cGZWinBtn::OnMouseEnter(keys);
}

// 0x6289bd
bool cTSWinBtn::OnMouseExit(uint32_t keys)
{
    StartScaling(kStateNormal);
    SetNeedsRedraw();
    return cGZWinBtn::OnMouseExit(keys);
}

void cTSWinBtn::StartScaling(State state)
{
    if ((mType != 2 && mType != 3) || IsOn() || !IsFlagSet(kFlagEnabled)) return;
    mScale.mCurrent = mStateScales[state].from;
    mScale.SetTarget(mStateScales[state].to);
}

// 0x6290a0
bool cTSWinBtn::IsBufferPixelTransparent(int32_t x, int32_t y)
{
    const float imageX = static_cast<float>(x) + static_cast<float>(mImageX) * mScale.mCurrent;
    const float imageY = static_cast<float>(y) + static_cast<float>(mImageRect[1]);
    return !mSolidPart.Contains(static_cast<int32_t>(imageX), static_cast<int32_t>(imageY));
}

// 0x628a39
bool cTSWinBtn::Draw()
{
    const int32_t width = mImageRect[2] - mImageRect[0], height = mImageRect[3] - mImageRect[1];
    const bool isImageAlone = Style(kStyleSizeToFit) && !Style(kStyleCaption);
    if (!mIsScaled || !mBuffer || !mImage ||
        (!isImageAlone && mLocalArea[2] - mLocalArea[0] != width && mType != 4)) {
        return cGZWinBtn::Draw();
    }

    cRZAutoRefCount<cIGZTimerService> timer;
    QueryServiceInto<cGZTimerService::kServiceId, cIGZTimerService::kIid>(timer.AsPPVoid());
    const uint32_t now = timer->GetTime();
    const uint32_t elapsed = mLastStep != 0 ? now - mLastStep : kFirstStepTime;
    mLastStep = now;
    mScale.Step(elapsed);

    // At its full size it is done, whatever the scale it was to reach.
    const float scale = mScale.mCurrent;
    if (static_cast<int32_t>(static_cast<float>(width) * scale) == width) mScale.mCurrent = mScale.mTarget;
    if (mScale.mCurrent != mScale.mTarget) {
        DrawScaled(scale);
        if (mScale.mCurrent != mScale.mTarget) SetNeedsRedraw();
        return true;
    }
    const cGZRect source{mImageX, mImageRect[1], mImageX + width, mImageRect[3]};
    const int32_t left = mLocalArea[0] + mImageOffsetX, top = mLocalArea[1] + mImageOffsetY;
    const cGZRect target{left, top, left + width, top + height};
    mDrawContext->DrawTextureStretched(mImage.Get(), &source, &target);
    return true;
}

// The state's image in the middle of where it would be at its full size.
void cTSWinBtn::DrawScaled(float scale)
{
    const float width = static_cast<float>(mImageRect[2] - mImageRect[0]);
    const float height = static_cast<float>(mImageRect[3] - mImageRect[1]);
    const float scaledWidth = width * scale, scaledHeight = height * scale;
    const float left = static_cast<float>(mImageOffsetX) + static_cast<float>(mLocalArea[0]) + (width - scaledWidth) * 0.5f;
    const float top = static_cast<float>(mImageOffsetY) + static_cast<float>(mLocalArea[1]) + (height - scaledHeight) * 0.5f;
    if (mBuffer->Lock(kDrawPixels)) {
        ResampleImage(scale);
        mBuffer->Unlock(kDrawPixels);
    }

    // The buffer placed so that the state's part of it comes to the target.
    mDrawContext->SetTexture(mBuffer, left - static_cast<float>(mImageX) * scale, top - static_cast<float>(mImageRect[1]),
                             1.0f, 1.0f);
    mDrawContext->ClearTextureClip();
    const float target[] = {left, top, left + scaledWidth, top + scaledHeight};
    mDrawContext->DrawPrimitives(kDrawKindRects, target, 2);
    mDrawContext->ClearTexture();
}

// The whole image, all its states, scaled into the window's buffer.
// ORIGINAL-BUG: that buffer is as large as the window, which is as large as one state, so all four do not fit (0x628d97).
// Nothing in the game has a button's image scaled.
void cTSWinBtn::ResampleImage(float scale)
{
    uint32_t transparent;
    mBuffer->GetTransparentColor(&transparent);
    mBuffer->Fill(transparent, nullptr);
    auto *const image = As<cIGZBuffer>(mImage.Get());
    if (!image->Lock(kReadPixels)) return;
    const gzpixel::PixelFormatDesc imageFormat = gzpixel::NativeFormatOf(image);
    const gzpixel::PixelFormatDesc bufferFormat = gzpixel::NativeFormatOf(mBuffer);
    gzpixel::PixelFormatConverter imageToArgb, argbToBuffer;
    imageToArgb.Build(&gzpixel::kArgb8888, &imageFormat);
    argbToBuffer.Build(&bufferFormat, &gzpixel::kArgb8888);
    const auto width = static_cast<int32_t>(image->GetWidth()), height = static_cast<int32_t>(image->GetHeight());
    ui_image::BicubicResample(static_cast<uint8_t *>(mBuffer->GetColorSurfaceBits()),
                              static_cast<int32_t>(mBuffer->GetColorSurfaceStride()),
                              static_cast<const uint8_t *>(image->GetColorSurfaceBits()),
                              static_cast<int32_t>(image->GetColorSurfaceStride()),
                              static_cast<int32_t>(static_cast<float>(width) * scale),
                              static_cast<int32_t>(static_cast<float>(height) * scale), width, height, &argbToBuffer,
                              &imageToArgb, 0);
    image->Unlock(kReadPixels);
}
