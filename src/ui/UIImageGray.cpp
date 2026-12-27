#include "ui/UIImageGray.h"

#include "gz/cIGZBuffer.h"

#include <cstdint>

namespace {

constexpr uint32_t kLockForPixels = 0x8080;

} // namespace

bool __cdecl ui_image::ConvertToGray(cIGZBuffer *image, float redWeight, float greenWeight, float blueWeight)
{
    if (!image || !image->Lock(kLockForPixels)) return false;
    const uint32_t width = image->GetWidth();
    const uint32_t height = image->GetHeight();
    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            uint8_t red, green, blue, alpha;
            image->ConvertNativeValueToRGBA(image->GetPixel(x, y), &red, &green, &blue, &alpha);
            if (alpha == 0) continue;
            const auto gray = static_cast<uint8_t>(
                static_cast<int32_t>(red * redWeight + green * greenWeight + blue * blueWeight));
            image->SetPixel(x, y, image->ConvertRGBAValueToNative(gray, gray, gray, alpha));
        }
    }
    return image->Unlock(kLockForPixels);
}
