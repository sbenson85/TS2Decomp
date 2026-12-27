// cTSWinBMP (src/ui/cTSWinBMP.h). Built for size, as the original is.
#include "ui/cTSWinBMP.h"

#include "game/vtable.h" // As
#include "gz/BufferPixelFormat.h"
#include "ui/cTSWinTransl.h"

namespace {

constexpr uint32_t kCopyPixels = 0x8010; // Lock's flags
constexpr uint32_t kReadPixels = 0x8040;
constexpr uint32_t kFirstVisible = 0x08000000; // the ARGB pixels from this alpha (8 of 255) on are hit

} // namespace

// 0x62914c
cTSWinBMP::cTSWinBMP() = default;

// 0x629190
cTSWinBMP::~cTSWinBMP() noexcept { cTSWinBMP::SetImage(nullptr); }

// 0x6291e1
cTSWinBMP *__cdecl cTSWinBMP::Create() { return new cTSWinBMP; }

// 0x62921c
bool cTSWinBMP::Draw()
{
    if (mImage && mTargetBuffer->Lock(kCopyPixels)) {
        const cGZRect target{mLocalArea[0], mLocalArea[1], mLocalArea[2], mLocalArea[3]};
        mTargetBuffer->Blt(As<cIGZBuffer>(mImage), &mImageRect, &target, nullptr);
        mTargetBuffer->Unlock(kCopyPixels);
    }
    return true;
}

// 0x629466
bool cTSWinBMP::IsBufferPixelTransparent(int32_t x, int32_t y)
{
    return !mSolidPart.Contains(mImageRect.left + x, mImageRect.top + y);
}

// 0x62927d
void cTSWinBMP::SetImage(cIGZLegacyImage *image)
{
    if (image) {
        auto *const buffer = As<cIGZBuffer>(image); // cIGZLegacyImage names only the buffer's first slots
        if (ui_image::CoverageOf(buffer) == ui_image::Coverage::kOpaque) {
            buffer->SetTransparency(~buffer->ConvertRGBValueToNative(0, 0xff, 0));
            mSolidPart.SetSolidPixels(buffer);
        } else {
            // ORIGINAL-BUG: the solid part of the image before stays part of it (0x6292d3).
            AddVisiblePixels(buffer);
        }
    }
    cGZWinBMP::SetImage(image);
}

void cTSWinBMP::AddVisiblePixels(cIGZBuffer *image)
{
    const cGZRect &bounds = *image->GetBoundsPtr();
    const int32_t width = bounds.right - bounds.left;
    const int32_t height = bounds.bottom - bounds.top;
    const gzpixel::PixelFormatDesc format = gzpixel::NativeFormatOf(image);
    gzpixel::PixelFormatConverter toArgb;
    toArgb.Build(&gzpixel::kArgb8888, &format);
    if (!image->Lock(kReadPixels)) return;
    for (int32_t y = 0; y < height; ++y) {
        int32_t x = 0;
        while (x < width) {
            const int32_t start = x;
            while (x < width && gzpixel::ConvertPixel(toArgb, image->GetPixel(x, y)) >= kFirstVisible) ++x;
            if (x > start) {
                cGZRegion run;
                run.SetRect({start, y, x, y + 1});
                mSolidPart.SetUnion(cGZRegion(mSolidPart), run);
            }
            ++x; // the pixel that ended the run
        }
    }
    image->Unlock(kReadPixels);
}
