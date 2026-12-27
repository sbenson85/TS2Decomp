#include "gz/StretchBlit.h"

#include "gz/cGZDrawContextAsBuffer.h"
#include "gz/cGZRect.h"
#include "gz/cRZAutoRefCount.h"

namespace {

constexpr uint32_t kLockToRead = 0x800;

// Positions in the source are 16.16 fixed point.
constexpr uint32_t kFractionBits = 16;

uint32_t ToFixed(int32_t value)
{
    return static_cast<uint32_t>(value) << kFractionBits;
}

bool HasArea(const cGZRect &rect)
{
    return rect.right - rect.left > 0 && rect.bottom - rect.top > 0;
}

bool IsInside(const cGZRect &inner, const cGZRect &outer)
{
    return inner.left >= outer.left && inner.top >= outer.top && inner.right <= outer.right && inner.bottom <= outer.bottom;
}

} // namespace

bool __cdecl StretchBlit(cIGZBuffer *destination, cIGZBuffer *source, const cGZRect *sourceRect,
                         const cGZRect *destinationRect, const cGZRect *clip)
{
    cRZAutoRefCount<cIGZDrawContextAsBuffer> drawBuffer;
    if (destination->QueryInterface(cIGZDrawContextAsBuffer::kIid, drawBuffer.AsPPVoid())) {
        cIGZDrawContext *const context = drawBuffer->GetContext();
        drawBuffer->SetColorFromShader(source);
        context->PushTransform();
        if (clip) context->IntersectClip(clip);
        context->DrawTextureStretched(source, sourceRect, destinationRect);
        context->PopTransform();
        context->Flush();
        return true;
    }

    if (!HasArea(*sourceRect) || !HasArea(*destinationRect)) return false;
    if (!IsInside(*sourceRect, *source->GetBoundsPtr())) return false;

    const uint32_t stepX = ToFixed(sourceRect->right - sourceRect->left) /
                           static_cast<uint32_t>(destinationRect->right - destinationRect->left);
    const uint32_t stepY = ToFixed(sourceRect->bottom - sourceRect->top) /
                           static_cast<uint32_t>(destinationRect->bottom - destinationRect->top);

    const cGZRect bounds = *destination->GetBoundsPtr();
    cGZRect visible;
    GZRectIntersect(&visible, destinationRect, &bounds);
    if (clip) GZRectIntersect(&visible, &visible, clip);
    if (!HasArea(visible)) return true;

    // The middle of the first pixel.
    const uint32_t firstX = ToFixed(sourceRect->left) + stepX / 2 +
                            static_cast<uint32_t>(visible.left - destinationRect->left) * stepX;
    uint32_t sourceY = ToFixed(sourceRect->top) + stepY / 2 +
                       static_cast<uint32_t>(visible.top - destinationRect->top) * stepY;

    if (!source->Lock(kLockToRead)) return true;
    for (int32_t y = visible.top; y < visible.bottom; ++y, sourceY += stepY) {
        uint32_t sourceX = firstX;
        for (int32_t x = visible.left; x < visible.right; ++x, sourceX += stepX) {
            const uint32_t pixel = source->GetPixel(sourceX >> kFractionBits, sourceY >> kFractionBits);
            uint8_t red;
            uint8_t green;
            uint8_t blue;
            uint8_t alpha;
            source->ConvertNativeValueToRGBA(pixel, &red, &green, &blue, &alpha);
            destination->SetPixel(x, y, destination->ConvertRGBAValueToNative(red, green, blue, alpha));
        }
    }
    source->Unlock(kLockToRead);
    return true;
}
